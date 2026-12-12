#include "storage/column/bigint_column_block.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::storage::detail::BigintColumnBlockView;
using glifistore::storage::detail::encode_bigint_column_block;
using glifistore::storage::detail::kBigintColumnBlockRows;

constexpr unsigned kIterations = 4096;
constexpr auto kSign = std::uint64_t{1} << 63;

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

std::uint64_t hash_bytes(std::span<const std::byte> bytes) noexcept {
    std::uint64_t result = 14695981039346656037ULL;
    for (const auto byte : bytes) {
        result = (result ^ std::to_integer<std::uint8_t>(byte)) * 1099511628211ULL;
    }
    return result;
}

template <typename Run>
void measure(unsigned width, std::size_t rows, std::string_view mode, std::string_view operation,
             std::uint64_t expected, std::uint64_t digest, Run run) {
    std::uint64_t sum = 0;
    const auto start = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < kIterations; ++i) {
        sum += run();
    }
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
    if (sum != expected * kIterations) {
        throw std::runtime_error("timed operation disagreed with the reference");
    }
    std::cout << width << ',' << rows << ',' << mode << ',' << operation << ',' << kIterations << ','
              << elapsed.count() << ',' << sum << ',' << digest << '\n';
}

void check_case(unsigned width, std::size_t rows, bool nullable) {
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    const auto mask = width == 0 ? 0 : std::numeric_limits<std::uint64_t>::max() >> (64 - width);
    const auto origin = width == 64 ? std::uint64_t{0} : std::uint64_t{249};
    std::array<std::int64_t, kBigintColumnBlockRows> values{};
    std::array<std::uint64_t, kBigintColumnBlockRows / 64> bitmap{};
    auto is_present = [&](std::size_t row) { return !nullable || row % 5 != 2; };
    for (std::size_t row = 0; row < rows; ++row) {
        const auto delta = row == 0 ? 0 : row == 1 ? mask : (row * 0x9e3779b97f4a7c15ULL) & mask;
        values[row] = std::bit_cast<std::int64_t>((origin + delta) ^ kSign);
        if (is_present(row)) {
            bitmap[row / 64] |= std::uint64_t{1} << (row % 64);
        }
    }
    if (values.front() != smallest + static_cast<std::int64_t>(origin)) {
        throw std::runtime_error("incorrect fixture base");
    }
    const auto input = std::span{values}.first(rows);
    const auto validity = nullable ? std::span<const std::uint64_t>{bitmap}.first((rows + 63) / 64)
                                   : std::span<const std::uint64_t>{};
    const auto encoded = take(encode_bigint_column_block({input, validity}));
    if (std::to_integer<unsigned>(encoded[6]) != width) {
        throw std::runtime_error("incorrect fixture width");
    }
    auto unaligned = std::vector<std::byte>(encoded.size() + 1);
    std::ranges::copy(encoded, unaligned.begin() + 1);
    const auto bytes = std::span{unaligned}.subspan(1);
    const auto view = take(BigintColumnBlockView::open(bytes));
    for (std::size_t row = 0; row < rows; ++row) {
        if (take(view.value_at(row)) != (is_present(row) ? std::optional{values[row]} : std::nullopt)) {
            throw std::runtime_error("incorrect decoded value");
        }
    }
    const auto digest = hash_bytes(encoded);
    const auto mode = nullable ? "nullable" : "dense";
    measure(width, rows, mode, "open", rows, digest,
            [&] { return take(BigintColumnBlockView::open(bytes)).size(); });
    const auto sample = [](std::span<const std::byte> data) {
        return data.size() + std::to_integer<std::uint8_t>(data.back());
    };
    measure(width, rows, mode, "encode", sample(encoded), digest,
            [&] { return sample(take(encode_bigint_column_block({input, validity}))); });
}

} // namespace

int main() {
    try {
        std::cout << "width,rows,mode,operation,iterations,elapsed_ns,sample_sum,encoding_digest\n";
        for (const auto rows : {3U, 17U, 256U}) {
            for (const auto width : {0U, 1U, 7U, 8U, 16U, 17U, 32U, 63U, 64U}) {
                check_case(width, rows, false);
                check_case(width, rows, true);
            }
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
