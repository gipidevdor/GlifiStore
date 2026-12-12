// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/page_file.hpp"
#include "glifistore/storage/snapshot_file.hpp"

#if defined(GLIFISTORE_NATIVE_OPEN_TRACE)
#include "trace.hpp"
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::storage::PageFile;
using glifistore::storage::SnapshotFile;
using Clock = std::chrono::steady_clock;

constexpr auto kPagerBytes = std::uint32_t{4096};
constexpr auto kPagerCapacity = std::uint64_t{15};

/// Surface a failed native oracle to the runner.
void require(bool accepted, std::string_view message) {
    if (!accepted) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwrap an admitted operation while preserving its diagnostic.
template <class T> T take(Result<T> result) {
    require(result.has_value(), result ? "" : result.error().message);
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

/// Give each byte in a payload a predictable value across the page boundaries.
std::vector<std::byte> fixture(std::size_t count) {
    std::vector<std::byte> bytes(count);
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        bytes[i] = static_cast<std::byte>((i * 13 + 19) % 251);
    }
    return bytes;
}

#if defined(GLIFISTORE_NATIVE_OPEN_TRACE)
constexpr std::size_t kSlotBytes = 16'384;

/// Break a reserved tail byte without changing the owner or physical extent.
void corrupt_tail(const std::filesystem::path& path, std::size_t slot) {
    std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary);
    file.seekp(static_cast<std::streamoff>((slot + 1) * kSlotBytes - 1));
    file.put('\1');
    file.close();
    require(static_cast<bool>(file), "mutate a reserved byte in a private test fixture");
}

/// Print the actual native offsets and requested lengths for one open attempt.
void print_trace(std::string_view shape, const Trace& trace) {
    require(trace.read_count != 0 && trace.read_count <= trace.reads.size(), "bounded active trace");
    std::cout << shape << ',' << trace.stat_count << ',' << trace.read_count;
    for (std::size_t i = 0; i < trace.read_count; ++i) {
        std::cout << ',' << trace.reads[i].offset << ',' << trace.reads[i].count;
    }
    std::cout << '\n';
}

/// Admit, reject and cut the same exclusive open path under controlled pread
/// outcomes.
void trace_snapshot(const std::filesystem::path& path, std::span<const std::byte> payload) {
    for (const Cut cut : {Cut::none, Cut::end_of_file, Cut::io}) {
        start_trace(cut);
        auto opened = SnapshotFile::open(path);
        const auto trace = finish_trace();
        switch (cut) {
        case Cut::none: {
            const auto view = take(take(std::move(opened))->read());
            require(view.generation == 1 && std::ranges::equal(view.payload, payload),
                    "exact snapshot bytes");
            print_trace("snapshot", trace);
            break;
        }
        case Cut::end_of_file:
            require(!opened && opened.error().code == ErrorCode::corruption &&
                        opened.error().message == "truncated database file",
                    "short second slot rejects before owner adoption");
            print_trace("snapshot-eof", trace);
            break;
        case Cut::io:
            require(!opened && opened.error().code == ErrorCode::io &&
                        opened.error().message.starts_with("read database file:"),
                    "second-slot I/O failure preserves its native classification");
            print_trace("snapshot-io", trace);
            break;
        }
    }
    corrupt_tail(path, 0);
    start_trace(Cut::none);
    const auto degraded = SnapshotFile::open(path);
    const auto degraded_trace = finish_trace();
    require(degraded.has_value(), "valid second root admits a damaged first root");
    const auto view = take((*degraded)->read());
    require(view.generation == 1 && std::ranges::equal(view.payload, payload), "degraded snapshot bytes");
    print_trace("snapshot-degraded", degraded_trace);
}

/// Check both pager slots and its allocated record under complete and cut
/// reads.
void trace_pager(const std::filesystem::path& path, glifistore::storage::PageId id,
                 const std::vector<std::byte>& payload) {
    for (const Cut cut : {Cut::none, Cut::io}) {
        start_trace(cut);
        auto opened = PageFile::open(path, kPagerBytes, kPagerCapacity);
        const auto trace = finish_trace();
        if (cut == Cut::none) {
            const auto owner = take(std::move(opened));
            require(owner->page_count() == 1 && take(owner->read(id)) == payload, "exact pager bytes");
            print_trace("pager", trace);
        } else {
            require(!opened && opened.error().code == ErrorCode::io &&
                        opened.error().message.starts_with("read database file:"),
                    "pager discards a partially filled metadata buffer");
            print_trace("pager-io", trace);
        }
    }
    corrupt_tail(path, 1);
    start_trace(Cut::none);
    const auto owner = PageFile::open(path, kPagerBytes, kPagerCapacity);
    const auto trace = finish_trace();
    require(owner.has_value() && (*owner)->page_count() == 1 && take((*owner)->read(id)) == payload,
            "valid first pager slot admits a damaged peer");
    print_trace("pager-degraded", trace);
}
#else
/// Measure repeated checked opens while verifying each newly acquired owner
/// outside the interval.
template <std::invocable Open, typename Verify>
    requires std::invocable<Verify&, std::invoke_result_t<Open&>&>
void time_open(std::string_view shape, Open open, Verify verify) {
    std::array<std::int64_t, 61> samples{};
    for (auto& sample : samples) {
        const auto start = Clock::now();
        auto owner = open();
        const auto elapsed = Clock::now() - start;
        verify(owner);
        sample = std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
    }
    std::ranges::sort(samples);
    std::cout << shape << ',' << samples[samples.size() / 2] << '\n';
}
#endif

} // namespace

int main(int argc, char** argv) try {
    require(argc == 2, "expected a private fixture directory");
    const std::filesystem::path directory(argv[1]);
    const auto snapshot_path = directory / "snapshot.gsdb";
    const auto snapshot_payload = fixture(60'001);
    {
        const auto owner = take(SnapshotFile::open(snapshot_path));
        take(owner->commit(snapshot_payload, 1));
    }

    const auto pager_path = directory / "pager.dat";
    const auto pager_payload = fixture(kPagerBytes);
    const auto id = [&] {
        const auto pager = take(PageFile::open(pager_path, kPagerBytes, kPagerCapacity));
        const auto allocated = take(pager->allocate());
        take(pager->write(allocated, pager_payload));
        return allocated;
    }();

#if defined(GLIFISTORE_NATIVE_OPEN_TRACE)
    trace_snapshot(snapshot_path, snapshot_payload);
    trace_pager(pager_path, id, pager_payload);
#else
    time_open(
        "snapshot", [&] { return SnapshotFile::open(snapshot_path); },
        [&](auto& owner) {
            const auto view = take(take(std::move(owner))->read());
            require(view.generation == 1 && view.payload == snapshot_payload, "exact snapshot bytes");
        });
    time_open(
        "pager", [&] { return PageFile::open(pager_path, kPagerBytes, kPagerCapacity); },
        [&](auto& owner) {
            const auto pager = take(std::move(owner));
            require(pager->page_count() == 1 && take(pager->read(id)) == pager_payload, "exact pager bytes");
        });
#endif
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
