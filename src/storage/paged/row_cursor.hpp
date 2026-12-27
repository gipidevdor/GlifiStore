// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/epochs.hpp"
#include "storage/paged/rows.hpp"
#include "storage/paged/table_descriptor.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>

namespace glifistore::storage::paged {

class File;

struct RowCursorLimits {
    std::uint64_t max_page_reads = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t max_row_visits = std::numeric_limits<std::uint64_t>::max();
};

/// A checked traversal of one table directory in one retained checkpoint.
class RowDirectoryCursor {
    struct Impl;

  public:
    using Reader = std::function<Result<void>(PageRef, PageKind, std::span<std::byte>)>;
    using PageAdmission = std::function<Result<void>(PageRef, std::size_t)>;
    using RunVisitor = std::function<Result<void>(const RowRecordRun&)>;
    using Visitor = std::function<Result<void>(const RowDirectoryEntry&)>;

    /// Retain the checked epoch and a copy of the callback. Open performs no I/O.
    /// The caller serializes access and keeps the bound table and callback's borrowed
    /// dependencies valid for reads of this checkpoint.
    [[nodiscard]] static Result<RowDirectoryCursor> open(std::shared_ptr<const RootEpoch> epoch,
                                                         const TableDescriptor& table, const Reader& reader,
                                                         RowCursorLimits limits = {});

    /// Borrow the native file owner and copy the caller's synchronous page-admission callback.
    /// The caller serializes access and retains both dependencies until traversal ends.
    [[nodiscard]] static Result<RowDirectoryCursor>
    open_native(std::shared_ptr<const RootEpoch> epoch, const TableDescriptor& table, const File& file,
                const PageAdmission& admission, RowCursorLimits limits = {});

    RowDirectoryCursor(RowDirectoryCursor&&) noexcept;
    RowDirectoryCursor& operator=(RowDirectoryCursor&&) noexcept;
    RowDirectoryCursor(const RowDirectoryCursor&) = delete;
    RowDirectoryCursor& operator=(const RowDirectoryCursor&) = delete;
    ~RowDirectoryCursor();

    /// Position a fresh cursor at an exact directory slot without visiting it.
    /// The caller needs independent authority for a skipped prefix. A missing
    /// slot ends the cursor; a tombstone slot still counts as a successful seek.
    [[nodiscard]] Result<bool> seek_exact(std::uint64_t row_id);

    /// Return the next live locator in RowId order, or end. Records and column pages
    /// remain unread. Consume returned coordinates only under the retained checkpoint.
    /// An error closes the traversal and is returned by the call that encounters it.
    [[nodiscard]] Result<std::optional<RowDirectoryEntry>> next();

    /// Visit every remaining checked live locator, borrowing it only for the synchronous callback.
    /// The visitor must not reenter the cursor. A failure ends the traversal at that locator.
    /// The optional native run callback must settle every record in order or reject immediately.
    [[nodiscard]] Result<void> visit_all(const Visitor& visitor, const RunVisitor& run = {});

  private:
    explicit RowDirectoryCursor(std::unique_ptr<Impl> impl) noexcept;
    [[nodiscard]] static Result<RowDirectoryCursor>
    open_impl(std::shared_ptr<const RootEpoch> epoch, const TableDescriptor& table, const Reader& reader,
              const File* file, const PageAdmission& admission, RowCursorLimits limits);

    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage::paged
