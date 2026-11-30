#include "glifistore/concurrency/parallel_executor.hpp"

#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

namespace {

bool parse(std::string_view input, std::size_t& number) {
    const auto end = input.data() + input.size();
    const auto [last, error] = std::from_chars(input.data(), end, number);
    return error == std::errc{} && last == end && number > 0;
}

std::uint64_t mix(std::uint64_t value) {
    return (value ^ (value >> 4U)) * 0x9e3779b97f4a7c15ULL;
}

} // namespace

int main(int argc, char** argv) {
    std::size_t workers = 0;
    std::size_t count = 0;
    std::size_t repetitions = 0;
    if (argc != 4 || !parse(argv[1], workers) || !parse(argv[2], count) || !parse(argv[3], repetitions) ||
        count > 1000000) {
        return 2;
    }
    auto executor = glifistore::concurrency::ParallelExecutor::create(workers);
    if (!executor) {
        std::cerr << executor.error().message << '\n';
        return 1;
    }
    std::vector<std::uint64_t> output(count);
    const auto run = [&](std::size_t round) {
        return (*executor)->parallel_for(count, [&](std::size_t index) {
            output[index] = mix(static_cast<std::uint64_t>(round + index));
        });
    };
    if (!run(0)) {
        return 1;
    }
    const auto start = std::chrono::steady_clock::now();
    for (std::size_t round = 1; round <= repetitions; ++round) {
        if (!run(round)) {
            return 1;
        }
    }
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
    std::uint64_t digest = 0;
    for (std::size_t index = 0; index < count; ++index) {
        if (output[index] != mix(static_cast<std::uint64_t>(repetitions + index))) {
            return 1;
        }
        digest ^= output[index];
    }
    std::cout << workers << ',' << count << ',' << repetitions << ',' << elapsed.count() << ',' << digest
              << '\n';
}
