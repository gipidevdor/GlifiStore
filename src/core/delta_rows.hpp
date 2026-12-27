// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/deletion_boundaries.hpp"
#include "core/packed_bigint_storage.hpp"
#include "core/table_columns.hpp"
#include "glifistore/types.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <bitset>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore::detail {

// Catalog owners serialize edits and retain their lifetime during every borrow.
class DeltaRows {
    struct Block;
    struct Directory;

  public:
    static constexpr std::size_t kRowsPerBlock = 64;

    enum class Format { values, bigints };

    DeltaRows() noexcept = default;

    /// Starts an empty delta owner in the selected cell representation.
    explicit DeltaRows(Format format) noexcept : format_(format) {}

    /// Installs the supplied rows through the checked append path.
    explicit DeltaRows(std::vector<Row> rows, Format format = Format::values) : format_(format) {
        append(rows);
    }

    /// Shares the row directory and freezes it against further in-place modification.
    DeltaRows(const DeltaRows& source) noexcept : directory_(source.directory_), format_(source.format_) {
        if (directory_) {
            // An owner transfer synchronizes separately. This flag only forbids further edits.
            directory_->frozen.store(true, std::memory_order_relaxed);
        }
    }

    /// Transfers shared ownership through a frozen copy of the source directory.
    DeltaRows& operator=(const DeltaRows& source) noexcept {
        if (this != &source) {
            DeltaRows copy(source);
            *this = std::move(copy);
        }
        return *this;
    }

    DeltaRows(DeltaRows&&) noexcept = default;
    DeltaRows& operator=(DeltaRows&&) noexcept = default;

    /// Admits packed storage when every column contains a non-null BIGINT.
    [[nodiscard]] static Format format_for_schema(std::span<const Column> columns) noexcept {
        return !columns.empty() && std::ranges::all_of(columns,
                                                       [](const Column& column) {
                                                           return column.type == SqlType::bigint &&
                                                                  !column.nullable;
                                                       })
                   ? Format::bigints
                   : Format::values;
    }

    /// Reports the cell representation selected for this row owner.
    [[nodiscard]] Format format() const noexcept {
        return format_;
    }

    /// Tests whether blocks contain native BIGINT cells.
    [[nodiscard]] bool stores_bigints() const noexcept {
        return format_ == Format::bigints;
    }

    /// Reports the logical row extent of the shared directory.
    [[nodiscard]] std::size_t size() const noexcept {
        return directory_ ? directory_->size : 0;
    }

    /// Reports the stored row extent, including logically masked slots.
    [[nodiscard]] std::size_t physical_row_count() const noexcept {
        return directory_ ? directory_->physical_size() : 0;
    }

    /// Tests whether the owner contains any logical rows.
    [[nodiscard]] bool empty() const noexcept {
        return size() == 0;
    }

    /// Generic row access requires Value-mode storage.
    [[nodiscard]] std::span<const Value> operator[](std::size_t index) const noexcept {
        assert(!stores_bigints() && index < size());
        return directory_->row_at<Value>(directory_->physical_row(index));
    }

    /// Borrows one row from its native integer block.
    [[nodiscard]] std::span<const std::int64_t> bigints_at(std::size_t index) const noexcept {
        assert(stores_bigints() && index < size());
        return directory_->row_at<std::int64_t>(directory_->physical_row(index));
    }

    /// Borrow an admitted non-null BIGINT from either representation while the row owner stays stable.
    [[nodiscard]] const std::int64_t& bigint_cell_at(std::size_t row, std::size_t column) const noexcept {
        return stores_bigints() ? bigints_at(row)[column] : std::get<std::int64_t>((*this)[row][column]);
    }

    /// Borrow a BIGINT at a physical ordinal already proved to represent a live key.
    [[nodiscard]] const std::int64_t& bigint_physical_key(std::size_t row,
                                                          std::size_t column) const noexcept {
        assert(row < physical_row_count() && column < directory_->layout.width);
        return stores_bigints() ? directory_->row_at<std::int64_t>(row)[column]
                                : std::get<std::int64_t>(directory_->row_at<Value>(row)[column]);
    }

    /// Borrow a boxed key whose physical ordinal the index already proved live.
    [[nodiscard]] const Value& boxed_physical_key(std::size_t row, std::size_t column) const noexcept {
        assert(!stores_bigints() && row < physical_row_count() && column < directory_->layout.width);
        return directory_->row_at<Value>(row)[column];
    }

    /// Borrow the remaining logical rows in the integer block that contains index.
    [[nodiscard]] std::span<const std::int64_t> bigint_block_at(std::size_t index) const noexcept {
        assert(stores_bigints() && index < size());
        const auto [physical, available] = directory_->block_run(index);
        const auto& layout = directory_->layout;
        const auto cells = directory_->block_at(layout.block(physical)).view<std::int64_t>();
        return cells.subspan(layout.offset(physical), available * layout.width);
    }

    /// In integer mode, the returned reference is valid until the caller reuses scratch.
    [[nodiscard]] const Value& read_cell(std::size_t row, std::size_t column, Value& scratch) const noexcept {
        if (stores_bigints()) {
            scratch = bigints_at(row)[column];
            return scratch;
        }
        return (*this)[row][column];
    }

    /// Copies one logical row and boxes native BIGINT cells when needed.
    void copy_row(std::size_t index, std::vector<Value>& output) const {
        if (stores_bigints()) {
            const auto integers = bigints_at(index);
            output.clear();
            output.reserve(integers.size());
            for (const auto value : integers) {
                output.emplace_back(value);
            }
        } else {
            const auto cells = (*this)[index];
            output.assign(cells.begin(), cells.end());
        }
    }

    /// A row or range borrow ends before the owner is edited or moved.
    [[nodiscard]] auto view() const& noexcept {
        return std::views::iota(std::size_t{0}, size()) |
               std::views::transform([this](std::size_t index) { return (*this)[index]; });
    }

    auto view() const&& = delete;

    /// The returned cells are private to this owner and cannot outlive its next edit or transfer.
    [[nodiscard]] std::span<Value> mutable_at(std::size_t index) {
        assert(!stores_bigints() && index < size());
        const auto physical = directory_->physical_row(index);
        return detach_row(physical).writable_row<Value>(physical);
    }

    /// Borrow writable signed cells after detaching the resolved physical block.
    [[nodiscard]] std::span<std::int64_t> mutable_bigints_at(std::size_t index) {
        assert(stores_bigints() && index < size());
        const auto physical = directory_->physical_row(index);
        return detach_row(physical).writable_row<std::int64_t>(physical);
    }

    /// Admit a bounded deletion in either row representation.
    [[nodiscard]] bool can_erase_one() const noexcept {
        return !empty() && (size() == 1 || (directory_->gap_count() < directory_->layout.rows() &&
                                            std::in_range<std::uint32_t>(directory_->physical_size() - 1)));
    }

    /// Prepare the gap before masking a scalar row or releasing TEXT in a private block.
    [[nodiscard]] bool erase_one(std::size_t index) {
        if (index >= size() || !can_erase_one()) {
            return false;
        }
        if (size() == 1) {
            clear();
            return true;
        }

        const auto physical = directory_->physical_row(index);
        const auto boundary = static_cast<std::uint32_t>(index);
        auto next = directory_->prepare_deletion_gaps(boundary);

        auto* target = directory_.get();
        if (!stores_bigints() && std::ranges::any_of(target->row_at<Value>(physical), [](const Value& cell) {
                return std::holds_alternative<std::string>(cell);
            })) {
            bool cleared_in_copy = false;
            target = &detach_row(physical, [physical, &cleared_in_copy](const Block& block, Layout layout) {
                auto copied =
                    copy_boxed_block(block, layout, physical, [](std::size_t) noexcept { return true; });
                cleared_in_copy = true;
                return copied;
            });
            static_assert(std::is_nothrow_assignable_v<Value&, std::monostate>);
            if (!cleared_in_copy) {
                for (auto& cell : target->writable_row<Value>(physical)) {
                    cell = std::monostate{};
                }
            }
        } else if (auto detached = detach_directory(target->layout, target->sections.size())) {
            directory_ = std::move(detached);
            target = directory_.get();
        }
        target->first_gap = next ? next->front() : boundary;
        target->deletions = std::move(next);
        --target->size;
        return true;
    }

    /// Bound assignments are staged before this call and all target ordinals are in bounds.
    void update_row(std::size_t index, std::span<const std::size_t> columns, std::span<Value> replacements) {
        assert(columns.size() == replacements.size());
        if (stores_bigints()) {
            check_bigints(replacements);
            const auto cells = mutable_bigints_at(index);
            for (std::size_t i = 0; i < columns.size(); ++i) {
                cells[columns[i]] = std::get<std::int64_t>(replacements[i]);
            }
        } else {
            update_boxed_row(
                index, columns.size(), [columns](std::size_t i) noexcept { return columns[i]; },
                [replacements](std::size_t i) noexcept -> Value& { return replacements[i]; });
        }
    }

    /// Move admitted replacements after detachment, without copying overwritten owning cells.
    template <typename ColumnAt, typename ReplacementAt>
        requires(std::is_nothrow_invocable_r_v<std::size_t, const ColumnAt&, std::size_t> &&
                 std::is_nothrow_invocable_r_v<Value&, const ReplacementAt&, std::size_t>)
    void update_boxed_row(std::size_t index, std::size_t count, const ColumnAt& column_at,
                          const ReplacementAt& replacement_at) {
        assert(!stores_bigints() && index < size());
        const auto physical = directory_->physical_row(index);
        Directory& target = detach_row(physical, [&](const Block& block, Layout layout) {
            const auto cells = std::span{std::get<std::vector<Value>>(block.cells)}.subspan(
                layout.offset(physical), layout.width);
            const auto edits = std::views::iota(std::size_t{0}, count);
            // A plain block copy is cheaper for assignments that supersede only small cells.
            if (layout.width > kMaxColumns || std::ranges::none_of(edits, [&](std::size_t edit) {
                    const auto* text = std::get_if<std::string>(&cells[column_at(edit)]);
                    return text && text->size() >= sizeof(std::string);
                })) {
                return std::make_shared<Block>(block);
            }

            std::bitset<kMaxColumns> excluded;
            for (const auto edit : edits) {
                excluded[column_at(edit)] = true;
            }
            return copy_boxed_block(block, layout, physical, [&excluded](std::size_t column) noexcept {
                return std::as_const(excluded)[column];
            });
        });
        const auto cells = target.writable_row<Value>(physical);
        static_assert(std::is_nothrow_move_assignable_v<Value>);
        for (std::size_t i = 0; i < count; ++i) {
            cells[column_at(i)] = std::move(replacement_at(i));
        }
    }

    /// Reserve section references only. Child nodes are allocated when populated.
    void reserve(std::size_t rows, std::size_t width) {
        const auto layout = layout_for(width);
        const auto gaps = directory_ ? directory_->gap_count() : 0;
        if (rows > std::numeric_limits<std::size_t>::max() - gaps) {
            throw std::length_error("delta row count overflow");
        }
        const auto required = section_count(group_count(layout.block_count(rows + gaps)));
        if (required == 0 || (directory_ && required <= directory_->sections.capacity())) {
            return;
        }
        if (auto detached = detach_directory(layout, required)) {
            directory_ = std::move(detached);
        } else {
            directory_->sections.reserve(required);
        }
    }

    /// Appends one owning row through the batch append path.
    void push_back(Row row) {
        append(std::span<Row>(&row, 1));
    }

    /// Consume detached row values only after successful allocation and block preparation.
    void append(std::span<Row> rows) {
        if (rows.empty()) {
            return;
        }
        const auto layout = layout_for(rows.front().values.size());
        if (!std::ranges::all_of(rows,
                                 [layout](const Row& row) { return row.values.size() == layout.width; })) {
            throw std::invalid_argument("inconsistent delta row width");
        }
        if (stores_bigints()) {
            for (const auto& row : rows) {
                check_bigints(row.values);
            }
        }
        auto& target = prepare_append(rows.size(), layout);
        auto ordinal = target.physical_size();
        for (auto& row : rows) {
            if (stores_bigints()) {
                const auto integers = target.writable_row<std::int64_t>(ordinal);
                std::ranges::transform(row.values, integers.begin(),
                                       [](const Value& value) { return std::get<std::int64_t>(value); });
            } else {
                std::ranges::move(row.values, target.writable_row<Value>(ordinal).begin());
            }
            row.values.clear();
            ++ordinal;
        }
        target.size += rows.size();
    }

    /// Copy flat integers into the selected row format after all allocation succeeds.
    void append_bigints(std::span<const std::int64_t> cells, std::size_t width) {
        append_bigint_cells(cells, width);
    }

    /// Copy the exact BIGINT arguments admitted by the synchronous append planner.
    void append_checked_bigints(std::span<const Value> cells, std::size_t width) {
        append_bigint_cells(cells, width);
    }

    /// Move admitted schema-order boxed cells after all destination allocation succeeds.
    void append_checked_values(std::span<Value> cells, std::size_t width) {
        static_assert(std::is_nothrow_move_assignable_v<Value>);
        assert(!stores_bigints() && width != 0 && cells.size() % width == 0);
        if (cells.empty()) {
            return;
        }
        const auto count = cells.size() / width;
        auto& target = prepare_append(count, layout_for(width));
        auto row = target.physical_size();
        while (!cells.empty()) {
            const auto destination = target.writable_block_tail<Value>(row);
            const auto moved = std::min(destination.size(), cells.size());
            std::ranges::move(cells.first(moved), destination.begin());
            cells = cells.subspan(moved);
            row += moved / width;
        }
        target.size += count;
    }

    /// A private decoder fills this slot in schema order and discards the table on failure.
    /// Cell addresses stay valid across decoder appends while the table remains exclusively owned.
    [[nodiscard]] std::span<Value> append_empty_row(std::size_t width) {
        return append_decode_row<Value>(width);
    }

    /// Reserves one writable packed row for catalog decoding.
    [[nodiscard]] std::span<std::int64_t> append_bigints_row(std::size_t width) {
        return append_decode_row<std::int64_t>(width);
    }

    /// Begin the next aligned block in an exclusively owned decoder directory
    /// whose section references were reserved for all admitted rows.
    [[nodiscard]] std::span<Value> append_empty_block(std::size_t remaining_rows, std::size_t width) {
        return append_decode_block<Value>(remaining_rows, width);
    }

    /// Reserves the next aligned packed block for catalog decoding.
    [[nodiscard]] std::span<std::int64_t> append_bigints_block(std::size_t remaining_rows,
                                                               std::size_t width) {
        return append_decode_block<std::int64_t>(remaining_rows, width);
    }

    /// Borrows unadmitted slots in one exclusively owned recovery block.
    /// Drop the cursor before another operation on the delta or releasing its owner.
    class BigintRecoveryTail {
      public:
        BigintRecoveryTail() = default;
        BigintRecoveryTail(const BigintRecoveryTail&) = delete;
        BigintRecoveryTail& operator=(const BigintRecoveryTail&) = delete;

        [[nodiscard]] std::span<std::int64_t> next_row() const noexcept {
            return cells_.empty() ? std::span<std::int64_t>{} : cells_.first(width_);
        }

        /// Prepare storage after the boundary row has passed its ordinary checks.
        void refill(DeltaRows& owner, std::size_t width) {
            assert(cells_.empty() && owner.stores_bigints());
            auto& target = owner.prepare_append(1, owner.layout_for(width));
            assert(target.first_gap == kNoDeletionGap && !target.frozen.load(std::memory_order_relaxed));
            cells_ = target.writable_block_tail<std::int64_t>(target.size);
            width_ = width;
            directory_ = std::addressof(target);
        }

        /// Expose one complete, validated slot to the private row owner.
        void settle_row() noexcept {
            assert(directory_ && !cells_.empty() && !directory_->frozen.load(std::memory_order_relaxed));
            ++directory_->size;
            cells_ = cells_.subspan(width_);
        }

        void reset() noexcept {
            cells_ = {};
            directory_ = nullptr;
        }

      private:
        std::span<std::int64_t> cells_;
        std::size_t width_{};
        Directory* directory_{};
    };

    /// Releases this owner's reference to its row directory.
    void clear() noexcept {
        directory_.reset();
    }

  private:
    /// Prepares one private row and returns its writable cell span.
    template <typename Cell> [[nodiscard]] std::span<Cell> append_decode_row(std::size_t width) {
        assert((stores_bigints() == std::same_as<Cell, std::int64_t>));
        auto& target = prepare_append(1, layout_for(width));
        const auto physical = target.physical_size();
        ++target.size;
        return target.writable_row<Cell>(physical);
    }

    /// Prepares an aligned decoder block before attaching its newly allocated owners.
    template <typename Cell>
    [[nodiscard]] std::span<Cell> append_decode_block(std::size_t remaining_rows, std::size_t width) {
        assert((stores_bigints() == std::same_as<Cell, std::int64_t>) && remaining_rows != 0);
        assert(directory_ && !directory_->frozen.load(std::memory_order_relaxed));
        auto& target = *directory_;
        assert(target.first_gap == kNoDeletionGap);
        const auto layout = target.layout;
        assert(layout.width == width && layout.slot(target.size) == 0);
        const auto rows = std::min(remaining_rows, layout.rows());
        assert(rows <= std::numeric_limits<std::size_t>::max() - target.size);
        // A complete native block will be consumed entirely by the private decoder or discarded.
        const bool overwrite = std::same_as<Cell, std::int64_t> && rows == layout.rows();
        auto slab = target.slab;
        auto block_owner = prepare_block(layout, format_, layout.block(target.size), slab, overwrite);
        const auto cells = block_owner->view<Cell>().first(rows * width);
        attach_decode_block(target, std::move(block_owner), rows);
        target.slab = std::move(slab);
        return cells;
    }

    /// Prepares missing directory nodes, then attaches the next aligned block and its row extent.
    static void attach_decode_block(Directory& target, std::shared_ptr<Block> block_owner, std::size_t rows) {
        const auto block = target.layout.block(target.size);
        const auto group = block / kBlocksPerGroup;
        const auto section = group / kGroupsPerSection;
        auto group_owner = block % kBlocksPerGroup == 0 ? std::make_shared<Group>() : nullptr;
        auto section_owner = section == target.sections.size() ? std::make_shared<Section>() : nullptr;

        if (section_owner) {
            assert(section < target.sections.capacity() && group_owner);
            target.sections.push_back({std::move(section_owner), true});
        }
        if (group_owner) {
            target.attach_group(group, std::move(group_owner));
        }
        target.attach_block(block, std::move(block_owner));
        target.size += rows;
    }

    static constexpr std::size_t kBlocksPerGroup = 32;
    static constexpr std::size_t kGroupsPerSection = 8;
    static constexpr std::size_t kMaxCellsPerBlock = 512;
    static constexpr std::size_t kBlocksPerSlab = 16;
    static constexpr std::size_t kMinimumSlabBytes = 32 * 1024;
    static_assert(kBlocksPerSlab * kMaxCellsPerBlock <= platform::kPackedBigintSlabCells);
    static constexpr std::size_t kNoDeletionGap = std::numeric_limits<std::size_t>::max();
    using DeletionGaps = std::vector<std::uint32_t>;

    struct Layout {
        std::size_t width;
        int shift;

        /// Derives the power-of-two row count of a block from its geometry.
        [[nodiscard]] std::size_t rows() const noexcept {
            return std::size_t{1} << shift;
        }

        /// Maps a logical row ordinal to its block index.
        [[nodiscard]] std::size_t block(std::size_t ordinal) const noexcept {
            return ordinal >> shift;
        }

        /// Masks a logical ordinal to obtain its slot within the block.
        [[nodiscard]] std::size_t slot(std::size_t ordinal) const noexcept {
            return ordinal & (rows() - 1);
        }

        /// Converts an ordinal's block-local slot to its cell offset.
        [[nodiscard]] std::size_t offset(std::size_t ordinal) const noexcept {
            return slot(ordinal) * width;
        }

        /// Rounds the logical row count up to the number of occupied blocks.
        [[nodiscard]] std::size_t block_count(std::size_t count) const noexcept {
            return block(count) + (slot(count) != 0 ? 1U : 0U);
        }
    };

    class NativeCells {
        struct Release {
            std::shared_ptr<std::int64_t[]> slab{};

            /// Supply the implicit deleter conversion required by unique_ptr's converting move.
            // NOLINTNEXTLINE(google-explicit-constructor)
            Release(std::default_delete<std::int64_t[]>) noexcept {}

            /// Retain the shared mapping that owns the borrowed slot address.
            explicit Release(std::shared_ptr<std::int64_t[]> owner) noexcept : slab(std::move(owner)) {}

            /// An ordinary array owns its words directly. A mapped slot releases its slab owner.
            void operator()(std::int64_t* words) const noexcept {
                if (!slab) {
                    std::default_delete<std::int64_t[]>{}(words);
                }
            }
        };

        using Words = std::unique_ptr<std::int64_t[], Release>;

        /// Preserve the slot address when moving its slab owner into the deleter.
        [[nodiscard]] static Words claim(std::shared_ptr<std::int64_t[]>&& words) noexcept {
            auto* const start = words.get();
            return Words{start, Release{std::move(words)}};
        }

      public:
        /// Allocate live signed objects, initializing spare slots in the ordinary mode.
        NativeCells(std::size_t count, bool overwrite)
            : words_(overwrite ? std::make_unique_for_overwrite<std::int64_t[]>(count)
                               : std::make_unique<std::int64_t[]>(count)),
              count_(count) {}

        /// Own this mapping slot and initialize it before any partial block use.
        NativeCells(std::shared_ptr<std::int64_t[]> words, std::size_t count, bool overwrite) noexcept
            : words_(claim(std::move(words))), count_(count) {
            if (!overwrite) {
                std::ranges::fill(view(), std::int64_t{0});
            }
        }

        /// Copy an admitted native block directly into its detached owner.
        NativeCells(const NativeCells& source) : NativeCells(source.count_, true) {
            std::ranges::copy(source.view(), words_.get());
        }

        NativeCells(NativeCells&&) noexcept = default;

        /// Borrow the allocated cells while this exclusive owner stays in place.
        [[nodiscard]] std::span<std::int64_t> view() noexcept {
            return {words_.get(), count_};
        }

        /// Borrow the allocated cells through a read-only owner.
        [[nodiscard]] std::span<const std::int64_t> view() const noexcept {
            return {words_.get(), count_};
        }

      private:
        Words words_;
        std::size_t count_;
    };

    struct Block {
        using Cells = std::variant<std::vector<Value>, NativeCells>;

        /// Allocates a full block using the selected cell representation.
        Block(Layout layout, Format format, bool overwrite = false)
            : cells(format == Format::bigints
                        ? Cells(std::in_place_type<NativeCells>, layout.rows() * layout.width, overwrite)
                        : Cells(std::in_place_type<std::vector<Value>>, layout.rows() * layout.width)) {}

        /// Own a complete boxed block whose cells have already been constructed.
        explicit Block(std::vector<Value>&& values) noexcept
            : cells(std::in_place_type<std::vector<Value>>, std::move(values)) {}

        /// Attach a checked slot to a native block while keeping its backing alive.
        Block(std::shared_ptr<std::int64_t[]> words, std::size_t count, bool overwrite) noexcept
            : cells(std::in_place_type<NativeCells>, std::move(words), count, overwrite) {}

        /// Borrow one typed block without converting or copying any cells.
        template <typename Cell, typename Self>
        [[nodiscard]] std::span<std::conditional_t<std::is_const_v<Self>, const Cell, Cell>>
        view(this Self& block) noexcept {
            if constexpr (std::same_as<Cell, std::int64_t>) {
                return std::get<NativeCells>(block.cells).view();
            } else {
                return std::span{std::get<std::vector<Value>>(block.cells)};
            }
        }

        Cells cells;
    };

    struct PackedSlab {
        std::shared_ptr<std::int64_t[]> words;
        std::size_t used = kBlocksPerSlab;
    };

    /// Stage a fresh block, assigning a bounded native slot only for substantial packed extents.
    [[nodiscard]] static std::shared_ptr<Block> prepare_block(Layout layout, Format format, std::size_t index,
                                                              PackedSlab& slab, bool overwrite = false) {
        constexpr auto kMinimumCells = kMinimumSlabBytes / (kBlocksPerSlab * sizeof(std::int64_t));
        const auto cells = layout.rows() * layout.width;
        if (format != Format::bigints || index < kBlocksPerGroup || cells < kMinimumCells ||
            cells > kMaxCellsPerBlock) {
            return std::make_shared<Block>(layout, format, overwrite);
        }
        if (slab.used == kBlocksPerSlab) {
            slab.words = platform::map_packed_bigint_cells(kBlocksPerSlab * cells);
            slab.used = 0;
        }
        const auto slot = slab.used++;
        if (!slab.words) {
            // Amortize a refused native mapping over the same bounded number of blocks.
            return std::make_shared<Block>(layout, format, overwrite);
        }
        auto* const start = slab.words.get() + slot * cells;
        return std::make_shared<Block>(std::shared_ptr<std::int64_t[]>(slab.words, start), cells, overwrite);
    }

    template <typename Child, std::size_t Count, std::unsigned_integral Mask>
        requires(Count > 0 && Count <= std::numeric_limits<Mask>::digits)
    struct ChildSlots {
        /// Reads the local ownership bit for a child slot.
        [[nodiscard]] bool editable(std::size_t index) const noexcept {
            return (editable_bits & bit(index)) != 0;
        }

        /// Installs a child owner and marks the slot writable by this directory.
        void attach(std::size_t index, std::shared_ptr<Child> child) noexcept {
            children[index] = std::move(child);
            editable_bits |= bit(index);
        }

        std::array<std::shared_ptr<Child>, Count> children;

      private:
        /// Builds the ownership bit mask for a checked slot index.
        [[nodiscard]] static Mask bit(std::size_t index) noexcept {
            assert(index < Count);
            return static_cast<Mask>(Mask{1} << index);
        }

        Mask editable_bits = 0;
    };

    using Group = ChildSlots<Block, kBlocksPerGroup, std::uint32_t>;
    using Section = ChildSlots<Group, kGroupsPerSection, std::uint8_t>;

    struct SectionSlot {
        std::shared_ptr<Section> section;
        bool editable;
    };

    struct Directory {
        /// Fixes the block geometry for this row directory.
        explicit Directory(Layout geometry) noexcept : layout(geometry) {}

        /// Allocate a successor p[i] - i map only when adding a second or later gap.
        [[nodiscard]] std::shared_ptr<const DeletionGaps>
        prepare_deletion_gaps(std::uint32_t boundary) const {
            if (first_gap == kNoDeletionGap) {
                return {};
            }
            const auto prior_inline = static_cast<std::uint32_t>(first_gap);
            const auto prior = deletions ? std::span<const std::uint32_t>{*deletions}
                                         : std::span<const std::uint32_t>{&prior_inline, 1};
            const auto split = first_deletion_after(prior, boundary);
            auto next = std::make_shared<DeletionGaps>();
            next->reserve(prior.size() + 1);
            next->insert(next->end(), prior.begin(), split);
            next->push_back(boundary);
            // All later physical gaps have one fewer live row before them.
            for (const auto later : std::ranges::subrange(split, prior.end())) {
                next->push_back(shift_later_deletion(later));
            }
            return next;
        }

        /// Count deleted physical slots retained in the current layout.
        [[nodiscard]] std::size_t gap_count() const noexcept {
            if (first_gap == kNoDeletionGap) {
                return 0;
            }
            return deletions ? deletions->size() : 1;
        }

        /// Count live and deleted physical rows at the tail.
        [[nodiscard]] std::size_t physical_size() const noexcept {
            return size + gap_count();
        }

        /// Skip every boundary at or before this live ordinal.
        [[nodiscard]] std::size_t physical_row(std::size_t index) const noexcept {
            if (index < first_gap) {
                return index;
            }
            if (!deletions) {
                return index + 1;
            }
            const auto gaps = std::span{*deletions};
            const auto upper = first_deletion_after(gaps, index);
            return index + static_cast<std::size_t>(upper - gaps.begin());
        }

        /// Find the physical row and the extent to the next gap or block boundary.
        [[nodiscard]] std::pair<std::size_t, std::size_t> block_run(std::size_t index) const noexcept {
            auto physical = index;
            auto end = size;
            if (index < first_gap) {
                end = std::min(end, first_gap);
            } else if (!deletions) {
                ++physical;
            } else {
                const auto gaps = std::span{*deletions};
                const auto upper = first_deletion_after(gaps, index);
                physical += static_cast<std::size_t>(upper - gaps.begin());
                if (upper != gaps.end()) {
                    end = *upper;
                }
            }
            return {physical, std::min(end - index, layout.rows() - layout.slot(physical))};
        }

        /// Resolves a block reference through section, group and block indices.
        [[nodiscard]] const Block& block_at(std::size_t block) const noexcept {
            const auto group = block / kBlocksPerGroup;
            const auto& section = *sections[group / kGroupsPerSection].section;
            return *section.children[group % kGroupsPerSection]->children[block % kBlocksPerGroup];
        }

        /// Installs a group in an exclusively owned section.
        void attach_group(std::size_t index, std::shared_ptr<Group> child) noexcept {
            auto& slot = sections[index / kGroupsPerSection];
            assert(slot.editable);
            slot.section->attach(index % kGroupsPerSection, std::move(child));
        }

        /// Installs a block under exclusively owned section and group nodes.
        void attach_block(std::size_t index, std::shared_ptr<Block> child) noexcept {
            const auto group = index / kBlocksPerGroup;
            auto& slot = sections[group / kGroupsPerSection];
            assert(slot.editable && slot.section->editable(group % kGroupsPerSection));
            slot.section->children[group % kGroupsPerSection]->attach(index % kBlocksPerGroup,
                                                                      std::move(child));
        }

        /// Borrows the typed cell span for a logical row.
        template <typename Cell>
        [[nodiscard]] std::span<const Cell> row_at(std::size_t ordinal) const noexcept {
            return block_at(layout.block(ordinal)).view<Cell>().subspan(layout.offset(ordinal), layout.width);
        }

        /// Borrows the writable block suffix after checking private ownership.
        template <typename Cell>
        [[nodiscard]] std::span<Cell> writable_block_tail(std::size_t ordinal) noexcept {
            const auto block = layout.block(ordinal);
            const auto group = block / kBlocksPerGroup;
            auto& slot = sections[group / kGroupsPerSection];
            assert(slot.editable && slot.section->editable(group % kGroupsPerSection));
            auto& owner = *slot.section->children[group % kGroupsPerSection];
            const auto local_block = block % kBlocksPerGroup;
            assert(owner.editable(local_block));
            return owner.children[local_block]->view<Cell>().subspan(layout.offset(ordinal));
        }

        /// Restricts a writable block suffix to one row.
        template <typename Cell> [[nodiscard]] std::span<Cell> writable_row(std::size_t ordinal) noexcept {
            return writable_block_tail<Cell>(ordinal).first(layout.width);
        }

        const Layout layout;
        std::vector<SectionSlot> sections;
        PackedSlab slab;
        std::size_t size = 0;
        std::size_t first_gap = kNoDeletionGap;
        std::shared_ptr<const DeletionGaps> deletions;
        std::atomic<bool> frozen{false};
    };

    /// Rounds the number of occupied blocks up to the group count.
    [[nodiscard]] static constexpr std::size_t group_count(std::size_t blocks) noexcept {
        return blocks / kBlocksPerGroup + (blocks % kBlocksPerGroup != 0 ? 1U : 0U);
    }

    /// Rounds the number of occupied groups up to the section count.
    [[nodiscard]] static constexpr std::size_t section_count(std::size_t groups) noexcept {
        return groups / kGroupsPerSection + (groups % kGroupsPerSection != 0 ? 1U : 0U);
    }

    /// Rejects any cell that cannot enter a native BIGINT block.
    static void check_bigints(std::span<const Value> values) {
        if (!std::ranges::all_of(
                values, [](const Value& value) { return std::holds_alternative<std::int64_t>(value); })) {
            throw std::invalid_argument("invalid BIGINT delta cell");
        }
    }

    /// Validates the width and chooses the largest permitted power-of-two block extent.
    [[nodiscard]] Layout layout_for(std::size_t width) const {
        if (width == 0 || (directory_ && directory_->layout.width != width)) {
            throw std::invalid_argument("invalid delta row width");
        }
        if (directory_) {
            return directory_->layout;
        }
        // Either rows * width fits the cell allowance or the block contains one wide row.
        const auto rows = std::clamp(kMaxCellsPerBlock / width, std::size_t{1}, kRowsPerBlock);
        return {width, std::countr_zero(std::bit_floor(rows))};
    }

    /// Creates a private directory when needed, sharing any frozen section owners.
    [[nodiscard]] std::shared_ptr<Directory> detach_directory(Layout layout, std::size_t required) const {
        if (directory_ && !directory_->frozen.load(std::memory_order_relaxed)) {
            return {};
        }
        auto detached = std::make_shared<Directory>(layout);
        detached->sections.reserve(required);
        if (directory_) {
            detached->size = directory_->size;
            detached->first_gap = directory_->first_gap;
            detached->deletions = directory_->deletions;
            for (const auto& slot : directory_->sections) {
                detached->sections.push_back({slot.section, false});
            }
        }
        return detached;
    }

    /// Copies child references when the section is borrowed.
    [[nodiscard]] static std::shared_ptr<Section> detach_section(const SectionSlot& slot) {
        if (slot.editable) {
            return {};
        }
        auto detached = std::make_shared<Section>();
        detached->children = slot.section->children;
        return detached;
    }

    /// Copies block references when the group is borrowed.
    [[nodiscard]] static std::shared_ptr<Group> detach_group(const Section& section, std::size_t index) {
        if (section.editable(index)) {
            return {};
        }
        auto detached = std::make_shared<Group>();
        detached->children = section.children[index]->children;
        return detached;
    }

    /// Construct a boxed block, leaving selected cells of the edited row as NULL.
    template <typename Skip>
        requires std::predicate<Skip, std::size_t>
    [[nodiscard]] static std::shared_ptr<Block> copy_boxed_block(const Block& block, Layout layout,
                                                                 std::size_t index, Skip skip) {
        const auto source = block.view<Value>();
        const auto begin = layout.offset(index);
        const auto prefix = source.first(begin);
        const auto edited = source.subspan(begin, layout.width);
        const auto suffix = source.subspan(begin + edited.size());
        std::vector<Value> output;
        output.reserve(source.size());
        output.insert(output.end(), prefix.begin(), prefix.end());
        for (std::size_t column = 0; column < edited.size(); ++column) {
            if (skip(column)) {
                output.emplace_back(std::monostate{});
            } else {
                output.push_back(edited[column]);
            }
        }
        output.insert(output.end(), suffix.begin(), suffix.end());
        return std::make_shared<Block>(std::move(output));
    }

    /// Copy the complete block when the caller edits an unspecified cell.
    [[nodiscard]] Directory& detach_row(std::size_t index) {
        return detach_row(index, [](const Block& block, Layout) { return std::make_shared<Block>(block); });
    }

    /// Detach only the directory path to a physical row's writable block.
    template <typename CopyBlock>
    [[nodiscard]] Directory& detach_row(std::size_t index, const CopyBlock& copy_block) {
        assert(index < directory_->physical_size());
        const auto layout = directory_->layout;
        auto detached = detach_directory(layout, directory_->sections.size());
        auto& target = detached ? *detached : *directory_;
        const auto block = layout.block(index);
        const auto group = block / kBlocksPerGroup;
        const auto local_block = block % kBlocksPerGroup;
        const auto local_group = group % kGroupsPerSection;
        auto& section_slot = target.sections[group / kGroupsPerSection];
        auto section = detach_section(section_slot);
        auto& group_parent = section ? *section : *section_slot.section;
        auto copied_group = detach_group(group_parent, local_group);
        auto& block_parent = copied_group ? *copied_group : *group_parent.children[local_group];
        if (!block_parent.editable(local_block)) {
            const auto& original = *block_parent.children[local_block];
            block_parent.attach(local_block, copy_block(original, layout));
        }
        if (copied_group) {
            group_parent.attach(local_group, std::move(copied_group));
        }
        if (section) {
            section_slot = {std::move(section), true};
        }
        if (detached) {
            directory_ = std::move(detached);
        }
        return target;
    }

    /// Fill whole row slices after the required block owners are writable.
    template <typename Input>
        requires(std::same_as<Input, std::int64_t> || std::same_as<Input, Value>)
    void append_bigint_cells(std::span<const Input> cells, std::size_t width) {
        const auto layout = layout_for(width);
        if (cells.size() % layout.width != 0) {
            throw std::invalid_argument("invalid BIGINT delta batch");
        }
        if (cells.empty()) {
            return;
        }
        const auto count = cells.size() / layout.width;
        auto& target = prepare_append(count, layout);
        const auto copy_blocks = [&]<typename Cell>() {
            static_assert(std::is_nothrow_assignable_v<Cell&, const std::int64_t&>);
            auto source = cells;
            auto row = target.physical_size();
            while (!source.empty()) {
                const auto destination = target.template writable_block_tail<Cell>(row);
                const auto copied = std::min(destination.size(), source.size());
                if constexpr (std::same_as<Input, Value>) {
                    std::ranges::transform(source.first(copied), destination.begin(),
                                           [](const Value& value) noexcept -> const std::int64_t& {
                                               const auto* integer = std::get_if<std::int64_t>(&value);
                                               assert(integer);
                                               return *integer;
                                           });
                } else {
                    std::ranges::copy(source.first(copied), destination.begin());
                }
                source = source.subspan(copied);
                row += copied / layout.width;
            }
        };
        if (stores_bigints()) {
            copy_blocks.template operator()<std::int64_t>();
        } else {
            copy_blocks.template operator()<Value>();
        }
        target.size += count;
    }

    /// Stages all tail detaches and new block owners before installing an append.
    [[nodiscard]] Directory& prepare_append(std::size_t count, Layout layout) {
        const auto old_size = directory_ ? directory_->physical_size() : 0;
        if (count > std::numeric_limits<std::size_t>::max() - old_size) {
            throw std::length_error("delta row count overflow");
        }
        const auto tail = layout.slot(old_size);
        if (tail != 0 && count <= layout.rows() - tail) {
            return detach_row(old_size - 1);
        }
        auto old_blocks = layout.block_count(old_size);
        auto old_groups = group_count(old_blocks);
        const auto required_blocks = layout.block_count(old_size + count);
        const auto required_groups = group_count(required_blocks);
        const auto required_sections = section_count(required_groups);
        auto detached = detach_directory(layout, required_sections);
        auto& target = detached ? *detached : *directory_;

        const auto first_block = layout.block(old_size);
        const auto first_group = first_block / kBlocksPerGroup;
        const auto first_section = first_group / kGroupsPerSection;
        const auto local_group = first_group % kGroupsPerSection;
        const auto local_block = first_block % kBlocksPerGroup;
        std::shared_ptr<Section> tail_section;
        std::shared_ptr<Group> tail_group;
        std::shared_ptr<Block> tail_block;
        if (first_section < target.sections.size()) {
            const auto& slot = target.sections[first_section];
            tail_section = detach_section(slot);
            if (first_group < old_groups) {
                const auto& section = tail_section ? *tail_section : *slot.section;
                tail_group = detach_group(section, local_group);
                const auto& group = tail_group ? *tail_group : *section.children[local_group];
                if (layout.slot(old_size) != 0 && !group.editable(local_block)) {
                    tail_block = std::make_shared<Block>(*group.children[local_block]);
                }
            }
        }
        std::vector<SectionSlot> pending_sections;
        pending_sections.reserve(required_sections - target.sections.size());
        for (auto index = target.sections.size(); index < required_sections; ++index) {
            pending_sections.push_back({std::make_shared<Section>(), true});
        }
        std::vector<std::shared_ptr<Group>> pending_groups;
        pending_groups.reserve(required_groups - old_groups);
        for (auto index = old_groups; index < required_groups; ++index) {
            pending_groups.push_back(std::make_shared<Group>());
        }
        std::vector<std::shared_ptr<Block>> pending_blocks;
        pending_blocks.reserve(required_blocks - old_blocks);
        auto slab = target.slab;
        for (auto index = old_blocks; index < required_blocks; ++index) {
            pending_blocks.push_back(prepare_block(layout, format_, index, slab));
        }
        const auto capacity = target.sections.capacity();
        if (required_sections > capacity) {
            const auto growth = std::min(capacity, target.sections.max_size() - capacity);
            target.sections.reserve(std::max(required_sections, capacity + growth));
        }

        // All child owners are ready. Installing them cannot allocate or move existing cells.
        static_assert(std::is_nothrow_move_constructible_v<SectionSlot>);
        static_assert(std::is_nothrow_move_assignable_v<SectionSlot>);
        static_assert(std::is_nothrow_move_assignable_v<Value>);
        if (tail_section) {
            target.sections[first_section] = {std::move(tail_section), true};
        }
        if (tail_group) {
            target.attach_group(first_group, std::move(tail_group));
        }
        if (tail_block) {
            target.attach_block(first_block, std::move(tail_block));
        }
        for (auto& section : pending_sections) {
            target.sections.push_back(std::move(section));
        }
        for (auto& group : pending_groups) {
            target.attach_group(old_groups++, std::move(group));
        }
        for (auto& block : pending_blocks) {
            target.attach_block(old_blocks++, std::move(block));
        }
        target.slab = std::move(slab);
        if (detached) {
            directory_ = std::move(detached);
        }
        return target;
    }

    std::shared_ptr<Directory> directory_;
    Format format_ = Format::values;
};

} // namespace glifistore::detail
