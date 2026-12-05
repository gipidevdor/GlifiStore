// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/ordered_sort_work.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/memory/arena.hpp"
#include "glifistore/types.hpp"
#include "glifistore/vector.hpp"
#include "storage/snapshot_checksum.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <memory_resource>
#include <new>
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

/// Verify that signed map keys preserve every comparison charged by ordinal keys.
void native_group_key_trace_contract() {
    if (!glifistore::platform::has_qualified_comparison_work()) {
        return;
    }
    using Comparison = std::array<std::int64_t, 2>;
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
        std::map<std::size_t, std::size_t, decltype(compare_rows)> rows(compare_rows);
        for (std::size_t row = 0; row < count; ++row) {
            ++rows[row];
        }
        std::size_t examined = 0;
        const auto compare_keys = [&](std::int64_t left, std::int64_t right) {
            require(examined < trace.size() && trace[examined++] == Comparison{left, right},
                    "native grouping compares the same key pair at each insertion step");
            return left < right;
        };
        std::map<std::int64_t, std::size_t, decltype(compare_keys)> groups(compare_keys);
        for (const auto key : keys) {
            ++groups[key];
        }
        require(examined == trace.size() && groups.size() == rows.size(),
                "native grouping accounts for every charged comparison");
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

/// Applies squared CRC transition matrices to advance across a zero suffix.
std::uint32_t reference_crc32c_advance_zeroes(std::uint32_t state, std::size_t count) {
    // Columns describe the image of each input bit after one zero byte.
    constexpr std::array zero{std::byte{}};
    using Columns = std::array<std::uint32_t, std::numeric_limits<std::uint32_t>::digits>;
    Columns power;
    for (std::size_t bit = 0; bit < power.size(); ++bit) {
        power[bit] = reference_crc32c_update(std::uint32_t{1} << bit, zero);
    }
    const auto apply = [](const Columns& columns, std::uint32_t value) {
        std::uint32_t result = 0;
        for (std::size_t bit = 0; bit < columns.size(); ++bit) {
            if ((value & (std::uint32_t{1} << bit)) != 0) {
                result ^= columns[bit];
            }
        }
        return result;
    };
    for (; count != 0; count >>= 1) {
        if ((count & 1U) != 0) {
            state = apply(power, state);
        }
        Columns squared;
        std::ranges::transform(power, squared.begin(), [&](auto column) { return apply(power, column); });
        power = squared;
    }
    return state;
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

/// Checks equal-length checksum complements and initial states cancel.
void storage_checksum_difference_contract() {
    using glifistore::storage::detail::storage_crc32c;
    using glifistore::storage::detail::storage_crc32c_difference;

    require(storage_crc32c_difference({}, {}) == 0, "empty CRC difference has the zero state");
    constexpr auto lengths = std::to_array<std::size_t>(
        {1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 63, 64, 255, 256, 257, 1023, 1024, 1025, 4096, 16384, 16391});
    constexpr auto offsets = std::to_array<std::size_t>({0, 1, 3, 7});
    std::uint64_t state = 0x86d4207e641b5331ULL;
    for (const auto length : lengths) {
        for (const auto offset : offsets) {
            const auto prior = std::make_unique_for_overwrite<std::byte[]>(length + offset);
            constexpr std::size_t kAfterOffset = 5;
            const auto next = std::make_unique_for_overwrite<std::byte[]>(length + kAfterOffset);
            const auto before = std::span{prior.get() + offset, length};
            const auto after = std::span{next.get() + kAfterOffset, length};
            fill_crc_input(before, state);
            fill_crc_input(after, state);

            std::vector<std::byte> difference(length);
            std::ranges::transform(before, after, difference.begin(),
                                   [](std::byte left, std::byte right) { return left ^ right; });
            const auto expected = reference_crc32c_update(0, difference);
            require(expected == (reference_crc32c(before) ^ reference_crc32c(after)),
                    "equal-length checksum complements and initial states cancel");
            require(storage_crc32c_difference(before, after) == expected &&
                        (storage_crc32c(before) ^ storage_crc32c(after)) == expected,
                    "fused CRC differs only in how it reads the same raw difference");
            require(storage_crc32c_difference(before, before) == 0,
                    "identical checksums have a zero difference");
        }
    }

    std::array<std::byte, 263> overlapping;
    fill_crc_input(overlapping, state);
    const auto left = std::span{overlapping}.first(256);
    const auto right = std::span{overlapping}.last(256);
    require(storage_crc32c_difference(left, right) == (reference_crc32c(left) ^ reference_crc32c(right)),
            "the two immutable operands can overlap through a full native group");
}

/// Checks storage CRC advances the raw state for the whole zero count.
void storage_checksum_advance_contract() {
    using glifistore::storage::detail::storage_crc32c_advance_zeroes;
    constexpr std::array<std::byte, 4097> zeroes{};
    constexpr auto highest_bit = std::size_t{1} << (std::numeric_limits<std::size_t>::digits - 1);
    constexpr auto largest = std::numeric_limits<std::size_t>::max();
    constexpr auto counts =
        std::to_array<std::size_t>({0, 1, 7, 8, 9, 127, 128, 129, 4095, 4096, 4097, 16383, 16384, 16385,
                                    64 * 1024 * 1024, highest_bit, largest - 1, largest});
    for (const std::uint32_t initial : {0U, 1U, 0x80000000U, 0x91ace78fU, 0xffffffffU}) {
        for (const auto count : counts) {
            const auto expected = reference_crc32c_advance_zeroes(initial, count);
            if (count <= zeroes.size()) {
                require(expected == reference_crc32c_update(initial, std::span{zeroes}.first(count)),
                        "large-count oracle agrees with bytewise zero advancement");
            }
            require(storage_crc32c_advance_zeroes(initial, count) == expected,
                    "storage CRC advances the raw state for the whole zero count");
            const auto first = count / 3;
            require(storage_crc32c_advance_zeroes(storage_crc32c_advance_zeroes(initial, first),
                                                  count - first) == expected,
                    "successive zero advances compose without dropping count bits");
        }
    }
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
        storage_checksum_difference_contract();
        storage_checksum_advance_contract();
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
