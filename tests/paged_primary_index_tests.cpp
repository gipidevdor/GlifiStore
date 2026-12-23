// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/overflow.hpp"
#include "storage/paged/primary_bigint_slots.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/primary_insert.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

namespace paged = glifistore::storage::paged;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::SqlType;
using glifistore::Value;

constexpr paged::PageRef kLeaf{301, 7};
constexpr paged::PageRef kRight{302, 8};
constexpr paged::PageRef kRoot{303, 9};
constexpr paged::Identity kDatabase{67, 83};
constexpr paged::PrimaryIndexBinding kBigint{0x0102030405060708ULL, 2, SqlType::bigint};

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Requires the checked error code so a different failure does not satisfy the witness.
template <typename T> void rejects(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Writes a fixed-width field into the independent wire fixture.
template <typename T> void put(std::span<std::byte> bytes, std::size_t offset, T value) {
    static_assert(std::is_unsigned_v<T>);
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        bytes[offset + index] = static_cast<std::byte>(value % 256U);
        value = static_cast<T>(value / 256U);
    }
}

/// Changes the supplied payload field and reseals the envelope for decoder tests.
template <typename Edit>
paged::PageImage edit_payload(const paged::PageImage& image, paged::PageRef ref, Edit edit) {
    const auto header = take(paged::decode_page(image));
    const auto payload = std::span(image).subspan(paged::kPageHeaderBytes, header.payload_size);
    std::vector<std::byte> body(payload.begin(), payload.end());
    edit(body);
    return take(paged::encode_page(paged::PageKind::index, ref, kDatabase, body));
}

/// Independent tuple wire and branched descent witnesses, including scalar-mode rejection.
void bigint_pair_wire_order() {
    const paged::PrimaryIndexBinding binding{kBigint.table_id, kBigint.schema_version, SqlType::bigint, 2, 0};
    const auto minimum = std::numeric_limits<std::int64_t>::min();
    const auto maximum = std::numeric_limits<std::int64_t>::max();
    const std::array entries{paged::BigintPairIndexEntry{{minimum, maximum}, 9},
                             paged::BigintPairIndexEntry{{-1, minimum}, 3},
                             paged::BigintPairIndexEntry{{-1, maximum}, 5}};
    auto left = take(paged::encode_bigint_pair_index_leaf(kLeaf, kDatabase, binding, entries));
    const std::array right_entries{paged::BigintPairIndexEntry{{0, minimum}, 2},
                                   paged::BigintPairIndexEntry{{maximum, maximum}, 7}};
    const auto right = take(paged::encode_bigint_pair_index_leaf(kRight, kDatabase, binding, right_entries));
    const std::array children{paged::BigintPairIndexChild{entries.front().key, kLeaf},
                              paged::BigintPairIndexChild{right_entries.front().key, kRight}};
    const auto root = take(paged::encode_bigint_pair_index_branch(kRoot, kDatabase, binding, 1, children));
    std::array<std::byte, 24 + 3 * (12 + 16)> expected{};
    put(expected, 0, binding.table_id);
    put(expected, 8, binding.schema_version);
    put(expected, 16, std::uint16_t{3});
    expected[19] = std::byte{13};
    put(expected, 20, std::uint16_t{3});
    put(expected, 22, std::uint16_t{2});
    for (std::size_t slot = 0; slot < entries.size(); ++slot) {
        const auto offset = 24 + 12 * slot;
        const auto key = 24 + 12 * entries.size() + 16 * slot;
        put(expected, offset, static_cast<std::uint16_t>(key));
        put(expected, offset + 2, std::uint16_t{16});
        put(expected, offset + 4, entries[slot].row_id);
        put(expected, key, std::bit_cast<std::uint64_t>(entries[slot].key[0]));
        put(expected, key + 8, std::bit_cast<std::uint64_t>(entries[slot].key[1]));
    }
    require(std::ranges::equal(expected, std::span{left}.subspan(paged::kPageHeaderBytes, expected.size())),
            "mode 3 body matches the independent little-endian tuple oracle");
    auto node = take(paged::PrimaryIndexView::open(left, kLeaf, kDatabase, binding));
    require(take(paged::read_bigint_pair_key(node.key(1))) == entries[1].key &&
                !node.matches(kLeaf, kDatabase, kBigint),
            "pair binding and borrowed bytes retain their owner");
    rejects(paged::PrimaryIndexView::open(left, kLeaf, kDatabase, kBigint), ErrorCode::corruption,
            "scalar reader rejects the tuple mode");
    auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) -> Result<void> {
        const auto* image = ref == kLeaf ? &left : ref == kRight ? &right : ref == kRoot ? &root : nullptr;
        if (!image || kind != paged::PageKind::index) {
            return std::unexpected(Error{ErrorCode::io, "unexpected pair page"});
        }
        std::ranges::copy(*image, bytes.begin());
        return {};
    };
    for (const auto& entry : entries) {
        require(take(paged::lookup_bigint_pair_index(kRoot, kDatabase, binding, entry.key, read)) ==
                    entry.row_id,
                "left tuple lookup matches exact signed coordinates");
    }
    for (const auto& entry : right_entries) {
        require(take(paged::lookup_bigint_pair_index(kRoot, kDatabase, binding, entry.key, read)) ==
                    entry.row_id,
                "right tuple lookup matches exact signed coordinates");
    }
    require(!take(paged::lookup_bigint_pair_index(kRoot, kDatabase, binding, {-1, 0}, read)),
            "tuple with an existing leading coordinate can be absent");
    rejects(paged::lookup_primary_index(kRoot, kDatabase, binding, Value{-1}, read),
            ErrorCode::invalid_argument, "scalar traversal cannot enter a pair index");
    auto duplicate = entries;
    duplicate[2].key = duplicate[1].key;
    rejects(paged::encode_bigint_pair_index_leaf(kLeaf, kDatabase, binding, duplicate), ErrorCode::constraint,
            "equal tuples cannot occupy separate leaf slots");
    for (const auto offset : {std::size_t{19}, std::size_t{20}, std::size_t{22}, std::size_t{26}}) {
        auto malformed =
            edit_payload(left, kLeaf, [&](std::span<std::byte> bytes) { bytes[offset] = std::byte{0}; });
        rejects(paged::PrimaryIndexView::open(malformed, kLeaf, kDatabase, binding), ErrorCode::corruption,
                "checked tuple parser rejects a resealed mode, degree or length mutation");
    }
    auto wrong_fence = entries;
    wrong_fence.front().key[1] = -1;
    left = take(paged::encode_bigint_pair_index_leaf(kLeaf, kDatabase, binding, wrong_fence));
    rejects(paged::lookup_bigint_pair_index(kRoot, kDatabase, binding, entries.front().key, read),
            ErrorCode::corruption, "checked branch fence disagrees with a resealed tuple child");
}

/// Checks that typed comparison is independent of little-endian byte order.
void bigint_wire_order() {
    const Value minimum{std::numeric_limits<std::int64_t>::min()};
    const Value minus_one{std::int64_t{-1}};
    const Value zero{std::int64_t{0}};
    const Value large{std::int64_t{256}};
    const std::array entries{paged::PrimaryIndexEntry{minimum, 17}, paged::PrimaryIndexEntry{minus_one, 4},
                             paged::PrimaryIndexEntry{zero, 9}, paged::PrimaryIndexEntry{large, 2}};
    const auto image = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, kBigint, entries));

    std::array<std::byte, 104> oracle{};
    put(oracle, 0, kBigint.table_id);
    put(oracle, 8, kBigint.schema_version);
    put(oracle, 16, std::uint16_t{4});
    oracle[19] = std::byte{1};
    put(oracle, 20, std::uint16_t{1});
    const std::array bits{0x8000000000000000ULL, 0xffffffffffffffffULL, 0ULL, 0x100ULL};
    for (std::size_t ordinal = 0; ordinal < entries.size(); ++ordinal) {
        const auto slot = 24 + ordinal * 12;
        const auto key = 72 + ordinal * 8;
        put(oracle, slot, static_cast<std::uint16_t>(key));
        put(oracle, slot + 2, std::uint16_t{8});
        put(oracle, slot + 4, entries[ordinal].row_id);
        put(oracle, key, bits[ordinal]);
    }
    require(image == take(paged::encode_page(paged::PageKind::index, kLeaf, kDatabase, oracle)),
            "BIGINT node matches independent little-endian fixture");
    const auto view = take(paged::PrimaryIndexView::open(image, kLeaf, kDatabase, kBigint));
    require(view.size() == entries.size() && view.height() == 0 && !view.child(0) && !view.row_id(4),
            "leaf exposes each bound ordinal and its role");
    for (std::size_t ordinal = 0; ordinal < entries.size(); ++ordinal) {
        require(take(paged::decode_primary_key(SqlType::bigint, view.key(ordinal).inline_bytes)) ==
                        entries[ordinal].key.get() &&
                    view.row_id(ordinal) == entries[ordinal].row_id &&
                    take(view.locate(view.key(ordinal).inline_bytes)) == ordinal,
                "leaf round trips signed identity and resolves each key");
    }
    require(take(paged::compare_primary_keys(SqlType::bigint, minimum, minus_one)) < 0 &&
                take(paged::compare_primary_keys(SqlType::bigint, zero, large)) < 0,
            "typed comparison is independent of little-endian byte order");

    const std::array duplicate{paged::PrimaryIndexEntry{zero, 1}, paged::PrimaryIndexEntry{zero, 2}};
    const std::array descending{paged::PrimaryIndexEntry{large, 1}, paged::PrimaryIndexEntry{zero, 2}};
    rejects(paged::encode_primary_index_leaf(kLeaf, kDatabase, kBigint, duplicate), ErrorCode::constraint,
            "duplicate leaf keys are constraint failures");
    rejects(paged::encode_primary_index_leaf(kLeaf, kDatabase, kBigint, descending),
            ErrorCode::invalid_argument, "descending leaf input is refused");
    rejects(paged::primary_key_size(SqlType::bigint, Value{}), ErrorCode::invalid_argument,
            "NULL is excluded from a primary index");
    rejects(paged::compare_primary_keys(SqlType::bigint, zero, Value{0.0}), ErrorCode::invalid_argument,
            "the index comparator has one admitted type");
}

/// Compare the native predicate, scalar predicate and ordinary checked view over both fixed geometries.
void fixed_bigint_slot_validation() {
    namespace detail = glifistore::storage::detail;
    constexpr std::size_t key_bytes = sizeof(std::int64_t);
    constexpr auto header_bytes = paged::kPrimaryIndexHeaderBytes;
    const auto validate = [](std::span<const std::byte> body, std::size_t count, bool leaf, bool expected) {
        require(detail::validate_primary_bigint_slots(body, count, leaf, kRoot) == expected &&
                    detail::validate_primary_bigint_slots_scalar(body, count, leaf, kRoot) == expected,
                "native and scalar fixed-coordinate predicates agree");
    };
    for (const bool leaf : {true, false}) {
        const auto slot_bytes =
            leaf ? paged::kPrimaryIndexLeafSlotBytes : paged::kPrimaryIndexBranchSlotBytes;
        const auto capacity = (paged::kPagePayloadBytes - header_bytes) / (slot_bytes + key_bytes);
        const std::array counts{std::size_t{2},  std::size_t{3}, std::size_t{4},
                                std::size_t{5},  std::size_t{8}, std::size_t{9},
                                std::size_t{10}, capacity - 1,   capacity};
        for (const auto count : counts) {
            const auto key_offset = header_bytes + count * slot_bytes;
            // Deliberately offset the complete logical body by one byte from the backing allocation.
            std::vector<std::byte> storage(1 + key_offset + count * key_bytes);
            const auto body = std::span{storage}.subspan(1);
            put(body, 0, kBigint.table_id);
            put(body, 8, kBigint.schema_version);
            put(body, 16, static_cast<std::uint16_t>(count));
            put(body, 18, static_cast<std::uint8_t>(!leaf));
            put(body, 19, std::uint8_t{1});
            put(body, 20, std::uint16_t{1});
            for (std::size_t index = 0; index < count; ++index) {
                const auto slot = header_bytes + index * slot_bytes;
                const auto key = key_offset + index * key_bytes;
                const auto signed_value = index == 0           ? std::numeric_limits<std::int64_t>::min()
                                          : index + 1 == count ? std::numeric_limits<std::int64_t>::max()
                                                               : static_cast<std::int64_t>(index) -
                                                                     static_cast<std::int64_t>(count / 2);
                put(body, slot, static_cast<std::uint16_t>(key));
                put(body, slot + 2, std::uint16_t{8});
                put(body, slot + 4,
                    leaf ? std::numeric_limits<std::uint64_t>::max() - index : paged::kMaxPageId - index);
                if (!leaf) {
                    put(body, slot + 12, index % 2 == 0 ? kRoot.birth : std::uint64_t{1});
                }
                put(body, key, std::bit_cast<std::uint64_t>(signed_value));
            }
            validate(body, count, leaf, true);
            const auto image = take(paged::encode_page(paged::PageKind::index, kRoot, kDatabase, body));
            const auto view = take(paged::PrimaryIndexView::open(image, kRoot, kDatabase, kBigint));
            require(view.size() == count, "fixed predicate lends the complete original checked view");
            for (std::size_t index = 0; index < count; ++index) {
                require(take(view.locate(view.key(index).inline_bytes)) == index,
                        "direct signed search returns each exact signed-domain key");
            }
            std::array<std::byte, key_bytes> gap{};
            put(gap, 0, std::bit_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::min() + 1));
            require(take(view.locate(gap)) ==
                        (leaf ? std::optional<std::size_t>{} : std::optional<std::size_t>{0}),
                    "direct BIGINT search preserves a leaf miss and branch lower fence");

            const auto reject = [&](std::size_t offset, std::uint64_t value, std::size_t width,
                                    std::string_view expected) {
                const std::vector<std::byte> old(body.begin() + static_cast<std::ptrdiff_t>(offset),
                                                 body.begin() + static_cast<std::ptrdiff_t>(offset + width));
                for (std::size_t byte = 0; byte < width; ++byte) {
                    body[offset + byte] = static_cast<std::byte>(value & 255U);
                    value >>= 8U;
                }
                validate(body, count, leaf, false);
                const auto damaged = take(paged::encode_page(paged::PageKind::index, kRoot, kDatabase, body));
                const auto result = paged::PrimaryIndexView::open(damaged, kRoot, kDatabase, kBigint);
                require(!result && result.error().code == ErrorCode::corruption &&
                            result.error().message == expected,
                        "declined fixed-coordinate proof preserves the original exact diagnostic");
                std::ranges::copy(old, body.begin() + static_cast<std::ptrdiff_t>(offset));
            };
            const std::array positions{std::size_t{0}, std::size_t{1}, std::min<std::size_t>(count - 1, 4),
                                       count / 2, count - 1};
            for (const auto index : positions) {
                const auto slot = header_bytes + index * slot_bytes;
                reject(slot, 0, 2, "invalid paged primary index slot extent");
                reject(slot + 2, 7, 2, "invalid paged primary index key value");
                reject(slot + 4, 0, 8, "invalid paged primary index slot target");
                if (!leaf) {
                    reject(slot + 4, kRoot.id, 8, "invalid paged primary index slot target");
                    reject(slot + 4, paged::kMaxPageId + 1, 8, "invalid paged primary index slot target");
                    reject(slot + 12, 0, 8, "invalid paged primary index slot target");
                    reject(slot + 12, kRoot.birth + 1, 8, "invalid paged primary index slot target");
                }
                if (index != 0) {
                    reject(key_offset + index * key_bytes,
                           std::bit_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::min()), key_bytes,
                           "invalid paged primary index key order");
                }
            }
            validate(body.first(body.size() - 1), count, leaf, false);
            validate(body, std::numeric_limits<std::size_t>::max(), leaf, false);
            const auto competing = edit_payload(image, kRoot, [&](std::span<std::byte> bytes) {
                put(bytes, header_bytes + 4, std::uint64_t{0});
                put(bytes, header_bytes + (count - 1) * slot_bytes, std::uint16_t{0});
            });
            const auto first = paged::PrimaryIndexView::open(competing, kRoot, kDatabase, kBigint);
            require(!first && first.error().message == "invalid paged primary index slot target",
                    "an earlier target error precedes a later slot extent error");
        }
    }

    // Empty and single-key controls retain the original absence and signed minimum semantics.
    validate({}, 0, true, false);
    const Value minimum{std::numeric_limits<std::int64_t>::min()};
    const std::array entry{paged::PrimaryIndexEntry{minimum, 1}};
    const auto image = take(paged::encode_primary_index_leaf(kRoot, kDatabase, kBigint, entry));
    const auto extent = take(paged::decode_page(image)).payload_size;
    validate(std::span{image}.subspan(paged::kPageHeaderBytes, extent), 1, true, true);
}

/// Direct planner coordinates preserve the generic BIGINT encoder's complete bytes and first failure.
void typed_bigint_image_equivalence() {
    const auto equivalent = [](const Result<paged::PageImage>& original,
                               const Result<paged::PageImage>& typed) {
        require(original.has_value() == typed.has_value(), "typed and generic image admission agree");
        if (original) {
            require(*original == *typed, "typed planner emits byte-identical complete page images");
        } else {
            require(original.error().code == typed.error().code &&
                        original.error().message == typed.error().message &&
                        original.error().offset == typed.error().offset,
                    "typed and generic first image rejection agree");
        }
    };
    const auto leaf = [&](std::span<const paged::BigintPrimaryIndexEntry> entries) {
        std::vector<Value> values;
        std::vector<paged::PrimaryIndexEntry> generic;
        values.reserve(entries.size());
        generic.reserve(entries.size());
        for (const auto& entry : entries) {
            values.emplace_back(entry.key);
            generic.push_back({std::cref(values.back()), entry.row_id});
        }
        equivalent(paged::encode_primary_index_leaf(kRoot, kDatabase, kBigint, generic),
                   paged::encode_bigint_primary_index_leaf(kRoot, kDatabase, kBigint, entries));
    };
    const auto branch = [&](std::span<const paged::BigintPrimaryIndexChild> entries, std::uint8_t height) {
        std::vector<Value> values;
        std::vector<paged::PrimaryIndexChild> generic;
        values.reserve(entries.size());
        generic.reserve(entries.size());
        for (const auto& entry : entries) {
            values.emplace_back(entry.minimum);
            generic.push_back({std::cref(values.back()), entry.ref});
        }
        equivalent(paged::encode_primary_index_branch(kRoot, kDatabase, kBigint, height, generic),
                   paged::encode_bigint_primary_index_branch(kRoot, kDatabase, kBigint, height, entries));
    };
    std::vector<paged::BigintPrimaryIndexEntry> rows;
    rows.reserve(paged::kMaxBigintPrimaryIndexLeafEntries + 1);
    for (std::size_t index = 0; index <= paged::kMaxBigintPrimaryIndexLeafEntries; ++index) {
        const auto key =
            index == 0 ? std::numeric_limits<std::int64_t>::min() : static_cast<std::int64_t>(index) - 500;
        rows.push_back({key, std::numeric_limits<std::uint64_t>::max() - index});
    }
    leaf({});
    leaf(std::span{rows}.first(1));
    leaf(std::span{rows}.first(paged::kMaxBigintPrimaryIndexLeafEntries / 2));
    rows[paged::kMaxBigintPrimaryIndexLeafEntries - 1].key = std::numeric_limits<std::int64_t>::max() - 1;
    rows.back().key = std::numeric_limits<std::int64_t>::max();
    leaf(std::span{rows}.first(paged::kMaxBigintPrimaryIndexLeafEntries));
    leaf(rows); // Fits the slot extent but exhausts the packed key extent.
    rows.back().row_id = 0;
    leaf(rows); // Last target rejection must precede the exhausted key extent.
    rows.back().row_id = 1;
    rows[1].key = rows[0].key;
    leaf(rows); // First duplicate wins even though the final image could not fit.
    rows[1].row_id = 0;
    leaf(rows); // Target rejection wins over the duplicate within the same entry.
    rows[1].row_id = 2;
    rows[1].key = -1;
    rows[2].key = -2;
    leaf(rows);

    std::vector<paged::BigintPrimaryIndexChild> children;
    children.reserve(paged::kMaxBigintPrimaryIndexBranchEntries + 1);
    for (std::size_t index = 0; index <= paged::kMaxBigintPrimaryIndexBranchEntries; ++index) {
        const auto key =
            index == 0 ? std::numeric_limits<std::int64_t>::min() : static_cast<std::int64_t>(index) - 300;
        children.push_back({key, {paged::kMaxPageId - index, kRoot.birth - index % 2}});
    }
    branch({}, 1);
    branch(std::span{children}.first(1), 1);
    branch(std::span{children}.first(2), 1);
    branch(std::span{children}.first(paged::kMaxBigintPrimaryIndexBranchEntries / 2), 2);
    children[paged::kMaxBigintPrimaryIndexBranchEntries - 1].minimum =
        std::numeric_limits<std::int64_t>::max() - 1;
    children.back().minimum = std::numeric_limits<std::int64_t>::max();
    branch(std::span{children}.first(paged::kMaxBigintPrimaryIndexBranchEntries),
           paged::kMaxPrimaryIndexHeight);
    branch(children, 1);
    branch(children, 0);
    branch(children, paged::kMaxPrimaryIndexHeight + 1);
    children.back().ref = kRoot;
    branch(children, 1);
    children.back().ref = {1, 1};
    children[1].minimum = children[0].minimum;
    branch(children, 1);
    children[1].ref.birth = kRoot.birth + 1;
    branch(children, 1);
}

/// Checks that TEXT uses full unsigned byte ordering with prefixes, NUL and non-ASCII bytes.
void real_text_and_boolean() {
    auto binding = kBigint;
    binding.key_type = SqlType::real;
    const Value negative{-50.5};
    const Value minus_zero{-0.0};
    const Value positive_zero{0.0};
    const Value smallest{std::numeric_limits<double>::denorm_min()};
    const std::array reals{paged::PrimaryIndexEntry{negative, 1}, paged::PrimaryIndexEntry{minus_zero, 2},
                           paged::PrimaryIndexEntry{smallest, 3}};
    const auto real_image = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, reals));
    const auto real = take(paged::PrimaryIndexView::open(real_image, kLeaf, kDatabase, binding));
    require(take(paged::decode_primary_key(SqlType::real, real.key(0).inline_bytes)) == negative &&
                take(paged::decode_primary_key(SqlType::real, real.key(2).inline_bytes)) == smallest &&
                std::ranges::all_of(real.key(1).inline_bytes,
                                    [](std::byte byte) { return byte == std::byte{0}; }),
            "finite REAL preserves binary64 values and canonicalizes signed zero");
    require(take(paged::compare_primary_keys(SqlType::real, minus_zero, positive_zero)) == 0,
            "both signed zero inputs compare equal");
    const std::array real_duplicate{paged::PrimaryIndexEntry{minus_zero, 1},
                                    paged::PrimaryIndexEntry{positive_zero, 2}};
    rejects(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, real_duplicate),
            ErrorCode::constraint, "REAL zeros contend for the same key");
    rejects(paged::primary_key_size(SqlType::real, Value{std::numeric_limits<double>::infinity()}),
            ErrorCode::invalid_argument, "infinite key is refused");
    rejects(paged::primary_key_size(SqlType::real, Value{std::numeric_limits<double>::quiet_NaN()}),
            ErrorCode::invalid_argument, "NaN key is refused");

    auto bad_zero = edit_payload(real_image, kLeaf,
                                 [](std::span<std::byte> body) { body[24 + 3 * 12 + 15] = std::byte{0x80}; });
    rejects(paged::PrimaryIndexView::open(bad_zero, kLeaf, kDatabase, binding), ErrorCode::corruption,
            "negative zero on disk is noncanonical despite correct checksums");

    binding.key_type = SqlType::text;
    const Value empty{std::string{}};
    const Value prefix{std::string{"a"}};
    const Value embedded{std::string{"a\0", 2}};
    const Value high{std::string{"\x80"}};
    const std::array text{paged::PrimaryIndexEntry{empty, 1}, paged::PrimaryIndexEntry{prefix, 2},
                          paged::PrimaryIndexEntry{embedded, 3}, paged::PrimaryIndexEntry{high, 4}};
    const auto text_image = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, text));
    const auto view = take(paged::PrimaryIndexView::open(text_image, kLeaf, kDatabase, binding));
    require(view.key(0).inline_bytes.empty() &&
                take(paged::decode_primary_key(SqlType::text, view.key(2).inline_bytes)) == embedded &&
                take(view.locate(view.key(3).inline_bytes)) == 3 &&
                take(paged::compare_primary_keys(SqlType::text, prefix, embedded)) < 0 &&
                take(paged::compare_primary_keys(SqlType::text, embedded, high)) < 0,
            "TEXT uses full unsigned byte ordering with prefixes, NUL and non-ASCII bytes");

    binding.key_type = SqlType::boolean;
    const Value false_value{false};
    const Value true_value{true};
    const std::array bools{paged::PrimaryIndexEntry{false_value, 2}, paged::PrimaryIndexEntry{true_value, 1}};
    const auto bool_image = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, bools));
    const auto boolean = take(paged::PrimaryIndexView::open(bool_image, kLeaf, kDatabase, binding));
    require(boolean.key(0).inline_bytes.front() == std::byte{0} &&
                boolean.key(1).inline_bytes.front() == std::byte{1} &&
                take(paged::decode_primary_key(SqlType::boolean, boolean.key(1).inline_bytes)) ==
                    true_value &&
                take(paged::compare_primary_keys(SqlType::boolean, false_value, true_value)) < 0,
            "BOOLEAN bytes and SQL order agree");
    const std::array bad_boolean{std::byte{2}};
    rejects(boolean.locate(bad_boolean), ErrorCode::invalid_argument, "bad encoded probe is refused");
    rejects(paged::decode_primary_key(SqlType::boolean, bad_boolean), ErrorCode::corruption,
            "noncanonical stored BOOLEAN is corrupt");
}

/// Checks temporal page keys use stable codes, signed little-endian bytes and scalar order.
void temporal_and_decimal_order() {
    using glifistore::Date;
    using glifistore::Decimal;
    using glifistore::Timestamp;

    auto binding = kBigint;
    const auto signed_temporal = [&](SqlType type, std::byte tag, std::size_t width, Value before,
                                     Value epoch) {
        binding.key_type = type;
        const std::array keys{paged::PrimaryIndexEntry{before, 10}, paged::PrimaryIndexEntry{epoch, 20}};
        const auto image = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, keys));
        const auto view = take(paged::PrimaryIndexView::open(image, kLeaf, kDatabase, binding));
        require(image[paged::kPageHeaderBytes + 19] == tag && view.key(0).inline_bytes.size() == width &&
                    std::ranges::all_of(view.key(0).inline_bytes,
                                        [](std::byte byte) { return byte == std::byte{0xff}; }) &&
                    take(paged::decode_primary_key(type, view.key(0).inline_bytes)) == before &&
                    take(paged::compare_primary_keys(type, before, epoch)) < 0 &&
                    take(view.locate(view.key(1).inline_bytes)) == 1,
                "temporal page keys use stable codes, signed little-endian bytes and scalar order");
        std::array<std::byte, 8> out_of_range{};
        out_of_range[width - 1] = std::byte{0x80};
        rejects(paged::decode_primary_key(type, std::span(out_of_range).first(width)), ErrorCode::corruption,
                "temporal key rejects an out-of-range signed endpoint");
    };
    signed_temporal(SqlType::date, std::byte{5}, 4, take(Date::from_days(-1)), Date{});
    signed_temporal(SqlType::timestamp, std::byte{6}, 8, take(Timestamp::from_microseconds(-1)), Timestamp{});

    binding.key_type = SqlType::decimal;
    const Value negative = take(Decimal::from_parts(-1200, 3));
    const Value positive = take(Decimal::from_parts(1200, 3));
    const Value same = take(Decimal::from_parts(120, 2));
    const std::array keys{paged::PrimaryIndexEntry{negative, 1}, paged::PrimaryIndexEntry{positive, 2}};
    const auto image = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, keys));
    const auto view = take(paged::PrimaryIndexView::open(image, kLeaf, kDatabase, binding));
    constexpr std::array<std::uint8_t, 9> negative_wire{0xf4, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 1};
    require(image[paged::kPageHeaderBytes + 19] == std::byte{7} &&
                std::ranges::equal(view.key(0).inline_bytes, std::as_bytes(std::span(negative_wire))) &&
                take(paged::decode_primary_key(SqlType::decimal, view.key(0).inline_bytes)) == negative &&
                take(paged::compare_primary_keys(SqlType::decimal, positive, same)) == 0,
            "decimal index keys remove trailing zeros and compare exact numeric values");
    const std::array duplicate{paged::PrimaryIndexEntry{positive, 1}, paged::PrimaryIndexEntry{same, 2}};
    rejects(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, duplicate), ErrorCode::constraint,
            "different decimal scales identify the same primary key");
    constexpr std::array<std::uint8_t, 9> redundant_scale{120, 0, 0, 0, 0, 0, 0, 0, 2};
    rejects(paged::decode_primary_key(SqlType::decimal, std::as_bytes(std::span(redundant_scale))),
            ErrorCode::corruption, "stored decimal keys require a reduced coefficient and scale");
}

/// Checks new paged key tags, bytes and signed coordinate order agree.
void time_and_interval_key_order() {
    using namespace glifistore;
    const auto verify_key = [](SqlType type, std::byte tag, const Value& first, const Value& second,
                               const std::array<std::uint8_t, 8>& expected) {
        auto binding = kBigint;
        binding.key_type = type;
        const std::array keys{paged::PrimaryIndexEntry{first, 10}, paged::PrimaryIndexEntry{second, 20}};
        const auto image = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, keys));
        const auto view = take(paged::PrimaryIndexView::open(image, kLeaf, kDatabase, binding));
        require(image[paged::kPageHeaderBytes + 19] == tag &&
                    std::ranges::equal(view.key(0).inline_bytes, std::as_bytes(std::span(expected))) &&
                    take(paged::decode_primary_key(type, view.key(0).inline_bytes)) == first &&
                    take(paged::compare_primary_keys(type, first, second)) < 0 &&
                    take(view.locate(view.key(1).inline_bytes)) == 1,
                "new paged key tags, bytes and signed coordinate order agree");
        constexpr std::array invalid{std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0},
                                     std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0x80}};
        rejects(paged::decode_primary_key(type, invalid), ErrorCode::corruption,
                "minimum signed key coordinate lies outside every new domain");
        rejects(paged::decode_primary_key(type, view.key(0).inline_bytes.first(7)), ErrorCode::corruption,
                "each new scalar requires an exact eight-byte key");
    };
    constexpr std::array<std::uint8_t, 8> clock_bytes{0xff};
    constexpr std::array<std::uint8_t, 8> negative_one_bytes{0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    verify_key(SqlType::time, std::byte{8}, take(Time::from_coordinate(255)),
               take(Time::from_coordinate(256)), clock_bytes);
    verify_key(SqlType::time_with_zone, std::byte{9}, take(TimeWithZone::from_coordinate(255)),
               take(TimeWithZone::from_coordinate(256)), clock_bytes);
    verify_key(SqlType::timestamp_with_zone, std::byte{10}, take(TimestampWithZone::from_coordinate(-1)),
               TimestampWithZone{}, negative_one_bytes);
    verify_key(SqlType::year_month_interval, std::byte{11}, take(YearMonthInterval::from_coordinate(-1)),
               YearMonthInterval{}, negative_one_bytes);
    verify_key(SqlType::day_time_interval, std::byte{12}, take(DayTimeInterval::from_coordinate(-1)),
               DayTimeInterval{}, negative_one_bytes);

    const auto verify_equivalent = [](SqlType type, const Value& first, const Value& second) {
        auto binding = kBigint;
        binding.key_type = type;
        require(take(paged::compare_primary_keys(type, first, second)) == 0,
                "equivalent numeric offsets compare as the same paged key");
        const std::array duplicate{paged::PrimaryIndexEntry{first, 1}, paged::PrimaryIndexEntry{second, 2}};
        rejects(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, duplicate), ErrorCode::constraint,
                "offset spelling cannot bypass primary-key uniqueness");
    };
    verify_equivalent(SqlType::time_with_zone, take(TimeWithZone::parse("01:00:00+01:00")), TimeWithZone{});
    verify_equivalent(SqlType::timestamp_with_zone,
                      take(TimestampWithZone::parse("1970-01-01 01:00:00+01:00")), TimestampWithZone{});
}

/// Checks four maximum TEXT fences and incarnations fill the page.
void capacity_and_node_checks() {
    constexpr paged::PrimaryIndexBinding binding{kBigint.table_id, kBigint.schema_version, SqlType::text};
    const Value text_a{std::string(paged::kMaxInlinePrimaryKeyBytes, 'a')};
    const Value text_b{std::string(paged::kMaxInlinePrimaryKeyBytes, 'b')};
    const Value text_c{std::string(paged::kMaxInlinePrimaryKeyBytes, 'c')};
    const Value text_d{std::string(paged::kMaxInlinePrimaryKeyBytes, 'd')};
    const Value text_e{std::string(paged::kMaxInlinePrimaryKeyBytes, 'e')};
    const Value oversized{std::string(paged::kMaxPrimaryKeyBytes + 1, 'f')};

    const std::array children{
        paged::PrimaryIndexChild{text_a, {101, 2}}, paged::PrimaryIndexChild{text_b, {102, 3}},
        paged::PrimaryIndexChild{text_c, {103, 4}}, paged::PrimaryIndexChild{text_d, {104, 5}},
        paged::PrimaryIndexChild{text_e, {105, 6}}};
    const auto image = take(
        paged::encode_primary_index_branch(kRoot, kDatabase, binding, 1, std::span(children).first<4>()));
    const auto view = take(paged::PrimaryIndexView::open(image, kRoot, kDatabase, binding));
    require(view.child(3) == children[3].page && !view.child(4) && !view.row_id(0) &&
                view.key(3).inline_bytes.size() == 4054 &&
                take(paged::decode_page(image)).payload_size == paged::kPagePayloadBytes,
            "four maximum TEXT fences and incarnations fill the page");
    rejects(paged::encode_primary_index_branch(kRoot, kDatabase, binding, 1, children), ErrorCode::limit,
            "branch rejects excess encoded extent");
    rejects(paged::primary_key_size(SqlType::text, oversized), ErrorCode::limit,
            "oversize admission is observable independently from a page");
    const std::array over_leaf{paged::PrimaryIndexEntry{oversized, 1}};
    rejects(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, over_leaf), ErrorCode::limit,
            "leaf reports oversize without truncation");

    auto other = binding;
    ++other.schema_version;
    rejects(paged::PrimaryIndexView::open(image, kRoot, kDatabase, other), ErrorCode::corruption,
            "wrong schema binding is refused");
    rejects(paged::PrimaryIndexView::open(image, {kRoot.id, kRoot.birth - 1}, kDatabase, binding),
            ErrorCode::corruption, "wrong reference birth is refused");
    const auto wrong_version =
        edit_payload(image, kRoot, [](std::span<std::byte> body) { put(body, 20, std::uint16_t{3}); });
    rejects(paged::PrimaryIndexView::open(wrong_version, kRoot, kDatabase, binding), ErrorCode::corruption,
            "an unknown comparator version is never interpreted");
    const auto wrong_offset =
        edit_payload(image, kRoot, [](std::span<std::byte> body) { put(body, 24, std::uint16_t{105}); });
    rejects(paged::PrimaryIndexView::open(wrong_offset, kRoot, kDatabase, binding), ErrorCode::corruption,
            "slot extents must start directly after the slots");
    const auto future_child =
        edit_payload(image, kRoot, [](std::span<std::byte> body) { put(body, 36, kRoot.birth + 1); });
    rejects(paged::PrimaryIndexView::open(future_child, kRoot, kDatabase, binding), ErrorCode::corruption,
            "future child birth is corruption");
    const auto self_child =
        edit_payload(image, kRoot, [](std::span<std::byte> body) { put(body, 28, kRoot.id); });
    rejects(paged::PrimaryIndexView::open(self_child, kRoot, kDatabase, binding), ErrorCode::corruption,
            "a self alias is corruption");
}

/// Checks admission and packing agree for full-width borrowed keys.
void full_width_text() {
    constexpr paged::PrimaryIndexBinding binding{kBigint.table_id, kBigint.schema_version, SqlType::text, 7};
    constexpr paged::PrimaryIndexOverflow left_owner{17, {1000, 6}};
    constexpr paged::PrimaryIndexOverflow right_owner{29, {2000, 7}};
    auto left_text = std::string(paged::kMaxPrimaryKeyBytes, 'x');
    left_text.back() = '\0';
    auto right_text = left_text;
    right_text.back() = '\x80';
    const Value left{std::move(left_text)};
    const Value right{std::move(right_text)};
    const Value inline_prefix{std::string{"x"}};
    require(take(paged::primary_key_size(SqlType::text, left)) == 1'048'576 &&
                take(paged::primary_index_key_extent(SqlType::text, left)) == 28 &&
                take(paged::primary_index_key_extent(SqlType::text, inline_prefix)) == 1 &&
                take(paged::compare_primary_keys(SqlType::text, left, right)) < 0,
            "admission and packing agree for full-width borrowed keys");

    struct FixturePage {
        paged::PageRef ref;
        paged::PageKind kind;
        paged::PageImage image;
    };

    std::vector<FixturePage> pages;
    auto add_overflow = [&](const Value& value, paged::PrimaryIndexOverflow placement) {
        const auto text = std::span(std::get<std::string>(value));
        const auto bytes = std::as_bytes(text);
        const paged::OverflowOwner owner{binding.table_id, placement.row_id, binding.key_column,
                                         bytes.size()};
        std::vector<paged::PageRef> chunks;
        for (std::size_t offset = 0; offset < bytes.size(); offset += paged::kOverflowChunkBytes) {
            const auto part =
                bytes.subspan(offset, std::min(paged::kOverflowChunkBytes, bytes.size() - offset));
            const paged::PageRef ref{placement.index.id + chunks.size() + 1, placement.index.birth};
            pages.push_back({ref, paged::PageKind::overflow_chunk,
                             take(paged::encode_overflow_chunk(
                                 ref, kDatabase, owner, static_cast<std::uint32_t>(chunks.size()), part))});
            chunks.push_back(ref);
        }
        pages.push_back({placement.index, paged::PageKind::overflow_index,
                         take(paged::encode_overflow_index(placement.index, kDatabase, owner, chunks))});
        require(chunks.size() == 65, "1 MiB spans exactly 65 chunks");
        return chunks.back();
    };
    static_cast<void>(add_overflow(left, left_owner));
    const auto right_tail = add_overflow(right, right_owner);

    const std::array left_entries{paged::PrimaryIndexEntry{left, left_owner.row_id, left_owner}};
    const std::array right_entries{paged::PrimaryIndexEntry{right, right_owner.row_id, right_owner}};
    const auto left_image = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, left_entries));
    const auto right_image =
        take(paged::encode_primary_index_leaf(kRight, kDatabase, binding, right_entries));
    const std::array children{paged::PrimaryIndexChild{left, kLeaf, left_owner},
                              paged::PrimaryIndexChild{right, kRight, right_owner}};
    const auto root = take(paged::encode_primary_index_branch(kRoot, kDatabase, binding, 1, children));
    pages.push_back({kLeaf, paged::PageKind::index, left_image});
    pages.push_back({kRight, paged::PageKind::index, right_image});
    pages.push_back({kRoot, paged::PageKind::index, root});

    std::optional<paged::PageRef> missing;
    std::size_t chunk_reads{};
    const paged::PrimaryIndexPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                     std::span<std::byte> output) -> Result<void> {
        const auto found = std::ranges::find(pages, ref, &FixturePage::ref);
        if (missing == ref || found == pages.end() || found->kind != kind) {
            return std::unexpected(Error{ErrorCode::io, "missing TEXT test page"});
        }
        chunk_reads += kind == paged::PageKind::overflow_chunk ? 1U : 0U;
        std::ranges::copy(found->image, output.begin());
        return {};
    };

    std::array<std::byte, 64> oracle{};
    put(oracle, 0, binding.table_id);
    put(oracle, 8, binding.schema_version);
    put(oracle, 16, std::uint16_t{1});
    oracle[19] = std::byte{3};
    put(oracle, 20, std::uint16_t{2});
    put(oracle, 22, std::uint16_t{7});
    put(oracle, 24, std::uint16_t{36});
    put(oracle, 26, std::uint16_t{65'535});
    put(oracle, 28, left_owner.row_id);
    put(oracle, 36, std::uint32_t{1'048'576});
    put(oracle, 40, left_owner.row_id);
    put(oracle, 48, left_owner.index.id);
    put(oracle, 56, left_owner.index.birth);
    require(left_image == take(paged::encode_page(paged::PageKind::index, kLeaf, kDatabase, oracle)),
            "external slot has an independent canonical little-endian fixture");

    const auto branch = take(paged::PrimaryIndexView::open(root, kRoot, kDatabase, binding, reader));
    require(chunk_reads == 130, "branch order distinguishes keys only in the final chunk");
    const auto decoded = branch.key(1);
    require(decoded.external && decoded.external->owner == right_owner &&
                take(paged::read_primary_index_key(decoded, kDatabase, binding, reader)) == right,
            "branch reuses its row's overflow identity and reconstructs every stored byte");
    const auto probe_bytes = std::as_bytes(std::span(std::get<std::string>(right)));
    const paged::PrimaryIndexKeyView shared_prefix{probe_bytes.first(paged::kOverflowChunkBytes + 1)};
    require(take(paged::compare_primary_index_keys(decoded, shared_prefix, kDatabase, binding, reader)) > 0,
            "length decides after a streamed equal prefix crossing a chunk boundary");
    const std::array early_difference{std::byte{'y'}};
    const auto reads_before = chunk_reads;
    require(take(paged::compare_primary_index_keys(decoded, {early_difference}, kDatabase, binding, reader)) <
                    0 &&
                chunk_reads == reads_before + 1,
            "an early differing byte needs only the first chunk");
    require(take(paged::lookup_primary_index(kRoot, kDatabase, binding, left, reader)) == left_owner.row_id &&
                take(paged::lookup_primary_index(kRoot, kDatabase, binding, right, reader)) ==
                    right_owner.row_id &&
                !take(paged::lookup_primary_index(kRoot, kDatabase, binding, inline_prefix, reader)),
            "typed lookup reaches each long key and reports a strict prefix as absent");

    const std::array mixed{paged::PrimaryIndexEntry{inline_prefix, 4}, left_entries.front()};
    const auto mixed_image = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, mixed));
    const auto mixed_view =
        take(paged::PrimaryIndexView::open(mixed_image, kLeaf, kDatabase, binding, reader));
    require(!mixed_view.key(0).external && mixed_view.key(1).external,
            "mixed leaf retains inline and external slot types");

    auto wrong_binding = binding;
    ++wrong_binding.key_column;
    rejects(paged::PrimaryIndexView::open(root, kRoot, kDatabase, wrong_binding, reader),
            ErrorCode::corruption, "an external node is bound to the schema's primary column");
    rejects(paged::PrimaryIndexView::open(root, kRoot, kDatabase, binding), ErrorCode::invalid_argument,
            "external ordering requires an admitted snapshot reader");
    const std::array missing_placement{paged::PrimaryIndexEntry{left, left_owner.row_id}};
    rejects(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, missing_placement),
            ErrorCode::invalid_argument, "external placement is mandatory for a long key");
    auto wrong_owner =
        edit_payload(left_image, kLeaf, [](std::span<std::byte> body) { put(body, 40, std::uint64_t{91}); });
    rejects(paged::PrimaryIndexView::open(wrong_owner, kLeaf, kDatabase, binding, reader),
            ErrorCode::corruption, "leaf owner identity must match its row");
    const auto short_external = edit_payload(left_image, kLeaf, [](std::span<std::byte> body) {
        put(body, 36, static_cast<std::uint32_t>(paged::kMaxInlinePrimaryKeyBytes));
    });
    rejects(paged::PrimaryIndexView::open(short_external, kLeaf, kDatabase, binding, reader),
            ErrorCode::corruption, "a key fitting inline cannot claim the external slot");
    auto wrong_child_owner =
        edit_payload(root, kRoot, [](std::span<std::byte> body) { put(body, 68, std::uint64_t{91}); });
    rejects(paged::PrimaryIndexView::open(wrong_child_owner, kRoot, kDatabase, binding, reader),
            ErrorCode::corruption, "branch streams check the overflow index's bound owner");
    missing = right_tail;
    rejects(paged::lookup_primary_index(kRoot, kDatabase, binding, right, reader), ErrorCode::io,
            "a decisive missing tail fails instead of producing an absence or match");
    rejects(paged::read_primary_index_key(decoded, kDatabase, binding, reader), ErrorCode::io,
            "full verification reads the decisive tail");
}

/// Checks that the reader receives the exact incarnation and preserves failure.
void point_lookup() {
    const Value minus_nine{std::int64_t{-9}};
    const Value minus_four{std::int64_t{-4}};
    const Value two{std::int64_t{2}};
    const Value large{std::int64_t{300}};
    const std::array left_entries{paged::PrimaryIndexEntry{minus_nine, 17},
                                  paged::PrimaryIndexEntry{minus_four, 9}};
    const std::array right_entries{paged::PrimaryIndexEntry{two, 4}, paged::PrimaryIndexEntry{large, 3}};
    const auto left = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, kBigint, left_entries));
    const auto right = take(paged::encode_primary_index_leaf(kRight, kDatabase, kBigint, right_entries));
    const std::array children{paged::PrimaryIndexChild{minus_nine, kLeaf},
                              paged::PrimaryIndexChild{two, kRight}};
    auto root = take(paged::encode_primary_index_branch(kRoot, kDatabase, kBigint, 1, children));
    const paged::PageImage* left_page = &left;
    std::size_t reads = 0;
    auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> output) -> Result<void> {
        require(kind == paged::PageKind::index && output.size() == paged::kPageBytes,
                "reader's expected role");
        ++reads;
        if (ref == kRoot) {
            std::ranges::copy(root, output.begin());
        } else if (ref == kLeaf) {
            std::ranges::copy(*left_page, output.begin());
        } else if (ref == kRight) {
            std::ranges::copy(right, output.begin());
        } else {
            return std::unexpected(Error{ErrorCode::io, "missing test node"});
        }
        return {};
    };
    auto lookup = [&](const Value& key) {
        return paged::lookup_primary_index(kRoot, kDatabase, kBigint, key, read);
    };
    require(take(lookup(minus_four)) == 9 && reads == 2, "left descent matches one row in two reads");
    require(take(lookup(two)) == 4 && take(lookup(large)) == 3 && reads == 6,
            "a separator and a far-side key route right");
    require(!take(lookup(Value{std::int64_t{-10}})) && reads == 7, "root minimum can prove absence");
    require(!take(lookup(Value{std::int64_t{-3}})) && reads == 9, "checked leaf can prove a key gap");
    require(!take(paged::lookup_primary_index({}, kDatabase, kBigint, two, read)) && reads == 9,
            "an empty index requires no I/O");

    const std::array invalid_left{paged::PrimaryIndexEntry{minus_four, 17}};
    const auto wrong_minimum =
        take(paged::encode_primary_index_leaf(kLeaf, kDatabase, kBigint, invalid_left));
    left_page = &wrong_minimum;
    rejects(lookup(minus_four), ErrorCode::corruption, "selected lower fence must equal the child minimum");
    const std::array overlapping{paged::PrimaryIndexEntry{minus_nine, 17}, paged::PrimaryIndexEntry{two, 18}};
    const auto crosses_bound = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, kBigint, overlapping));
    left_page = &crosses_bound;
    rejects(lookup(minus_nine), ErrorCode::corruption, "a child must stay below its sibling's minimum");
    left_page = &left;

    auto wrong_children = children;
    wrong_children[1].page = {kRight.id, kRoot.birth};
    root = take(paged::encode_primary_index_branch(kRoot, kDatabase, kBigint, 1, wrong_children));
    rejects(lookup(two), ErrorCode::io, "the reader receives the exact incarnation and preserves failure");
    root = take(paged::encode_primary_index_branch(kRoot, kDatabase, kBigint, 2, children));
    rejects(lookup(minus_nine), ErrorCode::corruption, "level skipping is refused");

    root = take(paged::encode_primary_index_branch(kRoot, kDatabase, kBigint, 1, children));
    constexpr paged::PageRef ancestor{304, 10};
    const std::array ancestor_children{paged::PrimaryIndexChild{minus_nine, kRoot},
                                       paged::PrimaryIndexChild{large, {305, 10}}};
    const auto ancestor_image =
        take(paged::encode_primary_index_branch(ancestor, kDatabase, kBigint, 2, ancestor_children));
    auto read_nested = [&](paged::PageRef ref, paged::PageKind kind,
                           std::span<std::byte> output) -> Result<void> {
        if (ref == ancestor) {
            std::ranges::copy(ancestor_image, output.begin());
            return {};
        }
        return read(ref, kind, output);
    };
    require(take(paged::lookup_primary_index(ancestor, kDatabase, kBigint, minus_nine, read_nested)) == 17,
            "a further branch can narrow the inherited upper fence");
    rejects(paged::lookup_primary_index(ancestor, kDatabase, kBigint, two, read_nested),
            ErrorCode::corruption, "the last child of a branch must still honor its ancestor's upper fence");
}

/// Stage the first key from an empty index and retain unused destinations.
void insert_empty_index() {
    constexpr paged::Anchor base{0, 0, kDatabase, {}};
    constexpr std::array destinations{paged::PageRef{1, 1}, paged::PageRef{2, 1}};
    const paged::PrimaryIndexPageReader unused = [](paged::PageRef, paged::PageKind,
                                                    std::span<std::byte>) -> Result<void> {
        return std::unexpected(Error{ErrorCode::io, "empty index must not read"});
    };
    const auto plan =
        take(paged::plan_bigint_primary_insert(base, {}, kBigint, -42, 17, destinations, unused));
    require(plan.index_root == destinations.front() && plan.images.size() == 1 &&
                plan.displaced_index.empty(),
            "an empty index consumes one new leaf");
    const auto node =
        take(paged::PrimaryIndexView::open(plan.images.front(), plan.index_root, base.identity, kBigint));
    require(node.height() == 0 && node.size() == 1 && node.row_id(0) == 17 &&
                take(paged::decode_primary_key(SqlType::bigint, node.key(0).inline_bytes)) ==
                    Value{std::int64_t{-42}},
            "the first private leaf owns the exact signed key and row");
    rejects(paged::plan_bigint_primary_insert(base, {}, kBigint, -42, 17, {}, unused), ErrorCode::limit,
            "the first insert requires a reserved destination");
}

/// Reuse the fixed-key path algorithm with the pair's smaller physical leaf capacity.
void pair_path_copy_mutations() {
    constexpr paged::PrimaryIndexBinding binding{kBigint.table_id, kBigint.schema_version, SqlType::bigint, 1,
                                                 0};
    constexpr paged::Anchor base{9, 400, kDatabase, {400, 9}};
    constexpr std::array destinations{paged::PageRef{401, 10}, paged::PageRef{402, 10},
                                      paged::PageRef{403, 10}};
    constexpr paged::BigintPairKey first{std::numeric_limits<std::int64_t>::min(),
                                         std::numeric_limits<std::int64_t>::max()};
    constexpr auto count = paged::kMaxBigintPairLeafEntries;
    std::vector<paged::BigintPairIndexEntry> entries;
    entries.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        entries.push_back({{0, static_cast<std::int64_t>(i)}, i + 1});
    }
    const auto old_leaf = take(paged::encode_bigint_pair_index_leaf(kLeaf, kDatabase, binding, entries));
    const paged::PrimaryIndexPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                     std::span<std::byte> bytes) -> Result<void> {
        require(ref == kLeaf && kind == paged::PageKind::index, "pair insertion reads its old leaf");
        std::ranges::copy(old_leaf, bytes.begin());
        return {};
    };
    rejects(paged::plan_bigint_pair_insert(base, kLeaf, binding, first, count + 1,
                                           std::span{destinations}.first(2), reader),
            ErrorCode::limit, "pair capacity requires two leaves and a new root");
    const auto inserted =
        take(paged::plan_bigint_pair_insert(base, kLeaf, binding, first, count + 1, destinations, reader));
    require(inserted.images.size() == 3 && inserted.index_root == destinations.back() &&
                inserted.displaced_index == std::vector{kLeaf},
            "pair split emits only the replacement leaves and root");
    const paged::PrimaryIndexPageReader split = [&](paged::PageRef ref, paged::PageKind kind,
                                                    std::span<std::byte> bytes) -> Result<void> {
        require(kind == paged::PageKind::index && ref.birth == 10 && ref.id >= 401 && ref.id <= 403,
                "pair split reads one of its exact new images");
        std::ranges::copy(inserted.images[ref.id - 401], bytes.begin());
        return {};
    };
    for (const auto& entry : entries) {
        require(take(paged::lookup_bigint_pair_index(inserted.index_root, kDatabase, binding, entry.key,
                                                     split)) == entry.row_id,
                "pair split preserves every earlier mapping");
    }
    require(!take(paged::lookup_bigint_pair_index(kLeaf, kDatabase, binding, first, reader)) &&
                take(paged::lookup_bigint_pair_index(inserted.index_root, kDatabase, binding, first,
                                                     split)) == count + 1,
            "new minimum pair is absent from the old root and present in the new root");
    constexpr paged::Anchor after{10, 404, kDatabase, {404, 10}};
    constexpr std::array erase_refs{paged::PageRef{405, 11}, paged::PageRef{406, 11}};
    rejects(
        paged::plan_bigint_pair_erase(after, inserted.index_root, binding, first, count, erase_refs, split),
        ErrorCode::conflict, "pair erase checks the exact row identity");
    const auto erased = take(paged::plan_bigint_pair_erase(after, inserted.index_root, binding, first,
                                                           count + 1, erase_refs, split));
    require(erased.images.size() == 2 && erased.index_root == erase_refs.back(),
            "pair erase copies its leaf and root only");
    const paged::PrimaryIndexPageReader survivor = [&](paged::PageRef ref, paged::PageKind kind,
                                                       std::span<std::byte> bytes) -> Result<void> {
        if (ref.birth == 11) {
            require(ref.id >= 405 && ref.id <= 406, "pair erase reads the emitted image prefix");
            std::ranges::copy(erased.images[ref.id - 405], bytes.begin());
            return {};
        }
        return split(ref, kind, bytes);
    };
    require(!take(paged::lookup_bigint_pair_index(erased.index_root, kDatabase, binding, first, survivor)) &&
                take(paged::lookup_bigint_pair_index(inserted.index_root, kDatabase, binding, first,
                                                     split)) == count + 1,
            "erased pair remains visible in the pinned previous index");
    for (const auto& entry : entries) {
        require(take(paged::lookup_bigint_pair_index(erased.index_root, kDatabase, binding, entry.key,
                                                     survivor)) == entry.row_id,
                "pair erase preserves every unaffected mapping");
    }

    const std::array single{paged::BigintPairIndexEntry{first, 17}};
    const auto final_leaf = take(paged::encode_bigint_pair_index_leaf(kLeaf, kDatabase, binding, single));
    const paged::PrimaryIndexPageReader final_reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                           std::span<std::byte> bytes) -> Result<void> {
        require(ref == kLeaf && kind == paged::PageKind::index, "pair final erasure reaches its root leaf");
        std::ranges::copy(final_leaf, bytes.begin());
        return {};
    };
    const auto empty = take(paged::plan_bigint_pair_erase(base, kLeaf, binding, first, 17, {}, final_reader));
    require(empty.images.empty() && empty.index_root.is_null(),
            "the final pair erasure needs no index image");
}

/// Split a full leaf and parent, verifying immutable lookups and signed propagation to a new root.
void insert_split_root() {
    constexpr std::size_t leaf_count = paged::kMaxBigintPrimaryIndexLeafEntries;
    constexpr std::size_t branch_count = paged::kMaxBigintPrimaryIndexBranchEntries;
    constexpr std::int64_t minimum = -1000;
    constexpr auto inserted = std::numeric_limits<std::int64_t>::min();
    constexpr paged::PageRef first_child{1, 7};
    constexpr paged::PageRef index_root{900, 8};
    constexpr paged::Anchor base{9, 1000, kDatabase, {1000, 9}};
    constexpr std::array destinations{paged::PageRef{1001, 10}, paged::PageRef{1002, 10},
                                      paged::PageRef{1003, 10}, paged::PageRef{1004, 10},
                                      paged::PageRef{1005, 10}, paged::PageRef{1006, 10}};
    std::vector<Value> keys;
    std::vector<paged::PrimaryIndexEntry> entries;
    keys.reserve(leaf_count);
    entries.reserve(leaf_count);
    for (std::size_t ordinal = 0; ordinal < leaf_count; ++ordinal) {
        keys.emplace_back(minimum + static_cast<std::int64_t>(ordinal));
        entries.push_back({std::cref(keys.back()), ordinal + 1});
    }
    const auto leaf = take(paged::encode_primary_index_leaf(first_child, base.identity, kBigint, entries));
    std::vector<Value> minima;
    std::vector<paged::PrimaryIndexChild> children;
    minima.reserve(branch_count);
    children.reserve(branch_count);
    for (std::size_t ordinal = 0; ordinal < branch_count; ++ordinal) {
        minima.emplace_back(ordinal == 0 ? minimum : static_cast<std::int64_t>(ordinal) * 1000);
        children.push_back({std::cref(minima.back()), {ordinal + 1, first_child.birth}});
    }
    const auto original =
        take(paged::encode_primary_index_branch(index_root, base.identity, kBigint, 1, children));
    const paged::PageImage* root_page = &original;
    std::size_t reads = 0;
    const paged::PrimaryIndexPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                     std::span<std::byte> output) -> Result<void> {
        require(kind == paged::PageKind::index && output.size() == paged::kPageBytes,
                "read a full base index image only");
        ++reads;
        if (ref == index_root) {
            std::ranges::copy(*root_page, output.begin());
        } else if (ref == first_child) {
            std::ranges::copy(leaf, output.begin());
        } else {
            return std::unexpected(Error{ErrorCode::io, "unexpected index child read"});
        }
        return {};
    };
    const auto plan = take(
        paged::plan_bigint_primary_insert(base, index_root, kBigint, inserted, 900, destinations, reader));
    require(reads == 2 && plan.images.size() == 5 && plan.index_root == destinations[4] &&
                plan.displaced_index == std::vector{first_child, index_root},
            "full leaf and root split with one read each and five ordered after-images");
    for (std::size_t index = 0; index < plan.images.size(); ++index) {
        require(take(paged::decode_page(plan.images[index])).ref == destinations[index],
                "private images consume the exact reserved prefix");
    }
    const auto successor =
        take(paged::PrimaryIndexView::open(plan.images.back(), plan.index_root, base.identity, kBigint));
    require(successor.height() == 2 && successor.size() == 2 &&
                take(paged::decode_primary_key(SqlType::bigint, successor.key(0).inline_bytes)) ==
                    Value{inserted},
            "root growth propagates the new signed minimum");
    const paged::PrimaryIndexPageReader overlay = [&](paged::PageRef ref, paged::PageKind kind,
                                                      std::span<std::byte> output) -> Result<void> {
        const auto emitted = std::span(destinations).first(plan.images.size());
        if (auto match = std::ranges::find(emitted, ref); match != emitted.end()) {
            const auto index = static_cast<std::size_t>(match - emitted.begin());
            std::ranges::copy(plan.images[index], output.begin());
            return {};
        }
        return reader(ref, kind, output);
    };
    require(!take(paged::lookup_primary_index(index_root, base.identity, kBigint, Value{inserted}, reader)),
            "the old root still proves absence");
    require(take(paged::lookup_primary_index(plan.index_root, base.identity, kBigint, Value{inserted},
                                             overlay)) == 900,
            "the new root finds the inserted key");
    require(take(paged::lookup_primary_index(plan.index_root, base.identity, kBigint, keys.back(),
                                             overlay)) == leaf_count,
            "the upper half still resolves every retained route boundary");
    rejects(paged::plan_bigint_primary_insert(base, index_root, kBigint, inserted, 900,
                                              std::span(destinations).first<4>(), reader),
            ErrorCode::limit, "a root split needs all five destinations");
    rejects(paged::plan_bigint_primary_insert(base, index_root, kBigint, minimum, 900, {}, reader),
            ErrorCode::constraint, "the duplicate key precedes the destination exhaustion");
    const auto wrong_height =
        take(paged::encode_primary_index_branch(index_root, base.identity, kBigint, 2, children));
    root_page = &wrong_height;
    rejects(paged::plan_bigint_primary_insert(base, index_root, kBigint, inserted, 900, destinations, reader),
            ErrorCode::corruption, "wrong child level is rejected before planning");
    const Value stale_minimum{minimum + 1};
    children.front().minimum = std::cref(stale_minimum);
    const auto wrong_minimum =
        take(paged::encode_primary_index_branch(index_root, base.identity, kBigint, 1, children));
    root_page = &wrong_minimum;
    rejects(paged::plan_bigint_primary_insert(base, index_root, kBigint, inserted, 900, destinations, reader),
            ErrorCode::corruption, "wrong inherited lower fence is rejected before planning");
    children.front().minimum = std::cref(minima.front());
    children[1].page = first_child;
    const auto alias =
        take(paged::encode_primary_index_branch(index_root, base.identity, kBigint, 1, children));
    root_page = &alias;
    rejects(paged::plan_bigint_primary_insert(base, index_root, kBigint, inserted, 900, destinations, reader),
            ErrorCode::corruption, "copied branch edges cannot alias the same child");
}

/// Reject an off-route branch edge to a deeper page on the copied route.
void insert_rejects_retained_path_alias() {
    constexpr paged::PageRef top{305, 9};
    constexpr paged::PageRef unrelated{304, 8};
    constexpr paged::Anchor base{9, 400, kDatabase, {400, 9}};
    constexpr std::array destinations{paged::PageRef{401, 10}, paged::PageRef{402, 10},
                                      paged::PageRef{403, 10}};
    constexpr std::array route{top, kRoot, kLeaf};
    const Value minimum{std::int64_t{-4}};
    const Value right{std::int64_t{0}};
    const Value upper{std::int64_t{10}};
    const std::array rows{paged::PrimaryIndexEntry{minimum, 17}};
    const std::array inner{paged::PrimaryIndexChild{minimum, kLeaf}, paged::PrimaryIndexChild{right, kRight}};
    std::array outer{paged::PrimaryIndexChild{minimum, kRoot}, paged::PrimaryIndexChild{upper, unrelated}};
    std::array images{take(paged::encode_primary_index_branch(top, kDatabase, kBigint, 2, outer)),
                      take(paged::encode_primary_index_branch(kRoot, kDatabase, kBigint, 1, inner)),
                      take(paged::encode_primary_index_leaf(kLeaf, kDatabase, kBigint, rows))};
    std::size_t visited = 0;
    bool fail_leaf = false;
    const paged::PrimaryIndexPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                     std::span<std::byte> output) -> Result<void> {
        require(kind == paged::PageKind::index && output.size() == paged::kPageBytes &&
                    visited < route.size() && route[visited] == ref,
                "insertion reads only the known routed pages in order");
        const auto ordinal = visited++;
        if (fail_leaf && ref == kLeaf) {
            return std::unexpected(Error{ErrorCode::io, "routed leaf is unavailable"});
        }
        std::ranges::copy(images[ordinal], output.begin());
        return {};
    };
    const auto plan =
        take(paged::plan_bigint_primary_insert(base, top, kBigint, -3, 18, destinations, reader));
    const auto root =
        take(paged::PrimaryIndexView::open(plan.images.back(), plan.index_root, kDatabase, kBigint));
    require(visited == route.size() && plan.images.size() == 3 && root.child(1) == unrelated &&
                plan.displaced_index == std::vector{kLeaf, kRoot, top},
            "an unrelated direct edge remains unchanged in the copied root");

    for (const auto aliased : {kLeaf, paged::PageRef{kLeaf.id, kLeaf.birth - 1}}) {
        outer.back().page = aliased;
        images.front() = take(paged::encode_primary_index_branch(top, kDatabase, kBigint, 2, outer));
        visited = 0;
        rejects(paged::plan_bigint_primary_insert(base, top, kBigint, -3, 18, destinations, reader),
                ErrorCode::corruption, "a retained edge cannot point to a displaced physical page");
        require(visited == route.size(), "alias detection must not read the unrelated edge");
    }

    visited = 0;
    rejects(paged::plan_bigint_primary_insert(base, top, kBigint, -4, 18, {}, reader), ErrorCode::corruption,
            "path corruption precedes duplicate and exhausted reservations");
    visited = 0;
    fail_leaf = true;
    const auto failed = paged::plan_bigint_primary_insert(base, top, kBigint, -3, 18, destinations, reader);
    require(!failed && failed.error().code == ErrorCode::io &&
                failed.error().message == "routed leaf is unavailable",
            "a routed read failure retains its original diagnostic");
}

struct EraseFence {
    std::int64_t minimum;
    paged::PageRef ref;
};

struct EraseFixture {
    static constexpr paged::Anchor base{9, 400, kDatabase, {400, 9}};
    static constexpr std::array destinations{paged::PageRef{401, 10}, paged::PageRef{402, 10},
                                             paged::PageRef{403, 10}, paged::PageRef{404, 10}};
    std::vector<paged::PageImage> pages;
    std::size_t reads{};
    paged::PageRef unavailable;

    /// Append one checked leaf fixture while the borrowed key values are stable.
    EraseFence leaf(std::span<const std::int64_t> keys, std::uint64_t first_row) {
        std::vector<Value> values;
        std::vector<paged::PrimaryIndexEntry> entries;
        values.reserve(keys.size());
        entries.reserve(keys.size());
        for (const auto key : keys) {
            values.emplace_back(key);
            entries.push_back({std::cref(values.back()), first_row++});
        }
        const paged::PageRef ref{pages.size() + 1, 7};
        pages.push_back(take(paged::encode_primary_index_leaf(ref, kDatabase, kBigint, entries)));
        return {keys.front(), ref};
    }

    /// Encode checked child fences without changing the existing base pages.
    paged::PageImage branch_image(paged::PageRef ref, std::uint8_t height,
                                  std::span<const EraseFence> fences) const {
        std::vector<Value> keys;
        std::vector<paged::PrimaryIndexChild> children;
        keys.reserve(fences.size());
        children.reserve(fences.size());
        for (const auto fence : fences) {
            keys.emplace_back(fence.minimum);
            children.push_back({std::cref(keys.back()), fence.ref});
        }
        return take(paged::encode_primary_index_branch(ref, kDatabase, kBigint, height, children));
    }

    /// Append one branch under the retained base.
    EraseFence branch(std::uint8_t height, std::span<const EraseFence> fences) {
        const paged::PageRef ref{pages.size() + 1, 7};
        pages.push_back(branch_image(ref, height, fences));
        return {fences.front().minimum, ref};
    }

    /// Borrow the source and expose only a private plan's exact emitted prefix.
    paged::PrimaryIndexPageReader reader(const paged::PrimaryIndexErasePlan* plan = nullptr) {
        return [this, plan](paged::PageRef ref, paged::PageKind kind,
                            std::span<std::byte> destination) -> Result<void> {
            require(kind == paged::PageKind::index && destination.size() == paged::kPageBytes,
                    "erasure reads only full index pages");
            ++reads;
            if (plan && ref.birth == 10 && ref.id >= destinations.front().id) {
                const auto ordinal = ref.id - destinations.front().id;
                require(ordinal < plan->images.size(), "private lookup stays in the admitted image prefix");
                std::ranges::copy(plan->images[ordinal], destination.begin());
                return {};
            }
            if (ref == unavailable) {
                return std::unexpected(Error{ErrorCode::io, "repair sibling unavailable"});
            }
            require(ref.birth == 7 && ref.id > 0 && ref.id <= pages.size(), "read a retained index page");
            std::ranges::copy(pages[ref.id - 1], destination.begin());
            return {};
        };
    }
};

/// Check every original key against both the old and private index roots.
void check_erase_lookups(EraseFixture& fixture, paged::PageRef old_root,
                         const paged::PrimaryIndexErasePlan& plan, std::span<const std::int64_t> keys,
                         std::size_t erased) {
    auto old = fixture.reader();
    auto next = fixture.reader(&plan);
    for (std::size_t ordinal = 0; ordinal < keys.size(); ++ordinal) {
        const Value key{keys[ordinal]};
        require(take(paged::lookup_primary_index(old_root, kDatabase, kBigint, key, old)) == ordinal + 1,
                "every old key still resolves to its original row");
        const auto row = take(paged::lookup_primary_index(plan.index_root, kDatabase, kBigint, key, next));
        require(ordinal == erased ? !row : row == ordinal + 1, "only the erased key-to-row mapping changes");
    }
}

/// Remove a first fence, a final key and an empty child under a two-edge root.
void erase_leaf_and_collapse() {
    EraseFixture fixture;
    constexpr std::array keys{std::int64_t{-20}, std::int64_t{15}};
    const auto leaf = fixture.leaf(keys, 1);
    auto reader = fixture.reader();
    const auto shortened = take(paged::plan_bigint_primary_erase(
        fixture.base, leaf.ref, kBigint, keys.front(), 1, fixture.destinations, reader));
    require(fixture.reads == 1 && shortened.images.size() == 1 &&
                shortened.displaced_index == std::vector{leaf.ref} &&
                shortened.index_root == fixture.destinations.front(),
            "a shortened leaf uses exactly the first new page");
    check_erase_lookups(fixture, leaf.ref, shortened, keys, 0);

    const auto left = fixture.leaf(std::span(keys).first<1>(), 1);
    const auto right = fixture.leaf(std::span(keys).last<1>(), 2);
    const auto root = fixture.branch(1, std::array{left, right});
    fixture.reads = 0;
    const auto collapsed =
        take(paged::plan_bigint_primary_erase(fixture.base, root.ref, kBigint, keys.front(), 1, {}, reader));
    require(fixture.reads == 2 && collapsed.images.empty() && collapsed.index_root == right.ref &&
                collapsed.displaced_index == std::vector{left.ref, root.ref},
            "a singleton root collapses without reading or rewriting its remaining child");
    check_erase_lookups(fixture, root.ref, collapsed, keys, 0);
    const auto last =
        take(paged::plan_bigint_primary_erase(fixture.base, right.ref, kBigint, keys.back(), 2, {}, reader));
    require(last.index_root.is_null() && last.images.empty() &&
                last.displaced_index == std::vector{right.ref},
            "the last key leaves a null index and no candidate page");
}

/// Borrow the adjacent edge in both directions and check exact image and error ordering.
void erase_borrows_a_sibling() {
    constexpr std::array keys{std::int64_t{-25}, std::int64_t{-8}, std::int64_t{0}, std::int64_t{20},
                              std::int64_t{50}};
    for (const bool remove_left : {false, true}) {
        EraseFixture fixture;
        std::array<EraseFence, keys.size()> leaves;
        for (std::size_t index = 0; index < keys.size(); ++index) {
            leaves[index] = fixture.leaf(std::span(keys).subspan(index, 1), index + 1);
        }
        const std::size_t left_count = remove_left ? 2 : 3;
        const auto left = fixture.branch(1, std::span(leaves).first(left_count));
        const auto right = fixture.branch(1, std::span(leaves).subspan(left_count));
        const auto root = fixture.branch(2, std::array{left, right});
        const auto erased = remove_left ? 0 : left_count;
        const auto donor = remove_left ? right : left;
        const auto receiver = remove_left ? left : right;
        auto reader = fixture.reader();
        const auto plan = take(paged::plan_bigint_primary_erase(fixture.base, root.ref, kBigint, keys[erased],
                                                                erased + 1, fixture.destinations, reader));
        require(fixture.reads == 4 && plan.images.size() == 3 && plan.index_root == fixture.destinations[2] &&
                    plan.displaced_index ==
                        std::vector{leaves[erased].ref, receiver.ref, donor.ref, root.ref},
                "borrowing reads one sibling and emits both branches before their parent");
        for (std::size_t ordinal = 0; ordinal < plan.images.size(); ++ordinal) {
            const auto view = take(paged::PrimaryIndexView::open(
                plan.images[ordinal], fixture.destinations[ordinal], kDatabase, kBigint));
            require(view.size() == 2 && view.height() == (ordinal < 2 ? 1 : 2),
                    "each emitted branch has two checked edges");
        }
        check_erase_lookups(fixture, root.ref, plan, keys, erased);
        rejects(paged::plan_bigint_primary_erase(fixture.base, root.ref, kBigint, keys[erased], erased + 1,
                                                 std::span(fixture.destinations).first<2>(), reader),
                ErrorCode::limit, "borrowing requires the complete three-image prefix");
        fixture.reads = 0;
        const std::array invalid{fixture.destinations.front(), fixture.destinations.front()};
        rejects(paged::plan_bigint_primary_erase(fixture.base, root.ref, kBigint, keys[erased], erased + 1,
                                                 invalid, reader),
                ErrorCode::invalid_argument, "aliased destinations are rejected before reading");
        require(fixture.reads == 0, "invalid destination makes no source read");

        rejects(
            paged::plan_bigint_primary_erase(fixture.base, root.ref, kBigint, keys[erased], 99, {}, reader),
            ErrorCode::conflict, "a changed mapping precedes sibling reads and extent rejection");
        require(fixture.reads == 3, "a stale RowId reads only the routed path");
        fixture.unavailable = donor.ref;
        const auto failed = paged::plan_bigint_primary_erase(fixture.base, root.ref, kBigint, keys[erased],
                                                             erased + 1, {}, reader);
        require(!failed && failed.error().code == ErrorCode::io &&
                    failed.error().message == "repair sibling unavailable",
                "the selected sibling read failure retains its original diagnostic");
    }
}

/// Merge adjacent minimal interiors at two levels and collapse the old root.
void erase_cascades_and_checks_aliases() {
    EraseFixture fixture;
    constexpr std::array keys{std::int64_t{-9}, std::int64_t{-4}, std::int64_t{0},  std::int64_t{8},
                              std::int64_t{14}, std::int64_t{20}, std::int64_t{35}, std::int64_t{52}};
    std::array<EraseFence, keys.size()> leaves;
    for (std::size_t index = 0; index < keys.size(); ++index) {
        leaves[index] = fixture.leaf(std::span(keys).subspan(index, 1), index + 1);
    }
    std::array<EraseFence, keys.size() / 2> lower;
    for (std::size_t index = 0; index < lower.size(); ++index) {
        lower[index] = fixture.branch(1, std::span(leaves).subspan(index * 2, 2));
    }
    const auto left = fixture.branch(2, std::span(lower).first<2>());
    const auto right = fixture.branch(2, std::span(lower).last<2>());
    const auto root = fixture.branch(3, std::array{left, right});
    auto reader = fixture.reader();
    const auto plan = take(paged::plan_bigint_primary_erase(fixture.base, root.ref, kBigint, keys.front(), 1,
                                                            fixture.destinations, reader));
    require(fixture.reads == 6 && plan.images.size() == 2 && plan.index_root == fixture.destinations[1] &&
                plan.displaced_index == std::vector{leaves.front().ref, lower[0].ref, lower[1].ref, left.ref,
                                                    right.ref, root.ref},
            "a cascading merge reads one sibling per affected level and replaces no unchanged page");
    const auto successor =
        take(paged::PrimaryIndexView::open(plan.images.back(), plan.index_root, kDatabase, kBigint));
    require(successor.height() == 2 && successor.size() == 3,
            "collapsing the old root retains an ordered three-child new root");
    check_erase_lookups(fixture, root.ref, plan, keys, 0);

    const auto sibling = lower[1].ref;
    const std::array aliased{EraseFence{keys[2], leaves[1].ref}, leaves[3]};
    fixture.pages[sibling.id - 1] = fixture.branch_image(sibling, 1, aliased);
    rejects(paged::plan_bigint_primary_erase(fixture.base, root.ref, kBigint, keys.front(), 1, {}, reader),
            ErrorCode::corruption, "a retained sibling edge cannot alias the neighboring retained child");
}

/// Keep an inline TEXT path geometrically stable or decline bounded shape changes.
void erase_inline_text_path() {
    constexpr paged::PrimaryIndexBinding binding{kBigint.table_id, kBigint.schema_version, SqlType::text};
    constexpr paged::Anchor base{9, 400, kDatabase, {400, 9}};
    constexpr std::array destinations{paged::PageRef{401, 10}, paged::PageRef{402, 10}};
    const Value first{std::string{"a"}};
    const Value second{std::string{"b\0long", 6}};
    const Value right{std::string{"m"}};
    const std::array rows{paged::PrimaryIndexEntry{std::cref(first), 31},
                          paged::PrimaryIndexEntry{std::cref(second), 32}};
    std::array children{paged::PrimaryIndexChild{std::cref(first), kLeaf},
                        paged::PrimaryIndexChild{std::cref(right), kRight}};
    auto root = take(paged::encode_primary_index_branch(kRoot, kDatabase, binding, 1, children));
    auto leaf = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, rows));
    std::size_t visits = 0;
    const paged::PrimaryIndexPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                     std::span<std::byte> destination) -> Result<void> {
        require(kind == paged::PageKind::index && (ref == kLeaf || ref == kRoot),
                "TEXT point erasure only reads the routed index path");
        ++visits;
        std::ranges::copy(ref == kLeaf ? leaf : root, destination.begin());
        return {};
    };
    const auto plan =
        take(paged::plan_inline_text_primary_erase(base, kRoot, binding, "a", 31, destinations, reader));
    require(plan && visits == 2 && plan->images.size() == 2 &&
                plan->displaced_index == std::vector{kLeaf, kRoot},
            "TEXT erasure copies one leaf and one branch");
    const auto branch =
        take(paged::PrimaryIndexView::open(plan->images.back(), destinations[1], kDatabase, binding));
    const auto survivor =
        take(paged::PrimaryIndexView::open(plan->images.front(), destinations[0], kDatabase, binding));
    require(take(paged::read_primary_index_key(branch.key(0), kDatabase, binding)) == second &&
                branch.child(0) == destinations.front() && branch.child(1) == kRight &&
                survivor.size() == 1 && survivor.row_id(0) == 32 &&
                take(paged::read_primary_index_key(survivor.key(0), kDatabase, binding)) == second,
            "the replacement fence keeps its exact bytes and the unrelated child stays owned by the base");
    rejects(paged::plan_inline_text_primary_erase(base, kRoot, binding, "a", 32, destinations, reader),
            ErrorCode::conflict, "a changed TEXT mapping cannot stage a successor");
    rejects(paged::plan_inline_text_primary_erase(base, kRoot, binding, "a", 31,
                                                  std::span(destinations).first<1>(), reader),
            ErrorCode::limit, "a TEXT path needs a complete destination prefix");

    children.back().page = {kLeaf.id, kLeaf.birth - 1};
    root = take(paged::encode_primary_index_branch(kRoot, kDatabase, binding, 1, children));
    rejects(paged::plan_inline_text_primary_erase(base, kRoot, binding, "a", 31, destinations, reader),
            ErrorCode::corruption, "retained TEXT edges cannot alias a displaced physical page");
    children.back().page = kRight;
    root = take(paged::encode_primary_index_branch(kRoot, kDatabase, binding, 1, children));
    leaf = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, std::span(rows).first<1>()));
    require(!take(paged::plan_inline_text_primary_erase(base, kRoot, binding, "a", 31, destinations, reader)),
            "empty nonroot TEXT leaves decline before requiring a structural repair");
    const auto empty = take(paged::plan_inline_text_primary_erase(base, kLeaf, binding, "a", 31, {}, reader));
    require(empty && empty->index_root.is_null() && empty->images.empty(),
            "erasing the final key of a root leaf needs no index page");

    const Value longer{std::string(500, 'b')};
    const std::array wider_rows{rows.front(), paged::PrimaryIndexEntry{std::cref(longer), 32}};
    leaf = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, wider_rows));
    const std::array wide_fences{Value{std::string(4'000, 'c')}, Value{std::string(4'000, 'd')},
                                 Value{std::string(4'000, 'e')}, Value{std::string(4'000, 'f')}};
    const std::array full{children.front(), paged::PrimaryIndexChild{std::cref(wide_fences[0]), kRight},
                          paged::PrimaryIndexChild{std::cref(wide_fences[1]), {300, 7}},
                          paged::PrimaryIndexChild{std::cref(wide_fences[2]), {299, 7}},
                          paged::PrimaryIndexChild{std::cref(wide_fences[3]), {298, 7}}};
    root = take(paged::encode_primary_index_branch(kRoot, kDatabase, binding, 1, full));
    require(!take(paged::plan_inline_text_primary_erase(base, kRoot, binding, "a", 31, destinations, reader)),
            "a longer minimum that cannot fit declines the inline path");

    const Value blank{std::string{}};
    const Value external{std::string(paged::kMaxInlinePrimaryKeyBytes + 1, 'z')};
    const std::array external_rows{
        paged::PrimaryIndexEntry{std::cref(blank), 31},
        paged::PrimaryIndexEntry{std::cref(external), 32, paged::PrimaryIndexOverflow{32, {276, 6}}}};
    leaf = take(paged::encode_primary_index_leaf(kLeaf, kDatabase, binding, external_rows));
    require(!take(paged::plan_inline_text_primary_erase(base, kLeaf, binding, "", 31, destinations, reader)),
            "a copied TEXT leaf with an external neighbor declines without reading overflow");
}

} // namespace

/// Runs typed primary-key comparisons, lookup and malformed page cases.
int main() {
    try {
        bigint_wire_order();
        bigint_pair_wire_order();
        fixed_bigint_slot_validation();
        typed_bigint_image_equivalence();
        real_text_and_boolean();
        temporal_and_decimal_order();
        time_and_interval_key_order();
        capacity_and_node_checks();
        full_width_text();
        point_lookup();
        insert_empty_index();
        pair_path_copy_mutations();
        insert_split_root();
        insert_rejects_retained_path_alias();
        erase_leaf_and_collapse();
        erase_borrows_a_sibling();
        erase_cascades_and_checks_aliases();
        erase_inline_text_path();
        std::cout << "paged primary index tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << "paged primary index tests failed: " << error.what() << '\n';
        return 1;
    }
}
