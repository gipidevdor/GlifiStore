// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/column/bigint_column_block.hpp"
#include "storage/paged/bigint_column_page.hpp"
#include "storage/paged/column_segment.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::storage::detail::BigintBlockSelection;
using glifistore::storage::detail::BigintColumnBlockView;
using glifistore::storage::detail::encode_bigint_column_block;
using glifistore::storage::detail::kBigintColumnBlockBytes;
using glifistore::storage::detail::kBigintColumnBlockRows;

constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
constexpr auto kMax = std::numeric_limits<std::int64_t>::max();

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string{message});
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Compares the returned diagnostic with the error expected by the fixture.
template <typename T>
void expect_error(const glifistore::Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

constexpr std::array kGolden{
    std::byte{'G'},  std::byte{'C'},  std::byte{'B'},  std::byte{'1'},  std::byte{5},
    std::byte{0},    std::byte{2},    std::byte{1},    std::byte{0xfe}, std::byte{0xff},
    std::byte{0xff}, std::byte{0xff}, std::byte{0xff}, std::byte{0xff}, std::byte{0xff},
    std::byte{0x7f}, std::byte{0x1d}, std::byte{0x70}, std::byte{0x03},
};

/// Reads one validity bit and treats an omitted bitmap as all valid.
bool valid(std::span<const std::uint64_t> validity, std::size_t row) {
    return validity.empty() || ((validity[row / 64] >> (row % 64)) & 1U) != 0;
}

void compare_dense_copy(const BigintColumnBlockView& block, std::span<const std::int64_t> values) {
    std::array<std::int64_t, kBigintColumnBlockRows> scratch;
    scratch.fill(42);
    const auto output = std::span{scratch}.first(values.size());
    if (block.has_nulls()) {
        expect_error(block.copy_dense_values(output), ErrorCode::invalid_argument,
                     "a block with NULLs cannot enter the native dense destination");
        require(std::ranges::all_of(scratch, [](auto value) { return value == 42; }),
                "rejected dense transfer writes no values");
    } else {
        require(block.copy_dense_values(output).has_value() && std::ranges::equal(output, values),
                "complete native tile reconstructs the exact signed values");
        require(std::ranges::all_of(std::span{scratch}.subspan(values.size()),
                                    [](auto value) { return value == 42; }),
                "dense tile leaves the unused destination tail untouched");
    }
    expect_error(block.copy_dense_values(output.subspan(1)), ErrorCode::invalid_argument,
                 "a short destination is rejected before copying");
}

/// Compares decoded values, NULL lanes and inclusive selection masks with a scalar oracle.
void compare_scalar(const BigintColumnBlockView& block, std::span<const std::int64_t> values,
                    std::span<const std::uint64_t> validity, std::span<const std::int64_t> boundaries) {
    require(block.size() == values.size(), "logical block count matches input column");
    compare_dense_copy(block, values);
    for (std::size_t row = 0; row < values.size(); ++row) {
        const auto decoded = take(block.value_at(row));
        if (valid(validity, row)) {
            require(decoded == values[row], "decoded BIGINT agrees with scalar row");
        } else {
            require(!decoded, "decoded invalid lane is NULL");
        }
    }
    expect_error(block.value_at(values.size()), ErrorCode::invalid_argument,
                 "read at logical end is rejected");
    for (const auto lower : boundaries) {
        for (const auto upper : boundaries) {
            BigintBlockSelection expected{};
            for (std::size_t row = 0; row < values.size(); ++row) {
                if (valid(validity, row) && lower <= values[row] && values[row] <= upper) {
                    expected[row / 64] |= std::uint64_t{1} << (row % 64);
                }
            }
            require(block.select_inclusive(lower, upper) == expected, "inclusive filter preserves ordinals");
        }
    }
}

/// Checks that all-NULL block has zero base and no delta payload.
void canonical_golden_and_null_lanes() {
    std::array<std::int64_t, 5> values{-2, kMax, 1, -1, 1};
    constexpr std::array<std::uint64_t, 1> validity{0x1d};
    const auto encoded = take(encode_bigint_column_block({values, validity}));
    require(std::ranges::equal(encoded, kGolden), "exact nullable block encoding");
    values[1] = kMin;
    require(take(encode_bigint_column_block({values, validity})) == encoded,
            "NULL lane contents cannot affect encoded bytes");

    constexpr std::array<std::int64_t, 6> boundaries{kMin, -2, -1, 0, 1, kMax};
    compare_scalar(take(BigintColumnBlockView::open(encoded)), values, validity, boundaries);

    constexpr std::array<std::uint64_t, 1> all_valid{0x1f};
    const auto dense = take(encode_bigint_column_block({values, {}}));
    require(dense == take(encode_bigint_column_block({values, all_valid})),
            "explicit all-valid input canonicalizes to dense mode");
    require(dense[7] == std::byte{}, "dense mode stores no validity bitmap");
    compare_scalar(take(BigintColumnBlockView::open(dense)), values, all_valid, boundaries);

    constexpr std::array<std::uint64_t, 1> all_null{0};
    const auto nullable = take(encode_bigint_column_block({values, all_null}));
    require(nullable.size() == 17 && std::ranges::all_of(std::span{nullable}.subspan(8),
                                                         [](std::byte byte) { return byte == std::byte{}; }),
            "all-NULL block has zero base and no delta payload");
    compare_scalar(take(BigintColumnBlockView::open(nullable)), values, all_null, boundaries);
}

/// Checks canonical minimal width across all 65 widths.
void all_widths_and_bitmap_word_boundaries() {
    constexpr std::array<std::uint64_t, 2> validity{0xbfff'ffff'ffff'ffff, 0b101};
    for (unsigned width = 0; width <= 64; ++width) {
        const auto maximum = width == 64 ? kMax : kMin + static_cast<std::int64_t>((1ULL << width) - 1);
        std::array<std::int64_t, 67> values{};
        for (std::size_t row = 0; row < values.size(); ++row) {
            values[row] = row % 7 == 0 ? kMin : maximum;
        }
        if (width >= 2) {
            values[2] = kMin + 1;
            values[3] = maximum - 1;
        }
        for (const auto bitmap :
             {std::span<const std::uint64_t>{}, std::span<const std::uint64_t>{validity}}) {
            const auto encoded = take(encode_bigint_column_block({values, bitmap}));
            require(encoded[6] == static_cast<std::byte>(width),
                    "canonical minimal width across all 65 widths");

            const auto payload_start = std::size_t{16} + (bitmap.empty() ? 0 : (values.size() + 7) / 8);
            const auto bit_count = values.size() * width;
            std::vector<std::byte> reference((bit_count + 7) / 8);
            std::array<std::byte, 9> reference_validity{};
            for (std::size_t row = 0; row < values.size(); ++row) {
                if (!valid(bitmap, row)) {
                    continue;
                }
                reference_validity[row / 8] |= static_cast<std::byte>(1U << (row % 8));
                const auto delta = static_cast<std::uint64_t>(values[row]) - static_cast<std::uint64_t>(kMin);
                for (unsigned bit = 0; bit < width; ++bit) {
                    if (((delta >> bit) & 1U) != 0) {
                        const auto address = row * width + bit;
                        reference[address / 8] |= static_cast<std::byte>(1U << (address % 8));
                    }
                }
            }
            require(std::ranges::equal(std::span{encoded}.subspan(payload_start), reference),
                    "every packed bit matches independent per-bit encoder");
            if (bitmap.empty()) {
                constexpr std::array all_present{std::numeric_limits<std::uint64_t>::max(),
                                                 std::uint64_t{0b111}};
                require(take(encode_bigint_column_block({values, all_present})) == encoded,
                        "explicit all-valid input preserves the dense bytes at every width");
            } else {
                require(std::ranges::equal(std::span{encoded}.subspan(16, 9), reference_validity),
                        "nullable validity bytes match independent ordinal bits");
            }

            const std::array boundaries{kMin, kMin + 1, maximum, std::int64_t{0}, kMax};
            compare_scalar(take(BigintColumnBlockView::open(encoded)), values, bitmap, boundaries);
        }
    }
}

/// Checks capacity and invalid geometry at the largest admitted encoded block.
void maximum_block_and_admission() {
    std::array<std::int64_t, kBigintColumnBlockRows> rows;
    std::ranges::fill(rows, kMax);
    rows[0] = kMin;
    rows.back() = 1;
    std::array<std::uint64_t, 4> validity;
    validity.fill(std::numeric_limits<std::uint64_t>::max());
    validity[0] ^= std::uint64_t{1} << 1;

    const auto encoded = take(encode_bigint_column_block({rows, validity}));
    require(encoded.size() == kBigintColumnBlockBytes, "maximum block reaches exact admitted byte bound");
    constexpr std::array<std::int64_t, 5> boundaries{kMin, -1, 0, 1, kMax};
    compare_scalar(take(BigintColumnBlockView::open(encoded)), rows, validity, boundaries);

    const std::array<std::int64_t, kBigintColumnBlockRows + 1> too_many{};
    expect_error(encode_bigint_column_block({too_many, {}}), ErrorCode::limit, "excess rows rejected");
    expect_error(encode_bigint_column_block({{}, {}}), ErrorCode::invalid_argument, "empty block rejected");
    expect_error(encode_bigint_column_block({rows, std::span{validity}.first(3)}),
                 ErrorCode::invalid_argument, "truncated input bitmap rejected");
    expect_error(encode_bigint_column_block({std::span{rows}.first(1), validity}),
                 ErrorCode::invalid_argument, "excess input bitmap words rejected");
    expect_error(encode_bigint_column_block({std::span{rows}.first(1), std::span{validity}.first(1)}),
                 ErrorCode::invalid_argument, "set input bitmap padding rejected");
}

/// Checks that unaligned word and exact-length tail reads match scalar values.
void unaligned_exact_extent_at_word_boundaries() {
    constexpr auto sign_bit = std::uint64_t{1} << 63;
    constexpr std::array counts{2U,  3U,  4U,  5U,  6U,   7U,   8U,   9U,   15U,  16U,  17U,  31U, 32U,
                                33U, 63U, 64U, 65U, 127U, 128U, 129U, 191U, 192U, 193U, 255U, 256U};
    for (unsigned width = 0; width <= 64; ++width) {
        const auto mask = std::numeric_limits<std::uint64_t>::max() >> (width == 0 ? 0 : 64 - width);
        for (const auto count : counts) {
            std::array<std::int64_t, kBigintColumnBlockRows> values{};
            BigintBlockSelection dense{};
            BigintBlockSelection validity{};
            for (std::size_t row = 0; row < count; ++row) {
                auto delta = width == 0 ? 0 : (row * 0x9e37'79b9'7f4a'7c15ULL) & mask;
                if (width != 0 && row == 1) {
                    delta = mask;
                }
                values[row] = delta < sign_bit ? kMin + static_cast<std::int64_t>(delta)
                                               : static_cast<std::int64_t>(delta - sign_bit);
                const auto bit = std::uint64_t{1} << (row % 64);
                dense[row / 64] |= bit;
                if (row % 3 != 2) {
                    validity[row / 64] |= bit;
                }
            }

            const auto input = std::span{values}.first(count);
            const auto words = std::span<const std::uint64_t>{validity}.first((count + 63) / 64);
            for (const auto bits : {std::span<const std::uint64_t>{}, words}) {
                const auto encoded = take(encode_bigint_column_block({input, bits}));
                const auto storage = std::make_unique_for_overwrite<std::byte[]>(encoded.size() + 1);
                const std::span shifted{storage.get() + 1, encoded.size()};
                std::ranges::copy(encoded, shifted.begin());
                const auto view = take(BigintColumnBlockView::open(shifted));
                compare_dense_copy(view, input);
                require(view.select_inclusive(kMin, kMax) == (bits.empty() ? dense : validity),
                        "wide mask preserves valid ordinals at every checked word boundary");
                BigintBlockSelection zeroes{};
                for (std::size_t row = 0; row < count; ++row) {
                    const auto expected = valid(bits, row) ? std::optional{values[row]} : std::nullopt;
                    require(take(view.value_at(row)) == expected,
                            "unaligned word and exact-length tail reads match scalar values");
                    if (expected == kMin) {
                        zeroes[row / 64] |= std::uint64_t{1} << (row % 64);
                    }
                }
                if (width == 1) {
                    require(view.select_inclusive(kMin, kMin) == zeroes,
                            "single-bit complement preserves NULLs and padding at exact extent");
                }
                if (width == 8 || width == 16 || width == 32 || width == 64) {
                    const std::array boundaries{kMin, kMin + 1, values[1] - 1, values[1], kMax};
                    compare_scalar(view, input, bits, boundaries);
                }
            }
        }
    }
}

/// Checks that grouped range fixture has a seven-bit delta width.
void grouped_seven_bit_selection() {
    constexpr std::int64_t base = -59;
    constexpr std::array boundaries{kMin,      base - 1,   base,       base + 1,   base + 37,
                                    base + 99, base + 126, base + 127, base + 128, kMax};
    for (const auto rows : {7U,  8U,  9U,  15U, 16U, 17U, 63U, 64U, 65U, 66U,  67U,  68U,  69U,  70U, 71U,
                            72U, 73U, 74U, 75U, 76U, 77U, 78U, 79U, 80U, 127U, 128U, 129U, 255U, 256U}) {
        std::array<std::int64_t, kBigintColumnBlockRows> values{};
        BigintBlockSelection validity{};
        for (std::size_t row = 0; row < rows; ++row) {
            values[row] = base + static_cast<std::int64_t>((row * 43) % 128);
            if (row % 3 != 2) {
                validity[row / 64] |= std::uint64_t{1} << (row % 64);
            }
        }
        values[1] = base + 127;
        const auto input = std::span{values}.first(rows);
        const auto words = std::span<const std::uint64_t>{validity}.first((rows + 63) / 64);
        for (const auto bits : {std::span<const std::uint64_t>{}, words}) {
            const auto encoded = take(encode_bigint_column_block({input, bits}));
            require(encoded[6] == std::byte{7}, "grouped range fixture has a seven-bit delta width");
            const auto storage = std::make_unique_for_overwrite<std::byte[]>(encoded.size() + 1);
            const std::span shifted{storage.get() + 1, encoded.size()};
            std::ranges::copy(encoded, shifted.begin());
            compare_scalar(take(BigintColumnBlockView::open(shifted)), input, bits, boundaries);
        }
    }
}

/// Checks that fixture uses compact packed width.
void packed_subbyte_selection() {
    constexpr std::int64_t kBase = -19;
    for (const auto width : {2U, 3U, 4U, 5U, 6U}) {
        const auto maximum = (std::uint64_t{1} << width) - 1;
        std::vector<std::int64_t> boundaries;
        for (auto bound = kBase - 1; bound <= kBase + static_cast<std::int64_t>(maximum) + 1; ++bound) {
            boundaries.push_back(bound);
        }
        for (const auto rows : {2U, 3U, 15U, 16U, 17U, 31U, 32U, 33U, 63U, 64U, 65U, 127U, 128U, 129U, 191U,
                                192U, 193U, 255U, 256U}) {
            std::array<std::int64_t, kBigintColumnBlockRows> values{};
            BigintBlockSelection validity{};
            for (std::size_t row = 0; row < rows; ++row) {
                values[row] = kBase + static_cast<std::int64_t>(((row ^ (row >> 3)) * 13) & maximum);
                if (row % 7 != 2 && row % 5 != 3) {
                    validity[row / 64] |= std::uint64_t{1} << (row % 64);
                }
            }
            values[1] = kBase + static_cast<std::int64_t>(maximum);
            const auto input = std::span{values}.first(rows);
            const auto bitmap = std::span<const std::uint64_t>{validity}.first((rows + 63) / 64);
            for (const auto bits : {std::span<const std::uint64_t>{}, bitmap}) {
                const auto encoded = take(encode_bigint_column_block({input, bits}));
                require(encoded[6] == static_cast<std::byte>(width), "fixture uses compact packed width");
                const auto storage = std::make_unique_for_overwrite<std::byte[]>(encoded.size() + 1);
                const std::span unaligned{storage.get() + 1, encoded.size()};
                std::ranges::copy(encoded, unaligned.begin());
                compare_scalar(take(BigintColumnBlockView::open(unaligned)), input, bits, boundaries);
            }
        }
    }
}

/// Rejects malformed or noncanonical column blocks without changing their bytes.
void malformed_block_rejection() {
    for (std::size_t length = 0; length < kGolden.size(); ++length) {
        expect_error(BigintColumnBlockView::open(std::span{kGolden}.first(length)), ErrorCode::corruption,
                     "truncated column block rejected");
    }
    auto trailing = std::vector<std::byte>(kGolden.begin(), kGolden.end());
    trailing.push_back(std::byte{});
    expect_error(BigintColumnBlockView::open(trailing), ErrorCode::corruption, "trailing byte rejected");
    const std::vector<std::byte> oversized(kBigintColumnBlockBytes + 1);
    expect_error(BigintColumnBlockView::open(oversized), ErrorCode::corruption, "oversized block rejected");

    for (const auto& [offset, byte] :
         {std::pair{0U, std::byte{'X'}}, std::pair{4U, std::byte{0}}, std::pair{5U, std::byte{1}},
          std::pair{6U, std::byte{65}}, std::pair{7U, std::byte{2}}, std::pair{16U, std::byte{0x9d}},
          std::pair{16U, std::byte{0x1f}}, std::pair{17U, std::byte{0x74}}, std::pair{17U, std::byte{0x71}},
          std::pair{18U, std::byte{0x83}}}) {
        auto damaged = kGolden;
        damaged[offset] = byte;
        const auto preserved = damaged;
        expect_error(BigintColumnBlockView::open(damaged), ErrorCode::corruption,
                     "invalid header, padding, base, NULL delta or validity mode rejected");
        require(damaged == preserved, "rejected column input stays byte-identical");
    }

    auto too_wide = kGolden;
    too_wide[17] = std::byte{0x50};
    too_wide[18] = std::byte{0x01};
    expect_error(BigintColumnBlockView::open(too_wide), ErrorCode::corruption,
                 "nonminimal bit width rejected");

    auto overflowing = kGolden;
    std::ranges::fill(std::span{overflowing}.subspan(8, 8), std::byte{0xff});
    expect_error(BigintColumnBlockView::open(overflowing), ErrorCode::corruption,
                 "unsigned base plus delta overflow rejected");

    constexpr std::array<std::int64_t, 4> values{};
    constexpr std::array<std::uint64_t, 1> all_null{0};
    auto invalid_null = take(encode_bigint_column_block({values, all_null}));
    invalid_null[8] = std::byte{1};
    expect_error(BigintColumnBlockView::open(invalid_null), ErrorCode::corruption,
                 "nonzero all-NULL base rejected");
}

/// Checks dense validation reports the earliest overflowing row.
void dense_validation_preserves_error_ordinals() {
    constexpr std::size_t kFirstNonzero = 65;
    for (const auto width : {1U, 8U, 16U, 32U, 64U}) {
        const auto maximum = width == 64 ? kMax : kMin + static_cast<std::int64_t>((1ULL << width) - 1);
        std::array<std::int64_t, 130> values;
        values.fill(kMin);
        values[kFirstNonzero] = maximum;
        values.back() = maximum;
        const auto encoded = take(encode_bigint_column_block({values, {}}));
        auto corrupt = encoded;
        std::ranges::fill(std::span{corrupt}.subspan(8, 8), std::byte{0xff});
        const auto overflow = BigintColumnBlockView::open(corrupt);
        expect_error(overflow, ErrorCode::corruption, "multiple dense overflows are rejected");
        require(overflow.error().offset == kFirstNonzero &&
                    overflow.error().message == "BIGINT column delta overflows",
                "dense validation reports the earliest overflowing row");

        corrupt = encoded;
        auto payload = std::span{corrupt}.subspan(16);
        std::ranges::fill(payload, std::byte{0xff});
        if (width == 1) {
            payload.back() = std::byte{0x03};
        }
        const auto missing_base = BigintColumnBlockView::open(corrupt);
        expect_error(missing_base, ErrorCode::corruption, "dense block without its base is rejected");
        require(missing_base.error().message == "noncanonical BIGINT column block",
                "absent base reaches canonicality validation");

        std::ranges::fill(payload, std::byte{});
        const auto excessive_width = BigintColumnBlockView::open(corrupt);
        expect_error(excessive_width, ErrorCode::corruption, "dense block with nonminimal width is rejected");
        require(excessive_width.error().message == "noncanonical BIGINT column block",
                "nonminimal width reaches canonicality validation");
    }
}

/// Checks that nullable validation preserves the earliest corruption diagnosis.
void nullable_validation_preserves_error_ordinals() {
    std::array<std::int64_t, 130> values;
    values.fill(kMin);
    values[65] = kMin + 1;
    values[129] = kMin + 1;
    constexpr auto all = std::numeric_limits<std::uint64_t>::max();
    constexpr std::array validity{all >> 1, all, std::uint64_t{0b10}};
    const auto encoded = take(encode_bigint_column_block({values, validity}));
    require(encoded[6] == std::byte{1}, "competing nullable errors use width one");
    const auto fail_at = [](std::span<const std::byte> bytes, std::size_t row, std::string_view message) {
        const auto result = BigintColumnBlockView::open(bytes);
        expect_error(result, ErrorCode::corruption, "invalid nullable delta is rejected");
        require(result.error().offset == row && result.error().message == message,
                "nullable validation preserves the earliest corruption diagnosis");
    };
    auto corrupt = encoded;
    auto deltas = std::span{corrupt}.subspan(16 + 17);
    deltas.back() |= std::byte{1};
    fail_at(corrupt, 128, "nonzero BIGINT column delta for NULL");
    std::ranges::fill(std::span{corrupt}.subspan(8, 8), std::byte{0xff});
    fail_at(corrupt, 65, "BIGINT column delta overflows");
    deltas[7] |= std::byte{0x80};
    fail_at(corrupt, 63, "nonzero BIGINT column delta for NULL");

    corrupt = encoded;
    std::ranges::fill(std::span{corrupt}.subspan(16, 16), std::byte{0xff});
    corrupt[32] = std::byte{0x03};
    fail_at(corrupt, 0, "noncanonical BIGINT column block");

    constexpr std::array<std::uint64_t, 3> absent{};
    auto all_null = take(encode_bigint_column_block({values, absent}));
    const auto view = take(BigintColumnBlockView::open(all_null));
    require(!take(view.value_at(129)) && view.select_inclusive(kMin, kMax) == BigintBlockSelection{},
            "multiword all-NULL block has no valid ordinals");
    all_null[8] = std::byte{1};
    fail_at(all_null, 0, "noncanonical BIGINT column block");
}

/// A V3 column page is usable only under its exact segment and schema binding.
void paged_column_block_binding() {
    namespace paged = glifistore::storage::paged;
    constexpr paged::PageRef ref{7, 3};
    constexpr paged::Anchor anchor{4, 12, {34, 57}, {12, 4}};
    const paged::BigintColumnPageBinding binding{1, 3, 5, 256, 7, 3, true};
    const std::array values{kMin, std::int64_t{0}, kMax};
    const std::array validity{std::uint64_t{0b101}};
    const auto encoded =
        take(paged::encode_bigint_column_page(ref, anchor.identity, binding, {values, validity}));
    auto block = take(paged::open_bigint_column_page(encoded, anchor, ref, binding));
    const std::array boundaries{kMin, std::int64_t{-1}, std::int64_t{0}, kMax};
    compare_scalar(block, values, validity, boundaries);
    expect_error(block.value_at(3), ErrorCode::invalid_argument, "short final block bounds its last lane");

    auto other = binding;
    other.column += 1;
    expect_error(paged::open_bigint_column_page(encoded, anchor, ref, other), ErrorCode::corruption,
                 "identical values do not authorize a different column");
    other = binding;
    other.first_ordinal += kBigintColumnBlockRows;
    expect_error(paged::open_bigint_column_page(encoded, anchor, ref, other), ErrorCode::corruption,
                 "page must own the exact ordinal interval");
    expect_error(paged::open_bigint_column_page(encoded, anchor, {ref.id, ref.birth + 1}, binding),
                 ErrorCode::corruption, "birth binds the physical incarnation");

    other = binding;
    other.nullable = false;
    expect_error(paged::open_bigint_column_page(encoded, anchor, ref, other), ErrorCode::corruption,
                 "the V3 block cannot supply NULL to a NOT NULL schema");
    expect_error(paged::encode_bigint_column_page(ref, anchor.identity, other, {values, validity}),
                 ErrorCode::invalid_argument, "a private plan rejects NULL prior to producing an image");
    const auto dense = take(paged::encode_bigint_column_page(ref, anchor.identity, other, {values, {}}));
    require(!take(paged::open_bigint_column_page(dense, anchor, ref, other)).has_nulls(),
            "a dense signed-extreme page satisfies the schema");

    const auto header = take(paged::decode_page(encoded));
    const auto rewrapped = std::span{encoded}.subspan(paged::kPageHeaderBytes, header.payload_size);
    std::vector<std::byte> payload(rewrapped.begin(), rewrapped.end());
    constexpr std::size_t nested_tag = 40;
    payload[nested_tag] = std::byte{};
    const auto malformed =
        take(paged::encode_page(paged::PageKind::column_block, ref, anchor.identity, payload));
    const auto error = paged::open_bigint_column_page(malformed, anchor, ref, binding);
    expect_error(error, ErrorCode::corruption, "nested block tag is checked after the valid V3 envelope");
    const auto competing = paged::open_bigint_column_page(malformed, anchor, ref, other);
    require(!competing && competing.error().code == error.error().code &&
                competing.error().message == error.error().message &&
                competing.error().offset == error.error().offset,
            "schema nullability cannot preempt the nested codec's first ordered failure");
    other.column += 1;
    const auto unbound = paged::open_bigint_column_page(malformed, anchor, ref, other);
    require(!unbound && unbound.error().message == "paged BIGINT column owner differs",
            "mismatched owner wins against malformed nested data");
}

namespace paged = glifistore::storage::paged;

struct SegmentFixture {
    static constexpr paged::Identity identity{127, 211};
    static constexpr paged::ColumnSegmentBinding owner{9, 3, 5};
    static constexpr std::uint64_t birth = 7;

    [[nodiscard]] paged::SegmentPageAppender append() {
        return [this](const paged::SegmentPageEncoder& encoder) -> glifistore::Result<paged::PageRef> {
            const paged::PageRef ref{pages.size() + 1, birth};
            auto image = encoder(ref);
            if (!image) {
                return std::unexpected(std::move(image.error()));
            }
            pages.push_back(std::move(*image));
            return ref;
        };
    }

    [[nodiscard]] paged::SegmentPageReader reader() {
        return [this](paged::PageRef ref, paged::PageKind kind,
                      std::span<std::byte> output) -> glifistore::Result<void> {
            require(ref.id != 0 && ref.id <= pages.size() && ref.birth == birth &&
                        output.size() == paged::kPageBytes,
                    "read callback is bounded to prepared pages");
            if (kind == paged::PageKind::segment_manifest) {
                ++manifest_reads;
            } else if (kind == paged::PageKind::column_directory) {
                ++directory_reads;
            } else if (kind == paged::PageKind::column_block) {
                ++data_reads;
            }
            std::ranges::copy(pages[ref.id - 1], output.begin());
            return {};
        };
    }

    [[nodiscard]] paged::Anchor anchor() const noexcept {
        const auto root = pages.size() + 1;
        return {birth, root, identity, {root, birth}};
    }

    [[nodiscard]] static paged::RowDirectoryEntry locator(std::uint64_t ordinal) noexcept {
        return {ordinal * 3 + 1, birth - ordinal % 2, paged::SegmentRowLocation{owner.segment, ordinal}};
    }

    [[nodiscard]] static paged::TableDescriptor table(paged::PageRef manifest, std::uint64_t rows) noexcept {
        return {owner.table,
                owner.schema_version,
                birth,
                locator(rows - 1).row_id,
                glifistore::StorageMode::column,
                {},
                {},
                {},
                manifest,
                rows};
    }

    [[nodiscard]] static paged::SegmentWitnessReader row_source() {
        return [](std::uint64_t ordinal) -> glifistore::Result<paged::SegmentRowWitness> {
            const auto row = locator(ordinal);
            return paged::SegmentRowWitness{row.row_id, row.version};
        };
    }

    [[nodiscard]] static paged::ColumnSegmentBlockSource data_source() {
        return [](std::uint64_t first, std::uint32_t column, std::span<std::int64_t> values,
                  std::span<std::uint64_t> validity) -> glifistore::Result<void> {
            for (std::size_t lane = 0; lane < values.size(); ++lane) {
                const auto ordinal = first + lane;
                values[lane] = column == 0 ? kMin + static_cast<std::int64_t>(ordinal)
                                           : static_cast<std::int64_t>(ordinal + column);
                if (!validity.empty() && ordinal % 3 != 1) {
                    validity[lane / 64] |= std::uint64_t{1} << (lane % 64);
                }
            }
            return {};
        };
    }

    std::vector<paged::PageImage> pages;
    std::size_t manifest_reads = 0;
    std::size_t directory_reads = 0;
    std::size_t data_reads = 0;
};

/// Exercise exact typed coordinates, NULLs, type-tag binding and later malformed lanes.
void durable_typed_coordinate_segment() {
    using namespace glifistore;
    const std::array columns{
        Column{"id", SqlType::bigint, true, false},
        Column{"flag", SqlType::boolean},
        Column{"day", SqlType::date, false, false},
        Column{.name = "instant",
               .type = SqlType::timestamp,
               .nullable = false,
               .fractional_seconds_precision = 3},
        Column{.name = "amount", .type = SqlType::decimal, .decimal_precision = 6, .decimal_scale = 2},
        Column{.name = "clock", .type = SqlType::time, .nullable = false, .fractional_seconds_precision = 0},
        Column{"zone_time", SqlType::time_with_zone, false, false},
        Column{"zone_stamp", SqlType::timestamp_with_zone, false, false},
        Column{"months", SqlType::year_month_interval, false, false},
        Column{"duration", SqlType::day_time_interval, false, false}};
    const auto coordinate = [](std::uint64_t ordinal, std::size_t column) -> std::int64_t {
        const auto row = static_cast<std::int64_t>(ordinal);
        switch (column) {
        case 0:
            return -row;
        case 1:
            return row % 2;
        case 2:
            return row % 100 - 50;
        case 3:
            return -row * 1000;
        case 4:
            return row - 500;
        case 5:
            return row % 3600 * 1'000'000;
        case 6:
            return row * 17;
        case 7:
            return row * -37;
        case 8:
            return row - 100;
        default:
            return row * 999;
        }
    };
    const paged::ColumnSegmentBlockSource source = [&](std::uint64_t first, std::uint32_t column,
                                                       std::span<std::int64_t> values,
                                                       std::span<std::uint64_t> validity) -> Result<void> {
        for (std::size_t lane = 0; lane < values.size(); ++lane) {
            values[lane] = coordinate(first + lane, column);
            if (!validity.empty() && (first + lane) % 3 != 1) {
                validity[lane / 64] |= std::uint64_t{1} << (lane % 64);
            }
        }
        return {};
    };
    const auto oracle = [&](std::uint64_t ordinal) -> std::vector<Value> {
        return {Value{coordinate(ordinal, 0)},
                ordinal % 3 == 1 ? Value{} : Value{coordinate(ordinal, 1) != 0},
                Value{take(Date::from_days(static_cast<std::int32_t>(coordinate(ordinal, 2))))},
                Value{take(Timestamp::from_microseconds(coordinate(ordinal, 3)))},
                ordinal % 3 == 1 ? Value{} : Value{take(Decimal::from_parts(coordinate(ordinal, 4), 2))},
                Value{take(Time::from_coordinate(coordinate(ordinal, 5)))},
                Value{take(TimeWithZone::from_coordinate(coordinate(ordinal, 6)))},
                Value{take(TimestampWithZone::from_coordinate(coordinate(ordinal, 7)))},
                Value{take(YearMonthInterval::from_coordinate(coordinate(ordinal, 8)))},
                Value{take(DayTimeInterval::from_coordinate(coordinate(ordinal, 9)))}};
    };
    constexpr auto group_rows = 7 * kBigintColumnBlockRows;
    constexpr std::uint64_t rows = 4 * group_rows + 5;
    SegmentFixture packed;
    const auto manifest = take(paged::write_column_segment(packed.identity, packed.owner, rows, columns,
                                                           packed.row_source(), source, packed.append()));
    const auto bound = take(paged::column_segment_page_count(rows, columns.size()));
    require(packed.pages.size() < bound, "typed packed carriers fit fewer than their ordinary frame bound");
    const auto read = packed.reader();
    const auto descriptor = packed.table(manifest, rows);
    auto segment = take(paged::ColumnSegmentReader::open(packed.anchor(), descriptor, columns, read));
    for (const auto ordinal : std::array<std::uint64_t, 4>{0, 1, group_rows, rows - 1}) {
        const auto locator = packed.locator(ordinal);
        const auto row = take(segment.row(locator));
        const auto point =
            take(paged::ColumnSegmentReader::read_point(packed.anchor(), descriptor, columns, read, locator));
        require(row.values == oracle(ordinal) && point.values == row.values,
                "typed standalone and packed group coordinates reconstruct the exact logical values");
        if (const auto* decimal = std::get_if<Decimal>(&row.values[4])) {
            require(decimal->scale() == 2, "DECIMAL retains the exact declared scale");
        }
    }
    Row reused;
    reused.values.reserve(columns.size());
    const auto* destination = reused.values.data();
    for (const auto ordinal :
         std::array<std::uint64_t, 9>{0, 1, 2, kBigintColumnBlockRows - 1, kBigintColumnBlockRows,
                                      kBigintColumnBlockRows + 1, group_rows, rows - 1, 0}) {
        const auto bytes = take(segment.row_into(packed.locator(ordinal), reused));
        // The two nullable lanes have present widths 2 and 10; NULL has only its one-byte tag.
        const std::size_t expected_bytes = ordinal % 3 == 1 ? 70 : 80;
        require(reused.values == oracle(ordinal) && reused.values.data() == destination &&
                    bytes == expected_bytes,
                "reused typed row retains exact tagged bytes, values and capacity across checked tiles");
    }
    const std::array<std::size_t, 3> projected{1, 4, 9};
    Row selected;
    require(segment.project_row_into(packed.locator(1), projected, selected).has_value() &&
                selected.values ==
                    std::vector<Value>{Value{}, Value{}, Value{take(DayTimeInterval::from_coordinate(999))}},
            "a typed projection retains SQL NULL and exact interval coordinates");
    expect_error(segment.value(packed.locator(0), 1), ErrorCode::invalid_argument,
                 "a BOOLEAN coordinate cannot escape through a BIGINT API");
    std::array<std::int64_t, columns.size()> integers{};
    expect_error(segment.copy_dense_row(packed.locator(0), integers), ErrorCode::invalid_argument,
                 "a mixed segment does not admit a dense SQL BIGINT row strategy");
    require(segment.verify_storage().has_value(),
            "full typed storage verification checks every carrier and block");

    SegmentFixture short_rows;
    const auto short_manifest =
        take(paged::write_column_segment(short_rows.identity, short_rows.owner, 3, columns,
                                         short_rows.row_source(), source, short_rows.append()));
    const auto short_descriptor = short_rows.table(short_manifest, 3);
    const auto short_read = short_rows.reader();
    const auto flag_image = short_rows.pages.at(2);
    const auto header = take(paged::decode_page(flag_image));
    const auto body = std::span{flag_image}.subspan(paged::kPageHeaderBytes, header.payload_size);
    require(body[44] == std::byte{4} && body[45] == std::byte{},
            "typed group records the stable BOOLEAN schema tag");
    std::vector<std::byte> malformed_tag(body.begin(), body.end());
    malformed_tag[44] = std::byte{5};
    short_rows.pages.at(2) =
        take(paged::encode_page(header.kind, header.ref, header.identity, malformed_tag));
    auto wrong_type =
        take(paged::ColumnSegmentReader::open(short_rows.anchor(), short_descriptor, columns, short_read));
    expect_error(wrong_type.row(short_rows.locator(0)), ErrorCode::corruption,
                 "a group with a valid envelope and mismatched type rejects");
    expect_error(wrong_type.verify_coordinate_row_storage(short_rows.locator(0)), ErrorCode::corruption,
                 "clean-group verification cannot retain a mismatched declared type");
    auto forged = std::vector<std::byte>(body.first(50).begin(), body.first(50).end());
    const std::array<std::int64_t, 3> wrong{0, 2, 1};
    const auto bad_block = take(encode_bigint_column_block({wrong, {}}));
    forged[48] = static_cast<std::byte>(bad_block.size() & 0xffU);
    forged[49] = static_cast<std::byte>(bad_block.size() >> 8U);
    forged.insert(forged.end(), bad_block.begin(), bad_block.end());
    short_rows.pages.at(2) = take(paged::encode_page(header.kind, header.ref, header.identity, forged));
    auto bad_lane =
        take(paged::ColumnSegmentReader::open(short_rows.anchor(), short_descriptor, columns, short_read));
    const auto bad_row = bad_lane.row(short_rows.locator(0));
    expect_error(bad_row, ErrorCode::corruption,
                 "typed tile validation rejects a malformed later BOOLEAN lane before exposing row zero");
    auto bad_retained =
        take(paged::ColumnSegmentReader::open(short_rows.anchor(), short_descriptor, columns, short_read));
    const auto retained = bad_retained.verify_coordinate_row_storage(short_rows.locator(0));
    expect_error(retained, ErrorCode::corruption,
                 "clean-group verification rejects a malformed later BOOLEAN lane");
    require(retained.error().message == bad_row.error().message,
            "verification preserves the first reached typed-domain diagnostic");
    expect_error(bad_lane.row_into(short_rows.locator(0), reused), ErrorCode::corruption,
                 "a rejected tile cannot publish its previously decoded row or extent");
    expect_error(paged::ColumnSegmentReader::read_point(short_rows.anchor(), short_descriptor, columns,
                                                        short_read, short_rows.locator(0)),
                 ErrorCode::corruption,
                 "typed point scratch also validates the complete reached lane domain");
    expect_error(bad_lane.verify_storage(), ErrorCode::corruption,
                 "typed graph verification rejects the forged lane");

    auto all_bigints = columns;
    for (auto& column : all_bigints) {
        column.type = SqlType::bigint;
    }
    expect_error(
        paged::ColumnSegmentReader::open(short_rows.anchor(), short_descriptor, all_bigints, short_read),
        ErrorCode::corruption, "a typed manifest cannot bind an all-BIGINT schema");
    SegmentFixture bad_source;
    const paged::ColumnSegmentBlockSource invalid_source =
        [&](std::uint64_t first, std::uint32_t column, std::span<std::int64_t> values,
            std::span<std::uint64_t> validity) -> Result<void> {
        if (auto result = source(first, column, values, validity); !result) {
            return result;
        }
        if (column == 1) {
            values[1] = 2;
            validity.front() |= 2;
        }
        return {};
    };
    expect_error(paged::write_column_segment(bad_source.identity, bad_source.owner, 3, columns,
                                             bad_source.row_source(), invalid_source, bad_source.append()),
                 ErrorCode::invalid_argument,
                 "private typed preparation rejects malformed present coordinates");
}

/// Check retained segment identities, projected I/O and an exact short final group.
void durable_column_segment_round_trip() {
    using glifistore::Column;
    using glifistore::SqlType;
    using glifistore::Value;
    const std::array columns{Column{"id", SqlType::bigint, true, false}, Column{"measure", SqlType::bigint}};
    constexpr std::uint64_t rows = 7 * kBigintColumnBlockRows + 5;
    SegmentFixture fixture;
    const auto expected = take(paged::column_segment_page_count(rows, columns.size()));
    fixture.pages.reserve(expected);
    const auto manifest =
        take(paged::write_column_segment(fixture.identity, fixture.owner, rows, columns, fixture.row_source(),
                                         fixture.data_source(), fixture.append()));
    require(expected == 10 && fixture.pages.size() == expected && manifest.id == expected,
            "four packed witnesses and four grouped column pages lead to directory and manifest");
    const auto read = fixture.reader();
    const auto anchor = fixture.anchor();
    const auto descriptor = fixture.table(manifest, rows);
    auto segment = take(paged::ColumnSegmentReader::open(anchor, descriptor, columns, read));
    require(segment.segment_id() == fixture.owner.segment && segment.row_count() == rows &&
                fixture.manifest_reads == 1 && fixture.directory_reads == 0 && fixture.data_reads == 0,
            "bind authenticates the manifest while leaving all descendants unread");
    require(take(segment.value(fixture.locator(0), 0)) == kMin &&
                take(segment.value(fixture.locator(kBigintColumnBlockRows), 0)) ==
                    kMin + static_cast<std::int64_t>(kBigintColumnBlockRows) &&
                fixture.directory_reads == 2 && fixture.data_reads == 1,
            "two logical tiles reuse a packed witness and grouped projected column");
    const auto null_row = take(segment.row(fixture.locator(1)));
    require(null_row.values == std::vector<Value>{kMin + 1, std::monostate{}} && fixture.data_reads == 2,
            "SQL NULL uses only its selected bitmap lane");
    const paged::DenseBigintRange absent{0, kMax, kMax};
    std::array<std::int64_t, 2> scratch{};
    expect_error(segment.copy_dense_row(fixture.locator(1), scratch, &absent), ErrorCode::corruption,
                 "an excluding range still reaches NULL in a dense row of a nullable segment");
    const auto tail = take(segment.row(fixture.locator(rows - 1)));
    require(tail.values == std::vector<Value>{kMin + static_cast<std::int64_t>(rows - 1),
                                              static_cast<std::int64_t>(rows)},
            "final short group has its exact active lane count");
    for (const auto ordinal : std::array<std::uint64_t, 5>{767, 768, 1535, 1536, 1791}) {
        require(take(segment.value(fixture.locator(ordinal), 0)) == kMin + static_cast<std::int64_t>(ordinal),
                "packed witness cuts preserve exact signed values and row versions");
    }
    require(segment.verify_storage().has_value(), "packed storage verifies every physical witness page");

    auto stale = fixture.locator(rows - 1);
    --stale.version;
    const auto reads_before = fixture.data_reads;
    expect_error(segment.row(stale), ErrorCode::corruption, "stale row version fails before reading a block");
    require(fixture.data_reads == reads_before, "an invalid locator emits no projected page read");
    expect_error(segment.row(fixture.locator(rows)), ErrorCode::corruption,
                 "ordinal at the end of the segment is outside the owner");
    auto extent_mismatch = descriptor;
    --extent_mismatch.consolidated_rows;
    expect_error(paged::ColumnSegmentReader::open(anchor, extent_mismatch, columns, read),
                 ErrorCode::corruption, "manifest and table agree on the exact consolidated extent");

    // The durable image contains a checksum-covered page for each projected coordinate.
    fixture.pages[4].back() = std::byte{1};
    auto projected =
        take(paged::ColumnSegmentReader::open(anchor, fixture.table(manifest, rows), columns, read));
    require(take(projected.value(fixture.locator(0), 0)) == kMin,
            "reading the first column leaves an unrelated corrupt column untouched");
    expect_error(projected.row(fixture.locator(0)), ErrorCode::corruption,
                 "the first reached corrupt column fails the owning row");
}

/// Construct the original multi-tile geometry independently and check both manifest modes.
void durable_column_segment_witness_modes() {
    using glifistore::Column;
    using glifistore::SqlType;
    constexpr auto rows = std::uint64_t{kBigintColumnBlockRows + 1};
    constexpr std::size_t witness_prefix = 40;
    constexpr std::size_t witness_bytes = 16;
    const std::array columns{Column{"id", SqlType::bigint, true, false}};
    SegmentFixture packed;
    const auto manifest =
        take(paged::write_column_segment(packed.identity, packed.owner, rows, columns, packed.row_source(),
                                         packed.data_source(), packed.append()));
    require(packed.pages.size() == 4 && manifest.id == 4,
            "two logical tiles need one packed witness, column group, directory and manifest");
    const auto body = [](const paged::PageImage& image) {
        const auto header = take(paged::decode_page(image));
        return std::span{image}.subspan(paged::kPageHeaderBytes, header.payload_size);
    };
    const auto write = [](std::span<std::byte> destination, std::size_t offset, std::uint64_t value,
                          std::size_t width) {
        for (auto& byte : destination.subspan(offset, width)) {
            byte = static_cast<std::byte>(value & 0xffU);
            value >>= 8U;
        }
    };
    require(body(packed.pages.back())[4] == std::byte{1},
            "packed geometry is explicitly encoded in the manifest");

    SegmentFixture legacy;
    const auto add = [&](paged::PageKind kind, std::span<const std::byte> payload) {
        legacy.pages.push_back(take(
            paged::encode_page(kind, {legacy.pages.size() + 1, legacy.birth}, legacy.identity, payload)));
    };
    const auto witness = body(packed.pages[0]);
    const auto first_body = witness.first(witness_prefix + kBigintColumnBlockRows * witness_bytes);
    std::vector<std::byte> first(first_body.begin(), first_body.end());
    write(first, 4, kBigintColumnBlockRows, 2);
    add(paged::PageKind::column_directory, first);
    const auto prefix = witness.first(witness_prefix);
    std::vector<std::byte> last(prefix.begin(), prefix.end());
    const auto last_entry = witness.last(witness_bytes);
    last.insert(last.end(), last_entry.begin(), last_entry.end());
    write(last, 4, 1, 2);
    write(last, 32, kBigintColumnBlockRows, 8);
    add(paged::PageKind::column_directory, last);
    add(paged::PageKind::column_block, body(packed.pages[1]));
    const auto directory = body(packed.pages[2]);
    const auto directory_prefix = directory.first(40);
    std::vector<std::byte> old_directory(directory_prefix.begin(), directory_prefix.end());
    old_directory.resize(40 + 3 * 16);
    write(old_directory, 6, 3, 2);
    for (std::size_t slot = 0; slot < 3; ++slot) {
        write(old_directory, 40 + slot * 16, slot + 1, 8);
        write(old_directory, 48 + slot * 16, legacy.birth, 8);
    }
    add(paged::PageKind::column_directory, old_directory);
    const auto manifest_body = body(packed.pages[3]);
    std::vector<std::byte> old_manifest(manifest_body.begin(), manifest_body.end());
    write(old_manifest, 4, 0, 4);
    write(old_manifest, 48, 4, 8);
    add(paged::PageKind::segment_manifest, old_manifest);
    const paged::PageRef legacy_manifest{legacy.pages.size(), legacy.birth};
    const auto old_read = legacy.reader();
    const auto new_read = packed.reader();
    auto old_segment = take(paged::ColumnSegmentReader::open(
        legacy.anchor(), legacy.table(legacy_manifest, rows), columns, old_read));
    auto new_segment = take(
        paged::ColumnSegmentReader::open(packed.anchor(), packed.table(manifest, rows), columns, new_read));
    for (const auto ordinal : std::array<std::uint64_t, 4>{0, 255, 256, 1}) {
        const auto locator = packed.locator(ordinal);
        require(take(old_segment.row(locator)).values == take(new_segment.row(locator)).values,
                "legacy and packed witnesses preserve the exact sparse identities, versions and values");
    }
    require(old_segment.verify_storage().has_value() && new_segment.verify_storage().has_value(),
            "storage verification reaches the complete physical geometry of both modes");

    // A malformed later witness in the reached packed page rejects before any column read.
    auto malformed = std::vector<std::byte>(witness.begin(), witness.end());
    write(malformed, witness_prefix + kBigintColumnBlockRows * witness_bytes + 8, 0, 8);
    packed.pages.front() = take(
        paged::encode_page(paged::PageKind::column_directory, {1, packed.birth}, packed.identity, malformed));
    auto rejected = take(
        paged::ColumnSegmentReader::open(packed.anchor(), packed.table(manifest, rows), columns, new_read));
    const auto before = packed.data_reads;
    expect_error(rejected.row(packed.locator(0)), ErrorCode::corruption,
                 "a reached packed witness validates all entries before exposing its first lane");
    require(packed.data_reads == before, "the malformed later witness prevents projected reads");

    auto unsupported = std::vector<std::byte>(manifest_body.begin(), manifest_body.end());
    write(unsupported, 4, 4, 4);
    packed.pages.back() =
        take(paged::encode_page(paged::PageKind::segment_manifest, manifest, packed.identity, unsupported));
    expect_error(
        paged::ColumnSegmentReader::open(packed.anchor(), packed.table(manifest, rows), columns, new_read),
        ErrorCode::corruption, "an unknown manifest witness mode rejects before traversal");
}

/// Check retained dense range exclusion, exact locator validation and invalidation on a projected miss.
void durable_column_segment_dense_range() {
    using glifistore::Column;
    using glifistore::SqlType;
    const std::array columns{Column{"id", SqlType::bigint, true, false},
                             Column{"measure", SqlType::bigint, false, false}};
    constexpr std::uint64_t rows = kBigintColumnBlockRows + 1;
    SegmentFixture fixture;
    const auto manifest =
        take(paged::write_column_segment(fixture.identity, fixture.owner, rows, columns, fixture.row_source(),
                                         fixture.data_source(), fixture.append()));
    const auto read = fixture.reader();
    const auto descriptor = fixture.table(manifest, rows);
    auto segment = take(paged::ColumnSegmentReader::open(fixture.anchor(), descriptor, columns, read));
    const paged::DenseBigintRange match{1, 2, 2};
    std::array<std::int64_t, 2> scratch{};
    require(!take(segment.copy_dense_row(fixture.locator(0), scratch, &match)) && fixture.data_reads == 2,
            "an initial range miss still validates both column blocks");
    scratch = {};
    require(!take(segment.copy_dense_row(fixture.locator(2), scratch, &match)) &&
                scratch == std::array<std::int64_t, 2>{0, 3} && fixture.data_reads == 2,
            "a retained range miss reports its checked key and leaves the other lane untouched");

    auto stale = fixture.locator(2);
    --stale.version;
    expect_error(segment.copy_dense_row(stale, scratch, &match), ErrorCode::corruption,
                 "a retained tile still checks the exact row witness");
    require(take(segment.copy_dense_row(fixture.locator(1), scratch, &match)) &&
                scratch == std::array<std::int64_t, 2>{kMin + 1, 2} && fixture.data_reads == 2,
            "a retained range hit emits every column in schema order");

    require(take(segment.value(fixture.locator(rows - 1), 1)) == static_cast<std::int64_t>(rows),
            "a projected read loads a different tile in the same column frame");
    require(take(segment.copy_dense_row(fixture.locator(1), scratch, &match)) &&
                scratch == std::array<std::int64_t, 2>{kMin + 1, 2},
            "a projected tile change invalidates complete dense readiness");
    const paged::DenseBigintRange tail_match{1, static_cast<std::int64_t>(rows),
                                             static_cast<std::int64_t>(rows)};
    require(take(segment.copy_dense_row(fixture.locator(rows - 1), scratch, &tail_match)) &&
                scratch == std::array<std::int64_t, 2>{kMin + static_cast<std::int64_t>(rows - 1),
                                                       static_cast<std::int64_t>(rows)},
            "the last short tile admits exactly its signed endpoint and one live row");
    expect_error(segment.copy_dense_row(fixture.locator(rows), scratch, &tail_match), ErrorCode::corruption,
                 "a warmed short tile cannot expose a padded ordinal");

    fixture.pages[2].back() = std::byte{1};
    auto corrupt = take(paged::ColumnSegmentReader::open(fixture.anchor(), descriptor, columns, read));
    const paged::DenseBigintRange missing_key{0, kMax, kMax};
    expect_error(corrupt.copy_dense_row(fixture.locator(0), scratch, &missing_key), ErrorCode::corruption,
                 "a first range miss still rejects corruption in the nonfilter column");
}

/// Compare checked range views with complete decoded tiles across the physical group boundary.
void durable_column_segment_range_view_trace() {
    using glifistore::Column;
    using glifistore::SqlType;
    const std::array columns{Column{"id", SqlType::bigint, true, false},
                             Column{"measure", SqlType::bigint, false, false},
                             Column{"payload", SqlType::bigint, false, false}};
    const auto boundary = paged::column_segment_group_rows();
    const auto rows = boundary + kBigintColumnBlockRows + 3;
    SegmentFixture fixture;
    const auto manifest =
        take(paged::write_column_segment(fixture.identity, fixture.owner, rows, columns, fixture.row_source(),
                                         fixture.data_source(), fixture.append()));
    const auto original = fixture.reader();
    const auto descriptor = fixture.table(manifest, rows);
    using Request = std::pair<paged::PageRef, paged::PageKind>;
    const auto traced = [&](std::vector<Request>& requests) -> paged::SegmentPageReader {
        return [&requests, &original](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> output) {
            requests.emplace_back(ref, kind);
            return original(ref, kind, output);
        };
    };
    std::vector<Request> full_requests;
    std::vector<Request> range_requests;
    const auto full_reader = traced(full_requests);
    const auto range_reader = traced(range_requests);
    auto full = take(paged::ColumnSegmentReader::open(fixture.anchor(), descriptor, columns, full_reader));
    auto selected =
        take(paged::ColumnSegmentReader::open(fixture.anchor(), descriptor, columns, range_reader));
    const auto lower = static_cast<std::int64_t>(boundary);
    const paged::DenseBigintRange range{1, lower, lower + 2};
    std::array<std::int64_t, columns.size()> complete{};
    std::array<std::int64_t, columns.size()> scratch{};
    for (std::size_t row = 0; row < rows; ++row) {
        const auto locator = fixture.locator(row);
        require(take(full.copy_dense_row(locator, complete)), "ordinary dense scan emits every row");
        const auto included = take(selected.copy_dense_row(locator, scratch, &range));
        require(included == range.contains(complete[1]) && scratch[1] == complete[1] &&
                    (!included || scratch == complete),
                "checked block view retains exact signed keys and all selected cells");
    }
    require(range_requests == full_requests,
            "selective and complete dense scans request every page in identical encounter order");
    const paged::DenseBigintRange alternate{0, complete[0], complete[0]};
    require(take(selected.copy_dense_row(fixture.locator(rows - 1), scratch, &alternate)) &&
                scratch == complete && range_requests == full_requests,
            "a different range key reuses the fully checked short final tile");

    const auto failing = [&](bool selective) {
        std::size_t blocks = 0;
        const paged::SegmentPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                    std::span<std::byte> output) -> glifistore::Result<void> {
            if (kind == paged::PageKind::column_block && ++blocks == columns.size() * 2) {
                return paged::page_error(ErrorCode::io, "first nonfilter column failure");
            }
            return original(ref, kind, output);
        };
        auto source = take(paged::ColumnSegmentReader::open(fixture.anchor(), descriptor, columns, reader));
        for (std::size_t row = 0; row < rows; ++row) {
            const auto outcome =
                source.copy_dense_row(fixture.locator(row), scratch, selective ? &range : nullptr);
            if (!outcome) {
                require(row == boundary, "the first reached block error occurs at its original row");
                return outcome.error();
            }
        }
        throw std::runtime_error("expected a reached block failure");
    };
    const auto dense_error = failing(false);
    const auto selected_error = failing(true);
    require(dense_error.code == selected_error.code && dense_error.message == selected_error.message &&
                dense_error.offset == selected_error.offset,
            "retained range views preserve the exact first reached block diagnostic");
}

/// Compare fresh point and ordinary reads, including every reached I/O failure.
void durable_column_segment_point_trace() {
    using glifistore::Column;
    using glifistore::SqlType;
    const std::array columns{Column{"id", SqlType::bigint, true, false}, Column{"nullable", SqlType::bigint},
                             Column{"value", SqlType::bigint, false, false}};
    const auto boundary = paged::column_segment_group_rows();
    const auto rows = boundary + 3;
    SegmentFixture fixture;
    const auto manifest =
        take(paged::write_column_segment(fixture.identity, fixture.owner, rows, columns, fixture.row_source(),
                                         fixture.data_source(), fixture.append()));
    const auto anchor = fixture.anchor();
    const auto descriptor = fixture.table(manifest, rows);
    const auto original = fixture.reader();
    using Request = std::pair<paged::PageRef, paged::PageKind>;
    std::vector<Request> ordinary_requests;
    std::vector<Request> point_requests;
    const auto read_row = [&](bool point, const paged::RowDirectoryEntry& locator,
                              std::vector<Request>& requests,
                              std::size_t fail_at) -> glifistore::Result<glifistore::Row> {
        requests.clear();
        const paged::SegmentPageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> output) -> glifistore::Result<void> {
            requests.emplace_back(ref, kind);
            if (requests.size() == fail_at) {
                return paged::page_error(ErrorCode::io, "injected single-point read failure");
            }
            return original(ref, kind, output);
        };
        if (point) {
            return paged::ColumnSegmentReader::read_point(anchor, descriptor, columns, read, locator);
        }
        auto ordinary = paged::ColumnSegmentReader::open(anchor, descriptor, columns, read);
        if (!ordinary) {
            return std::unexpected(ordinary.error());
        }
        return ordinary->row(locator);
    };
    const auto compare = [&](const paged::RowDirectoryEntry& locator, std::size_t fail_at) {
        const auto ordinary = read_row(false, locator, ordinary_requests, fail_at);
        const auto point = read_row(true, locator, point_requests, fail_at);
        require(point_requests == ordinary_requests && point.has_value() == ordinary.has_value(),
                "point reads retain the original checked request sequence and outcome");
        if (ordinary) {
            require(point->values == ordinary->values, "point copies exact signed and nullable lanes");
        } else {
            require(point.error().code == ordinary.error().code &&
                        point.error().message == ordinary.error().message &&
                        point.error().offset == ordinary.error().offset,
                    "point reads preserve the first failing page or block diagnostic");
        }
        return point;
    };
    for (const auto ordinal : std::array<std::uint64_t, 4>{0, 1, kBigintColumnBlockRows, rows - 1}) {
        const auto locator = fixture.locator(ordinal);
        require(compare(locator, 0).has_value(), "valid point succeeds");
        const auto requests = ordinary_requests.size();
        for (std::size_t fail_at = 1; fail_at <= requests; ++fail_at) {
            expect_error(compare(locator, fail_at), ErrorCode::io, "each reached point request can fail");
        }
    }
    auto stale = fixture.locator(1);
    --stale.version;
    expect_error(compare(stale, 0), ErrorCode::corruption, "point rejects a stale locator");
    require(std::ranges::none_of(
                point_requests,
                [](const Request& request) { return request.second == paged::PageKind::column_block; }),
            "stale locator reaches no column page");

    require(compare(fixture.locator(1), 0).has_value(), "first group has a valid requested lane");
    const auto reached = std::ranges::find_if(point_requests, [](const Request& request) {
        return request.second == paged::PageKind::column_block;
    });
    require(reached != point_requests.end(), "point reaches the first column group");
    auto& image = fixture.pages[reached->first.id - 1];
    const auto header = take(paged::decode_page(image));
    const auto bytes = std::span{image}.subspan(paged::kPageHeaderBytes, header.payload_size);
    std::vector<std::byte> body(bytes.begin(), bytes.end());
    // The full first group has seven length entries. Removing the only base delta
    // in the first block makes the encoded range noncanonical at an unrequested lane.
    constexpr std::size_t first_delta = 48 + 7 * 2 + 16;
    require(body[first_delta] == std::byte{0}, "fixture starts with a canonical base lane");
    body[first_delta] = std::byte{1};
    image = take(paged::encode_page(paged::PageKind::column_block, reached->first, fixture.identity, body));
    expect_error(compare(fixture.locator(1), 0), ErrorCode::corruption,
                 "a malformed unrequested lane still rejects a point read");
}

/// Reach a later radix leaf and verify that preparation rejects before invoking a source.
void durable_column_segment_radix_and_admission() {
    using glifistore::Column;
    using glifistore::SqlType;
    SegmentFixture fixture;
    const std::vector columns(1018, Column{"field", SqlType::bigint, false, false});
    const auto expected = take(paged::column_segment_page_count(1, columns.size()));
    require(expected == 1023, "one wide tile crosses the radix leaf boundary");
    fixture.pages.reserve(expected);
    const auto manifest =
        take(paged::write_column_segment(fixture.identity, fixture.owner, 1, columns, fixture.row_source(),
                                         fixture.data_source(), fixture.append()));
    require(fixture.pages.size() == expected, "two leaves, one root and one manifest cover exact slots");
    const auto read = fixture.reader();
    auto segment =
        take(paged::ColumnSegmentReader::open(fixture.anchor(), fixture.table(manifest, 1), columns, read));
    require(take(segment.value(fixture.locator(0), columns.size() - 1)) == 1017 &&
                fixture.directory_reads == 4 && fixture.data_reads == 1,
            "look up the last column through the second leaf without fetching its neighbors");
    const auto point = take(paged::ColumnSegmentReader::read_point(
        fixture.anchor(), fixture.table(manifest, 1), columns, read, fixture.locator(0)));
    require(point.values == take(segment.row(fixture.locator(0))).values,
            "single-page point scratch supports a width crossing directory leaves");
    expect_error(paged::column_segment_page_count(0, columns.size()), ErrorCode::invalid_argument,
                 "empty segments have no private pages");
    expect_error(paged::column_segment_page_count(std::numeric_limits<std::uint64_t>::max(), columns.size()),
                 ErrorCode::limit, "maximum ordinal rejects before multiplication");
    require(take(paged::column_segment_page_count(1, 10'000)) == 10'013,
            "the widest schema can place all of its columns in bounded directory levels");
    const auto prepared = fixture.pages.size();
    const std::array invalid{Column{"name", SqlType::text}};
    expect_error(paged::write_column_segment(fixture.identity, fixture.owner, 1, invalid,
                                             fixture.row_source(), fixture.data_source(), fixture.append()),
                 ErrorCode::invalid_argument, "only the admitted BIGINT codec reaches a writer");
    require(fixture.pages.size() == prepared, "rejected schema did not stage a page");
}

} // namespace

/// Runs column codec round trips, scalar oracles and malformed-block cases.
int main() {
    try {
        canonical_golden_and_null_lanes();
        all_widths_and_bitmap_word_boundaries();
        maximum_block_and_admission();
        unaligned_exact_extent_at_word_boundaries();
        grouped_seven_bit_selection();
        packed_subbyte_selection();
        malformed_block_rejection();
        dense_validation_preserves_error_ordinals();
        nullable_validation_preserves_error_ordinals();
        paged_column_block_binding();
        durable_column_segment_round_trip();
        durable_typed_coordinate_segment();
        durable_column_segment_witness_modes();
        durable_column_segment_dense_range();
        durable_column_segment_range_view_trace();
        durable_column_segment_point_trace();
        durable_column_segment_radix_and_admission();
        std::cout << "BIGINT column blocks passed canonical bytes, 65 widths, nullable range and corruption "
                     "checks\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
