#include "glifistore/storage/page_file.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "storage/index/branch_page.hpp"
#include "storage/index/leaf_page.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::Result;
using glifistore::storage::PageFile;
using glifistore::storage::SnapshotFile;
using glifistore::storage::detail::BranchSeparator;
using glifistore::storage::detail::IndexBranchView;
using glifistore::storage::detail::IndexLeafView;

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

void require(bool verified) {
    if (!verified) {
        throw std::runtime_error("storage byte-check fixture differs from expected result");
    }
}

struct Scratch {
    std::filesystem::path path;

    explicit Scratch(const std::filesystem::path& parent)
        : path(parent / ("storage-byte-checks-" + std::to_string(Clock::now().time_since_epoch().count()))) {
        if (!std::filesystem::create_directory(path)) {
            throw std::runtime_error("create unique storage byte-check scratch directory");
        }
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};

template <std::invocable Operation>
void measure(std::string_view scenario, std::size_t extent, std::size_t iterations, Operation operation) {
    operation();
    const auto started = Clock::now();
    for (std::size_t index = 0; index < iterations; ++index) {
        operation();
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
    std::cout << scenario << ',' << extent << ',' << iterations << ',' << elapsed.count() << '\n';
}

void pager(const Scratch& scratch) {
    constexpr std::uint64_t kCapacity = 65536;
    for (const std::uint32_t page_bytes : {4096U, 16384U, 32768U}) {
        const auto path = scratch.path / ("pager-" + std::to_string(page_bytes) + ".bin");
        auto file = take(PageFile::open(path, page_bytes, kCapacity));
        const auto id = take(file->allocate());
        std::vector<std::byte> expected(page_bytes);
        for (std::size_t index = 0; index < expected.size(); ++index) {
            expected[index] = static_cast<std::byte>((index * 37) % 251);
        }
        check(file->write(id, expected));
        check(file->sync());
        std::vector<std::byte> output(page_bytes);
        measure("pager-read", page_bytes, 4000, [&] { check(file->read_into(id, output)); });
        require(output == expected);
        file.reset();
        if (page_bytes == 16384) {
            measure("pager-sparse-reopen", kCapacity, 300, [&] {
                const auto owner = take(PageFile::open(path, page_bytes, kCapacity));
                require(owner->page_count() == 1);
            });
        }
    }
}

void snapshot(const Scratch& scratch) {
    const auto path = scratch.path / "snapshot.gsdb";
    const std::array payload{std::byte{1}, std::byte{5}, std::byte{129}};
    auto file = take(SnapshotFile::open(path));
    check(file->commit(payload, 1));
    file.reset();
    measure("snapshot-reopen", payload.size(), 300, [&] {
        const auto owner = take(SnapshotFile::open(path));
        const auto saved = take(owner->read());
        require(saved.generation == 1 && std::ranges::equal(saved.payload, payload));
    });
}

void index_pages() {
    using namespace glifistore::storage::detail;
    const std::array key{std::byte{7}};
    std::array<std::byte, 16384> leaf{};
    check(initialize_index_leaf(leaf));
    check(insert_index_leaf(leaf, {key, 13}));
    measure("index-leaf-validate", leaf.size(), 12000, [&] {
        const auto view = take(IndexLeafView::open(leaf));
        require(view.size() == 1 && view.find(key) == 13);
    });

    std::array<std::byte, 16384> branch{};
    const std::array separators{BranchSeparator{key, 13}};
    check(build_index_branch(branch, 2, separators));
    measure("index-branch-validate", branch.size(), 12000, [&] {
        const auto view = take(IndexBranchView::open(branch));
        require(view.size() == 1 && view.child_for(key) == 13);
    });
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc != 2) {
            std::cerr << "usage: glifistore_storage_byte_checks_benchmark EXISTING_SCRATCH_PARENT\n";
            return 1;
        }
        const Scratch scratch{argv[1]};
        pager(scratch);
        snapshot(scratch);
        index_pages();
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
