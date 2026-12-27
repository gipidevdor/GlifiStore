// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/concurrency/parallel_executor.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using glifistore::concurrency::ParallelExecutor;

struct Workload {
    std::string_view name;
    std::size_t items;
    std::size_t workers;
    std::size_t runs;
};

constexpr std::array kWorkloads{
    Workload{"serial", 32, 1, 4'096}, Workload{"single", 1, 4, 8'192},  Workload{"short", 32, 4, 1'024},
    Workload{"uneven", 515, 4, 256},  Workload{"wide", 131'075, 4, 32},
};
constexpr std::size_t kSamples = 11;

template <class T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Time a reused executor and verify the callback's complete owning output.
void run(const Workload& workload) {
    auto executor = take(ParallelExecutor::create(workload.workers));
    std::vector<std::uint64_t> output(workload.items);
    std::array<std::int64_t, kSamples> samples{};
    const auto memory = take(glifistore::platform::benchmark_resident_memory());
    for (auto& sample : samples) {
        std::ranges::fill(output, std::uint64_t{0});
        const auto start = std::chrono::steady_clock::now();
        for (std::size_t pass = 1; pass <= workload.runs; ++pass) {
            if (const auto completed = executor->parallel_for(
                    workload.items,
                    [&](std::size_t index) { output[index] = index * std::uint64_t{3} + pass; });
                !completed) {
                throw std::runtime_error(completed.error().message);
            }
        }
        sample =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start)
                .count();
        for (std::size_t index = 0; index < output.size(); ++index) {
            if (output[index] != index * std::uint64_t{3} + workload.runs) {
                throw std::runtime_error("worker failed to produce its indexed output");
            }
        }
    }
    const auto after = take(glifistore::platform::benchmark_resident_memory());
    std::cout << "{\"items\":" << workload.items << ",\"workers\":" << workload.workers
              << ",\"runs\":" << workload.runs << ",\"peak_before\":" << memory.peak_bytes
              << ",\"peak_after\":" << after.peak_bytes << ",\"samples_ns\":[";
    const char* delimiter = "";
    for (const auto sample : samples) {
        std::cout << delimiter << sample;
        delimiter = ",";
    }
    std::cout << "]}\n";
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) {
        throw std::runtime_error("expected a workload name");
    }
    const auto workload = std::ranges::find(kWorkloads, std::string_view(argv[1]), &Workload::name);
    if (workload == kWorkloads.end()) {
        throw std::runtime_error("unknown workload");
    }
    run(*workload);
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
