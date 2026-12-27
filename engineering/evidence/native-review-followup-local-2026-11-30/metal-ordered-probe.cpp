#include "platform/metal_bigint_order.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <random>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::Value;
using glifistore::platform::MetalBigintOrder;
using glifistore::platform::MetalBigintOrderPlacement;

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void measure(MetalBigintOrder& engine, std::span<const Value> values, std::span<const std::uint32_t> expected,
             std::span<std::uint32_t> result, std::string_view shape, unsigned sample,
             std::string_view route) {
    const auto start = Clock::now();
    const auto timing = take(engine.order(values, {}, result));
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
    if (!std::ranges::equal(result, expected) ||
        (timing.submit_and_wait.count() == 0) != (route == "automatic" && shape == "ordered")) {
        throw std::runtime_error("permutation or placement differs from the oracle");
    }
    if (sample != 0) {
        std::cout << values.size() << ',' << shape << ',' << sample << ',' << route << ',' << ns << '\n';
    }
}

void run(bool gpu_first) {
    using enum MetalBigintOrderPlacement;
    auto first = take(MetalBigintOrder::open(gpu_first ? gpu_only : automatic));
    auto second = take(MetalBigintOrder::open(gpu_first ? automatic : gpu_only));
    auto& gpu = gpu_first ? first : second;
    auto& selected = gpu_first ? second : first;
    std::mt19937_64 random(221007);
    for (const std::size_t size : {512U, 8192U, 100000U}) {
        for (const std::string_view shape : {"ordered", "random", "late_inversion"}) {
            std::vector<Value> values(size);
            for (std::size_t index = 0; index < size - 1; ++index) {
                values[index] = static_cast<std::int64_t>(index / 3);
            }
            if (shape == "random") {
                std::ranges::shuffle(values, random);
            } else if (shape == "late_inversion") {
                values.back() = std::int64_t{-1};
            }
            std::vector<std::uint32_t> expected(size);
            std::vector<std::uint32_t> result(size);
            std::iota(expected.begin(), expected.end(), std::uint32_t{0});
            std::stable_sort(expected.begin(), expected.end(), [&](std::uint32_t a, std::uint32_t b) {
                const auto* left = std::get_if<std::int64_t>(&values[a]);
                const auto* right = std::get_if<std::int64_t>(&values[b]);
                return left && (!right || *left < *right);
            });
            for (unsigned sample = 0; sample <= 6; ++sample) {
                if ((sample % 2 == 0) == gpu_first) {
                    measure(gpu, values, expected, result, shape, sample, "gpu");
                    measure(selected, values, expected, result, shape, sample, "automatic");
                } else {
                    measure(selected, values, expected, result, shape, sample, "automatic");
                    measure(gpu, values, expected, result, shape, sample, "gpu");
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
        std::cout << "rows,shape,pair,route,elapsed_ns\n";
        run(std::string_view{argv[1]} == "gpu-first");
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
