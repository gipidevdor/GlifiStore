// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/buffer_pool.hpp"
#include "glifistore/storage/page_file.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::storage::BufferPool;
using glifistore::storage::PageFile;
using glifistore::storage::PageId;
using glifistore::storage::PagePin;

void require(bool condition, std::string_view description) {
    if (!condition) {
        throw std::runtime_error(std::string(description));
    }
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

class Scratch {
  public:
    Scratch()
        : path_(std::filesystem::temp_directory_path() /
                ("glifistore-buffer-index-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
        require(std::filesystem::create_directory(path_), "create unique buffer test directory");
    }

    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }

    [[nodiscard]] std::shared_ptr<PageFile> create(std::string_view name, std::size_t pages) const {
        auto file = take(PageFile::open(path_ / name, 4096, pages + 1));
        for (PageId id = 1; id <= pages; ++id) {
            require(take(file->allocate()) == id, "fixture page allocation order");
        }
        return file;
    }

  private:
    std::filesystem::path path_;
};

void wrapped_directory_erase(const Scratch& scratch) {
    auto file = scratch.create("wrapped.pages", 76);
    auto pool = take(BufferPool::create(file, 11));
    // These IDs share home slot 31 in a 32-slot table, wrapping the cluster through slot zero.
    constexpr std::array<PageId, 3> cluster{21, 55, 76};
    for (const auto id : cluster) {
        auto pin = take(pool->pin(id));
        pin.mutable_bytes()[0] = static_cast<std::byte>(id);
    }
    success(pool->invalidate(cluster.front()));
    for (const auto id : {PageId{55}, PageId{76}}) {
        require(take(pool->pin(id)).bytes()[0] == static_cast<std::byte>(id),
                "wrapped backward shift preserves the remaining resident mapping");
    }
    require(take(pool->pin(cluster.front())).bytes()[0] == std::byte{},
            "invalidation discarded the dirty bytes of the erased page");
    {
        auto live = take(pool->pin(76));
        const auto invalidated = pool->invalidate(76);
        require(!invalidated && invalidated.error().code == ErrorCode::busy,
                "a wrapped directory entry remains protected by its pin");
    }
    success(pool->invalidate(55));
    require(take(pool->pin(76)).bytes()[0] == std::byte{76},
            "erasing an interior wrapped entry retains the next page");
}

void last_pin_not_release(const Scratch& scratch) {
    auto file = scratch.create("release-order.pages", 13);
    auto pool = take(BufferPool::create(file, 12));
    std::optional<PagePin> first{take(pool->pin(1))};
    std::optional<PagePin> second{take(pool->pin(2))};
    first->mutable_bytes()[0] = std::byte{11};
    second->mutable_bytes()[0] = std::byte{22};
    for (PageId id = 3; id <= 12; ++id) {
        require(take(pool->pin(id)).bytes()[0] == std::byte{}, "warm the remaining frames");
    }
    second.reset();
    first.reset();

    const auto bad = pool->pin(14);
    require(!bad && bad.error().code == ErrorCode::invalid_argument &&
                take(file->read(1))[0] == std::byte{} && take(file->read(2))[0] == std::byte{},
            "unallocated miss cannot write either dirty candidate");
    require(take(pool->pin(13)).bytes()[0] == std::byte{}, "load the replacement after rejected miss");
    require(take(file->read(1))[0] == std::byte{11} && take(file->read(2))[0] == std::byte{},
            "replacement uses the last successful pin time regardless of release and rejection order");
}

struct OracleFrame {
    PageId id = 0;
    std::uint64_t last_pin = 0;
    std::size_t pins = 0;
    std::byte first{};
    bool dirty = false;
};

struct OraclePin {
    std::size_t frame;
    PageId writeback;
};

class LinearOracle {
  public:
    LinearOracle(std::size_t capacity, std::size_t pages) : frames(capacity), disk(pages + 1) {}

    [[nodiscard]] std::expected<OraclePin, ErrorCode> pin(PageId id) {
        if (id == 0 || id > disk.size()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        auto selected = frames.size();
        for (std::size_t index = 0; index < frames.size(); ++index) {
            auto& frame = frames[index];
            if (frame.id == id) {
                ++frame.pins;
                frame.last_pin = ++clock_;
                return OraclePin{index, 0};
            }
            if (frame.pins == 0 &&
                (selected == frames.size() || frame.last_pin < frames[selected].last_pin)) {
                selected = index;
            }
        }
        if (selected == frames.size()) {
            return std::unexpected(ErrorCode::busy);
        }
        if (id == disk.size()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        auto& frame = frames[selected];
        const auto written = writeback(frame);
        frame = {id, ++clock_, 1, disk[id], false};
        return OraclePin{selected, written};
    }

    [[nodiscard]] bool flush() {
        if (std::ranges::any_of(frames, [](const auto& frame) { return frame.pins != 0; })) {
            return false;
        }
        for (auto& frame : frames) {
            static_cast<void>(writeback(frame));
        }
        return true;
    }

    [[nodiscard]] bool invalidate(PageId id) {
        for (auto& frame : frames) {
            if (frame.id == id) {
                if (frame.pins != 0) {
                    return false;
                }
                frame = {};
                break;
            }
        }
        return true;
    }

    std::vector<OracleFrame> frames;
    std::vector<std::byte> disk;

  private:
    [[nodiscard]] PageId writeback(OracleFrame& frame) {
        if (!frame.dirty) {
            return 0;
        }
        disk[frame.id] = frame.first;
        frame.dirty = false;
        return frame.id;
    }

    std::uint64_t clock_ = 0;
};

void compare_randomized_linear_oracle(const Scratch& scratch, std::size_t capacity) {
    constexpr std::size_t kPages = 43;
    auto file = scratch.create("oracle-" + std::to_string(capacity) + ".pages", kPages);
    auto pool = take(BufferPool::create(file, capacity));
    LinearOracle reference(capacity, kPages);

    struct PinSlot {
        std::optional<PagePin> actual;
        std::size_t ordinal = 0;
    };

    std::array<PinSlot, 21> pins;
    auto release = [&](PinSlot& slot) {
        if (slot.actual) {
            --reference.frames[slot.ordinal].pins;
            slot.actual.reset();
        }
    };

    std::uint32_t random = 0x509FA247U;
    const auto next = [&]() {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return random;
    };
    const auto verify_disk = [&](PageId id) {
        require(take(file->read(id))[0] == reference.disk[id], "file bytes match the reference dirty state");
    };

    for (unsigned step = 0; step < 2000; ++step) {
        const auto action = next() % 32;
        const auto id = static_cast<PageId>(next() % (kPages + 2));
        auto& slot = pins[next() % pins.size()];
        if (action < 24) {
            release(slot);
            const auto expected = reference.pin(id);
            auto actual = pool->pin(id);
            if (!expected) {
                require(!actual && actual.error().code == expected.error(),
                        "pin error matches linear reference");
                continue;
            }
            slot.actual = take(std::move(actual));
            slot.ordinal = expected->frame;
            if (expected->writeback != 0) {
                verify_disk(expected->writeback);
            }
            auto& frame = reference.frames[slot.ordinal];
            require(slot.actual->bytes()[0] == frame.first, "resident pin bytes match the linear reference");
            if (step % 3 == 0) {
                frame.first = static_cast<std::byte>((step % 255) + 1);
                frame.dirty = true;
                slot.actual->mutable_bytes()[0] = frame.first;
            }
        } else if (action < 28) {
            release(slot);
        } else if (action < 31) {
            const auto expected = reference.invalidate(id);
            const auto actual = pool->invalidate(id);
            require(expected ? actual.has_value() : !actual && actual.error().code == ErrorCode::busy,
                    "invalidation matches the linear reference");
        } else {
            const auto expected = reference.flush();
            const auto actual = pool->flush();
            require(expected ? actual.has_value() : !actual && actual.error().code == ErrorCode::busy,
                    "flush matches the linear reference");
        }
    }
    for (auto& slot : pins) {
        release(slot);
    }
    require(reference.flush(), "release all oracle pins before final flush");
    success(pool->flush());
    for (PageId id = 1; id <= kPages; ++id) {
        verify_disk(id);
    }
}

} // namespace

int main() {
    try {
        const Scratch scratch;
        wrapped_directory_erase(scratch);
        last_pin_not_release(scratch);
        compare_randomized_linear_oracle(scratch, 8);
        compare_randomized_linear_oracle(scratch, 17);
        std::cout
            << "Buffer index passed wrapped-cluster, exact pin ordering and 4,000 linear-oracle steps\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
