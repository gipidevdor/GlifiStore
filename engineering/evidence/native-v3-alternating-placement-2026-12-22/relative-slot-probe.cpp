// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/relative_row_slots.hpp"
#include "storage/paged/rows.hpp"

#include <array>
#include <chrono>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace paged = glifistore::storage::paged;
namespace detail = glifistore::storage::detail;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> void write(std::span<std::byte> bytes, std::size_t offset, T number) {
    static_assert(std::is_unsigned_v<T>);
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        bytes[offset + index] = static_cast<std::byte>(number % 256U);
        number = static_cast<T>(number / 256U);
    }
}

void relative_row_slot_kernel() {
    namespace detail = glifistore::storage::detail;
    constexpr auto stride = paged::kRelativeRowPageSlotBytes;
    constexpr auto header = paged::kRelativeRowPageHeaderBytes;
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    constexpr auto max_difference = std::numeric_limits<std::uint16_t>::max();
    const auto verify = [&](std::span<const std::byte> slots, std::uint64_t first_row, std::size_t body_size,
                            std::optional<std::size_t> expected) {
        require(detail::validate_relative_row_slots_scalar(slots, first_row, body_size) == expected &&
                    detail::validate_relative_row_slots(slots, first_row, body_size) == expected,
                "relative coordinate strategies agree with the independent extent or rejection");
    };
    const auto encode = [&](std::span<std::byte> slots) {
        const auto count = slots.size() / stride;
        auto extent = header + slots.size();
        for (std::size_t index = 0; index < count; ++index) {
            const auto difference = index != 0 && index + 1 == count ? max_difference : index * 79;
            const auto length = 1 + index % 17;
            write(slots, index * stride, static_cast<std::uint16_t>(difference));
            write(slots, index * stride + 2, static_cast<std::uint16_t>(extent));
            write(slots, index * stride + 4, static_cast<std::uint16_t>(length));
            extent += length;
        }
        return extent;
    };
    std::array<std::byte, 1 + 26 * stride> storage{};
    for (std::size_t count = 1; count <= 26; ++count) {
        // An odd byte displacement exercises the actual unaligned borrowed stream.
        const auto slots = std::span{storage}.subspan(1, count * stride);
        const auto extent = encode(slots);
        const auto first_row = count == 1 ? maximum : maximum - max_difference;
        verify(slots, first_row, extent, extent);
        verify(slots, first_row, extent + 1, extent); // The caller handles trailing bytes.
        verify(slots, first_row, extent - 1, std::nullopt);
        verify(slots.first(slots.size() - 1), first_row, extent, std::nullopt);
    }
    constexpr std::size_t count = 18; // Scalar initial slot, two complete vectors and one tail slot.
    const auto slots = std::span{storage}.subspan(1, count * stride);
    const auto extent = encode(slots);
    const auto first_row = maximum - max_difference;
    verify(slots, 0, extent, std::nullopt);
    verify({}, first_row, extent, std::nullopt);
    verify(slots, first_row, std::numeric_limits<std::size_t>::max(), std::nullopt);
    for (std::size_t index = 0; index < count; ++index) {
        const auto difference = index + 1 == count ? max_difference : index * 79;
        const auto preceding_difference = index == 0 ? 1 : (index - 1) * 79;
        write(slots, index * stride, static_cast<std::uint16_t>(preceding_difference));
        verify(slots, first_row, extent, std::nullopt);
        write(slots, index * stride, static_cast<std::uint16_t>(difference));
        if (index != 0) {
            verify(slots, maximum - difference + 1, extent, std::nullopt);
        }
        write(slots, index * stride + 2, max_difference);
        verify(slots, first_row, extent, std::nullopt);
        require(encode(slots) == extent, "the independent fixture restores the complete slot extent");
        write(slots, index * stride + 4, std::uint16_t{0});
        verify(slots, first_row, extent, std::nullopt);
        write(slots, index * stride + 4, max_difference);
        verify(slots, first_row, extent, std::nullopt);
        require(encode(slots) == extent, "the independent fixture restores the complete slot extent");
        // Positive bounded lengths can still violate adjacency at each vector/tail boundary.
        write(slots, index * stride + 4, static_cast<std::uint16_t>(2 + index % 17));
        verify(slots, first_row, extent, std::nullopt);
        require(encode(slots) == extent, "the independent fixture restores the complete slot extent");
    }
    const auto single = slots.first(stride);
    const auto single_extent = header + stride + paged::kMaxInlineRowBytes;
    write(single, 0, std::uint16_t{0});
    write(single, 2, static_cast<std::uint16_t>(header + stride));
    write(single, 4, static_cast<std::uint16_t>(paged::kMaxInlineRowBytes));
    verify(single, maximum, single_extent, single_extent);
    write(single, 4, static_cast<std::uint16_t>(paged::kMaxInlineRowBytes + 1));
    verify(single, maximum, single_extent + 1, std::nullopt);

    std::vector<std::byte> many((paged::kMaxRowPageSlots + 1) * stride);
    const auto maximum_slots = std::span{many}.first(paged::kMaxRowPageSlots * stride);
    const auto maximum_extent = encode(maximum_slots);
    verify(maximum_slots, first_row, maximum_extent, maximum_extent);
    verify(many, first_row, paged::kPagePayloadBytes, std::nullopt);
}

int main() {
    relative_row_slot_kernel();
    std::cout << "independent coordinate oracle passed\n";
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_NEON) && defined(__AARCH64EL__)
    std::cout << "mode,apple_arm64_neon\n";
#else
    std::cout << "mode,scalar_fallback\n";
#endif
    std::cout << "slots,pair,iterations,scalar_ns,native_ns,checksum\n";
    for (const auto count :
         std::array<std::size_t, 9>{1, 8, 9, 16, 24, 64, 256, 512, paged::kMaxRowPageSlots}) {
        std::vector<std::byte> bytes(1 + count * paged::kRelativeRowPageSlotBytes);
        const auto slots = std::span{bytes}.subspan(1);
        auto extent = paged::kRelativeRowPageHeaderBytes + slots.size();
        for (std::size_t i = 0; i < count; ++i) {
            const auto length = 1 + (i % 17);
            write(slots, 6 * i, static_cast<std::uint16_t>(i * 79));
            write(slots, 6 * i + 2, static_cast<std::uint16_t>(extent));
            write(slots, 6 * i + 4, static_cast<std::uint16_t>(length));
            extent += length;
        }
        const auto iterations = 1000000 / count;
        const auto measure = [&](auto kernel) {
            std::size_t checksum = 0;
            const auto started = std::chrono::steady_clock::now();
            for (std::size_t i = 0; i < iterations; ++i) {
                checksum += kernel(slots, 1 + i % 16, extent).value_or(0);
            }
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                     std::chrono::steady_clock::now() - started)
                                     .count();
            require(checksum == iterations * extent, "every timed call validates the exact extent");
            return std::pair{elapsed, checksum};
        };
        for (std::size_t pair = 0; pair < 7; ++pair) {
            std::pair<std::int64_t, std::size_t> scalar;
            std::pair<std::int64_t, std::size_t> native;
            if (pair % 2 == 0) {
                scalar = measure(detail::validate_relative_row_slots_scalar);
                native = measure(detail::validate_relative_row_slots);
            } else {
                native = measure(detail::validate_relative_row_slots);
                scalar = measure(detail::validate_relative_row_slots_scalar);
            }
            std::cout << count << ',' << pair << ',' << iterations << ',' << scalar.first << ','
                      << native.first << ',' << scalar.second << '\n';
        }
    }
}
