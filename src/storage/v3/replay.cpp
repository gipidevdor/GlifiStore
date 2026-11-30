#include "storage/v3/replay.hpp"

#include "storage/snapshot_checksum.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace glifistore::storage::v3 {
namespace {

using vfs::detail::NativeFile;
constexpr std::size_t kFramesPerInspectionRead = 4;

[[nodiscard]] Result<PageHeader> read_frame(const NativeFile& wal, const WalHeader& header,
                                            std::uint64_t ordinal, WalFrameImage& frame) {
    const auto offset = wal_frame_offset(ordinal);
    if (!offset) {
        return std::unexpected(offset.error());
    }
    if (auto read = wal.read(*offset, frame); !read) {
        return std::unexpected(std::move(read.error()));
    }
    return decode_wal_frame(frame, header.target);
}

[[nodiscard]] bool matches(PageRef expected, const PageHeader& page, const Anchor& anchor) noexcept {
    return page.ref == expected && page.identity == anchor.identity;
}

} // namespace

Result<WalScan> inspect_wal(const NativeFile& wal, std::uint64_t wal_quota, std::uint64_t file_quota) {
    const auto observed = wal.size();
    if (!observed) {
        return std::unexpected(observed.error());
    }
    if (*observed == 0) {
        return WalScan{WalState::empty, std::nullopt};
    }
    if (*observed < kWalHeaderBytes) {
        if (*observed > wal_quota) {
            return std::unexpected(Error{ErrorCode::limit, "v3 WAL exceeds recovery extent quota"});
        }
        return WalScan{WalState::incomplete, std::nullopt};
    }

    WalHeaderImage header_bytes;
    if (auto read = wal.read(0, header_bytes); !read) {
        return std::unexpected(std::move(read.error()));
    }
    const auto header = decode_wal_header(header_bytes);
    if (!header) {
        return std::unexpected(header.error());
    }
    const auto end = wal_extent(header->frame_count);
    if (!end) {
        return std::unexpected(end.error());
    }
    const auto main_end = main_extent(header->target.high_water);
    if (!main_end) {
        return std::unexpected(main_end.error());
    }
    if (*end > wal_quota || *main_end > file_quota) {
        return std::unexpected(Error{ErrorCode::limit, "v3 WAL exceeds recovery extent quota"});
    }
    if (*observed < *end) {
        return WalScan{WalState::incomplete, *header};
    }
    if (*observed != *end) {
        return std::unexpected(Error{ErrorCode::corruption, "trailing bytes after v3 WAL footer"});
    }

    detail::StorageCrc32c ordered;
    ordered.update(header_bytes);
    std::uint64_t previous = 0;
    auto covered_tail = header->base.high_water;
    bool found_root = false;
    bool contains_reserve = false;
    const auto inspect_frame = [&](std::span<const std::byte, kWalFrameBytes> frame) -> Result<void> {
        auto page = decode_wal_frame(frame, header->target);
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        if (page->ref.id <= previous) {
            return std::unexpected(Error{ErrorCode::corruption, "v3 WAL frames are not strictly ordered"});
        }
        previous = page->ref.id;
        if (page->ref.id > header->base.high_water) {
            if (page->ref.id != covered_tail + 1) {
                return std::unexpected(Error{ErrorCode::corruption, "v3 WAL leaves a gap in the new extent"});
            }
            covered_tail = page->ref.id;
        }
        if (page->ref.id == header->target.root.id) {
            if (page->ref.birth != header->target.root.birth || page->kind != PageKind::root_set) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "v3 WAL target frame is not its RootSet"});
            }
            found_root = true;
        }
        contains_reserve |= page->kind == PageKind::reserve;
        ordered.update(frame);
        return {};
    };

    std::array<std::byte, kFramesPerInspectionRead * kWalFrameBytes> bytes;
    for (std::uint64_t ordinal = 0; ordinal < header->frame_count;) {
        const auto count = static_cast<std::size_t>(
            std::min<std::uint64_t>(kFramesPerInspectionRead, header->frame_count - ordinal));
        const auto offset = wal_frame_offset(ordinal);
        if (!offset) {
            return std::unexpected(std::move(offset.error()));
        }
        const auto batch = std::span{bytes}.first(count * kWalFrameBytes);
        auto read_batch = wal.read(*offset, batch);
        if (!read_batch && count == 1) {
            return std::unexpected(std::move(read_batch.error()));
        }
        for (std::size_t position = 0; position < batch.size(); position += kWalFrameBytes) {
            const auto frame = batch.subspan(position).first<kWalFrameBytes>();
            // Recover the original error order if a bulk read failed in a later frame.
            if (!read_batch) {
                if (auto read = wal.read(*offset + position, frame); !read) {
                    return std::unexpected(std::move(read.error()));
                }
            }
            if (auto inspected = inspect_frame(frame); !inspected) {
                return std::unexpected(std::move(inspected.error()));
            }
        }
        if (!read_batch) {
            return std::unexpected(std::move(read_batch.error()));
        }
        ordinal += count;
    }
    if (covered_tail != header->target.high_water || !found_root) {
        return std::unexpected(Error{ErrorCode::corruption, "v3 WAL lacks required target frames"});
    }

    WalFooterImage footer_bytes;
    if (auto read = wal.read(*end - kWalFooterBytes, footer_bytes); !read) {
        return std::unexpected(std::move(read.error()));
    }
    const auto footer = decode_wal_footer(footer_bytes);
    if (!footer) {
        return std::unexpected(footer.error());
    }
    if (footer->generation != header->target.generation || footer->frame_count != header->frame_count ||
        footer->ordered_crc != ordered.checksum()) {
        return std::unexpected(Error{ErrorCode::corruption, "v3 WAL footer does not bind the transaction"});
    }
    return WalScan{WalState::complete, *header, contains_reserve};
}

Result<PageHeader> read_main_page(const NativeFile& main, const Anchor& anchor, PageRef ref,
                                  std::span<std::byte, kPageBytes> image) {
    if (ref.id == 0 || ref.id > anchor.high_water || ref.birth == 0 || ref.birth > anchor.generation) {
        return std::unexpected(Error{ErrorCode::corruption, "v3 reference is outside its committed root"});
    }
    const auto offset = page_offset(ref.id);
    if (!offset) {
        return std::unexpected(offset.error());
    }
    if (auto read = main.read(*offset, image); !read) {
        return std::unexpected(std::move(read.error()));
    }
    const auto decoded = decode_page(image);
    if (!decoded) {
        return std::unexpected(decoded.error());
    }
    if (!matches(ref, *decoded, anchor)) {
        return std::unexpected(
            Error{ErrorCode::corruption, "v3 page identity or birth differs from reference"});
    }
    return decoded;
}

Result<PageHeader> read_append_overlay_page(const NativeFile& main, const NativeFile& wal,
                                            const WalHeader& header, PageRef ref,
                                            std::span<std::byte, kPageBytes> image) {
    if (ref.id == 0 || ref.id > header.target.high_water || ref.birth == 0 ||
        ref.birth > header.target.generation) {
        return std::unexpected(Error{ErrorCode::corruption, "v3 reference is outside the redo target"});
    }
    if (ref.id <= header.base.high_water) {
        return read_main_page(main, header.base, ref, image);
    }
    const auto ordinal = ref.id - header.base.high_water - 1;
    WalFrameImage frame;
    const auto page = read_frame(wal, header, ordinal, frame);
    if (!page) {
        return std::unexpected(page.error());
    }
    if (!matches(ref, *page, header.target)) {
        return std::unexpected(Error{ErrorCode::corruption, "v3 redo frame differs from reference"});
    }
    std::ranges::copy(std::span{frame}.last<kPageBytes>(), image.begin());
    return page;
}

Result<void> apply_wal_frames(NativeFile& main, const NativeFile& wal, const WalHeader& header) {
    WalFrameImage frame;
    for (std::uint64_t ordinal = 0; ordinal < header.frame_count; ++ordinal) {
        const auto page = read_frame(wal, header, ordinal, frame);
        if (!page) {
            return std::unexpected(page.error());
        }
        const auto offset = page_offset(page->ref.id);
        if (!offset) {
            return std::unexpected(offset.error());
        }
        if (auto written = main.write(*offset, std::span{frame}.last<kPageBytes>()); !written) {
            return written;
        }
    }
    return {};
}

} // namespace glifistore::storage::v3
