// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/replay.hpp"

#include "storage/crc32c.hpp"
#include "storage/wal_frame_inspection.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <new>
#include <utility>

namespace glifistore::storage::paged {
namespace {

using vfs::detail::NativeFile;

/// Reconstruct one complete logical frame from a bounded stored prefix and payload.
[[nodiscard]] Result<std::uint64_t> read_compact_frame(const NativeFile& wal, std::uint64_t offset,
                                                       std::uint64_t limit, WalFrameImage& frame) {
    if (offset > limit || limit - offset < kCompactWalFrameHeaderBytes) {
        return page_error(ErrorCode::corruption, "truncated compact paged WAL frame header");
    }
    const auto bytes = std::span{frame};
    if (auto read = wal.read(offset, bytes.first<kCompactWalFrameHeaderBytes>()); !read) {
        return std::unexpected(std::move(read.error()));
    }
    const auto stored = compact_wal_frame_extent(bytes.subspan<kWalFramePrefixBytes, kPageHeaderBytes>());
    if (!stored || *stored > limit - offset) {
        return page_error(ErrorCode::corruption, "compact paged WAL frame exceeds its extent");
    }
    const auto payload = bytes.subspan(kCompactWalFrameHeaderBytes, *stored - kCompactWalFrameHeaderBytes);
    if (!payload.empty()) {
        if (auto read = wal.read(offset + kCompactWalFrameHeaderBytes, payload); !read) {
            return std::unexpected(std::move(read.error()));
        }
    }
    std::ranges::fill(bytes.subspan(*stored), std::byte{});
    return offset + *stored;
}

/// Bind the reconstructed frame to the exact offsets admitted during complete inspection.
[[nodiscard]] Result<void> read_located_compact_frame(const NativeFile& wal, const WalHeader& header,
                                                      const WalFrameLocations& locations,
                                                      std::uint64_t ordinal, WalFrameImage& frame) {
    if (ordinal >= header.frame_count || ordinal >= kCompactWalMaxFrames) {
        return page_error(ErrorCode::corruption, "compact paged WAL ordinal exceeds its extent");
    }
    const auto first = locations.compact_offsets[ordinal];
    const auto last = locations.compact_offsets[ordinal + 1];
    if (first < kWalHeaderBytes || last < kWalHeaderBytes ||
        last - kWalHeaderBytes > header.compact_frame_bytes) {
        return page_error(ErrorCode::corruption, "compact paged WAL frame lies outside the admitted stream");
    }
    const auto end =
        read_compact_frame(wal, locations.record_offset + first, locations.record_offset + last, frame);
    if (!end) {
        return std::unexpected(std::move(end.error()));
    }
    if (*end != locations.record_offset + last) {
        return page_error(ErrorCode::corruption, "compact paged WAL frame geometry changed");
    }
    return {};
}

/// Resolve the checked frame offset and decode its image against the target anchor.
[[nodiscard]] Result<PageHeader> read_frame(const NativeFile& wal, const WalHeader& header,
                                            const WalFrameLocations& locations, std::uint64_t ordinal,
                                            WalFrameImage& frame) {
    if (header.compact_frame_bytes != 0) {
        if (auto read = read_located_compact_frame(wal, header, locations, ordinal, frame); !read) {
            return std::unexpected(std::move(read.error()));
        }
        return decode_wal_frame(frame, header.target);
    }
    const auto offset = wal_frame_offset(ordinal);
    if (!offset) {
        return std::unexpected(offset.error());
    }
    if (auto read = wal.read(locations.record_offset + *offset, frame); !read) {
        return std::unexpected(std::move(read.error()));
    }
    return decode_wal_frame(frame, header.target);
}

/// Check page identity and birth against its qualified reference.
[[nodiscard]] bool matches(PageRef expected, const PageHeader& page, const Anchor& anchor) noexcept {
    return page.ref == expected && page.identity == anchor.identity;
}

/// All reached alignment bytes must be the canonical zero extension of that record.
[[nodiscard]] Result<void> check_wal_padding(const NativeFile& wal, std::uint64_t first,
                                             std::uint64_t observed, std::uint64_t padded_end) {
    const auto count = static_cast<std::size_t>(std::min(observed, padded_end) - first);
    if (count == 0) {
        return {};
    }
    std::array<std::byte, kPageBytes> scratch;
    const auto bytes = std::span{scratch}.first(count);
    if (auto read = wal.read(first, bytes); !read) {
        return read;
    }
    if (!std::ranges::all_of(bytes, [](std::byte value) { return value == std::byte{}; })) {
        return page_error(ErrorCode::corruption, "paged WAL padding is not canonical");
    }
    return {};
}

/// Classify a canonical prepared intent and its separately appended exact seal.
[[nodiscard]] Result<WalScan> inspect_tail_intent(const NativeFile& wal, std::uint64_t observed,
                                                  const WalHeader& header,
                                                  const WalHeaderImage& header_bytes) {
    const auto maximum = header.cow_intent() ? kTailIntentMetadataBytes : kTailIntentSealedBytes;
    if (observed > maximum) {
        return page_error(ErrorCode::corruption, "trailing bytes after paged tail intent");
    }
    if (observed < kTailIntentMetadataBytes) {
        return WalScan{WalState::incomplete, header};
    }
    WalFooterImage footer_bytes;
    if (auto read = wal.read(kWalHeaderBytes, footer_bytes); !read) {
        return std::unexpected(std::move(read.error()));
    }
    const auto footer = decode_wal_footer(footer_bytes);
    if (!footer) {
        return std::unexpected(footer.error());
    }
    if (footer->generation != header.target.generation || footer->frame_count != header.frame_count) {
        return page_error(ErrorCode::corruption, "paged tail intent footer does not bind its target");
    }
    if (header.cow_intent()) {
        return WalScan{WalState::cow_prepared, header, {}, {}, {}, footer->ordered_crc};
    }
    if (auto checked = check_wal_padding(wal, kTailIntentMetadataBytes, observed, kTailIntentPreparedBytes);
        !checked) {
        return std::unexpected(std::move(checked.error()));
    }
    if (observed < kTailIntentPreparedBytes) {
        return WalScan{WalState::incomplete, header};
    }
    const auto count = static_cast<std::size_t>(observed - kTailIntentPreparedBytes);
    if (count != 0) {
        TailCommitSealImage reached;
        const auto bytes = std::span{reached}.first(count);
        if (auto read = wal.read(kTailIntentPreparedBytes, bytes); !read) {
            return std::unexpected(std::move(read.error()));
        }
        const auto expected =
            encode_tail_commit_seal(header, header_bytes, footer_bytes, footer->ordered_crc);
        if (!std::ranges::equal(bytes, std::span{expected}.first(count))) {
            return page_error(ErrorCode::corruption,
                              "paged tail intent commit seal differs from its authority");
        }
    }
    const auto state = count == kTailCommitSealBytes ? WalState::intent_sealed : WalState::intent_prepared;
    return WalScan{state, header, {}, {}, {}, footer->ordered_crc};
}

/// Inspect a single record at a checked coordinate without lending its successor bytes.
[[nodiscard]] Result<WalScan> inspect_record(const NativeFile& wal, std::uint64_t observed,
                                             std::uint64_t start, std::uint64_t wal_quota,
                                             std::uint64_t remaining_logical, std::uint64_t file_quota,
                                             const WalScan* predecessor) {
    const auto available = observed - start;
    if (available < kWalHeaderBytes) {
        if (available > remaining_logical) {
            return std::unexpected(Error{ErrorCode::limit, "paged WAL exceeds recovery extent quota"});
        }
        if (predecessor) {
            const auto cap = std::min(wal_quota, kRetainedWalBytes);
            if (remaining_logical < kWalHeaderBytes + kWalFrameBytes + kWalFooterBytes || start > cap ||
                cap - start < kPageBytes) {
                return page_error(ErrorCode::limit, "retained paged WAL suffix has no remaining capacity");
            }
            WalHeaderImage partial;
            const auto received = std::span{partial}.first(static_cast<std::size_t>(available));
            if (auto read = wal.read(start, received); !read) {
                return std::unexpected(std::move(read.error()));
            }
            const auto maximum_frames =
                (remaining_logical - kWalHeaderBytes - kWalFooterBytes) / kWalFrameBytes;
            if (!matches_retained_wal_prefix(received, predecessor->header->target,
                                             predecessor->header->publication, maximum_frames)) {
                return page_error(ErrorCode::corruption,
                                  "retained paged WAL short suffix differs from its base");
            }
        }
        return WalScan{WalState::incomplete, std::nullopt};
    }

    WalHeaderImage header_bytes;
    if (auto read = wal.read(start, header_bytes); !read) {
        return std::unexpected(std::move(read.error()));
    }
    const auto header = decode_wal_header(header_bytes);
    if (!header) {
        return std::unexpected(header.error());
    }
    if (predecessor && (header->publication != predecessor->header->publication ||
                        header->base != predecessor->header->target)) {
        return page_error(ErrorCode::corruption,
                          "retained paged WAL successor does not bind its predecessor");
    }
    const auto logical_end = wal_extent(header->frame_count);
    if (!logical_end) {
        return std::unexpected(logical_end.error());
    }
    const auto end = wal_stored_extent(*header);
    if (!end) {
        return std::unexpected(end.error());
    }
    const auto main_end = main_extent(header->target.high_water);
    if (!main_end) {
        return std::unexpected(main_end.error());
    }
    if (*logical_end > remaining_logical || *main_end > file_quota) {
        return std::unexpected(Error{ErrorCode::limit, "paged WAL exceeds recovery extent quota"});
    }
    if (header->metadata_intent()) {
        if (start != 0) {
            return page_error(ErrorCode::corruption, "paged tail intent cannot follow another WAL record");
        }
        return inspect_tail_intent(wal, observed, *header, header_bytes);
    }
    if (header->retained_prefix()) {
        const auto cap = std::min(wal_quota, kRetainedWalBytes);
        if (observed > cap || start > cap || retained_wal_extent(*end) > cap - start) {
            return page_error(ErrorCode::limit, "retained paged WAL exceeds physical extent quota");
        }
    }
    if (available < *end) {
        return WalScan{WalState::incomplete, *header};
    }
    if (!header->retained_prefix() && available != *end) {
        return std::unexpected(Error{ErrorCode::corruption, "trailing bytes after paged WAL footer"});
    }

    auto ordered_crc = detail::storage_crc32c(header_bytes);
    std::uint64_t previous = 0;
    auto covered_tail = header->base.high_water;
    bool found_root = false;
    std::optional<RootSet> retained_roots;
    WalFrameLocations locations;
    locations.record_offset = start;
    const auto inspect_frame = [&](std::span<const std::byte, kWalFrameBytes> frame) -> Result<void> {
        auto page = decode_wal_frame(frame, header->target);
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        if (page->ref.id <= previous) {
            return std::unexpected(Error{ErrorCode::corruption, "paged WAL frames are not strictly ordered"});
        }
        previous = page->ref.id;
        const auto reserve = page->kind == PageKind::reserve;
        if (header->deferred_home() &&
            (reserve || (page->kind == PageKind::root_set) != (page->ref == header->target.root))) {
            return page_error(ErrorCode::corruption, "deferred paged WAL contains an invalid fresh role");
        }
        if (page->ref.id > header->base.high_water) {
            if (page->ref.id != covered_tail + 1) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged WAL leaves a gap in the new extent"});
            }
            covered_tail = page->ref.id;
            if (reserve) {
                if (locations.reserve_count == locations.reserve_ids.size()) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "paged WAL has too many new credits"});
                }
                locations.reserve_ids[locations.reserve_count++] = page->ref.id;
            }
        } else {
            if (locations.reused_count == locations.reused_ids.size()) {
                return std::unexpected(Error{ErrorCode::corruption, "paged WAL consumes too many credits"});
            }
            locations.reused_ids[locations.reused_count++] = page->ref.id;
            if (reserve) {
                locations.reclaimed_ids[locations.reclaimed_count++] = page->ref.id;
            }
        }
        if (page->ref.id == header->target.root.id) {
            if (page->ref.birth != header->target.root.birth || page->kind != PageKind::root_set) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged WAL target frame is not its RootSet"});
            }
            if (header->retained_prefix()) {
                auto roots = decode_checked_root_set(frame.last<kPageBytes>(), *page, header->target);
                if (!roots) {
                    return std::unexpected(std::move(roots.error()));
                }
                const Anchor previous_anchor{header->target.generation - 1, roots->previous_high_water,
                                             header->target.identity, roots->previous_root,
                                             roots->previous_mode};
                if (previous_anchor != header->base || !roots->reusable.is_null() ||
                    !roots->retirement.is_null() || (header->deferred_home() && roots->credit_count != 0)) {
                    return page_error(ErrorCode::corruption,
                                      "retained paged WAL RootSet differs from its base");
                }
                retained_roots = std::move(*roots);
            }
            found_root = true;
        }
        ordered_crc = append_checked_wal_frame_crc(ordered_crc, frame.first<kWalFramePrefixBytes>());
        return {};
    };

    if (header->compact_frame_bytes != 0) {
        WalFrameImage frame;
        auto offset = static_cast<std::uint64_t>(kWalHeaderBytes);
        const auto limit = *end - kWalFooterBytes;
        locations.compact_offsets.front() = offset;
        for (std::uint64_t ordinal = 0; ordinal < header->frame_count; ++ordinal) {
            const auto next = read_compact_frame(wal, start + offset, start + limit, frame);
            if (!next) {
                return std::unexpected(std::move(next.error()));
            }
            if (auto inspected = inspect_frame(frame); !inspected) {
                return std::unexpected(std::move(inspected.error()));
            }
            offset = *next - start;
            locations.compact_offsets[ordinal + 1] = offset;
        }
        if (offset != limit) {
            return page_error(ErrorCode::corruption, "compact paged WAL frame extent differs from header");
        }
    } else {
        if (auto inspected = detail::inspect_wal_frame_batches<kWalFrameBytes>(
                wal, start + kWalHeaderBytes, header->frame_count, inspect_frame);
            !inspected) {
            return std::unexpected(std::move(inspected.error()));
        }
    }
    if (covered_tail != header->target.high_water || !found_root) {
        return std::unexpected(Error{ErrorCode::corruption, "paged WAL lacks required target frames"});
    }

    WalFooterImage footer_bytes;
    if (auto read = wal.read(start + *end - kWalFooterBytes, footer_bytes); !read) {
        return std::unexpected(std::move(read.error()));
    }
    const auto footer = decode_wal_footer(footer_bytes);
    if (!footer) {
        return std::unexpected(footer.error());
    }
    if (footer->generation != header->target.generation || footer->frame_count != header->frame_count ||
        footer->ordered_crc != ordered_crc) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged WAL footer does not bind the transaction"});
    }
    if (header->retained_prefix() &&
        (!locations.reserved().empty() || !locations.reclaimed().empty() || locations.reused_count > 1 ||
         (locations.reused_count == 1 && locations.reused_ids.front() != header->target.root.id))) {
        return page_error(ErrorCode::corruption, "retained paged WAL changes ordinary allocation credits");
    }
    if (predecessor) {
        if (!predecessor->retained_roots || !retained_roots) {
            return page_error(ErrorCode::corruption, "retained paged WAL is missing a checked RootSet");
        }
        const auto& prior = *predecessor->retained_roots;
        const auto& target = *retained_roots;
        if (target.credit_count != prior.credit_count || target.credits != prior.credits ||
            (locations.reused_count == 1 && locations.reused_ids.front() != prior.previous_root.id)) {
            return page_error(ErrorCode::corruption,
                              "retained paged WAL RootSet changes allocation authority");
        }
    }
    return WalScan{WalState::complete, *header, locations, std::move(retained_roots),
                   predecessor ? predecessor->retained_roots : std::nullopt};
}

} // namespace

/// Inspect the ordinary record or a bounded exact chain, keeping its newest complete record.
Result<WalScan> inspect_wal(const NativeFile& wal, std::uint64_t wal_quota, std::uint64_t file_quota) try {
    const auto observed = wal.size();
    if (!observed) {
        return std::unexpected(observed.error());
    }
    if (*observed == 0) {
        return WalScan{WalState::empty, std::nullopt};
    }
    const auto cap = std::min(wal_quota, kRetainedWalBytes);
    auto remaining = wal_quota;
    auto first = std::uint64_t{0};
    std::optional<WalScan> previous;
    std::vector<DeferredWalRecord> deferred;
    for (std::size_t index = 0; index < kRetainedWalRecords; ++index) {
        const auto* predecessor = previous ? &*previous : nullptr;
        auto record = inspect_record(wal, *observed, first, wal_quota, remaining, file_quota, predecessor);
        if (!record) {
            return record;
        }
        if (record->state == WalState::incomplete) {
            if (previous) {
                previous->deferred_records = std::move(deferred);
                return std::move(*previous);
            }
            return record;
        }
        if (!record->header->retained_prefix()) {
            return record;
        }
        const auto logical = wal_extent(record->header->frame_count);
        const auto stored = wal_stored_extent(*record->header);
        if (!logical || !stored || *logical > std::min(remaining, cap)) {
            return page_error(ErrorCode::limit, "retained paged WAL exceeds logical extent quota");
        }
        const auto next = first + retained_wal_extent(*stored);
        if (auto checked = check_wal_padding(wal, first + *stored, *observed, next); !checked) {
            return std::unexpected(std::move(checked.error()));
        }
        if (record->header->deferred_home()) {
            deferred.push_back({*record->header, record->locations});
        }
        if (*observed <= next) {
            record->deferred_records = std::move(deferred);
            return record;
        }
        // Every complete prefix is bounded before inspecting its successor's first frame.
        // Include full logical page bytes even when physical framing was compact.
        remaining = std::min(remaining, cap) - *logical;
        first = next;
        previous = std::move(*record);
    }
    return page_error(ErrorCode::corruption, "retained paged WAL record count exceeds its bound");
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "insufficient memory for deferred paged WAL records");
}

/// Check root bounds, then verify the exact page identity and birth after reading.
Result<PageHeader> read_main_page(const NativeFile& main, const Anchor& anchor, PageRef ref,
                                  std::span<std::byte, kPageBytes> image) {
    if (!valid_ref(anchor, ref)) {
        return std::unexpected(Error{ErrorCode::corruption, "paged reference is outside its committed root"});
    }
    const auto offset = page_offset(ref.id);
    if (!offset) {
        return std::unexpected(offset.error());
    }
    if (auto read = main.read(*offset, image); !read) {
        return std::unexpected(std::move(read.error()));
    }
    return decode_main_page(anchor, ref, image);
}

Result<PageHeader> decode_main_page(const Anchor& anchor, PageRef ref,
                                    std::span<const std::byte, kPageBytes> image) {
    const auto decoded = decode_page(image);
    if (!decoded) {
        return std::unexpected(decoded.error());
    }
    if (!matches(ref, *decoded, anchor)) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged page identity or birth differs from reference"});
    }
    return decoded;
}

/// Locate reused frames by lookup and appended frames from contiguous tail coordinates.
Result<std::optional<std::uint64_t>> wal_overlay_frame(const WalHeader& header,
                                                       const WalFrameLocations& locations, PageRef ref) {
    if (!valid_ref(header.target, ref)) {
        return std::unexpected(Error{ErrorCode::corruption, "paged reference is outside the redo target"});
    }
    if (locations.reused_count > locations.reused_ids.size() || locations.reused_count > header.frame_count) {
        return std::unexpected(Error{ErrorCode::corruption, "paged redo prefix exceeds framed extent"});
    }

    const auto target_born = ref.birth == header.target.generation;
    if (ref.id > header.base.high_water) {
        const auto tail_ordinal = ref.id - header.base.high_water - 1;
        if (!target_born || tail_ordinal >= header.frame_count - locations.reused_count) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged tail reference has no matching frame"});
        }
        return locations.reused_count + tail_ordinal;
    }

    const auto reused = locations.reused();
    const auto position = std::ranges::lower_bound(reused, ref.id);
    const auto framed = position != reused.end() && *position == ref.id;
    if (target_born != framed) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged redo reference has the wrong incarnation"});
    }
    if (!framed) {
        return std::nullopt;
    }
    return static_cast<std::uint64_t>(position - reused.begin());
}

/// Read the matching WAL image when present or resolve the page from main storage.
Result<PageHeader> read_wal_overlay_page(const NativeFile& main, const NativeFile& wal,
                                         const WalHeader& header, const WalFrameLocations& locations,
                                         PageRef ref, std::span<std::byte, kPageBytes> image) {
    const auto ordinal = wal_overlay_frame(header, locations, ref);
    if (!ordinal) {
        return std::unexpected(ordinal.error());
    }
    if (!*ordinal) {
        return read_main_page(main, header.base, ref, image);
    }
    WalFrameImage frame;
    const auto page = read_frame(wal, header, locations, **ordinal, frame);
    if (!page) {
        return std::unexpected(page.error());
    }
    if (!matches(ref, *page, header.target)) {
        return std::unexpected(Error{ErrorCode::corruption, "paged redo frame differs from reference"});
    }
    std::ranges::copy(std::span{frame}.last<kPageBytes>(), image.begin());
    return page;
}

/// Write admitted redo images in order at their checked physical offsets.
Result<void> apply_wal_frames(NativeFile& main, const NativeFile& wal, const WalHeader& header,
                              const WalFrameLocations& locations, std::span<std::byte> transport) {
    if (!transport.empty() && transport.size() != kLargeStagedCommitFrames * kWalFrameBytes) {
        return page_error(ErrorCode::invalid_argument, "invalid paged redo transport window");
    }
    std::uint64_t ordinal = 0;
    const auto destination = [&](std::span<const std::byte, kWalFrameBytes> frame) -> Result<std::uint64_t> {
        auto page = decode_wal_frame(frame, header.target);
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        if (page->ref.id != wal_frame_id(header, locations, ordinal)) {
            return page_error(ErrorCode::corruption, "paged redo frame differs from admitted destination");
        }
        return page_offset(page->ref.id);
    };
    const auto apply_batch = [&](std::span<const std::byte> frames) -> Result<void> {
        static_assert(kLargeStagedCommitFrames <= NativeFile::kMaxWriteSlices);
        std::array<std::span<const std::byte>, kLargeStagedCommitFrames> slices;
        std::size_t count = 0;
        std::uint64_t start = 0;
        const auto flush = [&]() -> Result<void> {
            if (count == 0) {
                return {};
            }
            const auto run = std::span{slices}.first(std::exchange(count, 0));
            return run.size() == 1 ? main.write(start, run.front()) : main.write_slices(start, run);
        };
        try {
            for (std::size_t position = 0; position < frames.size(); position += kWalFrameBytes) {
                const auto frame = frames.subspan(position).first<kWalFrameBytes>();
                auto offset = destination(frame);
                if (!offset) {
                    if (auto written = flush(); !written) {
                        return written;
                    }
                    return std::unexpected(std::move(offset.error()));
                }
                // Every checked page ends in the signed file domain, including the end of this run.
                if (count != 0 && *offset != start + count * kPageBytes) {
                    if (auto written = flush(); !written) {
                        return written;
                    }
                }
                if (count == 0) {
                    start = *offset;
                }
                slices[count++] = frame.last<kPageBytes>();
                ++ordinal;
            }
        } catch (const std::bad_alloc&) {
            // Preserve the installed prefix even when constructing a later diagnostic fails.
            if (auto written = flush(); !written) {
                return written;
            }
            throw;
        }
        return flush();
    };
    if (header.compact_frame_bytes != 0) {
        WalFrameImage frame;
        while (ordinal < header.frame_count) {
            if (auto read = read_located_compact_frame(wal, header, locations, ordinal, frame); !read) {
                return read;
            }
            if (auto applied = apply_batch(frame); !applied) {
                return applied;
            }
        }
        return {};
    }
    if (!transport.empty()) {
        return detail::visit_wal_frame_batches_with_scratch<kWalFrameBytes>(
            wal, locations.record_offset + kWalHeaderBytes, header.frame_count, apply_batch, transport);
    }
    return detail::visit_wal_frame_batches<kWalFrameBytes>(wal, locations.record_offset + kWalHeaderBytes,
                                                           header.frame_count, apply_batch);
}

} // namespace glifistore::storage::paged
