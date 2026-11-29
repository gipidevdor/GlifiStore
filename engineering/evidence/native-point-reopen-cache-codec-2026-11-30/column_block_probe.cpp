#include "storage/column/bigint_column_block.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {

using glifistore::storage::detail::BigintBlockSelection;
using glifistore::storage::detail::BigintColumnBlockView;
using glifistore::storage::detail::encode_bigint_column_block;
using glifistore::storage::detail::kBigintColumnBlockRows;

constexpr std::size_t kRows = kBigintColumnBlockRows;
constexpr unsigned kIterations = 2048;
constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
constexpr auto kUnsignedMax = std::numeric_limits<std::uint64_t>::max();
constexpr auto kSign = std::uint64_t{1} << 63;

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

std::int64_t signed_value(std::uint64_t delta) noexcept {
    return delta < kSign ? kMin + static_cast<std::int64_t>(delta) : static_cast<std::int64_t>(delta - kSign);
}

std::uint64_t mask_digest(const BigintBlockSelection& words) noexcept {
    std::uint64_t value = 0xcbf2'9ce4'8422'2325ULL;
    for (const auto word : words) {
        value = (value ^ word) * 0x100'0000'01b3ULL;
    }
    return value;
}

template <typename F>
void measure(unsigned width, std::string_view mode, std::string_view operation, std::uint64_t expected,
             F&& body) {
    const auto start = std::chrono::steady_clock::now();
    std::uint64_t digest = 0;
    for (unsigned iteration = 0; iteration < kIterations; ++iteration) {
        digest += body();
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    if (digest != expected * kIterations) {
        throw std::runtime_error("timed operation disagrees with its checked reference");
    }
    std::cout << width << ',' << mode << ',' << operation << ',' << kRows << ',' << kIterations << ','
              << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << ',' << digest
              << '\n';
}

void run(unsigned width, bool nullable) {
    const auto max_delta = width == 64 ? kUnsignedMax : (std::uint64_t{1} << width) - 1;
    std::array<std::int64_t, kRows> values{};
    std::array<std::uint64_t, kRows / 64> validity{};
    for (std::size_t i = 0; i < kRows; ++i) {
        const auto delta = (static_cast<std::uint64_t>(i) * 0x9e37'79b9'7f4a'7c15ULL) & max_delta;
        values[i] = signed_value(delta);
        if (!nullable || i % 5 != 2) {
            validity[i / 64] |= std::uint64_t{1} << (i % 64);
        }
    }
    values[0] = kMin;
    values[1] = signed_value(max_delta);
    const auto bitmap =
        nullable ? std::span<const std::uint64_t>{validity} : std::span<const std::uint64_t>{};
    const auto encoded = take(encode_bigint_column_block({values, bitmap}));
    if (std::to_integer<unsigned>(encoded[6]) != width) {
        throw std::runtime_error("fixture does not use the declared width");
    }
    const auto view = take(BigintColumnBlockView::open(encoded));
    const auto mode = nullable ? "nullable" : "dense";
    const auto lower = signed_value(max_delta / 4);
    const auto upper = signed_value(max_delta / 2 + max_delta / 4);

    BigintBlockSelection reference_partial{};
    std::uint64_t reference_values = 0;
    for (std::size_t i = 0; i < kRows; ++i) {
        if ((validity[i / 64] & (std::uint64_t{1} << (i % 64))) != 0) {
            reference_values += static_cast<std::uint64_t>(values[i]) + i + 1;
            if (lower <= values[i] && values[i] <= upper) {
                reference_partial[i / 64] |= std::uint64_t{1} << (i % 64);
            }
        }
    }
    if (view.select_inclusive(lower, upper) != reference_partial ||
        view.select_inclusive(kMin, kMax) != validity) {
        throw std::runtime_error("filter result disagrees with reference bitmap");
    }
    measure(width, mode, "open", kRows,
            [&] { return static_cast<std::uint64_t>(take(BigintColumnBlockView::open(encoded)).size()); });
    measure(width, mode, "permuted-values", reference_values, [&] {
        std::uint64_t digest = 0;
        for (std::size_t i = 0; i < kRows; ++i) {
            const auto row = (i * 77) % kRows;
            if (const auto value = take(view.value_at(row)); value) {
                digest += static_cast<std::uint64_t>(*value) + row + 1;
            }
        }
        return digest;
    });
    measure(width, mode, "bounded-range", mask_digest(reference_partial),
            [&] { return mask_digest(view.select_inclusive(lower, upper)); });
    measure(width, mode, "full-range", mask_digest(validity),
            [&] { return mask_digest(view.select_inclusive(kMin, kMax)); });
}

} // namespace

int main() {
    try {
        std::cout << "width,mode,operation,rows,iterations,elapsed_ns,digest\n";
        for (const auto width : {0U, 1U, 7U, 17U, 32U, 63U, 64U}) {
            run(width, false);
            run(width, true);
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
