// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/column/bigint_column_block.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/column/byte_delta_selection.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <new>

namespace glifistore::storage::detail {
namespace {

constexpr std::array kMagic{std::byte{'G'}, std::byte{'C'}, std::byte{'B'}, std::byte{'1'}};
constexpr std::size_t kHeaderBytes = 16;
constexpr std::size_t kCountOffset = 4;
constexpr std::size_t kWidthOffset = 6;
constexpr std::size_t kModeOffset = 7;
constexpr std::size_t kBaseOffset = 8;
constexpr std::uint64_t kSignBit = std::uint64_t{1} << 63;
constexpr std::size_t kSevenBitGroupRows = 8;
constexpr std::size_t kSevenBitGroupBytes = 7;
constexpr std::uint64_t kByteLaneOnes = 0x0101'0101'0101'0101;

static_assert(kBigintColumnBlockRows <= std::numeric_limits<std::uint16_t>::max());

/// Flip the sign bit to map signed order into unsigned rank order.
constexpr std::uint64_t rank(std::int64_t value) noexcept {
    return static_cast<std::uint64_t>(value) ^ kSignBit;
}

/// Decode either half of the rank domain without an overflowing signed conversion.
constexpr std::int64_t from_rank(std::uint64_t value) noexcept {
    if (value < kSignBit) {
        return std::numeric_limits<std::int64_t>::min() + static_cast<std::int64_t>(value);
    }
    return static_cast<std::int64_t>(value - kSignBit);
}

/// Round a bit extent up to bytes without adding a potentially overflowing constant.
constexpr std::size_t bytes_for_bits(std::size_t bits) noexcept {
    return bits / 8 + (bits % 8 != 0 ? 1U : 0U);
}

/// Require unused high bits in the last byte to be zero.
bool has_zero_padding(std::span<const std::byte> bytes, std::size_t bits) noexcept {
    return bits % 8 == 0 || (std::to_integer<unsigned>(bytes.back()) >> (bits % 8)) == 0;
}

/// Treat an absent input bitmap as present and otherwise test its word bit.
bool input_present(std::span<const std::uint64_t> validity, std::size_t row) noexcept {
    return validity.empty() || (validity[row / 64] & (std::uint64_t{1} << (row % 64))) != 0;
}

/// Test the serialized row bit or admit dense input when the bitmap is absent.
bool block_present(std::span<const std::byte> validity, std::size_t row) noexcept {
    return validity.empty() || (std::to_integer<unsigned>(validity[row / 8]) & (1U << (row % 8))) != 0;
}

/// Read a full little-endian word or assemble only its available tail bytes.
std::uint64_t read_word_prefix(std::span<const std::byte> bytes) noexcept {
    if (bytes.size() >= sizeof(std::uint64_t)) {
        return core::read_le<std::uint64_t>(bytes.first<sizeof(std::uint64_t)>());
    }
    std::uint64_t word = 0;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        word |= static_cast<std::uint64_t>(std::to_integer<unsigned>(bytes[i])) << (8 * i);
    }
    return word;
}

/// Unpack one delta, handling the zero-bit, one-bit and ninth-byte cases.
std::uint64_t read_delta(std::span<const std::byte> packed, std::size_t row, unsigned width) noexcept {
    if (width <= 1) {
        return width == 0 ? 0 : (std::to_integer<unsigned>(packed[row / 8]) >> (row % 8)) & 1U;
    }
    const auto start = row * width;
    const auto shift = static_cast<unsigned>(start % 8);
    const auto bytes = packed.subspan(start / 8);
    auto value = read_word_prefix(bytes) >> shift;
    if (width > 64U - shift) {
        // The admitted row crosses the word, so its ninth byte exists and shift is nonzero.
        const auto high_shift = (64U - shift) % 64U;
        value |= static_cast<std::uint64_t>(std::to_integer<unsigned>(bytes[8])) << high_shift;
    }
    return value & (std::numeric_limits<std::uint64_t>::max() >> (64U - width));
}

/// Spread eight seven-bit deltas into byte lanes and combine the inclusive comparisons.
std::uint64_t select_seven_bit_group(std::span<const std::byte, kSevenBitGroupBytes> bytes,
                                     std::uint64_t lower_lanes, std::uint64_t upper_lanes) noexcept {
    const auto low = core::read_le<std::uint32_t>(bytes.first<4>());
    const auto middle = core::read_le<std::uint16_t>(bytes.subspan<4, 2>());
    const auto high = std::to_integer<std::uint64_t>(bytes[6]);
    const auto packed = low | (static_cast<std::uint64_t>(middle) << 32) | (high << 48);

    // Move the upper half of each 8-, 4-, then 2-lane group to its byte positions.
    const auto spread = [](std::uint64_t value, std::uint64_t mask, unsigned shift) noexcept {
        return (value & ~mask) | ((value & mask) << shift);
    };
    const auto halves = spread(packed, 0x00ff'ffff'f000'0000, 4);
    const auto quarters = spread(halves, 0x0fff'c000'0fff'c000, 2);
    const auto lanes = spread(quarters, 0x3f80'3f80'3f80'3f80, 1);

    constexpr std::uint64_t high_bits = 0x8080'8080'8080'8080;
    // Each byte subtracts without borrowing from the next byte.
    const auto at_least_lower = (lanes | high_bits) - lower_lanes;
    const auto at_most_upper = (upper_lanes | high_bits) - lanes;
    const auto matches = at_least_lower & at_most_upper & high_bits;
    // Each lane contributes one distinct bit to the high byte of the product.
    constexpr std::uint64_t compact_high_bits = 0x0002'0408'1020'4081;
    return (matches * compact_high_bits) >> 56;
}

/// Write one packed delta in chunks bounded by destination byte edges.
void write_delta(std::span<std::byte> packed, std::size_t row, unsigned width, std::uint64_t value) noexcept {
    const auto start = row * width;
    for (unsigned consumed = 0; consumed < width;) {
        const auto bit = start + consumed;
        const auto shift = static_cast<unsigned>(bit % 8);
        const auto chunk = std::min(width - consumed, 8U - shift);
        const auto mask = (1U << chunk) - 1U;
        packed[bit / 8] |= static_cast<std::byte>(((value >> consumed) & mask) << shift);
        consumed += chunk;
    }
}

/// Dispatch only supported byte-aligned deltas to a typed visitor.
template <typename Visit>
    requires requires(Visit visit) {
        { visit.template operator()<std::uint8_t>() } noexcept;
        { visit.template operator()<std::uint16_t>() } noexcept;
        { visit.template operator()<std::uint32_t>() } noexcept;
        { visit.template operator()<std::uint64_t>() } noexcept;
    }
bool visit_byte_delta_width(unsigned width, Visit visit) noexcept {
    switch (width) {
    case 8:
        visit.template operator()<std::uint8_t>();
        return true;
    case 16:
        visit.template operator()<std::uint16_t>();
        return true;
    case 32:
        visit.template operator()<std::uint32_t>();
        return true;
    case 64:
        visit.template operator()<std::uint64_t>();
        return true;
    default:
        return false;
    }
}

/// Decode one little-endian slot from a byte-aligned delta block.
template <core::UnsignedInteger T>
T read_dense_delta(std::span<const std::byte> packed, std::size_t row) noexcept {
    return core::read_le<T>(packed.subspan(row * sizeof(T)).template first<sizeof(T)>());
}

struct DenseDeltaSummary {
    bool has_base;
    std::uint64_t greatest;
    std::size_t overflow_row;
};

/// Count one bits by word and identify the first overflowing delta if needed.
DenseDeltaSummary summarize_dense_bits(std::span<const std::byte> packed, std::size_t rows,
                                       std::uint64_t headroom) noexcept {
    std::size_t ones = 0;
    for (std::size_t byte = 0; byte < packed.size(); byte += sizeof(std::uint64_t)) {
        const auto bits = read_word_prefix(packed.subspan(byte));
        if (headroom == 0 && bits != 0) {
            return {false, 1, byte * 8 + static_cast<std::size_t>(std::countr_zero(bits))};
        }
        ones += static_cast<std::size_t>(std::popcount(bits));
    }
    return {ones < rows, static_cast<std::uint64_t>(ones != 0), rows};
}

/// Collect dense extrema, then locate the first overflowing row only when required.
template <core::UnsignedInteger T>
DenseDeltaSummary summarize_dense(std::span<const std::byte> packed, std::size_t rows,
                                  std::uint64_t headroom) noexcept {
    auto least = std::numeric_limits<T>::max();
    T greatest = 0;
    for (std::size_t row = 0; row < rows; ++row) {
        const auto delta = read_dense_delta<T>(packed, row);
        least = std::min(least, delta);
        greatest = std::max(greatest, delta);
    }
    if (greatest > headroom) {
        for (std::size_t row = 0; row < rows; ++row) {
            if (read_dense_delta<T>(packed, row) > headroom) {
                return {least == 0, greatest, row};
            }
        }
    }
    return {least == 0, greatest, rows};
}

} // namespace

/// Choose the minimum signed rank, pack deltas and emit the optional validity bitmap.
Result<std::vector<std::byte>> encode_bigint_column_block(ColumnVector<const std::int64_t> input,
                                                          bool nullable) {
    const auto rows = input.values.size();
    if (rows > kBigintColumnBlockRows) {
        return std::unexpected(Error{ErrorCode::limit, "BIGINT column block exceeds its row bound"});
    }
    if (rows == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "BIGINT column block needs a row"});
    }
    const auto words = rows / 64 + (rows % 64 != 0 ? 1U : 0U);
    if (!input.validity.empty() &&
        (input.validity.size() != words || (rows % 64 != 0 && (input.validity.back() >> (rows % 64)) != 0))) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid BIGINT validity bitmap"});
    }

    auto base = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t greatest = 0;
    std::size_t present_count = 0;
    for (std::size_t row = 0; row < rows; ++row) {
        if (input_present(input.validity, row)) {
            const auto value = rank(input.values[row]);
            base = std::min(base, value);
            greatest = std::max(greatest, value);
            ++present_count;
        }
    }
    if (!nullable && present_count != rows) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::invalid_argument,
                                                              "NULL in NOT NULL BIGINT column block");
    }
    if (present_count == 0) {
        base = 0;
    }
    const auto width = static_cast<unsigned>(std::bit_width(greatest - base));
    const auto bitmap_bytes = present_count == rows ? 0 : bytes_for_bits(rows);
    // The admitted row count and 64-bit width bound these extents by kBigintColumnBlockBytes.
    const auto packed_bytes = bytes_for_bits(rows * width);
    try {
        std::vector<std::byte> result(kHeaderBytes + bitmap_bytes + packed_bytes);
        auto output = std::span{result};
        std::ranges::copy(kMagic, output.begin());
        core::write_le<std::uint16_t>(output.subspan<kCountOffset, sizeof(std::uint16_t)>(),
                                      static_cast<std::uint16_t>(rows));
        output[kWidthOffset] = static_cast<std::byte>(width);
        output[kModeOffset] = bitmap_bytes == 0 ? std::byte{} : std::byte{1};
        core::write_le<std::uint64_t>(output.subspan<kBaseOffset, sizeof(std::uint64_t)>(), base);
        auto validity = output.subspan(kHeaderBytes, bitmap_bytes);
        auto packed = output.subspan(kHeaderBytes + bitmap_bytes);
        if (validity.empty() &&
            (width == 0 || visit_byte_delta_width(width, [&]<core::UnsignedInteger T> noexcept {
                 for (std::size_t row = 0; row < rows; ++row) {
                     core::write_le<T>(packed.subspan(row * sizeof(T)).template first<sizeof(T)>(),
                                       static_cast<T>(rank(input.values[row]) - base));
                 }
             }))) {
            return result;
        }
        for (std::size_t row = 0; row < rows; ++row) {
            if (input_present(input.validity, row)) {
                if (!validity.empty()) {
                    validity[row / 8] |= static_cast<std::byte>(1U << (row % 8));
                }
                write_delta(packed, row, width, rank(input.values[row]) - base);
            }
        }
        return result;
    } catch (const std::bad_alloc&) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::limit,
                                                              "cannot allocate encoded BIGINT column block");
    }
}

/// Keep the checked packed and validity spans borrowed from the caller.
BigintColumnBlockView::BigintColumnBlockView(std::span<const std::byte> validity,
                                             std::span<const std::byte> deltas, std::size_t rows,
                                             unsigned width, std::uint64_t base,
                                             std::uint64_t greatest_delta) noexcept
    : validity_(validity), deltas_(deltas), rows_(rows), width_(width), base_(base),
      greatest_delta_(greatest_delta) {}

/// Validate geometry, padding and canonical range before admitting value access.
Result<BigintColumnBlockView> BigintColumnBlockView::open(std::span<const std::byte> bytes) {
    if (bytes.size() < kHeaderBytes || bytes.size() > kBigintColumnBlockBytes ||
        !std::ranges::equal(kMagic, bytes.first(kMagic.size()))) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid BIGINT column block header"});
    }
    const std::size_t rows =
        core::read_le<std::uint16_t>(bytes.subspan<kCountOffset, sizeof(std::uint16_t)>());
    const auto width = std::to_integer<unsigned>(bytes[kWidthOffset]);
    const auto mode = std::to_integer<unsigned>(bytes[kModeOffset]);
    if (rows == 0 || rows > kBigintColumnBlockRows || width > 64 || mode > 1) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid BIGINT column block parameters"});
    }
    const auto base = core::read_le<std::uint64_t>(bytes.subspan<kBaseOffset, sizeof(std::uint64_t)>());
    const auto bitmap_bytes = mode == 0 ? 0 : bytes_for_bits(rows);
    const auto delta_bits = rows * width;
    if (bytes.size() != kHeaderBytes + bitmap_bytes + bytes_for_bits(delta_bits)) {
        return std::unexpected(Error{ErrorCode::corruption, "invalid BIGINT column block extent"});
    }
    const auto validity = bytes.subspan(kHeaderBytes, bitmap_bytes);
    const auto deltas = bytes.subspan(kHeaderBytes + bitmap_bytes);
    if ((!validity.empty() && !has_zero_padding(validity, rows)) || !has_zero_padding(deltas, delta_bits)) {
        return std::unexpected(Error{ErrorCode::corruption, "nonzero BIGINT column block padding"});
    }

    const auto headroom = std::numeric_limits<std::uint64_t>::max() - base;
    if (mode == 0) {
        DenseDeltaSummary summary{true, 0, rows};
        if (width == 1) {
            summary = summarize_dense_bits(deltas, rows, headroom);
        }
        if (width <= 1 || visit_byte_delta_width(width, [&]<core::UnsignedInteger T> noexcept {
                summary = summarize_dense<T>(deltas, rows, headroom);
            })) {
            if (summary.overflow_row != rows) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "BIGINT column delta overflows", summary.overflow_row});
            }
            if (!summary.has_base || static_cast<unsigned>(std::bit_width(summary.greatest)) != width) {
                return std::unexpected(Error{ErrorCode::corruption, "noncanonical BIGINT column block"});
            }
            return BigintColumnBlockView{validity, deltas, rows, width, base, summary.greatest};
        }
    }

    bool has_base = false;
    std::size_t present_count = 0;
    std::uint64_t greatest_delta = 0;
    if (mode == 1 && width <= 1 && rows >= 64) {
        for (std::size_t byte = 0; byte < validity.size(); byte += sizeof(std::uint64_t)) {
            const auto present = read_word_prefix(validity.subspan(byte));
            const auto bits = width == 0 ? 0 : read_word_prefix(deltas.subspan(byte));
            const auto invalid = headroom == 0 ? bits : bits & ~present;
            if (invalid != 0) {
                const auto bit = static_cast<unsigned>(std::countr_zero(invalid));
                const bool null = (present & (std::uint64_t{1} << bit)) == 0;
                return std::unexpected(
                    Error{ErrorCode::corruption,
                          null ? "nonzero BIGINT column delta for NULL" : "BIGINT column delta overflows",
                          byte * 8 + bit});
            }
            present_count += static_cast<std::size_t>(std::popcount(present));
            has_base = has_base || (present & ~bits) != 0;
            greatest_delta |= static_cast<std::uint64_t>(bits != 0);
        }
    } else {
        for (std::size_t row = 0; row < rows; ++row) {
            const auto delta = read_delta(deltas, row, width);
            if (!block_present(validity, row)) {
                if (delta != 0) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "nonzero BIGINT column delta for NULL", row});
                }
                continue;
            }
            if (delta > headroom) {
                return std::unexpected(Error{ErrorCode::corruption, "BIGINT column delta overflows", row});
            }
            ++present_count;
            has_base = has_base || delta == 0;
            greatest_delta = std::max(greatest_delta, delta);
        }
    }
    if ((mode == 1 && present_count == rows) || (present_count == 0 ? base != 0 : !has_base) ||
        static_cast<unsigned>(std::bit_width(greatest_delta)) != width) {
        return std::unexpected(Error{ErrorCode::corruption, "noncanonical BIGINT column block"});
    }
    return BigintColumnBlockView{validity, deltas, rows, width, base, greatest_delta};
}

/// Expose the checked number of logical rows, including nulls.
std::size_t BigintColumnBlockView::size() const noexcept {
    return rows_;
}

/// Check ordinal and validity, then reconstruct the signed value from its rank.
Result<std::optional<std::int64_t>> BigintColumnBlockView::value_at(std::size_t row) const {
    if (row >= rows_) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "BIGINT column row is outside the block"});
    }
    if (!block_present(validity_, row)) {
        return std::nullopt;
    }
    return from_rank(width_ == 0 ? base_ : base_ + read_delta(deltas_, row, width_));
}

Result<void> BigintColumnBlockView::copy_dense_values(std::span<std::int64_t> output) const noexcept {
    if (has_nulls() || output.size() != rows_) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::invalid_argument,
                                                              "invalid dense BIGINT block destination");
    }
    if (width_ == 0) {
        std::ranges::fill(output, from_rank(base_));
    } else if (!visit_byte_delta_width(width_, [&]<core::UnsignedInteger T> noexcept {
                   for (std::size_t row = 0; row < rows_; ++row) {
                       output[row] = from_rank(base_ + read_dense_delta<T>(deltas_, row));
                   }
               })) {
        for (std::size_t row = 0; row < rows_; ++row) {
            output[row] = from_rank(base_ + read_delta(deltas_, row, width_));
        }
    }
    return {};
}

/// Build an inclusive selection from validity and the matching packed-delta kernel.
BigintBlockSelection BigintColumnBlockView::select_inclusive(std::int64_t lower,
                                                             std::int64_t upper) const noexcept {
    BigintBlockSelection selection{};
    const auto upper_rank = rank(upper);
    if (lower > upper || upper_rank < base_) {
        return selection;
    }
    const auto lower_rank = rank(lower);
    const auto lower_delta = lower_rank < base_ ? 0 : lower_rank - base_;
    const auto upper_delta = upper_rank - base_;
    if (lower_delta > greatest_delta_) {
        return selection;
    }
    const bool full_range = lower_delta == 0 && upper_delta >= greatest_delta_;
    if (full_range || width_ == 1) {
        if (validity_.empty()) {
            const auto words = rows_ / 64;
            std::fill_n(selection.begin(), words, std::numeric_limits<std::uint64_t>::max());
            if (const auto tail = rows_ % 64; tail != 0) {
                selection[words] = (std::uint64_t{1} << tail) - 1;
            }
        } else {
            auto bytes = validity_;
            for (std::size_t word = 0; !bytes.empty(); ++word) {
                selection[word] = read_word_prefix(bytes);
                bytes = bytes.subspan(std::min(bytes.size(), sizeof(std::uint64_t)));
            }
        }
        if (!full_range) {
            // One packed bit per row. The validity mask also clears the unused tail bits.
            for (std::size_t byte = 0; byte < deltas_.size(); byte += sizeof(std::uint64_t)) {
                const auto bits = read_word_prefix(deltas_.subspan(byte));
                selection[byte / sizeof(std::uint64_t)] &= lower_delta == 0 ? ~bits : bits;
            }
        }
        return selection;
    }
    if ((rows_ >= 16 || width_ == 8) && width_ >= 8 && std::has_single_bit(width_)) {
        auto selected =
            select_byte_deltas(deltas_, width_ / 8, lower_delta, std::min(upper_delta, greatest_delta_));
        if (selected) {
            for (std::size_t byte = 0; byte < validity_.size(); byte += sizeof(std::uint64_t)) {
                (*selected)[byte / sizeof(std::uint64_t)] &= read_word_prefix(validity_.subspan(byte));
            }
            return *selected;
        }
    }
    std::size_t row = 0;
    if (width_ == 7) {
        constexpr std::size_t kSevenBitNativeRows = 64;
        if (rows_ >= kSevenBitNativeRows) {
            auto selected =
                select_split_byte_deltas(deltas_, rows_, width_, static_cast<std::uint8_t>(lower_delta),
                                         static_cast<std::uint8_t>(std::min(upper_delta, greatest_delta_)));
            if (selected) {
                for (std::size_t byte = 0; byte < validity_.size(); byte += sizeof(std::uint64_t)) {
                    (*selected)[byte / sizeof(std::uint64_t)] &= read_word_prefix(validity_.subspan(byte));
                }
                return *selected;
            }
        }
        const auto lower_lanes = lower_delta * kByteLaneOnes;
        const auto upper_lanes = std::min(upper_delta, std::uint64_t{127}) * kByteLaneOnes;
        for (; rows_ - row >= kSevenBitGroupRows; row += kSevenBitGroupRows) {
            const auto group = row / kSevenBitGroupRows;
            const auto bytes = deltas_.subspan(group * kSevenBitGroupBytes).first<kSevenBitGroupBytes>();
            auto matches = select_seven_bit_group(bytes, lower_lanes, upper_lanes);
            if (!validity_.empty()) {
                matches &= std::to_integer<unsigned>(validity_[group]);
            }
            selection[row / 64] |= matches << (row % 64);
        }
    } else if (width_ == 2 || width_ == 4) {
        auto selected =
            select_subbyte_deltas(deltas_, rows_, width_, static_cast<std::uint8_t>(lower_delta),
                                  static_cast<std::uint8_t>(std::min(upper_delta, greatest_delta_)));
        if (selected) {
            for (std::size_t byte = 0; byte < validity_.size(); byte += sizeof(std::uint64_t)) {
                (*selected)[byte / sizeof(std::uint64_t)] &= read_word_prefix(validity_.subspan(byte));
            }
            return *selected;
        }
    } else if (rows_ >= kSplitDeltaVectorRows && width_ >= 3 && width_ <= 6) {
        auto selected =
            select_split_byte_deltas(deltas_, rows_, width_, static_cast<std::uint8_t>(lower_delta),
                                     static_cast<std::uint8_t>(std::min(upper_delta, greatest_delta_)));
        if (selected) {
            for (std::size_t byte = 0; byte < validity_.size(); byte += sizeof(std::uint64_t)) {
                (*selected)[byte / sizeof(std::uint64_t)] &= read_word_prefix(validity_.subspan(byte));
            }
            return *selected;
        }
    }
    for (; row < rows_; ++row) {
        if (block_present(validity_, row)) {
            const auto delta = read_delta(deltas_, row, width_);
            const auto selected = static_cast<std::uint64_t>(lower_delta <= delta && delta <= upper_delta);
            selection[row / 64] |= selected << (row % 64);
        }
    }
    return selection;
}

} // namespace glifistore::storage::detail
