// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/** @file
 *  @brief Bounded page caching and ownership of pinned frames.
 *  @ingroup api_storage
 */

#pragma once

#include "glifistore/error.hpp"
#include "glifistore/storage/page_file.hpp"

#include <cstddef>
#include <memory>
#include <span>

namespace glifistore::storage {
namespace detail {
struct BufferPoolState;
}

/** @brief Move-only owner that keeps a cached page frame resident.
 *  @ingroup api_storage
 *
 *  Borrowed spans are valid while this pin's frame ownership remains active. A move transfers that
 *  ownership, including the frame lifetime. Destroying the pool leaves outstanding pins active.
 *  Serialize payload access externally, including reads or writes made through other pins on the same page.
 */
class PagePin {
  public:
    /// Transfer the frame pin and leave @p other empty without releasing the frame.
    PagePin(PagePin&& other) noexcept;

    /** @brief Release the current pin and take ownership from @p other.
     *  Assignment between distinct pins leaves @p other empty. Self-assignment preserves this pin.
     */
    PagePin& operator=(PagePin&& other) noexcept;
    /// Release the pin and permit eviction when the last pin on the frame is released.
    ~PagePin();
    PagePin(const PagePin&) = delete;
    PagePin& operator=(const PagePin&) = delete;
    /// Borrow the page payload for reading. A moved-from pin returns an empty span.
    [[nodiscard]] std::span<const std::byte> bytes() const noexcept;

    /** @brief Mark the frame dirty and borrow its writable payload.
     *  @return Writable bytes, or an empty span from a moved-from pin.
     *  Release all pins and check BufferPool::flush() to synchronize updates.
     */
    [[nodiscard]] std::span<std::byte> mutable_bytes();

  private:
    friend class BufferPool;
    /// Retains the pool state for a frame whose pin count has already been acquired.
    PagePin(std::shared_ptr<detail::BufferPoolState> state, std::size_t frame);
    /// Returns the frame pin before dropping ownership of its pool state.
    void release() noexcept;
    std::shared_ptr<detail::BufferPoolState> state_;
    std::size_t frame_ = 0;
};

/** @brief Fixed-capacity least-recently-used cache for a PageFile.
 *  @ingroup api_storage
 *
 *  Frame payloads use at most 64 MiB, plus one page for staging. The pool serializes its metadata
 *  and file I/O internally. Coordinate direct file operations and other pools externally, and
 *  invalidate affected cached pages when modifying the file outside this pool.
 *  Call flush() explicitly to synchronize dirty updates before destroying the pool.
 *  Copies share the pool and its pins. A moved-from handle has zero capacity and its fallible
 *  operations return `ErrorCode::closed`. Serialize assignment and destruction of a handle
 *  against operations on that same handle.
 */
class BufferPool {
    class ConstructionToken {
        friend class BufferPool;
        ConstructionToken() = default;

      public:
        ConstructionToken(const ConstructionToken&) = default;
    };

  public:
    /// Factory-only constructor used by create() to adopt the initialized cache state.
    explicit BufferPool(ConstructionToken, std::shared_ptr<detail::BufferPoolState> state);
    /// Share the source's cache owner.
    BufferPool(const BufferPool&) = default;
    /// Replace this handle's cache owner with a share of the source.
    BufferPool& operator=(const BufferPool&) = default;
    /// Transfer the cache owner and leave the source vacant.
    BufferPool(BufferPool&&) noexcept = default;
    /// Transfer the cache owner from a distinct source and leave it vacant.
    BufferPool& operator=(BufferPool&&) noexcept = default;

    /** @brief Create a cache that shares ownership of its page file.
     *  @param file A live, non-null file owner.
     *  @param capacity Number of frames, greater than zero and within the frame payload budget.
     *  @return The cache owner, `ErrorCode::invalid_argument` for invalid input, or
     *  `ErrorCode::limit` if allocation fails.
     */
    [[nodiscard]] static Result<std::unique_ptr<BufferPool>> create(std::shared_ptr<PageFile> file,
                                                                    std::size_t capacity);

    /** @brief Pin an allocated page, loading it if necessary and writing back an evicted dirty frame.
     *  @param id Page identifier in the associated file.
     *  @return A frame pin. A miss returns `ErrorCode::busy` when all frames are pinned.
     */
    [[nodiscard]] Result<PagePin> pin(PageId id);

    /** @brief Write dirty frames and synchronize the page file.
     *  @return `ErrorCode::busy` while any page is pinned. An I/O failure can invalidate the pool
     *  and cause later operations to return `ErrorCode::indeterminate` until the pool is recreated.
     */
    [[nodiscard]] Result<void> flush();

    /** @brief Discard a cached page, including any dirty bytes, before an external change or deallocation.
     *  @return Success for an absent page, or `ErrorCode::busy` while the page is pinned.
     */
    [[nodiscard]] Result<void> invalidate(PageId id);

    /// Return the configured number of frame slots, or zero for a vacant handle.
    [[nodiscard]] std::size_t capacity() const noexcept;

  private:
    std::shared_ptr<detail::BufferPoolState> state_;
};

} // namespace glifistore::storage
