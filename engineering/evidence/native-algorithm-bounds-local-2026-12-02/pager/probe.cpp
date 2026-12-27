#include "storage/pager/page_file.cpp"

#include <atomic>
#include <chrono>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::storage::encode;
using glifistore::storage::kDataOffset;
using glifistore::storage::kMetadataBytes;
using glifistore::storage::kRecordHeaderBytes;
using glifistore::storage::Metadata;
using glifistore::storage::PageFile;
using glifistore::storage::PageId;
using glifistore::vfs::detail::NativeFile;
using Clock = std::chrono::steady_clock;

struct Shape {
    std::uint64_t pages;
    PageId first_hole;
    bool fragmented;
};

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(Result<T> result) {
    require(result.has_value(), result ? "" : result.error().message);
    return std::move(*result);
}

void success(Result<void> result) {
    require(result.has_value(), result ? "" : result.error().message);
}

Shape shape_for(std::string_view name) {
    if (name == "tiny") {
        return {3, 1, false};
    }
    if (name == "early") {
        return {65533, 1, false};
    }
    if (name == "late") {
        return {65533, 65520, false};
    }
    if (name == "fragmented") {
        return {65533, 32764, true};
    }
    if (name == "full") {
        return {65533, 0, false};
    }
    throw std::runtime_error("unknown shape");
}

void free_page(Metadata& metadata, PageId id) {
    metadata.bitmap[(id - 1) / 8] &= ~static_cast<std::byte>(1U << ((id - 1) % 8));
    --metadata.allocated;
}

Metadata fixture(Shape shape, unsigned variant) {
    Metadata metadata;
    metadata.page_bytes = 4096;
    metadata.max_pages = shape.pages;
    metadata.generation = 1;
    metadata.allocated = shape.pages;
    metadata.bitmap.assign((shape.pages + 7) / 8, std::byte{0xff});
    if (shape.pages % 8 != 0) {
        metadata.bitmap.back() = static_cast<std::byte>((1U << (shape.pages % 8)) - 1U);
    }
    if (shape.first_hole != 0) {
        const auto first = shape.first_hole + variant % 3;
        free_page(metadata, first);
        if (shape.fragmented) {
            for (PageId id = 32769; id < shape.pages; id += 53) {
                free_page(metadata, id);
            }
        }
    }
#ifdef GLIFISTORE_PAGER_SUMMARY
    metadata.initialize_free_groups();
#endif
    return metadata;
}

std::uint64_t checksum_of_slot(const std::array<std::byte, kMetadataBytes>& bytes) {
    return take(glifistore::core::read_le<std::uint32_t>(bytes, 44));
}

void print_sample(std::string_view mode, std::string_view shape, std::size_t count, Clock::time_point begin,
                  Clock::time_point end, std::uint64_t digest) {
    const auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count();
    std::cout << mode << ',' << shape << ',' << count << ',' << nanos << ',' << digest << '\n';
}

void kernel(std::string_view mode, std::string_view name, Shape shape) {
    require(shape.first_hole != 0, "selection probe requires at least one free page");
    std::vector<Metadata> fixtures;
    constexpr unsigned cases = 24;
    for (unsigned index = 0; index < cases; ++index) {
        fixtures.push_back(fixture(shape, index));
        require(fixtures.back().first_free() == shape.first_hole + index % 3, "lowest-page oracle");
    }
    std::uint64_t digest = 0;
    if (mode == "select") {
        constexpr std::size_t count = 60000;
        const auto begin = Clock::now();
        for (std::size_t index = 0; index < count; ++index) {
            std::atomic_signal_fence(std::memory_order_seq_cst);
            digest += fixtures[index % cases].first_free();
        }
        const auto end = Clock::now();
        require(digest == count * (shape.first_hole + 1), "selection digest agrees with exact oracle");
        print_sample(mode, name, count, begin, end, digest);
        return;
    }
    constexpr std::size_t count = 6000;
    const auto begin = Clock::now();
    for (std::size_t index = 0; index < count; ++index) {
        std::atomic_signal_fence(std::memory_order_seq_cst);
        const auto& metadata = fixtures[index % cases];
        const auto id = metadata.first_free();
#ifdef GLIFISTORE_PAGER_SUMMARY
        const auto next = metadata.prepare(id, true);
        const auto bytes = encode(metadata, &next);
#else
        auto next = metadata;
        next.set(id, true);
        ++next.allocated;
        ++next.generation;
        const auto bytes = encode(next);
#endif
        digest += id + checksum_of_slot(bytes);
    }
    print_sample(mode, name, count, begin, Clock::now(), digest);
}

void write_fixture(const std::filesystem::path& path, const Metadata& metadata) {
    NativeFile file;
    require(take(file.open(path)), "create private sparse fixture");
    const auto bytes = encode(metadata);
    success(file.write(0, bytes));
    success(file.write(kMetadataBytes, bytes));
    success(file.resize(kDataOffset + (metadata.page_bytes + kRecordHeaderBytes) * metadata.max_pages));
    success(file.sync());
}

void public_path(std::string_view name, Shape shape, const std::filesystem::path& path) {
    auto metadata = fixture(shape, 0);
    write_fixture(path, metadata);
    auto pager = take(PageFile::open(path, metadata.page_bytes, metadata.max_pages));
    std::uint64_t digest = 0;
    if (shape.first_hole == 0) {
        constexpr std::size_t count = 1200;
        const auto begin = Clock::now();
        for (std::size_t index = 0; index < count; ++index) {
            const auto outcome = pager->allocate();
            require(!outcome && outcome.error().code == ErrorCode::limit &&
                        outcome.error().message == "page allocation limit or generation exhausted",
                    "matching full diagnostic");
            digest += static_cast<unsigned>(outcome.error().code);
        }
        print_sample("public", name, count, begin, Clock::now(), digest);
        return;
    }
    constexpr std::size_t count = 16;
    const auto begin = Clock::now();
    for (std::size_t index = 0; index < count; ++index) {
        const auto id = take(pager->allocate());
        require(id == shape.first_hole, "public allocation chooses the lowest hole");
        digest += id;
        success(pager->deallocate(id));
    }
    const auto end = Clock::now();
    const auto id = take(pager->allocate());
    require(std::ranges::all_of(take(pager->read(id)), [](std::byte value) { return value == std::byte{}; }),
            "exact zero record");
    success(pager->deallocate(id));
    pager.reset();
    NativeFile file;
    require(!take(file.open(path)), "open the existing fixture for exact comparison");
    std::array<std::byte, kMetadataBytes> actual{};
    metadata.generation += 2 * (count + 1);
    const auto expected = encode(metadata);
    for (unsigned slot = 0; slot < 2; ++slot) {
        success(file.read(slot * kMetadataBytes, actual));
        require(actual == expected, "native writes preserve exact canonical bytes in both slots");
    }
    print_sample("public", name, count, begin, end, digest + checksum_of_slot(actual));
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 3 || argc == 4, "usage: probe MODE SHAPE [scratch file]");
    const std::string_view mode = argv[1];
    const std::string_view name = argv[2];
    const auto shape = shape_for(name);
    if (mode == "public") {
        require(argc == 4, "public bench needs a nonexistent scratch path");
        public_path(name, shape, argv[3]);
    } else {
        require(argc == 3 && (mode == "select" || mode == "prepare"), "invalid kernel probe");
        kernel(mode, name, shape);
    }
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
