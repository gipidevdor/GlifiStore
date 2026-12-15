// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "platform/benchmark_resident_memory.hpp"
#include "storage/paged/file.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(GLIFISTORE_VFS_FAULT_TESTING)
#error Staged WAL measurement requires the native VFS dispatch
#endif

namespace {

namespace paged = glifistore::storage::paged;
using glifistore::vfs::detail::NativeFile;
using Clock = std::chrono::steady_clock;
constexpr std::size_t kPageBytes = 16'384;
constexpr std::size_t kDataStart = 2 * kPageBytes;
constexpr std::size_t kPageHeaderBytes = 64;
using TestImage = std::array<std::byte, kPageBytes>;
using TestIdentity = std::array<std::byte, 16>;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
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

// The runner extracts this unchanged independent codec from the storage tests.
#include "wire_fixture.inc"

TestImage after_image(TestIdentity identity, TestRoot target, std::uint64_t id) {
    if (id == target.root) {
        return root_set(identity, target, 5, target.generation);
    }
    std::array<std::byte, 16> payload{};
    store(payload, 0, id);
    store(payload, 8, ~id);
    return page(identity, id == 5 ? 3 : 7, id, target.generation, payload);
}

/// Read one carrier at a time to keep the independent exact check bounded.
void verify_main(const std::filesystem::path& path, TestIdentity identity, TestRoot base, TestRoot target,
                 std::span<const TestImage> original) {
    require(std::filesystem::file_size(path) == kDataStart + target.high_water * kPageBytes,
            "main file has an unexpected length");
    std::ifstream file(path, std::ios::binary);
    TestImage actual{};
    const auto compare = [&](const TestImage& expected) {
        file.read(reinterpret_cast<char*>(actual.data()), static_cast<std::streamsize>(actual.size()));
        require(file.good() && actual == expected, "main file differs from the independent page oracle");
    };
    const auto expected_anchor = anchor(identity, target);
    compare(expected_anchor);
    compare(expected_anchor);
    for (const auto& image : original) {
        compare(image);
    }
    for (auto id = base.high_water + 1; id <= target.high_water; ++id) {
        compare(after_image(identity, target, id));
    }
    require(file.peek() == std::char_traits<char>::eof(), "main file has trailing bytes");
}

void run(std::string_view strategy, std::size_t frames, const std::filesystem::path& path) {
    constexpr TestIdentity identity{std::byte{0x11}, std::byte{0xa5}};
    constexpr TestRoot base{1, 3, 1};
    const TestRoot target{2, base.high_water + frames, base.high_water + frames};
    constexpr paged::Identity wire{0xa511, 0};
    const paged::Anchor destination{target.generation, target.high_water, wire, {target.root, 2}};
    const std::array original{
        root_set(identity, base, 2, 1),
        page(identity, 3, 2, 1, std::array{std::byte{0x11}}),
        page(identity, 7, 3, 1, std::array{std::byte{0x22}}),
    };
    auto wal_path = path;
    wal_path += ".wal";
    require(!std::filesystem::exists(path) && !std::filesystem::exists(wal_path),
            "benchmark requires an unused private destination");
    {
        NativeFile main;
        require(take(main.open(path)), "benchmark main already exists");
        success(main.write(0, checkpoint(identity, base, original)));
        success(main.sync());
    }
    auto file = take(paged::File::open(path));

    std::optional<paged::StagedPageImages> staged;
    std::vector<paged::PageImage> resident;
    if (strategy == "staged") {
        staged.emplace(take(paged::StagedPageImages::create(frames)));
    } else {
        resident.reserve(frames);
    }
    for (auto id = base.high_water + 1; id <= target.high_water; ++id) {
        auto image = after_image(identity, target, id);
        if (staged) {
            success(staged->append(image));
        } else {
            resident.push_back(std::move(image));
        }
    }

    const auto started = Clock::now();
    auto result = staged ? file->commit(destination, *staged) : file->commit(destination, resident);
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started).count();
    success(std::move(result));
    const auto memory = take(glifistore::platform::benchmark_resident_memory());
    require(take(file->anchor()) == destination, "committed anchor differs");
    file.reset();
    file = take(paged::File::open(path));
    require(take(file->anchor()) == destination && take(file->root_set()).catalog == paged::PageRef{5, 2},
            "reopened anchor or catalog differs");
    file.reset();

    verify_main(path, identity, base, target, original);
    const auto main_bytes = std::filesystem::file_size(path);
    require(std::filesystem::file_size(wal_path) == 0, "durable commit did not retire the WAL");
    std::cout << "{\"source\":\"" << strategy << "\",\"frames\":" << frames << ",\"commit_ns\":" << ns
              << ",\"commit_peak_rss_bytes\":" << memory.peak_bytes << ",\"main_bytes\":" << main_bytes
              << ",\"wal_bytes\":0,\"oracle\":\"main_exact_reopened\"}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: staged-wal staged|resident 3|4097 PATH");
    const std::string_view strategy = argv[1];
    const std::string_view frames = argv[2];
    require(strategy == "staged" || strategy == "resident", "unadmitted image source");
    require(frames == "3" || frames == "4097", "unadmitted image count");
    run(strategy, frames == "3" ? 3U : 4'097U, argv[3]);
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
