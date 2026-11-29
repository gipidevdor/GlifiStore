#pragma once

#include "glifistore/types.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <limits>
#include <memory>
#include <ranges>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace glifistore::detail {

// Catalog owners serialize edits and retain their lifetime during every borrow.
class DeltaRows {
  public:
    static constexpr std::size_t kRowsPerBlock = 64;

    DeltaRows() noexcept = default;

    explicit DeltaRows(std::vector<Row> rows) {
        append(rows);
    }

    DeltaRows(const DeltaRows& source) noexcept : directory_(source.directory_) {
        if (directory_) {
            // An owner transfer synchronizes separately. This flag only forbids further edits.
            directory_->frozen.store(true, std::memory_order_relaxed);
        }
    }

    DeltaRows& operator=(const DeltaRows& source) noexcept {
        if (this != &source) {
            DeltaRows copy(source);
            directory_ = std::move(copy.directory_);
        }
        return *this;
    }

    DeltaRows(DeltaRows&&) noexcept = default;
    DeltaRows& operator=(DeltaRows&&) noexcept = default;

    [[nodiscard]] std::size_t size() const noexcept {
        return directory_ ? directory_->size : 0;
    }

    [[nodiscard]] bool empty() const noexcept {
        return size() == 0;
    }

    [[nodiscard]] const Row& operator[](std::size_t index) const noexcept {
        assert(index < size());
        return directory_->slots[index / kRowsPerBlock].block->rows[index % kRowsPerBlock];
    }

    [[nodiscard]] const Row& back() const noexcept {
        assert(!empty());
        return (*this)[size() - 1];
    }

    /// A row or range borrow ends before the owner is edited or moved.
    [[nodiscard]] auto view() const& noexcept {
        return std::views::iota(std::size_t{0}, size()) |
               std::views::transform([this](std::size_t index) -> const Row& { return (*this)[index]; });
    }

    auto view() const&& = delete;

    /// The returned reference is private to this owner and cannot outlive its next operation.
    [[nodiscard]] Row& mutable_at(std::size_t index) {
        assert(index < size());
        auto detached = detach_directory(block_count(size()));
        auto& target = detached ? *detached : *directory_;
        auto& slot = target.slots[index / kRowsPerBlock];
        if (!slot.editable) {
            slot = {std::make_shared<Block>(*slot.block), true};
        }
        if (detached) {
            directory_ = std::move(detached);
        }
        return slot.block->rows[index % kRowsPerBlock];
    }

    /// Reserve directory entries only. Row blocks are allocated when populated.
    void reserve(std::size_t rows) {
        const auto required = block_count(rows);
        if (required == 0 || (directory_ && required <= directory_->slots.capacity())) {
            return;
        }
        if (auto detached = detach_directory(required)) {
            directory_ = std::move(detached);
        } else {
            directory_->slots.reserve(required);
        }
    }

    void push_back(Row row) {
        append(std::span<Row>(&row, 1));
    }

    /// Consume detached rows only after successful allocation and block preparation.
    void append(std::span<Row> rows) {
        if (rows.empty()) {
            return;
        }
        const auto old_size = size();
        if (rows.size() > std::numeric_limits<std::size_t>::max() - old_size) {
            throw std::length_error("delta row count overflow");
        }
        const auto new_size = old_size + rows.size();
        const auto required = block_count(new_size);
        auto detached = detach_directory(required);
        auto& target = detached ? *detached : *directory_;

        std::shared_ptr<Block> tail;
        if (old_size % kRowsPerBlock != 0 && !target.slots.back().editable) {
            tail = std::make_shared<Block>(*target.slots.back().block);
        }
        const auto additional = required - target.slots.size();
        std::vector<Slot> pending;
        pending.reserve(additional);
        for (std::size_t index = 0; index < additional; ++index) {
            pending.push_back({std::make_shared<Block>(), true});
        }
        const auto capacity = target.slots.capacity();
        if (required > capacity) {
            const auto growth = std::min(capacity, target.slots.max_size() - capacity);
            target.slots.reserve(std::max(required, capacity + growth));
        }

        // All allocation is complete. These moves keep the accepted prefix intact.
        static_assert(std::is_nothrow_move_constructible_v<Slot>);
        static_assert(std::is_nothrow_move_assignable_v<Slot>);
        static_assert(std::is_nothrow_move_assignable_v<Row>);
        if (tail) {
            target.slots.back() = {std::move(tail), true};
        }
        for (auto& slot : pending) {
            target.slots.push_back(std::move(slot));
        }
        for (std::size_t index = 0; index < rows.size(); ++index) {
            const auto ordinal = old_size + index;
            auto& block = *target.slots[ordinal / kRowsPerBlock].block;
            block.rows[ordinal % kRowsPerBlock] = std::move(rows[index]);
        }
        target.size = new_size;
        if (detached) {
            directory_ = std::move(detached);
        }
    }

    void clear() noexcept {
        directory_.reset();
    }

  private:
    struct Block {
        std::array<Row, kRowsPerBlock> rows;
    };

    struct Slot {
        std::shared_ptr<Block> block;
        bool editable;
    };

    struct Directory {
        std::vector<Slot> slots;
        std::size_t size = 0;
        std::atomic<bool> frozen{false};
    };

    [[nodiscard]] static constexpr std::size_t block_count(std::size_t rows) noexcept {
        return rows / kRowsPerBlock + (rows % kRowsPerBlock != 0 ? 1U : 0U);
    }

    [[nodiscard]] std::shared_ptr<Directory> detach_directory(std::size_t required) const {
        if (directory_ && !directory_->frozen.load(std::memory_order_relaxed)) {
            return {};
        }
        auto detached = std::make_shared<Directory>();
        detached->slots.reserve(required);
        if (directory_) {
            detached->size = directory_->size;
            for (const auto& slot : directory_->slots) {
                detached->slots.push_back({slot.block, false});
            }
        }
        return detached;
    }

    std::shared_ptr<Directory> directory_;
};

} // namespace glifistore::detail
