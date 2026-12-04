// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/** @file
 *  @brief Fixed-size page allocation and checked page I/O.
 *  @ingroup api_storage
 */

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

namespace glifistore::storage {

/** @brief Nonzero page identifier within one page file.
 *  @ingroup api_storage
 */
using PageId = std::uint64_t;

/** @brief Shared owner of an exclusively locked Foundation page file.
 *  @ingroup api_storage
 *
 *  Serialize operations on the same file across direct users and buffer pools. This pager has its
 *  own allocation map. Mutable page writes are outside the SQL transaction WAL.
 *  A failed transfer or corrupt record can invalidate further I/O on the owner. An
 *  `ErrorCode::indeterminate` result requires reopening the file to inspect its state.
 */
class PageFile {
    struct Impl;

    class ConstructionToken {
        friend class PageFile;
        ConstructionToken() = default;

      public:
        ConstructionToken(const ConstructionToken&) = default;
    };

  public:
    /// Factory-only constructor used by open() to transfer the locked file and its allocation map.
    explicit PageFile(ConstructionToken, std::unique_ptr<Impl> impl);

    /// Close the native handle and release its exclusive lock when the last shared owner is gone.
    ~PageFile();
    PageFile(const PageFile&) = delete;
    PageFile& operator=(const PageFile&) = delete;

    /** @brief Create or open a page file and acquire its exclusive lock.
     *  @param path File path to open.
     *  @param page_bytes Payload bytes per page, one of 4096, 8192, 16384 or 32768.
     *  @param max_pages Upper bound on allocated page identifiers.
     *  @return A shared file owner. Existing files must match both settings.
     *  Another owner holding the lock results in `ErrorCode::busy`.
     */
    [[nodiscard]] static Result<std::shared_ptr<PageFile>>
    open(const std::filesystem::path& path, std::uint32_t page_bytes = 16384, std::uint64_t max_pages = 4096);

    /// Synchronize a zero-filled page and its allocation before returning its id.
    [[nodiscard]] Result<PageId> allocate();

    /** @brief Remove a page from the synchronized allocation map so its id can be reused.
     *  @pre Invalidate @p id in every buffer pool using this file before deallocation.
     */
    [[nodiscard]] Result<void> deallocate(PageId id);

    /// Read and validate an allocated page into an owning byte vector.
    [[nodiscard]] Result<std::vector<std::byte>> read(PageId id);

    /** @brief Read an allocated page into an exactly page_bytes()-sized destination.
     *  @param id Allocated page identifier.
     *  @param destination Writable storage borrowed for this call.
     *  @return Success only after validating the page checksum. Argument and header failures
     *  leave the destination untouched. Payload transfer or checksum failures can leave unverified bytes.
     */
    [[nodiscard]] Result<void> read_into(PageId id, std::span<std::byte> destination);

    /// Write exactly page_bytes() borrowed bytes to an allocated page. Use sync() to synchronize them.
    [[nodiscard]] Result<void> write(PageId id, std::span<const std::byte> payload);

    /// Synchronize file changes. A failed synchronization returns `ErrorCode::indeterminate`.
    [[nodiscard]] Result<void> sync();

    /// Return the fixed payload size in bytes.
    [[nodiscard]] std::uint32_t page_bytes() const noexcept;

    /// Return the number of currently allocated pages.
    [[nodiscard]] std::uint64_t page_count() const noexcept;

    /// Return the largest supported page identifier for this file.
    [[nodiscard]] std::uint64_t max_pages() const noexcept;

  private:
    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage
