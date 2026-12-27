// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "execution/paged_row_offsets.hpp"
#include "execution/paged_row_spool.hpp"
#include "glifistore/types.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace glifistore::detail {

/// A checked row borrowed from a durable cursor or owned by a private transform.
struct PagedWriteRow {
    std::uint64_t id;
    Row values;
};

/// One statement's private, synchronously accessed rows in increasing RowId order.
class PagedTableBuffer {
  public:
    /// The caller holds at most one synchronous append checkpoint for its private owner.
    class Checkpoint {
      public:
        Checkpoint(Checkpoint&& other) noexcept;
        Checkpoint& operator=(Checkpoint&&) = delete;
        Checkpoint(const Checkpoint&) = delete;
        Checkpoint& operator=(const Checkpoint&) = delete;

      private:
        friend class PagedTableBuffer;

        Checkpoint(const PagedTableBuffer& owner, std::uint64_t extent, std::uint64_t last, bool rejected,
                   PagedRowOffsets::Checkpoint&& offsets) noexcept;

        const PagedTableBuffer* owner_;
        std::uint64_t extent_;
        std::uint64_t last_;
        bool rejected_;
        PagedRowOffsets::Checkpoint offsets_;
    };

    explicit PagedTableBuffer(std::size_t width);
    ~PagedTableBuffer();
    PagedTableBuffer(const PagedTableBuffer&) = delete;
    PagedTableBuffer& operator=(const PagedTableBuffer&) = delete;

    [[nodiscard]] Result<void> append(std::uint64_t id, const Row& values);
    /// Append the same identified frame from a complete checked dense input.
    [[nodiscard]] Result<void> append_bigints(std::uint64_t id, std::span<const std::int64_t> values);
    [[nodiscard]] Result<void> append_bigints(std::uint64_t id,
                                              storage::paged::CheckedInlineBigintStream values);
    [[nodiscard]] Result<PagedWriteRow> read(std::size_t ordinal) const;
    /// Borrow the checked dense stream, or return the ordinary row on another shape.
    [[nodiscard]] Result<PagedPrivateRow> read_bigint_stream(std::size_t ordinal) const;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::size_t column_count() const noexcept;
    [[nodiscard]] std::uint64_t last_row_id() const noexcept;

    /// Capture the original private prefix before appending. Discard on statement success.
    [[nodiscard]] Checkpoint checkpoint() const noexcept;

    /// Restore the previous visible prefix without reopening or truncating its private files.
    void restore(Checkpoint&& saved) noexcept;

  private:
    struct State;
    [[nodiscard]] Result<void> admit_append(std::uint64_t id, std::size_t width);
    [[nodiscard]] Result<void> retain_append(std::uint64_t id, Result<std::uint64_t> offset);
    std::unique_ptr<State> state_;
};

} // namespace glifistore::detail
