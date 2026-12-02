// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

namespace glifistore::storage {

using PageId = std::uint64_t;

/// Independent Foundation pager; mutable page writes are not yet protected by the transaction WAL.
/// Methods require external serialization. Page ids begin at one; zero is never allocated.
class PageFile {
    struct Impl;

    class ConstructionToken {
        friend class PageFile;
        ConstructionToken() = default;

      public:
        ConstructionToken(const ConstructionToken&) = default;
    };

  public:
    explicit PageFile(ConstructionToken, std::unique_ptr<Impl> impl);
    ~PageFile();
    PageFile(const PageFile&) = delete;
    PageFile& operator=(const PageFile&) = delete;

    /// Existing files must match both requested settings; supported page sizes are 4/8/16/32 KiB.
    [[nodiscard]] static Result<std::shared_ptr<PageFile>>
    open(const std::filesystem::path& path, std::uint32_t page_bytes = 16384, std::uint64_t max_pages = 4096);
    /// Persists a zeroed page and the allocation map before returning its id.
    [[nodiscard]] Result<PageId> allocate();
    /// Caller must first invalidate this id in every buffer pool using this file.
    [[nodiscard]] Result<void> deallocate(PageId id);
    [[nodiscard]] Result<std::vector<std::byte>> read(PageId id);
    /// Borrows a writable page_bytes()-sized span for the call. Argument and header failures
    /// leave it untouched; transfer/checksum failures can leave unverified bytes in it.
    [[nodiscard]] Result<void> read_into(PageId id, std::span<std::byte> destination);
    /// Writes exactly page_bytes(); sync() defines the successful synchronization boundary.
    [[nodiscard]] Result<void> write(PageId id, std::span<const std::byte> payload);
    [[nodiscard]] Result<void> sync();
    [[nodiscard]] std::uint32_t page_bytes() const noexcept;
    [[nodiscard]] std::uint64_t page_count() const noexcept;
    [[nodiscard]] std::uint64_t max_pages() const noexcept;

  private:
    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage
