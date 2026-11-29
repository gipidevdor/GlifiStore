#include "glifistore/storage/buffer_pool.hpp"
#include "glifistore/storage/page_file.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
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

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string{message});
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

struct Scratch {
    std::filesystem::path directory;

    Scratch() {
        std::filesystem::path root;
        if (const char* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY")) {
            root = configured;
        } else if (const char* home = std::getenv("HOME")) {
            root = std::filesystem::path{home} / ".cache" / "glifistore-tests";
        } else if (const char* local = std::getenv("LOCALAPPDATA")) {
            root = std::filesystem::path{local} / "GlifiStore" / "tests";
        } else {
            throw std::runtime_error("set GLIFISTORE_TEST_DIRECTORY to a scratch directory");
        }
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        directory = root / ("pages-" + std::to_string(stamp));
        require(std::filesystem::create_directories(directory), "create unique page test directory");
    }

    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }

    std::filesystem::path path(std::string_view name) const {
        return directory / (std::string{name} + ".gsdb");
    }
};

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
        success(file->deallocate(first));
        require(!file->read(first), "freed page is inaccessible");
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

} // namespace

int main() {
    try {
        const Scratch scratch;
        pager_sizes_allocation_and_reopen(scratch);
        pool_pins_eviction_flush_and_lifetime(scratch);
        corrupt_page_and_metadata_fail_closed(scratch);
        std::cout << "page and buffer tests passed\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "page and buffer tests failed: " << exception.what() << '\n';
        return 1;
    }
}
