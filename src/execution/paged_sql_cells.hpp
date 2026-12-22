// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/core/codec.hpp"
#include "storage/crc32c.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <bit>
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
    using Page = std::array<std::byte, kPageBytes>;

  public:
    static constexpr std::size_t kEntriesPerPage = kSlots;
    static constexpr std::size_t kResidentEntries = 16 * 1024;
    static constexpr std::size_t kMaxDenseEntries = 30'000'000;

    [[nodiscard]] static Result<PagedSqlCells> open(std::size_t count, std::size_t windows = kWindows) {
        return open_bounded(count, windows, kMaxEntries);
    }

    /// Admit the wider extent of a complete checked typed source independently of scalar intermediates.
    [[nodiscard]] static Result<PagedSqlCells> open_dense(std::size_t count, std::size_t windows = kWindows) {
        return open_bounded(count, windows, kMaxDenseEntries);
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

    /// Check the entire cell interval first. On transfer rejection, only private output may be partial.
    [[nodiscard]] Result<void> read_range(std::size_t first, std::span<std::int64_t> values) const {
        if (first > count_ || values.size() > count_ - first) {
            return invalid();
        }
        while (!values.empty()) {
            auto window = acquire(first / kSlots);
            if (!window) {
                return std::unexpected(std::move(window.error()));
            }
            const auto cells = std::min(values.size(), kSlots - first % kSlots);
            const auto bytes = std::span{std::as_const((*window)->bytes)}.subspan(
                slot_position(first), cells * sizeof(std::uint64_t));
            decode_cells(bytes, values.first(cells));
            first += cells;
            values = values.subspan(cells);
        }
        return {};
    }

    /// A failed transfer can change private page bytes; the caller owns append publication and rejection.
    [[nodiscard]] Result<void> write_range(std::size_t first, std::span<const std::int64_t> values) {
        if (first > count_ || values.size() > count_ - first) {
            return invalid();
        }
        while (!values.empty()) {
            auto window = acquire(first / kSlots);
            if (!window) {
                return std::unexpected(std::move(window.error()));
            }
            const auto cells = std::min(values.size(), kSlots - first % kSlots);
            auto bytes =
                std::span{(*window)->bytes}.subspan(slot_position(first), cells * sizeof(std::uint64_t));
            encode_cells(bytes, values.first(cells));
            (*window)->dirty = true;
            first += cells;
            values = values.subspan(cells);
        }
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
        decode_cells(bytes.first(Width * sizeof(std::uint64_t)), values);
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
        encode_cells(bytes.first(Width * sizeof(std::uint64_t)), values);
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
        Backing(std::size_t count, std::size_t entries)
            : written(entries / kSlots + static_cast<std::size_t>(entries % kSlots != 0)), windows(count) {}

        std::unique_ptr<vfs::detail::NativeFile> file;
        std::vector<bool> written;
        std::vector<Window> windows;
        std::size_t latest = 0;
        std::size_t replacement = 0;
    };

    explicit PagedSqlCells(std::size_t count, std::unique_ptr<Backing> backing) noexcept
        : count_(count), backing_(std::move(backing)) {}

    [[nodiscard]] static Result<PagedSqlCells> open_bounded(std::size_t count, std::size_t windows,
                                                            std::size_t limit) try {
        if (count > limit || windows == 0 || windows > kWindows) {
            return failure_with_optional_text(ErrorCode::limit, "private SQL cells exceed their extent");
        }
        return PagedSqlCells{count, std::make_unique<Backing>(windows, count)};
    } catch (const std::bad_alloc&) {

        return failure_with_optional_text(ErrorCode::limit, "cannot allocate private SQL cell windows");
    }

    static void decode_cells(std::span<const std::byte> bytes, std::span<std::int64_t> values) noexcept {
        for (std::size_t cell = 0; cell < values.size(); ++cell) {
            values[cell] = std::bit_cast<std::int64_t>(core::read_le<std::uint64_t>(
                bytes.subspan(cell * sizeof(std::uint64_t)).first<sizeof(std::uint64_t)>()));
        }
    }

    static void encode_cells(std::span<std::byte> bytes, std::span<const std::int64_t> values) noexcept {
        for (std::size_t cell = 0; cell < values.size(); ++cell) {
            core::write_le(bytes.subspan(cell * sizeof(std::uint64_t)).first<sizeof(std::uint64_t)>(),
                           std::bit_cast<std::uint64_t>(values[cell]));
        }
    }

    [[nodiscard]] static std::unexpected<Error> invalid() noexcept {
        return failure_with_optional_text(ErrorCode::corruption, "invalid private SQL cell page");
    }

    [[nodiscard]] static std::size_t slot_position(std::size_t index) noexcept {
        return kHeaderBytes + (index % kSlots) * sizeof(std::uint64_t);
    }

    [[nodiscard]] static std::uint64_t page_position(std::size_t block) noexcept {
        constexpr auto max_pages = (kMaxDenseEntries + kSlots - 1) / kSlots;
        static_assert(max_pages <= platform::NativeFileBackend::maximum_offset() / kPageBytes);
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
        store.written[block] = true;
        window.dirty = false;
        return {};
    }

    [[nodiscard]] Result<Window*> acquire(std::size_t block) const {
        auto& store = *backing_;
        if (block >= store.written.size()) {
            return invalid();
        }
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
        if (store.written[block]) {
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
