// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/epochs.hpp"
#include "storage/paged/rows.hpp"
#include "storage/paged/wire.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>

namespace glifistore::storage::paged {

struct Limits {
    std::uint64_t main_bytes = kMaxFileOffset;
    std::uint64_t wal_bytes = std::uint64_t{1} << 30;
    std::size_t cache_frames = 64;
    std::size_t cache_pins = 256;
    std::size_t snapshot_epochs = kMaxRootEpochs;
};

/// A serialized owner of append-only page images in a private, unlinked file.
/// Commit borrows this owner synchronously. An append changes size only on success.
class StagedPageImages {
  public:
    [[nodiscard]] static Result<StagedPageImages> create(std::uint64_t max_pages);

    StagedPageImages(StagedPageImages&&) noexcept;
    StagedPageImages& operator=(StagedPageImages&&) noexcept;
    StagedPageImages(const StagedPageImages&) = delete;
    StagedPageImages& operator=(const StagedPageImages&) = delete;
    ~StagedPageImages();

    [[nodiscard]] Result<void> append(const PageImage& image);
    /// Transfer an already encoded contiguous sequence as one logical append.
    /// All its ordinals become visible only on complete transfer.
    [[nodiscard]] Result<void> append(std::span<const PageImage> images);
    /// Place one late-prepared image before the disk tail without rewriting that tail.
    [[nodiscard]] Result<void> prepend(const PageImage& image);
    [[nodiscard]] std::uint64_t size() const noexcept;

  private:
    friend class File;
    friend class ReclamationCensus;
    struct Impl;

    explicit StagedPageImages(std::unique_ptr<Impl> impl) noexcept;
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

/// Internal, exclusively open paged owner. Callers serialize all operations on one handle.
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
    /// Open an existing V3 file, or use the supplied identity to create a definitely absent main.
    /// Open an existing owner or use the native random source for a new file.
    [[nodiscard]] static Result<std::unique_ptr<File>> open_or_create(const std::filesystem::path& path);

    [[nodiscard]] static Result<std::unique_ptr<File>> open_or_create(const std::filesystem::path& path,
                                                                      Identity identity, Limits limits = {});

    /// Return the immutable limits admitted when this owner was opened.
    [[nodiscard]] Limits limits() const noexcept;
    [[nodiscard]] Result<Anchor> anchor() const;
    [[nodiscard]] Result<RootSet> root_set() const;
    /// Return the next RootSet reference when the retired address is currently eligible.
    [[nodiscard]] std::optional<PageRef> reusable_root_destination() const noexcept;
    /// Certify currently unreachable addresses and publish them as durable Reserve credits.
    [[nodiscard]] Result<std::size_t> reclaim_pages();
    /// Acquire this file's current immutable root and activate bounded epoch ownership.
    [[nodiscard]] Result<std::shared_ptr<const RootEpoch>> pin_root_epoch();
    /// Borrow the current root owner. Requires a healthy file, active epoch ownership and serialization.
    /// The caller captures its own strong copy before releasing serialization.
    [[nodiscard]] const std::shared_ptr<const RootEpoch>& published_epoch_for_writer() const noexcept;
    /// Validate the epoch's exact registry while the caller serializes the file owner.
    [[nodiscard]] bool owns_epoch(const RootEpoch& epoch) const noexcept;
    /// Validate the registered epoch control block under the same serialization.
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
    /// Pins an immutable page through the owner's bounded clean cache.
    [[nodiscard]] Result<PagePin> pin_page(PageRef ref, PageKind kind);
    /// Ordered images cover the complete new tail and can consume durable Reserve credits.
    /// A consumed credit loses its old cache entry while outstanding pins retain their bytes.
    /// Submitted images must remain immutable until the synchronous call returns.
    [[nodiscard]] Result<void> commit(const Anchor& target, std::span<const PageImage> images);
    [[nodiscard]] Result<void> commit(const Anchor& target, const StagedPageImages& images);

  private:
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
