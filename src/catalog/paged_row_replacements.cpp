// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_row_replacements.hpp"

#include "catalog/row_record_codec.hpp"
#include "storage/index/leaf_page.hpp"
#include "storage/record/row_record_page.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <limits>
#include <new>
#include <span>
#include <type_traits>
#include <utility>
#include <variant>

namespace glifistore::detail {
namespace {

using storage::detail::IndexLeafView;
using storage::detail::RecordSlotId;
using storage::detail::RowRecordPageView;

constexpr std::size_t kMaxChangedRows = 16;
constexpr auto kPageBytes = storage::kSnapshotPageBytes;
constexpr auto kSlotBits = std::numeric_limits<RecordSlotId>::digits;
static_assert(kSlotBits == 16);

/// Checks that a candidate column preserves every stored schema attribute.
bool same_column(const Column& left, const Column& right) {
    return left.name == right.name && left.type == right.type && left.primary_key == right.primary_key &&
           left.nullable == right.nullable && left.max_length == right.max_length &&
           left.decimal_precision == right.decimal_precision && left.decimal_scale == right.decimal_scale &&
           left.fractional_seconds_precision == right.fractional_seconds_precision &&
           left.interval_qualifier == right.interval_qualifier;
}

/// Checks stored cell identity, including exact REAL bits.
bool same_stored_value(const Value& left, const Value& right) {
    if (const auto* real = std::get_if<double>(&left)) {
        const auto* other = std::get_if<double>(&right);
        return other && std::bit_cast<std::uint64_t>(*real) == std::bit_cast<std::uint64_t>(*other);
    }
    return left == right;
}

/// Compare one logical row and report whether it is eligible for sparse replacement.
template <typename Cell>
[[nodiscard]] std::optional<bool> row_changed(std::span<const Cell> previous,
                                              std::span<const Cell> replacement, std::size_t width,
                                              std::size_t key_column) {
    if (previous.data() == replacement.data()) {
        return false;
    }
    if (previous.size() != width || replacement.size() != width) {
        return std::nullopt;
    }
    if constexpr (std::is_same_v<Cell, std::int64_t>) {
        if (previous[key_column] != replacement[key_column]) {
            return std::nullopt;
        }
        return !std::ranges::equal(previous, replacement);
    } else {
        const auto* previous_key = std::get_if<std::int64_t>(&previous[key_column]);
        const auto* replacement_key = std::get_if<std::int64_t>(&replacement[key_column]);
        if (!previous_key || !replacement_key || *previous_key != *replacement_key) {
            return std::nullopt;
        }
        return !std::ranges::equal(previous, replacement, same_stored_value);
    }
}

} // namespace

/// Plans bounded record changes and falls back when layout or keys differ.
Result<std::optional<std::vector<PagedRowImage>>>
plan_paged_row_replacements(const storage::SnapshotFile& file, const CatalogState& current,
                            const CatalogState& target) {
    if (!current.paged_root || current.tables.size() != 1 || target.tables.size() != 1) {
        return std::nullopt;
    }
    const auto& [current_name, before] = *current.tables.begin();
    const auto& [target_name, after] = *target.tables.begin();
    if (current_name != target_name || before.storage != StorageMode::row ||
        after.storage != StorageMode::row || before.base || after.base || before.delta.empty() ||
        before.delta.size() != after.delta.size() ||
        !std::ranges::equal(before.columns, after.columns, same_column)) {
        return std::nullopt;
    }
    const auto primary = std::ranges::find(before.columns, true, &Column::primary_key);
    if (primary == before.columns.end() || primary->type != SqlType::bigint || primary->nullable) {
        return std::nullopt;
    }
    const auto key_column = static_cast<std::size_t>(primary - before.columns.begin());

    try {
        std::vector<Value> previous_scratch;
        std::vector<Value> replacement_scratch;
        const auto width = before.columns.size();
        const bool both_packed = before.delta.stores_bigints() && after.delta.stores_bigints();
        std::array<std::size_t, kMaxChangedRows> edits{};
        std::size_t edit_count = 0;
        for (std::size_t ordinal = 0; ordinal < before.delta.size(); ++ordinal) {
            const auto changed =
                both_packed ? row_changed(before.delta.bigints_at(ordinal), after.delta.bigints_at(ordinal),
                                          width, key_column)
                            : row_changed(borrow_catalog_row(before.delta, ordinal, previous_scratch),
                                          borrow_catalog_row(after.delta, ordinal, replacement_scratch),
                                          width, key_column);
            if (!changed || (*changed && edit_count == edits.size())) {
                return std::nullopt;
            }
            if (*changed) {
                edits[edit_count++] = ordinal;
            }
        }

        const auto layout = file.layout();
        if (!layout) {
            return std::unexpected(layout.error());
        }
        if (layout->generation != current.generation ||
            current.generation == std::numeric_limits<std::uint64_t>::max() ||
            target.generation != current.generation + 1) {
            return std::unexpected(Error{ErrorCode::conflict, "paged row replacement generation changed"});
        }
        const auto root = *current.paged_root;
        if (root < 3 || root > kMaxPagedCatalogRecordPages + 2 || layout->payload_bytes % kPageBytes != 0 ||
            layout->payload_bytes / kPageBytes != root) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged row replacement extent"});
        }

        std::vector<PagedRowImage> images;
        images.reserve(std::min(edit_count, kMaxPagedCatalogRecordPages) + 1);
        auto& header = images.emplace_back(std::uint64_t{1}, std::vector<std::byte>(kPageBytes));
        if (auto read = file.read_page(0, current.generation, header.bytes); !read) {
            return std::unexpected(std::move(read.error()));
        }
        if (auto advanced =
                advance_paged_catalog_generation(header.bytes, current.generation, target.generation, root);
            !advanced) {
            return std::unexpected(std::move(advanced.error()));
        }
        if (edit_count == 0) {
            return std::optional{std::move(images)};
        }

        std::array<std::byte, kPageBytes> leaf_bytes;
        if (auto read = file.read_page(root - 1, current.generation, leaf_bytes); !read) {
            return std::unexpected(std::move(read.error()));
        }
        const auto leaf = IndexLeafView::open(leaf_bytes);
        if (!leaf) {
            return std::unexpected(leaf.error());
        }
        if (leaf->size() != before.delta.size() || leaf->next_page() != 0) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged row replacement leaf"});
        }

        for (const auto ordinal : std::span(edits).first(edit_count)) {
            const auto previous = borrow_catalog_row(before.delta, ordinal, previous_scratch);
            const auto token = paged_bigint_key(std::get<std::int64_t>(previous[key_column]));
            const auto locator = leaf->find(token);
            if (!locator) {
                return std::unexpected(Error{ErrorCode::corruption, "missing paged row replacement key"});
            }
            const auto page = *locator >> kSlotBits;
            const auto slot = static_cast<RecordSlotId>(*locator);
            if (page < 2 || page >= root || slot == 0) {
                return std::unexpected(Error{ErrorCode::corruption, "invalid paged row replacement locator"});
            }

            auto image = std::ranges::find(images, page, &PagedRowImage::id);
            if (image == images.end()) {
                auto& added = images.emplace_back(page, std::vector<std::byte>(kPageBytes));
                if (auto read = file.read_page(page - 1, current.generation, added.bytes); !read) {
                    return std::unexpected(std::move(read.error()));
                }
                image = images.end() - 1;
            }
            std::size_t stored_size;
            {
                const auto records = RowRecordPageView::open(image->bytes);
                if (!records) {
                    return std::unexpected(records.error());
                }
                const auto record = records->find(slot);
                const auto expected = encode_row_record(previous, before.columns, kPageBytes);
                if (!expected) {
                    return std::unexpected(expected.error());
                }
                if (!record || !std::ranges::equal(*record, *expected)) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "paged row replacement source differs"});
                }
                stored_size = record->size();
            }
            const auto replacement = encode_row_record(
                borrow_catalog_row(after.delta, ordinal, replacement_scratch), before.columns, kPageBytes);
            if (!replacement) {
                if (replacement.error().code == ErrorCode::limit) {
                    return std::nullopt;
                }
                return std::unexpected(replacement.error());
            }
            if (replacement->size() != stored_size) {
                return std::nullopt;
            }
            const auto replaced = storage::detail::replace_row_record(image->bytes, slot, *replacement);
            if (!replaced) {
                return std::unexpected(replaced.error());
            }
            if (!*replaced) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged row replacement slot disappeared"});
            }
        }
        std::ranges::sort(images, {}, &PagedRowImage::id);
        return std::optional{std::move(images)};
    } catch (const std::bad_alloc&) {
        return std::unexpected(
            Error{ErrorCode::limit, "insufficient memory to prepare paged row replacements"});
    }
}

} // namespace glifistore::detail
