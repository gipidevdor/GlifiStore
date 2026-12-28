// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/commit_metrics.hpp"
#include "storage/paged/epochs.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/rows.hpp"
#include "storage/paged/wire.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <span>

namespace glifistore::storage::paged {

#ifdef GLIFISTORE_VFS_FAULT_TESTING
namespace backup_testing {

/// One fault-owner thread lends a static stop function for the next installed backup only.
inline thread_local void (*after_link)() noexcept = nullptr;

} // namespace backup_testing
#endif

struct Limits {
    std::uint64_t main_bytes = kMaxFileOffset;
    std::uint64_t wal_bytes = std::uint64_t{1} << 30;
    std::size_t cache_frames = 64;
    std::size_t cache_pins = 256;
    std::size_t snapshot_epochs = kMaxRootEpochs;
    /// Amortize retirement across a bounded prefix of fully installed small alternating records.
    bool retain_small_redo = false;
    /// Use a prepared intent and separately synchronized seal for large, fresh tails.
    bool enable_tail_intent = false;
    /// Dispatch threshold of this internal owner (the wire has no minimum dispatch threshold).
    std::uint64_t tail_intent_min_frames = kTailIntentMinFrames;
    /// Publish an admitted strictly fresh tail using only a checked provisional intent.
    bool enable_cow_commit = false;
    /// Internal dispatch threshold for the COW metadata intent (the wire admits any positive extent).
    std::uint64_t cow_commit_min_frames = 1;
    /// Defer home synchronization for bounded fresh redo, or retirement for fully synchronized fallback.
    bool enable_deferred_checkpoint = false;
    /// Automatic large fresh-tail COW is selected by the native public owner, not the low-level default.
    bool enable_large_cow_commit = false;
    /// Automatically select checked bounded checkpoint prefixes for small eligible public writes.
    bool enable_small_deferred_commit = false;
    /// Minimum generation distance between sparse releases on explicit checkpoints.
    /// Zero disables scheduling. The first interval counts from generation zero on each open.
    std::uint64_t checkpoint_release_interval = 0;
    /// Observe only acknowledged publications on this serialized file owner.
    bool collect_commit_metrics = false;
    static constexpr std::uint64_t kLargeCowCommitMinFrames = 4096;

    /// Use the explicit wider COW preference first; automatic selection never overrides sealed intent.
    [[nodiscard]] std::optional<std::uint64_t> cow_frame_threshold() const noexcept {
        if (enable_cow_commit) {
            return cow_commit_min_frames;
        }
        if (enable_large_cow_commit && !enable_tail_intent) {
            return kLargeCowCommitMinFrames;
        }
        return std::nullopt;
    }

    /// Preserve explicit transport preferences while admitting automatic bounded prefixes.
    [[nodiscard]] bool defer_small_checkpoint() const noexcept {
        return enable_deferred_checkpoint || (enable_small_deferred_commit && !retain_small_redo &&
                                              !enable_tail_intent && !enable_cow_commit);
    }

    /// Full logical and page-aligned physical admission even without compact storage.
    [[nodiscard]] std::uint64_t deferred_frame_limit() const noexcept {
        const auto cap = std::min(wal_bytes, kRetainedWalBytes);
        const auto aligned = cap - cap % kPageBytes;
        constexpr auto framing = kWalHeaderBytes + kWalFooterBytes;
        return defer_small_checkpoint() && aligned >= framing ? (aligned - framing) / kWalFrameBytes : 0;
    }
};

/// A serialized owner of append-only page images in a private, unlinked file.
/// Commit borrows this owner synchronously. An append changes size only on success.
class StagedPageImages {
  public:
    static constexpr std::size_t kResidentTailPages = 64;

    [[nodiscard]] static Result<StagedPageImages> create(std::uint64_t max_pages);

    StagedPageImages(StagedPageImages&&) noexcept;
    StagedPageImages& operator=(StagedPageImages&&) noexcept;
    StagedPageImages(const StagedPageImages&) = delete;
    StagedPageImages& operator=(const StagedPageImages&) = delete;
    ~StagedPageImages();

    [[nodiscard]] Result<void> append(const PageImage& image);
    /// Retain an already encoded contiguous sequence as one logical append.
    /// All its ordinals become visible only on complete retention.
    [[nodiscard]] Result<void> append(std::span<const PageImage> images);
    /// Optionally acquire a bounded resident tail for subsequent appends.
    void try_buffer_appends() noexcept;
    /// Place one late-prepared image before the disk tail without rewriting that tail.
    [[nodiscard]] Result<void> prepend(const PageImage& image);
    [[nodiscard]] std::uint64_t size() const noexcept;

  private:
    friend class File;
    friend class ReclamationCensus;
    struct Impl;

    explicit StagedPageImages(std::unique_ptr<Impl> impl) noexcept;
    [[nodiscard]] std::span<const PageImage> resident_window(std::uint64_t ordinal,
                                                             std::size_t count) const noexcept;
    [[nodiscard]] Result<void> read(std::uint64_t ordinal, std::span<std::byte> bytes) const;

    std::unique_ptr<Impl> impl_;
};

/// A move-only owner of one checked immutable page image. The borrowed view
/// expires with the pin. Pins may outlive File and be released on other threads.
class PagePin {
  public:
    PagePin(PagePin&&) noexcept = default;
    PagePin& operator=(PagePin&& other) noexcept;
    PagePin(const PagePin&) = delete;
    PagePin& operator=(const PagePin&) = delete;
    ~PagePin();

    /// Borrow the immutable image through this live pin.
    [[nodiscard]] std::span<const std::byte> bytes() const& noexcept;
    std::span<const std::byte> bytes() const&& = delete;

  private:
    friend class File;
    struct Budget;

    PagePin(std::shared_ptr<const PageImage> image, std::shared_ptr<Budget> budget) noexcept;
    void release() noexcept;

    std::shared_ptr<const PageImage> image_;
    std::shared_ptr<Budget> budget_;
};

/// Internal, exclusively open paged owner. Callers serialize mutations and cache operations.
/// Under shared read authority excluding those operations, anchor, epoch ownership checks and
/// snapshot reads may overlap using disjoint caller scratch and retained immutable epochs.
class File {
    struct Impl;

    class ConstructionToken {
        friend class File;
        ConstructionToken() = default;
    };

  public:
    explicit File(ConstructionToken, std::unique_ptr<Impl> impl) noexcept;
    ~File();
    File(const File&) = delete;
    File& operator=(const File&) = delete;

    /// The caller reserves the main and WAL names in the destination namespace.
    [[nodiscard]] static Result<std::unique_ptr<File>> create(const std::filesystem::path& path,
                                                              Identity identity, Limits limits = {});
    [[nodiscard]] static Result<std::unique_ptr<File>> open(const std::filesystem::path& path,
                                                            Limits limits = {});
    /// Open an existing owner or use the native random source for a new file.
    [[nodiscard]] static Result<std::unique_ptr<File>> open_or_create(const std::filesystem::path& path);
    [[nodiscard]] static Result<std::unique_ptr<File>>
    open_or_create_with_limits(const std::filesystem::path& path, Limits limits);

    /// Open an existing V3 file, or use the supplied identity to create a definitely absent main.
    [[nodiscard]] static Result<std::unique_ptr<File>> open_or_create(const std::filesystem::path& path,
                                                                      Identity identity, Limits limits = {});

    /// Return the immutable limits admitted when this owner was opened.
    [[nodiscard]] Limits limits() const noexcept;
    [[nodiscard]] Result<Anchor> anchor() const;

    /// Caller holds writer authority. The returned receipt has no on-disk lifetime.
    /// Forced prefix retirement is part of publication and includes its own file sync waits.
    [[nodiscard]] std::optional<CommitMetrics> last_commit_metrics() const noexcept;
    [[nodiscard]] Result<RootSet> root_set() const;
    /// Keep sole writer authority. A supplied exclusive gate is released after a nonempty
    /// boundary passes, even if the private walk then fails. The caller handles reacquisition.
    [[nodiscard]] Result<void>
    verify_reachable_content(std::unique_lock<std::shared_mutex>* read_gate = nullptr) const;
    /// Keep writer ownership throughout. A supplied exclusive gate is released after source settlement.
    /// Without a gate the direct caller retains exclusive file authority throughout.
    [[nodiscard]] Result<void> backup_to(const std::filesystem::path& destination,
                                         std::unique_lock<std::shared_mutex>* read_gate = nullptr);
    /// Under exclusive file authority, settle deferred home and durable redo retirement obligations.
    /// A failed retirement is retryable without changing any acknowledged generation.
    [[nodiscard]] Result<void> checkpoint();
    /// Borrow the outstanding physical record count under continuous writer ownership.
    /// A failed retirement preserves its count through the final WAL barrier.
    [[nodiscard]] std::size_t checkpoint_records_for_writer() const noexcept;
    /// Keep sole writer authority throughout. Conditional callers can lend an owned exclusive
    /// gate. It stays released once durable home permits WAL truncation, even on a retryable error.
    /// Without a gate the caller retains exclusive authority throughout.
    [[nodiscard]] Result<void> settle_checkpoint(std::unique_lock<std::shared_mutex>* read_gate = nullptr);
    /// Return the next RootSet reference when the retired address is currently eligible.
    [[nodiscard]] std::optional<PageRef> reusable_root_destination() const noexcept;
    /// Settle checkpoints and deallocate absent physical ranges under exclusive maintenance authority.
    [[nodiscard]] Result<std::size_t> release_unreachable_space();
    /// Certify currently unreachable addresses and publish them as durable Reserve credits.
    [[nodiscard]] Result<std::size_t> reclaim_pages();
    /// Acquire this file's current immutable root and activate bounded epoch ownership.
    [[nodiscard]] Result<std::shared_ptr<const RootEpoch>> pin_root_epoch();
    /// Borrow the current root owner. Requires a healthy file, active epoch ownership and serialization.
    /// The caller captures its own strong copy before releasing serialization.
    [[nodiscard]] const std::shared_ptr<const RootEpoch>& published_epoch_for_writer() const noexcept;
    /// Validate the epoch's exact registry while the caller holds file read or exclusive authority.
    [[nodiscard]] bool owns_epoch(const RootEpoch& epoch) const noexcept;
    /// Validate the registered epoch control block under the same authority.
    [[nodiscard]] bool owns_epoch_owner(const std::shared_ptr<const RootEpoch>& epoch) const noexcept;
    /// Copies one checked page. A rejected call leaves the destination untouched.
    [[nodiscard]] Result<void> read_page(PageRef ref, PageKind kind, std::span<std::byte> destination) const;
    /// Copy a reached page or the epoch's own RootSet. Failure leaves destination untouched.
    [[nodiscard]] Result<void> read_snapshot_page(const RootEpoch& epoch, PageRef ref, PageKind kind,
                                                  std::span<std::byte> destination) const;
    /// Fill a private scratch page and borrow its checked row view until its bytes change.
    /// A rejected call may overwrite scratch and returns no view.
    [[nodiscard]] Result<RowPageView> read_row_page(PageRef ref, std::uint64_t table,
                                                    std::uint64_t schema_version, PageImage& scratch) const;
    /// Fault one row page into private scratch under a retained epoch from this owner.
    [[nodiscard]] Result<RowPageView> read_snapshot_row_page(const RootEpoch& epoch, PageRef ref,
                                                             std::uint64_t table,
                                                             std::uint64_t schema_version,
                                                             PageImage& scratch) const;
    /// Fault and check one directory page under the retained epoch. Scratch may change on rejection.
    [[nodiscard]] Result<RowDirectoryView> read_snapshot_row_directory(const RootEpoch& epoch, PageRef ref,
                                                                       std::uint64_t table,
                                                                       PageImage& scratch) const;
    /// Validate the index envelope and node once. External keys use the caller's checked reader.
    [[nodiscard]] Result<PrimaryIndexView>
    read_snapshot_primary_index(const RootEpoch& epoch, PageRef ref, PrimaryIndexBinding binding,
                                PageImage& scratch, const PrimaryIndexPageReader& reader) const;
    /// Validate the index envelope and owner once in caller-owned private scratch.
    [[nodiscard]] Result<OverflowIndexView> read_snapshot_overflow_index(const RootEpoch& epoch, PageRef ref,
                                                                         OverflowOwner owner,
                                                                         PageImage& scratch) const;
    /// Borrow the checked bytes of one reached overflow chunk until scratch is reused.
    [[nodiscard]] Result<std::span<const std::byte>>
    read_snapshot_overflow_chunk(const RootEpoch& epoch, PageRef ref, OverflowOwner owner,
                                 std::uint32_t ordinal, PageImage& scratch) const;
    /// Copy the requested prefix from an exact retained index with bounded private native read-ahead.
    /// Page admission is synchronous and invoked once per reached chunk. Failure can change private output.
    [[nodiscard]] Result<void>
    read_snapshot_overflow_into(const RootEpoch& epoch, const OverflowIndexView& index,
                                std::span<std::byte> output, std::uint64_t available_pages,
                                const std::function<Result<void>(PageRef, std::size_t)>& admission) const;
    /// Pins an immutable page through the owner's bounded clean cache.
    [[nodiscard]] Result<PagePin> pin_page(PageRef ref, PageKind kind);
    /// Ordered images cover the complete new tail and can consume durable Reserve credits.
    /// A consumed credit loses its old cache entry while outstanding pins retain their bytes.
    /// Submitted images must remain immutable until the synchronous call returns.
    /// An optional exclusively held read gate may lend access to immutable retained epochs
    /// during the checked transport. The caller retains independent exclusive writer authority.
    [[nodiscard]] Result<void> commit(const Anchor& target, std::span<const PageImage> images,
                                      std::unique_lock<std::shared_mutex>* read_gate = nullptr);
    [[nodiscard]] Result<void> commit(const Anchor& target, const StagedPageImages& images,
                                      std::unique_lock<std::shared_mutex>* read_gate = nullptr);
    /// A solely owned private plan releases its source after the last checked transfer, before
    /// the following durable barrier. Definite pre-arm rejection leaves the source available.
    [[nodiscard]] Result<void> commit(const Anchor& target, StagedPageImages&& images,
                                      std::unique_lock<std::shared_mutex>* read_gate = nullptr);

  private:
    /// Only a scheduled checkpoint has already settled redo and can omit still-synchronized holes.
    [[nodiscard]] Result<std::size_t> release_ranges(bool checkpoint_settled);
    [[nodiscard]] Result<void> commit_staged(const Anchor& target, const StagedPageImages& images,
                                             std::unique_lock<std::shared_mutex>* read_gate,
                                             StagedPageImages* consuming);
    [[nodiscard]] Result<Anchor> admit_page_read(PageRef ref, PageKind kind, std::size_t extent) const;
    [[nodiscard]] Result<void> admit_snapshot_read(const RootEpoch& epoch, PageRef ref, PageKind kind,
                                                   std::size_t extent) const;
    [[nodiscard]] Result<RowPageView> read_owned_row_page(const Anchor& owner, PageRef ref,
                                                          std::uint64_t table, std::uint64_t schema_version,
                                                          PageImage& scratch) const;
    [[nodiscard]] static Result<std::unique_ptr<File>>
    open_impl(const std::filesystem::path& path, Limits limits, std::optional<Identity> create_identity);

    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage::paged
