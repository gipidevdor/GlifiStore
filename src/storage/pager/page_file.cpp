// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/page_file.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/snapshot_checksum.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <limits>
#include <new>
#include <optional>
#include <string_view>
#include <utility>

namespace glifistore::storage {
namespace {

constexpr std::size_t kMetadataBytes = 16384;
constexpr std::uint64_t kDataOffset = 2 * kMetadataBytes;
constexpr std::size_t kRecordHeaderBytes = 32;
constexpr std::uint64_t kMaxPages = 65536;

Error failure(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

void store(std::span<std::byte> bytes, std::size_t offset, std::uint64_t value, std::size_t width = 8) {
    for (std::size_t index = 0; index != width; ++index) {
        bytes[offset + index] = static_cast<std::byte>((value >> (index * 8)) & 255U);
    }
}

std::uint64_t load(std::span<const std::byte> bytes, std::size_t offset, std::size_t width = 8) {
    std::uint64_t value = 0;
    for (std::size_t index = 0; index != width; ++index) {
        value |= std::uint64_t{std::to_integer<std::uint8_t>(bytes[offset + index])} << (index * 8);
    }
    return value;
}

void magic(std::span<std::byte> bytes, std::string_view text) {
    for (std::size_t index = 0; index != text.size(); ++index) {
        bytes[index] = static_cast<std::byte>(text[index]);
    }
}

bool has_magic(std::span<const std::byte> bytes, std::string_view text) {
    for (std::size_t index = 0; index != text.size(); ++index) {
        if (bytes[index] != static_cast<std::byte>(text[index])) {
            return false;
        }
    }
    return true;
}

bool valid_checksum(std::span<const std::byte> bytes, std::size_t offset) {
    const auto stored = core::read_le<std::uint32_t>(bytes, offset);
    const auto actual = detail::storage_crc32c_zeroed(bytes, offset, sizeof(std::uint32_t));
    return stored && actual && *stored == *actual;
}

bool valid_page_bytes(std::uint32_t bytes) {
    return bytes == 4096 || bytes == 8192 || bytes == 16384 || bytes == 32768;
}

struct Metadata {
    std::uint32_t page_bytes = 0;
    std::uint64_t max_pages = 0;
    std::uint64_t generation = 0;
    std::uint64_t allocated = 0;
    std::vector<std::byte> bitmap;

    bool contains(PageId id) const {
        return id != 0 && id <= max_pages &&
               (std::to_integer<unsigned>(bitmap[static_cast<std::size_t>((id - 1) / 8)]) &
                (1U << ((id - 1) % 8))) != 0;
    }

    void set(PageId id, bool allocated_value) {
        auto& byte = bitmap[static_cast<std::size_t>((id - 1) / 8)];
        const auto mask = static_cast<std::byte>(1U << ((id - 1) % 8));
        byte = allocated_value ? byte | mask : byte & ~mask;
    }

    [[nodiscard]] PageId first_free() const noexcept {
        const auto byte =
            std::ranges::find_if(bitmap, [](std::byte value) { return value != std::byte{255}; });
        // The allocation guard admits only bitmaps with at least one valid free id.
        assert(byte != bitmap.end());
        const auto byte_index = static_cast<std::size_t>(byte - bitmap.begin());
        const auto bit = static_cast<unsigned>(std::countr_zero(std::to_integer<std::uint8_t>(~*byte)));
        return byte_index * 8 + bit + 1;
    }

    [[nodiscard]] PageId last_allocated() const noexcept {
        for (std::size_t remaining = bitmap.size(); remaining != 0; --remaining) {
            const auto byte = std::to_integer<std::uint8_t>(bitmap[remaining - 1]);
            if (byte != 0) {
                const auto bits = static_cast<unsigned>(std::bit_width(byte));
                return (remaining - 1) * 8 + bits;
            }
        }
        return 0;
    }
};

std::array<std::byte, kMetadataBytes> encode(const Metadata& metadata) {
    std::array<std::byte, kMetadataBytes> bytes{};
    magic(bytes, "GLIFP001");
    store(bytes, 8, 1, 4);
    store(bytes, 12, kMetadataBytes, 4);
    store(bytes, 16, metadata.page_bytes, 4);
    store(bytes, 20, metadata.max_pages, 4);
    store(bytes, 24, metadata.generation);
    store(bytes, 32, metadata.allocated);
    store(bytes, 40, metadata.bitmap.size(), 4);
    std::copy(metadata.bitmap.begin(), metadata.bitmap.end(), bytes.begin() + 64);
    store(bytes, 44, detail::storage_crc32c(bytes), 4);
    return bytes;
}

std::optional<Metadata> decode(std::span<const std::byte> bytes) {
    if (!has_magic(bytes, "GLIFP001") || load(bytes, 8, 4) != 1 || load(bytes, 12, 4) != kMetadataBytes ||
        !valid_checksum(bytes, 44) || load(bytes, 48) != 0 || load(bytes, 56) != 0) {
        return {};
    }
    const auto page_bytes = static_cast<std::uint32_t>(load(bytes, 16, 4));
    const auto max_pages = load(bytes, 20, 4);
    const auto bitmap_bytes = load(bytes, 40, 4);
    if (!valid_page_bytes(page_bytes) || max_pages == 0 || max_pages > kMaxPages ||
        bitmap_bytes != (max_pages + 7) / 8 ||
        !detail::padding_is_zero(bytes.subspan(64 + static_cast<std::size_t>(bitmap_bytes)))) {
        return {};
    }
    Metadata metadata{page_bytes, max_pages, load(bytes, 24), load(bytes, 32), {}};
    metadata.bitmap.assign(bytes.begin() + 64,
                           bytes.begin() + static_cast<std::ptrdiff_t>(64 + bitmap_bytes));
    std::uint64_t allocated = 0;
    for (const auto byte : metadata.bitmap) {
        allocated += static_cast<unsigned>(std::popcount(std::to_integer<std::uint8_t>(byte)));
    }
    if (allocated != metadata.allocated || metadata.allocated > max_pages ||
        (metadata.generation == 0 && metadata.allocated != 0)) {
        return {};
    }
    if (max_pages % 8 != 0 && (std::to_integer<unsigned>(metadata.bitmap.back()) >> (max_pages % 8)) != 0) {
        return {};
    }
    return metadata;
}

std::uint64_t record_offset(const Metadata& metadata, PageId id) {
    // Both operands are admitted by the validated 65536-page / 32 KiB limits.
    return kDataOffset + (id - 1) * (metadata.page_bytes + kRecordHeaderBytes);
}

} // namespace

struct PageFile::Impl {
    vfs::detail::NativeFile file;
    Metadata metadata;
    bool poisoned = false;

    [[nodiscard]] Result<void> available() const {
        if (poisoned) {
            return std::unexpected(
                failure(ErrorCode::indeterminate, "page file requires reopen after I/O failure"));
        }
        return {};
    }

    [[nodiscard]] Result<void> validate(PageId id) const {
        if (auto healthy = available(); !healthy) {
            return healthy;
        }
        if (!metadata.contains(id)) {
            return std::unexpected(failure(ErrorCode::invalid_argument, "page id is not allocated"));
        }
        return {};
    }

    [[nodiscard]] Result<void> poison(const Error& reason) {
        poisoned = true;
        return std::unexpected(
            failure(ErrorCode::indeterminate, "page I/O outcome requires reopen: " + reason.message));
    }

    [[nodiscard]] Result<void> publish(Metadata next) {
        const auto bytes = encode(next);
        const auto first = next.generation % 2;
        for (const auto slot : {first, std::uint64_t{1} - first}) {
            if (auto written = file.write(slot * kMetadataBytes, bytes); !written) {
                return poison(written.error());
            }
            if (auto synced = file.sync(); !synced) {
                return poison(synced.error());
            }
        }
        metadata = std::move(next);
        return {};
    }

    [[nodiscard]] Result<std::uint32_t> read_record_header(PageId id) {
        std::array<std::byte, kRecordHeaderBytes> header{};
        if (auto read = file.read(record_offset(metadata, id), header); !read) {
            poisoned = true;
            return std::unexpected(std::move(read.error()));
        }
        if (!has_magic(header, "GLIFD001") || load(header, 8) != id ||
            load(header, 16, 4) != metadata.page_bytes || load(header, 28, 4) != 0 ||
            !valid_checksum(header, 24)) {
            poisoned = true;
            return std::unexpected(failure(ErrorCode::corruption, "invalid allocated page header"));
        }
        return static_cast<std::uint32_t>(load(header, 20, 4));
    }

    [[nodiscard]] Result<void> read_record_payload(PageId id, std::span<std::byte> destination,
                                                   std::uint32_t expected_crc) {
        if (auto read = file.read(record_offset(metadata, id) + kRecordHeaderBytes, destination); !read) {
            poisoned = true;
            return read;
        }
        if (detail::storage_crc32c(destination) != expected_crc) {
            poisoned = true;
            return std::unexpected(failure(ErrorCode::corruption, "page payload checksum mismatch"));
        }
        return {};
    }

    [[nodiscard]] Result<void> write_record(PageId id, std::span<const std::byte> payload) {
        std::array<std::byte, kRecordHeaderBytes> header{};
        magic(header, "GLIFD001");
        store(header, 8, id);
        store(header, 16, payload.size(), 4);
        store(header, 20, detail::storage_crc32c(payload), 4);
        store(header, 24, detail::storage_crc32c(header), 4);
        const auto offset = record_offset(metadata, id);
        if (auto written = file.write(offset, header); !written) {
            return poison(written.error());
        }
        if (auto written = file.write(offset + kRecordHeaderBytes, payload); !written) {
            return poison(written.error());
        }
        return {};
    }
};

PageFile::PageFile(ConstructionToken, std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

PageFile::~PageFile() = default;

[[nodiscard]] Result<std::shared_ptr<PageFile>>
PageFile::open(const std::filesystem::path& path, std::uint32_t page_bytes, std::uint64_t max_pages) {
    if (path.empty() || !valid_page_bytes(page_bytes) || max_pages == 0 || max_pages > kMaxPages) {
        return std::unexpected(
            failure(ErrorCode::invalid_argument, "invalid page file path, page size or page limit"));
    }
    try {
        auto impl = std::make_unique<Impl>();
        auto created = impl->file.open(path);
        if (!created) {
            return std::unexpected(created.error());
        }
        if (auto locked = impl->file.lock(); !locked) {
            return std::unexpected(locked.error());
        }
        if (*created) {
            impl->metadata.page_bytes = page_bytes;
            impl->metadata.max_pages = max_pages;
            impl->metadata.bitmap.resize(static_cast<std::size_t>((max_pages + 7) / 8));
            const auto bytes = encode(impl->metadata);
            for (std::uint64_t slot = 0; slot != 2; ++slot) {
                if (auto written = impl->file.write(slot * kMetadataBytes, bytes); !written) {
                    return std::unexpected(written.error());
                }
            }
            if (auto synced = impl->file.sync(); !synced) {
                return std::unexpected(synced.error());
            }
        } else {
            auto size = impl->file.size();
            if (!size) {
                return std::unexpected(size.error());
            }
            if (*size < kDataOffset || *size > kDataOffset + kMaxPages * (32768 + kRecordHeaderBytes)) {
                return std::unexpected(
                    failure(ErrorCode::corruption, "page file size is outside its format bounds"));
            }
            std::array<std::byte, kMetadataBytes> first{};
            std::array<std::byte, kMetadataBytes> second{};
            if (auto read = impl->file.read(0, first); !read) {
                return std::unexpected(read.error());
            }
            if (auto read = impl->file.read(kMetadataBytes, second); !read) {
                return std::unexpected(read.error());
            }
            auto left = decode(first);
            auto right = decode(second);
            if (!left && !right) {
                return std::unexpected(failure(ErrorCode::corruption, "no valid page allocation superblock"));
            }
            if (left && right &&
                (left->page_bytes != right->page_bytes || left->max_pages != right->max_pages ||
                 (left->generation == right->generation && first != second))) {
                return std::unexpected(
                    failure(ErrorCode::corruption, "page allocation superblocks disagree"));
            }
            impl->metadata = left && (!right || left->generation >= right->generation) ? std::move(*left)
                                                                                       : std::move(*right);
            if (impl->metadata.page_bytes != page_bytes || impl->metadata.max_pages != max_pages) {
                return std::unexpected(
                    failure(ErrorCode::invalid_argument, "requested page settings differ from file"));
            }
            if (const auto id = impl->metadata.last_allocated(); id != 0) {
                const auto end = record_offset(impl->metadata, id) + kRecordHeaderBytes + page_bytes;
                if (end > *size) {
                    return std::unexpected(
                        failure(ErrorCode::corruption, "allocated page extent is truncated"));
                }
            }
        }
        if (auto synced = vfs::detail::sync_parent(path); !synced) {
            return std::unexpected(synced.error());
        }
        return std::make_shared<PageFile>(ConstructionToken{}, std::move(impl));
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(ErrorCode::limit, "insufficient memory to open page file"));
    }
}

[[nodiscard]] Result<PageId> PageFile::allocate() {
    if (auto healthy = impl_->available(); !healthy) {
        return std::unexpected(healthy.error());
    }
    if (impl_->metadata.allocated == impl_->metadata.max_pages ||
        impl_->metadata.generation == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(failure(ErrorCode::limit, "page allocation limit or generation exhausted"));
    }
    try {
        const auto id = impl_->metadata.first_free();
        auto next = impl_->metadata;
        next.set(id, true);
        ++next.allocated;
        ++next.generation;
        std::vector<std::byte> zero(impl_->metadata.page_bytes);
        if (auto written = impl_->write_record(id, zero); !written) {
            return std::unexpected(written.error());
        }
        if (auto synced = impl_->file.sync(); !synced) {
            const auto poisoned = impl_->poison(synced.error());
            return std::unexpected(poisoned.error());
        }
        if (auto published = impl_->publish(std::move(next)); !published) {
            return std::unexpected(published.error());
        }
        return id;
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit,
                                       "insufficient memory to allocate page"));
    }
}

[[nodiscard]] Result<void> PageFile::deallocate(PageId id) {
    if (auto valid = impl_->validate(id); !valid) {
        return valid;
    }
    if (impl_->metadata.generation == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(failure(ErrorCode::limit, "page allocation generation exhausted"));
    }
    try {
        auto next = impl_->metadata;
        next.set(id, false);
        --next.allocated;
        ++next.generation;
        return impl_->publish(std::move(next));
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit,
                                       "insufficient memory to update allocation map"));
    }
}

[[nodiscard]] Result<std::vector<std::byte>> PageFile::read(PageId id) {
    if (auto valid = impl_->validate(id); !valid) {
        return std::unexpected(valid.error());
    }
    try {
        auto expected_crc = impl_->read_record_header(id);
        if (!expected_crc) {
            return std::unexpected(std::move(expected_crc.error()));
        }
        std::vector<std::byte> payload(impl_->metadata.page_bytes);
        if (auto read = impl_->read_record_payload(id, payload, *expected_crc); !read) {
            return std::unexpected(std::move(read.error()));
        }
        return payload;
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(ErrorCode::limit, "insufficient memory to read page"));
    }
}

[[nodiscard]] Result<void> PageFile::read_into(PageId id, std::span<std::byte> destination) {
    try {
        if (auto valid = impl_->validate(id); !valid) {
            return valid;
        }
        if (destination.size() != impl_->metadata.page_bytes) {
            return std::unexpected(
                failure(ErrorCode::invalid_argument, "page read must have exactly page_bytes bytes"));
        }
        auto expected_crc = impl_->read_record_header(id);
        if (!expected_crc) {
            return std::unexpected(std::move(expected_crc.error()));
        }
        return impl_->read_record_payload(id, destination, *expected_crc);
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit,
                                       "insufficient memory to report page read outcome"));
    }
}

[[nodiscard]] Result<void> PageFile::write(PageId id, std::span<const std::byte> payload) {
    if (auto valid = impl_->validate(id); !valid) {
        return valid;
    }
    if (payload.size() != impl_->metadata.page_bytes) {
        return std::unexpected(
            failure(ErrorCode::invalid_argument, "page write must have exactly page_bytes bytes"));
    }
    return impl_->write_record(id, payload);
}

[[nodiscard]] Result<void> PageFile::sync() {
    if (auto healthy = impl_->available(); !healthy) {
        return healthy;
    }
    if (auto synced = impl_->file.sync(); !synced) {
        return impl_->poison(synced.error());
    }
    return {};
}

std::uint32_t PageFile::page_bytes() const noexcept {
    return impl_->metadata.page_bytes;
}

std::uint64_t PageFile::page_count() const noexcept {
    return impl_->metadata.allocated;
}

std::uint64_t PageFile::max_pages() const noexcept {
    return impl_->metadata.max_pages;
}

} // namespace glifistore::storage
