// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/ordered_sort_work.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/memory/arena.hpp"
#include "glifistore/types.hpp"
#include "glifistore/vector.hpp"
#include "platform/io_admission.hpp"
#include "storage/crc32c.hpp"
#include "storage/wal_frame_inspection.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <memory_resource>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using glifistore::core::UnsignedInteger;
static_assert(UnsignedInteger<std::uint8_t> && UnsignedInteger<std::uint16_t> &&
              UnsignedInteger<std::uint32_t> && UnsignedInteger<std::uint64_t>);
static_assert(!UnsignedInteger<bool> && !UnsignedInteger<const bool> && !UnsignedInteger<volatile bool> &&
              !UnsignedInteger<const volatile bool> && !UnsignedInteger<const unsigned> &&
              !UnsignedInteger<volatile unsigned> && !UnsignedInteger<int>);

template <UnsignedInteger T> constexpr bool checked_arithmetic_boundaries() {
    using glifistore::ErrorCode;
    using glifistore::core::checked_add;
    using glifistore::core::checked_multiply;
    constexpr auto maximum = std::numeric_limits<T>::max();
    const auto sum_overflow = checked_add(maximum, T{1});
    const auto product_overflow = checked_multiply(T{2}, maximum);
    return checked_add(T{0}, maximum) == maximum &&
           checked_add(static_cast<T>(maximum - 1), T{1}) == maximum &&
           checked_multiply(T{0}, maximum) == T{0} && checked_multiply(maximum, T{1}) == maximum &&
           !sum_overflow && sum_overflow.error().code == ErrorCode::limit && !product_overflow &&
           product_overflow.error().code == ErrorCode::limit;
}

static_assert(checked_arithmetic_boundaries<std::uint8_t>());
static_assert(checked_arithmetic_boundaries<std::uint16_t>());
static_assert(checked_arithmetic_boundaries<std::uint32_t>());
static_assert(checked_arithmetic_boundaries<std::uint64_t>());

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Compares each byte-sized operand pair against a wider arithmetic oracle.
void checked_arithmetic_byte_oracle() {
    using namespace glifistore;
    constexpr auto maximum = std::numeric_limits<std::uint8_t>::max();
    for (std::uint32_t left = 0; left <= maximum; ++left) {
        for (std::uint32_t right = 0; right <= maximum; ++right) {
            const auto first = static_cast<std::uint8_t>(left);
            const auto second = static_cast<std::uint8_t>(right);
            const auto sum = core::checked_add(first, second);
            const auto product = core::checked_multiply(first, second);
            require(left + right <= maximum ? sum == left + right
                                            : !sum && sum.error().code == ErrorCode::limit &&
                                                  sum.error().message == "unsigned addition overflow",
                    "checked byte sum matches wider oracle");
            require(left * right <= maximum
                        ? product == left * right
                        : !product && product.error().code == ErrorCode::limit &&
                              product.error().message == "unsigned multiplication overflow",
                    "checked byte product matches wider oracle");
        }
    }
}

/// Checks qualified ordered Row sort work.
void ascending_row_sort_work_contract() {
    using glifistore::platform::ascending_row_sort_work;
    if (!ascending_row_sort_work(0)) {
        return;
    }
    const auto verify = [](std::uint32_t count) {
        std::vector<glifistore::Row> rows;
        rows.reserve(count);
        for (std::uint32_t key = 0; key < count; ++key) {
            rows.push_back({{static_cast<std::int64_t>(key) * 2 - 7}});
        }
        std::size_t comparisons = 0;
        std::ranges::sort(rows, [&](const glifistore::Row& left, const glifistore::Row& right) {
            ++comparisons;
            return std::get<std::int64_t>(left.values.front()) < std::get<std::int64_t>(right.values.front());
        });
        require(ascending_row_sort_work(count) == comparisons, "qualified ordered Row sort work");
    };
    for (std::uint32_t count = 0; count <= 256; ++count) {
        verify(count);
    }
    for (const auto count : {997U, 10'000U, 50'001U, 100'000U}) {
        verify(count);
    }
}

/// Checks qualified compact sort accounts for every owning row comparison.
void compact_row_sort_trace_contract() {
    if (!glifistore::platform::has_qualified_comparison_work()) {
        return;
    }

    struct CompactRow {
        std::int64_t first;
        std::int64_t second;
        std::int64_t ordinal;
    };

    using Comparison = std::array<std::int64_t, 2>;
    using glifistore::Row;
    const auto value_at = [](const Row& row, std::size_t column) {
        return std::get<std::int64_t>(row.values[column]);
    };
    for (const auto count : {23, 24, 128, 129, 2'048}) {
        std::vector<Row> rows;
        std::vector<CompactRow> compact;
        for (std::int64_t row = 0; row < count; ++row) {
            const auto first = (row * 73) % 17;
            const auto second = (row * 29) % 39;
            rows.push_back({{first, second, row}});
            compact.push_back({~first, second, row});
        }
        std::vector<Comparison> trace;
        std::ranges::sort(rows, [&](const Row& left, const Row& right) {
            trace.push_back({value_at(left, 2), value_at(right, 2)});
            if (value_at(left, 0) != value_at(right, 0)) {
                return value_at(left, 0) > value_at(right, 0);
            }
            return value_at(left, 1) < value_at(right, 1);
        });
        std::size_t examined = 0;
        std::ranges::sort(compact, [&](const CompactRow& left, const CompactRow& right) {
            require(examined < trace.size() && trace[examined++] == Comparison{left.ordinal, right.ordinal},
                    "qualified compact sort compares the same candidate pair at each step");
            if (left.first != right.first) {
                return left.first < right.first;
            }
            return left.second < right.second;
        });
        require(examined == trace.size(), "qualified compact sort accounts for every owning row comparison");
    }
}

/// Verify that signed keys and count-only membership preserve each charged comparison.
void native_group_key_trace_contract() {
    if (!glifistore::platform::has_qualified_comparison_work()) {
        return;
    }
    using Comparison = std::array<std::int64_t, 2>;

    struct GroupCount {
        std::size_t first = 0;
        std::size_t count = 0;
    };

    constexpr std::size_t count = 2'048;
    for (const auto modulus : {std::int64_t{1}, std::int64_t{23}, std::int64_t{733}}) {
        std::array<std::int64_t, count> keys;
        for (std::size_t row = 0; row < count; ++row) {
            keys[row] = (static_cast<std::int64_t>(row) * 73) % modulus - modulus / 2;
        }
        keys[0] = std::numeric_limits<std::int64_t>::min();
        keys[1] = std::numeric_limits<std::int64_t>::max();

        std::vector<Comparison> trace;
        const auto compare_rows = [&](std::size_t left, std::size_t right) {
            trace.push_back({keys[left], keys[right]});
            return keys[left] < keys[right];
        };
        std::map<std::size_t, std::vector<std::size_t>, decltype(compare_rows)> rows(compare_rows);
        for (std::size_t row = 0; row < count; ++row) {
            rows[row].push_back(row);
        }
        std::size_t examined = 0;
        const auto compare_keys = [&](std::int64_t left, std::int64_t right) {
            require(examined < trace.size() && trace[examined++] == Comparison{left, right},
                    "native grouping compares the same key pair at each insertion step");
            return left < right;
        };
        std::map<std::int64_t, std::vector<std::size_t>, decltype(compare_keys)> groups(compare_keys);
        std::size_t ordinal = 0;
        for (const auto key : keys) {
            groups[key].push_back(ordinal++);
        }
        require(examined == trace.size() && groups.size() == rows.size(),
                "native grouping accounts for every charged comparison");
        const auto verify_cardinality = [&](const auto& key_at, const auto& less) {
            using Key = std::remove_cvref_t<std::invoke_result_t<decltype(key_at), std::size_t>>;
            using Less = std::remove_cvref_t<decltype(less)>;
            std::map<Key, GroupCount, Less> summaries(less);
            examined = 0;
            for (std::size_t row = 0; row < count; ++row) {
                const auto key = key_at(row);
                auto& summary = summaries[key];
                if (summary.count++ == 0) {
                    summary.first = row;
                }
            }
            require(examined == trace.size() && summaries.size() == groups.size(),
                    "count-only membership accounts for every charged comparison");
            auto reference = groups.begin();
            for (const auto& [key, summary] : summaries) {
                require(summary.first == reference->second.front() &&
                            summary.count == reference->second.size(),
                        "count-only membership preserves group order, first ordinal, and count");
                ++reference;
            }
        };
        verify_cardinality([&](std::size_t row) { return keys[row]; }, compare_keys);
        verify_cardinality(std::identity{}, [&](std::size_t left, std::size_t right) {
            return compare_keys(keys[left], keys[right]);
        });
    }
}

/// Updates CRC32C by applying the reflected polynomial to each input bit.
std::uint32_t reference_crc32c_update(std::uint32_t remainder, std::span<const std::byte> input) {
    for (const auto byte : input) {
        remainder ^= std::to_integer<std::uint8_t>(byte);
        for (unsigned bit = 0; bit < 8; ++bit) {
            if ((remainder & 1U) != 0) {
                remainder = (remainder >> 1) ^ 0x82f63b78U;
            } else {
                remainder >>= 1;
            }
        }
    }
    return remainder;
}

/// Completes the bitwise CRC32C oracle with initial and final complements.
std::uint32_t reference_crc32c(std::span<const std::byte> input) {
    return ~reference_crc32c_update(0xffffffffU, input);
}

/// Uses a deterministic xorshift sequence to fill the CRC fixtures.
void fill_crc_input(std::span<std::byte> input, std::uint64_t& state) {
    for (auto& byte : input) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        byte = static_cast<std::byte>(state & 0xffU);
    }
}

/// Checks dynamic LE delegates to the same fixed-width contract.
template <glifistore::core::UnsignedInteger T> void fixed_le_contract() {
    using namespace glifistore;
    std::array<std::byte, sizeof(T) + 2> output;
    output.fill(std::byte{0xa5});
    const auto field = std::span(output).template subspan<1, sizeof(T)>();
    core::write_le<T>(field, std::numeric_limits<T>::max());
    require(output.front() == std::byte{0xa5} && output.back() == std::byte{0xa5},
            "fixed LE write preserves adjacent canaries");
    require(std::all_of(field.begin(), field.end(), [](std::byte byte) { return byte == std::byte{255}; }),
            "fixed LE maximum has exact all-one bytes");
    require(core::read_le<T>(std::span<const std::byte, sizeof(T)>(field)) == std::numeric_limits<T>::max(),
            "fixed LE exact-width roundtrip");
    require(core::read_le<T>(output, 1) == std::numeric_limits<T>::max(),
            "dynamic LE delegates to the same fixed-width contract");
    const auto before = output;
    require(!core::write_le<T>(output, output.size(), T{0}) && output == before,
            "rejected dynamic LE write preserves every byte");
}

/// Checks the constexpr little-endian round trip for a fixed-width integer.
constexpr bool constexpr_fixed_le() {
    std::array<std::byte, sizeof(std::uint64_t)> output{};
    glifistore::core::write_le<std::uint64_t>(std::span(output), 0x0102030405060708ULL);
    return output[0] == std::byte{8} && output[7] == std::byte{1} &&
           glifistore::core::read_le<std::uint64_t>(
               std::span<const std::byte, sizeof(std::uint64_t)>(output)) == 0x0102030405060708ULL;
}

static_assert(constexpr_fixed_le());

/// Checks that table CRC agrees with independent bitwise reference.
void crc_contracts() {
    using namespace glifistore;
    require(core::crc32c({}) == 0, "empty CRC32C vector");
    require(core::crc32c_zeroed({}, 0, 0) == 0, "empty checked zero range");
    constexpr std::string_view standard = "123456789";
    require(core::crc32c(std::as_bytes(std::span(standard))) == 0xe3069283U, "CRC32C standard check vector");

    std::array<std::byte, 256> input{};
    std::uint64_t state = 0x4753444243524331ULL;
    for (std::size_t length = 0; length <= input.size(); ++length) {
        fill_crc_input(input, state);
        const auto original = input;
        const auto view = std::span<const std::byte>(input).first(length);
        const auto expected = reference_crc32c(view);
        require(core::crc32c(view) == expected, "table CRC agrees with independent bitwise reference");
        for (const auto split : {std::size_t{0}, length / 2, length}) {
            core::Crc32c partial;
            partial.update(view.first(split));
            require(partial.checksum() == reference_crc32c(view.first(split)),
                    "reading incremental checksum preserves prefix value");
            auto copied = partial;
            partial.update(view.subspan(split));
            require(partial.checksum() == expected, "split updates match one-shot CRC");
            copied.update_zeroes(length - split);
            auto masked = input;
            std::fill(masked.begin() + static_cast<std::ptrdiff_t>(split),
                      masked.begin() + static_cast<std::ptrdiff_t>(length), std::byte{0});
            require(copied.checksum() == reference_crc32c(std::span<const std::byte>(masked).first(length)),
                    "copied incremental state and zero updates are independent");
            for (const auto count :
                 {std::size_t{0}, std::min(std::size_t{4}, length - split), length - split}) {
                masked = input;
                std::fill_n(masked.begin() + static_cast<std::ptrdiff_t>(split), count, std::byte{0});
                require(core::crc32c_zeroed(view, split, count) ==
                            reference_crc32c(std::span<const std::byte>(masked).first(length)),
                        "checked zero range matches independently masked CRC");
            }
        }
        require(input == original, "CRC operations never mutate input");
        const auto past_end = core::crc32c_zeroed(view, length, 1);
        require(!past_end && past_end.error().code == ErrorCode::invalid_argument &&
                    past_end.error().offset == length,
                "zero range rejects past-end byte with exact offset");
        require(!core::crc32c_zeroed(view, std::numeric_limits<std::size_t>::max(), 0),
                "zero range rejects overflowing offset before arithmetic");
        require(!core::crc32c_zeroed(view, 0, std::numeric_limits<std::size_t>::max()),
                "zero range rejects overflowing length before arithmetic");
    }
}

/// Checks that selected storage CRC returns the exact unfinalized prefix checksum.
void storage_checksum_contract() {
    using namespace glifistore;
    std::array<std::byte, 80> input{};
    for (std::size_t index = 0; index < input.size(); ++index) {
        input[index] = static_cast<std::byte>((index * 131 + 17) & 255U);
    }
    const auto original = input;
    for (std::size_t offset = 0; offset < sizeof(std::uint64_t); ++offset) {
        const auto suffix = std::span<const std::byte>{input}.subspan(offset);
        for (std::size_t length = 0; length <= suffix.size(); ++length) {
            const auto bytes = suffix.first(length);
            require(storage::detail::storage_crc32c(bytes) == reference_crc32c(bytes),
                    "selected storage CRC matches independent reference at every word alignment");
            for (const auto zero_offset : {std::size_t{0}, length / 2, length}) {
                storage::detail::StorageCrc32c incremental;
                incremental.update(bytes.first(zero_offset));
                require(incremental.checksum() == reference_crc32c(bytes.first(zero_offset)),
                        "selected storage CRC returns the exact unfinalized prefix checksum");
                incremental.update(bytes.subspan(zero_offset));
                require(incremental.checksum() == reference_crc32c(bytes),
                        "selected storage CRC preserves state across updates and checkpoint reads");
                const auto available = length - zero_offset;
                for (const auto count : {std::min(std::size_t{4}, available), available}) {
                    auto masked = input;
                    auto masked_bytes = std::span{masked}.subspan(offset, length);
                    std::ranges::fill(masked_bytes.subspan(zero_offset, count), std::byte{});
                    require(storage::detail::storage_crc32c_zeroed(bytes, zero_offset, count) ==
                                reference_crc32c(masked_bytes),
                            "selected zeroed storage CRC matches independently masked bytes");
                }
            }
        }
    }
    require(input == original, "selected storage CRC leaves its input immutable");
    const auto maximum = std::numeric_limits<std::size_t>::max();
    const auto invalid_offset = storage::detail::storage_crc32c_zeroed(input, maximum, 0);
    const auto invalid_count = storage::detail::storage_crc32c_zeroed(input, 1, maximum);
    require(!invalid_offset && invalid_offset.error().code == ErrorCode::invalid_argument &&
                invalid_offset.error().offset == maximum,
            "selected storage CRC propagates the reference error on invalid offset");
    require(!invalid_count && invalid_count.error().code == ErrorCode::invalid_argument &&
                invalid_count.error().offset == 1,
            "selected storage CRC propagates the reference error on invalid length");
}

/// Checks that bulk storage CRC matches the bitwise oracle.
void storage_checksum_bulk_contract() {
    using glifistore::storage::detail::storage_crc32c;
    using glifistore::storage::detail::storage_crc32c_zeroed;
    using glifistore::storage::detail::StorageCrc32c;

    // Cover bulk group boundaries, page and frame extents, and repeated groups.
    constexpr auto boundaries =
        std::to_array<std::size_t>({256, 1024, 2048, 4096, 8192, 16384, 16400, 16408, 65536});
    constexpr auto alignments = std::to_array<std::size_t>({0, 1, 7});
    std::uint64_t state = 0x228455ab620bd71dULL;
    for (const auto boundary : boundaries) {
        for (const auto length : {boundary - 1, boundary, boundary + 1, boundary + 7}) {
            for (const auto offset : alignments) {
                // Every span ends at its allocation boundary in sanitizer builds.
                const auto allocation = std::make_unique_for_overwrite<std::byte[]>(length + offset);
                const auto writable = std::span{allocation.get() + offset, length};
                fill_crc_input(writable, state);
                const auto bytes = std::span<const std::byte>{writable};
                const auto original = std::vector<std::byte>(bytes.begin(), bytes.end());
                const auto expected = reference_crc32c(original);
                require(storage_crc32c(bytes) == expected, "bulk storage CRC matches the bitwise oracle");

                const auto prefix = std::size_t{17} + offset;
                const auto middle = length / 2;
                StorageCrc32c incremental;
                incremental.update(bytes.first(prefix));
                require(incremental.checksum() == reference_crc32c(bytes.first(prefix)),
                        "reading a checkpoint preserves the incoming remainder");
                incremental.update(bytes.subspan(prefix, middle - prefix));
                incremental.update(bytes.subspan(middle));
                require(incremental.checksum() == expected,
                        "bulk updates extend a noninitial remainder in stream order");

                // The four-byte field straddles the halfway boundary.
                const auto zero_start = middle - 2;
                auto masked = original;
                std::ranges::fill(std::span{masked}.subspan(zero_start, sizeof(std::uint32_t)), std::byte{0});
                require(storage_crc32c_zeroed(bytes, zero_start, sizeof(std::uint32_t)) ==
                            reference_crc32c(masked),
                        "bulk CRC resumes after a zeroed field at the correct remainder");
                require(std::ranges::equal(bytes, original), "bulk CRC leaves its input immutable");
            }
        }
    }
}

/// Checks positional admission against a wider exact sum and all cuts of finite ranges.
void native_io_partition_contract() {
    using glifistore::ErrorCode;
    using glifistore::platform::detail::admit_native_range;
    constexpr std::size_t maximum = std::numeric_limits<std::int8_t>::max();
    constexpr auto coordinates = std::to_array<std::size_t>({0, 1, 7, 63, 64, 126, 127, 128, 255});
    for (const auto offset : coordinates) {
        for (const auto bytes : coordinates) {
            const auto whole = admit_native_range<std::int8_t>(offset, bytes);
            require(offset + bytes <= maximum ? whole.has_value()
                                              : !whole && whole.error().code == ErrorCode::limit,
                    "native admission agrees with the widened end offset");
            for (std::size_t cut = 0; cut <= bytes; ++cut) {
                const auto prefix = admit_native_range<std::int8_t>(offset, cut);
                const bool admitted = prefix && admit_native_range<std::int8_t>(offset + cut, bytes - cut);
                require(admitted == whole.has_value(), "native range admission composes across each cut");
            }
        }
    }
}

/// Checks the exact frame-read and inspection trace at successful and rejected cuts.
void wal_frame_inspection_contract() {
    using glifistore::Error;
    using glifistore::ErrorCode;
    using glifistore::Result;
    using glifistore::storage::detail::inspect_wal_frame_batches;
    using glifistore::storage::detail::visit_wal_frame_batches;
    using glifistore::storage::detail::visit_wal_frame_batches_with_scratch;
    constexpr std::size_t kWidth = 3;
    constexpr std::uint64_t kStart = 11;

    struct Faults {
        std::optional<std::uint64_t> batch;
        std::optional<std::uint64_t> single;
        std::optional<std::uint64_t> frame;
        std::optional<std::uint64_t> large;
    };

    struct Event {
        std::uint64_t offset;
        std::size_t read_width;
        std::size_t visited_width{};
        bool operator==(const Event&) const = default;
    };

    struct Source {
        std::span<const std::byte> bytes;
        std::vector<Event>& trace;
        const Faults& faults;

        [[nodiscard]] Result<void> read(std::uint64_t offset, std::span<std::byte> destination) const {
            require(offset >= kStart && offset - kStart <= bytes.size(), "read begins in admitted WAL");
            const auto begin = static_cast<std::size_t>(offset - kStart);
            require(!destination.empty() && destination.size() <= bytes.size() - begin,
                    "read is limited to complete admitted frame bytes");
            trace.push_back({offset, destination.size()});
            const bool single = destination.size() == kWidth;
            if (destination.size() > 4 * kWidth && offset == faults.large) {
                destination.front() = std::byte{0xff};
                return std::unexpected(Error{ErrorCode::io, "large read"});
            }
            if (offset == (single ? faults.single : faults.batch)) {
                destination.front() = std::byte{0xff};
                return std::unexpected(Error{ErrorCode::io, single ? "single read" : "batch read"});
            }
            std::ranges::copy(bytes.subspan(begin, destination.size()), destination.begin());
            return {};
        }
    };

    std::array<std::byte, 9 * kWidth> bytes;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        bytes[i] = static_cast<std::byte>(i);
    }
    const auto verify = [&](std::size_t count, const Faults& faults, std::string_view diagnostic,
                            std::initializer_list<Event> expected) {
        std::vector<Event> trace;
        const auto admitted = std::span{bytes}.first(count * kWidth);
        const auto inspect = [&](std::span<const std::byte, kWidth> frame) -> Result<void> {
            const auto begin = std::to_integer<std::size_t>(frame.front());
            require(begin < admitted.size() && begin % kWidth == 0 &&
                        std::ranges::equal(frame, admitted.subspan(begin, kWidth)),
                    "inspection receives the complete corresponding frame");
            const auto offset = kStart + begin;
            trace.push_back({offset, 0});
            if (offset == faults.frame) {
                return std::unexpected(Error{ErrorCode::corruption, "malformed frame"});
            }
            return {};
        };
        const auto result =
            inspect_wal_frame_batches<kWidth>(Source{admitted, trace, faults}, kStart, count, inspect);
        if (diagnostic.empty()) {
            require(result.has_value(), "successful frame inspection");
        } else {
            const auto code = diagnostic == "malformed frame" ? ErrorCode::corruption : ErrorCode::io;
            require(!result && result.error().code == code && result.error().message == diagnostic,
                    "frame inspection returns the first applicable diagnostic");
        }
        require(std::ranges::equal(trace, expected), "WAL inspection reads and visits the prescribed prefix");
    };

    verify(0, {}, "", {});
    verify(9, {}, "",
           {{11, 12},
            {11, 0},
            {14, 0},
            {17, 0},
            {20, 0},
            {23, 12},
            {23, 0},
            {26, 0},
            {29, 0},
            {32, 0},
            {35, 3},
            {35, 0}});
    verify(6, {}, "", {{11, 12}, {11, 0}, {14, 0}, {17, 0}, {20, 0}, {23, 6}, {23, 0}, {26, 0}});
    verify(5, {.single = 23}, "single read", {{11, 12}, {11, 0}, {14, 0}, {17, 0}, {20, 0}, {23, 3}});
    verify(9, {.batch = 23}, "batch read",
           {{11, 12},
            {11, 0},
            {14, 0},
            {17, 0},
            {20, 0},
            {23, 12},
            {23, 3},
            {23, 0},
            {26, 3},
            {26, 0},
            {29, 3},
            {29, 0},
            {32, 3},
            {32, 0}});
    verify(4, {.batch = 11, .single = 14, .frame = 17}, "single read", {{11, 12}, {11, 3}, {11, 0}, {14, 3}});
    verify(4, {.batch = 11, .single = 14, .frame = 11}, "malformed frame", {{11, 12}, {11, 3}, {11, 0}});
    verify(9, {.frame = 14}, "malformed frame", {{11, 12}, {11, 0}, {14, 0}});

    const auto verify_windows = [&](std::size_t count, const Faults& faults, std::string_view diagnostic,
                                    std::initializer_list<Event> expected, bool large = false) {
        std::vector<Event> trace;
        const auto admitted = std::span{bytes}.first(count * kWidth);
        const auto visit = [&](std::span<const std::byte> window) -> Result<void> {
            require(!window.empty() && window.size() % kWidth == 0, "visit borrows complete WAL frames");
            const auto begin = std::to_integer<std::size_t>(window.front());
            require(begin < admitted.size() && begin % kWidth == 0 &&
                        window.size() <= admitted.size() - begin &&
                        std::ranges::equal(window, admitted.subspan(begin, window.size())),
                    "visit borrows the exact admitted window or one complete retried frame");
            const auto offset = kStart + begin;
            trace.push_back({offset, 0, window.size()});
            if (offset == faults.frame) {
                return std::unexpected(Error{ErrorCode::corruption, "malformed frame"});
            }
            return {};
        };
        std::array<std::byte, 8 * kWidth> scratch;
        const Source source{admitted, trace, faults};
        const auto result =
            large ? visit_wal_frame_batches_with_scratch<kWidth>(source, kStart, count, visit, scratch)
                  : visit_wal_frame_batches<kWidth>(source, kStart, count, visit);
        if (diagnostic.empty()) {
            require(result.has_value(), "successful WAL window visit");
        } else {
            const auto code = diagnostic == "malformed frame" ? ErrorCode::corruption : ErrorCode::io;
            require(!result && result.error().code == code && result.error().message == diagnostic,
                    "WAL window visit preserves the first applicable diagnostic");
        }
        require(std::ranges::equal(trace, expected),
                "WAL window reads and visits follow the prescribed prefix");
    };

    verify_windows(9, {}, "", {{11, 12}, {11, 0, 12}, {23, 12}, {23, 0, 12}, {35, 3}, {35, 0, 3}});
    verify_windows(9, {.batch = 23}, "batch read",
                   {{11, 12},
                    {11, 0, 12},
                    {23, 12},
                    {23, 3},
                    {23, 0, 3},
                    {26, 3},
                    {26, 0, 3},
                    {29, 3},
                    {29, 0, 3},
                    {32, 3},
                    {32, 0, 3}});
    verify_windows(4, {.batch = 11, .single = 14}, "single read", {{11, 12}, {11, 3}, {11, 0, 3}, {14, 3}});
    verify_windows(4, {.batch = 11, .single = 17, .frame = 14}, "malformed frame",
                   {{11, 12}, {11, 3}, {11, 0, 3}, {14, 3}, {14, 0, 3}});
    verify_windows(9, {}, "", {{11, 24}, {11, 0, 24}, {35, 3}, {35, 0, 3}}, true);
    verify_windows(9, {.large = 11}, "large read", {{11, 24}, {11, 12}, {11, 0, 12}, {23, 12}, {23, 0, 12}},
                   true);
    verify_windows(9, {.batch = 23, .single = 26, .large = 11}, "single read",
                   {{11, 24}, {11, 12}, {11, 0, 12}, {23, 12}, {23, 3}, {23, 0, 3}, {26, 3}}, true);
    verify_windows(9, {.batch = 23, .single = 26, .frame = 11, .large = 11}, "malformed frame",
                   {{11, 24}, {11, 12}, {11, 0, 12}}, true);
}

/// Checks that empty padding is canonical.
void storage_padding_contract() {
    using glifistore::storage::detail::padding_is_zero;
    require(padding_is_zero({}), "empty padding is canonical");
    for (std::size_t offset = 0; offset < 16; ++offset) {
        for (std::size_t length = 1; length <= 129; ++length) {
            // The tested suffix ends at the allocation boundary in sanitizer builds.
            auto bytes = std::make_unique<std::byte[]>(offset + length);
            std::ranges::fill(std::span{bytes.get(), offset}, std::byte{255});
            const auto padding = std::span{bytes.get() + offset, length};
            require(padding_is_zero(padding), "zero padding ignores bytes before the span");
            for (auto& byte : padding) {
                byte = std::byte{0x80};
                require(!padding_is_zero(padding), "a nonzero bit in any padding byte is rejected");
                byte = std::byte{};
            }
        }
    }
}
} // namespace

/// Runs arithmetic, byte-codec, checksum and algorithm equivalence witnesses.
int main() {
    try {
        using namespace glifistore;
        checked_arithmetic_byte_oracle();
        fixed_le_contract<std::uint8_t>();
        fixed_le_contract<std::uint16_t>();
        fixed_le_contract<std::uint32_t>();
        fixed_le_contract<std::uint64_t>();
        crc_contracts();
        storage_checksum_contract();
        storage_checksum_bulk_contract();
        native_io_partition_contract();
        wal_frame_inspection_contract();
        storage_padding_contract();
        ascending_row_sort_work_contract();
        compact_row_sort_trace_contract();
        native_group_key_trace_contract();
        std::array<std::byte, 8> bytes{};
        require(core::write_le<std::uint64_t>(bytes, 0, 0x0102030405060708ULL).has_value(), "write LE");
        require(bytes[0] == std::byte{8} && bytes[7] == std::byte{1}, "LE exact bytes");
        require(core::read_le<std::uint64_t>(bytes, 0) == 0x0102030405060708ULL, "LE roundtrip");
        require(!core::read_le<std::uint64_t>(bytes, 1), "truncated LE input");
        require(!core::write_le<std::uint64_t>(bytes, std::numeric_limits<std::size_t>::max(), 0),
                "offset overflow");
        require(core::checked_add(std::uint64_t{0}, std::numeric_limits<std::uint64_t>::max()).has_value(),
                "max sum");
        require(!core::checked_add(std::numeric_limits<std::uint64_t>::max(), std::uint64_t{1}),
                "sum overflow");
        require(core::checked_multiply(std::uint64_t{0}, std::numeric_limits<std::uint64_t>::max()) == 0,
                "zero product");
        require(!core::checked_multiply(std::numeric_limits<std::uint64_t>::max(), std::uint64_t{2}),
                "product overflow");
        constexpr std::string_view check = "123456789";
        require(core::crc32c(std::as_bytes(std::span(check))) == 0xe3069283U, "CRC32C standard vector");

        memory::Arena arena(512);
        void* aligned = arena.allocate(64, 64);
        require(reinterpret_cast<std::uintptr_t>(aligned) % 64 == 0, "arena alignment");
        const auto used = arena.used_bytes();
        try {
            static_cast<void>(arena.allocate(1024, 1));
            require(false, "arena must exhaust");
        } catch (const std::bad_alloc&) {
            require(arena.used_bytes() == used, "failed allocation preserves position");
        }
        arena.deallocate(aligned, 64, 64);
        arena.reset();
        {
            std::pmr::vector<std::uint64_t> values(&arena);
            values.resize(8, 42);
            require(values[7] == 42, "PMR integration");
        }
        require(arena.high_water_bytes() >= arena.used_bytes(), "high water accounting");
        arena.reset();
        memory::Arena empty(0);
        try {
            static_cast<void>(empty.allocate(0, 1));
            require(false, "zero-capacity arena must exhaust");
        } catch (const std::bad_alloc&) {
        }

        memory::Arena exact_fit(7);
        auto* const zero = exact_fit.allocate(0, 1);
        try {
            static_cast<void>(exact_fit.allocate(std::numeric_limits<std::size_t>::max(), 1));
            require(false, "unrepresentable arena request must exhaust");
        } catch (const std::bad_alloc&) {
            require(exact_fit.used_bytes() == 1 && exact_fit.high_water_bytes() == 1,
                    "zero-byte request occupies a byte and failed growth keeps both counters");
        }
        auto* const final_extent = exact_fit.allocate(6, 1);
        require(exact_fit.used_bytes() == exact_fit.capacity_bytes(), "arena accepts exact remaining space");
        exact_fit.deallocate(final_extent, 6, 1);
        exact_fit.deallocate(zero, 0, 1);
        exact_fit.reset();
        require(exact_fit.used_bytes() == 0 && exact_fit.high_water_bytes() == 7,
                "arena reset retains the exact-fit high water");

        std::array<int, 65> values{};
        const std::array<std::uint64_t, 2> validity{1, 1};
        ColumnVector<int> vector{values, validity};
        require(vector.valid(0) == true && vector.valid(1) == false && vector.valid(64) == true,
                "bitmap boundaries");
        require(!vector.valid(65), "vector index limit");
        vector.validity = std::span(validity).first(1);
        require(!vector.valid(64), "truncated validity");
        const std::array<std::uint32_t, 2> selected{0, 64};
        require(SelectionVector{selected}.validate(65).has_value(), "valid selection");
        require(!SelectionVector{selected}.validate(64), "selection bound");
        std::cout << "foundation tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
