// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/buffer_pool.hpp"

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstdint>
#include <limits>
#include <mutex>
#include <new>
#include <utility>
#include <vector>

namespace glifistore::storage {
namespace detail {

using FrameOrdinal = std::uint16_t;
constexpr FrameOrdinal kNoFrame = std::numeric_limits<FrameOrdinal>::max();
constexpr FrameOrdinal kLinearFrame = kNoFrame - 1;
constexpr std::size_t kLinearFrames = 8;
constexpr std::size_t kFramePayloadBudget = 64U * 1024U * 1024U;
static_assert(kFramePayloadBudget / 4096 < kLinearFrame);

struct BufferFrame {
    PageId id = 0;
    std::vector<std::byte> payload;
    std::uint64_t last_use = 0;
    std::uint64_t pins = 0;
    bool dirty = false;
    FrameOrdinal candidate = kLinearFrame;
};

struct BufferPoolState {
    std::shared_ptr<PageFile> file;
    std::vector<BufferFrame> frames;
    std::vector<std::byte> staging;
    std::mutex mutex;
    std::uint64_t clock = 0;
    PageId max_pages = 0;
    bool poisoned = false;
    unsigned directory_shift = 0;
    std::vector<FrameOrdinal> resident;
    std::vector<FrameOrdinal> candidates;

    void initialize_index() {
        if (frames.size() <= kLinearFrames) {
            return;
        }
        // The admitted capacity fits a 16-bit frame ordinal and twice it is representable.
        const auto slots = std::bit_ceil(2 * frames.size());
        resident.assign(slots, kNoFrame);
        directory_shift =
            static_cast<unsigned>(std::numeric_limits<PageId>::digits - std::countr_zero(slots));
        candidates.resize(frames.size());
        for (std::size_t index = 0; index < frames.size(); ++index) {
            const auto ordinal = static_cast<FrameOrdinal>(index);
            candidates[index] = ordinal;
            frames[index].candidate = ordinal;
        }
    }

    [[nodiscard]] bool indexed() const noexcept {
        return directory_shift != 0;
    }

    [[nodiscard]] std::size_t home(PageId id) const noexcept {
        // Unsigned multiplication deliberately mixes modulo the PageId width.
        constexpr PageId kDirectoryMix = 0x9e3779b97f4a7c15ULL;
        return static_cast<std::size_t>((id * kDirectoryMix) >> directory_shift);
    }

    [[nodiscard]] std::size_t find_slot(PageId id) const noexcept {
        const auto mask = resident.size() - 1;
        for (auto slot = home(id);; slot = (slot + 1) & mask) {
            const auto ordinal = resident[slot];
            if (ordinal == kNoFrame || frames[ordinal].id == id) {
                return slot;
            }
        }
    }

    void erase_resident(PageId id) noexcept {
        auto hole = find_slot(id);
        assert(resident[hole] != kNoFrame);
        const auto mask = resident.size() - 1;
        for (auto slot = (hole + 1) & mask; resident[slot] != kNoFrame; slot = (slot + 1) & mask) {
            const auto start = home(frames[resident[slot]].id);
            // Move an entry only if probing from its home would have reached the hole first.
            if (((hole - start) & mask) < ((slot - start) & mask)) {
                resident[hole] = resident[slot];
                hole = slot;
            }
        }
        resident[hole] = kNoFrame;
    }

    [[nodiscard]] FrameOrdinal lookup(PageId id) const noexcept {
        if (indexed()) {
            return resident[find_slot(id)];
        }
        for (std::size_t index = 0; index < frames.size(); ++index) {
            if (frames[index].id == id) {
                return static_cast<FrameOrdinal>(index);
            }
        }
        return kNoFrame;
    }

    [[nodiscard]] FrameOrdinal victim() const noexcept {
        if (indexed()) {
            return candidates.empty() ? kNoFrame : candidates.front();
        }
        auto selected = kNoFrame;
        for (std::size_t index = 0; index < frames.size(); ++index) {
            const auto& frame = frames[index];
            if (frame.pins == 0 && (selected == kNoFrame || frame.last_use < frames[selected].last_use)) {
                selected = static_cast<FrameOrdinal>(index);
            }
        }
        return selected;
    }

    [[nodiscard]] bool older(FrameOrdinal left, FrameOrdinal right) const noexcept {
        const auto left_time = frames[left].last_use;
        const auto right_time = frames[right].last_use;
        return left_time == right_time ? left < right : left_time < right_time;
    }

    void exchange_candidates(std::size_t left, std::size_t right) noexcept {
        std::swap(candidates[left], candidates[right]);
        frames[candidates[left]].candidate = static_cast<FrameOrdinal>(left);
        frames[candidates[right]].candidate = static_cast<FrameOrdinal>(right);
    }

    void sift_up(std::size_t position) noexcept {
        while (position != 0) {
            const auto parent = (position - 1) / 2;
            if (!older(candidates[position], candidates[parent])) {
                break;
            }
            exchange_candidates(position, parent);
            position = parent;
        }
    }

    void sift_down(std::size_t position) noexcept {
        // Heap positions are bounded by the admitted frame capacity.
        for (auto child = 2 * position + 1; child < candidates.size(); child = 2 * position + 1) {
            if (child + 1 < candidates.size() && older(candidates[child + 1], candidates[child])) {
                ++child;
            }
            if (!older(candidates[child], candidates[position])) {
                break;
            }
            exchange_candidates(position, child);
            position = child;
        }
    }

    void remove_candidate(std::size_t ordinal) noexcept {
        const auto position = frames[ordinal].candidate;
        assert(position < candidates.size() && candidates[position] == ordinal);
        const auto tail = candidates.back();
        candidates.pop_back();
        frames[ordinal].candidate = kNoFrame;
        if (position == candidates.size()) {
            return;
        }

        candidates[position] = tail;
        frames[tail].candidate = position;
        if (position != 0 && older(tail, candidates[(position - 1U) / 2])) {
            sift_up(position);
        } else {
            sift_down(position);
        }
    }

    void add_candidate(std::size_t ordinal) noexcept {
        assert(candidates.size() < frames.size() && frames[ordinal].candidate == kNoFrame);
        const auto position = candidates.size();
        candidates.push_back(static_cast<FrameOrdinal>(ordinal));
        frames[ordinal].candidate = static_cast<FrameOrdinal>(position);
        sift_up(position);
    }
};

} // namespace detail

namespace {

Error failure(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

[[nodiscard]] Result<void> available(const detail::BufferPoolState& state) {
    if (state.poisoned) {
        return std::unexpected(
            failure(ErrorCode::indeterminate, "buffer pool requires recreation after I/O failure"));
    }
    return {};
}

bool io_failure(ErrorCode code) {
    return code == ErrorCode::io || code == ErrorCode::corruption || code == ErrorCode::indeterminate;
}

} // namespace

PagePin::PagePin(std::shared_ptr<detail::BufferPoolState> state, std::size_t frame)
    : state_(std::move(state)), frame_(frame) {}

PagePin::PagePin(PagePin&& other) noexcept : state_(std::move(other.state_)), frame_(other.frame_) {}

PagePin& PagePin::operator=(PagePin&& other) noexcept {
    if (this != &other) {
        release();
        state_ = std::move(other.state_);
        frame_ = other.frame_;
    }
    return *this;
}

PagePin::~PagePin() {
    release();
}

void PagePin::release() noexcept {
    if (const auto state = std::move(state_)) {
        const std::lock_guard lock(state->mutex);
        auto& frame = state->frames[frame_];
        if (--frame.pins == 0 && frame.candidate == detail::kNoFrame) {
            state->add_candidate(frame_);
        }
    }
}

std::span<const std::byte> PagePin::bytes() const noexcept {
    return state_ ? std::span<const std::byte>{state_->frames[frame_].payload} : std::span<const std::byte>{};
}

std::span<std::byte> PagePin::mutable_bytes() {
    if (!state_) {
        return {};
    }
    const std::lock_guard lock(state_->mutex);
    state_->frames[frame_].dirty = true;
    return state_->frames[frame_].payload;
}

BufferPool::BufferPool(ConstructionToken, std::shared_ptr<detail::BufferPoolState> state)
    : state_(std::move(state)) {}

[[nodiscard]] Result<std::unique_ptr<BufferPool>> BufferPool::create(std::shared_ptr<PageFile> file,
                                                                     std::size_t capacity) {
    if (!file || capacity == 0 || capacity > detail::kFramePayloadBudget / file->page_bytes()) {
        return std::unexpected(
            failure(ErrorCode::invalid_argument, "buffer pool needs a file and 1..64 MiB of frames"));
    }
    try {
        auto state = std::make_shared<detail::BufferPoolState>();
        state->max_pages = file->max_pages();
        state->file = std::move(file);
        state->frames.resize(capacity);
        state->initialize_index();
        return std::make_unique<BufferPool>(ConstructionToken{}, std::move(state));
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(ErrorCode::limit, "insufficient memory to create buffer pool"));
    }
}

[[nodiscard]] Result<PagePin> BufferPool::pin(PageId id) {
    auto* const state = state_.get();
    const std::lock_guard lock(state->mutex);
    if (auto healthy = available(*state); !healthy) {
        return std::unexpected(healthy.error());
    }
    if (id == 0 || id > state->max_pages) {
        return std::unexpected(failure(ErrorCode::invalid_argument, "page id is outside the file limit"));
    }
    if (state->clock == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(failure(ErrorCode::limit, "buffer pool recency counter exhausted"));
    }
    const auto cached = state->lookup(id);
    if (cached != detail::kNoFrame) {
        auto& frame = state->frames[cached];
        if (frame.pins == std::numeric_limits<std::uint64_t>::max()) {
            return std::unexpected(failure(ErrorCode::limit, "page pin count exhausted"));
        }
        if (frame.pins == 0 && frame.candidate != detail::kLinearFrame) {
            state->remove_candidate(cached);
        }
        ++frame.pins;
        frame.last_use = ++state->clock;
        return PagePin{state_, cached};
    }
    const auto selected = state->victim();
    if (selected == detail::kNoFrame) {
        return std::unexpected(failure(ErrorCode::busy, "all buffer pool frames are pinned"));
    }
    auto& frame = state->frames[selected];
    try {
        state->staging.resize(state->file->page_bytes());
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(ErrorCode::limit, "insufficient memory to stage a page"));
    }
    if (auto loaded = state->file->read_into(id, state->staging); !loaded) {
        state->poisoned = io_failure(loaded.error().code);
        return std::unexpected(std::move(loaded.error()));
    }
    if (frame.dirty) {
        if (auto written = state->file->write(frame.id, frame.payload); !written) {
            state->poisoned = io_failure(written.error().code);
            return std::unexpected(std::move(written.error()));
        }
    }
    if (state->indexed()) {
        if (frame.id != 0) {
            state->erase_resident(frame.id);
        }
        state->remove_candidate(selected);
        state->resident[state->find_slot(id)] = static_cast<detail::FrameOrdinal>(selected);
    }
    frame.payload.swap(state->staging);
    frame.id = id;
    frame.pins = 1;
    frame.last_use = ++state->clock;
    frame.dirty = false;
    return PagePin{state_, selected};
}

[[nodiscard]] Result<void> BufferPool::flush() {
    const std::lock_guard lock(state_->mutex);
    if (auto healthy = available(*state_); !healthy) {
        return healthy;
    }
    const bool pinned =
        state_->indexed()
            ? state_->candidates.size() != state_->frames.size()
            : std::ranges::any_of(state_->frames, [](const auto& frame) { return frame.pins != 0; });
    if (pinned) {
        return std::unexpected(failure(ErrorCode::busy, "release all page pins before flush"));
    }
    for (auto& frame : state_->frames) {
        if (frame.dirty) {
            if (auto written = state_->file->write(frame.id, frame.payload); !written) {
                state_->poisoned = io_failure(written.error().code);
                return written;
            }
            frame.dirty = false;
        }
    }
    if (auto synced = state_->file->sync(); !synced) {
        state_->poisoned = io_failure(synced.error().code);
        return synced;
    }
    return {};
}

[[nodiscard]] Result<void> BufferPool::invalidate(PageId id) {
    const std::lock_guard lock(state_->mutex);
    if (auto healthy = available(*state_); !healthy) {
        return healthy;
    }
    if (id == 0) {
        return {};
    }
    const auto selected = state_->lookup(id);
    if (selected == detail::kNoFrame) {
        return {};
    }
    auto& frame = state_->frames[selected];
    if (frame.pins != 0) {
        return std::unexpected(failure(ErrorCode::busy, "cannot invalidate a pinned page"));
    }
    if (state_->indexed()) {
        state_->erase_resident(id);
    }
    frame.id = 0;
    frame.dirty = false;
    frame.last_use = 0;
    if (state_->indexed()) {
        state_->sift_up(frame.candidate);
    }
    return {};
}

std::size_t BufferPool::capacity() const noexcept {
    return state_->frames.size();
}

} // namespace glifistore::storage
