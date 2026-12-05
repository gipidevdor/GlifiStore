// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace glifistore::storage::detail {

/// The positive, page-local ordinal is stable until the page lifetime ends.
using RecordSlotId = std::uint16_t;

/// Borrows a checked immutable page. Record spans expire on mutation or loss of the page owner.
class RowRecordPageView {
  public:
    [[nodiscard]] static Result<RowRecordPageView> open(std::span<const std::byte> page);

    /// Includes all issued slots, even after erasure.
    [[nodiscard]] std::size_t slot_count() const noexcept {
        return slot_count_;
    }

    [[nodiscard]] std::optional<std::span<const std::byte>> find(RecordSlotId slot) const noexcept;

    /// Reports whether the checked layout can hold a fresh slot and nonempty record of this size.
    [[nodiscard]] bool can_insert_record(std::size_t record_bytes) const noexcept;

  private:
    /// Retain the verified borrowed page and its usable directory and gap bounds.
    RowRecordPageView(std::span<const std::byte> page, std::size_t slot_count,
                      std::size_t free_bytes) noexcept
        : page_(page), slot_count_(slot_count), free_bytes_(free_bytes) {}

    std::span<const std::byte> page_;
    std::size_t slot_count_;
    std::size_t free_bytes_;
};

/// Builds a fresh page through one exclusive, fixed-address borrow. End the borrow before relocation.
class RowRecordPageBuilder {
  public:
    [[nodiscard]] static Result<RowRecordPageBuilder> start(std::span<std::byte> page);

    RowRecordPageBuilder(const RowRecordPageBuilder&) = delete;
    RowRecordPageBuilder& operator=(const RowRecordPageBuilder&) = delete;
    RowRecordPageBuilder(RowRecordPageBuilder&& source) noexcept;
    RowRecordPageBuilder& operator=(RowRecordPageBuilder&&) = delete;

    /// Append to the initialized page. Rejection preserves the page and its coordinates.
    [[nodiscard]] Result<RecordSlotId> append(std::span<const std::byte> record);

  private:
    explicit RowRecordPageBuilder(std::span<std::byte> page) noexcept
        : page_(page), payload_start_(page.size()) {}

    std::span<std::byte> page_;
    std::size_t slot_count_ = 0;
    std::size_t payload_start_;
};

/// Initialize a fresh page lifetime after all prior references have been retired.
[[nodiscard]] Result<void> initialize_row_record_page(std::span<std::byte> page);

/// All mutations require exclusive access. Input records are nonempty and disjoint from the page.
/// A rejected mutation preserves every page byte.
[[nodiscard]] Result<RecordSlotId> insert_row_record(std::span<std::byte> page,
                                                     std::span<const std::byte> record);
[[nodiscard]] Result<bool> replace_row_record(std::span<std::byte> page, RecordSlotId slot,
                                              std::span<const std::byte> record);
[[nodiscard]] Result<bool> erase_row_record(std::span<std::byte> page, RecordSlotId slot);

} // namespace glifistore::storage::detail
