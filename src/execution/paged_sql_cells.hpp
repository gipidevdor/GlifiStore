// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/core/codec.hpp"
#include "storage/crc32c.hpp"
#include "vfs/native_file.hpp"

#include <array>
#include <bit>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace glifistore::detail {

/// Single-threaded private fixed-width cells with independent checked scratch pages.
class PagedSqlCells {
    static constexpr std::size_t kPageBytes = 4096;
    static constexpr std::size_t kIdentityBytes = sizeof(std::uint64_t) + sizeof(std::uint32_t);
    static constexpr std::size_t kHeaderBytes = kIdentityBytes + sizeof(std::uint32_t);
    static constexpr std::size_t kSlots = (kPageBytes - kHeaderBytes) / sizeof(std::uint64_t);
    static constexpr std::size_t kWindows = 16;
    static constexpr std::size_t kMaxEntries = 1'000'000;
    static constexpr std::size_t kMaxPages = (kMaxEntries + kSlots - 1) / kSlots;
    using Page = std::array<std::byte, kPageBytes>;

  public:
    static constexpr std::size_t kEntriesPerPage = kSlots;
    static constexpr std::size_t kResidentEntries = 16 * 1024;

    [[nodiscard]] static Result<PagedSqlCells> open(std::size_t count, std::size_t windows = kWindows) try {
        if (count > kMaxEntries || windows == 0 || windows > kWindows) {
            return failure_with_optional_text(ErrorCode::limit, "private SQL cells exceed their extent");
        }
        return PagedSqlCells{count, std::make_unique<Backing>(windows)};
    } catch (const std::bad_alloc&) {

        return failure_with_optional_text(ErrorCode::limit, "cannot allocate private SQL cell windows");
    }

    [[nodiscard]] Result<std::int64_t> read(std::size_t index) const {
        if (index >= count_) {
            return invalid();
        }
        auto window = acquire(index / kSlots);
        if (!window) {
            return std::unexpected(std::move(window.error()));
        }
        const auto bytes = std::span{std::as_const((*window)->bytes)}.subspan(slot_position(index));
        return std::bit_cast<std::int64_t>(
            core::read_le<std::uint64_t>(bytes.first<sizeof(std::uint64_t)>()));
    }

    [[nodiscard]] Result<void> write(std::size_t index, std::int64_t value) {
        if (index >= count_) {
            return invalid();
        }
        auto window = acquire(index / kSlots);
        if (!window) {
            return std::unexpected(std::move(window.error()));
        }
        auto bytes = std::span{(*window)->bytes}.subspan(slot_position(index));
        core::write_le(bytes.first<sizeof(std::uint64_t)>(), std::bit_cast<std::uint64_t>(value));
        (*window)->dirty = true;
        return {};
    }

    /// Decode one complete record from a single checked window. The count is in cells.
    template <std::size_t Width>
        requires(Width != 0 && kSlots % Width == 0)
    [[nodiscard]] Result<std::array<std::int64_t, Width>> read_record(std::size_t index) const {
        if (index >= count_ / Width) {
            return invalid();
        }
        const auto first = index * Width;
        auto window = acquire(first / kSlots);
        if (!window) {
            return std::unexpected(std::move(window.error()));
        }
        const auto bytes = std::span{std::as_const((*window)->bytes)}.subspan(slot_position(first));
        std::array<std::int64_t, Width> values;
        for (std::size_t cell = 0; cell < Width; ++cell) {
            values[cell] = std::bit_cast<std::int64_t>(core::read_le<std::uint64_t>(
                bytes.subspan(cell * sizeof(std::uint64_t)).template first<sizeof(std::uint64_t)>()));
        }
        return values;
    }

    /// Replace one complete record without changing its page or ordinal.
    template <std::size_t Width>
        requires(Width != 0 && kSlots % Width == 0)
    [[nodiscard]] Result<void> write_record(std::size_t index,
                                            const std::array<std::int64_t, Width>& values) {
        if (index >= count_ / Width) {
            return invalid();
        }
        const auto first = index * Width;
        auto window = acquire(first / kSlots);
        if (!window) {
            return std::unexpected(std::move(window.error()));
        }
        auto bytes = std::span{(*window)->bytes}.subspan(slot_position(first));
        for (std::size_t cell = 0; cell < Width; ++cell) {
            core::write_le(
                bytes.subspan(cell * sizeof(std::uint64_t)).template first<sizeof(std::uint64_t)>(),
                std::bit_cast<std::uint64_t>(values[cell]));
        }
        (*window)->dirty = true;
        return {};
    }

  private:
    struct Window {
        Page bytes{};
        std::optional<std::size_t> block;
        bool dirty = false;
    };

    struct Backing {
        explicit Backing(std::size_t count) : windows(count) {}

        std::unique_ptr<vfs::detail::NativeFile> file;
        std::bitset<kMaxPages> written;
        std::vector<Window> windows;
        std::size_t latest = 0;
        std::size_t replacement = 0;
    };

    explicit PagedSqlCells(std::size_t count, std::unique_ptr<Backing> backing) noexcept
        : count_(count), backing_(std::move(backing)) {}

    [[nodiscard]] static std::unexpected<Error> invalid() noexcept {
        return failure_with_optional_text(ErrorCode::corruption, "invalid private SQL cell page");
    }

    [[nodiscard]] static std::size_t slot_position(std::size_t index) noexcept {
        return kHeaderBytes + (index % kSlots) * sizeof(std::uint64_t);
    }

    [[nodiscard]] static std::uint64_t page_position(std::size_t block) noexcept {
        static_assert(kMaxPages <= platform::NativeFileBackend::maximum_offset() / kPageBytes);
        return static_cast<std::uint64_t>(block) * kPageBytes;
    }

    [[nodiscard]] static std::uint32_t checksum(std::span<const std::byte, kPageBytes> page) noexcept {
        storage::detail::StorageCrc32c result;
        result.update(page.first<kIdentityBytes>());
        result.update(page.subspan<kHeaderBytes>());
        return result.checksum();
    }

    [[nodiscard]] static bool matches(std::span<const std::byte, kPageBytes> bytes,
                                      std::size_t block) noexcept {
        return core::read_le<std::uint64_t>(bytes.first<sizeof(std::uint64_t)>()) == block &&
               core::read_le<std::uint32_t>(bytes.subspan<sizeof(std::uint64_t), sizeof(std::uint32_t)>()) ==
                   kSlots &&
               core::read_le<std::uint32_t>(bytes.subspan<kIdentityBytes, sizeof(std::uint32_t)>()) ==
                   checksum(bytes);
    }

    [[nodiscard]] Result<void> flush(Window& window) const {
        if (!window.dirty) {
            return {};
        }
        auto& store = *backing_;
        if (!store.file) {
            auto opened = vfs::detail::open_private_scratch_file();
            if (!opened) {
                return std::unexpected(std::move(opened.error()));
            }
            store.file = std::move(*opened);
        }
        const auto block = *window.block;
        std::span bytes{window.bytes};
        core::write_le(bytes.first<sizeof(std::uint64_t)>(), static_cast<std::uint64_t>(block));
        core::write_le(bytes.subspan<sizeof(std::uint64_t), sizeof(std::uint32_t)>(),
                       static_cast<std::uint32_t>(kSlots));
        core::write_le(bytes.subspan<kIdentityBytes, sizeof(std::uint32_t)>(), checksum(bytes));
        if (auto written = store.file->write(page_position(block), bytes); !written) {
            return written;
        }
        store.written.set(block);
        window.dirty = false;
        return {};
    }

    [[nodiscard]] Result<Window*> acquire(std::size_t block) const {
        auto& store = *backing_;
        if (auto& latest = store.windows[store.latest]; latest.block == block) {
            return &latest;
        }
        for (std::size_t index = 0; index < store.windows.size(); ++index) {
            auto& candidate = store.windows[index];
            if (candidate.block == block) {
                store.latest = index;
                return &candidate;
            }
        }
        auto& window = store.windows[store.replacement];
        if (auto flushed = flush(window); !flushed) {
            return std::unexpected(std::move(flushed.error()));
        }
        window.block.reset();
        if (store.written.test(block)) {
            if (auto loaded = store.file->read(page_position(block), window.bytes); !loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
            if (!matches(window.bytes, block)) {
                return invalid();
            }
        } else {
            window.bytes.fill(std::byte{});
        }
        window.block = block;
        store.latest = store.replacement;
        store.replacement = (store.replacement + 1) % store.windows.size();
        return &window;
    }

    std::size_t count_;
    std::unique_ptr<Backing> backing_;
};

} // namespace glifistore::detail
