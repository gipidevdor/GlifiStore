// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>

namespace glifistore::storage::paged {

struct Limits {
    std::uint64_t main_bytes = kMaxFileOffset;
    std::uint64_t wal_bytes = std::uint64_t{1} << 30;
    std::size_t cache_frames = 64;
    std::size_t cache_pins = 256;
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

    [[nodiscard]] std::span<const std::byte> bytes() const noexcept;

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

    [[nodiscard]] Result<Anchor> anchor() const;
    [[nodiscard]] Result<RootSet> root_set() const;
    /// Copies one checked page. A rejected call leaves the destination untouched.
    [[nodiscard]] Result<void> read_page(PageRef ref, PageKind kind, std::span<std::byte> destination) const;
    /// Pins an immutable page through the owner's bounded clean cache.
    [[nodiscard]] Result<PagePin> pin_page(PageRef ref, PageKind kind);
    /// Ordered images cover the complete new tail and can consume durable Reserve credits.
    /// A consumed credit loses its old cache entry while outstanding pins retain their bytes.
    /// Submitted images must remain immutable until the synchronous call returns.
    [[nodiscard]] Result<void> commit(const Anchor& target, std::span<const PageImage> images);

  private:
    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage::paged
