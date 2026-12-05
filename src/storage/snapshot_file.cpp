// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/snapshot_file.hpp"

#include "concurrency/work_ranges.hpp"
#include "glifistore/concurrency/parallel_executor.hpp"
#include "glifistore/core/codec.hpp"
#include "storage/snapshot_checksum.hpp"
#include "storage/snapshot_limits.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <random>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace glifistore::storage {
namespace {

constexpr std::uint64_t kPageBytes = kSnapshotPageBytes;
constexpr std::uint64_t kDataOffset = 2 * kPageBytes;
constexpr std::uint64_t kMaxFileBytes = 1024 * 1024 * 1024;
constexpr std::uint64_t kMaxPages = kMaxSnapshotImageBytes / kPageBytes;
static_assert(kMaxSnapshotImageBytes % kPageBytes == 0);
static_assert(kDataOffset + kMaxPages * kPageBytes <= kMaxFileBytes);
constexpr std::size_t kMaxFixedPatches = 2;
constexpr std::size_t kMaxFixedPatchPages = 2 * kMaxFixedPatches;
constexpr std::size_t kMaxSparseChecksumPages = 8;
constexpr std::size_t kSparseChecksumExtentRatio = 8;
constexpr std::size_t kWalHeaderBytes = 128;
constexpr std::size_t kFrameHeaderBytes = 16;
constexpr std::size_t kFrameBytes = kFrameHeaderBytes + kPageBytes;
constexpr std::size_t kWalFramesPerWindow = 64;
constexpr std::size_t kMinimumParallelWalWindow = 8;
constexpr std::size_t kReplayFramesPerRead = 4;
constexpr std::size_t kWalFooterBytes = 32;
constexpr std::uint64_t kMaxWalBytes = kWalHeaderBytes + kMaxPages * kFrameBytes + kWalFooterBytes;
constexpr std::array<char, 8> kMainMagic = {'G', 'L', 'I', 'F', 'R', '0', '0', '2'};
constexpr std::array<char, 8> kWalMagic = {'G', 'L', 'I', 'F', 'W', '0', '0', '2'};
constexpr std::array<char, 8> kCommitMagic = {'G', 'L', 'I', 'F', 'C', '0', '0', '2'};

/// Transfer the diagnostic text into the storage error.
Error error(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

/// Keep indeterminate observable even when formatting the message is impossible.
[[nodiscard]] std::unexpected<Error> poisoned_snapshot() noexcept {
    try {
        return std::unexpected(
            error(ErrorCode::indeterminate, "snapshot file must be reopened after commit failure"));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::indeterminate, {}});
    }
}

using detail::padding_is_zero;
using detail::storage_crc32c;
using vfs::detail::NativeFile;
using vfs::detail::sync_parent;

/// Write a fixed-offset field after proving its extent at compile time.
template <core::UnsignedInteger T, std::size_t Offset, std::size_t Size>
void put_le(std::array<std::byte, Size>& bytes, T value) noexcept {
    static_assert(Offset <= Size && sizeof(T) <= Size - Offset);
    core::write_le<T>(std::span(bytes).template subspan<Offset, sizeof(T)>(), value);
}

/// Decode a fixed-offset field using the same compile-time extent guard.
template <core::UnsignedInteger T, std::size_t Offset, std::size_t Size>
[[nodiscard]] T get_le(const std::array<std::byte, Size>& bytes) noexcept {
    static_assert(Offset <= Size && sizeof(T) <= Size - Offset);
    return core::read_le<T>(std::span(bytes).template subspan<Offset, sizeof(T)>());
}

/// Copy the eight signature bytes into the wire prefix.
template <std::size_t Size>
void put_magic(std::array<std::byte, Size>& bytes, const std::array<char, 8>& magic) {
    static_assert(Size >= 8);
    for (std::size_t index = 0; index != magic.size(); ++index) {
        bytes[index] = static_cast<std::byte>(magic[index]);
    }
}

/// Compare the signature bytewise before interpreting other fields.
template <std::size_t Size>
bool has_magic(const std::array<std::byte, Size>& bytes, const std::array<char, 8>& magic) {
    static_assert(Size >= 8);
    for (std::size_t index = 0; index != magic.size(); ++index) {
        if (bytes[index] != static_cast<std::byte>(magic[index])) {
            return false;
        }
    }
    return true;
}

/// Compare the stored CRC against the image with its checksum field zeroed.
bool checksum_valid(std::span<const std::byte> bytes, std::size_t checksum_offset) {
    const auto stored = core::read_le<std::uint32_t>(bytes, checksum_offset);
    const auto calculated = detail::storage_crc32c_zeroed(bytes, checksum_offset, sizeof(std::uint32_t));
    return stored && calculated && *stored == *calculated;
}

/// Round an admitted logical extent up to complete pages.
std::uint64_t page_count(std::uint64_t length) {
    // All callers first admit length <= kMaxSnapshotImageBytes.
    return (length + kPageBytes - 1) / kPageBytes;
}

struct Header {
    std::uint64_t generation = 0;
    std::uint64_t length = 0;
    std::uint32_t payload_crc = 0;
    std::uint64_t identity_low = 0;
    std::uint64_t identity_high = 0;
};

/// Bound the extent and require canonical generation-zero and empty payload fields.
bool valid_descriptor(const Header& header) {
    return header.length <= kMaxSnapshotImageBytes &&
           (header.identity_low != 0 || header.identity_high != 0) &&
           (header.generation != 0 || (header.length == 0 && header.payload_crc == 0)) &&
           (header.length != 0 || header.payload_crc == 0);
}

/// Emit a zero-padded root page and seal it with its own checksum.
std::array<std::byte, kPageBytes> encode_header(const Header& header) {
    std::array<std::byte, kPageBytes> bytes{};
    put_magic(bytes, kMainMagic);
    put_le<std::uint32_t, 8>(bytes, std::uint32_t{2});
    put_le<std::uint32_t, 12>(bytes, std::uint32_t{kPageBytes});
    put_le<std::uint64_t, 16>(bytes, header.generation);
    put_le<std::uint64_t, 24>(bytes, kDataOffset);
    put_le<std::uint64_t, 32>(bytes, header.length);
    put_le<std::uint32_t, 40>(bytes, header.payload_crc);
    put_le<std::uint64_t, 48>(bytes, header.identity_low);
    put_le<std::uint64_t, 56>(bytes, header.identity_high);
    put_le<std::uint32_t, 44>(bytes, storage_crc32c(bytes));
    return bytes;
}

/// Check the signature, geometry, CRC and reserved bytes before accepting a root descriptor.
std::optional<Header> decode_header(const std::array<std::byte, kPageBytes>& bytes) {
    if (!has_magic(bytes, kMainMagic) || get_le<std::uint32_t, 8>(bytes) != 2 ||
        get_le<std::uint32_t, 12>(bytes) != kPageBytes || get_le<std::uint64_t, 24>(bytes) != kDataOffset ||
        !checksum_valid(bytes, 44) || !padding_is_zero(std::span{bytes}.subspan(64))) {
        return std::nullopt;
    }
    Header header{get_le<std::uint64_t, 16>(bytes), get_le<std::uint64_t, 32>(bytes),
                  get_le<std::uint32_t, 40>(bytes), get_le<std::uint64_t, 48>(bytes),
                  get_le<std::uint64_t, 56>(bytes)};
    return valid_descriptor(header) ? std::optional{header} : std::nullopt;
}

/// Bind both halves of the identity to the same database.
bool same_identity(const Header& left, const Header& right) {
    return left.identity_low == right.identity_low && left.identity_high == right.identity_high;
}

/// Compare root identity, generation, extent and payload CRC as one descriptor.
bool same_snapshot(const Header& left, const Header& right) {
    return same_identity(left, right) && left.generation == right.generation && left.length == right.length &&
           left.payload_crc == right.payload_crc;
}

struct WalDescriptor {
    Header base;
    Header target;
    std::uint64_t frame_count = 0;
    std::uint32_t header_crc = 0;
};

/// Bind the base and successor descriptors and frame count into a checksummed header.
std::array<std::byte, kWalHeaderBytes> encode_wal_header(const WalDescriptor& wal) {
    std::array<std::byte, kWalHeaderBytes> bytes{};
    put_magic(bytes, kWalMagic);
    put_le<std::uint32_t, 8>(bytes, std::uint32_t{2});
    put_le<std::uint32_t, 12>(bytes, std::uint32_t{kPageBytes});
    put_le<std::uint64_t, 16>(bytes, wal.base.generation);
    put_le<std::uint64_t, 24>(bytes, wal.target.generation);
    put_le<std::uint64_t, 32>(bytes, wal.base.length);
    put_le<std::uint64_t, 40>(bytes, wal.target.length);
    put_le<std::uint32_t, 48>(bytes, wal.base.payload_crc);
    put_le<std::uint32_t, 52>(bytes, wal.target.payload_crc);
    put_le<std::uint64_t, 56>(bytes, wal.frame_count);
    put_le<std::uint64_t, 64>(bytes, wal.base.identity_low);
    put_le<std::uint64_t, 72>(bytes, wal.base.identity_high);
    put_le<std::uint32_t, 80>(bytes, storage_crc32c(bytes));
    return bytes;
}

/// Validate the header before admitting a consecutive generation and bounded frame count.
std::optional<WalDescriptor> decode_wal_header(const std::array<std::byte, kWalHeaderBytes>& bytes) {
    if (!has_magic(bytes, kWalMagic) || get_le<std::uint32_t, 8>(bytes) != 2 ||
        get_le<std::uint32_t, 12>(bytes) != kPageBytes || !checksum_valid(bytes, 80) ||
        !padding_is_zero(std::span{bytes}.subspan(84))) {
        return std::nullopt;
    }
    const auto low = get_le<std::uint64_t, 64>(bytes);
    const auto high = get_le<std::uint64_t, 72>(bytes);
    WalDescriptor wal{Header{get_le<std::uint64_t, 16>(bytes), get_le<std::uint64_t, 32>(bytes),
                             get_le<std::uint32_t, 48>(bytes), low, high},
                      Header{get_le<std::uint64_t, 24>(bytes), get_le<std::uint64_t, 40>(bytes),
                             get_le<std::uint32_t, 52>(bytes), low, high},
                      get_le<std::uint64_t, 56>(bytes), get_le<std::uint32_t, 80>(bytes)};
    if (!valid_descriptor(wal.base) || !valid_descriptor(wal.target) ||
        wal.base.generation == std::numeric_limits<std::uint64_t>::max() ||
        wal.target.generation != wal.base.generation + 1 || wal.frame_count > page_count(wal.target.length)) {
        return std::nullopt;
    }
    return wal;
}

/// Seal the successor and frame count against the exact WAL header.
std::array<std::byte, kWalFooterBytes> encode_footer(const WalDescriptor& wal) {
    std::array<std::byte, kWalFooterBytes> bytes{};
    put_magic(bytes, kCommitMagic);
    put_le<std::uint64_t, 8>(bytes, wal.target.generation);
    put_le<std::uint64_t, 16>(bytes, wal.frame_count);
    put_le<std::uint32_t, 24>(bytes, wal.header_crc);
    put_le<std::uint32_t, 28>(bytes, storage_crc32c(bytes));
    return bytes;
}

/// Borrow at most one page within the admitted logical extent.
std::span<const std::byte> logical_page(std::span<const std::byte> payload, std::uint64_t page) noexcept {
    // Page IDs are admitted against the page count of this bounded payload.
    const auto offset = static_cast<std::size_t>(page * kPageBytes);
    const auto length = std::min(static_cast<std::size_t>(kPageBytes), payload.size() - offset);
    return payload.subspan(offset, length);
}

/// Compare logical bytes and treat each missing suffix as canonical zero padding.
bool same_page_image(std::span<const std::byte> left, std::span<const std::byte> right) noexcept {
    // Both spans name logical pages, so their shared prefix contains at least one byte.
    const auto shared = std::min(left.size(), right.size());
    return std::memcmp(left.data(), right.data(), shared) == 0 &&
           (left.size() == right.size() ||
            padding_is_zero(left.size() == shared ? right.subspan(shared) : left.subspan(shared)));
}

using PageImage = std::array<std::byte, kPageBytes>;

/// Read only the final physical tail and reject any nonzero byte.
[[nodiscard]] Result<void> check_main_padding(const NativeFile& main, std::uint64_t length,
                                              const char* diagnostic) {
    const auto used = static_cast<std::size_t>(length % kPageBytes);
    if (used == 0) {
        return {};
    }
    PageImage storage;
    const auto padding = std::span{storage}.first(storage.size() - used);
    if (auto read = main.read(kDataOffset + length, padding); !read) {
        return read;
    }
    if (!padding_is_zero(padding)) {
        return std::unexpected(error(ErrorCode::corruption, diagnostic));
    }
    return {};
}

struct PageImages {
    std::span<const std::byte> payload;
    std::span<const std::span<const std::byte>> staged;

    /// Borrow either a slice of the full payload or a previously staged page.
    [[nodiscard]] std::span<const std::byte> get(std::size_t index, std::uint64_t page) const noexcept {
        if (staged.empty()) {
            return logical_page(payload, page);
        }
        return staged[index];
    }
};

using WalFrame = std::array<std::byte, kFrameBytes>;

/// Fill the frame prefix, page bytes and padding before storing its CRC.
void encode_frame(WalFrame& bytes, std::uint64_t page, std::span<const std::byte> image,
                  std::optional<std::uint32_t> checksum) noexcept {
    auto frame = std::span{bytes};
    std::ranges::fill(frame.first<kFrameHeaderBytes>(), std::byte{});
    put_le<std::uint64_t, 0>(bytes, page);
    auto payload = frame.last<kPageBytes>();
    std::ranges::copy(image, payload.begin());
    std::ranges::fill(payload.subspan(image.size()), std::byte{});
    put_le<std::uint32_t, 8>(bytes, checksum ? *checksum : storage_crc32c(bytes));
}

/// Extend the frame-header and image checksum through the canonical zero tail.
std::uint32_t frame_checksum(std::uint64_t page, std::span<const std::byte> image) noexcept {
    std::array<std::byte, kFrameHeaderBytes> header{};
    put_le<std::uint64_t, 0>(header, page);
    detail::StorageCrc32c checksum;
    checksum.update(header);
    checksum.update(image);
    const auto padding = kPageBytes - image.size();
    return padding == 0 ? checksum.checksum()
                        : ~detail::storage_crc32c_advance_zeroes(~checksum.checksum(), padding);
}

/// Assign disjoint frame-index ranges to workers and report whether preparation completed.
bool prepare_wal_checksums(concurrency::ParallelExecutor& executor, std::span<const std::uint64_t> pages,
                           PageImages images, std::size_t first, std::span<std::uint32_t> checksums) {
    const glifistore::detail::WorkRanges ranges{checksums.size(),
                                                std::min(checksums.size(), executor.worker_count())};
    try {
        return executor
            .parallel_for(ranges.count,
                          [&](std::size_t task) noexcept {
                              const auto [begin, end] = ranges.range(task);
                              for (auto index = begin; index < end; ++index) {
                                  const auto page = pages[first + index];
                                  checksums[index] = frame_checksum(page, images.get(first + index, page));
                              }
                          })
            .has_value();
    } catch (const std::bad_alloc&) {
        // The executor may exhaust memory while constructing an error diagnostic.
        return false;
    }
}

/// Advance the equal-width replacement CRC difference through its unchanged suffix.
std::uint32_t replacement_crc_difference(std::span<const std::byte> before, std::span<const std::byte> after,
                                         std::size_t suffix_bytes) noexcept {
    // Equal widths cancel the initial state and final complement. Advance the difference only.
    return detail::storage_crc32c_advance_zeroes(detail::storage_crc32c_difference(before, after),
                                                 suffix_bytes);
}

/// Own an exact extent whose bytes must be filled before it can enter the cache.
struct RecoveredPayload {
    std::unique_ptr<std::byte[]> owner;
    std::size_t length;

    explicit RecoveredPayload(std::size_t count)
        : owner(count == 0 ? nullptr : std::make_unique_for_overwrite<std::byte[]>(count)), length(count) {}

    /// Borrow the writable allocation during a complete fill or sparse update.
    [[nodiscard]] std::byte* data() noexcept {
        return owner.get();
    }

    /// Borrow the initialized allocation for a synchronized read.
    [[nodiscard]] const std::byte* data() const noexcept {
        return owner.get();
    }

    /// Report the admitted byte extent independently of allocation completion.
    [[nodiscard]] std::size_t size() const noexcept {
        return length;
    }
};

using CachedPayload = std::variant<std::vector<std::byte>, RecoveredPayload>;

/// Borrow the logical extent from whichever live cache owner supplied it.
template <class Cache>
    requires std::same_as<std::remove_const_t<Cache>, CachedPayload>
[[nodiscard]] auto borrow_payload(Cache& cache) noexcept {
    using Byte = std::conditional_t<std::is_const_v<Cache>, const std::byte, std::byte>;
    return std::visit([](auto& owner) { return std::span<Byte>{owner.data(), owner.size()}; }, cache);
}

} // namespace

struct SnapshotFile::Impl {
    static_assert(std::is_nothrow_assignable_v<CachedPayload&, std::vector<std::byte>&&>);
    static_assert(std::is_nothrow_assignable_v<CachedPayload&, RecoveredPayload&&>);

    NativeFile main;
    NativeFile wal;
    Header header;
    std::optional<std::uint64_t> sole_matching_root;
    CachedPayload cache;
    bool poisoned = false;

    [[nodiscard]] Result<void> admit_commit(std::size_t size, std::uint64_t next_generation) const;
    [[nodiscard]] Result<void> commit_snapshot(std::span<const std::byte> payload,
                                               std::uint64_t next_generation,
                                               std::vector<std::byte>* successor,
                                               ParallelPreparation preparation);
    [[nodiscard]] Result<void> commit_patches(std::span<const SnapshotPatch> patches,
                                              std::uint64_t next_generation);
    [[nodiscard]] Result<void> commit_after_images(std::span<const SnapshotPageUpdate> updates,
                                                   std::uint64_t next_generation);
    [[nodiscard]] Result<void> commit_pages(const Header& target, std::span<const std::uint64_t> pages,
                                            PageImages images,
                                            concurrency::ParallelExecutor* frame_executor = nullptr);

    /// Synchronize the WAL after truncating it.
    [[nodiscard]] Result<void> clear_wal() {
        if (auto resized = wal.resize(0); !resized) {
            return resized;
        }
        return wal.sync();
    }

    /// Check physical extent, payload CRC and padding before installing the cached snapshot.
    [[nodiscard]] Result<void> load_checkpoint() {
        const auto extent = main.size();
        if (!extent) {
            return std::unexpected(extent.error());
        }
        if (*extent % kPageBytes != 0 || *extent < kDataOffset + page_count(header.length) * kPageBytes) {
            return std::unexpected(error(ErrorCode::corruption, "checkpoint page extent is invalid"));
        }
        RecoveredPayload candidate(static_cast<std::size_t>(header.length));
        const std::span payload{candidate.data(), candidate.size()};
        if (auto read = main.read(kDataOffset, payload); !read) {
            return read;
        }
        if (storage_crc32c(payload) != header.payload_crc) {
            return std::unexpected(error(ErrorCode::corruption, "checkpoint payload checksum mismatch"));
        }
        if (auto padding = check_main_padding(main, header.length, "checkpoint page padding is nonzero");
            !padding) {
            return padding;
        }
        cache = std::move(candidate);
        return {};
    }

    /// Write the full image directly or expand a partial page with zero padding.
    [[nodiscard]] Result<void> write_page(std::uint64_t page, std::span<const std::byte> image) {
        const auto offset = kDataOffset + page * kPageBytes;
        if (image.size() == kPageBytes) {
            return main.write(offset, image);
        }
        PageImage padded{};
        std::copy(image.begin(), image.end(), padded.begin());
        return main.write(offset, padded);
    }

    /// Synchronize the changed data with the first new root before replacing its mirror.
    [[nodiscard]] Result<void> publish(PageImages images, std::span<const std::uint64_t> pages,
                                       const Header& target) {
        for (std::size_t index = 0; index < pages.size(); ++index) {
            if (auto written = write_page(pages[index], images.get(index, pages[index])); !written) {
                return written;
            }
        }
        const auto bytes = encode_header(target);
        // Keep an untouched root matching the WAL base or target until main sync covers the new root and data.
        const auto first_slot =
            sole_matching_root ? std::uint64_t{1} - *sole_matching_root : target.generation % 2;
        for (const auto slot : {first_slot, std::uint64_t{1} - first_slot}) {
            if (auto written = main.write(slot * kPageBytes, bytes); !written) {
                return written;
            }
            if (auto synced = main.sync(); !synced) {
                return synced;
            }
        }
        header = target;
        sole_matching_root.reset();
        return {};
    }

    /// Validate the checkpoint for empty or incomplete WALs and validate a complete redo target before publishing.
    [[nodiscard]] Result<void> recover() {
        const auto wal_bytes = wal.size();
        if (!wal_bytes) {
            return std::unexpected(wal_bytes.error());
        }
        if (*wal_bytes == 0) {
            return load_checkpoint();
        }
        if (*wal_bytes < kWalHeaderBytes) {
            if (auto loaded = load_checkpoint(); !loaded) {
                return loaded;
            }
            return clear_wal();
        }
        if (*wal_bytes > kMaxWalBytes) {
            return std::unexpected(error(ErrorCode::corruption, "WAL exceeds the page format limit"));
        }
        std::array<std::byte, kWalHeaderBytes> wal_header{};
        if (auto read = wal.read(0, wal_header); !read) {
            return read;
        }
        const auto descriptor = decode_wal_header(wal_header);
        if (!descriptor || !same_identity(descriptor->base, header)) {
            return std::unexpected(error(ErrorCode::corruption, "invalid WAL header or database identity"));
        }
        const auto& transaction = *descriptor;
        const auto footer_offset = kWalHeaderBytes + transaction.frame_count * kFrameBytes;
        const auto expected_bytes = footer_offset + kWalFooterBytes;
        if (*wal_bytes < expected_bytes) {
            if (!same_snapshot(header, transaction.base)) {
                return std::unexpected(
                    error(ErrorCode::corruption, "incomplete WAL disagrees with base root"));
            }
            if (auto loaded = load_checkpoint(); !loaded) {
                return loaded;
            }
            return clear_wal();
        }
        if (*wal_bytes != expected_bytes) {
            return std::unexpected(error(ErrorCode::corruption, "unexpected trailing bytes in WAL"));
        }
        std::array<std::byte, kWalFooterBytes> footer{};
        if (auto read = wal.read(footer_offset, footer); !read) {
            return read;
        }
        if (!has_magic(footer, kCommitMagic) ||
            get_le<std::uint64_t, 8>(footer) != transaction.target.generation ||
            get_le<std::uint64_t, 16>(footer) != transaction.frame_count ||
            get_le<std::uint32_t, 24>(footer) != transaction.header_crc || !checksum_valid(footer, 28)) {
            return std::unexpected(error(ErrorCode::corruption, "invalid complete WAL commit marker"));
        }
        if (!same_snapshot(header, transaction.base) && !same_snapshot(header, transaction.target)) {
            return std::unexpected(error(ErrorCode::corruption, "WAL disagrees with base or target root"));
        }
        RecoveredPayload candidate(static_cast<std::size_t>(transaction.target.length));
        const std::span payload{candidate.data(), candidate.size()};
        std::vector<std::uint64_t> pages;
        pages.reserve(static_cast<std::size_t>(transaction.frame_count));
        const auto target_pages = page_count(transaction.target.length);
        std::array<std::byte, kReplayFramesPerRead * kFrameBytes> frame_storage;
        for (std::uint64_t index = 0; index < transaction.frame_count;) {
            const auto count = static_cast<std::size_t>(
                std::min<std::uint64_t>(kReplayFramesPerRead, transaction.frame_count - index));
            const auto batch = std::span{frame_storage}.first(count * kFrameBytes);
            const auto offset = kWalHeaderBytes + index * kFrameBytes;
            auto batch_read = wal.read(offset, batch);
            if (!batch_read && count == 1) {
                return batch_read;
            }
            for (std::size_t position = 0; position < batch.size(); position += kFrameBytes) {
                const auto frame = batch.subspan(position).first<kFrameBytes>();
                // Preserve sequential error precedence when the bulk transfer cannot complete.
                if (!batch_read) {
                    if (auto read = wal.read(offset + position, frame); !read) {
                        return read;
                    }
                }
                const auto page = core::read_le<std::uint64_t>(frame.first<8>());
                if (page >= target_pages || (!pages.empty() && page <= pages.back()) ||
                    core::read_le<std::uint32_t>(frame.subspan<12, 4>()) != 0 || !checksum_valid(frame, 8)) {
                    return std::unexpected(
                        error(ErrorCode::corruption, "invalid or unordered WAL page frame"));
                }
                const auto payload_offset = static_cast<std::size_t>(page * kPageBytes);
                const auto length =
                    std::min(static_cast<std::size_t>(kPageBytes), payload.size() - payload_offset);
                const auto image = frame.subspan<kFrameHeaderBytes>();
                if (!padding_is_zero(image.subspan(length))) {
                    return std::unexpected(error(ErrorCode::corruption, "WAL page padding is nonzero"));
                }
                std::ranges::copy(image.first(length), payload.subspan(payload_offset).begin());
                pages.push_back(page);
            }
            if (!batch_read) {
                return batch_read;
            }
            index += count;
        }
        const auto main_bytes = main.size();
        if (!main_bytes) {
            return std::unexpected(main_bytes.error());
        }
        const auto replay_extent = pages.empty()
                                       ? *main_bytes
                                       : std::max(*main_bytes, kDataOffset + (pages.back() + 1) * kPageBytes);
        if (replay_extent % kPageBytes != 0) {
            return std::unexpected(error(ErrorCode::corruption, "WAL cannot repair the partial main extent"));
        }
        const auto base_pages = page_count(transaction.base.length);
        const auto load_gap = [&](std::uint64_t first, std::uint64_t last) -> Result<void> {
            if (last > base_pages || *main_bytes < kDataOffset + last * kPageBytes) {
                return std::unexpected(error(ErrorCode::corruption, "missing unframed target page"));
            }
            // Ordered framed ordinals delimit immutable, disjoint gaps in the target.
            const auto offset = static_cast<std::size_t>(first * kPageBytes);
            const auto end = static_cast<std::size_t>(std::min(last * kPageBytes, transaction.target.length));
            if (auto read = main.read(kDataOffset + offset, payload.subspan(offset, end - offset)); !read) {
                return read;
            }
            return {};
        };
        std::uint64_t first = 0;
        for (const auto page : pages) {
            if (first != page) {
                if (auto loaded = load_gap(first, page); !loaded) {
                    return loaded;
                }
            }
            first = page + 1;
        }
        if (first != target_pages) {
            if (auto loaded = load_gap(first, target_pages); !loaded) {
                return loaded;
            }
            if (auto padding = check_main_padding(main, transaction.target.length,
                                                  "unframed target page padding is nonzero");
                !padding) {
                return padding;
            }
        }
        // The ordered frame and gap ranges cover every logical byte before this check.
        if (storage_crc32c(payload) != transaction.target.payload_crc) {
            return std::unexpected(
                error(ErrorCode::corruption, "reconstructed WAL payload checksum mismatch"));
        }
        // The previous process may have made the complete WAL readable before syncing it.
        if (auto synced = wal.sync(); !synced) {
            return synced;
        }
        // Main bytes may already be partly new. Only the validated reconstructed target is authoritative.
        if (auto published = publish({payload, {}}, pages, transaction.target); !published) {
            return published;
        }
        if (auto cleared = clear_wal(); !cleared) {
            return cleared;
        }
        cache = std::move(candidate);
        return {};
    }
};

/// Keep the exclusive native handles in the factory-created implementation.
SnapshotFile::SnapshotFile(ConstructionToken, std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

SnapshotFile::~SnapshotFile() = default;

/// Lock the main file and admit its root before locking the WAL and recovering.
[[nodiscard]] Result<std::unique_ptr<SnapshotFile>> SnapshotFile::open(const std::filesystem::path& path) {
    try {
        if (path.empty()) {
            return std::unexpected(error(ErrorCode::invalid_argument, "database path is empty"));
        }
        auto impl = std::make_unique<Impl>();
        const auto created = impl->main.open(path);
        if (!created) {
            return std::unexpected(created.error());
        }
        if (auto locked = impl->main.lock(); !locked) {
            return std::unexpected(locked.error());
        }
        const auto main_bytes = impl->main.size();
        if (!main_bytes) {
            return std::unexpected(main_bytes.error());
        }
        if (*created) {
            std::random_device random;
            impl->header.identity_low = (std::uint64_t{random()} << 32) ^ random();
            impl->header.identity_high = (std::uint64_t{random()} << 32) ^ random();
            if (impl->header.identity_low == 0 && impl->header.identity_high == 0) {
                impl->header.identity_low = 1;
            }
            const auto bytes = encode_header(impl->header);
            for (std::uint64_t slot = 0; slot != 2; ++slot) {
                if (auto written = impl->main.write(slot * kPageBytes, bytes); !written) {
                    return std::unexpected(written.error());
                }
            }
            if (auto synced = impl->main.sync(); !synced) {
                return std::unexpected(synced.error());
            }
            if (auto synced = sync_parent(path); !synced) {
                return std::unexpected(synced.error());
            }
        } else {
            if (*main_bytes < kDataOffset || *main_bytes > kMaxFileBytes) {
                return std::unexpected(error(ErrorCode::corruption, "invalid snapshot file size"));
            }
            std::array<std::byte, kPageBytes> first_bytes{};
            std::array<std::byte, kPageBytes> second_bytes{};
            if (auto read = impl->main.read(0, first_bytes); !read) {
                return std::unexpected(read.error());
            }
            if (auto read = impl->main.read(kPageBytes, second_bytes); !read) {
                return std::unexpected(read.error());
            }
            const auto first = decode_header(first_bytes);
            const auto second = decode_header(second_bytes);
            if (!first && !second) {
                return std::unexpected(
                    error(ErrorCode::corruption, "no valid GlifiStore snapshot superblock"));
            }
            if (first && second &&
                (!same_identity(*first, *second) ||
                 (first->generation == second->generation && !same_snapshot(*first, *second)))) {
                return std::unexpected(
                    error(ErrorCode::corruption, "superblocks disagree on database identity or root"));
            }
            const bool select_first = first && (!second || first->generation >= second->generation);
            impl->header = select_first ? *first : *second;
            if (!first || !second || !same_snapshot(*first, *second)) {
                impl->sole_matching_root = select_first ? 0U : 1U;
            }
        }
        auto wal_path = path;
        wal_path += ".wal";
        const auto wal_created = impl->wal.open(wal_path);
        if (!wal_created) {
            return std::unexpected(wal_created.error());
        }
        if (auto locked = impl->wal.lock(); !locked) {
            return std::unexpected(std::move(locked.error()));
        }
        if (*wal_created) {
            if (auto synced = impl->wal.sync(); !synced) {
                return std::unexpected(synced.error());
            }
        }
        // An existing entry can have been left visible by an interrupted creation.
        if (auto synced = sync_parent(wal_path); !synced) {
            return std::unexpected(synced.error());
        }
        if (auto recovered = impl->recover(); !recovered) {
            return std::unexpected(recovered.error());
        }
        return std::make_unique<SnapshotFile>(ConstructionToken{}, std::move(impl));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, {}});
    } catch (const std::exception& exception) {
        try {
            return std::unexpected(
                error(ErrorCode::io, std::string{"snapshot open failed: "} + exception.what()));
        } catch (const std::bad_alloc&) {
            return std::unexpected(Error{ErrorCode::io, {}});
        }
    }
}

/// Borrow the verified cached generation while the private owner remains healthy.
[[nodiscard]] SnapshotFile::OpenedSnapshot SnapshotFile::opened_snapshot() const noexcept {
    assert(!impl_->poisoned);
    return {impl_->header.generation, borrow_payload(std::as_const(impl_->cache))};
}

/// Return an independent copy after checking the indeterminate-state guard.
[[nodiscard]] Result<Snapshot> SnapshotFile::read() {
    if (impl_->poisoned) {
        return poisoned_snapshot();
    }
    try {
        const auto payload = borrow_payload(std::as_const(impl_->cache));
        auto copy = !payload.empty() ? std::vector<std::byte>{payload.begin(), payload.end()}
                                     : std::vector<std::byte>{};
        return Snapshot{impl_->header.generation, std::move(copy)};
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, {}});
    }
}

/// Report only the verified logical extent and generation without copying payload bytes.
[[nodiscard]] Result<SnapshotLayout> SnapshotFile::layout() const {
    if (impl_->poisoned) {
        return poisoned_snapshot();
    }
    return SnapshotLayout{impl_->header.generation, static_cast<std::size_t>(impl_->header.length)};
}

/// Validate generation and page geometry before copying and zero-filling the destination.
[[nodiscard]] Result<void> SnapshotFile::read_page(std::uint64_t index, std::uint64_t expected_generation,
                                                   std::span<std::byte> destination) const try {
    auto current = layout();
    if (!current) {
        return std::unexpected(std::move(current.error()));
    }
    if (expected_generation != current->generation) {
        return std::unexpected(error(ErrorCode::conflict, "snapshot generation changed before page read"));
    }
    if (destination.size() != kPageBytes || index >= page_count(current->payload_bytes)) {
        return std::unexpected(error(ErrorCode::invalid_argument, "invalid snapshot page read"));
    }

    const auto source = logical_page(borrow_payload(std::as_const(impl_->cache)), index);
    std::ranges::copy(source, destination.begin());
    std::ranges::fill(destination.subspan(source.size()), std::byte{});
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Reject a poisoned owner, excessive payload or nonconsecutive generation before staging.
[[nodiscard]] Result<void> SnapshotFile::Impl::admit_commit(std::size_t size,
                                                            std::uint64_t next_generation) const try {
    if (poisoned) {
        return poisoned_snapshot();
    }
    if (size > kMaxSnapshotImageBytes) {
        return std::unexpected(error(ErrorCode::limit, "snapshot payload exceeds 320 MiB"));
    }
    if (header.generation == std::numeric_limits<std::uint64_t>::max() ||
        next_generation != header.generation + 1) {
        return std::unexpected(error(ErrorCode::conflict, "snapshot generation is not the next generation"));
    }
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Arm the owner before WAL effects, synchronize redo, publish roots and retire the WAL.
[[nodiscard]] Result<void> SnapshotFile::Impl::commit_pages(const Header& target,
                                                            std::span<const std::uint64_t> pages,
                                                            PageImages images,
                                                            concurrency::ParallelExecutor* frame_executor) {
    try {
        const auto capacity = std::min(pages.size(), kWalFramesPerWindow);
        WalDescriptor transaction{header, target, pages.size(), 0};
        const auto wal_header = encode_wal_header(transaction);
        transaction.header_crc = get_le<std::uint32_t, 80>(wal_header);
        const auto footer = encode_footer(transaction);
        // The payload is stable and page discovery is complete before the first native effect.
        poisoned = true;
        const auto attempt = [&]() -> Result<void> {
            if (auto resized = wal.resize(0); !resized) {
                return resized;
            }
            if (auto written = wal.write(0, wal_header); !written) {
                return written;
            }
            std::uint64_t offset = kWalHeaderBytes;
            WalFrame frame;
            std::array<std::uint32_t, kWalFramesPerWindow> checksums;
            for (std::size_t first = 0; first < pages.size();) {
                const auto count = frame_executor ? std::min(capacity, pages.size() - first) : 1;
                const bool prepared = frame_executor && count >= kMinimumParallelWalWindow &&
                                      prepare_wal_checksums(*frame_executor, pages, images, first,
                                                            std::span(checksums).first(count));
                if (!prepared) {
                    frame_executor = nullptr;
                }
                for (std::size_t index = 0; index < count; ++index) {
                    const auto page = pages[first + index];
                    const auto checksum = prepared ? std::optional{checksums[index]} : std::nullopt;
                    encode_frame(frame, page, images.get(first + index, page), checksum);
                    if (auto written = wal.write(offset, frame); !written) {
                        return written;
                    }
                    offset += kFrameBytes;
                }
                first += count;
            }
            if (auto written = wal.write(offset, footer); !written) {
                return written;
            }
            if (auto synced = wal.sync(); !synced) {
                return synced;
            }
            if (auto published = publish(images, pages, target); !published) {
                return published;
            }
            return clear_wal();
        };
        if (auto committed = attempt(); !committed) {
            return std::unexpected(error(ErrorCode::indeterminate,
                                         "commit outcome requires reopen: " + committed.error().message));
        }
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{poisoned ? ErrorCode::indeterminate : ErrorCode::limit, {}});
    }
}

/// Discover changed pages, checksum the successor and update the cache after retirement.
[[nodiscard]] Result<void> SnapshotFile::Impl::commit_snapshot(std::span<const std::byte> payload,
                                                               std::uint64_t next_generation,
                                                               std::vector<std::byte>* successor,
                                                               ParallelPreparation preparation) {
    try {
        const auto previous = borrow_payload(std::as_const(cache));
        assert(successor ? payload.data() == successor->data() && payload.size() == successor->size()
                         : payload.size() == previous.size());
        std::vector<std::uint64_t> pages;
        const auto old_pages = page_count(header.length);
        const auto new_pages = page_count(payload.size());
        const auto shared = std::min(old_pages, new_pages);
        const auto changed = [payload, previous](std::uint64_t page) noexcept {
            return !same_page_image(logical_page(payload, page), logical_page(previous, page));
        };
        std::array<std::uint8_t, kMaxPages> marks;
        bool compared = false;
        std::optional<std::uint32_t> payload_checksum;
        if (auto* executor = preparation.executor;
            executor && (preparation.compare_pages || preparation.checksum)) {
            std::array<std::uint32_t, 16> partials;
            const auto workers = executor->worker_count();
            const auto shared_pages = static_cast<std::size_t>(shared);
            const glifistore::detail::WorkRanges page_ranges{
                shared_pages, preparation.compare_pages ? std::min(shared_pages, workers) : 0};
            const glifistore::detail::WorkRanges byte_ranges{
                payload.size(),
                preparation.checksum ? std::min({payload.size(), workers, partials.size()}) : 0};
            const auto prepare_range = [&](std::size_t task) noexcept {
                if (task < page_ranges.count) {
                    const auto range = page_ranges.range(task);
                    for (auto page = range.begin; page < range.end; ++page) {
                        marks[page] = changed(page);
                    }
                }
                if (task < byte_ranges.count) {
                    const auto range = byte_ranges.range(task);
                    partials[task] = storage_crc32c(payload.subspan(range.begin, range.end - range.begin));
                }
            };
            bool completed = false;
            try {
                completed =
                    executor->parallel_for(std::max(page_ranges.count, byte_ranges.count), prepare_range)
                        .has_value();
            } catch (const std::bad_alloc&) {
                // Serial preparation can proceed if the executor cannot report an error.
            }
            if (completed) {
                compared = page_ranges.count != 0;
                if (byte_ranges.count != 0) {
                    std::uint32_t folded = 0;
                    // For complemented Castagnoli CRCs, C(A || B) = Z(|B|, C(A)) XOR C(B).
                    for (std::size_t task = 0; task < byte_ranges.count; ++task) {
                        const auto range = byte_ranges.range(task);
                        folded = detail::storage_crc32c_advance_zeroes(folded, range.end - range.begin) ^
                                 partials[task];
                    }
                    payload_checksum = folded;
                }
            }
        }
        for (std::uint64_t page = 0; page < shared; ++page) {
            // Successful completion guarantees that every compared mark was written.
            if (compared ? marks[page] != 0 : changed(page)) {
                pages.push_back(page);
            }
        }
        for (auto page = shared; page < new_pages; ++page) {
            pages.push_back(page);
        }
        if (!payload_checksum && previous.size() == payload.size() &&
            pages.size() <= std::min(kMaxSparseChecksumPages,
                                     payload.size() / (kSparseChecksumExtentRatio * kSnapshotPageBytes))) {
            // Equal extent makes the dirty images disjoint equal-width replacements of the healthy root.
            auto checksum = header.payload_crc;
            for (const auto page : pages) {
                const auto before = logical_page(previous, page);
                const auto after = logical_page(payload, page);
                const auto end = static_cast<std::size_t>(page * kPageBytes) + after.size();
                checksum ^= replacement_crc_difference(before, after, payload.size() - end);
            }
            payload_checksum = checksum;
        }
        const Header target{next_generation, payload.size(),
                            payload_checksum ? *payload_checksum : storage_crc32c(payload),
                            header.identity_low, header.identity_high};
        concurrency::ParallelExecutor* frame_executor = nullptr;
        if (preparation.minimum_wal_frames != 0 &&
            pages.size() >= std::max(preparation.minimum_wal_frames, kMinimumParallelWalWindow)) {
            frame_executor = preparation.executor;
            if (!frame_executor && preparation.database && preparation.try_executor) {
                frame_executor = preparation.try_executor(*preparation.database);
            }
        }
        if (auto committed = commit_pages(target, pages, {payload, {}}, frame_executor); !committed) {
            return committed;
        }
        if (successor) {
            cache = std::move(*successor);
        } else {
            // Equal extent proves that unlisted pages already hold the successor bytes.
            const auto destination = borrow_payload(cache);
            for (const auto page : pages) {
                const auto offset = static_cast<std::size_t>(page * kPageBytes);
                std::ranges::copy(logical_page(payload, page), destination.subspan(offset).begin());
            }
        }
        poisoned = false;
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{poisoned ? ErrorCode::indeterminate : ErrorCode::limit, {}});
    }
}

/// Validate the expected bytes, stage bounded page images and apply the CRC differences.
[[nodiscard]] Result<void> SnapshotFile::Impl::commit_patches(std::span<const SnapshotPatch> patches,
                                                              std::uint64_t next_generation) try {
    if (patches.empty() || patches.size() > kMaxFixedPatches) {
        return std::unexpected(error(ErrorCode::invalid_argument, "invalid snapshot patch count"));
    }
    const auto bytes = borrow_payload(cache);
    const std::span<const std::byte> payload = bytes;
    std::size_t previous_end = 0;
    for (const auto& patch : patches) {
        if (patch.offset < previous_end || patch.offset > payload.size() ||
            patch.before.size() > payload.size() - patch.offset) {
            return std::unexpected(error(ErrorCode::invalid_argument, "invalid snapshot patch range"));
        }
        previous_end = patch.offset + patch.before.size();
    }

    auto checksum = header.payload_crc;
    for (const auto& patch : patches) {
        if (!std::ranges::equal(payload.subspan(patch.offset, patch.before.size()), patch.before)) {
            return std::unexpected(error(ErrorCode::conflict, "snapshot patch expected bytes differ"));
        }
        checksum ^= replacement_crc_difference(patch.before, patch.after,
                                               payload.size() - patch.offset - patch.before.size());
    }

    std::array<std::uint64_t, kMaxFixedPatchPages> pages{};
    std::array<PageImage, kMaxFixedPatchPages> images{};
    std::array<std::span<const std::byte>, kMaxFixedPatchPages> views{};
    std::size_t page_count = 0;
    constexpr auto page_bytes = static_cast<std::size_t>(kPageBytes);
    for (const auto& patch : patches) {
        for (std::size_t index = 0; index < patch.after.size();) {
            const auto absolute = patch.offset + index;
            const auto page = absolute / page_bytes;
            const auto page_offset = absolute % page_bytes;
            const auto count = std::min(patch.after.size() - index, page_bytes - page_offset);
            const auto before = std::span(patch.before).subspan(index, count);
            const auto after = std::span(patch.after).subspan(index, count);
            if (!std::ranges::equal(before, after)) {
                if (page_count == 0 || pages[page_count - 1] != page) {
                    // Sorted disjoint ranges visit each page in order. An edit can touch at most two.
                    pages[page_count] = page;
                    std::ranges::copy(logical_page(payload, page), images[page_count].begin());
                    views[page_count] = images[page_count];
                    ++page_count;
                }
                std::ranges::copy(after, std::span(images[page_count - 1]).subspan(page_offset).begin());
            }
            index += count;
        }
    }

    const Header target{next_generation, header.length, checksum, header.identity_low, header.identity_high};
    if (auto committed = commit_pages(target, std::span(pages).first(page_count),
                                      {{}, std::span(views).first(page_count)});
        !committed) {
        return committed;
    }
    for (const auto& patch : patches) {
        std::ranges::copy(patch.after, bytes.subspan(patch.offset).begin());
    }
    poisoned = false;
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{poisoned ? ErrorCode::indeterminate : ErrorCode::limit, {}});
}

/// Validate ordered images and padding, then commit changed pages and adopt their bytes.
[[nodiscard]] Result<void>
SnapshotFile::Impl::commit_after_images(std::span<const SnapshotPageUpdate> updates,
                                        std::uint64_t next_generation) try {
    const auto logical_pages = page_count(header.length);
    if (updates.empty() || updates.size() > logical_pages) {
        return std::unexpected(error(ErrorCode::invalid_argument, "invalid snapshot page update count"));
    }
    const auto bytes = borrow_payload(cache);
    const std::span<const std::byte> payload = bytes;
    std::optional<std::uint64_t> previous;
    for (const auto& update : updates) {
        if (update.index >= logical_pages || (previous && update.index <= *previous) ||
            update.bytes.size() != kPageBytes) {
            return std::unexpected(
                error(ErrorCode::invalid_argument, "invalid or unordered snapshot page image"));
        }
        const auto logical_bytes = logical_page(payload, update.index).size();
        if (!padding_is_zero(update.bytes.subspan(logical_bytes))) {
            return std::unexpected(
                error(ErrorCode::invalid_argument, "snapshot page image has nonzero padding"));
        }
        previous = update.index;
    }

    std::vector<std::uint64_t> pages;
    std::vector<std::span<const std::byte>> views;
    pages.reserve(updates.size());
    views.reserve(updates.size());

    auto checksum = header.payload_crc;
    for (const auto& update : updates) {
        const auto before = logical_page(payload, update.index);
        const auto after = update.bytes.first(before.size());
        if (std::ranges::equal(before, after)) {
            continue;
        }
        const auto end = static_cast<std::size_t>(update.index * kPageBytes) + before.size();
        checksum ^= replacement_crc_difference(before, after, payload.size() - end);
        pages.push_back(update.index);
        views.push_back(after);
    }

    const Header target{next_generation, header.length, checksum, header.identity_low, header.identity_high};
    if (auto committed = commit_pages(target, pages, {{}, views}); !committed) {
        return committed;
    }
    for (std::size_t index = 0; index < pages.size(); ++index) {
        const auto offset = static_cast<std::size_t>(pages[index] * kPageBytes);
        std::ranges::copy(views[index], bytes.subspan(offset).begin());
    }
    poisoned = false;
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{poisoned ? ErrorCode::indeterminate : ErrorCode::limit, {}});
}

/// A same-extent commit borrows the caller's bytes and updates the existing cache.
[[nodiscard]] Result<void> SnapshotFile::commit(std::span<const std::byte> payload,
                                                std::uint64_t next_generation) {
    if (auto admitted = impl_->admit_commit(payload.size(), next_generation); !admitted) {
        return admitted;
    }
    if (payload.size() == impl_->header.length) {
        return impl_->commit_snapshot(payload, next_generation, nullptr, {});
    }
    std::vector<std::byte> next;
    try {
        next.assign(payload.begin(), payload.end());
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, {}});
    }
    return impl_->commit_snapshot(next, next_generation, &next, {});
}

/// Use the owning commit path with serial preparation.
[[nodiscard]] Result<void> SnapshotFile::commit_owned(Snapshot&& next) {
    return commit_owned_with_executor(std::move(next), {});
}

/// Admit the owner and generation before handing the stable payload to preparation.
[[nodiscard]] Result<void> SnapshotFile::commit_owned_with_executor(Snapshot&& next,
                                                                    ParallelPreparation preparation) {
    if (auto admitted = impl_->admit_commit(next.payload.size(), next.generation); !admitted) {
        return admitted;
    }
    return impl_->commit_snapshot(next.payload, next.generation, &next.payload, preparation);
}

/// Keep the current payload extent while committing checked sparse replacements.
[[nodiscard]] Result<void> SnapshotFile::commit_fixed(std::span<const SnapshotPatch> patches,
                                                      std::uint64_t next_generation) {
    if (auto admitted = impl_->admit_commit(static_cast<std::size_t>(impl_->header.length), next_generation);
        !admitted) {
        return admitted;
    }
    return impl_->commit_patches(patches, next_generation);
}

/// Keep the current extent and delegate validated same-extent page publication.
[[nodiscard]] Result<void> SnapshotFile::commit_page_images(std::span<const SnapshotPageUpdate> updates,
                                                            std::uint64_t next_generation) {
    if (auto admitted = impl_->admit_commit(static_cast<std::size_t>(impl_->header.length), next_generation);
        !admitted) {
        return admitted;
    }
    return impl_->commit_after_images(updates, next_generation);
}

} // namespace glifistore::storage
