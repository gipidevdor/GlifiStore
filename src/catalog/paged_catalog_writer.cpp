// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_writer.hpp"

#include "catalog/catalog_validation.hpp"
#include "catalog/paged_catalog_identity.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_primary_read.hpp"
#include "core/composite_primary_key.hpp"
#include "core/state.hpp"
#include "execution/paged_dml.hpp"
#include "execution/paged_row_spool.hpp"
#include "execution/paged_update.hpp"
#include "glifistore/core/codec.hpp"
#include "storage/crc32c.hpp"
#include "storage/paged/catalog_tree.hpp"
#include "storage/paged/column_segment.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/primary_index.hpp"
#include "storage/paged/primary_insert.hpp"
#include "storage/paged/row_append.hpp"
#include "storage/paged/row_cursor.hpp"
#include "storage/paged/row_update.hpp"
#include "storage/paged/row_values.hpp"
#include "storage/paged/schema.hpp"
#include "storage/paged/segment_coordinate.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <new>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace glifistore::detail {
namespace {

namespace paged = storage::paged;

constexpr std::size_t kInlineNameBudget = 4000;
constexpr std::size_t kCatalogSchemaBytes = kMaxCatalogBytes + 4 * kMaxColumns;

/// Reports that the planned private image exceeds its admitted extent.
[[nodiscard]] std::unexpected<Error> plan_limit() noexcept {
    return paged::page_error(ErrorCode::limit, "paged catalog plan exceeds its extent allowance");
}

/// Select the earliest admitted fresh-tail publication threshold without altering ordinary fallback.
[[nodiscard]] std::optional<std::uint64_t> fresh_root_threshold(const paged::Limits& limits) noexcept {
    const auto cow = limits.cow_frame_threshold();
    if (cow && limits.enable_tail_intent) {
        return std::min(*cow, limits.tail_intent_min_frames);
    }
    if (cow) {
        return cow;
    }
    return limits.enable_tail_intent ? std::optional{limits.tail_intent_min_frames} : std::nullopt;
}

/// Prefer the first durable Reserve before using the specific retired-root witness.
[[nodiscard]] std::optional<paged::PageRef>
select_root_destination(const paged::File& file, const paged::Anchor& base, const paged::RootSet& roots,
                        std::size_t maximum_frames, std::size_t minimum_frames) noexcept {
    if (roots.credit_count != 0 && base.generation != std::numeric_limits<std::uint64_t>::max()) {
        return paged::PageRef{roots.credits.front(), base.generation + 1};
    }
    const auto limits = file.limits();
    const auto threshold = fresh_root_threshold(limits);
    constexpr auto framing_bytes = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    const bool fresh =
        (threshold && *threshold <= minimum_frames) || maximum_frames <= limits.deferred_frame_limit();
    if (fresh && roots.reusable.is_null() && roots.retirement.is_null() &&
        limits.main_bytes >= paged::kDataOffset && limits.wal_bytes >= framing_bytes) {
        const auto last_page = (limits.main_bytes - paged::kDataOffset) / paged::kPageBytes;
        const auto frames = (limits.wal_bytes - framing_bytes) / paged::kWalFrameBytes;
        if (last_page >= base.high_water && maximum_frames <= last_page - base.high_water &&
            maximum_frames <= frames) {
            return std::nullopt;
        }
    }
    return file.reusable_root_destination();
}

/// Keep the same sorted sequence after the writer consumes its initial credits.
void consume_credit_prefix(paged::RootSet& roots, std::size_t count) noexcept {
    assert(count <= roots.credit_count);
    if (count != 0) {
        const auto active = std::span{roots.credits}.first(roots.credit_count);
        std::ranges::copy(active.subspan(count), active.begin());
        std::ranges::fill(active.last(count), 0);
        roots.credit_count -= count;
    }
}

class CatalogWriter {
  public:
    static constexpr std::size_t kResidentPageLimit = 256;

    /// Borrow the immutable ascending credit set through private assembly.
    CatalogWriter(const paged::Anchor& base, const paged::RootSet& roots,
                  std::optional<paged::PageRef> reusable_root, const paged::Limits& limits,
                  std::uint64_t frame_limit) noexcept
        : identity(base.identity), generation(base.generation + 1), base_root_(base.root),
          base_mode_(base.mode), credits_(std::span{roots.credits}.first(roots.credit_count)),
          reusable_root_(credits_.empty() ? reusable_root : std::nullopt), base_high_water_(base.high_water),
          byte_limit_(limits.main_bytes), frame_limit_(frame_limit),
          fresh_root_min_frames_(fresh_root_threshold(limits)),
          deferred_root_max_frames_(limits.deferred_frame_limit()), high_water_(base.high_water) {}

    /// Translate a future frame ordinal through unused credits and contiguous tail.
    [[nodiscard]] Result<paged::PageRef> next(std::size_t preceding_pages = 0) const {
        if (const auto used = emitted(); used >= frame_limit_ || preceding_pages >= frame_limit_ - used) {
            return plan_limit();
        }
        const auto credits = credits_.subspan(credit_cursor_);
        if (preceding_pages < credits.size()) {
            return paged::PageRef{credits[preceding_pages], generation};
        }
        const auto preceding_tail = preceding_pages - credits.size();
        if (preceding_tail >= paged::kMaxPageId - high_water_) {
            return plan_limit();
        }
        const auto id = high_water_ + 1 + preceding_tail;
        const auto extent = paged::main_extent(id);
        if (!extent || *extent > byte_limit_) {
            return plan_limit();
        }
        return paged::PageRef{id, generation};
    }

    /// Reserve WAL capacity for the root even when it consumes no fresh main-file page.
    [[nodiscard]] Result<void> admit_minimum(std::size_t count) const {
        assert(count != 0);
        if (count > frame_limit_) {
            return plan_limit();
        }
        const auto sequential = count - static_cast<std::size_t>(reusable_root_.has_value());
        if (sequential != 0) {
            if (const auto extent = next(sequential - 1); !extent) {
                return std::unexpected(extent.error());
            }
        }
        return {};
    }

    /// Reserve the whole admitted tail when its size is known. Allocation is optional.
    void try_reserve(std::size_t count) noexcept {
        try {
            if (count != 0 && count <= images_.max_size() && admit_minimum(count)) {
                images_.reserve(std::min(count, kResidentPageLimit));
            }
        } catch (const std::bad_alloc&) {
            // The ordinary append path retains the original definite failure order.
        }
    }

    /// Append the checked image before advancing the private tail.
    template <typename Encoder> [[nodiscard]] Result<paged::PageRef> append(Encoder&& encoder) {
        const auto ref = next();
        if (!ref) {
            return ref;
        }
        auto page = encoder(*ref);
        if (!page) {
            return std::unexpected(page.error());
        }
        if (auto ready = prepare_image_slot(); !ready) {
            return std::unexpected(std::move(ready.error()));
        }
        if (staged_) {
            if (auto result = staged_->append(*page); !result) {
                return std::unexpected(std::move(result.error()));
            }
        } else {
            images_.push_back(std::move(*page));
        }
        if (ref->id <= base_high_water_) {
            ++credit_cursor_;
        } else {
            high_water_ = ref->id;
        }
        return ref;
    }

    /// Finish the root set with the new catalog and all carried allocation credits.
    [[nodiscard]] Result<paged::Anchor> finish(paged::PageRef catalog, paged::RootSet roots) {
        roots.generation = generation;
        roots.catalog = catalog;
        roots.previous_root = base_root_;
        roots.previous_high_water = base_high_water_;
        roots.previous_mode = base_mode_;
        // The fresh-tail publication modes need an entirely fresh physical tail.
        // Preserve the ordinary root reuse allowance through every earlier admission;
        // at the exact final frame count, prefer a fresh root only when it also fits.
        const bool prefer_fresh_root =
            reusable_root_ && credits_.empty() && roots.reusable.is_null() && roots.retirement.is_null() &&
            emitted() < frame_limit_ &&
            ((fresh_root_min_frames_ && emitted() + 1 >= *fresh_root_min_frames_) ||
             emitted() + 1 <= deferred_root_max_frames_) &&
            next().has_value();
        if (reusable_root_ && emitted() < frame_limit_ && !prefer_fresh_root) {
            const paged::Anchor anchor{generation, high_water_, identity, *reusable_root_,
                                       paged::AnchorMode::alternating};
            roots.high_water = high_water_;
            auto image = paged::encode_root_set(anchor, roots);
            if (!image) {
                return std::unexpected(std::move(image.error()));
            }
            if (auto ready = prepare_image_slot(); !ready) {
                return std::unexpected(std::move(ready.error()));
            }
            if (staged_) {
                if (auto result = staged_->prepend(*image); !result) {
                    return std::unexpected(std::move(result.error()));
                }
            } else {
                images_.insert(images_.begin(), std::move(*image));
            }
            return anchor;
        }
        paged::Anchor anchor{generation, 0, identity, {}, paged::AnchorMode::alternating};
        const auto root = append([&](paged::PageRef ref) {
            anchor.high_water = std::max(high_water_, ref.id);
            anchor.root = ref;
            roots.high_water = anchor.high_water;
            const auto used = credit_cursor_ + static_cast<std::size_t>(ref.id <= base_high_water_);
            consume_credit_prefix(roots, used);
            return paged::encode_root_set(anchor, roots);
        });
        if (!root) {
            return std::unexpected(root.error());
        }
        return anchor;
    }

    /// Transfer the completed candidate tail to its plan.
    [[nodiscard]] PagedCatalogImages release_images() && noexcept {
        if (staged_) {
            return std::move(*staged_);
        }
        return std::move(images_);
    }

    void remember_ranked_directory(std::uint64_t table, paged::PageRef directory, bool complete) {
        ranked_directories_.push_back({table, directory, complete});
    }

    [[nodiscard]] std::vector<PagedDirectoryRankCandidate> release_ranked_directories() & noexcept {
        return std::move(ranked_directories_);
    }

    const paged::Identity identity;
    const std::uint64_t generation;

  private:
    [[nodiscard]] std::uint64_t emitted() const noexcept {
        return credit_cursor_ + (high_water_ - base_high_water_);
    }

    /// Grow the resident prefix geometrically within its cap, then spill it once.
    [[nodiscard]] Result<void> prepare_image_slot() {
        if (staged_) {
            return {};
        }
        if (images_.size() < kResidentPageLimit) {
            if (images_.size() == images_.capacity()) {
                images_.reserve(std::clamp(images_.size() * 2, std::size_t{1}, kResidentPageLimit));
            }
            return {};
        }
        auto source = paged::StagedPageImages::create(frame_limit_);
        if (!source) {
            return std::unexpected(std::move(source.error()));
        }
        if (auto result = source->append(std::span<const paged::PageImage>{images_}); !result) {
            return std::unexpected(std::move(result.error()));
        }
        staged_.emplace(std::move(*source));
        std::vector<paged::PageImage>{}.swap(images_);
        staged_->try_buffer_appends();
        return {};
    }

    const paged::PageRef base_root_;
    const paged::AnchorMode base_mode_;
    std::vector<PagedDirectoryRankCandidate> ranked_directories_;
    const std::span<const std::uint64_t> credits_;
    const std::optional<paged::PageRef> reusable_root_;
    const std::uint64_t base_high_water_;
    const std::uint64_t byte_limit_;
    const std::uint64_t frame_limit_;
    const std::optional<std::uint64_t> fresh_root_min_frames_;
    const std::uint64_t deferred_root_max_frames_;
    std::uint64_t high_water_;
    std::size_t credit_cursor_ = 0;
    std::vector<paged::PageImage> images_;
    std::optional<paged::StagedPageImages> staged_;
};

/// Pack the largest prefix fitting a page. An internal level must leave
/// either no remaining children or at least two for the next node.
template <typename Item, typename Measure>
[[nodiscard]] Result<std::size_t> group_size(std::span<const Item> entries, std::size_t available,
                                             std::size_t minimum, Measure&& measure) {
    std::size_t count = 0;
    for (const auto& entry : entries) {
        const auto size = measure(entry);
        if (!size) {
            return std::unexpected(size.error());
        }
        if (*size > available) {
            break;
        }
        available -= *size;
        ++count;
    }
    if (minimum == 2 && entries.size() - count == 1 && count > minimum) {
        --count;
    }
    if (count < minimum || (minimum == 2 && entries.size() - count == 1)) {
        return std::unexpected(
            Error{ErrorCode::limit, "paged catalog tree entries exceed their packed extent"});
    }
    return count;
}

/// Promote the same ordered leaf minima through successive bounded parent levels.
template <typename Child, typename MeasureBranch, typename EncodeBranch, typename Promote>
    requires std::invocable<MeasureBranch&, const Child&> &&
             std::invocable<EncodeBranch&, paged::PageRef, std::uint8_t, std::span<const Child>> &&
             std::invocable<Promote&, std::span<const Child>, paged::PageRef>
[[nodiscard]] Result<paged::PageRef> write_branches(CatalogWriter& writer, std::vector<Child> level,
                                                    std::size_t available, std::uint8_t max_height,
                                                    MeasureBranch&& measure_branch,
                                                    EncodeBranch&& encode_branch, Promote&& promote) {
    std::vector<Child> upper;
    for (std::uint8_t height = 1; level.size() > 1; ++height) {
        if (height > max_height) {
            return plan_limit();
        }
        auto children = std::span<const Child>(level);
        upper.clear();
        while (!children.empty()) {
            const auto count = group_size(children, available, 2, measure_branch);
            if (!count) {
                return std::unexpected(count.error());
            }
            const auto page = writer.append(
                [&](paged::PageRef ref) { return encode_branch(ref, height, children.first(*count)); });
            if (!page) {
                return page;
            }
            upper.push_back(promote(children.first(*count), *page));
            children = children.subspan(*count);
        }
        level.swap(upper);
    }
    if (level.empty()) {
        return paged::PageRef{};
    }
    if constexpr (std::same_as<Child, paged::BigintPairIndexChild>) {
        return level.front().ref;
    } else {
        return level.front().page;
    }
}

/// Pack bounded leaf groups and pass their separators to the shared branch builder.
template <typename Entry, typename Child, typename MeasureLeaf, typename MeasureBranch, typename EncodeLeaf,
          typename EncodeBranch, typename First, typename Promote>
[[nodiscard]] Result<paged::PageRef>
write_tree(CatalogWriter& writer, std::span<const Entry> leaves, std::size_t header, std::uint8_t max_height,
           MeasureLeaf&& measure_leaf, MeasureBranch&& measure_branch, EncodeLeaf&& encode_leaf,
           EncodeBranch&& encode_branch, First&& first, Promote&& promote) {
    const auto available = paged::kPagePayloadBytes - header;
    std::vector<Child> level;
    while (!leaves.empty()) {
        const auto count = group_size(leaves, available, 1, measure_leaf);
        if (!count) {
            return std::unexpected(count.error());
        }
        const auto page =
            writer.append([&](paged::PageRef ref) { return encode_leaf(ref, leaves.first(*count)); });
        if (!page) {
            return page;
        }
        level.push_back(first(leaves.front(), *page));
        leaves = leaves.subspan(*count);
    }
    return write_branches(
        writer, std::move(level), available, max_height, measure_branch, encode_branch,
        [&](std::span<const Child> group, paged::PageRef page) { return promote(group.front(), page); });
}

/// Writes schema chunks backward so each page can name its successor.
[[nodiscard]] Result<paged::PageRef> write_schema(CatalogWriter& writer, paged::SchemaOwner owner,
                                                  std::string_view name, std::span<const Column> columns,
                                                  std::span<const std::size_t> primary_key_columns) {
    const auto encoded =
        paged::encode_schema_definition(name, columns, kCatalogSchemaBytes, primary_key_columns);
    if (!encoded) {
        return std::unexpected(encoded.error());
    }
    paged::PageRef next;
    for (auto remaining = encoded->size(); remaining > 0;) {
        const auto offset = (remaining - 1) / paged::kSchemaChunkBytes * paged::kSchemaChunkBytes;
        const auto page = writer.append([&](paged::PageRef ref) {
            return paged::encode_schema_chunk(ref, writer.identity, owner, encoded->size(), offset, next,
                                              std::span(*encoded).subspan(offset, remaining - offset));
        });
        if (!page) {
            return page;
        }
        next = *page;
        remaining = offset;
    }
    return next;
}

[[nodiscard]] Result<paged::PageRef> write_schema(CatalogWriter& writer, paged::SchemaOwner owner,
                                                  std::string_view name, const Table& table) {
    return write_schema(writer, owner, name, table.columns, table.primary_key_columns);
}

/// Rounds a nonempty payload up to its overflow chunk count.
[[nodiscard]] std::size_t chunk_count(std::size_t bytes) noexcept {
    return (bytes - 1) / paged::kOverflowChunkBytes + 1;
}

/// Writes bounded overflow chunks, retaining their exact consecutive run when admitted.
[[nodiscard]] Result<paged::RowValueOverflow> write_overflow(CatalogWriter& writer,
                                                             paged::OverflowOwner owner,
                                                             std::span<const std::byte> bytes,
                                                             bool admit_contiguous = false) {
    const auto count = chunk_count(bytes.size());
    std::optional<paged::PageRef> run;
    if (admit_contiguous) {
        const auto first = writer.next();
        const auto last = writer.next(count - 1);
        if (first && last && first->birth == last->birth && last->id >= first->id &&
            last->id - first->id == count - 1) {
            run = *first;
        }
    }
    std::vector<paged::PageRef> references;
    if (!run) {
        references.reserve(count);
    }
    std::uint32_t ordinal = 0;
    for (std::size_t offset = 0; offset < bytes.size();) {
        const auto length = std::min(paged::kOverflowChunkBytes, bytes.size() - offset);
        const auto page = writer.append([&](paged::PageRef ref) {
            return paged::encode_overflow_chunk(ref, writer.identity, owner, ordinal,
                                                bytes.subspan(offset, length));
        });
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        if (run) {
            if (*page != paged::PageRef{run->id + ordinal, run->birth}) {
                return paged::page_error(ErrorCode::corruption, "paged overflow run destination differs");
            }
        } else {
            references.push_back(*page);
        }
        ++ordinal;
        offset += length;
    }
    if (run) {
        return paged::RowValueOverflow{owner.column, *run, paged::RowOverflowLayout::contiguous};
    }
    const auto index = writer.append([&](paged::PageRef ref) {
        return paged::encode_overflow_index(ref, writer.identity, owner, references);
    });
    if (!index) {
        return std::unexpected(index.error());
    }
    return paged::RowValueOverflow{owner.column, *index};
}

class SourceRows {
  public:
    /// Borrows the SQL encounter order: the consolidated prefix and then the delta.
    explicit SourceRows(const Table& table) noexcept
        : table_(table), base_rows_(table.base ? table.base->row_count : 0),
          inline_delta_(table.delta.stores_bigints() &&
                        table.columns.size() <= paged::kMaxInlineBigintRowColumns) {}

    /// Reports the combined logical length of the source row sequence.
    [[nodiscard]] std::size_t size() const noexcept {
        return base_rows_ + table_.delta.size();
    }

    /// Borrow an inline packed delta row directly when its shape was admitted.
    [[nodiscard]] std::span<const std::int64_t> inline_bigints(std::size_t row) const noexcept {
        return inline_delta_ && row >= base_rows_ ? table_.delta.bigints_at(row - base_rows_)
                                                  : std::span<const std::int64_t>{};
    }

    /// Reserve stable owners for native keys borrowed by the index builder.
    void reserve_keys(std::size_t column) {
        const auto base_keys = table_.base && !table_.base->bigint_cells(column).empty() ? base_rows_ : 0;
        const auto delta_keys = table_.delta.stores_bigints() ? table_.delta.size() : 0;
        native_keys_.reserve(base_keys + delta_keys);
    }

    /// Borrows each primary key once in row order through the final index build.
    [[nodiscard]] const Value& primary_key(std::size_t row, std::size_t column) {
        if (row < base_rows_) {
            const auto integers = table_.base->bigint_cells(column);
            return integers.empty() ? table_.base->columns[column][row]
                                    : native_keys_.emplace_back(integers[row]);
        }
        const auto ordinal = row - base_rows_;
        if (table_.delta.stores_bigints()) {
            return native_keys_.emplace_back(table_.delta.bigint_cell_at(ordinal, column));
        }
        return table_.delta[ordinal][column];
    }

    /// Recovers row schema order through a direct borrow or owned scratch.
    [[nodiscard]] std::span<const Value> values(std::size_t row) {
        if (row < base_rows_) {
            row_values_.clear();
            row_values_.reserve(table_.columns.size());
            Value scratch;
            for (std::size_t column = 0; column < table_.columns.size(); ++column) {
                row_values_.push_back(table_.base->read_cell(row, column, scratch));
            }
            return row_values_;
        }
        const auto ordinal = row - base_rows_;
        if (!table_.delta.stores_bigints()) {
            return table_.delta[ordinal];
        }
        table_.delta.copy_row(ordinal, row_values_);
        return row_values_;
    }

  private:
    const Table& table_;
    const std::size_t base_rows_;
    const bool inline_delta_;
    std::vector<Value> row_values_;
    std::vector<Value> native_keys_;
};

/// A checked interval of consecutive record pages, each with the same slot count.
struct RowPageRun {
    std::uint64_t first_page;
    std::uint32_t pages;
    std::uint16_t slots;
};

static_assert(sizeof(RowPageRun) <= 16);
static_assert(kMaxRows <= std::numeric_limits<std::uint32_t>::max());

class TableRowIds {
  public:
    explicit TableRowIds(const SqlRowIds& owner) noexcept : owner_(owner) {}

    /// The caller traverses the same admitted immutable table from ordinal zero.
    [[nodiscard]] std::uint64_t next() noexcept {
        const auto row = ordinal_++;
        return owner_.active() ? owner_.id_at_increasing(row, run_) : row + 1;
    }

  private:
    const SqlRowIds& owner_;
    std::size_t ordinal_{};
    std::size_t run_{};
};

/// Emit one leaf buffer and keep the first fence of each sealed leaf.
class RowDirectoryBuilder {
  public:
    RowDirectoryBuilder(CatalogWriter& writer, std::uint64_t table) noexcept
        : writer_(writer), table_(table) {}

    [[nodiscard]] Result<void> append(const paged::RowDirectoryEntry& entry) {
        entries_[count_++] = entry;
        return count_ == entries_.size() ? flush() : Result<void>{};
    }

    [[nodiscard]] Result<paged::PageRef> finish() {
        if (count_ != 0) {
            if (auto leaf = flush(); !leaf) {
                return std::unexpected(std::move(leaf.error()));
            }
        }
        auto root = write_branches(
            writer_, std::move(level_), paged::kPagePayloadBytes - paged::kRowDirectoryHeaderBytes,
            paged::kMaxRowDirectoryHeight,
            [](const auto&) -> Result<std::size_t> { return paged::kCountedRowDirectoryBranchEntryBytes; },
            [&](auto ref, auto height, auto group) {
                return paged::encode_row_directory_branch(ref, writer_.identity, table_, height, group, true);
            },
            [](auto group, auto page) {
                return paged::RowDirectoryChild{group.front().minimum, page,
                                                paged::row_directory_child_total(group)};
            });
        if (root) {
            writer_.remember_ranked_directory(table_, *root, true);
        }
        return root;
    }

  private:
    [[nodiscard]] Result<void> flush() {
        const auto page = writer_.append([&](paged::PageRef ref) {
            return paged::encode_row_directory_leaf(ref, writer_.identity, table_,
                                                    std::span(entries_).first(count_));
        });
        if (!page) {
            return std::unexpected(page.error());
        }
        level_.push_back({entries_.front().row_id, *page,
                          paged::row_directory_live_rows(std::span(entries_).first(count_))});
        count_ = 0;
        return {};
    }

    CatalogWriter& writer_;
    const std::uint64_t table_;
    std::array<paged::RowDirectoryEntry, paged::kMaxRowDirectoryLeafEntries> entries_;
    std::vector<paged::RowDirectoryChild> level_;
    std::size_t count_ = 0;
};

/// Reconstruct only one directory leaf at a time from the emitted record pages.
[[nodiscard]] Result<paged::PageRef> write_row_directory(CatalogWriter& writer, std::uint64_t table,
                                                         std::span<const RowPageRun> runs,
                                                         const SqlRowIds& identities,
                                                         std::size_t segment_rows = 0) {
    RowDirectoryBuilder directory(writer, table);
    TableRowIds rows(identities);
    const auto emit = [&](paged::RowLocation location) -> Result<void> {
        return directory.append({rows.next(), writer.generation, location});
    };
    for (std::size_t ordinal = 0; ordinal < segment_rows; ++ordinal) {
        if (auto added = emit(paged::SegmentRowLocation{writer.generation, ordinal}); !added) {
            return std::unexpected(std::move(added.error()));
        }
    }
    for (const auto& run : runs) {
        for (std::uint32_t offset = 0; offset < run.pages; ++offset) {
            const paged::PageRef page{run.first_page + offset, writer.generation};
            for (std::uint16_t slot = 1; slot <= run.slots; ++slot) {
                if (auto added = emit(paged::RowRecordLocation{page, slot}); !added) {
                    return std::unexpected(std::move(added.error()));
                }
            }
        }
    }
    return directory.finish();
}

/// Compare admitted keys under their shared scalar type.
[[nodiscard]] bool less_source_key(const Value& left, const Value& right) {
    // All keys of an admitted table have exactly the declared finite type.
    return left < right;
}

/// Sorts primary entries and packs leaves and branches within page limits.
[[nodiscard]] Result<paged::PageRef> write_primary_index(CatalogWriter& writer,
                                                         paged::PrimaryIndexBinding binding,
                                                         std::span<paged::PrimaryIndexEntry> entries) {
    const auto less = [](const auto& left, const auto& right) {
        return less_source_key(left.key.get(), right.key.get());
    };
    if (!std::ranges::is_sorted(entries, less)) {
        std::ranges::sort(entries, less);
    }
    const auto key_bytes = [&](const Value& key, std::size_t slot) -> Result<std::size_t> {
        const auto bytes = paged::primary_index_key_extent(binding.key_type, key);
        if (!bytes) {
            return std::unexpected(bytes.error());
        }
        return slot + *bytes;
    };
    return write_tree<paged::PrimaryIndexEntry, paged::PrimaryIndexChild>(
        writer, entries, paged::kPrimaryIndexHeaderBytes, paged::kMaxPrimaryIndexHeight,
        [&](const auto& entry) { return key_bytes(entry.key.get(), paged::kPrimaryIndexLeafSlotBytes); },
        [&](const auto& child) {
            return key_bytes(child.minimum.get(), paged::kPrimaryIndexBranchSlotBytes);
        },
        [&](auto ref, auto group) {
            return paged::encode_primary_index_leaf(ref, writer.identity, binding, group);
        },
        [&](auto ref, auto height, auto group) {
            return paged::encode_primary_index_branch(ref, writer.identity, binding, height, group);
        },
        [](const auto& entry, auto page) {
            return paged::PrimaryIndexChild{entry.key, page, entry.overflow};
        },
        [](const auto& child, auto page) {
            return paged::PrimaryIndexChild{child.minimum, page, child.overflow};
        });
}

/// Write a checked canonical tuple sequence one leaf at a time.
template <std::invocable<std::size_t> Read>
    requires std::same_as<std::invoke_result_t<Read, std::size_t>, Result<paged::BigintPairIndexEntry>>
[[nodiscard]] Result<paged::PageRef>
write_pair_index(CatalogWriter& writer, paged::PrimaryIndexBinding binding, std::size_t count, Read&& next) {
    std::vector<paged::BigintPairIndexChild> level;
    std::array<paged::BigintPairIndexEntry, paged::kMaxBigintPairLeafEntries> entries;
    std::optional<paged::BigintPairKey> previous;
    for (std::size_t ordinal = 0; ordinal < count;) {
        const auto group = std::span{entries}.first(std::min(entries.size(), count - ordinal));
        for (auto& entry : group) {
            auto read = next(ordinal++);
            if (!read) {
                return std::unexpected(std::move(read.error()));
            }
            if (previous && *previous >= read->key) {
                return paged::page_error(ErrorCode::corruption,
                                         "paged replacement tuple keys are not increasing");
            }
            previous = read->key;
            entry = *read;
        }
        auto leaf = writer.append([&](paged::PageRef ref) {
            return paged::encode_bigint_pair_index_leaf(ref, writer.identity, binding, group);
        });
        if (!leaf) {
            return leaf;
        }
        level.push_back({group.front().key, *leaf});
    }
    return write_branches(
        writer, std::move(level), paged::kPagePayloadBytes - paged::kPrimaryIndexHeaderBytes,
        paged::kMaxPrimaryIndexHeight,
        [](const auto&) -> Result<std::size_t> {
            return paged::kPrimaryIndexBranchSlotBytes + paged::kBigintPairKeyBytes;
        },
        [&](auto ref, auto height, auto group) {
            return paged::encode_bigint_pair_index_branch(ref, writer.identity, binding, height, group);
        },
        [](auto group, auto page) { return paged::BigintPairIndexChild{group.front().minimum, page}; });
}

[[nodiscard]] Result<paged::BigintPairKey> read_pair_cells(std::span<const Value> row,
                                                           paged::PrimaryIndexBinding binding) {
    const auto* first = std::get_if<std::int64_t>(&row[binding.key_column]);
    const auto* second = std::get_if<std::int64_t>(&row[*binding.second_key_column]);
    if (!first || !second) {
        return paged::page_error(ErrorCode::corruption, "paged primary tuple differs from schema");
    }
    return paged::BigintPairKey{*first, *second};
}

struct BigintIndexFence {
    std::int64_t minimum;
    paged::PageRef page;
};

/// Stream the checked packed keys through the same codecs and group boundaries.
[[nodiscard]] Result<paged::PageRef>
write_ordered_bigint_index(CatalogWriter& writer, paged::PrimaryIndexBinding binding, const Table& table) {
    constexpr auto leaf_capacity = paged::kMaxBigintPrimaryIndexLeafEntries;
    static_assert(leaf_capacity >= paged::kMaxBigintPrimaryIndexBranchEntries);
    const auto width = table.columns.size();
    const auto count = table.delta.size();
    const auto capacity = std::min(count, leaf_capacity);
    std::vector<BigintIndexFence> level;
    std::vector<Value> keys;
    std::vector<paged::PrimaryIndexEntry> entries;
    keys.reserve(capacity);
    entries.reserve(capacity);

    TableRowIds identities(table.row_ids);
    std::span<const std::int64_t> cells;
    for (std::size_t ordinal = 0; ordinal < count;) {
        entries.clear();
        keys.clear();
        const auto group = std::min(leaf_capacity, count - ordinal);
        for (std::size_t index = 0; index < group; ++index, ++ordinal) {
            if (cells.empty()) {
                cells = table.delta.bigint_block_at(ordinal);
            }
            const auto& key = keys.emplace_back(cells[binding.key_column]);
            entries.push_back({std::cref(key), identities.next()});
            cells = cells.subspan(width);
        }
        const auto leaf = writer.append([&](paged::PageRef ref) {
            return paged::encode_primary_index_leaf(ref, writer.identity, binding, entries);
        });
        if (!leaf) {
            return leaf;
        }
        level.push_back({std::get<std::int64_t>(keys.front()), *leaf});
    }

    entries.clear();
    std::vector<paged::PrimaryIndexChild> children;
    constexpr auto available = paged::kPagePayloadBytes - paged::kPrimaryIndexHeaderBytes;
    return write_branches(
        writer, std::move(level), available, paged::kMaxPrimaryIndexHeight,
        [](const BigintIndexFence&) -> Result<std::size_t> {
            return paged::kPrimaryIndexBranchSlotBytes + sizeof(std::int64_t);
        },
        [&](paged::PageRef ref, std::uint8_t height, std::span<const BigintIndexFence> group) {
            children.clear();
            keys.clear();
            children.reserve(group.size());
            for (const auto& fence : group) {
                const auto& key = keys.emplace_back(fence.minimum);
                children.push_back({std::cref(key), fence.page});
            }
            return paged::encode_primary_index_branch(ref, writer.identity, binding, height, children);
        },
        [](std::span<const BigintIndexFence> group, paged::PageRef page) {
            return BigintIndexFence{group.front().minimum, page};
        });
}

/// Packs catalog names and separator keys into a bounded tree.
[[nodiscard]] Result<paged::PageRef> write_name_tree(CatalogWriter& writer,
                                                     std::span<const paged::CatalogNameEntry> entries) {
    return write_tree<paged::CatalogNameEntry, paged::CatalogNameChild>(
        writer, entries, paged::kCatalogNameHeaderBytes, paged::kMaxCatalogNameHeight,
        [](const auto& entry) -> Result<std::size_t> { return paged::catalog_name_leaf_entry_bytes(entry); },
        [](const auto& child) -> Result<std::size_t> {
            return paged::catalog_name_branch_entry_bytes(child);
        },
        [&](auto ref, auto group) { return paged::encode_catalog_name_leaf(ref, writer.identity, group); },
        [&](auto ref, auto height, auto group) {
            return paged::encode_catalog_name_branch(ref, writer.identity, height, group);
        },
        [](const auto& entry, auto page) {
            return paged::CatalogNameChild{entry.name, page, entry.overflow};
        },
        [](const auto& child, auto page) {
            return paged::CatalogNameChild{child.minimum, page, child.overflow};
        });
}

class PackedRows {
  public:
    using PackedLocations =
        std::function<Result<void>(paged::PageRef, std::span<const paged::RowRecordImage>)>;

    /// Bind one bounded table to its private page writer.
    PackedRows(CatalogWriter& writer, paged::SchemaOwner owner, PackedLocations emit = {}) noexcept
        : writer_(writer), owner_(owner), emit_(std::move(emit)) {}

    PackedRows(const PackedRows&) = delete;
    PackedRows& operator=(const PackedRows&) = delete;

    /// Keep a private owner for a generic record until the synchronous flush.
    [[nodiscard]] Result<void> add(std::uint64_t row, std::vector<std::byte> bytes) {
        if (auto room = prepare_slot(row, bytes.size()); !room) {
            return room;
        }
        // Moving the vector owner retains the allocation borrowed by each slot.
        stage(row, generic_.emplace_back(std::move(bytes)));
        return {};
    }

    /// Encode straight into the current page's bounded record scratch.
    [[nodiscard]] Result<void> add_bigints(std::uint64_t row, std::span<const std::int64_t> values) {
        return add_inline_bigints(row, values);
    }

    /// Copy an admitted stream from the private row owner into the same record scratch.
    [[nodiscard]] Result<void> add_bigints(std::uint64_t row, paged::CheckedInlineBigintStream values) {
        return add_inline_bigints(row, values);
    }

    /// Write pending records, then record the checked physical page and slot count.
    [[nodiscard]] Result<void> flush() {
        if (records_.empty()) {
            return {};
        }
        const auto page = writer_.append([&](paged::PageRef ref) {
            return paged::encode_row_page(ref, writer_.identity, owner_.table_id, owner_.schema_version,
                                          records_, packing_);
        });
        if (!page) {
            return std::unexpected(page.error());
        }
        const auto slots = static_cast<std::uint16_t>(records_.size());
        if (emit_) {
            if (auto emitted = emit_(*page, records_); !emitted) {
                return emitted;
            }
        } else if (!runs_.empty() && runs_.back().slots == slots &&
                   page->id - runs_.back().first_page == runs_.back().pages) {
            // A run cannot contain more pages than the admitted number of records.
            ++runs_.back().pages;
        } else {
            runs_.push_back({page->id, 1, slots});
        }
        records_.clear();
        generic_.clear();
        inline_used_ = 0;
        packing_ = paged::RowPagePacking::relative_birth;
        used_ = paged::row_page_header_bytes(packing_);
        return {};
    }

    [[nodiscard]] std::span<const RowPageRun> runs() const noexcept {
        return runs_;
    }

  private:
    template <typename Cells>
        requires(std::same_as<Cells, std::span<const std::int64_t>> ||
                 std::same_as<Cells, paged::CheckedInlineBigintStream>)
    [[nodiscard]] Result<void> add_inline_bigints(std::uint64_t row, Cells values) {
        const auto tagged_extent = paged::inline_bigint_row_extent(values.size());
        if (tagged_extent == 0) {
            return paged::page_error(ErrorCode::invalid_argument, "invalid inline BIGINT row extent");
        }
        constexpr auto compact_capacity = paged::compact_bigint_row_extent(paged::kMaxInlineBigintRowColumns);
        static_assert(paged::narrow_bigint_row_extent(paged::kMaxInlineBigintRowColumns, true) <=
                      compact_capacity);
        std::array<std::byte, compact_capacity> compact_bytes;
        const auto scratch = std::span{compact_bytes};
        const auto narrow = scratch.first(paged::narrow_bigint_row_extent(values.size(), true));
        auto packed_extent =
            narrow.empty() ? std::size_t{0} : paged::try_encode_narrow_bigint_row(values, narrow);
        if (packed_extent == 0) {
            const auto compact = scratch.first(paged::compact_bigint_row_extent(values.size()));
            if (!compact.empty() && paged::try_encode_compact_bigint_row(values, compact)) {
                packed_extent = compact.size();
            }
        }
        const auto extent = packed_extent != 0 ? packed_extent : tagged_extent;
        if (auto room = prepare_slot(row, extent); !room) {
            return room;
        }
        // The successful page charge also bounds the subset of native record bytes.
        auto record = std::span(inline_records_).subspan(inline_used_, extent);
        if (packed_extent != 0) {
            std::ranges::copy(scratch.first(packed_extent), record.begin());
        } else if (auto encoded = paged::encode_inline_bigint_row(values, record); !encoded) {
            return encoded;
        }
        stage(row, record);
        inline_used_ += extent;
        return {};
    }

    [[nodiscard]] Result<void> prepare_slot(std::uint64_t row, std::size_t extent) {
        if (extent > paged::kMaxInlineRowBytes) {
            return paged::page_error(ErrorCode::limit, "paged row records exceed the page extent");
        }
        static_assert(paged::kRelativeRowPageHeaderBytes + 2 * paged::kRelativeRowPageSlotBytes <=
                      paged::kRowPageHeaderBytes + paged::kRowPageSlotBytes);
        if (records_.size() == paged::kMaxRowPageSlots) {
            return flush();
        }
        if (packing_ == paged::RowPagePacking::relative_birth && !records_.empty()) {
            const auto first_row = records_.front().row_id;
            if (row < first_row || row - first_row > std::numeric_limits<std::uint16_t>::max()) {
                // The private relative extent already contains every payload byte. Expand only the
                // geometry if the ordinary prefix and this row fit together.
                constexpr auto delta = paged::kRowPageSlotBytes - paged::kRelativeRowPageSlotBytes;
                const auto ordinary = paged::kRowPageHeaderBytes +
                                      (used_ - paged::kRelativeRowPageHeaderBytes) + records_.size() * delta;
                if (ordinary > paged::kPagePayloadBytes ||
                    paged::kRowPageSlotBytes + extent > paged::kPagePayloadBytes - ordinary) {
                    return flush();
                }
                packing_ = paged::RowPagePacking::ordinary;
                used_ = ordinary;
            }
        }
        const auto charge = paged::row_page_slot_bytes(packing_) + extent;
        return charge > paged::kPagePayloadBytes - used_ ? flush() : Result<void>{};
    }

    void stage(std::uint64_t row, std::span<const std::byte> bytes) {
        records_.push_back({row, writer_.generation, bytes});
        used_ += paged::row_page_slot_bytes(packing_) + bytes.size();
    }

    CatalogWriter& writer_;
    paged::SchemaOwner owner_;
    PackedLocations emit_;
    paged::RowPagePacking packing_ = paged::RowPagePacking::relative_birth;
    std::size_t used_ = paged::kRelativeRowPageHeaderBytes;
    std::size_t inline_used_ = 0;
    std::vector<RowPageRun> runs_;
    std::array<std::byte, paged::kMaxInlineRowBytes> inline_records_;
    std::vector<std::vector<std::byte>> generic_;
    std::vector<paged::RowRecordImage> records_;
};

/// Encodes a row and moves oversized value fields into owned overflow pages.
[[nodiscard]] Result<std::vector<std::byte>> write_row_values(CatalogWriter& writer, paged::SchemaOwner owner,
                                                              std::uint64_t row,
                                                              std::span<const Value> values,
                                                              std::span<const Column> columns,
                                                              std::vector<paged::RowValueOverflow>& refs) {
    const auto extent = paged::measure_row_value_stream(values, columns, paged::kMaxRowValueStreamBytes);
    if (!extent) {
        return std::unexpected(extent.error());
    }
    refs.clear();
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto* text = std::get_if<std::string>(&values[i]);
        if (!text || text->size() <= paged::kInlineTextBytes) {
            continue;
        }
        const auto column = static_cast<std::uint32_t>(i);
        const auto overflow = write_overflow(
            writer, {owner.table_id, row, column, text->size()}, std::as_bytes(std::span(*text)),
            *extent <= paged::kMaxInlineRowValueStreamBytes && !columns[i].primary_key);
        if (!overflow) {
            return std::unexpected(overflow.error());
        }
        refs.push_back(*overflow);
    }

    std::size_t external_pages = 0;
    std::optional<paged::PageRef> stream;
    if (*extent > paged::kMaxInlineRowValueStreamBytes) {
        external_pages = chunk_count(*extent) + 1;
        const auto index = writer.next(external_pages - 1);
        if (!index) {
            return std::unexpected(index.error());
        }
        stream = *index;
    }
    // The packed row page will follow all of its overflow pages in the stage.
    const auto row_page = writer.next(external_pages);
    if (!row_page) {
        return std::unexpected(row_page.error());
    }
    auto encoded = paged::encode_row_values(values, columns, *row_page, refs, stream, *extent);
    if (!encoded) {
        return std::unexpected(encoded.error());
    }
    if (stream) {
        const auto index =
            write_overflow(writer, {owner.table_id, row, paged::kRowValueStreamOwnerColumn, *extent},
                           encoded->external_stream);
        if (!index) {
            return std::unexpected(index.error());
        }
        if (index->layout != paged::RowOverflowLayout::indexed || index->ref != *stream) {
            return paged::page_error(ErrorCode::corruption,
                                     "paged row overflow key differs from planned value");
        }
    }
    return std::move(encoded->record);
}

/// Append the descriptor and bind its checked physical reference to the name entry.
[[nodiscard]] Result<paged::CatalogNameEntry> write_descriptor(CatalogWriter& writer, std::string_view name,
                                                               const paged::TableDescriptor& descriptor) {
    const auto page = writer.append(
        [&](paged::PageRef ref) { return paged::encode_table_descriptor(ref, writer.identity, descriptor); });
    if (!page) {
        return std::unexpected(page.error());
    }
    paged::CatalogNameEntry entry{name, descriptor.table_id, *page};
    if (name.size() > kInlineNameBudget) {
        entry.overflow =
            paged::CatalogNameOverflow{descriptor.schema, descriptor.table_id, descriptor.schema_version};
    }
    return entry;
}

/// Admit the column codec only when the exact planned page count fits the placement bound.
[[nodiscard]] std::size_t column_prefix_rows(std::size_t count, std::span<const Column> columns) {
    if (count == 0 || !paged::supports_column_segment_schema(columns)) {
        return 0;
    }
    constexpr std::size_t fixed_frames = 32;
    constexpr std::size_t frame_ratio = 4;
    static_assert(kMaxCells <= std::numeric_limits<std::size_t>::max() / paged::kInlineBigintCellBytes);
    if (count > kMaxCells / columns.size()) {
        return 0;
    }
    constexpr auto max_coordinate_bytes = std::size_t{10};
    static_assert(kMaxCells <= std::numeric_limits<std::size_t>::max() / max_coordinate_bytes);
    std::size_t width = 0;
    for (const auto& column : columns) {
        width += paged::coordinate_cell_bytes(column.type);
    }
    const auto row_bytes = count * width;
    const auto row_pages = 1 + (row_bytes - 1) / paged::kPagePayloadBytes;
    const auto pages = paged::column_segment_page_count(count, columns.size());
    return pages && *pages <= fixed_frames + frame_ratio * row_pages ? count : 0;
}

[[nodiscard]] std::size_t column_prefix_rows(const Table& table) {
    return table.base ? column_prefix_rows(table.base->row_count, table.columns) : 0;
}

/// Stage an immutable prefix in bounded column tiles without forming row values.
[[nodiscard]] Result<paged::PageRef> write_paged_columns(CatalogWriter& writer, paged::SchemaOwner owner,
                                                         const Table& table, std::size_t count) {
    if (count == 0) {
        return paged::PageRef{};
    }
    const auto pages = paged::column_segment_page_count(count, table.columns.size());
    if (!pages) {
        return std::unexpected(pages.error());
    }
    if (auto room = writer.next(static_cast<std::size_t>(*pages - 1)); !room) {
        return std::unexpected(room.error());
    }
    const paged::ColumnSegmentBinding binding{owner.table_id, owner.schema_version, writer.generation};
    TableRowIds identities(table.row_ids);
    const auto witness = [&](std::uint64_t) -> Result<paged::SegmentRowWitness> {
        return paged::SegmentRowWitness{identities.next(), writer.generation};
    };
    const auto source = [&](std::uint64_t ordinal, std::uint32_t column, std::span<std::int64_t> values,
                            std::span<std::uint64_t> validity) -> Result<void> {
        const auto begin = static_cast<std::size_t>(ordinal);
        const auto native = table.base->bigint_cells(column);
        if (!native.empty()) {
            std::ranges::copy(native.subspan(begin, values.size()), values.begin());
            return {};
        }
        const auto cells = std::span(table.base->columns[column]).subspan(begin, values.size());
        for (std::size_t index = 0; index < values.size(); ++index) {
            const auto coordinate = paged::encode_segment_coordinate(table.columns[column], cells[index]);
            if (!coordinate) {
                return std::unexpected(coordinate.error());
            }
            if (*coordinate) {
                values[index] = **coordinate;
                if (!validity.empty()) {
                    validity[index / 64] |= std::uint64_t{1} << (index % 64);
                }
            }
        }
        return {};
    };
    const auto append = [&](const paged::SegmentPageEncoder& encoder) { return writer.append(encoder); };
    return paged::write_column_segment(writer.identity, binding, count, table.columns, witness, source,
                                       append);
}

/// Write typed rows and indexes. An existing name keeps its immutable schema and identity.
[[nodiscard]] Result<paged::CatalogNameEntry> write_table(CatalogWriter& writer, std::uint64_t table_id,
                                                          std::string_view name, const Table& table,
                                                          const paged::TableDescriptor* previous = nullptr) {
    const paged::SchemaOwner owner{table_id, previous ? previous->schema_version : 1};
    const auto schema =
        previous ? Result<paged::PageRef>{previous->schema} : write_schema(writer, owner, name, table);
    if (!schema) {
        return std::unexpected(schema.error());
    }
    const auto primary = std::ranges::find(table.columns, true, &Column::primary_key);
    const auto primary_column = static_cast<std::size_t>(primary - table.columns.begin());

    SourceRows rows(table);
    const auto durable_ids = table.row_ids.active();
    const auto high_water = durable_ids ? table.row_ids.high_water() : rows.size();
    if ((durable_ids && table.row_ids.size() != rows.size()) ||
        (previous && high_water < previous->row_id_high_water)) {
        return paged::page_error(ErrorCode::invalid_argument, "paged row identity owner differs");
    }
    const auto segment_rows = column_prefix_rows(table);
    const auto segment = write_paged_columns(writer, owner, table, segment_rows);
    if (!segment) {
        return std::unexpected(segment.error());
    }
    PackedRows packed(writer, owner);
    std::vector<paged::PrimaryIndexEntry> keys;
    const auto pair_binding = paged::bigint_pair_index_binding(table_id, owner.schema_version, table.columns,
                                                               table.primary_key_columns);
    std::vector<paged::BigintPairIndexEntry> pair_keys;
    if (pair_binding) {
        pair_keys.reserve(rows.size());
    }
    const bool packed_primary = primary != table.columns.end() && primary->type == SqlType::bigint &&
                                !table.base && table.delta.stores_bigints() &&
                                table.columns.size() <= paged::kMaxInlineBigintRowColumns;
    const bool collect_keys = primary != table.columns.end() && !packed_primary;
    if (collect_keys) {
        keys.reserve(rows.size());
        rows.reserve_keys(primary_column);
    }
    bool increasing = packed_primary;
    std::int64_t previous_key = 0;
    std::vector<paged::RowValueOverflow> refs;
    TableRowIds identities(table.row_ids);
    std::uint64_t previous_row = 0;
    for (std::size_t position = 0; position < rows.size(); ++position) {
        const auto row_id = identities.next();
        if (row_id <= previous_row || row_id > high_water) {
            return paged::page_error(ErrorCode::invalid_argument, "paged row identities are not ordered");
        }
        previous_row = row_id;
        const auto integers = rows.inline_bigints(position);
        if (position >= segment_rows) {
            auto written =
                integers.empty()
                    ? write_row_values(writer, owner, row_id, rows.values(position), table.columns, refs)
                          .and_then([&](auto&& record) { return packed.add(row_id, std::move(record)); })
                    : packed.add_bigints(row_id, integers);
            if (!written) {
                return std::unexpected(std::move(written.error()));
            }
        }
        if (pair_binding) {
            auto key =
                integers.empty()
                    ? read_pair_cells(rows.values(position), *pair_binding)
                    : Result<paged::BigintPairKey>{paged::BigintPairKey{
                          integers[pair_binding->key_column], integers[*pair_binding->second_key_column]}};
            if (!key) {
                return std::unexpected(std::move(key.error()));
            }
            pair_keys.push_back({*key, row_id});
        }
        if (increasing) {
            const auto key = integers[primary_column];
            increasing = position == 0 || previous_key < key;
            previous_key = key;
        }
        if (collect_keys) {
            const auto& key = rows.primary_key(position, primary_column);
            std::optional<paged::PrimaryIndexOverflow> overflow;
            const auto* text = std::get_if<std::string>(&key);
            if (text && text->size() > paged::kMaxInlinePrimaryKeyBytes) {
                const auto ref = std::ranges::find(refs, primary_column, &paged::RowValueOverflow::column);
                if (ref == refs.end() || ref->layout != paged::RowOverflowLayout::indexed) {
                    return paged::page_error(ErrorCode::corruption,
                                             "paged row overflow key differs from planned value");
                }
                overflow = paged::PrimaryIndexOverflow{row_id, ref->ref};
            }
            keys.push_back({std::cref(key), row_id, overflow});
        }
    }
    if (auto flushed = packed.flush(); !flushed) {
        return std::unexpected(std::move(flushed.error()));
    }
    const auto directory = write_row_directory(writer, table_id, packed.runs(), table.row_ids, segment_rows);
    if (!directory) {
        return std::unexpected(directory.error());
    }

    paged::PageRef index;
    if (primary != table.columns.end() && rows.size() != 0) {
        const paged::PrimaryIndexBinding binding{table_id, owner.schema_version, primary->type,
                                                 static_cast<std::uint32_t>(primary_column)};
        if (packed_primary && !increasing) {
            // Replay every logical row in the same order used by ordinary index preparation.
            keys.reserve(rows.size());
            rows.reserve_keys(primary_column);
            TableRowIds ordered_ids(table.row_ids);
            for (std::size_t ordinal = 0; ordinal < rows.size(); ++ordinal) {
                keys.push_back({std::cref(rows.primary_key(ordinal, primary_column)), ordered_ids.next()});
            }
        }
        const auto root = increasing ? write_ordered_bigint_index(writer, binding, table)
                                     : write_primary_index(writer, binding, keys);
        if (!root) {
            return std::unexpected(root.error());
        }
        index = *root;
    } else if (pair_binding && !pair_keys.empty()) {
        if (!std::ranges::is_sorted(pair_keys, {}, &paged::BigintPairIndexEntry::key)) {
            std::ranges::sort(pair_keys, {}, &paged::BigintPairIndexEntry::key);
        }
        auto root = write_pair_index(
            writer, *pair_binding, pair_keys.size(),
            [&](std::size_t ordinal) -> Result<paged::BigintPairIndexEntry> { return pair_keys[ordinal]; });
        if (!root) {
            return std::unexpected(std::move(root.error()));
        }
        index = *root;
    }
    const paged::TableDescriptor descriptor{table_id,          owner.schema_version,
                                            writer.generation, high_water,
                                            table.storage,     *schema,
                                            *directory,        index,
                                            *segment,          table.base ? table.base->row_count : 0};
    return write_descriptor(writer, name, descriptor);
}

/// Compare immutable schema declarations before retaining their actual qualified schema reference.
[[nodiscard]] bool same_replacement_column(const Column& left, const Column& right) {
    const auto fields = [](const Column& column) {
        return std::tie(column.name, column.type, column.primary_key, column.nullable, column.max_length,
                        column.decimal_precision, column.decimal_scale, column.fractional_seconds_precision,
                        column.interval_qualifier);
    };
    return fields(left) == fields(right);
}

/// Compare the exact checked representation, including distinctions ignored by SQL equality.
[[nodiscard]] bool same_placement_value(const Value& left, const Value& right) noexcept {
    if (left.index() != right.index() || left.valueless_by_exception() || right.valueless_by_exception()) {
        return false;
    }
    if (const auto* real = std::get_if<double>(&left)) {
        return std::bit_cast<std::uint64_t>(*real) == std::bit_cast<std::uint64_t>(std::get<double>(right));
    }
    if (const auto* decimal = std::get_if<Decimal>(&left)) {
        const auto& other = std::get<Decimal>(right);
        return decimal->scale() == other.scale() && decimal->coefficient() == other.coefficient();
    }
    return left == right;
}

/// The raw planner has no private placement witness; its complete checked predecessor is the proof.
[[nodiscard]] Result<void> prove_raw_consolidation(const paged::File& file, const paged::Anchor& base,
                                                   const CatalogState& candidate,
                                                   const std::set<std::string, std::less<>>& changed) {
    const auto mismatch = [] {
        return paged::page_error(ErrorCode::invalid_argument, "paged consolidation differs from predecessor");
    };
    const Table* selected = nullptr;
    std::optional<TableRowIds> ids;
    std::size_t verified_tables = 0;
    std::size_t rows = 0;
    std::size_t width = 0;
    std::size_t cells = 0;
    std::size_t bytes = kCatalogEnvelopeBytes;
    const PagedCatalogVisitor visitor{
        .table = [&](const paged::TableDescriptor& descriptor,
                     const paged::SchemaDefinition& schema) -> Result<void> {
            rows = 0;
            width = schema.columns.size();
            selected = nullptr;
            ids.reset();
            if (width == 0 || width > kMaxColumns || descriptor.consolidated_rows > kMaxRows ||
                descriptor.consolidated_rows > (kMaxCells - cells) / width) {
                return plan_limit();
            }
            const auto header =
                measure_catalog_table_header(schema.table_name, schema.columns, schema.primary_key_columns);
            if (!header) {
                return std::unexpected(header.error());
            }
            if (*header > kMaxCatalogBytes - bytes) {
                return plan_limit();
            }
            bytes += *header;
            if (!changed.contains(schema.table_name)) {
                return {};
            }
            const auto found = candidate.tables.find(schema.table_name);
            if (found == candidate.tables.end()) {
                return mismatch();
            }
            const auto& table = found->second;
            if (!table.base || table.base->row_count == 0 || !table.delta.empty() ||
                !table.row_ids.active() || table.row_ids.size() != table.base->row_count ||
                table.row_ids.high_water() != descriptor.row_id_high_water ||
                table.storage != descriptor.requested_layout || table.revision != candidate.generation ||
                !std::ranges::equal(schema.columns, table.columns, same_replacement_column) ||
                schema.primary_key_columns != table.primary_key_columns ||
                table.base->columns.size() != width ||
                (table.base->bigint_column_slots() != 0 && table.base->bigint_column_slots() != width)) {
                return mismatch();
            }
            for (std::size_t column = 0; column < width; ++column) {
                const auto native = table.base->bigint_cells(column);
                if (native.empty()) {
                    if (table.base->columns[column].size() != table.base->row_count) {
                        return mismatch();
                    }
                } else if (native.size() != table.base->row_count || !table.base->columns[column].empty() ||
                           !ColumnSegment::stores_dense_bigints(table.columns[column])) {
                    return mismatch();
                }
            }
            selected = &table;
            ids.emplace(table.row_ids);
            return {};
        },
        .row = [&](const paged::TableDescriptor&, std::uint64_t id, std::uint64_t,
                   const Row& row) -> Result<void> {
            if (rows == kMaxRows || width > kMaxCells - cells) {
                return plan_limit();
            }
            if (row.values.size() != width) {
                return paged::page_error(ErrorCode::corruption,
                                         "paged consolidation predecessor row differs");
            }
            auto measured = measure_catalog_append(std::span<const Row>{&row, 1}, bytes);
            if (!measured) {
                return std::unexpected(measured.error());
            }
            bytes = *measured;
            cells += width;
            if (selected) {
                if (rows >= selected->base->row_count || ids->next() != id) {
                    return mismatch();
                }
                Value scratch;
                for (std::size_t column = 0; column < width; ++column) {
                    if (!same_placement_value(row.values[column],
                                              selected->base->read_cell(rows, column, scratch))) {
                        return mismatch();
                    }
                }
            }
            ++rows;
            return {};
        },
        .finish_table = [&](const paged::TableDescriptor& descriptor,
                            const PagedCatalogTableSummary& summary) -> Result<void> {
            if (rows != summary.live_rows || rows < descriptor.consolidated_rows) {
                return paged::page_error(ErrorCode::corruption,
                                         "paged consolidation predecessor count differs");
            }
            if (selected) {
                if (rows != selected->base->row_count) {
                    return mismatch();
                }
                ++verified_tables;
            }
            return {};
        }};
    // Account for reachable page walks and repeated checked key/overflow reads per cell.
    // The slot and chunk maxima are deliberately conservative even for external key fences.
    constexpr std::uint64_t slots = paged::kPagePayloadBytes / paged::kPrimaryIndexLeafSlotBytes;
    constexpr std::uint64_t max_cell_reads =
        (1 + paged::kMaxPrimaryIndexHeight) * (4 + 8 * slots * (1 + paged::kMaxOverflowChunks));
    constexpr std::uint64_t repeated_reads = kMaxCells * max_cell_reads;
    static_assert(paged::kMaxPageId <= (std::numeric_limits<std::uint64_t>::max() - repeated_reads) / 4);
    const PagedCatalogReadLimits limits{
        .max_page_reads = 4 * base.high_water + repeated_reads,
        .max_tables = kMaxTables,
        .schema_bytes = kCatalogSchemaBytes,
        .row_bytes = kMaxCatalogBytes + paged::kMaxRowValueStreamBytes,
        .defer_composite_keys = true,
    };
    if (auto scanned = read_paged_catalog(file, limits, visitor); !scanned) {
        return std::unexpected(std::move(scanned.error()));
    }
    if (verified_tables != changed.size()) {
        return mismatch();
    }
    const auto retained = file.anchor();
    if (!retained) {
        return std::unexpected(retained.error());
    }
    if (*retained != base) {
        return paged::page_error(ErrorCode::conflict, "paged consolidation predecessor changed");
    }
    return {};
}

/// A checked row or index payload stays reachable during a pure placement change.
[[nodiscard]] Result<paged::CatalogNameEntry>
write_consolidated_descriptor(CatalogWriter& writer, std::string_view name, const Table& table,
                              paged::TableDescriptor descriptor) {
    if (!table.base || table.base->row_count == 0 || !table.delta.empty() || !table.row_ids.active() ||
        table.row_ids.size() != table.base->row_count ||
        table.row_ids.high_water() != descriptor.row_id_high_water ||
        table.storage != descriptor.requested_layout || table.revision != writer.generation) {
        return paged::page_error(ErrorCode::invalid_argument, "paged consolidation owner differs");
    }
    descriptor.consolidated_rows = table.base->row_count;
    // This raw catalog helper has no private source/placement witness. Conservatively
    // advance the logical revision even when its caller supplies a placement change.
    descriptor.advance_logical_revision(writer.generation);
    if (const auto count = column_prefix_rows(table); count != 0) {
        const auto segment =
            write_paged_columns(writer, {descriptor.table_id, descriptor.schema_version}, table, count);
        if (!segment) {
            return std::unexpected(segment.error());
        }
        const auto directory = write_row_directory(writer, descriptor.table_id, {}, table.row_ids, count);
        if (!directory) {
            return std::unexpected(directory.error());
        }
        // Pure placement preserves all key values and RowIds, so the existing index stays valid.
        descriptor.segment_manifest = *segment;
        descriptor.row_directory = *directory;
    } else if (!descriptor.segment_manifest.is_null()) {
        return write_table(writer, descriptor.table_id, name, table, &descriptor);
    }
    return write_descriptor(writer, name, descriptor);
}

/// Packs the checked name tree, persistent TableId high water and the root set.
[[nodiscard]] Result<paged::Anchor> finish_catalog(CatalogWriter& writer,
                                                   std::span<const paged::CatalogNameEntry> entries,
                                                   std::uint64_t table_high_water, paged::RootSet roots) {
    const auto root = write_name_tree(writer, entries);
    if (!root) {
        return std::unexpected(root.error());
    }
    const auto identity_root = writer.append([&](paged::PageRef ref) {
        return encode_catalog_identity_root(ref, writer.identity, {table_high_water, *root});
    });
    if (!identity_root) {
        return std::unexpected(identity_root.error());
    }
    return writer.finish(*identity_root, roots);
}

/// Lower bound record and directory frames without reading any cell.
[[nodiscard]] std::size_t minimum_row_pages(std::size_t rows) noexcept {
    constexpr auto max_record_slots =
        (paged::kPagePayloadBytes - paged::kRowPageHeaderBytes) / paged::kRowPageSlotBytes;
    return rows == 0 ? 0
                     : 2 + (rows - 1) / max_record_slots + (rows - 1) / paged::kMaxRowDirectoryLeafEntries;
}

/// Fixed-width leaves and branches round up once at each level.
[[nodiscard]] constexpr std::size_t fixed_tree_pages(std::size_t entries, std::size_t leaf,
                                                     std::size_t branch) noexcept {
    if (entries == 0) {
        return 0;
    }
    auto level = 1 + (entries - 1) / leaf;
    auto pages = level;
    while (level > 1) {
        level = 1 + (level - 1) / branch;
        pages += level;
    }
    return pages;
}

/// Bound the complete frame count of one existing inline packed BIGINT table.
[[nodiscard]] std::size_t inline_table_frames(const Table& table, std::string_view name) noexcept {
    const auto columns = table.columns.size();
    const auto rows = table.delta.size();
    if (table.base || !table.delta.stores_bigints() || rows == 0 || columns == 0 ||
        columns > paged::kMaxInlineBigintRowColumns || name.size() > kInlineNameBudget) {
        return 0;
    }
    const auto per_record = paged::kRowPageSlotBytes + paged::inline_bigint_row_extent(columns);
    const auto records_per_page = (paged::kPagePayloadBytes - paged::kRowPageHeaderBytes) / per_record;
    const auto records = 1 + (rows - 1) / records_per_page;
    const auto directory = fixed_tree_pages(rows, paged::kMaxRowDirectoryLeafEntries,
                                            paged::kMaxCountedRowDirectoryBranchEntries);
    auto index = std::size_t{0};
    if (std::ranges::any_of(table.columns, &Column::primary_key)) {
        index = fixed_tree_pages(rows, paged::kMaxBigintPrimaryIndexLeafEntries,
                                 paged::kMaxBigintPrimaryIndexBranchEntries);
    } else if (paged::bigint_pair_index_binding(1, 1, table.columns, table.primary_key_columns)) {
        index = fixed_tree_pages(rows, paged::kMaxBigintPairLeafEntries, paged::kMaxBigintPairBranchEntries);
    }
    // The existing schema is shared. Descriptor, name leaf, identity and root set are new.
    return records + directory + index + 4;
}

/// Retain the checked immutable descriptor and schema-backed name reference.
[[nodiscard]] paged::CatalogNameEntry retain_name(const PagedCatalogTableReference& reference) noexcept {
    return {reference.name, reference.table_id, reference.descriptor, reference.overflow};
}

/// Replace one table descriptor and retain the other checked catalog names.
[[nodiscard]] Result<paged::Anchor> finish_table_mutation(CatalogWriter& writer,
                                                          const PagedCatalogMetadata& metadata,
                                                          const PagedCatalogTableReference& table,
                                                          const paged::TableDescriptor& descriptor,
                                                          const paged::RootSet& roots) {
    const auto revised = write_descriptor(writer, table.name, descriptor);
    if (!revised) {
        return std::unexpected(std::move(revised.error()));
    }
    std::vector<paged::CatalogNameEntry> names;
    names.reserve(metadata.tables.size());
    for (const auto& entry : metadata.tables) {
        names.push_back(&entry == &table ? *revised : retain_name(entry));
    }
    return finish_catalog(writer, names, metadata.table_id_high_water, roots);
}

} // namespace

namespace {

constexpr std::size_t kMinPagedConsolidationRows = 256;
constexpr std::size_t kMaxPagedConsolidationColumns = 32;
constexpr std::size_t kPagedConsolidationScratchBytes = 2 * kMaxCatalogBytes;
constexpr std::size_t kConsolidationCellBytes = sizeof(std::uint64_t);

struct ConsolidationChecksums {
    std::uint32_t identities;
    std::uint32_t cells;
};

/// A checked exact predecessor's dirty groups and their original row-record coordinates.
struct IncrementalPlacement {
    std::uint64_t segment;
    std::vector<std::uint64_t> groups;
    std::vector<paged::RowDirectoryEntry> overlays;
    std::vector<std::uint32_t> checksums;
};

/// The heap-stable plan owns the file. Checked windows partition its admitted byte budget.
struct ConsolidationWindow {
    std::unique_ptr<vfs::detail::NativeFile>& owner;
    std::size_t base;
    std::size_t extent;

    [[nodiscard]] Result<void> open() const {
        if (!owner) {
            auto file = vfs::detail::open_private_scratch_file();
            if (!file) {
                return std::unexpected(std::move(file.error()));
            }
            owner = std::move(*file);
        }
        return {};
    }

    [[nodiscard]] Result<void> write(std::size_t offset, std::span<const std::byte> bytes) const {
        if (!admits(offset, bytes.size())) {
            return paged::page_error(ErrorCode::limit, "consolidation write exceeds its private extent");
        }
        return owner->write(base + offset, bytes);
    }

    [[nodiscard]] Result<void> read(std::size_t offset, std::span<std::byte> bytes) const {
        if (!admits(offset, bytes.size())) {
            return paged::page_error(ErrorCode::corruption, "consolidation read exceeds its private extent");
        }
        return owner->read(base + offset, bytes);
    }

  private:
    [[nodiscard]] bool admits(std::size_t offset, std::size_t length) const noexcept {
        return owner && offset <= extent && length <= extent - offset;
    }
};

struct ConsolidationTable {
    std::string name;
    paged::TableDescriptor base;
    std::vector<Column> columns;
    std::size_t rows;
    bool dense_bigints;
    ConsolidationWindow scratch;
    std::vector<ConsolidationChecksums> checksums;
    std::optional<IncrementalPlacement> incremental{};

    [[nodiscard]] std::size_t group_size(std::size_t first) const noexcept {
        return std::min(paged::column_segment_group_rows(), rows - first);
    }

    [[nodiscard]] std::size_t cell_offset(std::size_t first) const noexcept {
        return (rows + first * cell_words()) * kConsolidationCellBytes;
    }

    [[nodiscard]] std::size_t cell_words() const noexcept {
        return columns.size() + static_cast<std::size_t>(!dense_bigints);
    }

    [[nodiscard]] std::size_t incremental_group_bytes() const noexcept {
        return paged::column_segment_group_rows() * (cell_words() + 1) * kConsolidationCellBytes;
    }
};

void encode_consolidation_word(std::span<std::byte> bytes, std::size_t ordinal, std::uint64_t word) {
    core::write_le(bytes.subspan(ordinal * kConsolidationCellBytes).first<kConsolidationCellBytes>(), word);
}

[[nodiscard]] std::uint64_t read_consolidation_word(std::span<const std::byte> bytes, std::size_t ordinal) {
    return core::read_le<std::uint64_t>(
        bytes.subspan(ordinal * kConsolidationCellBytes).first<kConsolidationCellBytes>());
}

/// A checked row-major validity word accompanies the column-major coordinate lanes.
[[nodiscard]] Result<void> stage_coordinate_row(const ConsolidationTable& table, const Row& row,
                                                std::span<std::byte> bytes, std::size_t count,
                                                std::size_t lane) {
    if (row.values.size() != table.columns.size() || table.columns.empty() ||
        table.columns.size() > kMaxPagedConsolidationColumns || count > paged::column_segment_group_rows() ||
        lane >= count || bytes.size() < count * table.cell_words() * kConsolidationCellBytes) {
        return paged::page_error(ErrorCode::corruption, "paged consolidation row width differs");
    }
    assert(!table.dense_bigints);
    std::uint64_t validity = 0;
    for (std::size_t column = 0; column < table.columns.size(); ++column) {
        const auto coordinate = paged::encode_segment_coordinate(table.columns[column], row.values[column]);
        if (!coordinate) {
            return std::unexpected(coordinate.error());
        }
        if (*coordinate) {
            validity |= std::uint64_t{1} << column;
        }
        encode_consolidation_word(bytes, column * count + lane,
                                  std::bit_cast<std::uint64_t>(coordinate->value_or(0)));
    }
    encode_consolidation_word(bytes, table.columns.size() * count + lane, validity);
    return {};
}

void stage_dense_row(std::span<const std::int64_t> cells, std::span<std::byte> bytes, std::size_t count,
                     std::size_t lane) {
    for (std::size_t column = 0; column < cells.size(); ++column) {
        encode_consolidation_word(bytes, column * count + lane, std::bit_cast<std::uint64_t>(cells[column]));
    }
}

/// Resolve one admitted tile's coordinate lanes and canonical NULL words from checked scratch.
[[nodiscard]] Result<void> read_consolidation_cells(const ConsolidationTable& table,
                                                    std::span<const std::byte> bytes, std::size_t count,
                                                    std::size_t lane, std::size_t column,
                                                    std::span<std::int64_t> output,
                                                    std::span<std::uint64_t> validity) {
    if (column >= table.columns.size() || table.columns.size() > kMaxPagedConsolidationColumns ||
        count > paged::column_segment_group_rows() || lane >= count || output.size() > count - lane ||
        bytes.size() != count * table.cell_words() * kConsolidationCellBytes) {
        return paged::page_error(ErrorCode::corruption, "paged consolidation tile differs");
    }
    const auto nullable = table.columns[column].nullable;
    const auto words = nullable ? output.size() / 64 + static_cast<std::size_t>(output.size() % 64 != 0) : 0;
    if (validity.size() != words) {
        return paged::page_error(ErrorCode::corruption, "paged consolidation validity extent differs");
    }
    auto word = column * count + lane;
    if (table.dense_bigints) {
        for (auto& value : output) {
            value = std::bit_cast<std::int64_t>(read_consolidation_word(bytes, word++));
        }
        return {};
    }
    std::ranges::fill(validity, std::uint64_t{0});
    const auto mask = (std::uint64_t{1} << table.columns.size()) - 1;
    for (std::size_t index = 0; index < output.size(); ++index) {
        const auto bits = read_consolidation_word(bytes, table.columns.size() * count + lane + index);
        const auto coordinate = read_consolidation_word(bytes, word++);
        const bool present = ((bits >> column) & 1U) != 0;
        if ((bits & ~mask) != 0 || (!present && (!nullable || coordinate != 0))) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation staged validity differs");
        }
        output[index] = std::bit_cast<std::int64_t>(coordinate);
        if (nullable && present) {
            validity[index / 64] |= std::uint64_t{1} << (index % 64);
        }
    }
    return {};
}

/// Discover dirty group coordinates without treating a speculative directory read as a value proof.
/// Any decline returns to the complete checked staging path.
[[nodiscard]] std::optional<IncrementalPlacement>
inspect_incremental_placement(const paged::File& file, const std::shared_ptr<const paged::RootEpoch>& epoch,
                              const paged::TableDescriptor& table, std::span<const Column> columns,
                              std::size_t rows, std::size_t remaining_groups) {
    const paged::SegmentPageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                              std::span<std::byte> data) {
        return file.read_snapshot_page(*epoch, ref, kind, data);
    };
    auto segment = paged::ColumnSegmentReader::open(epoch->anchor(), table, columns, read);
    if (!segment) {
        return std::nullopt;
    }
    const auto stride = paged::column_segment_group_rows();
    const auto prior_rows = segment->row_count();
    if (rows > prior_rows) {
        // Every ordinal after the manifest boundary needs a record, including the first
        // extended partial group. Compare the inclusive group distance without adding one.
        const auto distance = (rows - 1) / stride - prior_rows / stride;
        if (distance >= remaining_groups || !segment->supports_group_rewrite(rows)) {
            return std::nullopt;
        }
    }
    constexpr auto height = paged::kMaxRowDirectoryHeight + 1U;
    static_assert(kMaxRows <= std::numeric_limits<std::size_t>::max() / height);
    // The cursor owns the full page and row budgets. No additional SQL reader quota applies.
    const auto admit = [](paged::PageRef, std::size_t) -> Result<void> { return {}; };
    auto directory = paged::RowDirectoryCursor::open_native(epoch, table, file, admit, {rows * height, rows});
    if (!directory) {
        return std::nullopt;
    }
    IncrementalPlacement plan{segment->segment_id(), {}, {}, {}};
    for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
        const auto next = directory->next();
        if (!next || !*next || (**next).row_id != ordinal + 1) {
            return std::nullopt;
        }
        const auto& entry = **next;
        if (const auto* location = std::get_if<paged::SegmentRowLocation>(&entry.location)) {
            if (location->segment != plan.segment || location->ordinal != ordinal || ordinal >= prior_rows) {
                return std::nullopt;
            }
            continue;
        }
        if (!std::holds_alternative<paged::RowRecordLocation>(entry.location)) {
            return std::nullopt;
        }
        const auto first = ordinal / stride * stride;
        if (plan.groups.empty() || plan.groups.back() != first) {
            if (plan.groups.size() == remaining_groups) {
                return std::nullopt;
            }
            plan.groups.push_back(first);
        }
        plan.overlays.push_back(entry);
    }
    const auto end = directory->next();
    if (!end || *end) {
        return std::nullopt;
    }
    if (rows == prior_rows && !plan.groups.empty() && !segment->supports_group_rewrite(rows)) {
        return std::nullopt;
    }
    return plan;
}

/// Stage only dirty groups and check every clean row's physical witness and complete raw tile.
template <typename Read, typename Write>
    requires std::same_as<std::invoke_result_t<const Read&, bool>,
                          Result<std::optional<paged::RowDirectoryEntry>>> &&
             std::same_as<std::invoke_result_t<const Write&, std::span<std::byte>, std::size_t, std::size_t>,
                          Result<void>>
[[nodiscard]] Result<void> stage_incremental_groups(ConsolidationTable& table, const Read& read,
                                                    const Write& write) {
    auto& plan = *table.incremental;
    std::vector<std::byte> bytes(table.incremental_group_bytes());
    const auto stride = paged::column_segment_group_rows();
    std::size_t group = 0;
    std::size_t overlay = 0;
    for (std::size_t first = 0; first < table.rows; first += stride) {
        const auto count = table.group_size(first);
        const bool dirty = group < plan.groups.size() && plan.groups[group] == first;
        for (std::size_t lane = 0; lane < count; ++lane) {
            auto next = read(dirty);
            if (!next) {
                return std::unexpected(std::move(next.error()));
            }
            if (!*next || (**next).row_id != first + lane + 1) {
                return paged::page_error(ErrorCode::corruption, "paged consolidation locator differs");
            }
            if (std::holds_alternative<paged::RowRecordLocation>((**next).location)) {
                if (!dirty || overlay == plan.overlays.size() || plan.overlays[overlay] != **next) {
                    return paged::page_error(ErrorCode::corruption, "paged consolidation overlay differs");
                }
                ++overlay;
            }
            if (dirty) {
                encode_consolidation_word(bytes, lane, (**next).version);
                const auto cells = std::span{bytes}.subspan(
                    count * kConsolidationCellBytes, count * table.cell_words() * kConsolidationCellBytes);
                if (auto staged = write(cells, count, lane); !staged) {
                    return staged;
                }
            }
        }
        if (dirty) {
            const auto body =
                std::span{bytes}.first(count * (table.cell_words() + 1) * kConsolidationCellBytes);
            if (auto saved = table.scratch.write(group * bytes.size(), body); !saved) {
                return saved;
            }
            plan.checksums.push_back(storage::detail::storage_crc32c(body));
            ++group;
        }
    }
    const auto end = read(false);
    if (!end) {
        return std::unexpected(end.error());
    }
    if (*end || overlay != plan.overlays.size() || group != plan.groups.size()) {
        return paged::page_error(ErrorCode::corruption, "paged consolidation checked group count differs");
    }
    return {};
}

[[nodiscard]] Result<void> stage_incremental_consolidation(PagedTableCursor& cursor,
                                                           ConsolidationTable& table) {
    if (table.dense_bigints) {
        std::array<std::int64_t, kMaxPagedConsolidationColumns> values;
        const auto cells = std::span{values}.first(table.columns.size());
        return stage_incremental_groups(
            table, [&](bool dirty) { return cursor.next_dense_consolidation(cells, dirty); },
            [&](std::span<std::byte> bytes, std::size_t count, std::size_t lane) -> Result<void> {
                stage_dense_row(cells, bytes, count, lane);
                return {};
            });
    }
    Row row;
    return stage_incremental_groups(
        table, [&](bool dirty) { return cursor.next_coordinate_consolidation(row, dirty); },
        [&](std::span<std::byte> bytes, std::size_t count, std::size_t lane) {
            return stage_coordinate_row(table, row, bytes, count, lane);
        });
}

/// Transpose one RowId-ordered group while retaining a separate compact identity stream.
class ConsolidationStage {
  public:
    explicit ConsolidationStage(ConsolidationTable& table)
        : table_(table), identities_(paged::column_segment_group_rows() * kConsolidationCellBytes),
          cells_(identities_.size() * table.cell_words()) {}

    [[nodiscard]] Result<void> append(std::uint64_t id, const Row& row) {
        return append(id, row.values.size(), [&](std::size_t group, std::size_t lane) -> Result<void> {
            if (!table_.dense_bigints) {
                return stage_coordinate_row(table_, row, cells_, group, lane);
            }
            for (std::size_t column = 0; column < row.values.size(); ++column) {
                const auto* value = std::get_if<std::int64_t>(&row.values[column]);
                if (!value) {
                    return paged::page_error(ErrorCode::corruption,
                                             "paged consolidation row differs from BIGINT");
                }
                encode_consolidation_word(cells_, column * group + lane,
                                          std::bit_cast<std::uint64_t>(*value));
            }
            return {};
        });
    }

    [[nodiscard]] Result<void> append(std::uint64_t id, std::span<const std::int64_t> row) {
        assert(table_.dense_bigints);
        return append(id, row.size(), [&](std::size_t group, std::size_t lane) -> Result<void> {
            stage_dense_row(row, cells_, group, lane);
            return {};
        });
    }

    [[nodiscard]] bool complete() const noexcept {
        return written_ == table_.rows;
    }

  private:
    template <typename Write>
        requires std::same_as<std::invoke_result_t<const Write&, std::size_t, std::size_t>, Result<void>>
    [[nodiscard]] Result<void> append(std::uint64_t id, std::size_t width, const Write& write) {
        if (written_ >= table_.rows || id != written_ + 1) {
            return paged::page_error(ErrorCode::unsupported, "paged consolidation needs dense live RowIds");
        }
        if (width != table_.columns.size()) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation row width differs");
        }
        const auto group_rows = paged::column_segment_group_rows();
        const auto first = written_ / group_rows * group_rows;
        const auto lane = written_ - first;
        const auto group = table_.group_size(first);
        encode_consolidation_word(identities_, lane, id);
        if (auto staged = write(group, lane); !staged) {
            return staged;
        }
        ++written_;
        if (lane + 1 != group) {
            return {};
        }
        const auto identities = std::span{identities_}.first(group * kConsolidationCellBytes);
        const auto cells = std::span{cells_}.first(identities.size() * table_.cell_words());
        if (auto saved = table_.scratch.write(first * kConsolidationCellBytes, identities); !saved) {
            return saved;
        }
        if (auto saved = table_.scratch.write(table_.cell_offset(first), cells); !saved) {
            return saved;
        }
        table_.checksums.push_back(
            {storage::detail::storage_crc32c(identities), storage::detail::storage_crc32c(cells)});
        return {};
    }

    ConsolidationTable& table_;
    std::vector<std::byte> identities_;
    std::vector<std::byte> cells_;
    std::size_t written_{};
};

/// Traverse each selected owner once after the exact catalog proof has admitted its shape.
[[nodiscard]] Result<void>
stage_checked_consolidation_rows(const paged::File& file,
                                 const std::shared_ptr<const paged::RootEpoch>& epoch,
                                 std::span<ConsolidationTable> tables) {
    std::array<std::int64_t, kMaxPagedConsolidationColumns> values;
    for (auto& table : tables) {
        if (auto opened = table.scratch.open(); !opened) {
            return opened;
        }
        auto cursor = PagedTableCursor::open(epoch, table.name, file,
                                             {.max_row_visits = table.rows,
                                              .schema_bytes = kCatalogSchemaBytes,
                                              .row_bytes = kMaxCatalogBytes});
        if (!cursor) {
            return std::unexpected(std::move(cursor.error()));
        }
        if (cursor->table_id() != table.base.table_id || cursor->row_id_high_water() != table.rows) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation descriptor differs");
        }
        if (table.incremental) {
            if (auto staged = stage_incremental_consolidation(*cursor, table); !staged) {
                return staged;
            }
            continue;
        }
        ConsolidationStage stage(table);
        const auto copy = [&]<typename Read, typename Input>(const Read& read,
                                                             const Input& row) -> Result<void> {
            for (;;) {
                auto next = read();
                if (!next) {
                    return std::unexpected(std::move(next.error()));
                }
                if (!*next) {
                    return {};
                }
                if (auto added = stage.append(cursor->last_row_id(), row); !added) {
                    return added;
                }
            }
        };
        const auto copied = [&]() -> Result<void> {
            if (table.dense_bigints) {
                const auto cells = std::span{values}.first(table.columns.size());
                return copy([&] { return cursor->next_dense_bigints(cells); }, cells);
            }
            Row row;
            return copy([&] { return cursor->next_into(row); }, row);
        }();
        if (!copied) {
            return copied;
        }
        if (!stage.complete()) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation checked row count differs");
        }
    }
    return {};
}

/// Resolve one checked group for the segment's tile callbacks and the directory's identity pass.
class ConsolidationSource {
  public:
    explicit ConsolidationSource(const ConsolidationTable& table)
        : table_(table), identities_(paged::column_segment_group_rows() * kConsolidationCellBytes),
          cells_(identities_.size() * table.cell_words()) {}

    [[nodiscard]] Result<std::uint64_t> row_id(std::size_t ordinal) {
        const auto group = ordinal / paged::column_segment_group_rows();
        const auto first = group * paged::column_segment_group_rows();
        if (identity_group_ != group) {
            const auto bytes =
                std::span{identities_}.first(table_.group_size(first) * kConsolidationCellBytes);
            if (auto loaded =
                    load(first * kConsolidationCellBytes, bytes, table_.checksums.at(group).identities);
                !loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
            identity_group_ = group;
        }
        return read_consolidation_word(identities_, ordinal - first);
    }

    [[nodiscard]] Result<void> read_cells(std::size_t ordinal, std::size_t column,
                                          std::span<std::int64_t> values, std::span<std::uint64_t> validity) {
        const auto group = ordinal / paged::column_segment_group_rows();
        const auto first = group * paged::column_segment_group_rows();
        const auto count = table_.group_size(first);
        if (auto loaded = load_cells(group, first, count); !loaded) {
            return loaded;
        }
        const auto bytes = std::span{cells_}.first(count * table_.cell_words() * kConsolidationCellBytes);
        return read_consolidation_cells(table_, bytes, count, ordinal - first, column, values, validity);
    }

    [[nodiscard]] Result<void> read_group(std::size_t first, std::span<std::int64_t> values) {
        assert(table_.dense_bigints);
        const auto stride = paged::column_segment_group_rows();
        if (first >= table_.rows || first % stride != 0) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation group coordinate differs");
        }
        const auto group = first / stride;
        const auto count = table_.group_size(first);
        if (values.size() != count * table_.columns.size()) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation group width differs");
        }
        if (auto loaded = load_cells(group, first, count); !loaded) {
            return loaded;
        }
        std::size_t word = 0;
        for (auto& value : values) {
            value = std::bit_cast<std::int64_t>(read_consolidation_word(cells_, word++));
        }
        return {};
    }

  private:
    [[nodiscard]] Result<void> load_cells(std::size_t group, std::size_t first, std::size_t count) {
        if (cell_group_ != group) {
            const auto bytes = std::span{cells_}.first(count * table_.cell_words() * kConsolidationCellBytes);
            if (auto loaded = load(table_.cell_offset(first), bytes, table_.checksums.at(group).cells);
                !loaded) {
                return loaded;
            }
            cell_group_ = group;
        }
        return {};
    }

    [[nodiscard]] Result<void> load(std::size_t offset, std::span<std::byte> output,
                                    std::uint32_t checksum) const {
        if (auto loaded = table_.scratch.read(offset, output); !loaded) {
            return loaded;
        }
        if (storage::detail::storage_crc32c(output) != checksum) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation scratch checksum differs");
        }
        return {};
    }

    const ConsolidationTable& table_;
    std::vector<std::byte> identities_;
    std::vector<std::byte> cells_;
    std::optional<std::size_t> identity_group_;
    std::optional<std::size_t> cell_group_;
};

/// Verify each retained dirty-group scratch extent before exposing any of its versions or cells.
class IncrementalSource {
  public:
    explicit IncrementalSource(const ConsolidationTable& table)
        : table_(table), bytes_(table.incremental_group_bytes()) {}

    [[nodiscard]] Result<paged::SegmentRowWitness> witness(std::uint64_t ordinal) {
        const auto first = ordinal / paged::column_segment_group_rows() * paged::column_segment_group_rows();
        if (auto loaded = load(first); !loaded) {
            return std::unexpected(loaded.error());
        }
        return paged::SegmentRowWitness{ordinal + 1, read_consolidation_word(bytes_, ordinal - first)};
    }

    [[nodiscard]] Result<void> read_cells(std::uint64_t ordinal, std::size_t column,
                                          std::span<std::int64_t> output, std::span<std::uint64_t> validity) {
        const auto first = ordinal / paged::column_segment_group_rows() * paged::column_segment_group_rows();
        if (auto loaded = load(first); !loaded) {
            return loaded;
        }
        const auto count = table_.group_size(first);
        const auto cells = std::span{bytes_}.subspan(count * kConsolidationCellBytes,
                                                     count * table_.cell_words() * kConsolidationCellBytes);
        return read_consolidation_cells(table_, cells, count, ordinal - first, column, output, validity);
    }

    [[nodiscard]] Result<void> read_group(std::uint64_t first, std::span<std::int64_t> output) {
        assert(table_.dense_bigints);
        if (auto loaded = load(first); !loaded) {
            return loaded;
        }
        const auto count = table_.group_size(first);
        if (output.size() != count * table_.columns.size()) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation dirty group differs");
        }
        auto word = count;
        for (auto& value : output) {
            value = std::bit_cast<std::int64_t>(read_consolidation_word(bytes_, word++));
        }
        return {};
    }

  private:
    [[nodiscard]] Result<void> load(std::uint64_t first) {
        if (first_ == first) {
            return {};
        }
        const auto& plan = *table_.incremental;
        const auto position = std::ranges::lower_bound(plan.groups, first);
        if (position == plan.groups.end() || *position != first) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation dirty coordinate differs");
        }
        const auto group = static_cast<std::size_t>(position - plan.groups.begin());
        const auto words = table_.group_size(first) * (table_.cell_words() + 1);
        const auto body = std::span{bytes_}.first(words * kConsolidationCellBytes);
        if (auto loaded = table_.scratch.read(group * bytes_.size(), body); !loaded) {
            return loaded;
        }
        if (group >= plan.checksums.size() ||
            storage::detail::storage_crc32c(body) != plan.checksums[group]) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation dirty checksum differs");
        }
        first_ = first;
        return {};
    }

    const ConsolidationTable& table_;
    std::vector<std::byte> bytes_;
    std::optional<std::uint64_t> first_;
};

[[nodiscard]] Result<paged::CatalogNameEntry>
write_incremental_consolidation(CatalogWriter& writer, const ConsolidationTable& source,
                                const paged::File& file, const paged::RootEpoch& epoch,
                                concurrency::ParallelExecutor* workers);

[[nodiscard]] Result<paged::CatalogNameEntry>
write_staged_consolidation(CatalogWriter& writer, const ConsolidationTable& source,
                           concurrency::ParallelExecutor* workers) {
    const auto pages = paged::column_segment_page_count(source.rows, source.columns.size());
    if (!pages) {
        return std::unexpected(pages.error());
    }
    if (auto extent = writer.next(static_cast<std::size_t>(*pages - 1)); !extent) {
        return std::unexpected(extent.error());
    }
    ConsolidationSource input(source);
    auto descriptor = source.base;
    const paged::ColumnSegmentBinding binding{descriptor.table_id, descriptor.schema_version,
                                              writer.generation};
    const paged::BigintSegmentGroupSource group = [&](std::uint64_t ordinal, std::span<std::int64_t> cells) {
        return input.read_group(static_cast<std::size_t>(ordinal), cells);
    };
    const auto parallel = workers && source.dense_bigints
                              ? std::optional{paged::BigintSegmentWorkers{*workers, group}}
                              : std::nullopt;
    const auto manifest = paged::write_column_segment(
        writer.identity, binding, source.rows, source.columns,
        [&](std::uint64_t ordinal) -> Result<paged::SegmentRowWitness> {
            return input.row_id(static_cast<std::size_t>(ordinal)).transform([&](std::uint64_t id) {
                return paged::SegmentRowWitness{id, binding.segment};
            });
        },
        [&](std::uint64_t ordinal, std::uint32_t column, std::span<std::int64_t> cells,
            std::span<std::uint64_t> validity) {
            return input.read_cells(static_cast<std::size_t>(ordinal), column, cells, validity);
        },
        [&](const paged::SegmentPageEncoder& encoder) { return writer.append(encoder); },
        parallel ? &*parallel : nullptr);
    if (!manifest) {
        return std::unexpected(manifest.error());
    }
    RowDirectoryBuilder directory(writer, descriptor.table_id);
    for (std::size_t ordinal = 0; ordinal < source.rows; ++ordinal) {
        const auto id = input.row_id(ordinal);
        if (!id) {
            return std::unexpected(id.error());
        }
        if (auto written =
                directory.append({*id, binding.segment, paged::SegmentRowLocation{binding.segment, ordinal}});
            !written) {
            return std::unexpected(std::move(written.error()));
        }
    }
    const auto root = directory.finish();
    if (!root) {
        return std::unexpected(root.error());
    }
    descriptor.advance_layout_revision(writer.generation);
    descriptor.row_directory = *root;
    descriptor.segment_manifest = *manifest;
    descriptor.consolidated_rows = source.rows;
    return write_descriptor(writer, source.name, descriptor);
}

} // namespace

bool admits_paged_column_placement(std::size_t rows, std::span<const Column> columns) {
    return column_prefix_rows(rows, columns) != 0;
}

bool retains_row_placement(const paged::TableDescriptor& predecessor, std::size_t live_rows,
                           std::span<const Column> columns) {
    return live_rows != 0 && !columns.empty() &&
           (predecessor.requested_layout == StorageMode::column ||
            predecessor.requested_layout == StorageMode::hybrid) &&
           predecessor.segment_manifest.is_null() && !predecessor.row_directory.is_null() &&
           predecessor.consolidated_rows < live_rows && live_rows <= predecessor.row_id_high_water &&
           column_prefix_rows(live_rows, columns) == 0;
}

struct PagedConsolidationPlan::Impl {
    const paged::File* file;
    std::shared_ptr<const paged::RootEpoch> epoch;
    std::unique_ptr<vfs::detail::NativeFile> scratch;
    std::vector<ConsolidationTable> tables;
    PagedCatalogCommitPlan::PlacementTables retained_columns{};
};

PagedConsolidationPlan::PagedConsolidationPlan(std::unique_ptr<Impl> impl) noexcept
    : impl_(std::move(impl)) {}

PagedConsolidationPlan::PagedConsolidationPlan(PagedConsolidationPlan&&) noexcept = default;
PagedConsolidationPlan& PagedConsolidationPlan::operator=(PagedConsolidationPlan&&) noexcept = default;
PagedConsolidationPlan::~PagedConsolidationPlan() = default;

bool PagedConsolidationPlan::verified_noop() const noexcept {
    return impl_ && impl_->tables.empty();
}

bool PagedConsolidationPlan::has_parallel_work() const noexcept {
    return impl_ && std::ranges::any_of(impl_->tables, [](const auto& table) {
               return table.dense_bigints &&
                      paged::supports_parallel_bigint_segment(table.rows, table.columns.size());
           });
}

Result<std::optional<PagedConsolidationPlan>>
prepare_paged_consolidation(const paged::File& file, std::shared_ptr<const paged::RootEpoch> epoch,
                            const PagedCatalogExtent* checked, const PagedSqlGeneration* publication) try {
    const auto base = file.anchor();
    if (!base) {
        return std::unexpected(base.error());
    }
    if (!file.owns_epoch_owner(epoch) || epoch->anchor() != *base) {
        return paged::page_error(ErrorCode::conflict, "paged consolidation snapshot differs");
    }
    const auto metadata = read_paged_catalog_metadata(file, {.schema_bytes = kCatalogSchemaBytes});
    if (!metadata) {
        return std::unexpected(metadata.error());
    }
    const bool reusable = checked && checked->anchor == *base;
    if (reusable &&
        !std::ranges::equal(checked->tables, metadata->tables, {}, &PagedCatalogTableExtent::table_id,
                            &PagedCatalogTableReference::table_id)) {
        return paged::page_error(ErrorCode::corruption, "paged consolidation catalog proof differs");
    }
    const bool checked_rows =
        reusable && std::ranges::none_of(metadata->tables, &PagedCatalogTableReference::compound_key);
    const bool reuse_columns = checked_rows && publication && publication->epoch == epoch &&
                               epoch == file.published_epoch_for_writer();
    auto plan = std::make_unique<PagedConsolidationPlan::Impl>(&file, std::move(epoch));
    std::size_t scratch_bytes = 0;
    std::size_t remaining_groups = paged::kMaxIncrementalColumnGroups;
    std::size_t requested = 0;
    std::size_t inspected_clean = 0;
    for (std::size_t index = 0; index < metadata->tables.size(); ++index) {
        const auto& reference = metadata->tables[index];
        const auto& table = reference.table;
        if (table.requested_layout == StorageMode::row) {
            continue;
        }
        ++requested;
        const bool inspect_existing = checked_rows && !table.segment_manifest.is_null() &&
                                      checked->tables[index].rows == table.row_id_high_water &&
                                      table.row_id_high_water >= kMinPagedConsolidationRows &&
                                      table.row_id_high_water <= kMaxRows;
        if (reuse_columns && inspect_existing && table.consolidated_rows == table.row_id_high_water &&
            table.table_id != 0 && table.table_id <= publication->placed_columns.size()) {
            const auto slot = static_cast<std::size_t>(table.table_id - 1);
            if (publication->placed_columns[slot]) {
                plan->retained_columns[slot] = true;
                continue;
            }
        }
        if (!inspect_existing && table.row_id_high_water <= table.consolidated_rows) {
            if (!table.segment_manifest.is_null()) {
                // A full logical prefix can still contain record overlays. Let the ordinary
                // transaction resolve physical coverage under its own checked snapshot.
                return std::nullopt;
            }
            if (table.consolidated_rows != 0) {
                auto cursor = PagedTableCursor::open(plan->epoch, reference.name, file);
                if (!cursor) {
                    return std::unexpected(cursor.error());
                }
                if (admits_paged_column_placement(static_cast<std::size_t>(table.consolidated_rows),
                                                  cursor->schema().columns)) {
                    // Upgrade legacy logical-only placement through ordinary typed preparation.
                    return std::nullopt;
                }
            }
            continue;
        }
        if (table.row_id_high_water < kMinPagedConsolidationRows || table.row_id_high_water > kMaxRows) {
            return std::nullopt;
        }
        auto cursor = PagedTableCursor::open(plan->epoch, reference.name, file);
        if (!cursor) {
            return std::unexpected(cursor.error());
        }
        const auto& columns = cursor->schema().columns;
        const auto rows = static_cast<std::size_t>(table.row_id_high_water);
        const auto dense_bigints = std::ranges::all_of(columns, ColumnSegment::stores_dense_bigints);
        if (columns.size() > kMaxPagedConsolidationColumns ||
            !paged::supports_column_segment_schema(columns) || column_prefix_rows(rows, columns) == 0 ||
            (checked_rows && checked->tables[index].rows != rows)) {
            if (table.row_id_high_water <= table.consolidated_rows && !table.segment_manifest.is_null()) {
                continue;
            }
            return std::nullopt;
        }
        auto incremental = inspect_existing ? inspect_incremental_placement(file, plan->epoch, table, columns,
                                                                            rows, remaining_groups)
                                            : std::nullopt;
        if (incremental && incremental->groups.empty()) {
            if (table.consolidated_rows == table.row_id_high_water) {
                ++inspected_clean;
            }
            continue;
        }
        const auto staged_rows =
            incremental ? incremental->groups.size() * paged::column_segment_group_rows() : rows;
        const auto bytes = staged_rows * (columns.size() + 1 + static_cast<std::size_t>(!dense_bigints)) *
                           kConsolidationCellBytes;
        if (bytes > kPagedConsolidationScratchBytes - scratch_bytes) {
            return std::nullopt;
        }
        const ConsolidationWindow window{plan->scratch, scratch_bytes, bytes};
        scratch_bytes += bytes;
        if (incremental) {
            remaining_groups -= incremental->groups.size();
        }
        plan->tables.push_back(
            {reference.name, table, columns, rows, dense_bigints, window, {}, std::move(incremental)});
    }
    if (plan->tables.empty()) {
        // The metadata walk checks each descriptor once. A retained column skipped discovery,
        // so its bit and a fresh locator proof cannot represent the same table.
        if (reuse_columns && inspected_clean != 0 &&
            inspected_clean + plan->retained_columns.count() == requested) {
            return PagedConsolidationPlan(std::move(plan));
        }
        return std::nullopt;
    }
    if (checked_rows) {
        if (auto staged = stage_checked_consolidation_rows(file, plan->epoch, plan->tables); !staged) {
            return std::unexpected(std::move(staged.error()));
        }
        return PagedConsolidationPlan(std::move(plan));
    }

    // Selection preserves the checked name walk, even when table IDs follow creation order.
    auto staged = plan->tables.begin();
    std::optional<ConsolidationStage> stage;
    const PagedCatalogVisitor visitor{
        .table = [&](const paged::TableDescriptor& table, const paged::SchemaDefinition&) -> Result<void> {
            if (staged != plan->tables.end() && staged->base.table_id == table.table_id) {
                if (auto opened = staged->scratch.open(); !opened) {
                    return opened;
                }
                stage.emplace(*staged);
                ++staged;
            }
            return {};
        },
        .row = [&](const paged::TableDescriptor&, std::uint64_t id, std::uint64_t,
                   const Row& row) { return stage ? stage->append(id, row) : Result<void>{}; },
        .finish_table = [&](const paged::TableDescriptor&, const PagedCatalogTableSummary&) -> Result<void> {
            if (stage && !stage->complete()) {
                return paged::page_error(ErrorCode::unsupported,
                                         "paged consolidation needs dense live RowIds");
            }
            stage.reset();
            return {};
        }};
    const auto scanned = read_paged_consolidation_rows(
        file, {.schema_bytes = kCatalogSchemaBytes, .row_bytes = kMaxCatalogBytes}, visitor);
    if (!scanned) {
        if (scanned.error().code == ErrorCode::unsupported) {
            return std::nullopt;
        }
        return std::unexpected(scanned.error());
    }
    return PagedConsolidationPlan(std::move(plan));
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot stage paged consolidation");
}

Result<PagedCatalogCommitPlan> plan_paged_consolidation_commit(const paged::File& file,
                                                               const PagedConsolidationPlan& prepared,
                                                               concurrency::ParallelExecutor* workers) try {
    if (!prepared.impl_ || prepared.impl_->file != &file || !file.owns_epoch_owner(prepared.impl_->epoch)) {
        return paged::page_error(ErrorCode::invalid_argument, "paged consolidation plan owner differs");
    }
    if (prepared.verified_noop()) {
        return paged::page_error(ErrorCode::invalid_argument, "clean consolidation has no commit");
    }
    const auto base = file.anchor();
    if (!base) {
        return std::unexpected(base.error());
    }
    if (prepared.impl_->epoch->anchor().generation > base->generation) {
        return paged::page_error(ErrorCode::conflict, "paged consolidation snapshot is newer than its base");
    }
    const auto roots = file.root_set();
    if (!roots) {
        return std::unexpected(roots.error());
    }
    const auto metadata = read_paged_catalog_metadata(file, {.schema_bytes = kCatalogSchemaBytes});
    if (!metadata) {
        return std::unexpected(metadata.error());
    }
    // Validate the entire ordered subsequence before WAL admission or any image preparation.
    const auto& selection = prepared.impl_->tables;
    auto observed = metadata->tables.begin();
    for (const auto& selected : selection) {
        while (observed != metadata->tables.end() && observed->name < selected.name) {
            ++observed;
        }
        if (observed == metadata->tables.end() || observed->name != selected.name ||
            observed->table != selected.base) {
            return paged::page_error(ErrorCode::conflict, "observed table changed; transaction rolled back");
        }
        ++observed;
    }
    constexpr auto overhead = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    const auto limits = file.limits();
    if (base->generation == std::numeric_limits<std::uint64_t>::max() || limits.wal_bytes < overhead) {
        return plan_limit();
    }
    CatalogWriter writer(*base, *roots, file.reusable_root_destination(), limits,
                         (limits.wal_bytes - overhead) / paged::kWalFrameBytes);
    std::vector<paged::CatalogNameEntry> names;
    names.reserve(metadata->tables.size());
    auto selected = selection.begin();
    PagedCatalogCommitPlan::PlacementTables row_only_tables;
    auto placed = prepared.impl_->retained_columns;
    static_assert(row_only_tables.size() == kMaxTables);
    for (const auto& current : metadata->tables) {
        if (selected == selection.end() || selected->name != current.name) {
            const auto& table = current.table;
            if (table.requested_layout == StorageMode::row && table.segment_manifest.is_null() &&
                table.consolidated_rows == 0 && table.table_id != 0 &&
                table.table_id <= row_only_tables.size()) {
                row_only_tables[static_cast<std::size_t>(table.table_id - 1)] = true;
            }
            names.push_back(retain_name(current));
            continue;
        }
        const auto revised =
            selected->incremental
                ? write_incremental_consolidation(writer, *selected, file, *prepared.impl_->epoch, workers)
                : write_staged_consolidation(writer, *selected, workers);
        if (!revised) {
            return std::unexpected(revised.error());
        }
        names.push_back(*revised);
        const auto id = current.table_id;
        if (id != 0 && id <= placed.size()) {
            placed[static_cast<std::size_t>(id - 1)] = true;
        }
        ++selected;
    }
    const auto target = finish_catalog(writer, names, metadata->table_id_high_water, *roots);
    if (!target) {
        return std::unexpected(target.error());
    }
    PagedCatalogCommitPlan plan(file, *base, *target, std::move(writer).release_images());
    // Both encoders settle every live placement. Each omission must be an explicit ROW
    // exemption or a previously placed table retained from this exact predecessor.
    const auto skipped = metadata->tables.size() - selection.size();
    if (skipped == row_only_tables.count() + prepared.impl_->retained_columns.count() &&
        prepared.impl_->epoch == file.published_epoch_for_writer() &&
        prepared.impl_->epoch->anchor() == *base) {
        plan.complete_placement_ = row_only_tables;
        plan.placed_columns_ = placed;
    }
    return plan;
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot prepare paged consolidation publication");
}

/// Build one append-only catalog generation under the file's admitted limits.
[[nodiscard]] Result<PagedCatalogCommitPlan> plan_catalog_additions(const paged::File& file,
                                                                    const CatalogState& additions) try {
    if (additions.tables.empty()) {
        return paged::page_error(ErrorCode::invalid_argument, "paged catalog addition is empty");
    }
    if (additions.tables.size() > kMaxTables) {
        return paged::page_error(ErrorCode::limit, "paged catalog table limit exceeded");
    }
    auto base = file.anchor();
    if (!base) {
        return std::unexpected(std::move(base.error()));
    }
    auto roots = file.root_set();
    if (!roots) {
        return std::unexpected(std::move(roots.error()));
    }
    if (base->generation == std::numeric_limits<std::uint64_t>::max()) {
        return paged::page_error(ErrorCode::limit, "paged catalog generation exhausted");
    }
    if (!roots->reusable.is_null() || !roots->retirement.is_null()) {
        return paged::page_error(ErrorCode::unsupported, "paged catalog additions need an append-only owner");
    }
    const PagedCatalogReadLimits read_limits{.max_tables = kMaxTables - additions.tables.size(),
                                             .schema_bytes = kCatalogSchemaBytes};
    auto existing = read_paged_catalog_metadata(file, read_limits);
    if (!existing) {
        return std::unexpected(std::move(existing.error()));
    }

    static_assert(kMaxTables <= (std::numeric_limits<std::size_t>::max() - 3) / (2 + 2 * kMaxRows));
    // Schema and descriptor per table, then the name, identity and root-set pages.
    auto minimum_pages = 2 * additions.tables.size() + 3;
    // Check names, supported layouts and minimum physical work before visiting new cells.
    auto current = existing->tables.begin();
    for (const auto& [name, table] : additions.tables) {
        while (current != existing->tables.end() && current->name < name) {
            ++current;
        }
        if (current != existing->tables.end() && current->name == name) {
            return paged::page_error(ErrorCode::conflict, "paged catalog table already exists");
        }
        if (table.base || !table.primary_key_columns.empty()) {
            return paged::page_error(ErrorCode::unsupported,
                                     "paged catalog addition needs delta rows and a unary key or no key");
        }
        const auto rows = table.delta.size();
        if (rows > kMaxRows) {
            return plan_limit();
        }
        minimum_pages += minimum_row_pages(rows);
    }
    const auto ids = plan_table_ids({existing->table_id_high_water, {}}, additions.tables.size());
    if (!ids) {
        return std::unexpected(ids.error());
    }

    const auto limits = file.limits();
    constexpr auto framing_bytes = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    if (limits.wal_bytes < framing_bytes) {
        return plan_limit();
    }
    const auto frame_limit = (limits.wal_bytes - framing_bytes) / paged::kWalFrameBytes;
    CatalogWriter writer(*base, *roots, file.reusable_root_destination(), limits, frame_limit);
    if (auto extent = writer.admit_minimum(minimum_pages); !extent) {
        return std::unexpected(std::move(extent.error()));
    }
    if (const auto validated = validate_catalog(additions); !validated) {
        return std::unexpected(validated.error());
    }

    std::vector<paged::CatalogNameEntry> entries;
    entries.reserve(additions.tables.size() + existing->tables.size());
    current = existing->tables.begin();
    std::uint64_t issued = 0;
    for (const auto& [name, table] : additions.tables) {
        while (current != existing->tables.end() && current->name < name) {
            entries.push_back(retain_name(*current));
            ++current;
        }
        const auto entry = write_table(writer, ids->first + issued, name, table);
        if (!entry) {
            return std::unexpected(entry.error());
        }
        entries.push_back(*entry);
        ++issued;
    }
    for (; current != existing->tables.end(); ++current) {
        entries.push_back(retain_name(*current));
    }
    const auto target = finish_catalog(writer, entries, ids->last, *roots);
    if (!target) {
        return std::unexpected(target.error());
    }
    return PagedCatalogCommitPlan(file, *base, *target, std::move(writer).release_images());
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged catalog addition plan");
}

Result<PagedCatalogCommitPlan> plan_catalog_paged_create(const paged::File& file,
                                                         const paged::RootEpoch& epoch,
                                                         const CatalogState& additions,
                                                         std::uint64_t& issued_table_id) try {
    const auto base = file.anchor();
    if (!base) {
        return std::unexpected(base.error());
    }
    if (*base != epoch.anchor() || file.published_epoch_for_writer().get() != std::addressof(epoch)) {
        return paged::page_error(ErrorCode::conflict, "paged CREATE snapshot changed");
    }
    if (additions.tables.size() != 1 || !additions.canonical_catalog_extent) {
        return paged::page_error(ErrorCode::invalid_argument, "paged CREATE needs one checked schema");
    }
    const auto& [name, table] = *additions.tables.begin();
    if (table.base || !table.delta.empty() || !table.row_ids.active() || table.row_ids.size() != 0 ||
        table.row_ids.high_water() != 0) {
        return paged::page_error(ErrorCode::invalid_argument, "paged CREATE needs an empty table");
    }
    const auto& roots = epoch.roots();
    if (!roots.reusable.is_null() || !roots.retirement.is_null()) {
        return paged::page_error(ErrorCode::unsupported, "paged CREATE needs the checked Reserve profile");
    }
    const auto existing = read_paged_catalog_metadata(file, {.schema_bytes = kCatalogSchemaBytes});
    if (!existing) {
        return std::unexpected(existing.error());
    }
    const auto position =
        std::ranges::lower_bound(existing->tables, name, {}, &PagedCatalogTableReference::name);
    if (position != existing->tables.end() && position->name == name) {
        return paged::page_error(ErrorCode::constraint, "table already exists");
    }
    if (existing->tables.size() >= kMaxTables) {
        return paged::page_error(ErrorCode::limit, "table or column limit exceeded");
    }
    const auto ids = plan_table_ids({existing->table_id_high_water, {}}, 1);
    if (!ids) {
        return std::unexpected(ids.error());
    }
    const auto limits = file.limits();
    constexpr auto overhead = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    if (base->generation == std::numeric_limits<std::uint64_t>::max() || limits.wal_bytes < overhead) {
        return plan_limit();
    }
    CatalogWriter writer(*base, roots, file.reusable_root_destination(), limits,
                         (limits.wal_bytes - overhead) / paged::kWalFrameBytes);
    // Schema, descriptor, one name node, identity and RootSet.
    if (auto admitted = writer.admit_minimum(5); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    const auto schema = write_schema(writer, {ids->first, 1}, name, table);
    if (!schema) {
        return std::unexpected(schema.error());
    }
    const paged::TableDescriptor descriptor{
        ids->first, 1, writer.generation, 0, table.storage, *schema, {}, {}, {}, 0};
    const auto added = write_descriptor(writer, name, descriptor);
    if (!added) {
        return std::unexpected(added.error());
    }
    std::vector<paged::CatalogNameEntry> names;
    names.reserve(existing->tables.size() + 1);
    for (auto current = existing->tables.begin(); current != position; ++current) {
        names.push_back(retain_name(*current));
    }
    names.push_back(*added);
    for (auto current = position; current != existing->tables.end(); ++current) {
        names.push_back(retain_name(*current));
    }
    const auto target = finish_catalog(writer, names, ids->last, roots);
    if (!target) {
        return std::unexpected(target.error());
    }
    issued_table_id = ids->first;
    return PagedCatalogCommitPlan(file, *base, *target, std::move(writer).release_images());
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged CREATE plan");
}

/// Stage exactly the changed tables of one validated logical successor.
[[nodiscard]] Result<PagedCatalogCommitPlan>
plan_catalog_publication(const paged::File& file, const CatalogState& candidate,
                         const std::set<std::string, std::less<>>& changed_tables,
                         PagedCatalogChange change) try {
    auto base = file.anchor();
    if (!base) {
        return std::unexpected(std::move(base.error()));
    }
    if (base->generation == std::numeric_limits<std::uint64_t>::max() ||
        candidate.tables.size() > kMaxTables) {
        return plan_limit();
    }
    if (candidate.generation != base->generation + 1) {
        return paged::page_error(ErrorCode::conflict, "paged SQL catalog generation changed");
    }
    auto roots = file.root_set();
    if (!roots) {
        return std::unexpected(std::move(roots.error()));
    }
    if (!roots->reusable.is_null() || !roots->retirement.is_null()) {
        return paged::page_error(ErrorCode::unsupported, "paged SQL publication needs an append-only owner");
    }
    const auto limits = file.limits();
    constexpr auto framing_bytes = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    if (limits.wal_bytes < framing_bytes) {
        return plan_limit();
    }
    CatalogWriter writer(*base, *roots, file.reusable_root_destination(), limits,
                         (limits.wal_bytes - framing_bytes) / paged::kWalFrameBytes);
    if (changed_tables.empty()) {
        const auto target = writer.finish(roots->catalog, *roots);
        if (!target) {
            return std::unexpected(target.error());
        }
        return PagedCatalogCommitPlan(file, *base, *target, std::move(writer).release_images());
    }
    const PagedCatalogReadLimits read_limits{.max_tables = kMaxTables, .schema_bytes = kCatalogSchemaBytes};
    const auto existing = read_paged_catalog_metadata(file, read_limits);
    if (!existing) {
        return std::unexpected(existing.error());
    }

    // Merge the already ordered name and write sets. Everything in the base must
    // appear in the candidate since the admitted SQL dialect has no DROP.
    auto current = existing->tables.begin();
    auto written = changed_tables.begin();
    std::size_t new_tables = 0;
    std::size_t minimum_pages = 3;
    static_assert(kMaxTables <= (std::numeric_limits<std::size_t>::max() - 3) / (2 + 2 * kMaxRows));
    for (const auto& [name, table] : candidate.tables) {
        if ((current != existing->tables.end() && current->name < name) ||
            (written != changed_tables.end() && *written < name)) {
            return paged::page_error(ErrorCode::invalid_argument, "paged SQL catalog names differ");
        }
        const bool present = current != existing->tables.end() && current->name == name;
        const bool changed = written != changed_tables.end() && *written == name;
        if (changed) {
            ++written;
            const auto base_rows = table.base ? table.base->row_count : 0;
            if (base_rows > kMaxRows || table.delta.size() > kMaxRows - base_rows) {
                return plan_limit();
            }
            const auto rows = base_rows + table.delta.size();
            if (!table.row_ids.active() || table.row_ids.size() != rows ||
                (present && table.row_ids.high_water() < current->table.row_id_high_water)) {
                return paged::page_error(ErrorCode::invalid_argument, "paged SQL row identity owner differs");
            }
            ++minimum_pages;
            if (change == PagedCatalogChange::logical) {
                minimum_pages += minimum_row_pages(rows);
                if (paged::bigint_pair_index_binding(1, 1, table.columns, table.primary_key_columns)) {
                    minimum_pages += fixed_tree_pages(rows, paged::kMaxBigintPairLeafEntries,
                                                      paged::kMaxBigintPairBranchEntries);
                }
            } else if (!present) {
                return paged::page_error(ErrorCode::invalid_argument, "paged consolidation table is missing");
            }
        }
        if (present) {
            ++current;
        } else {
            if (!changed) {
                return paged::page_error(ErrorCode::invalid_argument,
                                         "paged SQL write set omits a new table");
            }
            ++minimum_pages;
            ++new_tables;
        }
    }
    if (current != existing->tables.end() || written != changed_tables.end()) {
        return paged::page_error(ErrorCode::invalid_argument, "paged SQL catalog names differ");
    }
    if (new_tables > std::numeric_limits<std::uint64_t>::max() - existing->table_id_high_water) {
        return paged::page_error(ErrorCode::limit, "paged TableId counter exhausted");
    }
    if (auto extent = writer.admit_minimum(minimum_pages); !extent) {
        return std::unexpected(std::move(extent.error()));
    }

    if (change == PagedCatalogChange::consolidation) {
        if (auto verified = prove_raw_consolidation(file, *base, candidate, changed_tables); !verified) {
            return std::unexpected(std::move(verified.error()));
        }
    }
    if (new_tables == 0 && candidate.tables.size() == 1 && change == PagedCatalogChange::logical) {
        const auto& [name, table] = *candidate.tables.begin();
        writer.try_reserve(inline_table_frames(table, name));
    }
    std::vector<paged::CatalogNameEntry> entries;
    entries.reserve(candidate.tables.size());
    current = existing->tables.begin();
    written = changed_tables.begin();
    auto table_high_water = existing->table_id_high_water;
    for (const auto& [name, table] : candidate.tables) {
        const auto* previous =
            current != existing->tables.end() && current->name == name ? &*current++ : nullptr;
        if (written == changed_tables.end() || *written != name) {
            entries.push_back(retain_name(*previous));
            continue;
        }
        ++written;
        const auto entry = change == PagedCatalogChange::consolidation
                               ? write_consolidated_descriptor(writer, name, table, previous->table)
                               : write_table(writer, previous ? previous->table_id : ++table_high_water, name,
                                             table, previous ? &previous->table : nullptr);
        if (!entry) {
            return std::unexpected(entry.error());
        }
        entries.push_back(*entry);
    }
    const auto target = finish_catalog(writer, entries, table_high_water, *roots);
    if (!target) {
        return std::unexpected(target.error());
    }
    return PagedCatalogCommitPlan(file, *base, *target, std::move(writer).release_images());
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged SQL catalog publication");
}

namespace {

/// Prove a row-backed target's tuple uniqueness without owning its key set.
[[nodiscard]] Result<bool> verify_ordered_delete_keys(PagedTableCursor& cursor) {
    const auto columns = std::span{cursor.schema().primary_key_columns};
    std::optional<Row> previous;
    for (;;) {
        auto current = cursor.next();
        if (!current) {
            return std::unexpected(std::move(current.error()));
        }
        if (!*current) {
            break;
        }
        if (previous &&
            !(compare_composite_primary_keys(
                  columns,
                  [&](std::size_t column, Value&) -> const Value& { return previous->values[column]; },
                  [&](std::size_t column, Value&) -> const Value& { return (**current).values[column]; }) <
              0)) {
            return false;
        }
        previous = std::move(**current);
    }
    if (auto restarted = cursor.rewind(); !restarted) {
        return std::unexpected(std::move(restarted.error()));
    }
    return true;
}

/// Admit the fresh-only bounded pair planner before an optional predecessor census.
[[nodiscard]] bool admits_pair_tail(const CatalogWriter& writer, const paged::RootEpoch& epoch,
                                    const paged::TableDescriptor& table, std::size_t frames) {
    if (!table.segment_manifest.is_null() || table.primary_index.is_null() || table.row_directory.is_null() ||
        epoch.roots().credit_count != 0) {
        return false;
    }
    assert(frames != 0);
    const auto last = writer.next(frames - 1);
    return last && last->id > epoch.anchor().high_water;
}

/// Bind the exact original pair, live record and qualified directory version.
[[nodiscard]] Result<PagedPrimaryLocation>
checked_pair_mutation_entry(const paged::Anchor& base, const paged::TableDescriptor& table,
                            const paged::SchemaDefinition& schema, paged::BigintPairKey key,
                            std::uint64_t row_id, const PagedCatalogPageReader& reader) {
    if (row_id == 0 || row_id > table.row_id_high_water) {
        return paged::page_error(ErrorCode::corruption,
                                 "paged pair mutation identity differs from its table");
    }
    PagedPrimaryLocation witness;
    auto row = read_bound_paged_pair_row(base, table, schema, key, reader,
                                         kMaxCatalogBytes + paged::kMaxRowValueStreamBytes, &witness);
    if (!row) {
        return std::unexpected(std::move(row.error()));
    }
    if (!*row || witness.row_id != row_id || witness.segment || witness.row_version == 0 ||
        witness.directory_pages == 0 || witness.directory_pages > paged::kMaxRowDirectoryEraseImages) {
        return paged::page_error(ErrorCode::corruption, "paged pair mutation witness differs");
    }
    return witness;
}

/// Transfer exactly the prepared destination prefix into the still-private catalog writer.
[[nodiscard]] Result<void> append_pair_images(CatalogWriter& writer, std::span<paged::PageImage> images,
                                              std::span<const paged::PageRef> destinations) {
    assert(images.size() <= destinations.size());
    for (std::size_t ordinal = 0; ordinal < images.size(); ++ordinal) {
        auto added = writer.append([&](paged::PageRef ref) -> Result<paged::PageImage> {
            if (ref != destinations[ordinal]) {
                return paged::page_error(ErrorCode::corruption, "paged pair mutation destination differs");
            }
            return std::move(images[ordinal]);
        });
        if (!added) {
            return std::unexpected(std::move(added.error()));
        }
    }
    return {};
}

constexpr auto kPairEraseFrames = paged::kMaxRowDirectoryEraseImages + paged::kMaxPrimaryIndexEraseImages;

/// Stage one checked pair tombstone and fixed-width index path using only fresh destinations.
/// The caller has already checked the complete predecessor relation and selected the exact RowId.
[[nodiscard]] Result<std::optional<paged::TableDescriptor>>
try_pair_erase(CatalogWriter& writer, const paged::File& file, const paged::RootEpoch& epoch,
               const paged::TableDescriptor& table, const paged::SchemaDefinition& schema,
               paged::PrimaryIndexBinding binding, paged::BigintPairKey key, std::uint64_t row_id) {
    if (!admits_pair_tail(writer, epoch, table, kPairEraseFrames)) {
        return std::nullopt;
    }
    const auto& base = epoch.anchor();
    std::array<paged::PageRef, kPairEraseFrames> destinations;
    for (std::size_t i = 0; i < destinations.size(); ++i) {
        const auto next = writer.next(i);
        if (!next || next->id <= base.high_water) {
            return std::nullopt;
        }
        destinations[i] = *next;
    }
    auto allowance = kSqlMutationPointReadLimits.max_page_reads;
    const PagedCatalogPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                              std::span<std::byte> bytes) -> Result<void> {
        if (allowance == 0) {
            return paged::page_error(ErrorCode::limit, "paged pair erase read budget exhausted");
        }
        --allowance;
        return file.read_snapshot_page(epoch, ref, kind, bytes);
    };
    const auto entry = checked_pair_mutation_entry(base, table, schema, key, row_id, reader);
    if (!entry) {
        return std::unexpected(entry.error());
    }
    const auto reserved = std::span<const paged::PageRef>{destinations};
    auto directory =
        paged::plan_row_erase(base, table.row_directory, table.table_id, table.schema_version, row_id,
                              entry->row_version, reserved.first(paged::kMaxRowDirectoryEraseImages), reader);
    if (!directory) {
        return std::unexpected(std::move(directory.error()));
    }
    const auto index_destinations =
        reserved.subspan(directory->images.size(), paged::kMaxPrimaryIndexEraseImages);
    auto index = paged::plan_bigint_pair_erase(base, table.primary_index, binding, key, row_id,
                                               index_destinations, reader);
    if (!index) {
        return std::unexpected(std::move(index.error()));
    }
    if (auto added = append_pair_images(writer, directory->images, reserved); !added) {
        return std::unexpected(std::move(added.error()));
    }
    if (auto added = append_pair_images(writer, index->images, index_destinations); !added) {
        return std::unexpected(std::move(added.error()));
    }
    auto descriptor = table;
    descriptor.advance_logical_revision(writer.generation);
    descriptor.row_directory = directory->directory_root;
    descriptor.primary_index = index->index_root;
    // The ordinary DELETE clears even a metadata-only consolidated prefix.
    descriptor.consolidated_rows = 0;
    return descriptor;
}

[[nodiscard]] Result<paged::PageRef>
write_deleted_directory(CatalogWriter& writer, const paged::File& file,
                        const std::shared_ptr<const paged::RootEpoch>& epoch,
                        const paged::TableDescriptor& descriptor, std::span<const Column> schema,
                        const PagedDeleteSelection& selection, std::uint64_t request_limit);

} // namespace

Result<std::optional<PagedCatalogCommitPlan>>
plan_catalog_paged_delete(const paged::File& file, std::shared_ptr<const paged::RootEpoch> epoch,
                          const sql::Delete& statement, std::span<const Value> parameters,
                          std::uint64_t& affected) try {
    if (!epoch) {
        return paged::page_error(ErrorCode::invalid_argument, "paged DELETE requires a retained root");
    }
    auto base = file.anchor();
    if (!base) {
        return std::unexpected(std::move(base.error()));
    }
    if (*base != epoch->anchor()) {
        // The ordinary transaction route can validate and rebase its retained snapshot.
        return std::nullopt;
    }
    if (auto admitted = validate_select_parameters(parameters); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    constexpr auto request_limit = std::uint64_t{1} << 22;
    auto cursor = PagedTableCursor::open(epoch, statement.table, file,
                                         {.max_page_reads = request_limit, .max_row_visits = request_limit});
    if (!cursor) {
        return std::unexpected(std::move(cursor.error()));
    }
    const auto& schema = cursor->schema();
    if (statement.where && std::ranges::any_of(schema.columns, &Column::primary_key)) {
        return std::nullopt;
    }
    auto metadata = read_paged_catalog_metadata(file, {.schema_bytes = kCatalogSchemaBytes});
    if (!metadata) {
        return std::unexpected(std::move(metadata.error()));
    }
    const auto table =
        std::ranges::find(metadata->tables, statement.table, &PagedCatalogTableReference::name);
    if (table == metadata->tables.end()) {
        return paged::page_error(ErrorCode::corruption, "paged DELETE table differs from its bound catalog");
    }
    auto descriptor = table->table;
    const bool segmented = !descriptor.segment_manifest.is_null();
    // The verified private pair overlay can settle this exact dense predicate without
    // the direct planner's ordered-key verification and complete survivor scan.
    if (!segmented && descriptor.consolidated_rows == 0 &&
        admits_paged_pair_point(schema, statement.where, parameters)) {
        return std::nullopt;
    }
    if (statement.where && !schema.primary_key_columns.empty()) {
        if (segmented) {
            return std::nullopt;
        }
        auto ordered = verify_ordered_delete_keys(*cursor);
        if (!ordered) {
            return std::unexpected(std::move(ordered.error()));
        }
        if (!*ordered) {
            return std::nullopt;
        }
    }

    auto selection = prepare_paged_delete(*cursor, statement, parameters);
    if (!selection) {
        return std::unexpected(std::move(selection.error()));
    }
    const auto pair_binding = paged::bigint_pair_index_binding(descriptor.table_id, descriptor.schema_version,
                                                               schema.columns, schema.primary_key_columns);
    if (statement.where && selection->affected != 0 && pair_binding && !descriptor.primary_index.is_null()) {
        // The compound index is authoritative for indexed reads. Establish a checked
        // predecessor census before rebuilding it, after ordinary predicate admission.
        if (auto measured = measure_paged_catalog(file, *epoch); !measured) {
            return std::unexpected(std::move(measured.error()));
        }
    }
    const auto& roots = epoch->roots();
    const auto limits = file.limits();
    constexpr auto framing_bytes = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    if (base->generation == std::numeric_limits<std::uint64_t>::max() || limits.wal_bytes < framing_bytes) {
        return plan_limit();
    }
    CatalogWriter writer(*base, roots, file.reusable_root_destination(), limits,
                         (limits.wal_bytes - framing_bytes) / paged::kWalFrameBytes);
    const auto retained = selection->visited - selection->affected;
    const PagedCatalogCommitPlan::DirectMutation removal{descriptor.table_id, selection->visited,
                                                         selection->affected, schema.columns.size(),
                                                         selection->removed_bytes};
    if (statement.where && pair_binding && selection->affected == 1 && selection->selected_pair &&
        !descriptor.primary_index.is_null() && !segmented) {
        auto erased = try_pair_erase(writer, file, *epoch, descriptor, schema, *pair_binding,
                                     selection->selected_pair->second, selection->selected_pair->first);
        if (!erased) {
            return std::unexpected(std::move(erased.error()));
        }
        if (*erased) {
            auto target = finish_table_mutation(writer, *metadata, *table, **erased, roots);
            if (!target) {
                return std::unexpected(std::move(target.error()));
            }
            affected = 1;
            PagedPairTableConstructions pair_constructions{};
            if (!(**erased).primary_index.is_null()) {
                pair_constructions.front().emplace(
                    PagedPairTableConstruction{**erased, retained, schema.columns.size(), false});
            }
            PagedCatalogCommitPlan plan(file, *base, *target, std::move(writer).release_images(), {}, {},
                                        pair_constructions);
            plan.direct_mutation_ = removal;
            return plan;
        }
    }
    const bool rewrite = selection->affected != 0 || segmented;
    const auto directory_frames = rewrite ? fixed_tree_pages(retained, paged::kMaxRowDirectoryLeafEntries,
                                                             paged::kMaxCountedRowDirectoryBranchEntries)
                                          : std::size_t{0};
    const auto index_frames =
        statement.where && pair_binding && rewrite
            ? fixed_tree_pages(retained, paged::kMaxBigintPairLeafEntries, paged::kMaxBigintPairBranchEntries)
            : 0;
    // At least the descriptor, name leaf, identity and root images follow the directory.
    if (auto admitted = writer.admit_minimum(directory_frames + index_frames + 4); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    if (rewrite) {
        descriptor.row_directory = {};
        if (retained != 0) {
            auto rebuilt = write_deleted_directory(writer, file, epoch, table->table, schema.columns,
                                                   *selection, request_limit);
            if (!rebuilt) {
                return std::unexpected(std::move(rebuilt.error()));
            }
            descriptor.row_directory = *rebuilt;
        }
    }
    descriptor.advance_logical_revision(writer.generation);
    descriptor.consolidated_rows = 0;
    descriptor.segment_manifest = {};
    if (!statement.where) {
        descriptor.primary_index = {};
    } else if (pair_binding && rewrite) {
        if (auto restarted = cursor->rewind(); !restarted) {
            return std::unexpected(std::move(restarted.error()));
        }
        std::size_t ordinal = 0;
        auto index = write_pair_index(
            writer, *pair_binding, retained, [&](std::size_t) -> Result<paged::BigintPairIndexEntry> {
                while (ordinal < selection->visited) {
                    auto row = cursor->next();
                    if (!row) {
                        return std::unexpected(std::move(row.error()));
                    }
                    if (!*row) {
                        break;
                    }
                    const auto position = ordinal++;
                    if (selection->removed && (*selection->removed)[position]) {
                        continue;
                    }
                    auto key = read_pair_cells((**row).values, *pair_binding);
                    if (!key) {
                        return std::unexpected(std::move(key.error()));
                    }
                    return paged::BigintPairIndexEntry{*key, cursor->last_row_id()};
                }
                return paged::page_error(ErrorCode::corruption, "paged DELETE tuple selection differs");
            });
        if (!index) {
            return std::unexpected(std::move(index.error()));
        }
        descriptor.primary_index = *index;
    }
    auto target = finish_table_mutation(writer, *metadata, *table, descriptor, roots);
    if (!target) {
        return std::unexpected(std::move(target.error()));
    }
    affected = static_cast<std::uint64_t>(selection->affected);
    PagedCatalogCommitPlan plan(file, *base, *target, std::move(writer).release_images());
    plan.direct_mutation_ = removal;
    return plan;
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged DELETE publication");
}

namespace {

/// Interleave unchanged coordinates with newly emitted record slots in one directory leaf window.
class RewrittenRowDirectory {
  public:
    RewrittenRowDirectory(CatalogWriter& writer, paged::SchemaOwner owner)
        : directory_(writer, owner.table_id),
          packed_(writer, owner, [this](auto page, auto records) { return bind_locations(page, records); }) {}

    [[nodiscard]] Result<void> append(const paged::RowDirectoryEntry& entry) {
        assert(size_ < pending_.size());
        pending_[size_++] = entry;
        return flush_ready();
    }

    [[nodiscard]] Result<void> append_bigints(const paged::RowDirectoryEntry& entry,
                                              std::span<const std::int64_t> replacement) {
        defer_location(entry);
        if (auto added = packed_.add_bigints(entry.row_id, replacement); !added) {
            return added;
        }
        return flush_ready();
    }

    [[nodiscard]] Result<void> append_encoded(const paged::RowDirectoryEntry& entry,
                                              std::vector<std::byte> replacement) {
        defer_location(entry);
        if (auto added = packed_.add(entry.row_id, std::move(replacement)); !added) {
            return added;
        }
        return flush_ready();
    }

    [[nodiscard]] Result<paged::PageRef> finish() {
        if (auto flushed = flush(); !flushed) {
            return std::unexpected(std::move(flushed.error()));
        }
        return directory_.finish();
    }

  private:
    void defer_location(paged::RowDirectoryEntry entry) noexcept {
        assert(size_ < pending_.size());
        entry.location = paged::RowTombstone{};
        pending_[size_++] = entry;
    }

    [[nodiscard]] Result<void> flush_ready() {
        return size_ == pending_.size() ? flush() : Result<void>{};
    }

    [[nodiscard]] Result<void> bind_locations(paged::PageRef page,
                                              std::span<const paged::RowRecordImage> records) {
        std::uint16_t slot = 1;
        for (const auto& record : records) {
            while (witness_ < size_ && pending_[witness_].row_id < record.row_id) {
                ++witness_;
            }
            if (witness_ == size_ || pending_[witness_].row_id != record.row_id ||
                !std::holds_alternative<paged::RowTombstone>(pending_[witness_].location)) {
                return paged::page_error(ErrorCode::corruption, "paged replacement locator differs");
            }
            auto& entry = pending_[witness_++];
            entry.version = record.version;
            entry.location = paged::RowRecordLocation{page, slot++};
        }
        return {};
    }

    [[nodiscard]] Result<void> flush() {
        if (auto flushed = packed_.flush(); !flushed) {
            return flushed;
        }
        for (const auto& entry : std::span{pending_}.first(size_)) {
            if (!std::holds_alternative<paged::RowRecordLocation>(entry.location)) {
                return paged::page_error(ErrorCode::corruption, "paged replacement locator missing");
            }
            if (auto added = directory_.append(entry); !added) {
                return added;
            }
        }
        size_ = 0;
        witness_ = 0;
        return {};
    }

    RowDirectoryBuilder directory_;
    PackedRows packed_;
    std::array<paged::RowDirectoryEntry, paged::kMaxRowDirectoryLeafEntries> pending_;
    std::size_t size_ = 0;
    std::size_t witness_ = 0;
};

/// Keep row-backed survivors unchanged and demote surviving segment locators in order.
Result<paged::PageRef> write_deleted_directory(CatalogWriter& writer, const paged::File& file,
                                               const std::shared_ptr<const paged::RootEpoch>& epoch,
                                               const paged::TableDescriptor& descriptor,
                                               std::span<const Column> schema,
                                               const PagedDeleteSelection& selection,
                                               std::uint64_t request_limit) {
    auto reads = request_limit;
    const paged::SegmentPageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                              std::span<std::byte> bytes) -> Result<void> {
        if (reads == 0) {
            return paged::page_error(ErrorCode::limit, "paged DELETE replay page read limit exceeded");
        }
        --reads;
        return file.read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto rows = paged::RowDirectoryCursor::open(
        epoch, descriptor, read, {.max_page_reads = request_limit, .max_row_visits = request_limit});
    if (!rows) {
        return std::unexpected(std::move(rows.error()));
    }
    const auto replay = [&]<typename Append>(auto& output, const Append& append) -> Result<paged::PageRef>
        requires std::invocable<const Append&, const paged::RowDirectoryEntry&>
    {
        std::size_t ordinal = 0;
        for (;;) {
            auto entry = rows->next();
            if (!entry) {
                return std::unexpected(std::move(entry.error()));
            }
            if (!*entry) {
                break;
            }
            if (ordinal >= selection.visited) {
                return paged::page_error(ErrorCode::corruption, "paged DELETE locator exceeds selection");
            }
            if (!selection.removed || !(*selection.removed)[ordinal]) {
                if (auto added = append(**entry); !added) {
                    return std::unexpected(std::move(added.error()));
                }
            }
            ++ordinal;
        }
        if (ordinal != selection.visited) {
            return paged::page_error(ErrorCode::corruption, "paged DELETE locator count differs");
        }
        return output.finish();
    };
    if (descriptor.segment_manifest.is_null()) {
        RowDirectoryBuilder output(writer, descriptor.table_id);
        return replay(output, [&](const paged::RowDirectoryEntry& entry) -> Result<void> {
            if (!std::holds_alternative<paged::RowRecordLocation>(entry.location)) {
                return paged::page_error(ErrorCode::corruption, "paged DELETE row locator differs");
            }
            return output.append(entry);
        });
    }

    auto segment = paged::ColumnSegmentReader::open(epoch->anchor(), descriptor, schema, read);
    if (!segment) {
        return std::unexpected(std::move(segment.error()));
    }
    const paged::SchemaOwner owner{descriptor.table_id, descriptor.schema_version};
    RewrittenRowDirectory output(writer, owner);
    const bool inline_bigints = schema.size() <= paged::kMaxInlineBigintRowColumns &&
                                std::ranges::all_of(schema, ColumnSegment::stores_dense_bigints);
    std::array<std::int64_t, paged::kMaxInlineBigintRowColumns> values;
    std::vector<paged::RowValueOverflow> refs;
    return replay(output, [&](const paged::RowDirectoryEntry& entry) -> Result<void> {
        if (std::holds_alternative<paged::RowRecordLocation>(entry.location)) {
            return output.append(entry);
        }
        auto row = segment->row(entry);
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        if (inline_bigints) {
            const auto integers = std::span{values}.first(schema.size());
            for (std::size_t column = 0; column < integers.size(); ++column) {
                const auto* value = std::get_if<std::int64_t>(&row->values[column]);
                if (!value) {
                    return paged::page_error(ErrorCode::corruption, "paged DELETE segment cell differs");
                }
                integers[column] = *value;
            }
            return output.append_bigints(entry, integers);
        }
        auto record = write_row_values(writer, owner, entry.row_id, row->values, schema, refs);
        if (!record) {
            return std::unexpected(std::move(record.error()));
        }
        return output.append_encoded(entry, std::move(*record));
    });
}

/// Replay the selected row ordinals with original stable ids and checked key witnesses.
[[nodiscard]] Result<paged::PageRef> write_updated_directory(
    CatalogWriter& writer, const paged::File& file, const std::shared_ptr<const paged::RootEpoch>& epoch,
    const paged::TableDescriptor& descriptor, PagedUpdateSelection& selection, std::size_t width,
    std::optional<std::size_t> key_column, std::uint64_t request_limit) {
    const auto read = [&file, &epoch](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        return file.read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto rows = paged::RowDirectoryCursor::open(
        epoch, descriptor, read, {.max_page_reads = request_limit, .max_row_visits = request_limit});
    if (!rows) {
        return std::unexpected(std::move(rows.error()));
    }
    // BIGINT keys never use overflow and each exact probe checks at most one path.
    auto key_reads = std::uint64_t{kMaxRows} * (paged::kMaxPrimaryIndexHeight + 1U);
    const auto read_key = [&read, &key_reads](paged::PageRef ref, paged::PageKind kind,
                                              std::span<std::byte> bytes) -> Result<void> {
        if (key_reads == 0) {
            return paged::page_error(ErrorCode::limit, "paged UPDATE primary lookup read limit exceeded");
        }
        --key_reads;
        return read(ref, kind, bytes);
    };
    assert(selection.staged && selection.rewrite);
    RewrittenRowDirectory output(writer, {descriptor.table_id, descriptor.schema_version});
    std::array<std::int64_t, paged::kMaxInlineBigintRowColumns> values;
    const auto replacement = std::span{values}.first(width);
    std::size_t ordinal = 0;
    std::size_t replacement_ordinal = 0;
    for (;;) {
        auto entry = rows->next();
        if (!entry) {
            return std::unexpected(std::move(entry.error()));
        }
        if (!*entry) {
            break;
        }
        if (ordinal >= selection.visited) {
            return paged::page_error(ErrorCode::corruption, "paged UPDATE original locator differs");
        }
        const auto append = [&]() -> Result<void> {
            if (!(*selection.rewrite)[ordinal]) {
                if (!std::holds_alternative<paged::RowRecordLocation>((**entry).location)) {
                    return paged::page_error(ErrorCode::corruption,
                                             "paged UPDATE missing demoted segment row");
                }
                return output.append(**entry);
            }
            const auto offset = core::checked_multiply(replacement_ordinal++, selection.stride);
            if (!offset) {
                return std::unexpected(std::move(offset.error()));
            }
            auto staged = selection.staged->read(*offset);
            if (!staged) {
                return std::unexpected(std::move(staged.error()));
            }
            if (staged->values.size() != width) {
                return paged::page_error(ErrorCode::corruption, "paged UPDATE staged width differs");
            }
            for (std::size_t column = 0; column < width; ++column) {
                const auto* value = std::get_if<std::int64_t>(&staged->values[column]);
                if (!value) {
                    return paged::page_error(ErrorCode::corruption, "paged UPDATE staged type differs");
                }
                replacement[column] = *value;
            }
            if (key_column) {
                auto key_row =
                    paged::lookup_primary_index(descriptor.primary_index, writer.identity,
                                                {descriptor.table_id, descriptor.schema_version,
                                                 SqlType::bigint, static_cast<std::uint32_t>(*key_column)},
                                                staged->values[*key_column], read_key);
                if (!key_row) {
                    return std::unexpected(std::move(key_row.error()));
                }
                if (*key_row != (**entry).row_id) {
                    return paged::page_error(ErrorCode::corruption, "paged UPDATE primary mapping differs");
                }
            }
            return output.append_bigints(**entry, replacement);
        };
        if (auto added = append(); !added) {
            return std::unexpected(std::move(added.error()));
        }
        ++ordinal;
    }
    if (ordinal != selection.visited || replacement_ordinal != selection.rewritten) {
        return paged::page_error(ErrorCode::corruption, "paged UPDATE locator or replacement count differs");
    }
    return output.finish();
}

/// Stage the existing checked right-edge singleton plan after its new record page.
[[nodiscard]] Result<paged::PageRef> append_insert_locator(CatalogWriter& writer, const paged::Anchor& base,
                                                           const paged::TableDescriptor& table,
                                                           const paged::RowDirectoryEntry& entry,
                                                           const paged::RowDirectoryCursor::Reader& read) {
    std::array<paged::PageRef, paged::kMaxRowDirectoryAppendImages> destinations;
    std::size_t count = 0;
    for (auto& destination : destinations) {
        auto next = writer.next(count);
        if (!next) {
            break;
        }
        destination = *next;
        ++count;
    }
    if (count == 0) {
        return plan_limit();
    }
    auto plan = paged::plan_row_directory_append(base, table.row_directory, table.table_id, entry,
                                                 std::span{destinations}.first(count), read);
    if (!plan) {
        return std::unexpected(std::move(plan.error()));
    }
    for (std::size_t index = 0; index < plan->images.size(); ++index) {
        auto staged = writer.append([&](paged::PageRef destination) -> Result<paged::PageImage> {
            if (destination != destinations[index]) {
                return paged::page_error(ErrorCode::corruption, "paged INSERT destination differs");
            }
            return std::move(plan->images[index]);
        });
        if (!staged) {
            return std::unexpected(std::move(staged.error()));
        }
    }
    return plan->directory_root;
}

/// Read old coordinates alone. A rebuilt directory keeps all live identities and the descriptor high water.
[[nodiscard]] Result<void> retain_insert_locators(RowDirectoryBuilder& directory,
                                                  const std::shared_ptr<const paged::RootEpoch>& epoch,
                                                  const paged::TableDescriptor& table,
                                                  std::size_t existing_rows,
                                                  const paged::RowDirectoryCursor::Reader& read) {
    constexpr auto requests = std::uint64_t{1} << 22;
    auto cursor = paged::RowDirectoryCursor::open(epoch, table, read,
                                                  {.max_page_reads = requests, .max_row_visits = requests});
    if (!cursor) {
        return std::unexpected(std::move(cursor.error()));
    }
    for (std::size_t ordinal = 0;; ++ordinal) {
        auto entry = cursor->next();
        if (!entry) {
            return std::unexpected(std::move(entry.error()));
        }
        if (!*entry && ordinal == existing_rows) {
            return {};
        }
        if (!*entry || ordinal == existing_rows) {
            return paged::page_error(ErrorCode::corruption, "paged INSERT predecessor row count differs");
        }
        if (auto added = directory.append(**entry); !added) {
            return added;
        }
    }
}

/// Pack only incoming records and bind their assigned slots in checked RowId order.
[[nodiscard]] Result<paged::PageRef> write_insert_directory(
    CatalogWriter& writer, const paged::File& file, const std::shared_ptr<const paged::RootEpoch>& epoch,
    const paged::TableDescriptor& table, std::span<const Column> schema, std::size_t existing_rows,
    std::size_t added_rows, std::size_t inline_extent, const PagedInsertRowReader& read_row) {
    const bool copy_right_edge = added_rows == 1 && epoch->roots().credit_count == 0;
    const paged::RowDirectoryCursor::Reader read_page = [&](paged::PageRef ref, paged::PageKind kind,
                                                            std::span<std::byte> bytes) {
        return file.read_snapshot_page(*epoch, ref, kind, bytes);
    };
    RowDirectoryBuilder directory(writer, table.table_id);
    if (!copy_right_edge) {
        if (auto retained = retain_insert_locators(directory, epoch, table, existing_rows, read_page);
            !retained) {
            return std::unexpected(std::move(retained.error()));
        }
    }

    std::optional<paged::RowDirectoryEntry> singleton;
    const paged::SchemaOwner owner{table.table_id, table.schema_version};
    PackedRows rows(writer, owner,
                    [&](paged::PageRef ref, std::span<const paged::RowRecordImage> records) -> Result<void> {
                        if (copy_right_edge) {
                            assert(records.size() == 1 && !singleton);
                            singleton.emplace(records.front().row_id, records.front().version,
                                              paged::RowRecordLocation{ref, 1});
                            return {};
                        }
                        std::uint16_t slot = 1;
                        for (const auto& record : records) {
                            if (auto added = directory.append(
                                    {record.row_id, record.version, paged::RowRecordLocation{ref, slot++}});
                                !added) {
                                return added;
                            }
                        }
                        return {};
                    });
    std::array<std::int64_t, paged::kMaxInlineBigintRowColumns> values;
    std::vector<paged::RowValueOverflow> refs;
    for (std::size_t ordinal = 0; ordinal < added_rows; ++ordinal) {
        const auto id = table.row_id_high_water + ordinal + 1;
        auto row = read_row();
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        if (row->values.size() != schema.size()) {
            return paged::page_error(ErrorCode::corruption, "paged INSERT staged row width differs");
        }
        const auto pack = [&]() -> Result<void> {
            if (inline_extent == 0) {
                auto encoded = write_row_values(writer, owner, id, row->values, schema, refs);
                if (!encoded) {
                    return std::unexpected(std::move(encoded.error()));
                }
                return rows.add(id, std::move(*encoded));
            }
            const auto integers = std::span(values).first(schema.size());
            for (std::size_t column = 0; column < integers.size(); ++column) {
                const auto* cell = std::get_if<std::int64_t>(&row->values[column]);
                if (!cell) {
                    return paged::page_error(ErrorCode::corruption, "paged INSERT staged cell type differs");
                }
                integers[column] = *cell;
            }
            return rows.add_bigints(id, integers);
        };
        if (auto packed = pack(); !packed) {
            return std::unexpected(std::move(packed.error()));
        }
    }
    if (auto flushed = rows.flush(); !flushed) {
        return std::unexpected(std::move(flushed.error()));
    }
    if (copy_right_edge) {
        assert(singleton);
        return append_insert_locator(writer, epoch->anchor(), table, *singleton, read_page);
    }
    return directory.finish();
}

/// Bind large index keys to their actual newly encoded row overflow owner.
class ReplacementKeyOverflow {
  public:
    [[nodiscard]] Result<void> record(std::size_t ordinal, std::uint64_t row_id, paged::PageRef ref) {
        assert(ordinal < kMaxRows);
        if (!file_) {
            auto opened = vfs::detail::open_private_scratch_file();
            if (!opened) {
                return std::unexpected(std::move(opened.error()));
            }
            file_ = std::move(*opened);
        }
        std::array<std::byte, kRecordBytes> record{};
        const auto bytes = std::span{record};
        core::write_le(bytes.first<8>(), row_id);
        core::write_le(bytes.subspan<8, 8>(), ref.id);
        core::write_le(bytes.subspan<16, 8>(), ref.birth);
        core::write_le(bytes.last<4>(), storage::detail::storage_crc32c(bytes.first<24>()));
        return file_->write(ordinal * kRecordBytes, bytes);
    }

    [[nodiscard]] Result<paged::PageRef> read(std::size_t ordinal, std::uint64_t row_id) const {
        assert(ordinal < kMaxRows);
        if (!file_) {
            return paged::page_error(ErrorCode::corruption, "paged replacement overflow witness missing");
        }
        std::array<std::byte, kRecordBytes> record;
        if (auto loaded = file_->read(ordinal * kRecordBytes, record); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        const auto bytes = std::span{record};
        const paged::PageRef ref{core::read_le<std::uint64_t>(bytes.subspan<8, 8>()),
                                 core::read_le<std::uint64_t>(bytes.subspan<16, 8>())};
        if (core::read_le<std::uint64_t>(bytes.first<8>()) != row_id || ref.is_null() || ref.birth == 0 ||
            core::read_le<std::uint32_t>(bytes.last<4>()) !=
                storage::detail::storage_crc32c(bytes.first<24>())) {
            return paged::page_error(ErrorCode::corruption, "paged replacement overflow witness differs");
        }
        return ref;
    }

  private:
    static constexpr auto kRecordBytes = 3 * sizeof(std::uint64_t) + sizeof(std::uint32_t);
    static_assert(kMaxRows <= platform::NativeFileBackend::maximum_offset() / kRecordBytes);
    std::unique_ptr<vfs::detail::NativeFile> file_;
};

struct ReplacementIndexEntry {
    Value key;
    std::uint64_t row_id;
    paged::PageRef overflow;
    paged::PageRef child{};

    [[nodiscard]] std::optional<paged::PrimaryIndexOverflow> overflow_owner() const noexcept {
        return overflow.is_null() ? std::nullopt
                                  : std::optional{paged::PrimaryIndexOverflow{row_id, overflow}};
    }
};

/// Keep one fence locally. A larger level lends its checked ordered frames to the next pass.
class ReplacementIndexFences {
  public:
    [[nodiscard]] Result<void> append(ReplacementIndexEntry entry) {
        if (count_ == 0) {
            first_.emplace(std::move(entry));
        } else {
            if (!spool_) {
                constexpr auto limit = kMaxCatalogBytes + kMaxRows * (PagedRowSpool::kRecordOverhead +
                                                                      5 * kCatalogBigintCellBytes);
                auto opened = PagedRowSpool::open(limit);
                if (!opened) {
                    return std::unexpected(std::move(opened.error()));
                }
                spool_.emplace(std::move(*opened));
                if (auto saved = save(std::move(*first_)); !saved) {
                    return saved;
                }
                first_.reset();
            }
            if (auto saved = save(std::move(entry)); !saved) {
                return saved;
            }
        }
        ++count_;
        return {};
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return count_;
    }

    [[nodiscard]] paged::PageRef root() const noexcept {
        assert(count_ <= 1);
        return first_ ? first_->child : paged::PageRef{};
    }

    [[nodiscard]] Result<ReplacementIndexEntry> read(std::uint64_t& offset) {
        assert(spool_);
        auto source = spool_->read(offset, &offset);
        if (!source) {
            return std::unexpected(std::move(source.error()));
        }
        if (source->values.size() != 6) {
            return paged::page_error(ErrorCode::corruption, "paged replacement fence width differs");
        }
        std::array<std::uint64_t, 5> words;
        for (std::size_t i = 0; i < words.size(); ++i) {
            const auto* value = std::get_if<std::int64_t>(&source->values[i + 1]);
            if (!value) {
                return paged::page_error(ErrorCode::corruption, "paged replacement fence type differs");
            }
            words[i] = std::bit_cast<std::uint64_t>(*value);
        }
        return ReplacementIndexEntry{
            std::move(source->values.front()), words[0], {words[1], words[2]}, {words[3], words[4]}};
    }

  private:
    [[nodiscard]] Result<void> save(ReplacementIndexEntry entry) {
        const auto word = [](std::uint64_t value) { return Value{std::bit_cast<std::int64_t>(value)}; };
        Row row;
        row.values.reserve(6);
        row.values.push_back(std::move(entry.key));
        row.values.push_back(word(entry.row_id));
        row.values.push_back(word(entry.overflow.id));
        row.values.push_back(word(entry.overflow.birth));
        row.values.push_back(word(entry.child.id));
        row.values.push_back(word(entry.child.birth));
        return spool_->append(row).transform([](std::uint64_t) {});
    }

    std::size_t count_ = 0;
    std::optional<ReplacementIndexEntry> first_;
    std::optional<PagedRowSpool> spool_;
};

/// Group one bounded index page. Preserve two children at the end of a branch level.
template <typename Read, typename Emit>
    requires std::same_as<std::invoke_result_t<const Read&, std::size_t>, Result<ReplacementIndexEntry>> &&
             std::same_as<std::invoke_result_t<const Emit&, std::span<ReplacementIndexEntry>>, Result<void>>
[[nodiscard]] Result<void> pack_replacement_index(SqlType type, std::size_t count, bool branch,
                                                  const Read& read, const Emit& emit) {
    constexpr auto capacity = paged::kPagePayloadBytes - paged::kPrimaryIndexHeaderBytes;
    constexpr auto memory = 4 * (paged::kMaxPrimaryKeyBytes + sizeof(ReplacementIndexEntry));
    const auto slot = branch ? paged::kPrimaryIndexBranchSlotBytes : paged::kPrimaryIndexLeafSlotBytes;
    std::vector<ReplacementIndexEntry> group;
    std::optional<ReplacementIndexEntry> pending;
    std::size_t consumed = 0;
    while (consumed != count || pending) {
        auto wire_left = capacity;
        auto memory_left = memory;
        group.clear();
        for (;;) {
            if (!pending) {
                if (consumed == count) {
                    break;
                }
                auto entry = read(consumed++);
                if (!entry) {
                    return std::unexpected(std::move(entry.error()));
                }
                pending.emplace(std::move(*entry));
            }
            const auto encoded = paged::primary_index_key_extent(type, pending->key);
            if (!encoded) {
                return std::unexpected(std::move(encoded.error()));
            }
            const auto* text = std::get_if<std::string>(&pending->key);
            const auto charge = sizeof(ReplacementIndexEntry) + (text ? text->size() : 0);
            if (slot + *encoded > wire_left || charge > memory_left) {
                break;
            }
            wire_left -= slot + *encoded;
            memory_left -= charge;
            group.push_back(std::move(*pending));
            pending.reset();
        }
        if (group.empty() || (branch && group.size() < 2)) {
            return paged::page_error(ErrorCode::corruption, "paged replacement index group is too small");
        }
        if (branch && pending && consumed == count) {
            // The bound admits at least four maximal children. Split off a pair only at the end.
            if (group.size() < 3) {
                return paged::page_error(ErrorCode::corruption, "paged replacement branch cannot split");
            }
            auto last = std::move(group.back());
            group.pop_back();
            if (auto written = emit(group); !written) {
                return written;
            }
            group.clear();
            group.push_back(std::move(last));
            group.push_back(std::move(*pending));
            pending.reset();
        }
        if (auto written = emit(group); !written) {
            return written;
        }
    }
    return {};
}

/// Select the admitted private stream or the ordinary row from the same source.
[[nodiscard]] Result<PagedPrivateRow> read_replacement_row(const PagedTableWrite& source,
                                                           const PagedTableBuffer* dense_source,
                                                           std::size_t ordinal) {
    if (dense_source) {
        return dense_source->read_bigint_stream(ordinal);
    }
    return source.read_row(ordinal).transform(
        [](PagedWriteRow&& row) { return PagedPrivateRow{row.id, std::move(row.values)}; });
}

/// Keep the sorted callback's admission and diagnostics shared by both unary leaf writers.
[[nodiscard]] Result<std::size_t> replacement_key_ordinal(const PagedTableWrite& source, std::size_t sorted) {
    auto ordinal = source.read_key_ordinal(sorted);
    if (ordinal && *ordinal >= source.row_count) {
        return paged::page_error(ErrorCode::corruption, "paged replacement key ordinal exceeds rows");
    }
    return ordinal;
}

/// The completed immutable record pass proves each coordinate by ordinal, including signed endpoints.
[[nodiscard]] Result<void> write_dense_replacement_leaves(CatalogWriter& writer,
                                                          paged::PrimaryIndexBinding binding,
                                                          const PagedTableWrite& source,
                                                          const PagedDenseTableConstruction& witness,
                                                          ReplacementIndexFences& level) {
    assert(source.private_rows && witness.rows == source.row_count && witness.primary == binding.key_column);
    constexpr auto capacity = paged::kMaxBigintPrimaryIndexLeafEntries;
    static_assert(capacity <= 4 * (paged::kMaxPrimaryKeyBytes / sizeof(ReplacementIndexEntry)));
    static_assert(kMaxRows <= std::numeric_limits<std::int64_t>::max());
    std::vector<paged::BigintPrimaryIndexEntry> entries;
    entries.reserve(std::min(source.row_count, capacity));
    const auto flush = [&]() -> Result<void> {
        auto page = writer.append([&](paged::PageRef ref) {
            return paged::encode_bigint_primary_index_leaf(ref, writer.identity, binding, entries);
        });
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        const auto first = entries.front();
        entries.clear();
        return level.append({first.key, first.row_id, {}, *page});
    };
    std::size_t previous = 0;
    for (std::size_t sorted = 0; sorted < source.row_count; ++sorted) {
        const auto ordinal = replacement_key_ordinal(source, sorted);
        if (!ordinal) {
            return std::unexpected(ordinal.error());
        }
        if (sorted != 0 && *ordinal <= previous) {
            return paged::page_error(ErrorCode::corruption, "paged replacement keys are not increasing");
        }
        // Ordinary packing reaches one more checked entry before emitting a full leaf.
        if (entries.size() == capacity) {
            if (auto written = flush(); !written) {
                return written;
            }
        }
        previous = *ordinal;
        // Every intermediate was observed in the checked unit-step record pass.
        entries.push_back(
            {witness.first_key + static_cast<std::int64_t>(*ordinal), witness.first_row_id + *ordinal});
    }
    return flush();
}

/// Build leaves in checked canonical order, then page the first fence of each group upward.
[[nodiscard]] Result<paged::PageRef>
write_replacement_index(CatalogWriter& writer, paged::PrimaryIndexBinding binding,
                        const PagedTableWrite& source, const ReplacementKeyOverflow& overflow,
                        const PagedTableBuffer* dense_source,
                        const std::optional<PagedDenseTableConstruction>& witness) {
    using Entry = ReplacementIndexEntry;
    std::optional<ReplacementIndexFences> level(std::in_place);
    std::optional<Value> previous;
    const auto next_key = [&](std::size_t sorted) -> Result<Entry> {
        const auto ordinal = replacement_key_ordinal(source, sorted);
        if (!ordinal) {
            return std::unexpected(ordinal.error());
        }
        auto row = read_replacement_row(source, dense_source, *ordinal);
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        if (row->id == 0 || row->id > source.row_id_high_water || row->width() != source.columns.size()) {
            return paged::page_error(ErrorCode::corruption, "paged replacement key row differs");
        }
        Value key;
        if (const auto* stream = std::get_if<paged::CheckedInlineBigintStream>(&row->cells)) {
            const auto value = stream->at(binding.key_column);
            if (!value) {
                return std::unexpected(value.error());
            }
            key = *value;
        } else {
            key = std::move(std::get<Row>(row->cells).values[binding.key_column]);
        }
        const auto size = paged::primary_key_size(binding.key_type, key);
        if (!size) {
            return std::unexpected(size.error());
        }
        if (previous) {
            const auto order = paged::compare_primary_keys(binding.key_type, *previous, key);
            if (!order) {
                return std::unexpected(order.error());
            }
            if (*order >= 0) {
                return paged::page_error(ErrorCode::corruption, "paged replacement keys are not increasing");
            }
        }
        previous = key;
        paged::PageRef ref;
        if (*size > paged::kMaxInlinePrimaryKeyBytes) {
            auto required = overflow.read(*ordinal, row->id);
            if (!required) {
                return std::unexpected(std::move(required.error()));
            }
            ref = *required;
        }
        return Entry{std::move(key), row->id, ref};
    };
    std::vector<paged::PrimaryIndexEntry> leaves;
    const auto leaf = [&](std::span<Entry> group) -> Result<void> {
        leaves.clear();
        for (const auto& item : group) {
            leaves.push_back({std::cref(item.key), item.row_id, item.overflow_owner()});
        }
        auto page = writer.append([&](paged::PageRef ref) {
            return paged::encode_primary_index_leaf(ref, writer.identity, binding, leaves);
        });
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        group.front().child = *page;
        return level->append(std::move(group.front()));
    };
    auto written_leaves =
        witness ? write_dense_replacement_leaves(writer, binding, source, *witness, *level)
                : pack_replacement_index(binding.key_type, source.row_count, false, next_key, leaf);
    if (!written_leaves) {
        return std::unexpected(std::move(written_leaves.error()));
    }
    previous.reset();
    std::vector<paged::PrimaryIndexChild> children;
    for (std::uint8_t height = 1; level->size() > 1; ++height) {
        if (height > paged::kMaxPrimaryIndexHeight) {
            return plan_limit();
        }
        ReplacementIndexFences upper;
        std::uint64_t offset = 0;
        const auto read = [&](std::size_t) { return level->read(offset); };
        const auto branch = [&](std::span<Entry> group) -> Result<void> {
            children.clear();
            for (const auto& item : group) {
                children.push_back({std::cref(item.key), item.child, item.overflow_owner()});
            }
            auto page = writer.append([&](paged::PageRef ref) {
                return paged::encode_primary_index_branch(ref, writer.identity, binding, height, children);
            });
            if (!page) {
                return std::unexpected(std::move(page.error()));
            }
            group.front().child = *page;
            return upper.append(std::move(group.front()));
        };
        if (auto written = pack_replacement_index(binding.key_type, level->size(), true, read, branch);
            !written) {
            return std::unexpected(std::move(written.error()));
        }
        level.emplace(std::move(upper));
    }
    return level->root();
}

/// Transpose one native group and feed its witnesses and tiles through the existing segment writer.
class ReplacementColumnGroup {
  public:
    ReplacementColumnGroup(const PagedTableWrite& source, std::size_t count)
        : source_(source),
          dense_source_(source.columns.size() <= paged::kMaxInlineBigintRowColumns &&
                                std::ranges::all_of(source.columns, ColumnSegment::stores_dense_bigints)
                            ? source.private_rows
                            : nullptr),
          count_(count), identities_(std::min(count, paged::column_segment_group_rows())),
          values_(identities_.size() * source.columns.size()), present_((values_.size() + 63) / 64) {}

    [[nodiscard]] Result<std::uint64_t> row_id(std::size_t ordinal) {
        if (auto loaded = load(ordinal); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return identities_[ordinal - first_];
    }

    [[nodiscard]] Result<void> column(std::size_t ordinal, std::size_t column, std::span<std::int64_t> output,
                                      std::span<std::uint64_t> validity) {
        if (auto loaded = load(ordinal); !loaded) {
            return loaded;
        }
        const auto first = column * group_ + ordinal - first_;
        std::ranges::copy(std::span{values_}.subspan(first, output.size()), output.begin());
        if (!validity.empty()) {
            for (std::size_t lane = 0; lane < output.size(); ++lane) {
                const auto bit = first + lane;
                validity[lane / 64] |= ((present_[bit / 64] >> (bit % 64)) & 1U) << (lane % 64);
            }
        }
        return {};
    }

  private:
    [[nodiscard]] Result<void> load(std::size_t ordinal) {
        assert(ordinal < count_);
        const auto limit = identities_.size();
        const auto first = ordinal / limit * limit;
        if (first == first_) {
            return {};
        }
        const auto count = std::min(limit, count_ - first);
        first_ = std::numeric_limits<std::size_t>::max();
        std::ranges::fill(present_, 0);
        for (std::size_t lane = 0; lane < count; ++lane) {
            auto row = read_replacement_row(source_, dense_source_, first + lane);
            if (!row) {
                return std::unexpected(std::move(row.error()));
            }
            if (row->id == 0 || row->id > source_.row_id_high_water ||
                row->width() != source_.columns.size()) {
                return paged::page_error(ErrorCode::corruption, "paged replacement segment row differs");
            }
            identities_[lane] = row->id;
            if (const auto* stream = std::get_if<paged::CheckedInlineBigintStream>(&row->cells)) {
                // The admitted group width and active count bound every strided destination.
                const auto extent = (source_.columns.size() - 1) * count + 1;
                if (auto copied = stream->copy_strided(std::span{values_}.subspan(lane, extent), count);
                    !copied) {
                    return copied;
                }
                continue;
            }
            const auto& ordinary = std::get<Row>(row->cells).values;
            for (std::size_t column = 0; column < source_.columns.size(); ++column) {
                const auto& cell = ordinary[column];
                const auto index = column * count + lane;
                const auto coordinate = paged::encode_segment_coordinate(source_.columns[column], cell);
                if (!coordinate) {
                    return paged::page_error(ErrorCode::corruption, "paged replacement segment cell differs");
                }
                if (*coordinate) {
                    values_[index] = **coordinate;
                    present_[index / 64] |= std::uint64_t{1} << (index % 64);
                } else {
                    values_[index] = 0;
                }
            }
        }
        first_ = first;
        group_ = count;
        return {};
    }

    const PagedTableWrite& source_;
    const PagedTableBuffer* const dense_source_;
    const std::size_t count_;
    std::vector<std::uint64_t> identities_;
    std::vector<std::int64_t> values_;
    std::vector<std::uint64_t> present_;
    std::size_t first_ = std::numeric_limits<std::size_t>::max();
    std::size_t group_ = 0;
};

[[nodiscard]] Result<paged::PageRef> write_replacement_segment(CatalogWriter& writer,
                                                               paged::SchemaOwner owner,
                                                               const PagedTableWrite& source,
                                                               std::size_t count) {
    if (count == 0) {
        return paged::PageRef{};
    }
    ReplacementColumnGroup group(source, count);
    const paged::ColumnSegmentBinding binding{owner.table_id, owner.schema_version, writer.generation};
    return paged::write_column_segment(
        writer.identity, binding, count, source.columns,
        [&](std::uint64_t ordinal) -> Result<paged::SegmentRowWitness> {
            return group.row_id(static_cast<std::size_t>(ordinal)).transform([&](std::uint64_t id) {
                return paged::SegmentRowWitness{id, binding.segment};
            });
        },
        [&](std::uint64_t ordinal, std::uint32_t column, std::span<std::int64_t> values,
            std::span<std::uint64_t> validity) {
            return group.column(static_cast<std::size_t>(ordinal), column, values, validity);
        },
        [&](const paged::SegmentPageEncoder& encoder) { return writer.append(encoder); });
}

struct TableReplacement {
    const PagedTableWrite* source;
    const PagedCatalogTableReference* previous;
    std::optional<std::size_t> primary;
    std::size_t segment_rows;
};

struct SparseTableReplacement {
    paged::Anchor target;
    PagedCatalogImages images;
    paged::PageRef directory{};
    std::optional<PagedPairTableConstruction> pair_construction{};
};

struct SparseBatchReplacement {
    paged::Anchor target;
    PagedCatalogImages images;
    std::vector<PagedDirectoryRankCandidate> ranked_directories;
};

[[nodiscard]] Result<std::optional<SparseTableReplacement>>
try_sparse_table_replacement(const paged::File& file, const paged::RootEpoch& latest,
                             const PagedCatalogMetadata& metadata, const TableReplacement& replacement);

[[nodiscard]] Result<std::optional<SparseBatchReplacement>>
try_sparse_update_batches(const paged::File& file, const paged::RootEpoch& latest,
                          const PagedCatalogMetadata& metadata,
                          std::span<const TableReplacement> replacements);

[[nodiscard]] Result<std::optional<SparseTableReplacement>>
try_sparse_net_batch(const paged::File& file, const paged::RootEpoch& latest,
                     const PagedCatalogMetadata& metadata, const TableReplacement& replacement);

/// Retain a checked row-backed placement or pack a complete replacement.
[[nodiscard]] Result<paged::CatalogNameEntry>
write_replacement_table(CatalogWriter& writer, const TableReplacement& replacement, std::uint64_t table_id,
                        std::optional<PagedDenseTableConstruction>* construction,
                        std::optional<PagedPairTableConstruction>* pair_construction) {
    const auto& source = *replacement.source;
    const auto* previous = replacement.previous;
    if (source.retained_placement) {
        assert(previous);
        auto descriptor = previous->table;
        descriptor.advance_layout_revision(writer.generation);
        descriptor.consolidated_rows = source.row_count;
        writer.remember_ranked_directory(table_id, descriptor.row_directory, false);
        return write_descriptor(writer, source.name, descriptor);
    }
    const paged::SchemaOwner owner{table_id, previous ? previous->table.schema_version : 1};
    auto schema = previous
                      ? Result<paged::PageRef>{previous->table.schema}
                      : write_schema(writer, owner, source.name, source.columns, source.primary_key_columns);
    if (!schema) {
        return std::unexpected(std::move(schema.error()));
    }
    RowDirectoryBuilder directory(writer, table_id);
    PackedRows rows(writer, owner,
                    [&](paged::PageRef page, std::span<const paged::RowRecordImage> records) -> Result<void> {
                        std::uint16_t slot = 1;
                        for (const auto& record : records) {
                            if (auto appended = directory.append(
                                    {record.row_id, record.version, paged::RowRecordLocation{page, slot++}});
                                !appended) {
                                return appended;
                            }
                        }
                        return {};
                    });
    const auto dense = source.columns.size() <= paged::kMaxInlineBigintRowColumns &&
                       std::ranges::all_of(source.columns, ColumnSegment::stores_dense_bigints);
    const auto* dense_source = dense ? source.private_rows : nullptr;
    std::optional<PagedDenseTableConstruction> witness;
    if (construction && dense_source && replacement.primary && source.primary_key_columns.empty() &&
        source.columns.size() <= kMaxPagedPrimaryPointColumns && source.row_count != 0 &&
        replacement.segment_rows == source.consolidated_rows &&
        (replacement.segment_rows == 0 || replacement.segment_rows == source.row_count)) {
        witness.emplace(PagedDenseTableConstruction{
            {}, source.row_count, source.columns.size(), *replacement.primary, 0, 0, 0});
    }
    const bool text_key = replacement.primary && source.columns[*replacement.primary].type == SqlType::text;
    std::array<std::int64_t, paged::kMaxInlineBigintRowColumns> values;
    std::vector<paged::RowValueOverflow> refs;
    ReplacementKeyOverflow overflow;
    std::uint64_t prior = 0;
    for (std::size_t ordinal = 0; ordinal < source.row_count; ++ordinal) {
        auto current = read_replacement_row(source, dense_source, ordinal);
        if (!current) {
            return std::unexpected(std::move(current.error()));
        }
        if (current->id <= prior || current->id > source.row_id_high_water ||
            current->width() != source.columns.size()) {
            return paged::page_error(ErrorCode::corruption, "paged replacement rows or identities differ");
        }
        if (witness) {
            std::optional<std::int64_t> key;
            if (const auto* stream = std::get_if<paged::CheckedInlineBigintStream>(&current->cells)) {
                if (auto value = stream->at(witness->primary)) {
                    key = *value;
                }
            } else if (const auto* value = std::get_if<std::int64_t>(
                           &std::get<Row>(current->cells).values[witness->primary])) {
                key = *value;
            }
            if (!key || (ordinal != 0 && (current->id - prior != 1 ||
                                          witness->last_key == std::numeric_limits<std::int64_t>::max() ||
                                          *key != witness->last_key + 1))) {
                witness.reset();
            } else {
                if (ordinal == 0) {
                    witness->first_row_id = current->id;
                    witness->first_key = *key;
                }
                witness->last_key = *key;
            }
        }
        prior = current->id;
        const auto stage = [&]() -> Result<void> {
            if (ordinal < replacement.segment_rows) {
                return directory.append(
                    {current->id, writer.generation, paged::SegmentRowLocation{writer.generation, ordinal}});
            }
            if (const auto* stream = std::get_if<paged::CheckedInlineBigintStream>(&current->cells)) {
                return rows.add_bigints(current->id, *stream);
            }
            auto& ordinary = std::get<Row>(current->cells).values;
            if (dense) {
                const auto cells = std::span{values}.first(source.columns.size());
                for (std::size_t i = 0; i < cells.size(); ++i) {
                    const auto* cell = std::get_if<std::int64_t>(&ordinary[i]);
                    if (!cell) {
                        return paged::page_error(ErrorCode::corruption, "paged replacement BIGINT differs");
                    }
                    cells[i] = *cell;
                }
                return rows.add_bigints(current->id, cells);
            }
            auto encoded = write_row_values(writer, owner, current->id, ordinary, source.columns, refs);
            if (!encoded) {
                return std::unexpected(std::move(encoded.error()));
            }
            if (text_key) {
                const auto& key = ordinary[*replacement.primary];
                if (const auto* text = std::get_if<std::string>(&key);
                    text && text->size() > paged::kMaxInlinePrimaryKeyBytes) {
                    auto ref =
                        std::ranges::find(refs, *replacement.primary, &paged::RowValueOverflow::column);
                    if (ref == refs.end() || ref->layout != paged::RowOverflowLayout::indexed) {
                        return paged::page_error(ErrorCode::corruption,
                                                 "paged replacement key overflow differs");
                    }
                    if (auto saved = overflow.record(ordinal, current->id, ref->ref); !saved) {
                        return saved;
                    }
                }
            }
            return rows.add(current->id, std::move(*encoded));
        };
        if (auto staged = stage(); !staged) {
            return std::unexpected(std::move(staged.error()));
        }
    }
    if (auto flushed = rows.flush(); !flushed) {
        return std::unexpected(std::move(flushed.error()));
    }
    auto root = directory.finish();
    if (!root) {
        return std::unexpected(std::move(root.error()));
    }
    auto segment = write_replacement_segment(writer, owner, source, replacement.segment_rows);
    if (!segment) {
        return std::unexpected(std::move(segment.error()));
    }
    paged::PageRef index;
    const auto pair_binding = paged::bigint_pair_index_binding(table_id, owner.schema_version, source.columns,
                                                               source.primary_key_columns);
    if (source.layout_revision &&
        (!replacement.primary || source.columns[*replacement.primary].type != SqlType::text)) {
        assert(previous);
        index = previous->table.primary_index;
    } else if (replacement.primary && source.row_count != 0) {
        const auto column = *replacement.primary;
        auto key_root = write_replacement_index(
            writer,
            {table_id, owner.schema_version, source.columns[column].type, static_cast<std::uint32_t>(column)},
            source, overflow, dense_source, witness);
        if (!key_root) {
            return std::unexpected(std::move(key_root.error()));
        }
        index = *key_root;
    } else if (pair_binding && source.row_count != 0) {
        auto key_root = write_pair_index(
            writer, *pair_binding, source.row_count,
            [&](std::size_t sorted) -> Result<paged::BigintPairIndexEntry> {
                auto ordinal = source.read_key_ordinal(sorted);
                if (!ordinal) {
                    return std::unexpected(std::move(ordinal.error()));
                }
                if (*ordinal >= source.row_count) {
                    return paged::page_error(ErrorCode::corruption,
                                             "paged replacement key ordinal exceeds rows");
                }
                auto row = read_replacement_row(source, dense_source, *ordinal);
                if (!row) {
                    return std::unexpected(std::move(row.error()));
                }
                if (row->id == 0 || row->id > source.row_id_high_water ||
                    row->width() != source.columns.size()) {
                    return paged::page_error(ErrorCode::corruption, "paged replacement key row differs");
                }
                auto key = [&]() -> Result<paged::BigintPairKey> {
                    if (const auto* stream = std::get_if<paged::CheckedInlineBigintStream>(&row->cells)) {
                        const auto first = stream->at(pair_binding->key_column);
                        if (!first) {
                            return std::unexpected(first.error());
                        }
                        const auto second = stream->at(*pair_binding->second_key_column);
                        if (!second) {
                            return std::unexpected(second.error());
                        }
                        return paged::BigintPairKey{*first, *second};
                    }
                    return read_pair_cells(std::get<Row>(row->cells).values, *pair_binding);
                }();
                if (!key) {
                    return std::unexpected(std::move(key.error()));
                }
                return paged::BigintPairIndexEntry{*key, row->id};
            });
        if (!key_root) {
            return std::unexpected(std::move(key_root.error()));
        }
        index = *key_root;
    }
    const paged::TableDescriptor descriptor{table_id,
                                            owner.schema_version,
                                            writer.generation,
                                            source.row_id_high_water,
                                            source.storage,
                                            *schema,
                                            *root,
                                            index,
                                            *segment,
                                            source.consolidated_rows,
                                            source.layout_revision ? previous->table.data_revision() : 0};
    auto entry = write_descriptor(writer, source.name, descriptor);
    if (entry && witness) {
        witness->table = descriptor;
        *construction = witness;
    }
    // Every indexed ordinal was read from the same immutable private source as the records.
    // Strict key order with exactly N distinct entries proves a complete permutation of its N rows.
    if (entry && pair_construction && pair_binding && source.private_rows && !source.layout_revision &&
        !descriptor.primary_index.is_null() && descriptor.segment_manifest.is_null()) {
        pair_construction->emplace(
            PagedPairTableConstruction{descriptor, source.row_count, source.columns.size(), dense});
    }
    return entry;
}

} // namespace

Result<PagedCatalogCommitPlan> plan_paged_table_replacements(const paged::File& file,
                                                             const paged::RootEpoch& latest,
                                                             std::span<const PagedTableWrite> writes,
                                                             const PagedReplacementInventory* inventory) try {
    const auto base = file.anchor();
    if (!base) {
        return std::unexpected(base.error());
    }
    if (*base != latest.anchor() || file.published_epoch_for_writer().get() != std::addressof(latest)) {
        return paged::page_error(ErrorCode::conflict, "paged replacement root is stale");
    }
    if (writes.empty() || writes.size() > kMaxTables) {
        return paged::page_error(ErrorCode::invalid_argument, "paged replacement table count differs");
    }
    const auto& roots = latest.roots();
    if (!roots.reusable.is_null() || !roots.retirement.is_null()) {
        return paged::page_error(ErrorCode::unsupported,
                                 "paged replacement needs the checked Reserve profile");
    }
    const auto limits = file.limits();
    constexpr auto overhead = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    if (base->generation == std::numeric_limits<std::uint64_t>::max() || limits.wal_bytes < overhead) {
        return plan_limit();
    }
    // The exact-owner checkpoint already paid the catalog scan. All per-write
    // schema, binding and row checks below remain in their original order.
    std::optional<PagedCatalogMetadata> decoded;
    const auto* metadata = inventory ? inventory->for_epoch(latest) : nullptr;
    if (!metadata) {
        auto scanned = read_paged_catalog_metadata(file, {.schema_bytes = kCatalogSchemaBytes});
        if (!scanned) {
            return std::unexpected(std::move(scanned.error()));
        }
        metadata = std::addressof(decoded.emplace(std::move(*scanned)));
    }
    const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
        return file.read_snapshot_page(latest, ref, kind, bytes);
    };
    std::vector<TableReplacement> replacements;
    replacements.reserve(writes.size());
    PagedCatalogCommitPlan::PlacementTables changed;
    std::size_t added = 0;
    std::size_t cells = 0;
    std::size_t minimum = 3;
    std::string_view prior;
    for (const auto& write : writes) {
        const auto* placement = write.retained_placement;
        const auto* sparse_witness = write.sparse_witness;
        const auto* layout_revision = write.layout_revision;
        if (write.name.empty() || prior >= write.name || write.columns.empty() ||
            write.columns.size() > kMaxColumns || write.row_count > kMaxRows ||
            write.row_count > (kMaxCells - cells) / write.columns.size() ||
            write.consolidated_rows > write.row_count || write.row_count > write.row_id_high_water ||
            (write.row_count != 0 && !write.read && !write.private_rows && !placement) ||
            (placement &&
             (write.read || write.read_key_ordinal || write.private_rows || write.point || sparse_witness)) ||
            (sparse_witness && (write.private_rows || !write.read)) ||
            (write.private_rows && (write.read || write.private_rows->size() != write.row_count ||
                                    write.private_rows->column_count() != write.columns.size() ||
                                    write.private_rows->last_row_id() > write.row_id_high_water)) ||
            (write.storage != StorageMode::column && write.storage != StorageMode::hybrid &&
             write.storage != StorageMode::row) ||
            (write.storage == StorageMode::row && write.consolidated_rows != 0)) {
            return paged::page_error(ErrorCode::invalid_argument, "paged replacement table shape differs");
        }
        prior = write.name;
        cells += write.row_count * write.columns.size();
        const auto key = std::ranges::find(write.columns, true, &Column::primary_key);
        const auto primary = key == write.columns.end()
                                 ? std::nullopt
                                 : std::optional{static_cast<std::size_t>(key - write.columns.begin())};
        const bool pair =
            paged::bigint_pair_index_binding(1, 1, write.columns, write.primary_key_columns).has_value();
        if ((pair && write.row_count != 0 && !write.read_key_ordinal && !placement) ||
            (!write.primary_key_columns.empty() &&
             !valid_composite_primary_key(write.columns, write.primary_key_columns)) ||
            (primary && (std::ranges::count(write.columns, true, &Column::primary_key) != 1 ||
                         (write.row_count != 0 && !write.read_key_ordinal && !placement)))) {
            return paged::page_error(ErrorCode::invalid_argument, "paged replacement key shape differs");
        }
        const auto found =
            std::ranges::lower_bound(metadata->tables, write.name, {}, &PagedCatalogTableReference::name);
        const auto* previous =
            found != metadata->tables.end() && found->name == write.name ? &*found : nullptr;
        if (previous) {
            const auto& table = previous->table;
            auto schema =
                paged::read_schema(table.schema, base->identity, {table.table_id, table.schema_version},
                                   kCatalogSchemaBytes, read);
            if (!schema) {
                return std::unexpected(std::move(schema.error()));
            }
            if (schema->table_name != write.name ||
                !std::ranges::equal(schema->columns, write.columns, same_replacement_column) ||
                !std::ranges::equal(schema->primary_key_columns, write.primary_key_columns) ||
                table.requested_layout != write.storage ||
                table.row_id_high_water > write.row_id_high_water) {
                return paged::page_error(ErrorCode::invalid_argument,
                                         "paged replacement predecessor differs");
            }
            if (table.table_id != 0 && table.table_id <= changed.size()) {
                changed[static_cast<std::size_t>(table.table_id - 1)] = true;
            }
        } else {
            ++added;
            ++minimum;
        }
        if (sparse_witness) {
            // The private visitor settles variable payload extents only for exact replacements.
            // An empty batch without a point uses ordinary reconstruction for a declined union.
            const auto payload_update = [&] {
                if (!previous || !primary || write.columns.size() != 2 || write.storage != StorageMode::row ||
                    (write.point && write.point->kind != PagedPointWrite::Kind::update) ||
                    !write.sparse_net_edits.empty() || !previous->table.segment_manifest.is_null() ||
                    write.consolidated_rows != 0 || previous->table.consolidated_rows != 0 ||
                    write.row_id_high_water != previous->table.row_id_high_water ||
                    write.row_count != sparse_witness->rows()) {
                    return false;
                }
                const auto& payload = write.columns[1 - *primary];
                return ColumnSegment::stores_dense_bigints(write.columns[*primary]) &&
                       payload.type == SqlType::text && !payload.nullable;
            };
            if (!previous || !primary || !file.owns_epoch_owner(sparse_witness->epoch()) ||
                sparse_witness->epoch()->anchor().generation > base->generation ||
                previous->table != sparse_witness->predecessor() ||
                sparse_witness->rows() > previous->table.row_id_high_water ||
                !write.primary_key_columns.empty() ||
                (!std::ranges::all_of(write.columns, ColumnSegment::stores_dense_bigints) &&
                 !payload_update())) {
                return paged::page_error(ErrorCode::invalid_argument,
                                         "paged sparse predecessor witness differs");
            }
            if (write.point) {
                const auto old_count = sparse_witness->rows();
                const auto kind = write.point->kind;
                const bool count_matches =
                    kind == PagedPointWrite::Kind::insert  ? write.row_count == old_count + 1
                    : kind == PagedPointWrite::Kind::erase ? old_count == write.row_count + 1
                                                           : write.row_count == old_count;
                if (!count_matches) {
                    return paged::page_error(ErrorCode::invalid_argument, "paged sparse row count differs");
                }
            }
            if (!write.sparse_updates.empty() &&
                (write.point || write.sparse_updates.size() > kMaxSparseUpdateBatch ||
                 write.row_count != sparse_witness->rows() ||
                 write.row_id_high_water != previous->table.row_id_high_water)) {
                return paged::page_error(ErrorCode::invalid_argument, "paged sparse update batch differs");
            }
            if (!write.sparse_net_edits.empty() && (write.point || !write.sparse_updates.empty() ||
                                                    write.sparse_net_edits.size() > kMaxSparseUpdateBatch)) {
                return paged::page_error(ErrorCode::invalid_argument, "paged sparse net batch differs");
            }
        } else if (!write.sparse_updates.empty() || !write.sparse_net_edits.empty()) {
            return paged::page_error(ErrorCode::invalid_argument, "paged sparse batch has no witness");
        }
        if (layout_revision && (!previous || !file.owns_epoch_owner(layout_revision->epoch()) ||
                                layout_revision->epoch()->anchor().generation > base->generation ||
                                previous->table != layout_revision->predecessor() ||
                                layout_revision->rows() != write.row_count ||
                                write.row_id_high_water != previous->table.row_id_high_water ||
                                write.consolidated_rows != write.row_count || write.point || sparse_witness ||
                                !write.sparse_updates.empty() || !write.sparse_net_edits.empty())) {
            return paged::page_error(ErrorCode::invalid_argument, "paged layout revision witness differs");
        }
        if (placement) {
            if (!layout_revision || !previous || !file.owns_epoch_owner(placement->epoch()) ||
                placement->epoch()->anchor().generation > base->generation ||
                previous->table != placement->predecessor() || placement->rows() != write.row_count ||
                write.row_id_high_water != previous->table.row_id_high_water ||
                write.consolidated_rows != write.row_count ||
                !retains_row_placement(previous->table, write.row_count, write.columns)) {
                return paged::page_error(ErrorCode::invalid_argument,
                                         "paged retained row placement witness differs");
            }
            auto required = core::checked_add(minimum, std::size_t{1});
            if (!required) {
                return std::unexpected(required.error());
            }
            minimum = *required;
            replacements.push_back({&write, previous, primary, 0});
            continue;
        }
        const auto segment = column_prefix_rows(write.consolidated_rows, write.columns);
        if (segment != 0) {
            const auto pages = paged::column_segment_page_count(segment, write.columns.size());
            if (!pages) {
                return std::unexpected(pages.error());
            }
            auto total = core::checked_add(minimum, static_cast<std::size_t>(*pages));
            if (!total) {
                return std::unexpected(total.error());
            }
            minimum = *total;
        }
        const auto directory = fixed_tree_pages(write.row_count, paged::kMaxRowDirectoryLeafEntries,
                                                paged::kMaxCountedRowDirectoryBranchEntries);
        constexpr auto slots =
            (paged::kPagePayloadBytes - paged::kRowPageHeaderBytes) / paged::kRowPageSlotBytes;
        const auto records = write.row_count == segment ? 0 : 1 + (write.row_count - segment - 1) / slots;
        const auto index_pages = pair && !layout_revision
                                     ? fixed_tree_pages(write.row_count, paged::kMaxBigintPairLeafEntries,
                                                        paged::kMaxBigintPairBranchEntries)
                                     : static_cast<std::size_t>(primary && write.row_count != 0);
        auto required = core::checked_add(minimum, 1 + directory + records + index_pages);
        if (!required) {
            return std::unexpected(required.error());
        }
        minimum = *required;
        replacements.push_back({&write, previous, primary, segment});
    }
    if (added > kMaxTables - metadata->tables.size()) {
        return plan_limit();
    }
    auto high_water = metadata->table_id_high_water;
    if (added != 0) {
        const auto ids = plan_table_ids({high_water, {}}, added);
        if (!ids) {
            return std::unexpected(ids.error());
        }
    }
    // Both sparse and full images preserve all unlisted references. Count against the whole
    // admitted set so that additions or out-of-window identities decline the transfer.
    const auto qualify = [&](PagedCatalogCommitPlan plan) noexcept {
        if (added == 0 && changed.count() == writes.size()) {
            plan.replacements_ = changed;
        }
        return plan;
    };
    if (replacements.size() == 1 && replacements.front().previous && writes.front().point) {
        const auto& point = *writes.front().point;
        auto sparse = try_sparse_table_replacement(file, latest, *metadata, replacements.front());
        if (!sparse) {
            // The general writer may use credits unavailable to the optional sparse TEXT tail.
            if (sparse.error().code != ErrorCode::limit || point.kind != PagedPointWrite::Kind::erase ||
                !std::holds_alternative<std::string>(point.key)) {
                return std::unexpected(std::move(sparse.error()));
            }
        } else if (*sparse) {
            PagedPairTableConstructions pair_constructions{};
            pair_constructions.front() = (**sparse).pair_construction;
            return qualify(PagedCatalogCommitPlan(
                file, *base, (**sparse).target, std::move((**sparse).images), {},
                {{replacements.front().previous->table_id, (**sparse).directory, false}},
                pair_constructions));
        }
    }
    if (std::ranges::all_of(replacements, [](const auto& replacement) {
            return replacement.previous && !replacement.source->sparse_updates.empty();
        })) {
        auto sparse = try_sparse_update_batches(file, latest, *metadata, replacements);
        if (!sparse) {
            if (sparse.error().code != ErrorCode::limit) {
                return std::unexpected(std::move(sparse.error()));
            }
        } else if (*sparse) {
            return qualify(PagedCatalogCommitPlan(file, *base, (**sparse).target,
                                                  std::move((**sparse).images), {},
                                                  std::move((**sparse).ranked_directories)));
        }
    }
    if (replacements.size() == 1 && replacements.front().previous &&
        !writes.front().sparse_net_edits.empty()) {
        auto sparse = try_sparse_net_batch(file, latest, *metadata, replacements.front());
        if (!sparse) {
            if (sparse.error().code != ErrorCode::limit && sparse.error().code != ErrorCode::unsupported) {
                return std::unexpected(std::move(sparse.error()));
            }
        } else if (*sparse) {
            return qualify(PagedCatalogCommitPlan(
                file, *base, (**sparse).target, std::move((**sparse).images), {},
                {{replacements.front().previous->table_id, (**sparse).directory, false}}));
        }
    }
    CatalogWriter writer(*base, roots, file.reusable_root_destination(), limits,
                         (limits.wal_bytes - overhead) / paged::kWalFrameBytes);
    if (auto admitted = writer.admit_minimum(minimum); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    writer.try_reserve(minimum);
    PagedDenseTableConstructions constructions{};
    std::size_t construction_count = 0;
    PagedPairTableConstructions pair_constructions{};
    std::size_t pair_count = 0;
    std::vector<paged::CatalogNameEntry> names;
    names.reserve(metadata->tables.size() + added);
    auto next = metadata->tables.begin();
    for (const auto& replacement : replacements) {
        const auto name = replacement.source->name;
        while (next != metadata->tables.end() && next->name < name) {
            names.push_back(retain_name(*next++));
        }
        const auto table_id = replacement.previous ? (next++)->table_id : ++high_water;
        auto* construction =
            construction_count < constructions.size() ? &constructions[construction_count] : nullptr;
        auto* pair_construction =
            pair_count < pair_constructions.size() ? &pair_constructions[pair_count] : nullptr;
        auto entry = write_replacement_table(writer, replacement, table_id, construction, pair_construction);
        if (!entry) {
            return std::unexpected(std::move(entry.error()));
        }
        if (construction && *construction) {
            ++construction_count;
        }
        if (pair_construction && *pair_construction) {
            ++pair_count;
        }
        names.push_back(std::move(*entry));
    }
    while (next != metadata->tables.end()) {
        names.push_back(retain_name(*next++));
    }
    auto target = finish_catalog(writer, names, high_water, roots);
    if (!target) {
        return std::unexpected(std::move(target.error()));
    }
    auto ranked_directories = writer.release_ranked_directories();
    return qualify(PagedCatalogCommitPlan(file, *base, *target, std::move(writer).release_images(),
                                          constructions, std::move(ranked_directories), pair_constructions));
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged table replacement publication");
}

Result<PagedCatalogCommitPlan> plan_catalog_paged_insert(const paged::File& file,
                                                         std::shared_ptr<const paged::RootEpoch> epoch,
                                                         std::string_view table, std::size_t existing_rows,
                                                         std::size_t added_rows,
                                                         const PagedInsertRowReader& read_row) try {
    if (!epoch || !read_row || added_rows == 0) {
        return paged::page_error(ErrorCode::invalid_argument, "paged INSERT input is incomplete");
    }
    const auto base = file.anchor();
    if (!base) {
        return std::unexpected(base.error());
    }
    if (*base != epoch->anchor()) {
        return paged::page_error(ErrorCode::conflict, "paged INSERT root no longer current");
    }
    auto cursor = PagedTableCursor::open(epoch, table, file, {.schema_bytes = kCatalogSchemaBytes});
    if (!cursor) {
        return std::unexpected(std::move(cursor.error()));
    }
    const auto& schema = cursor->schema();
    if (!schema.primary_key_columns.empty() || std::ranges::any_of(schema.columns, &Column::primary_key)) {
        return paged::page_error(ErrorCode::invalid_argument, "paged INSERT requires a keyless table");
    }
    const auto metadata = read_paged_catalog_metadata(file, {.schema_bytes = kCatalogSchemaBytes});
    if (!metadata) {
        return std::unexpected(metadata.error());
    }
    const auto target = std::ranges::find(metadata->tables, table, &PagedCatalogTableReference::name);
    if (target == metadata->tables.end() || !target->table.primary_index.is_null() ||
        schema.columns.empty()) {
        return paged::page_error(ErrorCode::corruption, "paged INSERT target binding differs");
    }
    auto descriptor = target->table;
    if (descriptor.consolidated_rows > existing_rows || existing_rows > descriptor.row_id_high_water ||
        (existing_rows != 0 && descriptor.row_directory.is_null())) {
        return paged::page_error(ErrorCode::corruption, "paged INSERT predecessor geometry differs");
    }
    if (existing_rows > kMaxRows || added_rows > kMaxRows - existing_rows ||
        existing_rows + added_rows > kMaxCells / schema.columns.size()) {
        return plan_limit();
    }
    auto identities = paged::plan_row_ids(descriptor.row_id_high_water, added_rows);
    if (!identities) {
        return std::unexpected(std::move(identities.error()));
    }
    const auto limits = file.limits();
    constexpr auto framing_bytes = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    if (base->generation == std::numeric_limits<std::uint64_t>::max() || limits.wal_bytes < framing_bytes) {
        return plan_limit();
    }
    const auto& roots = epoch->roots();
    CatalogWriter writer(*base, roots, file.reusable_root_destination(), limits,
                         (limits.wal_bytes - framing_bytes) / paged::kWalFrameBytes);
    const auto inline_extent = std::ranges::all_of(schema.columns, ColumnSegment::stores_dense_bigints)
                                   ? paged::inline_bigint_row_extent(schema.columns.size())
                                   : 0;
    const auto minimum_extent =
        inline_extent == 0 ? 0 : paged::minimum_inline_bigint_row_extent(schema.columns.size());
    const auto slot_bytes = paged::kRelativeRowPageSlotBytes + std::max(minimum_extent, std::size_t{1});
    const auto slots = std::min(paged::kMaxRowPageSlots,
                                (paged::kPagePayloadBytes - paged::kRelativeRowPageHeaderBytes) / slot_bytes);
    const auto directory_frames =
        added_rows == 1 && roots.credit_count == 0
            ? std::size_t{1}
            : fixed_tree_pages(existing_rows + added_rows, paged::kMaxRowDirectoryLeafEntries,
                               paged::kMaxCountedRowDirectoryBranchEntries);
    // At least the descriptor, name leaf, identity and root images follow the row and directory pages.
    if (auto admitted = writer.admit_minimum(5 + (added_rows - 1) / slots + directory_frames); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    auto directory = write_insert_directory(writer, file, epoch, descriptor, schema.columns, existing_rows,
                                            added_rows, inline_extent, read_row);
    if (!directory) {
        return std::unexpected(std::move(directory.error()));
    }
    descriptor.row_directory = *directory;
    descriptor.row_id_high_water = identities->last;
    descriptor.advance_logical_revision(writer.generation);
    auto successor = finish_table_mutation(writer, *metadata, *target, descriptor, roots);
    if (!successor) {
        return std::unexpected(std::move(successor.error()));
    }
    PagedCatalogCommitPlan plan(file, *base, *successor, std::move(writer).release_images());
    plan.direct_mutation_ = PagedCatalogCommitPlan::DirectMutation{descriptor.table_id, existing_rows, 0, 0};
    return plan;
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged INSERT publication");
}

Result<std::optional<PagedCatalogCommitPlan>>
plan_catalog_paged_update(const paged::File& file, std::shared_ptr<const paged::RootEpoch> epoch,
                          const sql::Update& statement, std::span<const Value> parameters,
                          std::uint64_t& affected) try {
    if (!epoch) {
        return paged::page_error(ErrorCode::invalid_argument, "paged UPDATE requires a retained root");
    }
    auto base = file.anchor();
    if (!base) {
        return std::unexpected(std::move(base.error()));
    }
    if (*base != epoch->anchor()) {
        return std::nullopt;
    }
    if (auto admitted = validate_select_parameters(parameters); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    constexpr auto request_limit = std::uint64_t{1} << 22;
    auto cursor = PagedTableCursor::open(epoch, statement.table, file,
                                         {.max_page_reads = request_limit, .max_row_visits = request_limit});
    if (!cursor) {
        return std::unexpected(std::move(cursor.error()));
    }
    const auto& schema = cursor->schema();
    const auto width = schema.columns.size();
    if (width == 0 || width > paged::kMaxInlineBigintRowColumns || !schema.primary_key_columns.empty() ||
        !std::ranges::all_of(schema.columns, ColumnSegment::stores_dense_bigints)) {
        return std::nullopt;
    }
    const auto key = std::ranges::find(schema.columns, true, &Column::primary_key);
    const auto key_column = key == schema.columns.end()
                                ? std::nullopt
                                : std::optional{static_cast<std::size_t>(key - schema.columns.begin())};
    auto metadata = read_paged_catalog_metadata(file, {.schema_bytes = kCatalogSchemaBytes});
    if (!metadata) {
        return std::unexpected(std::move(metadata.error()));
    }
    const auto table =
        std::ranges::find(metadata->tables, statement.table, &PagedCatalogTableReference::name);
    if (table == metadata->tables.end()) {
        return paged::page_error(ErrorCode::corruption, "paged UPDATE table differs from its bound catalog");
    }
    auto descriptor = table->table;
    auto prepared = prepare_paged_update(*cursor, statement, parameters, key_column);
    if (!prepared) {
        return std::unexpected(std::move(prepared.error()));
    }
    if (!*prepared) {
        return std::nullopt;
    }
    auto& selection = **prepared;
    const auto& roots = epoch->roots();
    const auto limits = file.limits();
    constexpr auto framing_bytes = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    if (base->generation == std::numeric_limits<std::uint64_t>::max() || limits.wal_bytes < framing_bytes) {
        return plan_limit();
    }
    CatalogWriter writer(*base, roots, file.reusable_root_destination(), limits,
                         (limits.wal_bytes - framing_bytes) / paged::kWalFrameBytes);
    auto minimum = std::size_t{4};
    if (selection.rewritten != 0) {
        const auto minimum_extent = paged::minimum_inline_bigint_row_extent(width);
        const auto row_bytes = paged::kRelativeRowPageSlotBytes + minimum_extent;
        const auto slots =
            std::min(paged::kMaxRowPageSlots,
                     (paged::kPagePayloadBytes - paged::kRelativeRowPageHeaderBytes) / row_bytes);
        minimum += 1 + (selection.rewritten - 1) / slots +
                   fixed_tree_pages(selection.visited, paged::kMaxRowDirectoryLeafEntries,
                                    paged::kMaxCountedRowDirectoryBranchEntries);
    }
    if (auto admitted = writer.admit_minimum(minimum); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    if (selection.rewritten != 0) {
        auto directory = write_updated_directory(writer, file, epoch, descriptor, selection, width,
                                                 key_column, request_limit);
        if (!directory) {
            return std::unexpected(std::move(directory.error()));
        }
        descriptor.row_directory = *directory;
    }
    descriptor.advance_logical_revision(writer.generation);
    descriptor.consolidated_rows = 0;
    descriptor.segment_manifest = {};
    auto target = finish_table_mutation(writer, *metadata, *table, descriptor, roots);
    if (!target) {
        return std::unexpected(std::move(target.error()));
    }
    affected = selection.affected;
    PagedCatalogCommitPlan plan(file, *base, *target, std::move(writer).release_images());
    plan.direct_mutation_ =
        PagedCatalogCommitPlan::DirectMutation{descriptor.table_id, selection.visited, 0, width};
    return plan;
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged UPDATE publication");
}

namespace {

/// Bound the private tail before deriving addresses or reserving after-images.
[[nodiscard]] Result<std::span<const paged::PageRef>>
reserve_sparse_tail(std::span<paged::PageRef> destinations, const paged::Anchor& base, paged::Limits limits,
                    std::size_t minimum, bool reuse_root) {
    constexpr auto framing_bytes = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    if (base.generation == std::numeric_limits<std::uint64_t>::max() ||
        limits.main_bytes < paged::kDataOffset || limits.wal_bytes < framing_bytes) {
        return plan_limit();
    }
    const auto last_page = (limits.main_bytes - paged::kDataOffset) / paged::kPageBytes;
    if (last_page < base.high_water) {
        return plan_limit();
    }
    const auto frame_limit = (limits.wal_bytes - framing_bytes) / paged::kWalFrameBytes;
    const auto reused = static_cast<std::size_t>(reuse_root);
    if (frame_limit < reused) {
        return plan_limit();
    }
    const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(
        {destinations.size() - reused, frame_limit - reused, last_page - base.high_water}));
    if (count < minimum - reused) {
        return plan_limit();
    }
    const auto result = destinations.first(count);
    for (std::size_t index = 0; index < result.size(); ++index) {
        result[index] = {base.high_water + index + 1, base.generation + 1};
    }
    return result;
}

/// Append the identity and root images after the checked private table changes.
[[nodiscard]] Result<paged::Anchor> finish_sparse_catalog(const paged::Anchor& base, paged::RootSet roots,
                                                          const PagedCatalogIdentityRoot& catalog,
                                                          std::span<const paged::PageRef> destinations,
                                                          std::vector<paged::PageImage>& images,
                                                          std::optional<paged::PageRef> reusable_root,
                                                          std::uint64_t deferred_frame_limit) {
    // The full reserved path can overestimate the actual sparse write. At this
    // exact count an unused checked home coordinate can preserve fresh deferred
    // prefix compatibility without changing the WAL frame count or early admission.
    if (reusable_root && roots.credit_count == 0 && roots.reusable.is_null() && roots.retirement.is_null() &&
        destinations.size() >= 2 && deferred_frame_limit >= 2 && images.size() <= deferred_frame_limit - 2) {
        reusable_root.reset();
    }
    if (destinations.size() < (reusable_root ? 1U : 2U)) {
        return plan_limit();
    }
    auto identity = encode_catalog_identity_root(destinations.front(), base.identity, catalog);
    if (!identity) {
        return std::unexpected(std::move(identity.error()));
    }
    const auto final = reusable_root ? destinations.front() : destinations[1];
    const paged::Anchor target{final.birth, final.id, base.identity, reusable_root.value_or(final),
                               paged::AnchorMode::alternating};
    roots.generation = target.generation;
    roots.high_water = target.high_water;
    roots.catalog = destinations.front();
    roots.previous_root = base.root;
    roots.previous_high_water = base.high_water;
    roots.previous_mode = base.mode;
    if (reusable_root && roots.credit_count != 0 && roots.credits.front() == reusable_root->id) {
        consume_credit_prefix(roots, 1);
    }
    auto root = paged::encode_root_set(target, roots);
    if (!root) {
        return std::unexpected(std::move(root.error()));
    }
    images.push_back(std::move(*identity));
    if (reusable_root) {
        images.insert(images.begin(), std::move(*root));
    } else {
        images.push_back(std::move(*root));
    }
    return target;
}

/// Inline records carry no page references and can be compared byte for byte.
[[nodiscard]] Result<std::optional<std::vector<std::byte>>>
encode_inline_point_values(std::span<const Value> row, std::span<const Column> columns) {
    if (std::ranges::any_of(row, [](const Value& value) {
            const auto* text = std::get_if<std::string>(&value);
            return text && text->size() > paged::kInlineTextBytes;
        })) {
        return std::nullopt;
    }
    const auto bytes = paged::measure_row_value_stream(row, columns, paged::kMaxRowValueStreamBytes);
    if (!bytes) {
        return std::unexpected(bytes.error());
    }
    if (*bytes > paged::kMaxInlineRowValueStreamBytes) {
        return std::nullopt;
    }
    auto encoded = paged::encode_row_values(row, columns, {1, 1}, {}, {}, *bytes);
    if (!encoded) {
        return std::unexpected(std::move(encoded.error()));
    }
    return std::move(encoded->record);
}

[[nodiscard]] Result<std::optional<std::vector<std::byte>>> encode_inline_point_row(const Table& table,
                                                                                    std::size_t ordinal) {
    const auto encode_integers = [](std::span<const std::int64_t> cells) {
        return paged::encode_inline_bigint_row(cells).transform(
            [](auto&& bytes) { return std::optional{std::move(bytes)}; });
    };
    if (table.base) {
        std::array<std::int64_t, kMaxPagedPrimaryPointColumns> integers;
        const auto cells = std::span(integers).first(table.columns.size());
        for (std::size_t column = 0; column < cells.size(); ++column) {
            cells[column] = table.base->bigint_cell_at(ordinal, column);
        }
        return encode_integers(cells);
    }
    if (table.delta.stores_bigints()) {
        return encode_integers(table.delta.bigints_at(ordinal));
    }
    return encode_inline_point_values(table.delta[ordinal], table.columns);
}

constexpr auto kSparseCatalogImages = static_cast<std::size_t>(paged::kMaxCatalogNameHeight) + 2;
constexpr auto kSparseAppendImages =
    1 + paged::kMaxRowDirectoryAppendImages + paged::kMaxPrimaryIndexInsertImages + kSparseCatalogImages + 2;

[[nodiscard]] Result<SparseTableReplacement> finish_point_replacement(
    const paged::Anchor& base, const paged::RootSet& roots, const PagedPrimaryReadWitness& existing,
    const paged::CatalogRowRevisionPlan& catalog, std::span<const paged::PageRef> available,
    std::vector<paged::PageImage> images, std::optional<paged::PageRef> reusable_root,
    paged::PageRef directory, std::uint64_t deferred_frame_limit) {
    auto identity = existing.catalog;
    identity.names = catalog.catalog;
    auto target =
        finish_sparse_catalog(base, roots, identity, available, images, reusable_root, deferred_frame_limit);
    if (!target) {
        return std::unexpected(std::move(target.error()));
    }
    return SparseTableReplacement{*target, std::move(images), directory};
}

/// Keep the predecessor primary index and segment, copying only the checked locator and name paths.
[[nodiscard]] Result<SparseTableReplacement>
stage_checked_point_update(const paged::File& file, const paged::Anchor& base, const paged::RootSet& roots,
                           std::string_view table, const PagedPrimaryReadWitness& existing,
                           std::span<const std::byte> replacement, const PagedCatalogPageReader& reader) {
    constexpr auto maximum = paged::kMaxRowDirectoryEraseImages + 1 + kSparseCatalogImages + 2;
    const auto directory_frames = static_cast<std::size_t>(existing.directory_pages) + 1;
    const auto catalog_frames = static_cast<std::size_t>(existing.name_pages) + 1;
    std::array<paged::PageRef, maximum> destinations;
    const auto reusable_root = select_root_destination(
        file, base, roots, directory_frames + catalog_frames + 2, directory_frames + catalog_frames + 2);
    const auto tail = reserve_sparse_tail(destinations, base, file.limits(),
                                          directory_frames + catalog_frames + 2, reusable_root.has_value());
    if (!tail) {
        return std::unexpected(tail.error());
    }
    auto directory =
        paged::plan_row_update(base, existing.table.row_directory, existing.table.table_id,
                               existing.table.schema_version, existing.row_id, existing.row_version,
                               replacement, tail->first(directory_frames), reader, existing.segment);
    if (!directory) {
        return std::unexpected(std::move(directory.error()));
    }
    auto catalog = paged::plan_catalog_row_revision(base, existing.catalog.names, table, existing.name,
                                                    directory->directory_root,
                                                    tail->subspan(directory_frames, catalog_frames), reader);
    if (!catalog) {
        return std::unexpected(std::move(catalog.error()));
    }
    auto images = std::move(directory->images);
    images.reserve(directory_frames + catalog_frames + 2);
    std::ranges::move(catalog->images, std::back_inserter(images));
    return finish_point_replacement(
        base, roots, existing, *catalog, tail->subspan(directory_frames + catalog_frames), std::move(images),
        reusable_root, directory->directory_root, file.limits().deferred_frame_limit());
}

enum class SparseSplit { packed, balanced };

/// Pack one bounded merged node, avoiding an orphan single-child branch at a split.
template <typename Child, typename Item, typename Key, typename Encode>
    requires std::invocable<Key&, const Item&> &&
             std::invocable<Encode&, paged::PageRef, std::span<const Item>>
[[nodiscard]] Result<std::vector<Child>>
write_sparse_groups(CatalogWriter& writer, std::span<const Item> entries, std::size_t capacity,
                    std::size_t minimum, SparseSplit split, Key&& key, Encode&& encode,
                    bool counted = false) {
    std::vector<Child> result;
    result.reserve(entries.empty() ? 0 : 1 + (entries.size() - 1) / capacity);
    while (!entries.empty()) {
        auto count = std::min(capacity, entries.size());
        if (split == SparseSplit::balanced && entries.size() > capacity) {
            const auto groups = 1 + (entries.size() - 1) / capacity;
            count = 1 + (entries.size() - 1) / groups;
        }
        if (minimum == 2 && entries.size() - count == 1) {
            --count;
        }
        if (count < minimum) {
            return paged::page_error(ErrorCode::unsupported, "paged sparse branch requires a sibling");
        }
        auto page = writer.append([&](paged::PageRef ref) { return encode(ref, entries.first(count)); });
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        if constexpr (std::same_as<Child, paged::RowDirectoryChild>) {
            const auto group = entries.first(count);
            const auto live = [&]() -> std::optional<std::uint64_t> {
                if constexpr (std::same_as<Item, paged::RowDirectoryEntry>) {
                    return paged::row_directory_live_rows(group);
                } else {
                    return counted ? paged::row_directory_child_total(group) : std::nullopt;
                }
            }();
            result.push_back({std::invoke(key, entries.front()), *page, live});
        } else {
            result.push_back({std::invoke(key, entries.front()), *page});
        }
        entries = entries.subspan(count);
    }
    return result;
}

struct SparseDirectoryEdit {
    paged::RowDirectoryEntry replacement;
    /// Zero denotes a newly allocated identity; otherwise the predecessor is required.
    std::uint64_t previous_version;
    std::optional<paged::SegmentRowLocation> previous_segment;
    bool writes_record = true;
    /// Pure placement replaces an exact live record locator with the same-version segment ordinal.
    std::optional<paged::RowRecordLocation> previous_record{};
};

/// Copy the union of touched directory paths once, preserving all other edges and stable identities.
class SparseDirectoryRewrite {
    using Child = paged::RowDirectoryChild;
    using Children = std::vector<Child>;

  public:
    SparseDirectoryRewrite(CatalogWriter& writer, const paged::Anchor& base,
                           const paged::TableDescriptor& table, const PagedCatalogPageReader& reader) noexcept
        : writer_(writer), base_(base), table_(table), reader_(reader) {}

    [[nodiscard]] Result<paged::PageRef> run(std::span<const SparseDirectoryEdit> edits) {
        if (edits.empty() || !std::ranges::all_of(edits, [](const auto& edit) {
                if (edit.previous_record) {
                    return !edit.writes_record && !edit.previous_segment && edit.previous_version != 0 &&
                           edit.replacement.version == edit.previous_version &&
                           std::holds_alternative<paged::SegmentRowLocation>(edit.replacement.location);
                }
                return edit.writes_record
                           ? std::holds_alternative<paged::RowRecordLocation>(edit.replacement.location)
                           : std::holds_alternative<paged::RowTombstone>(edit.replacement.location);
            })) {
            return paged::page_error(ErrorCode::corruption, "paged sparse directory replacement differs");
        }
        auto level = table_.row_directory.is_null() ? leaf(nullptr, edits)
                                                    : rewrite(table_.row_directory, edits, std::nullopt,
                                                              std::nullopt, std::nullopt, std::nullopt, 0);
        if (!level) {
            return std::unexpected(std::move(level.error()));
        }
        std::ranges::sort(retained_children_);
        if (std::ranges::adjacent_find(retained_children_) != retained_children_.end() ||
            std::ranges::any_of(retained_children_, [&](auto id) { return displaced_.contains(id); }) ||
            std::ranges::any_of(retained_records_, [&](auto id) { return displaced_.contains(id); })) {
            return paged::page_error(ErrorCode::corruption,
                                     "paged sparse directory paths alias retained content");
        }
        if (level->empty()) {
            return paged::page_error(ErrorCode::corruption, "paged sparse directory has no identities");
        }
        if (level->size() == 1) {
            return level->front().page;
        }
        const auto counted = paged::row_directory_child_total(*level).has_value();
        const auto capacity =
            counted ? paged::kMaxCountedRowDirectoryBranchEntries : paged::kMaxRowDirectoryBranchEntries;
        if (root_height_ == paged::kMaxRowDirectoryHeight || level->size() > capacity) {
            return plan_limit();
        }
        return writer_.append([&](paged::PageRef ref) {
            return paged::encode_row_directory_branch(ref, base_.identity, table_.table_id,
                                                      static_cast<std::uint8_t>(root_height_ + 1), *level,
                                                      counted);
        });
    }

  private:
    [[nodiscard]] Result<Children> rewrite(paged::PageRef ref, std::span<const SparseDirectoryEdit> edits,
                                           std::optional<std::uint8_t> height,
                                           std::optional<std::uint64_t> lower,
                                           std::optional<std::uint64_t> upper,
                                           std::optional<std::uint64_t> expected_count, std::size_t depth) {
        if (depth > paged::kMaxRowDirectoryHeight || edits.empty() || !paged::valid_content_ref(base_, ref) ||
            !displaced_.insert(ref.id).second) {
            return paged::page_error(ErrorCode::corruption, "paged sparse directory path escapes its base");
        }
        auto page = std::make_unique_for_overwrite<paged::PageImage>();
        if (auto loaded = reader_(ref, paged::PageKind::row_directory, *page); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        auto node = paged::RowDirectoryView::open(*page, ref, base_.identity, table_.table_id);
        if (!node) {
            return std::unexpected(std::move(node.error()));
        }
        if ((height && *height != node->height()) || (lower && *lower != node->minimum()) ||
            edits.front().replacement.row_id < node->minimum() ||
            (upper && (node->maximum_fence() >= *upper || edits.back().replacement.row_id >= *upper))) {
            return paged::page_error(ErrorCode::corruption, "paged sparse directory fence differs");
        }
        if (expected_count && node->live_rows() != expected_count) {
            return paged::page_error(ErrorCode::corruption, "paged sparse directory child count differs");
        }
        if (depth == 0) {
            root_height_ = node->height();
        }
        if (node->height() == 0) {
            return leaf(&*node, edits);
        }
        return branch(*node, edits, upper, depth);
    }

    [[nodiscard]] Result<Children> leaf(const paged::RowDirectoryView* node,
                                        std::span<const SparseDirectoryEdit> edits) {
        std::vector<paged::RowDirectoryEntry> entries;
        const auto count = node ? node->size() : 0;
        entries.reserve(count + edits.size());
        for (std::size_t index = 0; index < count; ++index) {
            auto entry = *node->entry(index);
            const auto* record = std::get_if<paged::RowRecordLocation>(&entry.location);
            if (record) {
                if (!paged::valid_content_ref(base_, record->page)) {
                    return paged::page_error(ErrorCode::corruption,
                                             "paged sparse row record escapes its base");
                }
                retained_records_.push_back(record->page.id);
            }
            if (!edits.empty() && edits.front().replacement.row_id < entry.row_id) {
                return paged::page_error(ErrorCode::corruption,
                                         "paged sparse directory omits its edited row");
            }
            if (!edits.empty() && edits.front().replacement.row_id == entry.row_id) {
                const auto& edit = edits.front();
                const auto* segment = std::get_if<paged::SegmentRowLocation>(&entry.location);
                if (entry.version != edit.previous_version ||
                    (edit.previous_segment ? !segment || *segment != *edit.previous_segment : !record) ||
                    (edit.previous_record && (!record || *record != *edit.previous_record))) {
                    return paged::page_error(ErrorCode::corruption, "paged sparse row incarnation differs");
                }
                entry = edit.replacement;
                edits = edits.subspan(1);
            }
            entries.push_back(entry);
        }
        // New identities are allocated only beyond the complete predecessor high water.
        auto last = table_.row_id_high_water;
        for (const auto& edit : edits) {
            if (edit.previous_version != 0 || edit.previous_segment || edit.replacement.row_id <= last ||
                !std::holds_alternative<paged::RowRecordLocation>(edit.replacement.location)) {
                return paged::page_error(ErrorCode::corruption,
                                         "paged sparse directory omits its edited row");
            }
            last = edit.replacement.row_id;
            entries.push_back(edit.replacement);
        }
        return write_sparse_groups<Child>(
            writer_, std::span<const paged::RowDirectoryEntry>{entries}, paged::kMaxRowDirectoryLeafEntries,
            1, SparseSplit::packed, &paged::RowDirectoryEntry::row_id, [&](paged::PageRef ref, auto group) {
                return paged::encode_row_directory_leaf(ref, base_.identity, table_.table_id, group);
            });
    }

    [[nodiscard]] Result<Children> branch(const paged::RowDirectoryView& node,
                                          std::span<const SparseDirectoryEdit> edits,
                                          std::optional<std::uint64_t> upper, std::size_t depth) {
        Children children;
        children.reserve(node.size() + edits.size());
        for (std::size_t index = 0; index < node.size(); ++index) {
            auto child = *node.child(index);
            if (!paged::valid_content_ref(base_, child.page)) {
                return paged::page_error(ErrorCode::corruption,
                                         "paged sparse directory child escapes its base");
            }
            const auto next = node.child(index + 1);
            const auto end = next ? std::optional{next->minimum} : upper;
            const auto boundary = end ? std::ranges::lower_bound(edits, *end, {},
                                                                 [](const SparseDirectoryEdit& edit) {
                                                                     return edit.replacement.row_id;
                                                                 })
                                      : edits.end();
            const auto selected = edits.first(static_cast<std::size_t>(boundary - edits.begin()));
            if (selected.empty()) {
                retained_children_.push_back(child.page.id);
                children.push_back(child);
            } else {
                auto revised = rewrite(child.page, selected, static_cast<std::uint8_t>(node.height() - 1),
                                       child.minimum, end, child.live_rows, depth + 1);
                if (!revised) {
                    return std::unexpected(std::move(revised.error()));
                }
                if (revised->empty() || revised->front().minimum != child.minimum) {
                    return paged::page_error(ErrorCode::corruption,
                                             "paged sparse directory changed its fence");
                }
                children.insert(children.end(), revised->begin(), revised->end());
            }
            edits = edits.subspan(selected.size());
        }
        if (!edits.empty()) {
            return paged::page_error(ErrorCode::corruption, "paged sparse directory omits its edited child");
        }
        return write_sparse_groups<Child>(
            writer_, std::span<const Child>{children}, node.branch_capacity(), 2, SparseSplit::packed,
            &Child::minimum,
            [&](paged::PageRef ref, auto group) {
                return paged::encode_row_directory_branch(ref, base_.identity, table_.table_id, node.height(),
                                                          group, node.counted_branch());
            },
            node.counted_branch());
    }

    CatalogWriter& writer_;
    const paged::Anchor& base_;
    const paged::TableDescriptor& table_;
    const PagedCatalogPageReader& reader_;
    std::set<std::uint64_t> displaced_;
    std::vector<std::uint64_t> retained_children_;
    std::vector<std::uint64_t> retained_records_;
    std::uint8_t root_height_{};
};

[[nodiscard]] Result<paged::CatalogNameEntry>
write_incremental_consolidation(CatalogWriter& writer, const ConsolidationTable& source,
                                const paged::File& file, const paged::RootEpoch& epoch,
                                concurrency::ParallelExecutor* workers) {
    const auto& plan = *source.incremental;
    const PagedCatalogPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                              std::span<std::byte> bytes) {
        return file.read_snapshot_page(epoch, ref, kind, bytes);
    };
    auto segment = paged::ColumnSegmentReader::open(epoch.anchor(), source.base, source.columns, reader);
    if (!segment) {
        return std::unexpected(segment.error());
    }
    if (segment->segment_id() != plan.segment || plan.groups.empty() || plan.overlays.empty() ||
        plan.checksums.size() != plan.groups.size()) {
        return paged::page_error(ErrorCode::corruption, "paged consolidation incremental plan differs");
    }
    const auto pages = segment->group_rewrite_page_count(source.rows, plan.groups);
    if (!pages) {
        return std::unexpected(pages.error());
    }
    if (auto extent = writer.next(static_cast<std::size_t>(*pages - 1)); !extent) {
        return std::unexpected(extent.error());
    }
    IncrementalSource input(source);
    const paged::BigintSegmentGroupSource group = [&](std::uint64_t ordinal, std::span<std::int64_t> cells) {
        return input.read_group(ordinal, cells);
    };
    const auto parallel = workers && source.dense_bigints
                              ? std::optional{paged::BigintSegmentWorkers{*workers, group}}
                              : std::nullopt;
    auto manifest = segment->rewrite_groups(
        source.rows, plan.groups, [&](std::uint64_t ordinal) { return input.witness(ordinal); },
        [&](std::uint64_t ordinal, std::uint32_t column, std::span<std::int64_t> cells,
            std::span<std::uint64_t> validity) { return input.read_cells(ordinal, column, cells, validity); },
        [&](const paged::SegmentPageEncoder& encoder) { return writer.append(encoder); },
        parallel ? &*parallel : nullptr);
    if (!manifest) {
        return std::unexpected(manifest.error());
    }
    std::vector<SparseDirectoryEdit> edits;
    edits.reserve(plan.overlays.size());
    for (const auto& old : plan.overlays) {
        const auto* record = std::get_if<paged::RowRecordLocation>(&old.location);
        if (!record || old.row_id == 0 || old.row_id > source.rows) {
            return paged::page_error(ErrorCode::corruption, "paged consolidation overlay coordinate differs");
        }
        edits.push_back({{old.row_id, old.version, paged::SegmentRowLocation{plan.segment, old.row_id - 1}},
                         old.version,
                         std::nullopt,
                         false,
                         *record});
    }
    auto directory = SparseDirectoryRewrite(writer, epoch.anchor(), source.base, reader).run(edits);
    if (!directory) {
        return std::unexpected(directory.error());
    }
    auto descriptor = source.base;
    descriptor.advance_layout_revision(writer.generation);
    descriptor.segment_manifest = *manifest;
    descriptor.row_directory = *directory;
    descriptor.consolidated_rows = source.rows;
    return write_descriptor(writer, source.name, descriptor);
}

/// The index has only the mappings changed by the checked original/current rows.
template <paged::fixed_primary::FixedIndexKey Key> struct SparsePrimaryEdit {
    Key key;
    std::optional<std::uint64_t> original;
    std::optional<std::uint64_t> successor;
};

/// Merge the same checked net keys through the primary tree, copying only the union of paths.
template <paged::fixed_primary::FixedIndexKey Key> class SparsePrimaryRewrite {
    using Child = paged::fixed_primary::IndexChild<Key>;
    using Children = std::vector<Child>;
    using Entry = paged::fixed_primary::LeafRow<Key>;
    using Edit = SparsePrimaryEdit<Key>;

  public:
    SparsePrimaryRewrite(CatalogWriter& writer, const paged::Anchor& base, paged::PrimaryIndexBinding binding,
                         const PagedCatalogPageReader& reader) noexcept
        : writer_(writer), base_(base), binding_(binding), reader_(reader) {}

    [[nodiscard]] Result<paged::PageRef> run(paged::PageRef root, std::span<const Edit> edits) {
        auto level = root.is_null() ? leaf(nullptr, edits, true)
                                    : rewrite(root, edits, std::nullopt, std::nullopt, std::nullopt, 0);
        if (!level) {
            return std::unexpected(std::move(level.error()));
        }
        std::ranges::sort(retained_children_);
        if (std::ranges::adjacent_find(retained_children_) != retained_children_.end() ||
            std::ranges::any_of(retained_children_, [&](auto id) { return displaced_.contains(id); })) {
            return paged::page_error(ErrorCode::corruption,
                                     "paged sparse primary paths alias retained content");
        }
        if (level->empty()) {
            return paged::PageRef{};
        }
        if (level->size() == 1) {
            return level->front().ref;
        }
        if (root_height_ == paged::kMaxPrimaryIndexHeight ||
            level->size() > paged::fixed_primary::kBranchCapacity<Key>) {
            if constexpr (std::same_as<Key, paged::BigintPairKey>) {
                return paged::page_error(ErrorCode::unsupported, "paged sparse pair requires a rebuilt root");
            }
            return plan_limit();
        }
        return writer_.append([&](paged::PageRef ref) {
            return paged::fixed_primary::encode_branch<Key>(
                ref, base_.identity, binding_, static_cast<std::uint8_t>(root_height_ + 1), *level);
        });
    }

  private:
    [[nodiscard]] static Key key_at(const paged::PrimaryIndexView& node, std::size_t ordinal) noexcept {
        return paged::fixed_primary::fixed_key<Key>(node, ordinal);
    }

    [[nodiscard]] Result<Children> rewrite(paged::PageRef ref, std::span<const Edit> edits,
                                           std::optional<std::uint8_t> height, std::optional<Key> lower,
                                           std::optional<Key> upper, std::size_t depth) {
        if (depth > paged::kMaxPrimaryIndexHeight || edits.empty() || !paged::valid_content_ref(base_, ref) ||
            !displaced_.insert(ref.id).second) {
            return paged::page_error(ErrorCode::corruption, "paged sparse primary path escapes its base");
        }
        auto page = std::make_unique_for_overwrite<paged::PageImage>();
        if (auto loaded = reader_(ref, paged::PageKind::index, *page); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        auto node = paged::PrimaryIndexView::open(*page, ref, base_.identity, binding_);
        if (!node) {
            return std::unexpected(std::move(node.error()));
        }
        if ((height && *height != node->height()) || (lower && *lower != key_at(*node, 0)) ||
            (upper && (key_at(*node, node->size() - 1) >= *upper || edits.back().key >= *upper))) {
            return paged::page_error(ErrorCode::corruption, "paged sparse primary fence differs");
        }
        if (depth == 0) {
            root_height_ = node->height();
        }
        if (node->height() == 0) {
            return leaf(&*node, edits, !upper);
        }
        return branch(*node, edits, upper, depth);
    }

    [[nodiscard]] Result<Children> leaf(const paged::PrimaryIndexView* node, std::span<const Edit> edits,
                                        bool tail) {
        std::vector<Entry> entries;
        const auto count = node ? node->size() : 0;
        entries.reserve(count + edits.size());
        // A proven increasing global suffix can fill its left page. Other
        // insertions balance their split to avoid adversarial tiny interior leaves.
        const auto split = tail && (!node || edits.front().key > key_at(*node, count - 1))
                               ? SparseSplit::packed
                               : SparseSplit::balanced;
        for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
            const auto key = key_at(*node, ordinal);
            while (!edits.empty() && edits.front().key < key) {
                if (edits.front().original || !edits.front().successor) {
                    return paged::page_error(ErrorCode::corruption, "paged sparse original key is absent");
                }
                entries.push_back({edits.front().key, *edits.front().successor});
                edits = edits.subspan(1);
            }
            const auto id = *node->row_id(ordinal);
            if (!edits.empty() && edits.front().key == key) {
                if (edits.front().original != id) {
                    return paged::page_error(ErrorCode::corruption, "paged sparse primary mapping differs");
                }
                if (edits.front().successor) {
                    entries.push_back({key, *edits.front().successor});
                }
                edits = edits.subspan(1);
            } else {
                entries.push_back({key, id});
            }
        }
        for (const auto& edit : edits) {
            if (edit.original || !edit.successor) {
                return paged::page_error(ErrorCode::corruption, "paged sparse original key is absent");
            }
            entries.push_back({edit.key, *edit.successor});
        }
        return write_sparse_groups<Child>(
            writer_, std::span<const Entry>{entries}, paged::fixed_primary::kLeafCapacity<Key>, 1, split,
            &Entry::key, [&](paged::PageRef ref, auto group) {
                return paged::fixed_primary::encode_leaf<Key>(ref, base_.identity, binding_, group);
            });
    }

    [[nodiscard]] Result<Children> branch(const paged::PrimaryIndexView& node, std::span<const Edit> edits,
                                          std::optional<Key> upper, std::size_t depth) {
        Children children;
        children.reserve(node.size() + edits.size());
        for (std::size_t ordinal = 0; ordinal < node.size(); ++ordinal) {
            const Child child{key_at(node, ordinal), *node.child(ordinal)};
            if (!paged::valid_content_ref(base_, child.ref)) {
                return paged::page_error(ErrorCode::corruption,
                                         "paged sparse primary child escapes its base");
            }
            const auto end = ordinal + 1 < node.size() ? std::optional{key_at(node, ordinal + 1)} : upper;
            const auto boundary = end ? std::ranges::lower_bound(edits, *end, {}, &Edit::key) : edits.end();
            const auto selected = edits.first(static_cast<std::size_t>(boundary - edits.begin()));
            if (selected.empty()) {
                retained_children_.push_back(child.ref.id);
                children.push_back(child);
            } else {
                auto revised = rewrite(child.ref, selected, static_cast<std::uint8_t>(node.height() - 1),
                                       child.minimum, end, depth + 1);
                if (!revised) {
                    return std::unexpected(std::move(revised.error()));
                }
                children.insert(children.end(), revised->begin(), revised->end());
            }
            edits = edits.subspan(selected.size());
        }
        if (!edits.empty()) {
            return paged::page_error(ErrorCode::corruption, "paged sparse primary omits its edited child");
        }
        // Root collapse needs no replacement image. A nonroot single-child
        // branch requires sibling redistribution under ordinary planning.
        if (depth == 0 && children.size() == 1) {
            return children;
        }
        return write_sparse_groups<Child>(
            writer_, std::span<const Child>{children}, paged::fixed_primary::kBranchCapacity<Key>, 2,
            SparseSplit::balanced, &Child::minimum, [&](paged::PageRef ref, auto group) {
                return paged::fixed_primary::encode_branch<Key>(ref, base_.identity, binding_, node.height(),
                                                                group);
            });
    }

    CatalogWriter& writer_;
    const paged::Anchor& base_;
    paged::PrimaryIndexBinding binding_;
    const PagedCatalogPageReader& reader_;
    std::set<std::uint64_t> displaced_;
    std::vector<std::uint64_t> retained_children_;
    std::uint8_t root_height_{};
};

constexpr auto kPairUpdateFrames = paged::kMaxRowDirectoryEraseImages + 1;

/// Admit an exact pair update using the verified old mapping and the complete private uniqueness proof.
/// Both row and index images remain private; the enclosing attempt discards its writer on decline.
[[nodiscard]] Result<std::optional<paged::TableDescriptor>>
try_pair_update(CatalogWriter& writer, const paged::File& file, const paged::RootEpoch& epoch,
                const paged::TableDescriptor& table, const paged::SchemaDefinition& schema,
                paged::PrimaryIndexBinding binding, const PagedTableWrite& source,
                const PagedPointWrite& point) {
    assert(point.pair_key && point.pair_successor);
    std::optional<PagedWriteRow> owned;
    const auto* replacement = source.pair_witness->prepared_row();
    if (!replacement) {
        if (source.pair_witness->bounded_source() || point.ordinal >= source.row_count) {
            return paged::page_error(ErrorCode::corruption, "paged pair replacement row exceeds its source");
        }
        auto row = source.read_row(point.ordinal);
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        owned.emplace(std::move(*row));
        replacement = &*owned;
    }
    if (replacement->id != point.row_id || replacement->values.values.size() != source.columns.size()) {
        return paged::page_error(ErrorCode::corruption, "paged pair replacement row differs");
    }
    const auto successor = read_pair_cells(replacement->values.values, binding);
    if (!successor) {
        return std::unexpected(successor.error());
    }
    if (*successor != *point.pair_successor) {
        return paged::page_error(ErrorCode::corruption,
                                 "paged pair replacement key differs from its witness");
    }
    auto encoded = encode_inline_point_values(replacement->values.values, source.columns);
    if (!encoded) {
        return std::unexpected(std::move(encoded.error()));
    }
    if (!*encoded) {
        return std::nullopt;
    }
    const auto& base = epoch.anchor();
    std::array<paged::PageRef, kPairUpdateFrames> destinations;
    for (std::size_t i = 0; i < destinations.size(); ++i) {
        const auto next = writer.next(i);
        if (!next || next->id <= base.high_water) {
            return std::nullopt;
        }
        destinations[i] = *next;
    }
    auto allowance = kSqlMutationPointReadLimits.max_page_reads;
    const PagedCatalogPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                              std::span<std::byte> bytes) -> Result<void> {
        if (allowance == 0) {
            return paged::page_error(ErrorCode::limit, "paged pair replacement read budget exhausted");
        }
        --allowance;
        return file.read_snapshot_page(epoch, ref, kind, bytes);
    };
    const auto entry =
        checked_pair_mutation_entry(base, table, schema, *point.pair_key, point.row_id, reader);
    if (!entry) {
        return std::unexpected(entry.error());
    }
    const auto selected_destinations =
        std::span{destinations}.first(static_cast<std::size_t>(entry->directory_pages) + 1);
    auto directory =
        paged::plan_row_update(base, table.row_directory, table.table_id, table.schema_version, point.row_id,
                               entry->row_version, **encoded, selected_destinations, reader);
    if (!directory) {
        return std::unexpected(std::move(directory.error()));
    }
    if (auto added = append_pair_images(writer, directory->images, destinations); !added) {
        return std::unexpected(std::move(added.error()));
    }
    auto index = table.primary_index;
    if (*point.pair_key != *point.pair_successor) {
        using Edit = SparsePrimaryEdit<paged::BigintPairKey>;
        std::array edits{Edit{*point.pair_key, point.row_id, std::nullopt},
                         Edit{*point.pair_successor, std::nullopt, point.row_id}};
        if (edits[1].key < edits[0].key) {
            std::swap(edits[0], edits[1]);
        }
        auto revised =
            SparsePrimaryRewrite<paged::BigintPairKey>(writer, base, binding, reader).run(index, edits);
        if (!revised) {
            if (revised.error().code == ErrorCode::unsupported) {
                return std::nullopt;
            }
            return std::unexpected(std::move(revised.error()));
        }
        if (revised->is_null()) {
            return paged::page_error(ErrorCode::corruption, "paged pair replacement lost its index");
        }
        index = *revised;
    }
    auto descriptor = table;
    descriptor.advance_logical_revision(writer.generation);
    descriptor.row_directory = directory->directory_root;
    descriptor.primary_index = index;
    return descriptor;
}

/// Pack checked inline records and install their exact private page/slot coordinates.
[[nodiscard]] Result<void> pack_sparse_records(CatalogWriter& writer, const paged::TableDescriptor& table,
                                               std::span<const Column> columns,
                                               std::span<const PagedSparseUpdatedRow> changes,
                                               std::span<SparseDirectoryEdit> edits) {
    const auto skip_tombstones = [](std::span<SparseDirectoryEdit>& remaining) {
        while (!remaining.empty() && !remaining.front().writes_record) {
            remaining = remaining.subspan(1);
        }
    };
    PackedRows rows(writer, {table.table_id, table.schema_version},
                    [&](paged::PageRef ref, std::span<const paged::RowRecordImage> records) -> Result<void> {
                        std::uint16_t slot = 1;
                        for (const auto& record : records) {
                            skip_tombstones(edits);
                            if (edits.empty() || record.row_id != edits.front().replacement.row_id) {
                                return paged::page_error(ErrorCode::corruption,
                                                         "paged sparse batch packing differs");
                            }
                            edits.front().replacement = {record.row_id, record.version,
                                                         paged::RowRecordLocation{ref, slot++}};
                            edits = edits.subspan(1);
                        }
                        return {};
                    });
    std::array<std::int64_t, kMaxPagedPrimaryPointColumns> integers{};
    const auto cells = std::span{integers}.first(columns.size());
    const bool has_text =
        std::ranges::any_of(columns, [](const Column& column) { return column.type == SqlType::text; });
    for (const auto& change : changes) {
        if (has_text) {
            auto encoded = encode_inline_point_values(change.replacement.get().values, columns);
            if (!encoded) {
                return std::unexpected(std::move(encoded.error()));
            }
            if (!*encoded) {
                return plan_limit();
            }
            if (auto added = rows.add(change.row_id, std::move(**encoded)); !added) {
                return std::unexpected(std::move(added.error()));
            }
            continue;
        }
        std::ranges::transform(change.replacement.get().values, cells.begin(),
                               [](const Value& value) { return std::get<std::int64_t>(value); });
        if (auto added = rows.add_bigints(change.row_id, std::span<const std::int64_t>{cells}); !added) {
            return std::unexpected(std::move(added.error()));
        }
    }
    if (auto flushed = rows.flush(); !flushed) {
        return std::unexpected(std::move(flushed.error()));
    }
    skip_tombstones(edits);
    if (!edits.empty()) {
        return paged::page_error(ErrorCode::corruption, "paged sparse batch packing is incomplete");
    }
    return {};
}

/// Stage a bounded set of row overlays while preserving the table's index and placement.
[[nodiscard]] Result<paged::CatalogNameEntry> stage_sparse_update_table(CatalogWriter& writer,
                                                                        const paged::File& file,
                                                                        const paged::RootEpoch& latest,
                                                                        const TableReplacement& replacement) {
    const auto& source = *replacement.source;
    const auto& previous = *replacement.previous;
    const auto& base = latest.anchor();
    const auto& roots = latest.roots();
    const auto column = *replacement.primary;
    const PagedCatalogPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                              std::span<std::byte> bytes) {
        return file.read_snapshot_page(latest, ref, kind, bytes);
    };
    std::vector<SparseDirectoryEdit> edits;
    edits.reserve(source.sparse_updates.size());
    // Admission restricts variable-width batches to one BIGINT key and one required TEXT.
    const bool text_payload = source.columns.size() == 2 && source.columns[1 - column].type == SqlType::text;
    const auto valid_payload = [&](const Row& row) {
        if (text_payload) {
            const auto* text = std::get_if<std::string>(&row.values[1 - column]);
            return text && text->size() <= paged::kInlineTextBytes;
        }
        return std::ranges::all_of(
            row.values, [](const Value& value) { return std::holds_alternative<std::int64_t>(value); });
    };
    std::uint64_t prior = 0;
    for (const auto& change : source.sparse_updates) {
        const auto& row = change.replacement.get();
        if (change.row_id <= prior || change.row_id > source.row_id_high_water ||
            row.values.size() != source.columns.size() || row.values[column] != Value{change.key} ||
            !valid_payload(row)) {
            return paged::page_error(ErrorCode::corruption, "paged sparse batch row differs from its source");
        }
        PagedPrimaryReadWitness existing{};
        auto old = read_paged_primary_row(base, roots, source.name, Value{change.key}, reader,
                                          kSqlMutationPointReadLimits, &existing);
        if (!old) {
            return std::unexpected(std::move(old.error()));
        }
        if (!*old || existing.row_id != change.row_id || existing.table != previous.table ||
            existing.index.key_column != column || existing.row_version == 0 ||
            (text_payload && (existing.segment || (**old).values.size() != 2 || !valid_payload(**old)))) {
            return paged::page_error(ErrorCode::corruption, "paged sparse batch predecessor differs");
        }
        edits.push_back({{change.row_id, 0, paged::RowTombstone{}}, existing.row_version, existing.segment});
        prior = change.row_id;
    }

    if (auto packed =
            pack_sparse_records(writer, previous.table, source.columns, source.sparse_updates, edits);
        !packed) {
        return std::unexpected(std::move(packed.error()));
    }
    auto directory = SparseDirectoryRewrite(writer, base, previous.table, reader).run(edits);
    if (!directory) {
        return std::unexpected(std::move(directory.error()));
    }
    auto descriptor = previous.table;
    descriptor.row_directory = *directory;
    descriptor.advance_logical_revision(writer.generation);
    writer.remember_ranked_directory(previous.table_id, *directory, false);
    return write_descriptor(writer, previous.name, descriptor);
}

/// Stage all compatible per-table path copies under one owner and finish the catalog once.
[[nodiscard]] Result<std::optional<SparseBatchReplacement>>
try_sparse_update_batches(const paged::File& file, const paged::RootEpoch& latest,
                          const PagedCatalogMetadata& metadata,
                          std::span<const TableReplacement> replacements) {
    std::size_t keys = 0;
    for (const auto& replacement : replacements) {
        const auto& source = *replacement.source;
        if (!replacement.previous || !source.sparse_witness || !replacement.primary ||
            source.sparse_updates.empty() || source.sparse_updates.size() > kMaxSparseUpdateBatch - keys ||
            source.columns.size() > kMaxPagedPrimaryPointColumns ||
            source.consolidated_rows != replacement.previous->table.consolidated_rows ||
            replacement.previous->table.row_directory.is_null()) {
            return std::nullopt;
        }
        keys += source.sparse_updates.size();
    }

    const auto limits = file.limits();
    constexpr auto overhead = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    CatalogWriter writer(latest.anchor(), latest.roots(), file.reusable_root_destination(), limits,
                         (limits.wal_bytes - overhead) / paged::kWalFrameBytes);
    std::vector<paged::CatalogNameEntry> names;
    names.reserve(metadata.tables.size());
    auto next = metadata.tables.begin();
    for (const auto& replacement : replacements) {
        while (next != metadata.tables.end() && next->name < replacement.source->name) {
            names.push_back(retain_name(*next++));
        }
        assert(next != metadata.tables.end() && &*next == replacement.previous);
        auto revised = stage_sparse_update_table(writer, file, latest, replacement);
        if (!revised) {
            return std::unexpected(std::move(revised.error()));
        }
        names.push_back(std::move(*revised));
        ++next;
    }
    while (next != metadata.tables.end()) {
        names.push_back(retain_name(*next++));
    }
    auto target = finish_catalog(writer, names, metadata.table_id_high_water, latest.roots());
    if (!target) {
        return std::unexpected(std::move(target.error()));
    }
    auto ranked_directories = writer.release_ranked_directories();
    return SparseBatchReplacement{*target, std::move(writer).release_images(), std::move(ranked_directories)};
}

/// Publish the bounded original/current identity changes, sharing all untouched paths.
[[nodiscard]] Result<std::optional<SparseTableReplacement>>
try_sparse_net_batch(const paged::File& file, const paged::RootEpoch& latest,
                     const PagedCatalogMetadata& metadata, const TableReplacement& replacement) {
    const auto& source = *replacement.source;
    const auto& previous = *replacement.previous;
    const auto& base = latest.anchor();
    const auto& roots = latest.roots();
    if (!source.sparse_witness || !replacement.primary ||
        source.columns.size() > kMaxPagedPrimaryPointColumns ||
        source.consolidated_rows != previous.table.consolidated_rows) {
        return std::nullopt;
    }
    const auto column = *replacement.primary;
    const auto original_rows = source.sparse_witness->rows();
    const auto base_high_water = previous.table.row_id_high_water;
    const auto changes = source.sparse_net_edits;
    std::vector<const PagedSparseNetEdit*> originals;
    std::vector<PagedSparseUpdatedRow> to_pack;
    std::vector<SparsePrimaryEdit<std::int64_t>> index_edits;
    originals.reserve(changes.size());
    to_pack.reserve(changes.size());
    index_edits.reserve(changes.size());
    std::size_t inserted_keys = 0;
    std::size_t erased_keys = 0;
    bool retiring_identity = false;
    std::optional<std::int64_t> prior_key;
    for (const auto& change : changes) {
        const auto successor_id = change.successor ? std::optional{change.successor->row_id} : std::nullopt;
        if ((prior_key && change.key <= *prior_key) || (!change.original && !successor_id) ||
            (change.original && (*change.original == 0 || *change.original > base_high_water))) {
            return paged::page_error(ErrorCode::corruption,
                                     "paged sparse net key or original identity differs");
        }
        prior_key = change.key;
        if (change.original) {
            originals.push_back(&change);
        }
        if (change.successor) {
            const auto& row = change.successor->values.get();
            if (*successor_id == 0 || *successor_id > source.row_id_high_water ||
                (*successor_id <= base_high_water && successor_id != change.original) ||
                row.values.size() != source.columns.size() || row.values[column] != Value{change.key} ||
                !std::ranges::all_of(row.values, [](const Value& value) {
                    return std::holds_alternative<std::int64_t>(value);
                })) {
                return paged::page_error(ErrorCode::corruption, "paged sparse successor row differs");
            }
            to_pack.push_back({change.key, *successor_id, change.successor->values});
        }
        inserted_keys += static_cast<std::size_t>(!change.original);
        erased_keys += static_cast<std::size_t>(!successor_id);
        if (change.original != successor_id) {
            retiring_identity = retiring_identity || change.original.has_value();
            index_edits.push_back({change.key, change.original, successor_id});
        }
    }
    if (retiring_identity &&
        (previous.table.consolidated_rows != 0 || !previous.table.segment_manifest.is_null())) {
        return std::nullopt;
    }
    if (original_rows > kMaxRows || erased_keys > original_rows ||
        inserted_keys > kMaxRows - (original_rows - erased_keys) ||
        original_rows - erased_keys + inserted_keys != source.row_count ||
        previous.table.primary_index.is_null() != (original_rows == 0)) {
        return paged::page_error(ErrorCode::corruption, "paged sparse net row count differs");
    }
    const auto original_id = [](const PagedSparseNetEdit* change) { return *change->original; };
    std::ranges::sort(originals, {}, original_id);
    std::ranges::sort(to_pack, {}, &PagedSparseUpdatedRow::row_id);
    if (std::ranges::adjacent_find(originals, {}, original_id) != originals.end() ||
        std::ranges::adjacent_find(to_pack, {}, &PagedSparseUpdatedRow::row_id) != to_pack.end()) {
        return paged::page_error(ErrorCode::corruption, "paged sparse net identities repeat");
    }
    const PagedCatalogPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                              std::span<std::byte> bytes) {
        return file.read_snapshot_page(latest, ref, kind, bytes);
    };
    const auto limits = file.limits();
    constexpr auto overhead = paged::kWalHeaderBytes + paged::kWalFooterBytes;
    CatalogWriter writer(base, roots, file.reusable_root_destination(), limits,
                         (limits.wal_bytes - overhead) / paged::kWalFrameBytes);
    std::vector<SparseDirectoryEdit> edits;
    edits.reserve(originals.size() + to_pack.size());
    for (const auto* change : originals) {
        const auto id = *change->original;
        const auto replaces = change->successor && change->successor->row_id == id;
        PagedPrimaryReadWitness existing{};
        auto old = read_paged_primary_row(base, roots, source.name, Value{change->key}, reader,
                                          kSqlMutationPointReadLimits, &existing);
        if (!old) {
            return std::unexpected(std::move(old.error()));
        }
        if (!*old || existing.row_id != id || existing.table != previous.table ||
            existing.index.key_column != column || existing.row_version == 0 ||
            (!replaces && existing.segment)) {
            return paged::page_error(ErrorCode::corruption, "paged sparse net predecessor differs");
        }
        edits.push_back({{id, writer.generation, paged::RowTombstone{}},
                         existing.row_version,
                         existing.segment,
                         replaces});
    }
    // Newly allocated identities follow the edited base identities in RowId order.
    for (const auto& row : to_pack) {
        if (row.row_id > base_high_water) {
            edits.push_back({{row.row_id, writer.generation, paged::RowTombstone{}}, 0, std::nullopt});
        }
    }
    if (auto packed = pack_sparse_records(writer, previous.table, source.columns, to_pack, edits); !packed) {
        return std::unexpected(std::move(packed.error()));
    }
    const auto directory = SparseDirectoryRewrite(writer, base, previous.table, reader).run(edits);
    if (!directory) {
        return std::unexpected(std::move(directory.error()));
    }
    auto index = previous.table.primary_index;
    if (!index_edits.empty()) {
        const paged::PrimaryIndexBinding binding{previous.table.table_id, previous.table.schema_version,
                                                 SqlType::bigint, static_cast<std::uint32_t>(column)};
        auto revised =
            SparsePrimaryRewrite<std::int64_t>(writer, base, binding, reader).run(index, index_edits);
        if (!revised) {
            return std::unexpected(std::move(revised.error()));
        }
        index = *revised;
    }
    if (index.is_null() != (source.row_count == 0)) {
        return paged::page_error(ErrorCode::corruption, "paged sparse successor primary count differs");
    }
    auto descriptor = previous.table;
    descriptor.row_id_high_water = source.row_id_high_water;
    descriptor.advance_logical_revision(writer.generation);
    descriptor.row_directory = *directory;
    descriptor.primary_index = index;
    auto target = finish_table_mutation(writer, metadata, previous, descriptor, roots);
    if (!target) {
        return std::unexpected(std::move(target.error()));
    }
    return SparseTableReplacement{*target, std::move(writer).release_images(), descriptor.row_directory};
}

/// Append one record, then copy both right edges before installing their new descriptor.
[[nodiscard]] Result<std::optional<SparseTableReplacement>>
stage_checked_point_append(const paged::Anchor& base, const paged::RootSet& roots, std::string_view table,
                           const PagedPrimaryReadWitness& existing, std::int64_t key, std::uint64_t row_id,
                           std::span<const std::byte> record_bytes, std::span<const paged::PageRef> tail,
                           std::optional<paged::PageRef> reusable_root, std::uint64_t deferred_frame_limit,
                           const PagedCatalogPageReader& reader) {
    const auto row_page = tail.front();
    const paged::RowRecordImage record{row_id, row_page.birth, record_bytes};
    auto row = paged::encode_row_page(row_page, base.identity, existing.table.table_id,
                                      existing.table.schema_version, std::span(&record, 1));
    if (!row) {
        return std::unexpected(std::move(row.error()));
    }
    auto available = tail.subspan(1);
    const paged::RowDirectoryEntry entry{row_id, row_page.birth, paged::RowRecordLocation{row_page, 1}};
    auto directory =
        paged::plan_row_directory_append(base, existing.table.row_directory, existing.table.table_id, entry,
                                         available.first(paged::kMaxRowDirectoryAppendImages), reader);
    if (!directory) {
        if (directory.error().code == ErrorCode::limit) {
            return std::nullopt;
        }
        return std::unexpected(std::move(directory.error()));
    }
    available = available.subspan(directory->images.size());
    auto index =
        paged::plan_bigint_primary_insert(base, existing.table.primary_index, existing.index, key, row_id,
                                          available.first(paged::kMaxPrimaryIndexInsertImages), reader);
    if (!index) {
        if (index.error().code == ErrorCode::limit) {
            return std::nullopt;
        }
        return std::unexpected(std::move(index.error()));
    }
    available = available.subspan(index->images.size());
    const auto catalog_frames = static_cast<std::size_t>(existing.name_pages) + 1;
    auto catalog = paged::plan_catalog_primary_insert(base, existing.catalog.names, table, existing.name,
                                                      {row_id, directory->directory_root, index->index_root},
                                                      available.first(catalog_frames), reader);
    if (!catalog) {
        return std::unexpected(std::move(catalog.error()));
    }
    available = available.subspan(catalog->images.size());
    std::vector<paged::PageImage> images;
    images.reserve(1 + directory->images.size() + index->images.size() + catalog->images.size() + 2);
    images.push_back(std::move(*row));
    std::ranges::move(directory->images, std::back_inserter(images));
    std::ranges::move(index->images, std::back_inserter(images));
    std::ranges::move(catalog->images, std::back_inserter(images));
    return finish_point_replacement(base, roots, existing, *catalog, available, std::move(images),
                                    reusable_root, directory->directory_root, deferred_frame_limit)
        .transform([](auto&& plan) { return std::optional{std::move(plan)}; });
}

/// Stage the exact tombstone and remove its original checked index key.
[[nodiscard]] Result<std::optional<SparseTableReplacement>>
stage_checked_point_erase(const paged::File& file, const paged::Anchor& base, const paged::RootSet& roots,
                          std::string_view table, const PagedPrimaryReadWitness& existing, const Value& key,
                          const PagedCatalogPageReader& reader) {
    constexpr auto maximum =
        paged::kMaxRowDirectoryEraseImages + paged::kMaxPrimaryIndexEraseImages + kSparseCatalogImages + 2;
    std::array<paged::PageRef, maximum> destinations;
    const auto reusable_root = select_root_destination(file, base, roots, maximum, 5);
    auto tail = reserve_sparse_tail(destinations, base, file.limits(), 5, reusable_root.has_value());
    if (!tail) {
        return std::unexpected(std::move(tail.error()));
    }
    auto available = *tail;
    const auto reserve = [&available](std::size_t maximum_pages) {
        return available.first(std::min(available.size(), maximum_pages));
    };
    auto directory = paged::plan_row_erase(
        base, existing.table.row_directory, existing.table.table_id, existing.table.schema_version,
        existing.row_id, existing.row_version, reserve(paged::kMaxRowDirectoryEraseImages), reader);
    if (!directory) {
        return std::unexpected(std::move(directory.error()));
    }
    available = available.subspan(directory->images.size());
    const auto index_destinations = reserve(paged::kMaxPrimaryIndexEraseImages);
    auto index = [&]() -> Result<std::optional<paged::PrimaryIndexErasePlan>> {
        if (const auto* integer = std::get_if<std::int64_t>(&key)) {
            return paged::plan_bigint_primary_erase(base, existing.table.primary_index, existing.index,
                                                    *integer, existing.row_id, index_destinations, reader)
                .transform([](auto&& plan) { return std::optional{std::move(plan)}; });
        }
        return paged::plan_inline_text_primary_erase(base, existing.table.primary_index, existing.index,
                                                     std::get<std::string>(key), existing.row_id,
                                                     index_destinations, reader);
    }();
    if (!index) {
        return std::unexpected(std::move(index.error()));
    }
    if (!*index) {
        return std::nullopt;
    }
    available = available.subspan((**index).images.size());
    auto catalog =
        paged::plan_catalog_primary_erase(base, existing.catalog.names, table, existing.name,
                                          {existing.row_id, directory->directory_root, (**index).index_root},
                                          reserve(kSparseCatalogImages), reader);
    if (!catalog) {
        return std::unexpected(std::move(catalog.error()));
    }
    available = available.subspan(catalog->images.size());
    auto images = std::move(directory->images);
    images.reserve(images.size() + (**index).images.size() + catalog->images.size() + 2);
    std::ranges::move((**index).images, std::back_inserter(images));
    std::ranges::move(catalog->images, std::back_inserter(images));
    return finish_point_replacement(base, roots, existing, *catalog, available, std::move(images),
                                    reusable_root, directory->directory_root,
                                    file.limits().deferred_frame_limit())
        .transform([](auto&& plan) { return std::optional{std::move(plan)}; });
}

[[nodiscard]] Result<std::optional<SparseTableReplacement>>
try_sparse_table_replacement(const paged::File& file, const paged::RootEpoch& latest,
                             const PagedCatalogMetadata& metadata, const TableReplacement& replacement) {
    const auto& source = *replacement.source;
    const auto& point = *source.point;
    const auto& previous = *replacement.previous;
    const auto& base = latest.anchor();
    const auto& roots = latest.roots();
    using Kind = PagedPointWrite::Kind;
    const auto optional = [](auto&& plan) { return std::optional{std::move(plan)}; };
    const auto* pair_witness = source.pair_witness;
    const auto verified_pair = [&](std::size_t old_count) {
        return pair_witness && (source.private_rows || pair_witness->bounded_source()) &&
               pair_witness->epoch().get() == std::addressof(latest) &&
               file.owns_epoch_owner(pair_witness->epoch()) &&
               pair_witness->predecessor() == previous.table && pair_witness->rows() == old_count;
    };
    if (source.consolidated_rows != previous.table.consolidated_rows) {
        return std::nullopt;
    }
    if (point.kind == Kind::unchanged) {
        if (!source.sparse_witness && source.row_id_high_water != previous.table.row_id_high_water) {
            return std::nullopt;
        }
        const auto limits = file.limits();
        constexpr auto overhead = paged::kWalHeaderBytes + paged::kWalFooterBytes;
        CatalogWriter writer(base, roots, file.reusable_root_destination(), limits,
                             (limits.wal_bytes - overhead) / paged::kWalFrameBytes);
        auto descriptor = previous.table;
        descriptor.advance_logical_revision(writer.generation);
        descriptor.row_id_high_water = source.row_id_high_water;
        auto target = finish_table_mutation(writer, metadata, previous, descriptor, roots);
        if (!target) {
            return std::unexpected(std::move(target.error()));
        }
        std::optional<PagedPairTableConstruction> pair_construction;
        if (verified_pair(source.row_count) && pair_witness->bounded_source() &&
            pair_witness->row_id() == 0 && !pair_witness->successor() &&
            !descriptor.primary_index.is_null()) {
            pair_construction.emplace(
                PagedPairTableConstruction{descriptor, source.row_count, source.columns.size(), false});
        }
        return SparseTableReplacement{*target, std::move(writer).release_images(), descriptor.row_directory,
                                      pair_construction};
    }
    if (point.pair_key && (point.kind == Kind::erase || point.kind == Kind::update)) {
        const auto binding =
            paged::bigint_pair_index_binding(previous.table.table_id, previous.table.schema_version,
                                             source.columns, source.primary_key_columns);
        if (!binding || source.consolidated_rows != 0 ||
            source.row_id_high_water != previous.table.row_id_high_water) {
            return std::nullopt;
        }
        const bool update = point.kind == Kind::update;
        const auto old_count = source.row_count + static_cast<std::size_t>(!update);
        const bool verified = verified_pair(old_count) && pair_witness->row_id() == point.row_id &&
                              pair_witness->key() == *point.pair_key &&
                              pair_witness->successor() == point.pair_successor;
        if (update && (!verified || !point.pair_successor)) {
            return std::nullopt;
        }
        const auto limits = file.limits();
        constexpr auto overhead = paged::kWalHeaderBytes + paged::kWalFooterBytes;
        CatalogWriter writer(base, roots, file.reusable_root_destination(), limits,
                             (limits.wal_bytes - overhead) / paged::kWalFrameBytes);
        const auto frames = update ? kPairUpdateFrames + (point.pair_key != point.pair_successor
                                                              ? 2 * paged::kMaxPrimaryIndexInsertImages
                                                              : 0)
                                   : kPairEraseFrames;
        // A nonempty canonical name tree has at most 2T-1 pages for T table names;
        // descriptor, catalog identity and RootSet need three more. Reserve the conservative
        // private bound before paying for the predecessor census or any path preparation.
        if (!admits_pair_tail(writer, latest, previous.table, frames) ||
            !writer.admit_minimum(frames + 2 * metadata.tables.size() + 3)) {
            return std::nullopt;
        }
        if (!verified) {
            auto measured = measure_paged_catalog(file, latest);
            if (!measured) {
                return std::unexpected(std::move(measured.error()));
            }
            const auto table_extent = static_cast<std::size_t>(&previous - metadata.tables.data());
            if (table_extent >= measured->tables.size() ||
                measured->tables[table_extent].table_id != previous.table.table_id ||
                measured->tables[table_extent].rows != old_count) {
                return paged::page_error(ErrorCode::corruption, "paged pair erase successor count differs");
            }
        }
        const PagedCatalogPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> bytes) {
            return file.read_snapshot_page(latest, ref, kind, bytes);
        };
        auto schema = paged::read_schema(previous.table.schema, base.identity,
                                         {previous.table.table_id, previous.table.schema_version},
                                         kCatalogSchemaBytes, reader);
        if (!schema) {
            return std::unexpected(std::move(schema.error()));
        }
        auto changed =
            update ? try_pair_update(writer, file, latest, previous.table, *schema, *binding, source, point)
                   : try_pair_erase(writer, file, latest, previous.table, *schema, *binding, *point.pair_key,
                                    point.row_id);
        if (!changed) {
            return std::unexpected(std::move(changed.error()));
        }
        if (!*changed) {
            return std::nullopt;
        }
        auto target = finish_table_mutation(writer, metadata, previous, **changed, roots);
        if (!target) {
            return std::unexpected(std::move(target.error()));
        }
        std::optional<PagedPairTableConstruction> pair_construction;
        if (!(**changed).primary_index.is_null()) {
            pair_construction.emplace(
                PagedPairTableConstruction{**changed, source.row_count, source.columns.size(), false});
        }
        return SparseTableReplacement{*target, std::move(writer).release_images(), (**changed).row_directory,
                                      pair_construction};
    }
    if (!replacement.primary || source.columns.size() > kMaxPagedPrimaryPointColumns) {
        return std::nullopt;
    }
    const auto column = *replacement.primary;
    const auto type = source.columns[column].type;
    const auto* bigint_key = std::get_if<std::int64_t>(&point.key);
    if (type != SqlType::bigint) {
        if (type != SqlType::text || (point.kind != Kind::update && point.kind != Kind::erase) ||
            source.consolidated_rows != 0) {
            return std::nullopt;
        }
        static_assert(paged::kInlineTextBytes <= paged::kMaxInlinePrimaryKeyBytes);
        if (!std::holds_alternative<std::string>(point.key)) {
            return paged::page_error(ErrorCode::corruption, "paged sparse TEXT key differs from its schema");
        }
    } else if (!bigint_key) {
        return paged::page_error(ErrorCode::corruption, "paged sparse BIGINT key differs from its schema");
    }
    const PagedCatalogPageReader reader = [&](paged::PageRef ref, paged::PageKind kind,
                                              std::span<std::byte> bytes) {
        return file.read_snapshot_page(latest, ref, kind, bytes);
    };
    const auto bind = [&](const Value& key, std::uint64_t id,
                          std::span<const std::byte> record = {}) -> Result<PagedPrimaryReadWitness> {
        PagedPrimaryReadWitness existing{};
        const auto row = read_paged_primary_row(base, roots, source.name, key, reader,
                                                kSqlMutationPointReadLimits, &existing, record);
        if (!row) {
            return std::unexpected(row.error());
        }
        if (!*row || existing.row_id != id || existing.table != previous.table ||
            existing.index.key_column != column || existing.name_pages == 0 ||
            existing.name_pages >= kSparseCatalogImages || existing.directory_pages == 0) {
            return paged::page_error(ErrorCode::corruption, "paged sparse replacement binding differs");
        }
        return existing;
    };
    if (point.kind == Kind::erase) {
        if (source.consolidated_rows != 0 || source.row_id_high_water != previous.table.row_id_high_water ||
            point.row_id == 0 || point.row_id > source.row_id_high_water) {
            return std::nullopt;
        }
        auto existing = bind(point.key, point.row_id);
        if (!existing) {
            return std::unexpected(std::move(existing.error()));
        }
        return stage_checked_point_erase(file, base, roots, source.name, *existing, point.key, reader);
    }

    if (point.ordinal >= source.row_count) {
        return paged::page_error(ErrorCode::corruption, "paged sparse replacement row is outside its source");
    }
    auto successor = source.read_row(point.ordinal);
    if (!successor) {
        return std::unexpected(std::move(successor.error()));
    }
    const auto& values = successor->values.values;
    if (successor->id != point.row_id || successor->id == 0 || successor->id > source.row_id_high_water ||
        values.size() != source.columns.size() || values[column] != point.key) {
        return paged::page_error(ErrorCode::corruption, "paged sparse replacement row differs from its key");
    }
    auto encoded = encode_inline_point_values(values, source.columns);
    if (!encoded) {
        return std::unexpected(std::move(encoded.error()));
    }
    if (!*encoded) {
        return std::nullopt;
    }
    if (point.kind == Kind::update) {
        if (source.row_id_high_water != previous.table.row_id_high_water) {
            return std::nullopt;
        }
        auto existing = bind(point.key, point.row_id);
        if (!existing) {
            return std::unexpected(std::move(existing.error()));
        }
        if (existing->segment && existing->segment->ordinal != point.ordinal) {
            return paged::page_error(ErrorCode::corruption, "paged sparse replacement segment differs");
        }
        return stage_checked_point_update(file, base, roots, source.name, *existing, **encoded, reader)
            .transform(optional);
    }
    if (point.kind != Kind::insert || point.ordinal + 1 != source.row_count ||
        (!source.sparse_witness && (point.ordinal == 0 || source.consolidated_rows != 0)) ||
        source.row_id_high_water <= previous.table.row_id_high_water ||
        source.row_id_high_water - previous.table.row_id_high_water != 1 ||
        point.row_id != source.row_id_high_water ||
        !std::ranges::all_of(source.columns, ColumnSegment::stores_dense_bigints)) {
        return std::nullopt;
    }
    std::array<paged::PageRef, kSparseAppendImages> destinations;
    const auto reusable_root = select_root_destination(file, base, roots, kSparseAppendImages, 5);
    const auto tail = reserve_sparse_tail(destinations, base, file.limits(), kSparseAppendImages,
                                          reusable_root.has_value());
    if (!tail) {
        return std::nullopt;
    }
    if (source.sparse_witness) {
        // The exact predecessor owner and complete private key admission already
        // proved uniqueness. Bind the real name path without reconstructing the
        // preceding row. The primary insert planner supports arbitrary signed keys.
        paged::PageImage image;
        if (auto loaded = reader(roots.catalog, paged::PageKind::catalog, image); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        auto catalog = decode_catalog_identity_root(image, roots.catalog, base);
        if (!catalog) {
            return std::unexpected(std::move(catalog.error()));
        }
        paged::CatalogNameBinding name{};
        std::uint8_t name_pages = 0;
        auto table =
            paged::lookup_catalog_table(base, catalog->names, source.name, reader, &name, &name_pages);
        if (!table) {
            return std::unexpected(std::move(table.error()));
        }
        if (!*table || **table != previous.table || name_pages == 0 || name_pages >= kSparseCatalogImages) {
            return paged::page_error(ErrorCode::corruption, "paged sparse append table binding differs");
        }
        const PagedPrimaryReadWitness existing{.catalog = *catalog,
                                               .name = name,
                                               .table = **table,
                                               .index = {previous.table.table_id,
                                                         previous.table.schema_version, SqlType::bigint,
                                                         static_cast<std::uint32_t>(column)},
                                               .row_id = 0,
                                               .row_version = 0,
                                               .name_pages = name_pages,
                                               .directory_pages = 0,
                                               .segment = std::nullopt};
        assert(bigint_key);
        auto appended = stage_checked_point_append(base, roots, source.name, existing, *bigint_key,
                                                   point.row_id, **encoded, *tail, reusable_root,
                                                   file.limits().deferred_frame_limit(), reader);
        if (!appended && appended.error().code == ErrorCode::conflict) {
            return std::nullopt;
        }
        return appended;
    }
    auto preceding = source.read_row(point.ordinal - 1);
    if (!preceding) {
        return std::unexpected(std::move(preceding.error()));
    }
    const auto& old_values = preceding->values.values;
    if (preceding->id == 0 || preceding->id > previous.table.row_id_high_water ||
        old_values.size() != source.columns.size()) {
        return paged::page_error(ErrorCode::corruption, "paged sparse append predecessor differs");
    }
    assert(bigint_key);
    const auto* key = std::get_if<std::int64_t>(&old_values[column]);
    if (!key || *bigint_key <= *key) {
        return std::nullopt;
    }
    auto old_record = encode_inline_point_values(old_values, source.columns);
    if (!old_record) {
        return std::unexpected(std::move(old_record.error()));
    }
    if (!*old_record) {
        return std::nullopt;
    }
    auto existing = bind(old_values[column], preceding->id, **old_record);
    if (!existing) {
        return std::unexpected(std::move(existing.error()));
    }
    auto appended =
        stage_checked_point_append(base, roots, source.name, *existing, *bigint_key, point.row_id, **encoded,
                                   *tail, reusable_root, file.limits().deferred_frame_limit(), reader);
    if (!appended && appended.error().code == ErrorCode::conflict) {
        return std::nullopt;
    }
    return appended;
}

} // namespace

/// Bind one existing row and prepare its complete V3 erasure behind the same commit authority.
Result<std::optional<PagedCatalogCommitPlan>>
plan_catalog_primary_erase(paged::File& file, std::string_view table, std::int64_t key,
                           std::optional<std::uint64_t> expected_row) try {
    auto base = file.anchor();
    if (!base) {
        return std::unexpected(std::move(base.error()));
    }
    auto roots = file.root_set();
    if (!roots) {
        return std::unexpected(std::move(roots.error()));
    }
    if (!roots->reusable.is_null() || !roots->retirement.is_null()) {
        return paged::page_error(ErrorCode::unsupported, "paged row erasure needs an append-only owner");
    }
    PagedPrimaryReadWitness existing{};
    {
        auto row = read_paged_primary_row(file, table, Value{key}, kSqlMutationPointReadLimits, &existing);
        if (!row) {
            return std::unexpected(std::move(row.error()));
        }
        if (expected_row && (!*row || existing.row_id != *expected_row)) {
            return paged::page_error(ErrorCode::corruption, "paged key differs from the SQL RowId");
        }
        if (!*row) {
            return std::nullopt;
        }
    }
    if (existing.table.consolidated_rows != 0) {
        return paged::page_error(ErrorCode::unsupported, "paged point erasure needs a row-only owner");
    }

    const PagedCatalogPageReader reader = [&file](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> bytes) {
        return file.read_page(ref, kind, bytes);
    };
    auto plan = stage_checked_point_erase(file, *base, *roots, table, existing, Value{key}, reader);
    if (!plan) {
        return std::unexpected(std::move(plan.error()));
    }
    if (!*plan) {
        return std::nullopt;
    }
    return PagedCatalogCommitPlan(file, *base, (**plan).target, std::move((**plan).images));
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged primary erase plan");
}

/// Copy the exact matched row and both ancestor paths, keeping its primary index immutable.
Result<std::optional<PagedCatalogCommitPlan>>
plan_catalog_primary_update(paged::File& file, std::string_view table, const Table& before,
                            const Table& after, std::size_t ordinal) try {
    const bool consolidated = static_cast<bool>(before.base);
    if (consolidated != static_cast<bool>(after.base) ||
        before.columns.size() > kMaxPagedPrimaryPointColumns) {
        return std::nullopt;
    }
    if (consolidated && (!before.delta.empty() || !after.delta.empty() ||
                         !std::ranges::all_of(before.columns, ColumnSegment::stores_dense_bigints))) {
        return std::nullopt;
    }
    std::optional<std::size_t> key_column;
    if (consolidated) {
        key_column = before.base->ordered_bigint_primary;
    } else if (before.memory_primary_key) {
        key_column = before.memory_primary_key->column;
    }
    if (!key_column || *key_column >= before.columns.size() ||
        before.columns[*key_column].type != SqlType::bigint || !before.columns[*key_column].primary_key) {
        return std::nullopt;
    }
    const auto rows = consolidated ? before.base->row_count : before.delta.size();
    const auto after_rows = consolidated ? after.base->row_count : after.delta.size();
    if (!before.row_ids.active() || !after.row_ids.active() || ordinal >= rows || rows != after_rows ||
        before.row_ids.size() != rows || after.row_ids.size() != rows ||
        before.row_ids.high_water() != after.row_ids.high_water() ||
        before.columns.size() != after.columns.size() || &before.columns[0] != &after.columns[0] ||
        before.storage != after.storage) {
        return paged::page_error(ErrorCode::invalid_argument, "invalid staged paged point update");
    }
    if (consolidated) {
        const auto width = before.columns.size();
        if (before.base->bigint_column_slots() != width || after.base->bigint_column_slots() != width ||
            after.base->ordered_bigint_primary != key_column) {
            return paged::page_error(ErrorCode::invalid_argument, "invalid staged paged column owner");
        }
        for (std::size_t column = 0; column < width; ++column) {
            if (before.base->bigint_cells(column).size() != rows ||
                after.base->bigint_cells(column).size() != rows) {
                return paged::page_error(ErrorCode::invalid_argument, "invalid staged paged column extent");
            }
        }
        if (before.base->bigint_cells(*key_column).data() != after.base->bigint_cells(*key_column).data()) {
            return paged::page_error(ErrorCode::invalid_argument, "paged point update changed its key owner");
        }
    }
    const auto row_id = before.row_ids.id_at(ordinal);
    const auto key_at = [ordinal, column = *key_column](const Table& owner) {
        return owner.base ? owner.base->bigint_cell_at(ordinal, column)
                          : owner.delta.bigint_cell_at(ordinal, column);
    };
    const auto key = key_at(before);
    if (after.row_ids.id_at(ordinal) != row_id || key_at(after) != key) {
        return paged::page_error(ErrorCode::invalid_argument, "paged point update changed its key or RowId");
    }
    const auto prior = encode_inline_point_row(before, ordinal);
    if (!prior) {
        return std::unexpected(prior.error());
    }
    if (!*prior) {
        return std::nullopt;
    }
    const auto replacement = encode_inline_point_row(after, ordinal);
    if (!replacement) {
        return std::unexpected(replacement.error());
    }
    if (!*replacement) {
        return std::nullopt;
    }

    const auto base = file.anchor();
    if (!base) {
        return std::unexpected(base.error());
    }
    const auto roots = file.root_set();
    if (!roots) {
        return std::unexpected(roots.error());
    }
    if (!roots->reusable.is_null() || !roots->retirement.is_null()) {
        return paged::page_error(ErrorCode::unsupported, "paged point update needs an append-only owner");
    }
    PagedPrimaryReadWitness existing{};
    const auto found =
        read_paged_primary_row(file, table, Value{key}, kSqlMutationPointReadLimits, &existing, **prior);
    if (!found) {
        return std::unexpected(found.error());
    }
    if (!*found || existing.row_id != row_id || existing.table.revision != before.revision ||
        existing.table.row_id_high_water != before.row_ids.high_water() ||
        existing.table.requested_layout != before.storage ||
        existing.table.consolidated_rows != (consolidated ? rows : 0) ||
        existing.index.key_column != *key_column || existing.name_pages == 0 ||
        existing.directory_pages == 0) {
        return paged::page_error(ErrorCode::corruption, "paged point update binding differs from SQL");
    }

    const PagedCatalogPageReader reader = [&file](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> output) -> Result<void> {
        const auto page = file.pin_page(ref, kind);
        if (!page) {
            return std::unexpected(page.error());
        }
        std::ranges::copy(page->bytes(), output.begin());
        return {};
    };
    auto plan = stage_checked_point_update(file, *base, *roots, table, existing, **replacement, reader);
    if (!plan) {
        return std::unexpected(std::move(plan.error()));
    }
    return PagedCatalogCommitPlan(file, *base, plan->target, std::move(plan->images));
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged primary update plan");
}

/// Preserve the original graphs and append their one checked successor row.
Result<std::optional<PagedCatalogCommitPlan>> plan_catalog_primary_append(paged::File& file,
                                                                          std::string_view table,
                                                                          const Table& before,
                                                                          const Table& after) try {
    const auto* ordered = checked_ordered_memory_primary_key(before);
    const auto* successor = checked_ordered_memory_primary_key(after);
    const auto width = before.columns.size();
    const auto rows = before.delta.size();
    if (before.base || after.base || !before.delta.stores_bigints() || !after.delta.stores_bigints() ||
        !ordered || !successor || ordered->column != successor->column || rows == 0 ||
        width > kMaxPagedPrimaryPointColumns || before.columns[ordered->column].type != SqlType::bigint) {
        return std::nullopt;
    }
    if (after.delta.size() != rows + 1 || before.row_ids.size() != rows ||
        after.row_ids.size() != after.delta.size() ||
        after.row_ids.high_water() <= before.row_ids.high_water() ||
        after.row_ids.high_water() - before.row_ids.high_water() != 1 || after.columns.size() != width ||
        &after.columns[0] != &before.columns[0] || after.storage != before.storage) {
        return paged::page_error(ErrorCode::invalid_argument, "invalid staged paged point append");
    }
    const auto prior_key = before.delta.bigint_cell_at(rows - 1, ordered->column);
    const auto key = after.delta.bigint_cell_at(rows, ordered->column);
    const auto row_id = after.row_ids.id_at(rows);
    if (key <= prior_key || row_id != after.row_ids.high_water()) {
        return paged::page_error(ErrorCode::invalid_argument, "paged append exceeds its SQL witness");
    }

    const auto base = file.anchor();
    if (!base) {
        return std::unexpected(base.error());
    }
    const auto roots = file.root_set();
    if (!roots) {
        return std::unexpected(roots.error());
    }
    if (!roots->reusable.is_null() || !roots->retirement.is_null()) {
        return std::nullopt;
    }
    std::array<paged::PageRef, kSparseAppendImages> destinations;
    const auto reusable_root = select_root_destination(file, *base, *roots, kSparseAppendImages, 5);
    const auto tail = reserve_sparse_tail(destinations, *base, file.limits(), kSparseAppendImages,
                                          reusable_root.has_value());
    if (!tail) {
        return std::nullopt;
    }
    const auto prior = paged::encode_inline_bigint_row(before.delta.bigints_at(rows - 1));
    if (!prior) {
        return std::unexpected(prior.error());
    }
    PagedPrimaryReadWitness existing{};
    const auto found =
        read_paged_primary_row(file, table, Value{prior_key}, kSqlMutationPointReadLimits, &existing, *prior);
    if (!found) {
        return std::unexpected(found.error());
    }
    if (!*found || existing.row_id != before.row_ids.id_at(rows - 1) ||
        existing.table.revision != before.revision ||
        existing.table.row_id_high_water != before.row_ids.high_water() ||
        existing.table.requested_layout != before.storage || existing.table.consolidated_rows != 0 ||
        existing.index.key_column != ordered->column || existing.name_pages == 0 ||
        existing.name_pages >= kSparseCatalogImages) {
        return paged::page_error(ErrorCode::corruption, "paged point append binding differs from SQL");
    }
    const auto encoded = paged::encode_inline_bigint_row(after.delta.bigints_at(rows));
    if (!encoded) {
        return std::unexpected(encoded.error());
    }
    const PagedCatalogPageReader reader = [&file](paged::PageRef ref, paged::PageKind kind,
                                                  std::span<std::byte> bytes) {
        return file.read_page(ref, kind, bytes);
    };
    auto plan = stage_checked_point_append(*base, *roots, table, existing, key, row_id, *encoded, *tail,
                                           reusable_root, file.limits().deferred_frame_limit(), reader);
    if (!plan) {
        return std::unexpected(std::move(plan.error()));
    }
    if (!*plan) {
        return std::nullopt;
    }
    return PagedCatalogCommitPlan(file, *base, (**plan).target, std::move((**plan).images));
} catch (const std::bad_alloc&) {

    return paged::page_error(ErrorCode::limit, "cannot allocate paged primary append plan");
}

/// Keep candidate images private until the file acknowledges its WAL commit.
Result<void> PagedCatalogCommitPlan::publish_checked(paged::File& file, const PagedCatalogCommitPlan& plan,
                                                     paged::StagedPageImages* consuming,
                                                     PagedTableBindingCache* bindings,
                                                     std::unique_lock<std::shared_mutex>* read_gate) {
    if (plan.owner_ != &file || plan.page_count() == 0) {
        return paged::page_error(ErrorCode::invalid_argument, "paged catalog plan owner differs");
    }
    auto base = file.anchor();
    if (!base) {
        return std::unexpected(std::move(base.error()));
    }
    if (*base != plan.base_) {
        return paged::page_error(ErrorCode::conflict, "paged catalog plan base changed");
    }
    assert(!consuming || consuming == std::get_if<paged::StagedPageImages>(&plan.images_));
    // A weak reference cannot change credit or predecessor-root admission during transport.
    std::weak_ptr<const paged::RootEpoch> prior;
    if (bindings && plan.direct_mutation_ && read_gate && read_gate->owns_lock()) {
        const auto& current = file.published_epoch_for_writer();
        if (current && current->anchor() == plan.base_ && file.owns_epoch_owner(current)) {
            prior = current;
        }
    }
    auto committed =
        consuming
            ? file.commit(plan.target_, std::move(*consuming), read_gate)
            : std::visit([&](const auto& source) { return file.commit(plan.target_, source, read_gate); },
                         plan.images_);
    if (committed && bindings) {
        const auto& owner = file.published_epoch_for_writer();
        if (owner && owner->anchor() == plan.target_ && file.owns_epoch_owner(owner)) {
            if (plan.direct_mutation_ && read_gate && read_gate->owns_lock()) {
                bindings->retain_unmodified_gaps(prior.lock(), owner, plan.direct_mutation_->table_id);
            }
            bindings->publish_constructions(owner, plan.constructions(), plan.pair_constructions());
        }
    }
    return committed;
}

Result<void> publish_paged_catalog(paged::File& file, const PagedCatalogCommitPlan& plan,
                                   PagedTableBindingCache* bindings,
                                   std::unique_lock<std::shared_mutex>* read_gate) {
    return PagedCatalogCommitPlan::publish_checked(file, plan, nullptr, bindings, read_gate);
}

Result<void> publish_paged_catalog(paged::File& file, PagedCatalogCommitPlan&& plan,
                                   PagedTableBindingCache* bindings,
                                   std::unique_lock<std::shared_mutex>* read_gate) {
    return PagedCatalogCommitPlan::publish_checked(
        file, plan, std::get_if<paged::StagedPageImages>(&plan.images_), bindings, read_gate);
}

} // namespace glifistore::detail
