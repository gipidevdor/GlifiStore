// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_rows.hpp"

#include "catalog/row_record_codec.hpp"
#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "storage/index/tree_insert.hpp"
#include "storage/index/tree_lookup.hpp"
#include "storage/record/row_record_page.hpp"

#include <algorithm>
#include <limits>
#include <new>
#include <utility>

namespace glifistore::detail {
namespace {

using storage::detail::RecordSlotId;
using storage::detail::RowRecordPageView;

constexpr auto kSlotBits = std::numeric_limits<RecordSlotId>::digits;
static_assert(kSlotBits == 16);
constexpr auto kMaximumLocatorPage = std::numeric_limits<std::uint64_t>::max() >> kSlotBits;

struct PagedRowBinding {
    std::size_t full_pages;
    std::size_t primary;
};

/// Checks the snapshot generation and binds the eligible primary column.
[[nodiscard]] Result<PagedRowBinding> bind_paged_row(const storage::SnapshotFile& file, PagedRowTree tree,
                                                     std::span<const Column> columns) {
    auto layout = file.layout();
    if (!layout) {
        return std::unexpected(std::move(layout.error()));
    }
    if (layout->generation != tree.generation) {
        return std::unexpected(
            Error{ErrorCode::conflict, "snapshot generation changed before paged row access"});
    }
    if (columns.empty() || columns.size() > kMaxColumns) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row schema width"});
    }

    std::optional<std::size_t> primary;
    for (std::size_t index = 0; index < columns.size(); ++index) {
        const auto& column = columns[index];
        if (column.primary_key) {
            if (primary || column.nullable || column.type != SqlType::bigint) {
                return std::unexpected(Error{ErrorCode::invalid_argument,
                                             "paged rows require one non-nullable BIGINT primary key"});
            }
            primary = index;
        }
    }
    if (!primary) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "paged rows require a primary key"});
    }
    return PagedRowBinding{layout->payload_bytes / storage::kSnapshotPageBytes, *primary};
}

} // namespace

/// Writes the signed primary key as an eight-byte little-endian index token.
std::array<std::byte, sizeof(std::uint64_t)> paged_bigint_key(std::int64_t key) noexcept {
    std::array<std::byte, sizeof(std::uint64_t)> encoded;
    core::write_le<std::uint64_t>(encoded, static_cast<std::uint64_t>(key));
    return encoded;
}

/// Validates the page and slot before packing a compact row locator.
Result<std::uint64_t> pack_paged_row_locator(storage::PageId page, std::uint16_t slot) {
    if (page == 0 || page > kMaximumLocatorPage || slot == 0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged row locator"});
    }
    return (page << kSlotBits) | slot;
}

/// Follows a checked index locator to an owning row and verifies its key.
Result<std::optional<Row>> find_paged_bigint_row(const storage::SnapshotFile& file, PagedRowTree tree,
                                                 std::span<const Column> columns, std::int64_t key) {
    try {
        const auto binding = bind_paged_row(file, tree, columns);
        if (!binding) {
            return std::unexpected(binding.error());
        }
        const auto token = paged_bigint_key(key);
        const auto locator =
            storage::detail::find_index_record(file, tree.root, tree.height, token, tree.generation);
        if (!locator) {
            return std::unexpected(locator.error());
        }
        if (!*locator) {
            return std::nullopt;
        }

        const auto page = **locator >> kSlotBits;
        const auto slot = static_cast<RecordSlotId>(**locator);
        if (page == 0 || page > binding->full_pages || slot == 0) {
            return std::unexpected(Error{ErrorCode::corruption, "index references an invalid row locator"});
        }
        std::array<std::byte, storage::kSnapshotPageBytes> bytes;
        if (auto read = file.read_page(page - 1, tree.generation, bytes); !read) {
            return std::unexpected(std::move(read.error()));
        }
        const auto records = RowRecordPageView::open(bytes);
        if (!records) {
            return std::unexpected(records.error());
        }
        const auto record = records->find(slot);
        if (!record) {
            return std::unexpected(Error{ErrorCode::corruption, "index references an absent row slot"});
        }
        auto row = decode_row_record(*record, columns);
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        if (std::get<std::int64_t>(row->values[binding->primary]) != key) {
            return std::unexpected(
                Error{ErrorCode::corruption, "index key differs from the row primary key"});
        }
        return std::optional<Row>(std::move(*row));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, "insufficient memory to read a paged row"});
    }
}

/// Plans the record insertion and copy-on-write index changes for the next generation.
Result<PagedRowInsertPlan> plan_paged_bigint_insert(const storage::SnapshotFile& file, PagedRowTree tree,
                                                    std::span<const Column> columns,
                                                    std::span<const Value> values, storage::PageId records,
                                                    std::span<const storage::PageId> reserved_ids) {
    try {
        const auto binding = bind_paged_row(file, tree, columns);
        if (!binding) {
            return std::unexpected(binding.error());
        }
        if (tree.generation == std::numeric_limits<std::uint64_t>::max()) {
            return std::unexpected(Error{ErrorCode::limit, "paged row generation has no successor"});
        }
        if (records == 0 || records > binding->full_pages ||
            reserved_ids.size() > storage::detail::kMaxIndexInsertImages ||
            std::ranges::find(reserved_ids, records) != reserved_ids.end()) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid paged row target or reservation"});
        }

        const auto encoded = encode_row_record(values, columns, storage::kSnapshotPageBytes);
        if (!encoded) {
            return std::unexpected(encoded.error());
        }
        std::vector<std::byte> record_image(storage::kSnapshotPageBytes);
        if (auto read = file.read_page(records - 1, tree.generation, record_image); !read) {
            return std::unexpected(std::move(read.error()));
        }
        const auto slot = storage::detail::insert_row_record(record_image, *encoded);
        if (!slot) {
            return std::unexpected(slot.error());
        }
        const auto locator = pack_paged_row_locator(records, *slot);
        if (!locator) {
            return std::unexpected(locator.error());
        }
        const auto token = paged_bigint_key(std::get<std::int64_t>(values[binding->primary]));
        auto index_plan = storage::detail::plan_index_insert(file, tree.root, tree.height, {token, *locator},
                                                             reserved_ids, tree.generation);
        if (!index_plan) {
            return std::unexpected(std::move(index_plan.error()));
        }

        PagedRowInsertPlan plan{{index_plan->root, index_plan->height, tree.generation + 1}, {}};
        plan.images.reserve(index_plan->images.size() + 1);
        plan.images.push_back({records, std::move(record_image)});
        for (auto& image : index_plan->images) {
            plan.images.push_back({image.id, std::move(image.bytes)});
        }
        std::ranges::sort(plan.images, {}, &PagedRowImage::id);
        return plan;
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, "insufficient memory to plan a paged row insert"});
    }
}

} // namespace glifistore::detail
