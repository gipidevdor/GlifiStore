#include "storage/column/bigint_column_block.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {

using glifistore::storage::detail::BigintBlockSelection;
using glifistore::storage::detail::BigintColumnBlockView;
using glifistore::storage::detail::encode_bigint_column_block;
using glifistore::storage::detail::kBigintColumnBlockRows;

constexpr unsigned kIterations = 16384;
constexpr auto kUnsignedMax = std::numeric_limits<std::uint64_t>::max();

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

std::int64_t signed_value(std::uint64_t delta) noexcept {
    return std::bit_cast<std::int64_t>(delta ^ (std::uint64_t{1} << 63));
}

std::uint64_t digest(const BigintBlockSelection& selection) noexcept {
    std::uint64_t hash = 0xcbf2'9ce4'8422'2325ULL;
    for (const auto word : selection) {
        hash = (hash ^ word) * 0x100'0000'01b3ULL;
    }
    return hash;
}

struct Mode {
    std::string_view name;
    std::size_t null_modulus;
    bool mostly_null;
};

void measure(unsigned width, std::size_t rows, Mode mode) {
    const auto maximum = width == 64 ? kUnsignedMax : (std::uint64_t{1} << width) - 1;
    std::array<std::int64_t, kBigintColumnBlockRows> values{};
    BigintBlockSelection validity{};
    for (std::size_t row = 0; row < rows; ++row) {
        const auto delta = (static_cast<std::uint64_t>(row) * 0x9e37'79b9'7f4a'7c15ULL) & maximum;
        values[row] = signed_value(delta);
        const bool periodic = row % mode.null_modulus == 2;
        if (row < 2 || periodic == mode.mostly_null) {
            validity[row / 64] |= std::uint64_t{1} << (row % 64);
        }
    }
    values[0] = signed_value(0);
    values[1] = signed_value(maximum);
    const auto bitmap = std::span<const std::uint64_t>{validity}.first((rows + 63) / 64);
    const auto encoded = take(encode_bigint_column_block({std::span{values}.first(rows), bitmap}));
    if (std::to_integer<unsigned>(encoded[6]) != width) {
        throw std::runtime_error("fixture does not use the declared width");
    }
    const auto storage = std::make_unique_for_overwrite<std::byte[]>(encoded.size() + 1);
    const std::span shifted{storage.get() + 1, encoded.size()};
    std::ranges::copy(encoded, shifted.begin());
    const auto view = take(BigintColumnBlockView::open(shifted));

    constexpr std::size_t kRanges = 8;
    std::array<std::pair<std::int64_t, std::int64_t>, kRanges> ranges{};
    std::uint64_t reference = 0;
    for (std::size_t index = 0; index < ranges.size(); ++index) {
        const auto lower = signed_value(index % (maximum / 2 + 1));
        const auto upper = signed_value(maximum - 1 - (index * 3) % (maximum / 2));
        ranges[index] = {lower, upper};
        BigintBlockSelection expected{};
        for (std::size_t row = 0; row < rows; ++row) {
            const bool present = ((validity[row / 64] >> (row % 64)) & 1U) != 0;
            if (present && lower <= values[row] && values[row] <= upper) {
                expected[row / 64] |= std::uint64_t{1} << (row % 64);
            }
        }
        if (view.select_inclusive(lower, upper) != expected) {
            throw std::runtime_error("range mask differs from scalar oracle");
        }
        reference += digest(expected);
    }

    const auto start = std::chrono::steady_clock::now();
    std::uint64_t observed = 0;
    for (unsigned iteration = 0; iteration < kIterations; ++iteration) {
        const auto [lower, upper] = ranges[iteration % ranges.size()];
        observed += digest(view.select_inclusive(lower, upper));
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    if (observed != reference * (kIterations / kRanges)) {
        throw std::runtime_error("timed masks differ from checked digest");
    }
    std::cout << width << ',' << rows << ',' << mode.name << ',' << kIterations << ','
              << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << ',' << observed
              << '\n';
}

} // namespace

int main() {
    try {
        constexpr std::array modes{Mode{"dense", 1, false}, Mode{"nullable", 5, false},
                                   Mode{"sparse", 19, true}};
        std::cout << "width,rows,mode,iterations,elapsed_ns,digest\n";
        for (const unsigned width : {2U, 3U, 4U, 5U, 6U, 7U, 8U}) {
            for (const std::size_t rows : {15U, 16U, 17U, 63U, 64U, 65U, 129U, 256U}) {
                for (const auto mode : modes) {
                    measure(width, rows, mode);
                }
            }
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
