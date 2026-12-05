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
#include <concepts>
#include <limits>
#include <new>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

namespace glifistore::storage {
namespace {

constexpr std::size_t kMetadataBytes = 16384;
constexpr std::uint64_t kDataOffset = 2 * kMetadataBytes;
constexpr std::size_t kRecordHeaderBytes = 32;
constexpr std::uint64_t kMaxPages = 65536;
constexpr std::uint32_t kMaxPageBytes = 32768;
constexpr std::size_t kBitmapGroupBytes = 64;
constexpr std::size_t kGroupsPerWord = std::numeric_limits<std::uint64_t>::digits;
constexpr std::size_t kMaxBitmapBytes = (kMaxPages + 7) / 8;
constexpr std::size_t kBitmapBytesPerWord = kBitmapGroupBytes * kGroupsPerWord;
constexpr std::size_t kGroupWords = (kMaxBitmapBytes + kBitmapBytesPerWord - 1) / kBitmapBytesPerWord;
static_assert(kGroupWords == 2);
static_assert(kMaxPages <= (std::numeric_limits<std::int64_t>::max() - kDataOffset) /
                               (kRecordHeaderBytes + kMaxPageBytes));

/// Bound the extent through a checked record ordinal, including zero for an empty record area.
constexpr std::uint64_t page_file_extent(std::uint32_t page_bytes, std::uint64_t records) noexcept {
    return kDataOffset + records * (std::uint64_t{page_bytes} + kRecordHeaderBytes);
}

/// Transfer the diagnostic text into the pager result.
Error failure(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

/// Write a bounded little-endian field one byte at a time.
void store(std::span<std::byte> bytes, std::size_t offset, std::uint64_t value, std::size_t width = 8) {
    for (std::size_t index = 0; index != width; ++index) {
        bytes[offset + index] = static_cast<std::byte>((value >> (index * 8)) & 255U);
    }
}

/// Assemble a bounded little-endian field without an unaligned typed load.
std::uint64_t load(std::span<const std::byte> bytes, std::size_t offset, std::size_t width = 8) {
    std::uint64_t value = 0;
    for (std::size_t index = 0; index != width; ++index) {
        value |= std::uint64_t{std::to_integer<std::uint8_t>(bytes[offset + index])} << (index * 8);
    }
    return value;
}

/// Write the exact format signature before encoding its fixed fields.
void magic(std::span<std::byte> bytes, std::string_view text) {
    for (std::size_t index = 0; index != text.size(); ++index) {
        bytes[index] = static_cast<std::byte>(text[index]);
    }
}

/// Check the expected signature bytewise before interpreting the record.
bool has_magic(std::span<const std::byte> bytes, std::string_view text) {
    for (std::size_t index = 0; index != text.size(); ++index) {
        if (bytes[index] != static_cast<std::byte>(text[index])) {
            return false;
        }
    }
    return true;
}

/// Verify the CRC with its encoded checksum field treated as zero.
bool valid_checksum(std::span<const std::byte> bytes, std::size_t offset) {
    const auto stored = core::read_le<std::uint32_t>(bytes, offset);
    const auto actual = detail::storage_crc32c_zeroed(bytes, offset, sizeof(std::uint32_t));
    return stored && actual && *stored == *actual;
}

/// Admit only one of the four supported physical page payload sizes.
bool valid_page_bytes(std::uint32_t bytes) {
    return bytes == 4096 || bytes == 8192 || bytes == 16384 || bytes == kMaxPageBytes;
}

struct AllocationChange {
    std::size_t byte;
    std::byte value;
    std::uint64_t generation;
    std::uint64_t allocated;
};

struct Metadata {
    std::uint32_t page_bytes = 0;
    std::uint64_t max_pages = 0;
    std::uint64_t generation = 0;
    std::uint64_t allocated = 0;
    std::vector<std::byte> bitmap;
    std::array<std::uint64_t, kGroupWords> free_groups{};

    /// Check the page range before probing its allocation bit.
    bool contains(PageId id) const {
        return id != 0 && id <= max_pages &&
               (std::to_integer<unsigned>(bitmap[static_cast<std::size_t>((id - 1) / 8)]) &
                (1U << ((id - 1) % 8))) != 0;
    }

    /// Compute the next bitmap byte and generation without mutating the current map.
    [[nodiscard]] AllocationChange prepare(PageId id, bool allocated_value) const noexcept {
        const auto index = static_cast<std::size_t>((id - 1) / 8);
        const auto mask = static_cast<std::byte>(1U << ((id - 1) % 8));
        const auto value = allocated_value ? bitmap[index] | mask : bitmap[index] & ~mask;
        return {index, value, generation + 1, allocated_value ? allocated + 1 : allocated - 1};
    }

    /// Scan one bitmap group and mask out non-addressable bits at the file limit.
    [[nodiscard]] PageId first_free_in_group(std::size_t group) const noexcept {
        const auto start = group * kBitmapGroupBytes;
        const auto bytes =
            std::span(bitmap).subspan(start, std::min(kBitmapGroupBytes, bitmap.size() - start));
        const auto byte =
            std::ranges::find_if(bytes, [](std::byte value) { return value != std::byte{255}; });
        if (byte == bytes.end()) {
            return 0;
        }
        const auto byte_index = start + static_cast<std::size_t>(byte - bytes.begin());
        const auto bit = static_cast<unsigned>(std::countr_zero(std::to_integer<std::uint8_t>(~*byte)));
        const auto id = byte_index * 8 + bit + 1;
        // A nonfull final byte may contain only padding bits after its allocated pages.
        return id <= max_pages ? id : 0;
    }

    /// Set or clear the free-space summary bit for the changed group.
    void set_group(std::size_t group, bool any_free) noexcept {
        auto& word = free_groups[group / kGroupsPerWord];
        const auto mask = std::uint64_t{1} << (group % kGroupsPerWord);
        word = any_free ? word | mask : word & ~mask;
    }

    /// Build the free-space summary from the admitted allocation bitmap.
    void initialize_free_groups() noexcept {
        const auto groups = (bitmap.size() + kBitmapGroupBytes - 1) / kBitmapGroupBytes;
        for (std::size_t group = 0; group < groups; ++group) {
            set_group(group, first_free_in_group(group) != 0);
        }
    }

    /// Adopt the new allocation state and refresh its affected summary group.
    void adopt(const AllocationChange& change) noexcept {
        generation = change.generation;
        allocated = change.allocated;
        bitmap[change.byte] = change.value;
        const auto group = change.byte / kBitmapGroupBytes;
        const auto valid_bits = std::min<std::uint64_t>(8, max_pages - change.byte * 8);
        const auto full_byte = (1U << valid_bits) - 1U;
        set_group(group,
                  std::to_integer<unsigned>(change.value) != full_byte || first_free_in_group(group) != 0);
    }

    /// Use the lowest populated summary bit to locate the first free page.
    [[nodiscard]] PageId first_free() const noexcept {
        const auto word = free_groups[0] != 0 ? 0U : 1U;
        assert(free_groups[word] != 0);
        const auto bit = static_cast<unsigned>(std::countr_zero(free_groups[word]));
        return first_free_in_group(word * kGroupsPerWord + bit);
    }

    /// Scan the bitmap backward and locate the highest set allocation bit.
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

/// Encode the bitmap and optional single-byte successor with its checksum.
std::array<std::byte, kMetadataBytes> encode(const Metadata& metadata,
                                             const AllocationChange* change = nullptr) {
    std::array<std::byte, kMetadataBytes> bytes{};
    magic(bytes, "GLIFP001");
    store(bytes, 8, 1, 4);
    store(bytes, 12, kMetadataBytes, 4);
    store(bytes, 16, metadata.page_bytes, 4);
    store(bytes, 20, metadata.max_pages, 4);
    store(bytes, 24, change ? change->generation : metadata.generation);
    store(bytes, 32, change ? change->allocated : metadata.allocated);
    store(bytes, 40, metadata.bitmap.size(), 4);
    std::copy(metadata.bitmap.begin(), metadata.bitmap.end(), bytes.begin() + 64);
    if (change) {
        bytes[64 + change->byte] = change->value;
    }
    store(bytes, 44, detail::storage_crc32c(bytes), 4);
    return bytes;
}

/// Validate header geometry, allocation count, padding and checksum before adopting metadata.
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

/// Map a checked page ID to its record header's physical offset.
std::uint64_t record_offset(const Metadata& metadata, PageId id) {
    return page_file_extent(metadata.page_bytes, id - 1);
}

/// Prepare the record header before entering the mutating I/O sequence.
std::array<std::byte, kRecordHeaderBytes> encode_record_header(PageId id,
                                                               std::span<const std::byte> payload) {
    std::array<std::byte, kRecordHeaderBytes> header{};
    magic(header, "GLIFD001");
    store(header, 8, id);
    store(header, 16, payload.size(), 4);
    store(header, 20, detail::storage_crc32c(payload), 4);
    store(header, 24, detail::storage_crc32c(header), 4);
    return header;
}

} // namespace

struct PageFile::Impl {
    vfs::detail::NativeFile file;
    Metadata metadata;
    bool poisoned = false;

    /// Reject access until a poisoned pager is closed and reopened.
    [[nodiscard]] Result<void> available() const {
        if (poisoned) {
            try {
                return std::unexpected(
                    failure(ErrorCode::indeterminate, "page file requires reopen after I/O failure"));
            } catch (const std::bad_alloc&) {
                return std::unexpected(Error{ErrorCode::indeterminate, {}});
            }
        }
        return {};
    }

    /// Check pager health and the requested page's current allocation.
    [[nodiscard]] Result<void> validate(PageId id) const {
        if (auto healthy = available(); !healthy) {
            return healthy;
        }
        if (!metadata.contains(id)) {
            return std::unexpected(failure(ErrorCode::invalid_argument, "page id is not allocated"));
        }
        return {};
    }

    /// Arm the failure state across all admitted I/O and clear it only after success.
    template <typename Mutation>
        requires std::same_as<std::invoke_result_t<const Mutation&>, Result<void>>
    [[nodiscard]] Result<void> mutate(const Mutation& mutation) {
        assert(!poisoned);
        poisoned = true;
        try {
            if (auto changed = mutation(); !changed) {
                return std::unexpected(
                    failure(ErrorCode::indeterminate,
                            "page I/O outcome requires reopen: " + changed.error().message));
            }
        } catch (const std::bad_alloc&) {
            return std::unexpected(Error{ErrorCode::indeterminate, {}});
        }
        poisoned = false;
        return {};
    }

    /// Synchronize both metadata slots before adopting the allocation change in memory.
    [[nodiscard]] Result<void> publish(const AllocationChange& next,
                                       std::span<const std::byte, kMetadataBytes> bytes) {
        const auto first = next.generation % 2;
        for (const auto slot : {first, std::uint64_t{1} - first}) {
            if (auto written = file.write(slot * kMetadataBytes, bytes); !written) {
                return written;
            }
            if (auto synced = file.sync(); !synced) {
                return synced;
            }
        }
        metadata.adopt(next);
        return {};
    }

    /// Poison on a failed transfer even if the native diagnostic could not allocate.
    [[nodiscard]] Result<void> read_record_bytes(std::uint64_t offset, std::span<std::byte> destination) try {
        auto read = file.read(offset, destination);
        if (!read) {
            poisoned = true;
        }
        return read;
    } catch (const std::bad_alloc&) {

        poisoned = true;
        return std::unexpected(Error{ErrorCode::indeterminate, {}});
    }

    /// Verify the allocated record's identity and header CRC before exposing its payload checksum.
    [[nodiscard]] Result<std::uint32_t> read_record_header(PageId id) {
        std::array<std::byte, kRecordHeaderBytes> header{};
        if (auto read = read_record_bytes(record_offset(metadata, id), header); !read) {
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

    /// Read exactly one admitted payload and poison the pager on I/O or CRC failure.
    [[nodiscard]] Result<void> read_record_payload(PageId id, std::span<std::byte> destination,
                                                   std::uint32_t expected_crc) {
        if (auto read = read_record_bytes(record_offset(metadata, id) + kRecordHeaderBytes, destination);
            !read) {
            return read;
        }
        if (detail::storage_crc32c(destination) != expected_crc) {
            poisoned = true;
            return std::unexpected(failure(ErrorCode::corruption, "page payload checksum mismatch"));
        }
        return {};
    }

    /// Write the checksummed record header first, followed by its exact payload.
    [[nodiscard]] Result<void> write_record(PageId id, std::span<const std::byte, kRecordHeaderBytes> header,
                                            std::span<const std::byte> payload) {
        const auto offset = record_offset(metadata, id);
        if (auto written = file.write(offset, header); !written) {
            return written;
        }
        return file.write(offset + kRecordHeaderBytes, payload);
    }
};

/// Retain the native pager state created by the checked factory.
PageFile::PageFile(ConstructionToken, std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

PageFile::~PageFile() = default;

/// Lock the native file, initialize or select metadata, and check its physical extent.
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
            impl->metadata.initialize_free_groups();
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
            if (*size < kDataOffset || *size > page_file_extent(kMaxPageBytes, kMaxPages)) {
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
            if (*size > page_file_extent(page_bytes, max_pages)) {
                return std::unexpected(
                    failure(ErrorCode::corruption, "page file size exceeds configured page extent"));
            }
            if (*size < page_file_extent(page_bytes, impl->metadata.last_allocated())) {
                return std::unexpected(failure(ErrorCode::corruption, "allocated page extent is truncated"));
            }
            impl->metadata.initialize_free_groups();
        }
        if (auto synced = vfs::detail::sync_parent(path); !synced) {
            return std::unexpected(synced.error());
        }
        return std::make_shared<PageFile>(ConstructionToken{}, std::move(impl));
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(ErrorCode::limit, "insufficient memory to open page file"));
    }
}

/// Initialize and synchronize the lowest free page before publishing its allocation bit.
[[nodiscard]] Result<PageId> PageFile::allocate() {
    if (auto healthy = impl_->available(); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    if (impl_->metadata.allocated == impl_->metadata.max_pages ||
        impl_->metadata.generation == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(failure(ErrorCode::limit, "page allocation limit or generation exhausted"));
    }
    try {
        const auto id = impl_->metadata.first_free();
        const auto next = impl_->metadata.prepare(id, true);
        const auto bytes = encode(impl_->metadata, &next);
        static constexpr std::array<std::byte, kMaxPageBytes> zeros{};
        const auto payload = std::span(zeros).first(impl_->metadata.page_bytes);
        const auto header = encode_record_header(id, payload);
        auto allocated = impl_->mutate([&] {
            if (auto written = impl_->write_record(id, header, payload); !written) {
                return written;
            }
            if (auto synced = impl_->file.sync(); !synced) {
                return synced;
            }
            return impl_->publish(next, bytes);
        });
        if (!allocated) {
            return std::unexpected(std::move(allocated.error()));
        }
        return id;
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(ErrorCode::limit, "insufficient memory to allocate page"));
    }
}

/// Publish the cleared allocation bit and leave old bytes outside the live map.
[[nodiscard]] Result<void> PageFile::deallocate(PageId id) {
    if (auto valid = impl_->validate(id); !valid) {
        return valid;
    }
    if (impl_->metadata.generation == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(failure(ErrorCode::limit, "page allocation generation exhausted"));
    }
    try {
        const auto next = impl_->metadata.prepare(id, false);
        const auto bytes = encode(impl_->metadata, &next);
        return impl_->mutate([&] { return impl_->publish(next, bytes); });
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(ErrorCode::limit, "insufficient memory to update allocation map"));
    }
}

/// Validate the record header before allocating and verifying the owning payload.
[[nodiscard]] Result<std::vector<std::byte>> PageFile::read(PageId id) try {
    if (auto valid = impl_->validate(id); !valid) {
        return std::unexpected(std::move(valid.error()));
    }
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

    return std::unexpected(Error{impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit, {}});
}

/// Require exact destination geometry and verify the header before writing caller storage.
[[nodiscard]] Result<void> PageFile::read_into(PageId id, std::span<std::byte> destination) try {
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

    return std::unexpected(Error{impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit, {}});
}

/// Check page allocation and exact payload size before updating the record.
[[nodiscard]] Result<void> PageFile::write(PageId id, std::span<const std::byte> payload) {
    if (auto valid = impl_->validate(id); !valid) {
        return valid;
    }
    if (payload.size() != impl_->metadata.page_bytes) {
        return std::unexpected(
            failure(ErrorCode::invalid_argument, "page write must have exactly page_bytes bytes"));
    }
    const auto header = encode_record_header(id, payload);
    return impl_->mutate([&] { return impl_->write_record(id, header, payload); });
}

/// Synchronize only a healthy file and poison it if synchronization fails.
[[nodiscard]] Result<void> PageFile::sync() {
    if (auto healthy = impl_->available(); !healthy) {
        return healthy;
    }
    return impl_->mutate([&] { return impl_->file.sync(); });
}

/// Expose the fixed payload size from the admitted metadata.
std::uint32_t PageFile::page_bytes() const noexcept {
    return impl_->metadata.page_bytes;
}

/// Return the number of allocated pages from the current bitmap metadata.
std::uint64_t PageFile::page_count() const noexcept {
    return impl_->metadata.allocated;
}

/// Expose the admitted logical allocation capacity independently of current usage.
std::uint64_t PageFile::max_pages() const noexcept {
    return impl_->metadata.max_pages;
}

} // namespace glifistore::storage
