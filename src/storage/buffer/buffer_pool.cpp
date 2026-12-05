// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/buffer_pool.hpp"

#include "storage/buffer/resident_pages.hpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <mutex>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace glifistore::storage {
namespace detail {

constexpr std::size_t kLinearFrames = 8;

struct BufferPoolState {
    std::shared_ptr<PageFile> file;
    std::vector<BufferFrame> frames;
    std::vector<std::byte> staging;
    std::mutex mutex;
    std::uint64_t clock = 0;
    PageId max_pages = 0;
    bool poisoned = false;
    bool has_index = false;
    ResidentPages resident;
    std::vector<FrameOrdinal> candidates;

    /// Keep small pools linear and initialize the resident index and eviction heap otherwise.
    void initialize_index() {
        if (frames.size() <= kLinearFrames) {
            return;
        }
        resident.initialize(frames.size(), max_pages);
        candidates.resize(frames.size());
        for (std::size_t index = 0; index < frames.size(); ++index) {
            const auto ordinal = static_cast<FrameOrdinal>(index);
            candidates[index] = ordinal;
            frames[index].candidate = ordinal;
        }
        has_index = true;
    }

    /// Select the initialized metadata path for this pool.
    [[nodiscard]] bool indexed() const noexcept {
        return has_index;
    }

    /// Probe resident metadata or linearly inspect the bounded frame array.
    [[nodiscard]] FrameOrdinal lookup(PageId id) const noexcept {
        if (indexed()) {
            return resident.lookup(id, frames);
        }
        for (std::size_t index = 0; index < frames.size(); ++index) {
            if (frames[index].id == id) {
                return static_cast<FrameOrdinal>(index);
            }
        }
        return kNoFrame;
    }

    /// Choose the oldest unpinned frame through the heap or a linear scan.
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

    /// Compare recency first and break ties by frame ordinal.
    [[nodiscard]] bool older(FrameOrdinal left, FrameOrdinal right) const noexcept {
        const auto left_time = frames[left].last_use;
        const auto right_time = frames[right].last_use;
        return left_time == right_time ? left < right : left_time < right_time;
    }

    /// Exchange heap nodes and repair both inverse positions.
    void exchange_candidates(std::size_t left, std::size_t right) noexcept {
        std::swap(candidates[left], candidates[right]);
        frames[candidates[left]].candidate = static_cast<FrameOrdinal>(left);
        frames[candidates[right]].candidate = static_cast<FrameOrdinal>(right);
    }

    /// Restore heap order toward the root after a candidate becomes older.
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

    /// Promote the older child until the eviction heap is ordered.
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

    /// Replace the removed heap node with the last one and repair its direction.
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

    /// Append an unpinned ordinal and restore its heap position.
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

/// Preserve the chosen error even if its diagnostic text cannot allocate.
Error failure(ErrorCode code, std::string_view message) noexcept {
    try {
        return Error{code, std::string{message}};
    } catch (const std::bad_alloc&) {
        return Error{code, {}};
    }
}

/// Return the diagnostic before acquiring any shared cache state.
[[nodiscard]] std::unexpected<Error> closed_pool() {
    return std::unexpected(failure(ErrorCode::closed, "buffer pool handle is vacant"));
}

/// Reject further buffer operations when the cached file state requires reopening.
[[nodiscard]] Result<void> available(const detail::BufferPoolState& state) {
    if (state.poisoned) {
        return std::unexpected(
            failure(ErrorCode::indeterminate, "buffer pool requires recreation after I/O failure"));
    }
    return {};
}

/// Identify failures that require reopening the pool's file authority.
bool io_failure(ErrorCode code) {
    return code == ErrorCode::io || code == ErrorCode::corruption || code == ErrorCode::indeterminate;
}

} // namespace

/// Keep the shared pool alive for the lifetime of the claimed frame pin.
PagePin::PagePin(std::shared_ptr<detail::BufferPoolState> state, std::size_t frame)
    : state_(std::move(state)), frame_(frame) {}

/// Transfer the pin's owner so only one destructor releases it.
PagePin::PagePin(PagePin&& other) noexcept : state_(std::move(other.state_)), frame_(other.frame_) {}

/// Release the current pin before transferring the incoming owner and frame.
PagePin& PagePin::operator=(PagePin&& other) noexcept {
    if (this != &other) {
        release();
        state_ = std::move(other.state_);
        frame_ = other.frame_;
    }
    return *this;
}

/// Return the pin to the pool on scope exit.
PagePin::~PagePin() {
    release();
}

/// Serialize the decrement and enqueue the frame when its last pin is released.
void PagePin::release() noexcept {
    if (const auto state = std::move(state_)) {
        const std::lock_guard lock(state->mutex);
        auto& frame = state->frames[frame_];
        if (--frame.pins == 0 && frame.candidate == detail::kNoFrame) {
            state->add_candidate(frame_);
        }
    }
}

/// Borrow bytes from the frame while this handle retains its pin.
std::span<const std::byte> PagePin::bytes() const noexcept {
    return state_ ? std::span<const std::byte>{state_->frames[frame_].payload} : std::span<const std::byte>{};
}

/// Mark the retained frame dirty before returning its mutable bytes.
std::span<std::byte> PagePin::mutable_bytes() {
    if (!state_) {
        return {};
    }
    const std::lock_guard lock(state_->mutex);
    state_->frames[frame_].dirty = true;
    return state_->frames[frame_].payload;
}

/// Retain the shared frame state initialized by the factory.
BufferPool::BufferPool(ConstructionToken, std::shared_ptr<detail::BufferPoolState> state)
    : state_(std::move(state)) {}

/// Allocate the frames and choose a bounded resident lookup strategy.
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

/// Reuse a resident pin or stage the read before writing back and replacing a victim.
[[nodiscard]] Result<PagePin> BufferPool::pin(PageId id) {
    auto* const state = state_.get();
    if (!state) {
        return closed_pool();
    }
    const std::lock_guard lock(state->mutex);
    if (auto healthy = available(*state); !healthy) {
        return std::unexpected(std::move(healthy.error()));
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
    const bool indexed = state->indexed();
    if (indexed) {
        if (frame.id != 0) {
            state->resident.erase(frame.id, selected);
        }
        state->remove_candidate(selected);
    }
    frame.payload.swap(state->staging);
    frame.id = id;
    frame.pins = 1;
    frame.last_use = ++state->clock;
    frame.dirty = false;
    if (indexed) {
        state->resident.install(id, selected, state->frames);
    }
    return PagePin{state_, selected};
}

/// Require all pins released, write dirty frames and synchronize their file.
[[nodiscard]] Result<void> BufferPool::flush() {
    if (!state_) {
        return closed_pool();
    }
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

/// Remove an unpinned resident without writing back discarded bytes.
[[nodiscard]] Result<void> BufferPool::invalidate(PageId id) {
    if (!state_) {
        return closed_pool();
    }
    const std::lock_guard lock(state_->mutex);
    if (auto healthy = available(*state_); !healthy) {
        return healthy;
    }
    if (id == 0 || id > state_->max_pages) {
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
        state_->resident.erase(id, selected);
    }
    frame.id = 0;
    frame.dirty = false;
    frame.last_use = 0;
    if (state_->indexed()) {
        state_->sift_up(frame.candidate);
    }
    return {};
}

/// Report the fixed frame count for an active handle.
std::size_t BufferPool::capacity() const noexcept {
    return state_ ? state_->frames.size() : 0;
}

} // namespace glifistore::storage
