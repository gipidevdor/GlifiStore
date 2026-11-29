#include "glifistore/storage/buffer_pool.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <mutex>
#include <new>
#include <utility>
#include <vector>

namespace glifistore::storage {
namespace detail {

struct BufferFrame {
    PageId id = 0;
    std::vector<std::byte> payload;
    std::uint64_t last_use = 0;
    std::uint64_t pins = 0;
    bool dirty = false;
};

struct BufferPoolState {
    std::shared_ptr<PageFile> file;
    std::vector<BufferFrame> frames;
    std::vector<std::byte> staging;
    std::mutex mutex;
    std::uint64_t clock = 0;
    bool poisoned = false;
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
    if (state_) {
        {
            const std::lock_guard lock(state_->mutex);
            --state_->frames[frame_].pins;
        }
        state_.reset();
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
    if (!file || capacity == 0 || capacity > (64U * 1024U * 1024U) / file->page_bytes()) {
        return std::unexpected(
            failure(ErrorCode::invalid_argument, "buffer pool needs a file and 1..64 MiB of frames"));
    }
    try {
        auto state = std::make_shared<detail::BufferPoolState>();
        state->file = std::move(file);
        state->frames.resize(capacity);
        return std::make_unique<BufferPool>(ConstructionToken{}, std::move(state));
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(ErrorCode::limit, "insufficient memory to create buffer pool"));
    }
}

[[nodiscard]] Result<PagePin> BufferPool::pin(PageId id) {
    const std::lock_guard lock(state_->mutex);
    if (auto healthy = available(*state_); !healthy) {
        return std::unexpected(healthy.error());
    }
    if (id == 0 || id > state_->file->max_pages()) {
        return std::unexpected(failure(ErrorCode::invalid_argument, "page id is outside the file limit"));
    }
    if (state_->clock == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(failure(ErrorCode::limit, "buffer pool recency counter exhausted"));
    }
    std::size_t selected = state_->frames.size();
    for (std::size_t index = 0; index != state_->frames.size(); ++index) {
        auto& frame = state_->frames[index];
        if (frame.id == id) {
            if (frame.pins == std::numeric_limits<std::uint64_t>::max()) {
                return std::unexpected(failure(ErrorCode::limit, "page pin count exhausted"));
            }
            ++frame.pins;
            frame.last_use = ++state_->clock;
            return PagePin{state_, index};
        }
        if (frame.pins == 0 &&
            (selected == state_->frames.size() || frame.last_use < state_->frames[selected].last_use)) {
            selected = index;
        }
    }
    if (selected == state_->frames.size()) {
        return std::unexpected(failure(ErrorCode::busy, "all buffer pool frames are pinned"));
    }
    try {
        state_->staging.resize(state_->file->page_bytes());
    } catch (const std::bad_alloc&) {
        return std::unexpected(failure(ErrorCode::limit, "insufficient memory to stage a page"));
    }
    if (auto loaded = state_->file->read_into(id, state_->staging); !loaded) {
        state_->poisoned = io_failure(loaded.error().code);
        return std::unexpected(std::move(loaded.error()));
    }
    auto& frame = state_->frames[selected];
    if (frame.dirty) {
        if (auto written = state_->file->write(frame.id, frame.payload); !written) {
            state_->poisoned = io_failure(written.error().code);
            return std::unexpected(std::move(written.error()));
        }
    }
    frame.payload.swap(state_->staging);
    frame.id = id;
    frame.pins = 1;
    frame.last_use = ++state_->clock;
    frame.dirty = false;
    return PagePin{state_, selected};
}

[[nodiscard]] Result<void> BufferPool::flush() {
    const std::lock_guard lock(state_->mutex);
    if (auto healthy = available(*state_); !healthy) {
        return healthy;
    }
    if (std::any_of(state_->frames.begin(), state_->frames.end(),
                    [](const auto& frame) { return frame.pins != 0; })) {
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
    for (auto& frame : state_->frames) {
        if (frame.id == id) {
            if (frame.pins != 0) {
                return std::unexpected(failure(ErrorCode::busy, "cannot invalidate a pinned page"));
            }
            frame.id = 0;
            frame.dirty = false;
            frame.last_use = 0;
            return {};
        }
    }
    return {};
}

std::size_t BufferPool::capacity() const noexcept {
    return state_->frames.size();
}

} // namespace glifistore::storage
