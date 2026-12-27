#include "platform/metal_bigint_count.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::ColumnVector;
using glifistore::Result;
using glifistore::platform::BigintCountThreshold;
using glifistore::platform::MetalBigintCount;
using glifistore::platform::MetalBigintCountPlacement;
using glifistore::platform::MetalBigintCountTiling;

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void check(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

auto elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

void measure(MetalBigintCount& context, ColumnVector<const std::int64_t> left,
             ColumnVector<const std::int64_t> right, std::span<const BigintCountThreshold> thresholds,
             std::span<const std::uint32_t> expected, std::string_view tiling, std::string_view shape,
             unsigned pair, std::string_view route) {
    std::array<std::uint32_t, 8> values{};
    const auto output = std::span{values}.first(thresholds.size());
    const auto start = Clock::now();
    check(context.prepare(left, right));
    const auto prepare_ns = elapsed(start);
    const auto invocation = Clock::now();
    check(context.count(thresholds, output));
    const auto first_ns = elapsed(invocation);
    if (!std::ranges::equal(output, expected)) {
        throw std::runtime_error("first output differs from signed scalar oracle");
    }
    constexpr unsigned kCalls = 8;
    std::int64_t warm_ns = 0;
    for (unsigned call = 0; call < kCalls; ++call) {
        const auto before = Clock::now();
        check(context.count(thresholds, output));
        warm_ns += elapsed(before);
        if (!std::ranges::equal(output, expected)) {
            throw std::runtime_error("reused output differs from signed scalar oracle");
        }
    }
    std::cout << tiling << ',' << left.values.size() << ',' << shape << ',' << thresholds.size() << ','
              << pair << ',' << route << ',' << prepare_ns << ',' << first_ns << ',' << kCalls << ','
              << warm_ns << '\n';
}

void run(MetalBigintCountTiling tiling, bool gpu_first) {
    const auto name = tiling == MetalBigintCountTiling::four_thresholds ? "grouped" : "single";
    using enum MetalBigintCountPlacement;
    auto first = take(MetalBigintCount::open(tiling, gpu_first ? gpu_only : automatic));
    auto second = take(MetalBigintCount::open(tiling, gpu_first ? automatic : gpu_only));
    auto& gpu = gpu_first ? first : second;
    auto& adaptive = gpu_first ? second : first;
    std::mt19937_64 random(761918);
    for (const std::size_t rows : {1025U, 100000U}) {
        std::vector<std::int64_t> left(rows);
        std::vector<std::int64_t> right(rows);
        for (std::size_t row = 0; row < rows; ++row) {
            left[row] = std::bit_cast<std::int64_t>(random());
            right[row] = std::bit_cast<std::int64_t>(random());
        }
        left.front() = std::numeric_limits<std::int64_t>::max();
        right.back() = std::numeric_limits<std::int64_t>::min();
        for (const unsigned stride : {1U, 2U, 4U}) {
            std::vector<std::uint64_t> validity((rows + 63) / 64);
            for (std::size_t row = 0; row < rows; row += stride) {
                validity[row / 64] |= std::uint64_t{1} << (row % 64);
            }
            const auto bitmap =
                stride == 1 ? std::span<const std::uint64_t>{} : std::span<const std::uint64_t>{validity};
            const auto shape = stride == 1 ? "dense" : (stride == 2 ? "bitmap" : "compacted");
            const ColumnVector<const std::int64_t> a{left, bitmap};
            const ColumnVector<const std::int64_t> b{right, {}};
            for (const unsigned width : {1U, 8U}) {
                for (unsigned pair = 0; pair < 7; ++pair) {
                    std::array<BigintCountThreshold, 8> bounds{};
                    std::array<std::uint32_t, 8> expected{};
                    for (unsigned index = 0; index < width; ++index) {
                        bounds[index] = {std::bit_cast<std::int64_t>(random()),
                                         std::bit_cast<std::int64_t>(random())};
                        for (std::size_t row = 0; row < rows; row += stride) {
                            if (left[row] > bounds[index].left_min && right[row] > bounds[index].right_min) {
                                ++expected[index];
                            }
                        }
                    }
                    const auto queries = std::span{bounds}.first(width);
                    const auto answers = std::span{expected}.first(width);
                    if (pair == 0) {
                        std::array<std::uint32_t, 8> warm{};
                        for (auto* context : {&adaptive, &gpu}) {
                            check(context->prepare(a, b));
                            check(context->count(queries, std::span{warm}.first(width)));
                            if (!std::ranges::equal(std::span{warm}.first(width), answers)) {
                                throw std::runtime_error("warm-up differs from signed scalar oracle");
                            }
                        }
                    } else if ((pair % 2 != 0) == gpu_first) {
                        measure(gpu, a, b, queries, answers, name, shape, pair, "gpu");
                        measure(adaptive, a, b, queries, answers, name, shape, pair, "automatic");
                    } else {
                        measure(adaptive, a, b, queries, answers, name, shape, pair, "automatic");
                        measure(gpu, a, b, queries, answers, name, shape, pair, "gpu");
                    }
                }
            }
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2 ||
            (std::string_view{argv[1]} != "gpu-first" && std::string_view{argv[1]} != "automatic-first")) {
            throw std::runtime_error("choose gpu-first or automatic-first");
        }
        const bool gpu_first = std::string_view{argv[1]} == "gpu-first";
        std::cout << "tiling,rows,shape,queries,pair,route,prepare_ns,first_ns,warm_calls,warm_ns\n";
        run(MetalBigintCountTiling::single_threshold, gpu_first);
        run(MetalBigintCountTiling::four_thresholds, gpu_first);
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
