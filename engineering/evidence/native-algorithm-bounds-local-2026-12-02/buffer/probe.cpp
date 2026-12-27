#include "glifistore/storage/buffer_pool.hpp"
#include "glifistore/storage/page_file.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <numeric>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using glifistore::storage::BufferPool;
using glifistore::storage::PageFile;
using glifistore::storage::PageId;
using glifistore::storage::PagePin;
using Clock = std::chrono::steady_clock;

constexpr PageId kSeeded = 513;
constexpr PageId kSparse = 65'536;
constexpr std::size_t kPageBytes = 4096;

void require(bool condition, std::string_view description) {
    if (!condition) {
        throw std::runtime_error(std::string(description));
    }
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void seed(const std::filesystem::path& path, PageId extent) {
    require(!std::filesystem::exists(path), "fixture path must be fresh");
    auto file = take(PageFile::open(path, kPageBytes, extent));
    std::array<std::byte, kPageBytes> page{};
    for (PageId id = 1; id <= kSeeded; ++id) {
        require(take(file->allocate()) == id, "fixture allocation order");
        page[0] = static_cast<std::byte>(id & 255U);
        page[1] = static_cast<std::byte>(id >> 8);
        success(file->write(id, page));
    }
    success(file->sync());
}

PageId witness(const PagePin& pin) {
    const auto bytes = pin.bytes();
    return std::to_integer<PageId>(bytes[0]) + (std::to_integer<PageId>(bytes[1]) << 8);
}

void emit(std::string_view workload, std::size_t capacity, std::size_t operations, Clock::duration elapsed,
          PageId signature) {
    std::cout << workload << ',' << capacity << ',' << operations << ','
              << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << ',' << signature
              << '\n';
}

std::vector<PageId> consecutive(std::size_t length) {
    std::vector<PageId> ids(length);
    std::iota(ids.begin(), ids.end(), PageId{1});
    return ids;
}

void hot(const std::shared_ptr<PageFile>& file, std::string_view shape, std::span<const PageId> ids) {
    constexpr std::size_t kOperations = 262'144;
    auto pool = take(BufferPool::create(file, ids.size()));
    for (const auto id : ids) {
        require(witness(take(pool->pin(id))) == id, "warm exact page");
    }
    PageId sum = 0;
    const auto begin = Clock::now();
    for (std::size_t step = 0; step < kOperations; ++step) {
        const auto id = ids[(step * 73U) & (ids.size() - 1)];
        sum += witness(take(pool->pin(id)));
    }
    const auto elapsed = Clock::now() - begin;
    require(sum == (kOperations / ids.size()) * std::accumulate(ids.begin(), ids.end(), PageId{0}),
            "hot fixture exact signature");
    emit(shape, ids.size(), kOperations, elapsed, sum);
}

void churn(const std::shared_ptr<PageFile>& file, std::string_view shape, std::size_t capacity) {
    constexpr std::size_t kWorking = 512;
    constexpr std::size_t kOperations = 4 * kWorking;
    auto pool = take(BufferPool::create(file, capacity));
    for (PageId id = 1; id <= capacity; ++id) {
        require(witness(take(pool->pin(id))) == id, "warm initial churn page");
    }
    PageId sum = 0;
    const auto begin = Clock::now();
    for (std::size_t step = 0; step < kOperations; ++step) {
        sum += witness(take(pool->pin((step + capacity) % kWorking + 1)));
    }
    const auto elapsed = Clock::now() - begin;
    require(sum == kOperations / kWorking * kWorking * (kWorking + 1) / 2, "churn exact signature");
    emit(shape, capacity, kOperations, elapsed, sum);
}

void busy(const std::shared_ptr<PageFile>& file, std::span<const PageId> cached, PageId missing,
          std::string_view shape) {
    constexpr std::size_t kOperations = 65'536;
    auto pool = take(BufferPool::create(file, cached.size()));
    std::vector<PagePin> pins;
    pins.reserve(cached.size());
    for (const auto id : cached) {
        auto pin = take(pool->pin(id));
        require(witness(pin) == id, "hold exact pinned page");
        pins.push_back(std::move(pin));
    }
    std::size_t count = 0;
    const auto begin = Clock::now();
    for (std::size_t step = 0; step < kOperations; ++step) {
        const auto result = pool->pin(missing);
        count += !result && result.error().code == glifistore::ErrorCode::busy ? 1U : 0U;
    }
    const auto elapsed = Clock::now() - begin;
    require(count == kOperations, "all pinned stay busy without victim I/O");
    emit(shape, cached.size(), kOperations, elapsed, count);
}

void metadata(const std::shared_ptr<PageFile>& file, std::size_t capacity, std::size_t count) {
    std::vector<std::unique_ptr<BufferPool>> pools;
    pools.reserve(count);
    const auto begin = Clock::now();
    for (std::size_t index = 0; index < count; ++index) {
        pools.push_back(take(BufferPool::create(file, capacity)));
    }
    const auto elapsed = Clock::now() - begin;
    std::size_t sum = 0;
    for (const auto& pool : pools) {
        sum += pool->capacity();
    }
    require(sum == count * capacity, "metadata creates identical frame capacity");
    emit("metadata", capacity, count, elapsed, sum);
}

void dense_workloads(const std::shared_ptr<PageFile>& file) {
    hot(file, "tiny-1", consecutive(1));
    hot(file, "tiny-8", consecutive(8));
    auto dense = consecutive(512);
    hot(file, "dense-hot", dense);
    churn(file, "dense-churn", 256);
    busy(file, dense, kSeeded, "dense-busy");
}

void sparse_workloads(const std::shared_ptr<PageFile>& file) {
    hot(file, "sparse-contiguous", consecutive(128));
    auto mixed = consecutive(512);
    std::mt19937 generator(8305);
    std::ranges::shuffle(mixed, generator);
    mixed.resize(128);
    hot(file, "sparse-mixed", mixed);
    churn(file, "sparse-churn", 128);
    std::array<std::vector<PageId>, 32> groups;
    for (PageId id = 1; id <= kSeeded; ++id) {
        const auto home = static_cast<std::size_t>((id * 0x9e3779b97f4a7c15ULL) >> 59);
        groups[home].push_back(id);
    }
    const auto& group = *std::ranges::max_element(groups, {}, &std::vector<PageId>::size);
    require(group.size() > 16, "same-home control has an absent shared-home key");
    const auto cluster = std::span<const PageId>{group}.first(16);
    hot(file, "sparse-shared-home", cluster);
    busy(file, cluster, group[16], "sparse-shared-home-busy");
}

} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 4, "usage: probe seed|run|metadata dense|sparse fixture.pages");
        const std::string_view mode = argv[1];
        const std::string_view kind = argv[2];
        require(kind == "dense" || kind == "sparse", "unknown fixture kind");
        const std::filesystem::path path = argv[3];
        const auto extent = kind == "dense" ? kSeeded : kSparse;
        if (mode == "seed") {
            seed(path, extent);
            return 0;
        }
        require(std::filesystem::is_regular_file(path), "workloads require a seeded fixture");
        auto file = take(PageFile::open(path, kPageBytes, extent));
        require(file->page_count() == kSeeded, "fixture contains exact allocated extent");
        std::cout << "workload,capacity,operations,elapsed_ns,witness\n";
        if (mode == "metadata") {
            metadata(file, kind == "dense" ? 512 : 16'384, kind == "dense" ? 512 : 24);
        } else {
            require(mode == "run", "unknown probe mode");
            if (kind == "dense") {
                dense_workloads(file);
            } else {
                sparse_workloads(file);
            }
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
