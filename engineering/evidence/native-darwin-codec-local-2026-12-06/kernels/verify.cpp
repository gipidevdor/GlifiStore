// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/native_bigint_block.hpp"
#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <iostream>
#include <span>
#include <stdexcept>
#include <vector>

using Bytes = std::span<const std::byte>;
using Words = std::span<std::int64_t>;

namespace glifistore::platform {
std::size_t decode_prior(Bytes, Words, std::byte) noexcept;
}

constexpr std::array routines{glifistore::platform::decode_prior,
                              glifistore::platform::decode_tagged_bigint_prefix};
constexpr std::size_t cell_size = 9;
constexpr std::byte tag{0x8c};
constexpr std::int64_t sentinel = 53;

std::vector<std::int64_t> fixture(std::size_t count) {
    std::vector<std::int64_t> expected(count);
    for (std::size_t index = 0; index < count; ++index) {
        expected[index] =
            std::bit_cast<std::int64_t>((std::uint64_t{1} << 63U) + 0x0123456789abcdefULL * index);
    }
    return expected;
}

void encode(std::span<const std::int64_t> expected, std::span<std::byte> bytes) {
    for (std::size_t index = 0; index < expected.size(); ++index) {
        auto word = bytes.subspan(index * cell_size).first<cell_size>();
        word.front() = tag;
        glifistore::core::write_le<std::uint64_t>(word.subspan<1>(),
                                                  std::bit_cast<std::uint64_t>(expected[index]));
    }
}

void correctness() {
    for (const auto count : {0U, 1U, 4U, 7U, 8U, 9U, 15U, 16U, 17U, 63U, 64U, 65U}) {
        auto expected = fixture(count);
        std::vector<std::int64_t> actual(count);
        for (std::size_t offset = 0; offset < 32; ++offset) {
            std::vector<std::byte> bytes(offset + count * cell_size);
            auto input = std::span(bytes).subspan(offset);
            encode(expected, input);
            for (std::size_t stop = 0; stop <= count; ++stop) {
                if (stop < count) {
                    input[stop * cell_size] = std::byte{1};
                }
                for (auto decode : routines) {
                    std::ranges::fill(actual, sentinel);
                    if (decode(input, actual, tag) != stop ||
                        !std::ranges::equal(std::span(actual).first(stop), std::span(expected).first(stop)) ||
                        !std::ranges::all_of(std::span(actual).subspan(stop),
                                             [](auto v) { return v == sentinel; })) {
                        throw std::runtime_error("tagged wire oracle");
                    }
                }
                if (stop < count) {
                    input[stop * cell_size] = tag;
                }
            }
        }
    }
}

int main() try {
    correctness();
    std::cout << "size,offset,variant,repeat,ns\n";
    for (const std::size_t count : {1U, 4U, 8U, 64U, 512U, 4096U, 65536U, 524288U}) {
        const auto repeats = std::min<std::size_t>(300'000, 2'000'000 / count);
        const auto expected = fixture(count);
        std::vector<std::int64_t> result(count);
        for (std::size_t offset : {0U, 7U, 13U}) {
            std::vector<std::byte> owner(offset + count * cell_size);
            auto bytes = std::span(owner).subspan(offset);
            encode(expected, bytes);
            for (std::size_t attempt = 0; attempt < 9; ++attempt) {
                for (std::size_t arm = 0; arm < routines.size(); ++arm) {
                    const auto index = (attempt + arm) % routines.size();
                    const auto decode = routines[index];
                    std::size_t admitted = 0;
                    const auto start = std::chrono::steady_clock::now();
                    for (std::size_t run = 0; run < repeats; ++run) {
                        admitted += decode(bytes, result, tag);
                    }
                    const auto elapsed = std::chrono::steady_clock::now() - start;
                    if (admitted != repeats * count || result != expected) {
                        throw std::runtime_error("timed wire oracle");
                    }
                    std::cout << count << ',' << offset << ',' << index << ',' << attempt << ','
                              << std::chrono::duration<double, std::nano>(elapsed).count() /
                                     static_cast<double>(repeats)
                              << '\n';
                }
            }
        }
    }
} catch (const std::exception& e) {

    std::cerr << e.what() << '\n';
    return 1;
}
