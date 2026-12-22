// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/primary_bigint_slots.hpp"
#include "storage/paged/primary_index.hpp"

#include <array>
#include <bit>
#include <chrono>
#include <iostream>
#include <limits>
#include <stdexcept>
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

int main() {
    constexpr paged::PageRef parent{300, 123};
    constexpr auto header = paged::kPrimaryIndexHeaderBytes;
    constexpr auto leaf_stride = paged::kPrimaryIndexLeafSlotBytes;
    constexpr auto branch_stride = paged::kPrimaryIndexBranchSlotBytes;
    constexpr auto key_bytes = sizeof(std::int64_t);
    std::cout << "role,slots,pair,iterations,scalar_ns,native_ns,checksum\n";
    for (const bool leaf : {true, false}) {
        const auto stride = leaf ? leaf_stride : branch_stride;
        const auto capacity = (paged::kPagePayloadBytes - header) / (stride + key_bytes);
        const std::array counts{std::size_t{2},  std::size_t{3},   std::size_t{4},  std::size_t{5},
                                std::size_t{8},  std::size_t{9},   std::size_t{16}, std::size_t{32},
                                std::size_t{64}, std::size_t{256}, capacity - 1,    capacity};
        for (const auto count : counts) {
            const auto key_offset = header + count * stride;
            std::vector<std::byte> storage(1 + key_offset + count * key_bytes);
            auto body = std::span{storage}.subspan(1);
            for (std::size_t index = 0; index < count; ++index) {
                const auto slot = header + index * stride;
                const auto key = key_offset + index * key_bytes;
                const auto value = index == 0           ? std::numeric_limits<std::int64_t>::min()
                                   : index + 1 == count ? std::numeric_limits<std::int64_t>::max()
                                                        : static_cast<std::int64_t>(index) -
                                                              static_cast<std::int64_t>(count / 2);
                write(body, slot, static_cast<std::uint16_t>(key));
                write(body, slot + 2, std::uint16_t{8});
                write(body, slot + 4,
                      leaf ? std::numeric_limits<std::uint64_t>::max() - index : paged::kMaxPageId - index);
                if (!leaf) {
                    write(body, slot + 12, index % 2 == 0 ? parent.birth : std::uint64_t{1});
                }
                write(body, key, std::bit_cast<std::uint64_t>(value));
            }
            const auto check = [&](bool expected) {
                require(detail::validate_primary_bigint_slots(body, count, leaf, parent) == expected &&
                            detail::validate_primary_bigint_slots_scalar(body, count, leaf, parent) ==
                                expected,
                        "fixed-coordinate scalar/native differential witness");
            };
            check(true);
            for (std::size_t index = 0; index < count; ++index) {
                const auto slot = header + index * stride;
                write(body, slot, std::uint16_t{0});
                check(false);
                write(body, slot, static_cast<std::uint16_t>(key_offset + index * key_bytes));
                write(body, slot + 4, std::uint64_t{0});
                check(false);
                write(body, slot + 4,
                      leaf ? std::numeric_limits<std::uint64_t>::max() - index : paged::kMaxPageId - index);
            }
            check(true);
            const auto iterations = 2000000 / count;
            const auto measure = [&](auto kernel) {
                std::size_t checksum = 0;
                const auto started = std::chrono::steady_clock::now();
                for (std::size_t i = 0; i < iterations; ++i) {
                    checksum += static_cast<std::size_t>(
                        kernel(body, count, leaf, {parent.id + i % 16, parent.birth}));
                }
                const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                         std::chrono::steady_clock::now() - started)
                                         .count();
                require(checksum == iterations, "every timed call validates the exact complete node");
                return std::pair{elapsed, checksum};
            };
            for (std::size_t pair = 0; pair < 7; ++pair) {
                std::pair<std::int64_t, std::size_t> scalar;
                std::pair<std::int64_t, std::size_t> native;
                if (pair % 2 == 0) {
                    scalar = measure(detail::validate_primary_bigint_slots_scalar);
                    native = measure(detail::validate_primary_bigint_slots);
                } else {
                    native = measure(detail::validate_primary_bigint_slots);
                    scalar = measure(detail::validate_primary_bigint_slots_scalar);
                }
                std::cout << (leaf ? "leaf" : "branch") << ',' << count << ',' << pair << ',' << iterations
                          << ',' << scalar.first << ',' << native.first << ',' << scalar.second << '\n';
            }
        }
    }
}
