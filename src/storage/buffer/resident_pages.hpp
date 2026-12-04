// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/storage/page_file.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace glifistore::storage::detail {

using FrameOrdinal = std::uint16_t;
constexpr FrameOrdinal kNoFrame = std::numeric_limits<FrameOrdinal>::max();
constexpr FrameOrdinal kLinearFrame = kNoFrame - 1;
constexpr std::size_t kFramePayloadBudget = 64U * 1024U * 1024U;
constexpr std::size_t kMaxBufferFrames = kFramePayloadBudget / 4096;

struct BufferFrame {
    PageId id = 0;
    std::vector<std::byte> payload;
    std::uint64_t last_use = 0;
    std::uint64_t pins = 0;
    bool dirty = false;
    FrameOrdinal candidate = kLinearFrame;
};

class ResidentPages {
  public:
    /// Choose direct slots for dense page IDs and compact branch metadata otherwise.
    void initialize(std::size_t capacity, PageId max_pages) {
        assert(capacity > 1 && capacity <= kMaxBufferFrames && max_pages != 0 && branches_.empty() &&
               ordinals_.empty());
        if (max_pages <= 3 * capacity) {
            ordinals_.assign(static_cast<std::size_t>(max_pages), kNoFrame);
            return;
        }
        ordinals_.assign(std::bit_ceil(2 * capacity), kNoFrame);
        branches_.resize(capacity - 1);
        for (auto index = branches_.size(); index != 0; --index) {
            branches_[index - 1].children[0] = free_;
            free_ = static_cast<FrameOrdinal>(kFirstBranch + index - 1);
        }
    }

    /// Resolve a resident ordinal by direct indexing or following significant ID bits.
    [[nodiscard]] FrameOrdinal lookup(PageId id, std::span<const BufferFrame> frames) const noexcept {
        assert(id != 0);
        const auto key = id - 1;
        if (branches_.empty()) {
            assert(key < ordinals_.size());
            return ordinals_[static_cast<std::size_t>(key)];
        }
        const auto hint = ordinals_[hint_slot(key)];
        if (hint < frames.size() && frames[hint].id == id) {
            return hint;
        }
        const auto leaf = find_leaf(key);
        return leaf != kNoFrame && frames[leaf].id == id ? leaf : kNoFrame;
    }

    /// Fill the direct slot or splice a branch at the highest differing ID bit.
    void install(PageId id, FrameOrdinal frame, std::span<const BufferFrame> frames) noexcept {
        assert(id != 0 && frame < frames.size() && frames[frame].id == id);
        const auto key = id - 1;
        if (branches_.empty()) {
            assert(key < ordinals_.size() && ordinals_[static_cast<std::size_t>(key)] == kNoFrame);
            ordinals_[static_cast<std::size_t>(key)] = frame;
            return;
        }
        ordinals_[hint_slot(key)] = frame;
        const auto leaf = find_leaf(key);
        if (leaf == kNoFrame) {
            root_ = frame;
            return;
        }

        assert(frames[leaf].id != 0 && frames[leaf].id != id && is_branch(free_));
        const auto differing = key ^ (frames[leaf].id - 1);
        const auto bit = static_cast<std::uint16_t>(std::bit_width(differing) - 1);
        auto* link = &root_;
        while (is_branch(*link) && branch(*link).bit > bit) {
            auto& current = branch(*link);
            link = &current.children[side(key, current.bit)];
        }
        const auto selected = free_;
        auto& next = branch(selected);
        free_ = next.children[0];
        const auto direction = side(key, bit);
        next.children[direction] = frame;
        next.children[direction ^ 1U] = *link;
        next.bit = bit;
        *link = selected;
    }

    // The caller has proved that the positive ID is resident and its frame is still stable.
    void erase(PageId id, FrameOrdinal frame) noexcept {
        assert(id != 0);
        const auto key = id - 1;
        if (branches_.empty()) {
            assert(key < ordinals_.size() && ordinals_[static_cast<std::size_t>(key)] == frame);
            ordinals_[static_cast<std::size_t>(key)] = kNoFrame;
            return;
        }
        auto& hint = ordinals_[hint_slot(key)];
        if (hint == frame) {
            hint = kNoFrame;
        }
        assert(root_ != kNoFrame);
        if (!is_branch(root_)) {
            assert(root_ == frame);
            root_ = kNoFrame;
            return;
        }

        auto* link = &root_;
        while (true) {
            const auto selected = *link;
            auto& parent = branch(selected);
            const auto direction = side(key, parent.bit);
            auto& child = parent.children[direction];
            if (!is_branch(child)) {
                assert(child == frame);
                *link = parent.children[direction ^ 1U];
                parent.children[0] = free_;
                free_ = selected;
                return;
            }
            link = &child;
        }
    }

  private:
    static constexpr FrameOrdinal kFirstBranch = static_cast<FrameOrdinal>(kMaxBufferFrames);
    static_assert(2 * kMaxBufferFrames - 2 < kLinearFrame);

    struct Branch {
        std::array<FrameOrdinal, 2> children;
        std::uint16_t bit;
    };

    static_assert(sizeof(Branch) == 6);

    /// Recognize the reserved ordinal range used by trie branches.
    [[nodiscard]] static bool is_branch(FrameOrdinal ordinal) noexcept {
        return ordinal >= kFirstBranch && ordinal < kLinearFrame;
    }

    /// Select a child from the page ID's bit at the branch position.
    [[nodiscard]] static std::size_t side(PageId key, std::uint16_t bit) noexcept {
        return static_cast<std::size_t>((key >> bit) & 1U);
    }

    /// Map a page ID into the bounded lookup hint table.
    [[nodiscard]] std::size_t hint_slot(PageId key) const noexcept {
        return static_cast<std::size_t>((key ^ (key >> 8)) & (ordinals_.size() - 1));
    }

    /// Translate a branch ordinal into its owned slot.
    [[nodiscard]] Branch& branch(FrameOrdinal ordinal) noexcept {
        return branches_[static_cast<std::size_t>(ordinal - kFirstBranch)];
    }

    /// Follow branch decisions until the candidate frame ordinal is reached.
    [[nodiscard]] FrameOrdinal find_leaf(PageId key) const noexcept {
        auto ordinal = root_;
        while (is_branch(ordinal)) {
            const auto& current = branches_[static_cast<std::size_t>(ordinal - kFirstBranch)];
            ordinal = current.children[side(key, current.bit)];
        }
        return ordinal;
    }

    std::vector<FrameOrdinal> ordinals_;
    std::vector<Branch> branches_;
    FrameOrdinal root_ = kNoFrame;
    FrameOrdinal free_ = kNoFrame;
};

} // namespace glifistore::storage::detail
