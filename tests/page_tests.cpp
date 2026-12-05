// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/storage/buffer_pool.hpp"
#include "glifistore/storage/page_file.hpp"
#include "scratch_directory.hpp"
#include "storage/index/leaf_page.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::storage::BufferPool;
using glifistore::storage::PageFile;
using glifistore::storage::PagePin;
using glifistore::storage::detail::erase_index_leaf;
using glifistore::storage::detail::IndexLeafBalance;
using glifistore::storage::detail::IndexLeafEntry;
using glifistore::storage::detail::IndexLeafView;
using glifistore::storage::detail::initialize_index_leaf;
using glifistore::storage::detail::insert_index_leaf;
using glifistore::storage::detail::insert_split_index_leaf;
using glifistore::storage::detail::max_index_key_bytes;
using glifistore::storage::detail::rebalance_index_leaves;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string{message});
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Converts an unexpected failure into a test diagnostic.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

/// Checks a recoverable error when its diagnostic cannot allocate.
template <typename Call> bool rejects_without_allocation(const Call& call, ErrorCode expected) {
    const glifistore::test::AllocationFailure exhausted;
    const auto result = call();
    return !result && result.error().code == expected && result.error().message.empty();
}

struct Scratch {
    glifistore::test::ScratchDirectory root;

    /// Builds a database path under the fixture’s private directory.
    std::filesystem::path path(std::string_view name) const {
        return root.path() / (std::string{name} + ".gsdb");
    }
};

/// Checks allocation and page contents reopen.
void pager_sizes_allocation_and_reopen(const Scratch& scratch) {
    for (const std::uint32_t page_bytes : {4096U, 8192U, 16384U, 32768U}) {
        const auto path = scratch.path("size-" + std::to_string(page_bytes));
        auto file = take(PageFile::open(path, page_bytes, 3));
        require(file->page_bytes() == page_bytes && file->page_count() == 0 && file->max_pages() == 3,
                "new pager reflects selected configuration");
        auto busy = PageFile::open(path, page_bytes, 3);
        require(!busy && busy.error().code == ErrorCode::busy, "pager holds exclusive file lock");
        const auto first = take(file->allocate());
        const auto second = take(file->allocate());
        const auto third = take(file->allocate());
        require(first == 1 && second == 2 && third == 3 && file->page_count() == 3, "bounded allocation map");
        auto full = file->allocate();
        require(!full && full.error().code == ErrorCode::limit, "allocation limit is enforced");
        auto data = take(file->read(second));
        require(data.size() == page_bytes &&
                    std::all_of(data.begin(), data.end(), [](std::byte byte) { return byte == std::byte{}; }),
                "new page is zeroed");
        data.front() = std::byte{0x35};
        data.back() = std::byte{0x79};
        success(file->write(second, data));
        success(file->sync());
        constexpr auto sentinel = std::byte{0xE1};
        std::vector<std::byte> borrowed(page_bytes + 1, sentinel);
        auto destination = std::span{borrowed}.first(page_bytes);
        const auto short_read = file->read_into(second, destination.first(page_bytes - 1));
        const auto long_read = file->read_into(second, borrowed);
        require(!short_read && short_read.error().code == ErrorCode::invalid_argument && !long_read &&
                    long_read.error().code == ErrorCode::invalid_argument,
                "borrowed read enforces exact page extent");
        require(std::ranges::all_of(borrowed, [](std::byte byte) { return byte == sentinel; }),
                "rejected extent does not touch destination");
        success(file->read_into(second, destination));
        require(std::ranges::equal(destination, data) && borrowed.back() == sentinel,
                "borrowed read returns exact page bytes within its span");
        success(file->deallocate(first));
        require(!file->read(first), "freed page is inaccessible");
        const auto freed = file->read_into(first, destination);
        require(!freed && freed.error().code == ErrorCode::invalid_argument &&
                    std::ranges::equal(destination, data),
                "rejected borrowed read of freed page preserves destination");
        require(take(file->allocate()) == first, "free page is reused");
        file.reset();
        file = take(PageFile::open(path, page_bytes, 3));
        require(file->page_count() == 3 && take(file->read(second)) == data,
                "allocation and page contents reopen");
        require(take(file->read(first)).front() == std::byte{}, "reused page has no stale payload");
        require(!file->read(0) && !file->read(4), "invalid page ids are rejected");
        require(!file->write(first, {}), "short page writes are rejected");
        file.reset();
        const auto mismatch = PageFile::open(path, page_bytes, 4);
        require(!mismatch && mismatch.error().code == ErrorCode::invalid_argument,
                "reopen cannot silently reinterpret allocation settings");
    }
    require(!PageFile::open(scratch.path("bad-size"), 1024, 1), "unsupported page size rejected");
    require(!PageFile::open(scratch.path("bad-limit"), 4096, 65537), "unbounded allocation map rejected");
}

/// Checks factory and allocation guards under sustained memory exhaustion.
void pager_admission_allocation_failure(const Scratch& scratch) {
    const auto path = scratch.path("pager-admission-exhaustion");
    require(rejects_without_allocation([&] { return PageFile::open(path, 1024, 1); },
                                       ErrorCode::invalid_argument) &&
                rejects_without_allocation([&] { return PageFile::open(path, 4096, 1); }, ErrorCode::limit) &&
                !std::filesystem::exists(path),
            "pager admission and factory exhaustion return checked errors before creating a file");

    auto file = take(PageFile::open(path, 4096, 1));
    const auto id = take(file->allocate());
    const std::vector<std::byte> bytes(4096, std::byte{0x6E});
    success(file->write(id, bytes));
    require(rejects_without_allocation([&] { return file->allocate(); }, ErrorCode::limit) &&
                rejects_without_allocation([&] { return file->deallocate(0); }, ErrorCode::invalid_argument),
            "capacity and page ID guards retain their outcomes under exhaustion");
    require(file->page_count() == 1 && take(file->read(id)) == bytes,
            "pager admission failures preserve the healthy map and stored contents");
}

/// Checks that the selected geometry bounds the retained record area on reopen.
void pager_file_geometry_bounds(const Scratch& scratch) {
    constexpr std::size_t data_offset = 32768;
    constexpr std::size_t header_bytes = 32;
    constexpr glifistore::storage::PageId max_pages = 2;
    for (const std::uint32_t page_bytes : {4096U, 32768U}) {
        const auto path = scratch.path("geometry-bound-" + std::to_string(page_bytes));
        const auto end = data_offset + max_pages * (header_bytes + page_bytes);
        auto file = take(PageFile::open(path, page_bytes, max_pages));
        require(take(file->allocate()) == 1, "allocate the retained page");
        const auto last = take(file->allocate());
        require(last == max_pages, "initialize the final record allowed by the geometry");
        const std::vector<std::byte> stale(page_bytes, std::byte{0x85});
        success(file->write(last, stale));
        success(file->sync());
        success(file->deallocate(last));
        file.reset();

        require(std::filesystem::file_size(path) == end, "deallocation retains the maximum physical extent");
        file = take(PageFile::open(path, page_bytes, max_pages));
        require(file->page_count() == 1 && !file->read(last),
                "reopen accepts a free record at the exact upper bound");
        file.reset();

        std::filesystem::resize_file(path, end - 1);
        file = take(PageFile::open(path, page_bytes, max_pages));
        require(file->page_count() == 1 && std::filesystem::file_size(path) == end - 1,
                "reopen does not change a partial free tail within the bounds");
        require(take(file->allocate()) == last &&
                    take(file->read(last)) == std::vector<std::byte>(page_bytes),
                "allocation reinitializes the partial free record before reuse");
        file.reset();

        std::filesystem::resize_file(path, end + 1);
        const auto mismatch = PageFile::open(path, page_bytes, max_pages + 1);
        require(!mismatch && mismatch.error().code == ErrorCode::invalid_argument,
                "caller settings must match before the selected file extent is checked");
        const auto oversized = PageFile::open(path, page_bytes, max_pages);
        require(!oversized && oversized.error().code == ErrorCode::corruption &&
                    oversized.error().message == "page file size exceeds configured page extent" &&
                    std::filesystem::file_size(path) == end + 1,
                "reject one byte beyond the configured record area without truncation");
    }
}

/// Checks allocation selects the first free bit from a dense prefix.
void pager_bitmap_selection_and_wire(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::uint32_t page_bytes = 4096;
    constexpr std::size_t metadata_bytes = 16384;
    constexpr std::size_t header_bytes = 32;
    constexpr storage::PageId limit = 17;
    constexpr std::size_t last_offset = 2 * metadata_bytes + (limit - 1) * (page_bytes + header_bytes);
    const auto path = scratch.path("partial-bitmap-byte");
    auto file = take(PageFile::open(path, page_bytes, limit));
    file.reset();
    file = take(PageFile::open(path, page_bytes, limit));
    require(file->page_count() == 0, "empty bitmap has no allocated extent");
    for (storage::PageId id = 1; id <= limit; ++id) {
        require(take(file->allocate()) == id, "allocation selects the first free bit from a dense prefix");
    }
    success(file->deallocate(9));
    success(file->deallocate(15));
    require(take(file->allocate()) == 9, "allocation finds the lowest of two holes in a bitmap byte");

    std::array<std::byte, page_bytes> payload{};
    payload.front() = std::byte{0x91};
    payload.back() = std::byte{0xfc};
    success(file->write(limit, payload));
    success(file->sync());
    file.reset();
    file = take(PageFile::open(path, page_bytes, limit));
    require(file->page_count() == limit - 1 && std::ranges::equal(take(file->read(limit)), payload),
            "a set bit in the last partial byte survives sparse reopen");
    file.reset();

    std::array<std::byte, metadata_bytes> root{};
    std::array<std::byte, header_bytes> header{};
    {
        std::ifstream stream{path, std::ios::binary};
        stream.read(reinterpret_cast<char*>(root.data()), static_cast<std::streamsize>(root.size()));
        stream.seekg(static_cast<std::streamoff>(last_offset));
        stream.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
        require(stream.good(), "read the native-written metadata and record header");
    }
    require(take(core::read_le<std::uint32_t>(root, 44)) == take(core::crc32c_zeroed(root, 44, 4)),
            "stored pager root checksum agrees with the portable reference");
    require(take(core::read_le<std::uint32_t>(header, 20)) == core::crc32c(payload) &&
                take(core::read_le<std::uint32_t>(header, 24)) == take(core::crc32c_zeroed(header, 24, 4)),
            "stored record header and payload checksums agree with the portable reference");

    auto noncanonical = root;
    noncanonical.back() = std::byte{1};
    success(core::write_le<std::uint32_t>(noncanonical, 44, take(core::crc32c_zeroed(noncanonical, 44, 4))));
    const auto write_roots = [&](const auto& bytes) {
        std::fstream stream{path, std::ios::binary | std::ios::in | std::ios::out};
        for (unsigned slot = 0; slot < 2; ++slot) {
            stream.write(reinterpret_cast<const char*>(bytes.data()),
                         static_cast<std::streamsize>(bytes.size()));
        }
        require(stream.good(), "write the focused pager metadata fixture");
    };
    write_roots(noncanonical);
    const auto bad_padding = PageFile::open(path, page_bytes, limit);
    require(!bad_padding && bad_padding.error().code == ErrorCode::corruption,
            "a correct checksum cannot admit nonzero pager padding");
    write_roots(root);

    std::filesystem::resize_file(path, last_offset + header_bytes + page_bytes - 1);
    const auto truncated = PageFile::open(path, page_bytes, limit);
    require(!truncated && truncated.error().code == ErrorCode::corruption &&
                truncated.error().message == "allocated page extent is truncated",
            "reopen checks the highest set bit across a partial byte and a hole");
}

/// Seeds fragmented allocation roots, reuses the lowest free pages and checks both durable roots.
void pager_fragmented_free_groups(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::uint32_t page_bytes = 4096;
    constexpr std::size_t metadata_bytes = 16384;
    constexpr std::size_t record_bytes = page_bytes + 32;
    constexpr storage::PageId limit = 65533;
    constexpr auto bitmap_bytes = static_cast<std::size_t>((limit + 7) / 8);
    constexpr std::array<storage::PageId, 7> holes{510, 512, 513, 32767, 32768, 32769, limit};
    const auto path = scratch.path("fragmented-free-groups");
    take(PageFile::open(path, page_bytes, limit)).reset();

    std::array<std::byte, metadata_bytes> expected{};
    {
        std::fstream stream{path, std::ios::binary | std::ios::in | std::ios::out};
        stream.read(reinterpret_cast<char*>(expected.data()), static_cast<std::streamsize>(expected.size()));
        auto bitmap = std::span(expected).subspan(64, bitmap_bytes);
        std::ranges::fill(bitmap, std::byte{0xff});
        bitmap.back() = std::byte{0x1f};
        for (const auto id : holes) {
            bitmap[(id - 1) / 8] &= ~static_cast<std::byte>(1U << ((id - 1) % 8));
        }
        success(core::write_le<std::uint64_t>(expected, 24, 1));
        success(core::write_le<std::uint64_t>(expected, 32, limit - holes.size()));
        success(core::write_le<std::uint32_t>(expected, 44, take(core::crc32c_zeroed(expected, 44, 4))));
        stream.seekp(0);
        for (unsigned slot = 0; slot < 2; ++slot) {
            stream.write(reinterpret_cast<const char*>(expected.data()),
                         static_cast<std::streamsize>(expected.size()));
        }
        // Only fresh allocations below are read. The fixture reserves the other extents sparsely.
        stream.seekp(static_cast<std::streamoff>(2 * metadata_bytes + limit * record_bytes - 1));
        stream.put(0);
        require(stream.good(), "write valid fragmented allocation superblocks and sparse extent");
    }

    const auto verify_allocation = [&](PageFile& file) {
        for (const auto id : holes) {
            require(take(file.allocate()) == id, "bitmap groups preserve the lowest valid free identifier");
            require(
                std::ranges::all_of(take(file.read(id)), [](std::byte byte) { return byte == std::byte{}; }),
                "each reused record is exactly zeroed");
        }
        const auto exhausted = file.allocate();
        require(!exhausted && exhausted.error().code == ErrorCode::limit && file.page_count() == limit,
                "padding bits in the last byte cannot be allocated");
    };
    auto file = take(PageFile::open(path, page_bytes, limit));
    verify_allocation(*file);
    for (auto hole = holes.rbegin(); hole != holes.rend(); ++hole) {
        success(file->deallocate(*hole));
    }
    // Test both incremental restoration and rebuilding the summary from a fragmented root.
    verify_allocation(*file);
    for (auto hole = holes.rbegin(); hole != holes.rend(); ++hole) {
        success(file->deallocate(*hole));
    }
    file.reset();
    file = take(PageFile::open(path, page_bytes, limit));
    verify_allocation(*file);
    file.reset();

    for (const auto id : holes) {
        expected[64 + (id - 1) / 8] |= static_cast<std::byte>(1U << ((id - 1) % 8));
    }
    success(core::write_le<std::uint64_t>(expected, 24, 1 + 5 * holes.size()));
    success(core::write_le<std::uint64_t>(expected, 32, limit));
    success(core::write_le<std::uint32_t>(expected, 44, take(core::crc32c_zeroed(expected, 44, 4))));
    std::ifstream stream{path, std::ios::binary};
    for (unsigned slot = 0; slot < 2; ++slot) {
        std::array<std::byte, metadata_bytes> actual{};
        stream.read(reinterpret_cast<char*>(actual.data()), static_cast<std::streamsize>(actual.size()));
        require(stream.good() && actual == expected, "both published allocation slots match canonical bytes");
    }
}

/// Checks that flush rejects active pins.
void pool_pins_eviction_flush_and_lifetime(const Scratch& scratch) {
    const auto path = scratch.path("buffer");
    auto file = take(PageFile::open(path, 4096, 4));
    const auto one = take(file->allocate());
    const auto two = take(file->allocate());
    const auto three = take(file->allocate());
    require(!BufferPool::create(file, 0), "zero capacity is rejected");
    require(!BufferPool::create(file, 16385), "frame payload memory is bounded");
    auto pool = take(BufferPool::create(file, 2));
    require(pool->capacity() == 2, "fixed frame count");
    {
        auto first = take(pool->pin(one));
        auto second = take(pool->pin(two));
        first.mutable_bytes()[0] = std::byte{0x11};
        second.mutable_bytes()[0] = std::byte{0x22};
        auto full = pool->pin(three);
        require(!full && full.error().code == ErrorCode::busy, "pinned frames cannot be evicted");
        auto flush = pool->flush();
        require(!flush && flush.error().code == ErrorCode::busy, "flush rejects active pins");
        require(!pool->invalidate(one), "pinned page cannot be invalidated");
        auto repeated = take(pool->pin(one));
        require(repeated.bytes()[0] == std::byte{0x11}, "duplicate pins refer to the same frame");
        auto moved = std::move(repeated);
        require(repeated.bytes().empty() && moved.bytes()[0] == std::byte{0x11},
                "moving transfers pin lifetime");
    }
    {
        auto newest = take(pool->pin(three));
        newest.mutable_bytes()[0] = std::byte{0x33};
    }
    // Page two was least recently pinned and must have been written during eviction.
    require(take(file->read(two))[0] == std::byte{0x22}, "LRU eviction writes the dirty least-recent frame");
    success(pool->flush());
    require(take(file->read(one))[0] == std::byte{0x11} && take(file->read(three))[0] == std::byte{0x33},
            "flush synchronizes all dirty cached pages");
    success(pool->invalidate(two));
    success(file->deallocate(two));
    require(!pool->pin(two), "invalidated deallocated page cannot be pinned");
    const auto recycled = take(file->allocate());
    {
        auto pin = take(pool->pin(recycled));
        require(pin.bytes()[0] == std::byte{}, "reallocated page loads fresh data");
    }
    success(pool->flush());
    std::optional<PagePin> retained{take(pool->pin(one))};
    file.reset();
    pool.reset();
    require(retained->bytes()[0] == std::byte{0x11}, "pin owns frame after pool destruction");
    auto locked = PageFile::open(path, 4096, 4);
    require(!locked && locked.error().code == ErrorCode::busy, "pin also retains backing file lifetime");
    retained.reset();
    file = take(PageFile::open(path, 4096, 4));
    require(take(file->read(three))[0] == std::byte{0x33}, "flushed buffered data survives reopen");
}

/// Checks cache ownership transfers, vacant admission and the final pinned lock.
void pool_handle_moves_and_copies(const Scratch& scratch) {
    const auto path = scratch.path("pool-handle-move");
    const auto replaced_path = scratch.path("pool-handle-replaced");
    constexpr auto marker = std::byte{0x41};
    std::optional<PagePin> retained;
    const auto require_closed = [](BufferPool& pool) {
        require(pool.capacity() == 0, "vacant pool capacity is zero");
        const auto pinned = pool.pin(0);
        const auto flushed = pool.flush();
        const auto invalidated = pool.invalidate(0);
        require(!pinned && pinned.error().code == ErrorCode::closed && !flushed &&
                    flushed.error().code == ErrorCode::closed && !invalidated &&
                    invalidated.error().code == ErrorCode::closed,
                "vacant admission precedes ordinary pool operation guards");
    };

    {
        auto file = take(PageFile::open(path, 4096, 2));
        const auto page = take(file->allocate());
        auto original = take(BufferPool::create(file, 2));
        {
            auto pin = take(original->pin(page));
            pin.mutable_bytes().front() = marker;
        }
        success(original->flush());
        auto copied = *original;
        retained.emplace(take(copied.pin(page)));

        auto moved = std::move(*original);
        require_closed(*original);
        auto vacant_copy = *original;
        require_closed(vacant_copy);
        require(copied.capacity() == 2 && moved.capacity() == 2,
                "moving one handle preserves its existing shared owners");
        const auto busy = moved.flush();
        require(!busy && busy.error().code == ErrorCode::busy, "existing pins govern the moved pool");

        auto replaced_file = take(PageFile::open(replaced_path, 4096, 1));
        auto replacement = take(BufferPool::create(replaced_file, 1));
        replaced_file.reset();
        *replacement = std::move(moved);
        require_closed(moved);
        replaced_file = take(PageFile::open(replaced_path, 4096, 1));
        require(replaced_file->max_pages() == 1, "move assignment releases the replaced pool's file");
        auto& self = *replacement;
        *replacement = std::move(self);
        require(replacement->capacity() == 2 && take(replacement->pin(page)).bytes().front() == marker,
                "self move preserves the cache and its resident data");

        *original = copied;
        require(original->capacity() == 2 && take(original->pin(page)).bytes().front() == marker,
                "copy assignment restores a vacant handle");
    }

    require(retained->bytes().front() == marker, "the last pin preserves data after all pool handles close");
    const auto locked = PageFile::open(path, 4096, 2);
    require(!locked && locked.error().code == ErrorCode::busy, "the last pin retains the file lock");
    retained.reset();
    const auto reopened = take(PageFile::open(path, 4096, 2));
    require(take(reopened->read(1)).front() == marker, "the file lock is released with the last pin");
}

/// Checks rejected replacement did not write the dirty victim.
void rejected_miss_preserves_dirty_victim(const Scratch& scratch) {
    const auto path = scratch.path("staged-replacement");
    auto file = take(PageFile::open(path, 4096, 2));
    const auto one = take(file->allocate());
    auto pool = take(BufferPool::create(file, 1));
    const std::vector<std::byte> zero(file->page_bytes());
    auto expected_first = zero;
    auto expected_second = zero;
    expected_first.front() = std::byte{0x31};
    expected_first.back() = std::byte{0x32};
    {
        auto pin = take(pool->pin(one));
        std::ranges::copy(expected_first, pin.mutable_bytes().begin());
    }
    auto missing = pool->pin(2);
    require(!missing && missing.error().code == ErrorCode::invalid_argument,
            "rejected an unallocated replacement");
    require(take(file->read(one)) == zero, "rejected replacement did not write the dirty victim");
    {
        const auto pin = take(pool->pin(one));
        require(std::ranges::equal(pin.bytes(), expected_first),
                "dirty cached bytes survived the failed miss");
    }
    const auto two = take(file->allocate());
    require(two == 2, "allocate the previously rejected page");
    for (unsigned ordinal = 1; ordinal <= 12; ++ordinal) {
        const bool first = ordinal % 2 == 0;
        auto& expected = first ? expected_first : expected_second;
        auto pin = take(pool->pin(first ? one : two));
        require(std::ranges::equal(pin.bytes(), expected),
                "staged replacement loads the exact selected page");
        std::ranges::fill(expected, static_cast<std::byte>(ordinal));
        expected.back() = static_cast<std::byte>(ordinal + 12);
        std::ranges::copy(expected, pin.mutable_bytes().begin());
    }
    success(pool->flush());
    pool.reset();
    file.reset();
    file = take(PageFile::open(path, 4096, 2));
    require(take(file->read(one)) == expected_first && take(file->read(two)) == expected_second,
            "both repeatedly staged pages survive flush and reopen");
}

/// Checks pool admission and staging outcomes under sustained allocation exhaustion.
void pool_diagnostic_allocation_failure(const Scratch& scratch) {
    auto file = take(PageFile::open(scratch.path("pool-diagnostic-exhaustion"), 4096, 2));
    const auto first = take(file->allocate());
    const auto second = take(file->allocate());
    require(rejects_without_allocation([&] { return BufferPool::create(file, 0); },
                                       ErrorCode::invalid_argument) &&
                rejects_without_allocation([&] { return BufferPool::create(file, 1); }, ErrorCode::limit),
            "pool construction preserves rejection and resource exhaustion outcomes");
    auto pool = take(BufferPool::create(file, 1));
    require(rejects_without_allocation([&] { return pool->pin(0); }, ErrorCode::invalid_argument),
            "pool keeps its page ID rejection when diagnostic storage is exhausted");
    constexpr auto marker = std::byte{0x71};
    {
        auto pin = take(pool->pin(first));
        pin.mutable_bytes().front() = marker;
        require(rejects_without_allocation([&] { return pool->pin(second); }, ErrorCode::busy) &&
                    rejects_without_allocation([&] { return pool->flush(); }, ErrorCode::busy) &&
                    rejects_without_allocation([&] { return pool->invalidate(first); }, ErrorCode::busy) &&
                    pin.bytes().front() == marker,
                "busy admission preserves the pinned dirty bytes under exhaustion");
    }
    require(rejects_without_allocation([&] { return pool->pin(second); }, ErrorCode::limit),
            "failed staging allocation returns limit despite sustained exhaustion");
    require(take(file->read(first)).front() == std::byte{} &&
                take(pool->pin(first)).bytes().front() == marker,
            "failed staging allocation preserves both the disk and dirty resident");
    BufferPool moved = std::move(*pool);
    require(rejects_without_allocation([&] { return pool->pin(first); }, ErrorCode::closed) &&
                rejects_without_allocation([&] { return pool->flush(); }, ErrorCode::closed) &&
                rejects_without_allocation([&] { return pool->invalidate(first); }, ErrorCode::closed),
            "a vacant pool preserves its closed error under exhaustion");
    success(moved.flush());
    require(take(file->read(first)).front() == marker, "the preserved dirty page can still be flushed");
}

/// Checks staging failure did not write the unrelated dirty page.
void corrupt_staged_read_preserves_disk_victim(const Scratch& scratch) {
    const auto path = scratch.path("corrupt-staged-read");
    auto file = take(PageFile::open(path, 4096, 2));
    const auto one = take(file->allocate());
    const auto two = take(file->allocate());
    const std::vector<std::byte> zero(file->page_bytes());
    file.reset();
    {
        std::fstream stream{path, std::ios::binary | std::ios::in | std::ios::out};
        stream.seekp(32768 + (32 + 4096) + 32);
        stream.put('x');
        require(stream.good(), "damage the second page payload");
    }
    file = take(PageFile::open(path, 4096, 2));
    auto pool = take(BufferPool::create(file, 1));
    {
        auto pin = take(pool->pin(one));
        pin.mutable_bytes().front() = std::byte{0x79};
    }
    auto damaged = pool->pin(two);
    require(!damaged && damaged.error().code == ErrorCode::corruption, "staging detects corrupted payload");
    auto poisoned = pool->pin(one);
    require(!poisoned && poisoned.error().code == ErrorCode::indeterminate,
            "a failed staged checksum poisons the pool even on cached hits");
    const auto propagated = [&] {
        const glifistore::test::AllocationFailure one_diagnostic{1};
        return pool->pin(one);
    }();
    require(!propagated && propagated.error().code == ErrorCode::indeterminate &&
                propagated.error().message == poisoned.error().message,
            "the allocated poison diagnostic propagates without another allocation");
    require(rejects_without_allocation([&] { return pool->pin(one); }, ErrorCode::indeterminate) &&
                rejects_without_allocation([&] { return pool->flush(); }, ErrorCode::indeterminate) &&
                rejects_without_allocation([&] { return pool->invalidate(one); }, ErrorCode::indeterminate),
            "the poisoned pool preserves indeterminate under sustained exhaustion");
    pool.reset();
    file.reset();
    file = take(PageFile::open(path, 4096, 2));
    require(take(file->read(one)) == zero, "staging failure did not write the unrelated dirty page");
}

/// Damages a page header and checks that the initial error and subsequent poison preserve caller bytes.
void corrupt_header_preserves_borrowed_buffer(const Scratch& scratch) {
    const auto path = scratch.path("corrupt-header");
    auto file = take(PageFile::open(path, 4096, 1));
    const auto id = take(file->allocate());
    file.reset();
    {
        std::fstream stream{path, std::ios::binary | std::ios::in | std::ios::out};
        stream.seekp(32768);
        stream.put('x');
        require(stream.good(), "damage the test page header");
    }
    file = take(PageFile::open(path, 4096, 1));
    constexpr auto sentinel = std::byte{0x42};
    std::vector<std::byte> destination(file->page_bytes(), sentinel);
    const auto damaged = file->read_into(id, destination);
    require(!damaged && damaged.error().code == ErrorCode::corruption, "borrowed read validates the header");
    const auto poisoned = file->read_into(id, destination);
    require(!poisoned && poisoned.error().code == ErrorCode::indeterminate,
            "borrowed read observes pager poison");
    require(std::ranges::all_of(destination, [](std::byte byte) { return byte == sentinel; }),
            "invalid header and poisoned rejection leave caller bytes untouched");
}

/// Confirms transfer failure poisons either read mode when its diagnostic cannot allocate.
void truncated_page_diagnostic_failure(const Scratch& scratch) {
    using glifistore::test::AllocationFailure;

    constexpr std::uint32_t page_bytes = 4096;
    constexpr std::size_t record_start = 32768;
    constexpr std::size_t header_bytes = 32;
    constexpr std::size_t prefix_bytes = 13;
    constexpr auto marker = std::byte{0x42};

    const auto reported_poison = [](const auto& result) {
        return !result && result.error().code == ErrorCode::indeterminate && result.error().message.empty();
    };
    for (const bool owned : {false, true}) {
        for (const bool in_header : {false, true}) {
            const auto path = scratch.path(std::string("pager-failed-") + (owned ? "owned-" : "borrowed-") +
                                           (in_header ? "header" : "payload"));
            auto file = take(PageFile::open(path, page_bytes, 1));
            const auto id = take(file->allocate());
            std::filesystem::resize_file(path, record_start + (in_header ? 0 : header_bytes) + prefix_bytes);
            std::array<std::byte, page_bytes> destination;
            destination.fill(marker);
            const bool poisoned = [&] {
                const AllocationFailure exhausted{owned && !in_header ? std::size_t{1} : std::size_t{0}};
                const auto first = owned ? reported_poison(file->read(id))
                                         : reported_poison(file->read_into(id, destination));
                const auto next = file->read_into(0, destination);
                return first && reported_poison(next);
            }();
            require(poisoned, "a partial record read poisons both modes despite diagnostic exhaustion");
            const auto copied = !owned && !in_header ? prefix_bytes : 0;
            const auto output = std::span{destination};
            require(
                std::ranges::all_of(output.first(copied), [](auto byte) { return byte == std::byte{}; }) &&
                    std::ranges::all_of(output.subspan(copied), [](auto byte) { return byte == marker; }),
                "only the borrowed payload transfer can expose its partial prefix");
            file.reset();
            const auto reopened = PageFile::open(path, page_bytes, 1);
            require(!reopened && reopened.error().code == ErrorCode::corruption,
                    "reopen still checks the allocated record extent");
        }
    }

    const auto healthy_path = scratch.path("pager-read-payload-exhaustion");
    const auto healthy = take(PageFile::open(healthy_path, page_bytes, 1));
    const auto healthy_id = take(healthy->allocate());
    const auto rejected = [&] {
        const AllocationFailure exhausted;
        return healthy->read(healthy_id);
    }();
    require(!rejected && rejected.error().code == ErrorCode::limit && rejected.error().message.empty(),
            "a private payload allocation failure reports limit");
    require(take(healthy->read(healthy_id)) == std::vector<std::byte>(page_bytes),
            "a private allocation failure leaves the pager healthy");
}

/// Checks corrupt page poisons the pager.
void corrupt_page_and_metadata_fail_closed(const Scratch& scratch) {
    const auto path = scratch.path("corrupt-page");
    auto file = take(PageFile::open(path, 4096, 2));
    const auto id = take(file->allocate());
    file.reset();
    {
        std::fstream stream{path, std::ios::binary | std::ios::in | std::ios::out};
        stream.seekp(32768 + 32);
        stream.put('x');
        require(stream.good(), "write corrupted test payload");
    }
    file = take(PageFile::open(path, 4096, 2));
    const auto bad = file->read(id);
    require(!bad && bad.error().code == ErrorCode::corruption, "page checksum detects payload damage");
    const auto poisoned = file->allocate();
    require(!poisoned && poisoned.error().code == ErrorCode::indeterminate, "corrupt page poisons the pager");
    file.reset();
    file = take(PageFile::open(path, 4096, 2));
    auto pool = take(BufferPool::create(file, 1));
    const auto failed_pin = pool->pin(id);
    require(!failed_pin && failed_pin.error().code == ErrorCode::corruption,
            "buffer pool propagates corrupt pages");
    const auto failed_flush = pool->flush();
    require(!failed_flush && failed_flush.error().code == ErrorCode::indeterminate,
            "failed I/O poisons the pool");
    pool.reset();
    file.reset();
    {
        std::fstream stream{path, std::ios::binary | std::ios::in | std::ios::out};
        stream.seekp(10000);
        stream.put('x');
        stream.seekp(16384 + 10000);
        stream.put('x');
        require(stream.good(), "write corrupted allocation metadata");
    }
    const auto no_root = PageFile::open(path, 4096, 2);
    require(!no_root && no_root.error().code == ErrorCode::corruption,
            "both invalid metadata roots reject open");
}

/// Checks that slotted leaf has the exact canonical little-endian bytes.
void index_leaf_golden_and_corruption() {
    std::vector<std::byte> page(4096);
    constexpr auto next = UINT64_C(0x0807060504030201);
    constexpr auto first_record = UINT64_C(0x0102030405060708);
    const std::array first_key{std::byte{1}, std::byte{0x80}};
    const std::array prefix{std::byte{1}};
    const std::array last_key{std::byte{0xff}};
    success(initialize_index_leaf(page, next));
    success(insert_index_leaf(page, {last_key, 1}));
    success(insert_index_leaf(page, {first_key, first_record}));
    std::vector<std::byte> golden(page.size());
    const std::array header{0x47, 0x53, 0x4c, 0x31, 2, 0, 0xe9, 0x0f, 1,    2,
                            3,    4,    5,    6,    7, 8, 0xe9, 0x0f, 0xf5, 0x0f};
    const std::array cells{2, 0, 8, 7, 6, 5, 4, 3, 2, 1, 1, 0x80, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0xff};
    for (std::size_t index = 0; index < header.size(); ++index) {
        golden[index] = static_cast<std::byte>(header[index]);
    }
    for (std::size_t index = 0; index < cells.size(); ++index) {
        golden[golden.size() - cells.size() + index] = static_cast<std::byte>(cells[index]);
    }
    require(page == golden, "slotted leaf has the exact canonical little-endian bytes");
    {
        const auto view = take(IndexLeafView::open(page));
        require(view.next_page() == next && view.size() == 2 && view.used_bytes() == 27 &&
                    view.find(first_key) == first_record && view.find(last_key) == 1 &&
                    view.lower_bound(prefix) == 0 && !view.find(prefix),
                "checked view handles unsigned order, proper prefix and record bytes");
    }

    const auto require_rejection = [&](std::size_t offset, std::byte invalid) {
        auto corrupt = golden;
        corrupt[offset] = invalid;
        const auto view = IndexLeafView::open(corrupt);
        require(!view && view.error().code == ErrorCode::corruption, "reject a malformed leaf");
        const auto prior = corrupt;
        const auto insert = insert_index_leaf(corrupt, {prefix, 1});
        const auto erase = erase_index_leaf(corrupt, first_key);
        require(!insert && !erase && corrupt == prior, "rejected mutations keep malformed page bytes");
    };
    require_rejection(0, std::byte{0});
    require_rejection(5, std::byte{0xff});
    require_rejection(7, std::byte{0xff});
    require_rejection(16, std::byte{0xf5});
    require_rejection(18, std::byte{0xe9});
    require_rejection(20, std::byte{1});
    require_rejection(page.size() - cells.size(), std::byte{0});
    require_rejection(page.size() - cells.size() + 1, std::byte{0xff});
    require_rejection(page.size() - 9, std::byte{0});
    require_rejection(page.size() - 1, std::byte{0});
    const auto truncated = IndexLeafView::open(std::span{page}.first(page.size() - 1));
    require(!truncated && truncated.error().code == ErrorCode::invalid_argument,
            "reject unsupported truncated geometry");
}

/// Checks ordered mutations maintain count and sibling link.
void index_leaf_ordered_mutations() {
    using Key = std::array<std::byte, 2>;
    for (const std::size_t size : {4096U, 8192U, 16384U, 32768U}) {
        std::vector<std::byte> page(size);
        success(initialize_index_leaf(page, 42));
        const auto empty = page;
        std::map<Key, std::uint64_t> reference;
        for (std::size_t step = 0; step < 300; ++step) {
            const auto code = (step * 73) % 97;
            const Key key{static_cast<std::byte>(code * 37 % 256), static_cast<std::byte>(code)};
            if (step % 5 < 3) {
                const auto [unused, added] = reference.emplace(key, code + 1);
                const auto before = page;
                const auto inserted = insert_index_leaf(page, {key, code + 1});
                require(added ? inserted.has_value()
                              : !inserted && inserted.error().code == ErrorCode::constraint && page == before,
                        "insert and duplicate rejection match the ordered reference");
            } else {
                const auto before = page;
                const auto expected = reference.erase(key) != 0;
                require(take(erase_index_leaf(page, key)) == expected && (expected || page == before),
                        "erase and absent-key no-op match the ordered reference");
            }
            const auto checked = take(IndexLeafView::open(page));
            require(checked.size() == reference.size() && checked.next_page() == 42,
                    "ordered mutations maintain count and sibling link");
            std::size_t index = 0;
            for (const auto& [key_value, record] : reference) {
                const auto actual = checked[index++];
                require(std::ranges::equal(actual.key, key_value) && actual.record_id == record &&
                            checked.find(key_value) == record,
                        "ordered page equality and binary search match the reference");
            }
        }
        for (const auto& [key, record] : reference) {
            require(take(erase_index_leaf(page, key)), "erase every remaining key");
        }
        require(page == empty, "erasing all keys reconstructs exact empty encoding");
    }
}

/// Constructs a maximum-width key with a distinct byte for exact node checks.
std::vector<std::byte> full_width_index_key(std::size_t page_bytes, unsigned first) {
    auto key = std::vector<std::byte>(max_index_key_bytes(page_bytes), std::byte{0x9c});
    key.front() = static_cast<std::byte>(first);
    return key;
}

/// Checks that an empty leaf cannot split one entry across nonempty outputs.
void index_leaf_split_redistribute_merge() {
    std::vector<std::byte> left(4096);
    std::vector<std::byte> right(left.size(), std::byte{0x75});
    constexpr glifistore::storage::PageId right_id = 2;
    constexpr glifistore::storage::PageId last_id = 3;
    success(initialize_index_leaf(left, last_id));
    const auto empty = left;
    const auto untouched = right;
    const auto middle = full_width_index_key(left.size(), 37);
    const auto no_split = insert_split_index_leaf(left, right, right_id, {middle, 37});
    require(!no_split && no_split.error().code == ErrorCode::limit && left == empty && right == untouched,
            "an empty leaf cannot split one entry across nonempty outputs");
    for (const unsigned key : {64U, 48U, 32U, 16U}) {
        success(insert_index_leaf(left, {full_width_index_key(left.size(), key), key}));
    }
    const auto full = left;
    require(take(IndexLeafView::open(left)).used_bytes() == left.size() - 16,
            "four shared maximum key widths exactly fill a page");
    const auto no_space = insert_index_leaf(left, {middle, 37});
    const auto oversized = insert_index_leaf(left, {std::vector<std::byte>(middle.size() + 1), 1});
    const auto overlap = insert_split_index_leaf(left, left, right_id, {middle, 37});
    const auto duplicate =
        insert_split_index_leaf(left, right, right_id, {full_width_index_key(left.size(), 32), 9});
    require(!no_space && no_space.error().code == ErrorCode::limit && !oversized &&
                oversized.error().code == ErrorCode::limit && !overlap &&
                overlap.error().code == ErrorCode::invalid_argument && !duplicate &&
                duplicate.error().code == ErrorCode::constraint && left == full && right == untouched,
            "full, overlong, aliased and duplicate admission preserve both destinations");

    success(insert_split_index_leaf(left, right, right_id, {middle, 37}));
    {
        const auto first = take(IndexLeafView::open(left));
        const auto second = take(IndexLeafView::open(right));
        require(first.size() == 2 && second.size() == 3 && first.next_page() == right_id &&
                    second.next_page() == last_id && second[0].record_id == 37,
                "split picks the first equal-balance cut and links both sorted pages");
    }

    for (const unsigned key : {8U, 24U}) {
        success(insert_index_leaf(left, {full_width_index_key(left.size(), key), key}));
    }
    const auto left_before = left;
    const auto right_before = right;
    const auto not_adjacent = rebalance_index_leaves(left, right, last_id);
    require(!not_adjacent && not_adjacent.error().code == ErrorCode::invalid_argument &&
                left == left_before && right == right_before,
            "rebalance rejects an invalid successor identity without changing the pair");
    require(take(rebalance_index_leaves(left, right, right_id)) == IndexLeafBalance::redistributed,
            "combined entries larger than a page require redistribution");
    {
        const auto first = take(IndexLeafView::open(left));
        const auto second = take(IndexLeafView::open(right));
        require(first.size() == 3 && second.size() == 4 && first.next_page() == right_id &&
                    second.next_page() == last_id && second[0].record_id == 32 &&
                    second.find(full_width_index_key(left.size(), 32)) == 32,
                "redistribution moves the separator with its record and preserves links");
    }

    require(take(erase_index_leaf(left, full_width_index_key(left.size(), 8))) &&
                take(erase_index_leaf(left, full_width_index_key(left.size(), 16))) &&
                take(erase_index_leaf(right, full_width_index_key(right.size(), 64))),
            "erase entries across both leaves");
    require(take(rebalance_index_leaves(left, right, right_id)) == IndexLeafBalance::merged,
            "combined exact-capacity leaves merge");
    const auto merged = take(IndexLeafView::open(left));
    const auto retired = take(IndexLeafView::open(right));
    require(merged.next_page() == last_id && merged.size() == 4 && retired.size() == 0 &&
                retired.next_page() == 0 && merged[0].record_id == 24 && merged[1].record_id == 32 &&
                merged[2].record_id == 37 && merged[3].record_id == 48,
            "merge preserves sorted records, bypasses its sibling and empties the retired frame");
}

/// Checks split balances variable bytes instead of balancing only slot counts.
void index_leaf_split_balances_bytes() {
    for (const std::size_t size : {4096U, 8192U, 16384U, 32768U}) {
        std::vector<std::byte> left(size);
        std::vector<std::byte> right(size);
        success(initialize_index_leaf(left));
        for (const unsigned key : {0x10U, 0x20U, 0x60U}) {
            success(insert_index_leaf(left, {full_width_index_key(size, key), key}));
        }
        for (const auto key : {std::byte{0x30}, std::byte{0x50}}) {
            const std::array bytes{key};
            success(insert_index_leaf(left, {bytes, std::to_integer<unsigned>(key)}));
        }
        const std::array key{std::byte{0x40}};
        success(insert_split_index_leaf(left, right, 2, {key, 0x40}));
        const auto first = take(IndexLeafView::open(left));
        const auto second = take(IndexLeafView::open(right));
        const auto quarter = (size - 16) / 4;
        require(first.used_bytes() == 2 * quarter && second.used_bytes() == quarter + 39 &&
                    first.size() == 2 && second.size() == 4 && second[0].record_id == 0x30 &&
                    second.find(key) == 0x40,
                "split balances variable bytes instead of balancing only slot counts");
    }
}

/// Checks that pin-owned checked leaves preserve split entries and successor across explicit pager reopen.
void index_leaves_reopen_through_pager(const Scratch& scratch) {
    const auto path = scratch.root.path() / "index-leaves.pages";
    constexpr std::uint32_t size = 4096;
    auto file = take(PageFile::open(path, size, 2));
    const auto left = take(file->allocate());
    const auto right = take(file->allocate());
    auto pool = take(BufferPool::create(file, 2));
    {
        auto first = take(pool->pin(left));
        auto second = take(pool->pin(right));
        auto left_bytes = first.mutable_bytes();
        const auto right_bytes = second.mutable_bytes();
        success(initialize_index_leaf(left_bytes));
        for (const unsigned key : {5U, 10U, 15U, 20U}) {
            success(insert_index_leaf(left_bytes, {full_width_index_key(size, key), key}));
        }
        success(
            insert_split_index_leaf(left_bytes, right_bytes, right, {full_width_index_key(size, 25), 25}));
    }
    success(pool->flush());
    pool.reset();
    file.reset();
    file = take(PageFile::open(path, size, 2));
    pool = take(BufferPool::create(file, 2));
    const auto first_pin = take(pool->pin(left));
    const auto first = take(IndexLeafView::open(first_pin.bytes()));
    const auto second_pin = take(pool->pin(first.next_page()));
    const auto second = take(IndexLeafView::open(second_pin.bytes()));
    require(first.next_page() == right && second.next_page() == 0 &&
                first.find(full_width_index_key(size, 5)) == 5 &&
                first.find(full_width_index_key(size, 10)) == 10 &&
                second.find(full_width_index_key(size, 15)) == 15 &&
                second.find(full_width_index_key(size, 20)) == 20 &&
                second.find(full_width_index_key(size, 25)) == 25 && first.size() + second.size() == 5,
            "pin-owned checked leaves preserve split entries and successor across explicit pager reopen");
}

} // namespace

/// Runs page-file, buffer-pool and record-boundary witnesses.
int main() {
    try {
        const Scratch scratch;
        pager_sizes_allocation_and_reopen(scratch);
        pager_admission_allocation_failure(scratch);
        pager_file_geometry_bounds(scratch);
        pager_bitmap_selection_and_wire(scratch);
        pager_fragmented_free_groups(scratch);
        pool_pins_eviction_flush_and_lifetime(scratch);
        pool_handle_moves_and_copies(scratch);
        rejected_miss_preserves_dirty_victim(scratch);
        pool_diagnostic_allocation_failure(scratch);
        corrupt_staged_read_preserves_disk_victim(scratch);
        corrupt_header_preserves_borrowed_buffer(scratch);
        truncated_page_diagnostic_failure(scratch);
        corrupt_page_and_metadata_fail_closed(scratch);
        index_leaf_golden_and_corruption();
        index_leaf_ordered_mutations();
        index_leaf_split_redistribute_merge();
        index_leaf_split_balances_bytes();
        index_leaves_reopen_through_pager(scratch);
        std::cout << "page and buffer tests passed\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "page and buffer tests failed: " << exception.what() << '\n';
        return 1;
    }
}
