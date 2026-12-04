// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/buffer_pool.hpp"
#include "glifistore/storage/page_file.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::storage::BufferPool;
using glifistore::storage::PageFile;
using glifistore::storage::PageId;
using glifistore::storage::PagePin;
using Clock = std::chrono::steady_clock;

constexpr std::size_t kPageBytes = 4096;
constexpr PageId kWorkingSet = 512;
constexpr PageId kFixtureSize = kWorkingSet + 1;

/// Throws the fixture or result diagnostic when the workload invariant fails.
void require(bool condition, std::string_view description) {
    if (!condition) {
        throw std::runtime_error(std::string(description));
    }
}

/// Moves a successful result out or throws with its diagnostic.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Throws with the diagnostic from a failed setup or storage operation.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

/// Seeds a fresh synced page file with little-endian page identities.
void seed(const std::filesystem::path& path) {
    require(!std::filesystem::exists(path), "seed requires a fresh fixture path");
    auto file = take(PageFile::open(path, kPageBytes, kFixtureSize));
    std::array<std::byte, kPageBytes> image{};
    for (PageId id = 1; id <= kFixtureSize; ++id) {
        require(take(file->allocate()) == id, "fixture allocation order");
        image[0] = static_cast<std::byte>(id & 255U);
        image[1] = static_cast<std::byte>(id >> 8);
        success(file->write(id, image));
    }
    success(file->sync());
}

/// Reads the page identity stored at the front of a pinned image.
[[nodiscard]] PageId witness(const PagePin& pin) {
    const auto bytes = pin.bytes();
    return std::to_integer<PageId>(bytes[0]) + (std::to_integer<PageId>(bytes[1]) << 8);
}

/// Writes one elapsed-time and workload-witness record.
void emit(std::string_view workload, std::size_t capacity, std::size_t operations, Clock::duration elapsed,
          std::uint64_t witness_sum) {
    std::cout << workload << ',' << capacity << ',' << operations << ','
              << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << ',' << witness_sum
              << '\n';
}

/// Times warmed pins in a permuted cycle and checks the page identity sum.
void hot_hits(const std::shared_ptr<PageFile>& file, std::size_t capacity, std::size_t operations) {
    auto buffer = take(BufferPool::create(file, capacity));
    for (PageId id = 1; id <= capacity; ++id) {
        require(witness(take(buffer->pin(id))) == id, "warm exact hot page");
    }
    std::uint64_t checksum = 0;
    const auto begin = Clock::now();
    for (std::size_t step = 0; step < operations; ++step) {
        const auto id = (step * 73) % capacity + 1;
        checksum += witness(take(buffer->pin(id)));
    }
    const auto elapsed = Clock::now() - begin;
    require(operations % capacity == 0 && checksum == (operations / capacity) * capacity * (capacity + 1) / 2,
            "hot scan preserves page identities");
    emit("hot", capacity, operations, elapsed, checksum);
}

/// Times clean evictions across a cycle larger than cache capacity.
void clean_churn(const std::shared_ptr<PageFile>& file) {
    constexpr std::size_t kCapacity = 256;
    constexpr std::size_t kOperations = 8 * kWorkingSet;
    auto buffer = take(BufferPool::create(file, kCapacity));
    for (PageId id = 1; id <= kCapacity; ++id) {
        require(witness(take(buffer->pin(id))) == id, "warm exact initial churn page");
    }
    std::uint64_t checksum = 0;
    const auto begin = Clock::now();
    for (std::size_t step = 0; step < kOperations; ++step) {
        const auto id = (step + kCapacity) % kWorkingSet + 1;
        checksum += witness(take(buffer->pin(id)));
    }
    const auto elapsed = Clock::now() - begin;
    require(checksum == kOperations / kWorkingSet * kWorkingSet * (kWorkingSet + 1) / 2,
            "churn preserves page identities");
    emit("churn", kCapacity, kOperations, elapsed, checksum);
}

/// Holds every frame pinned and checks that every timed extra pin is busy.
void all_pinned(const std::shared_ptr<PageFile>& file) {
    constexpr std::size_t kCapacity = kWorkingSet;
    constexpr std::size_t kOperations = 65'536;
    auto buffer = take(BufferPool::create(file, kCapacity));
    std::vector<PagePin> pins;
    pins.reserve(kCapacity);
    for (PageId id = 1; id <= kCapacity; ++id) {
        auto pin = take(buffer->pin(id));
        require(witness(pin) == id, "hold exact pinned page");
        pins.push_back(std::move(pin));
    }
    std::uint64_t busy = 0;
    const auto begin = Clock::now();
    for (std::size_t step = 0; step < kOperations; ++step) {
        const auto result = buffer->pin(kFixtureSize);
        busy += !result && result.error().code == glifistore::ErrorCode::busy ? 1U : 0U;
    }
    const auto elapsed = Clock::now() - begin;
    require(busy == kOperations, "all-pinned requests stay busy without eviction");
    emit("busy", kCapacity, kOperations, elapsed, busy);
}

} // namespace

/// Seeds a fresh fixture or measures the three cache workloads on an existing fixture.
int main(int argc, char** argv) {
    try {
        require(argc == 3, "usage: buffer_index seed|run fixture.pages");
        const std::string_view mode = argv[1];
        const std::filesystem::path path = argv[2];
        if (mode == "seed") {
            seed(path);
            return 0;
        }
        require(mode == "run" && std::filesystem::is_regular_file(path), "run requires a seeded fixture");
        auto file = take(PageFile::open(path, kPageBytes, kFixtureSize));
        require(file->page_count() == kFixtureSize, "fixture is incomplete");
        std::cout << "workload,capacity,operations,elapsed_ns,witness\n";
        hot_hits(file, 1, 524'288);
        hot_hits(file, 8, 524'288);
        hot_hits(file, 512, 524'288);
        clean_churn(file);
        all_pinned(file);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
