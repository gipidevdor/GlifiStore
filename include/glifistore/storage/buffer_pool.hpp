// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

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

/// A move-only pin owns the frame lifetime. Returned spans expire with the pin.
/// Pin data access is externally serialized, including access through another pin to the same page.
class PagePin {
  public:
    PagePin(PagePin&& other) noexcept;
    PagePin& operator=(PagePin&& other) noexcept;
    ~PagePin();
    PagePin(const PagePin&) = delete;
    PagePin& operator=(const PagePin&) = delete;
    [[nodiscard]] std::span<const std::byte> bytes() const noexcept;
    /// Marks the frame dirty; changes become synchronized only after successful BufferPool::flush().
    [[nodiscard]] std::span<std::byte> mutable_bytes();

  private:
    friend class BufferPool;
    PagePin(std::shared_ptr<detail::BufferPoolState> state, std::size_t frame);
    void release() noexcept;
    std::shared_ptr<detail::BufferPoolState> state_;
    std::size_t frame_ = 0;
};

/// Fixed-capacity LRU pool, at most 64 MiB in frames plus one page of load staging.
/// Destruction never silently flushes. Direct file writes and other pools require explicit invalidation.
/// Call flush() and check its result before discarding dirty data. Pins retain frames after pool destruction.
class BufferPool {
    class ConstructionToken {
        friend class BufferPool;
        ConstructionToken() = default;

      public:
        ConstructionToken(const ConstructionToken&) = default;
    };

  public:
    explicit BufferPool(ConstructionToken, std::shared_ptr<detail::BufferPoolState> state);
    [[nodiscard]] static Result<std::unique_ptr<BufferPool>> create(std::shared_ptr<PageFile> file,
                                                                    std::size_t capacity);
    [[nodiscard]] Result<PagePin> pin(PageId id);
    /// Rejects while any page is pinned; I/O failure poisons the pool until it is recreated.
    [[nodiscard]] Result<void> flush();
    /// Explicitly discards an unpinned cached page, including dirty bytes; use before deallocation.
    [[nodiscard]] Result<void> invalidate(PageId id);
    [[nodiscard]] std::size_t capacity() const noexcept;

  private:
    std::shared_ptr<detail::BufferPoolState> state_;
};

} // namespace glifistore::storage
