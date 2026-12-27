// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/snapshot_file.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <vector>

namespace {

using glifistore::storage::kSnapshotPageBytes;
using glifistore::storage::Snapshot;
using glifistore::storage::SnapshotFile;

enum class Update { same, sparse, dense };

struct Fixture {
    std::size_t bytes;
    Update update;
};

/// Match one bounded fixture description to the driver's admitted sizes.
Fixture scenario(std::string_view kind) {
    constexpr std::size_t large_bytes = 128U * 1024U * 1024U + 13U;
    if (kind == "large-identical") {
        return {large_bytes, Update::same};
    }
    if (kind == "large-sparse") {
        return {large_bytes, Update::sparse};
    }
    if (kind == "dense") {
        return {8U * 1024U * 1024U + 13U, Update::dense};
    }
    if (kind == "small") {
        return {kSnapshotPageBytes + 13U, Update::sparse};
    }
    throw std::runtime_error("unknown fixture");
}

/// Distinguish offsets within and between logical pages.
std::byte base_byte(std::size_t offset) {
    return static_cast<std::byte>((offset ^ (offset >> 8U) ^ (offset >> 16U)) & 0xFFU);
}

/// Describe the exact logical successor, including its non-aligned tail.
std::byte target_byte(const Fixture& fixture, std::size_t offset) {
    auto byte = base_byte(offset);
    if (fixture.update == Update::dense ||
        (fixture.update == Update::sparse && offset == fixture.bytes - 2U)) {
        byte ^= std::byte{0xa7};
    }
    return byte;
}

template <class T> T take(glifistore::Result<T> result) {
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

/// Persist the common generation used to prepare both paired clones.
void create(const std::filesystem::path& file, std::size_t bytes) {
    if (std::filesystem::exists(file)) {
        throw std::runtime_error("fixture already exists");
    }
    auto owner = take(SnapshotFile::open(file));
    Snapshot snapshot{1, std::vector<std::byte>(bytes)};
    for (std::size_t offset = 0; offset < bytes; ++offset) {
        snapshot.payload[offset] = base_byte(offset);
    }
    success(owner->commit_owned(std::move(snapshot)));
}

/// Validate both the published generation and every byte through public reopen.
void verify(const std::filesystem::path& file, const Fixture& fixture) {
    auto owner = take(SnapshotFile::open(file));
    const auto layout = take(owner->layout());
    if (layout.generation != 2 || layout.payload_bytes != fixture.bytes) {
        throw std::runtime_error("unexpected reopened layout");
    }

    std::array<std::byte, kSnapshotPageBytes> page;
    for (std::size_t offset = 0; offset < fixture.bytes; offset += kSnapshotPageBytes) {
        success(owner->read_page(offset / kSnapshotPageBytes, layout.generation, page));
        const auto count = std::min(fixture.bytes - offset, page.size());
        for (std::size_t index = 0; index < page.size(); ++index) {
            const auto expected = index < count ? target_byte(fixture, offset + index) : std::byte{};
            if (page[index] != expected) {
                throw std::runtime_error("unexpected reopened byte");
            }
        }
    }
}

/// Time only the owned commit and report a sample after the reopen oracle succeeds.
void observe(const std::filesystem::path& file, const Fixture& fixture) {
    auto owner = take(SnapshotFile::open(file));
    const auto layout = take(owner->layout());
    if (layout.generation != 1 || layout.payload_bytes != fixture.bytes) {
        throw std::runtime_error("unexpected fixture layout");
    }

    Snapshot target{2, std::vector<std::byte>(fixture.bytes)};
    for (std::size_t offset = 0; offset < fixture.bytes; ++offset) {
        target.payload[offset] = target_byte(fixture, offset);
    }
    const auto start = std::chrono::steady_clock::now();
    auto committed = owner->commit_owned(std::move(target));
    const auto finish = std::chrono::steady_clock::now();
    success(std::move(committed));
    struct rusage usage{};
    if (::getrusage(RUSAGE_SELF, &usage) != 0) {
        throw std::runtime_error("getrusage failed");
    }
    owner.reset();
    verify(file, fixture);

    const auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start).count();
    std::cout << duration << ',' << usage.ru_maxrss << '\n';
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 4) {
            throw std::runtime_error("usage: sparse_commit create|observe SCENARIO FILE");
        }
        const std::string_view command(argv[1]);
        const auto fixture = scenario(argv[2]);
        const std::filesystem::path file(argv[3]);
        if (command == "create") {
            create(file, fixture.bytes);
        } else if (command == "observe") {
            observe(file, fixture);
        } else {
            throw std::runtime_error("unknown probe command");
        }
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << '\n';
        return 1;
    }
}
