// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/core/codec.hpp"
#include "storage/crc32c.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace glifistore::detail {

/// Checked encounter ordinals for one private row spool. Calls stay on its owning thread.
class PagedRowOffsets {
    static constexpr std::size_t kPageBytes = 4096;
    static constexpr std::size_t kIdentityBytes = sizeof(std::uint64_t) + sizeof(std::uint32_t);
    static constexpr std::size_t kHeaderBytes = kIdentityBytes + sizeof(std::uint32_t);
    static constexpr std::size_t kWindows = 4;
    using Page = std::array<std::byte, kPageBytes>;

  public:
    static constexpr std::size_t kPrefixRows = 4096;
    static constexpr std::size_t kRowsPerPage = (kPageBytes - kHeaderBytes) / sizeof(std::uint64_t);

    class Checkpoint {
      public:
        Checkpoint(Checkpoint&& other) noexcept
            : owner_(std::exchange(other.owner_, nullptr)), count_(other.count_), previous_(other.previous_),
              partial_(std::move(other.partial_)) {}

        Checkpoint& operator=(Checkpoint&&) = delete;
        Checkpoint(const Checkpoint&) = delete;
        Checkpoint& operator=(const Checkpoint&) = delete;

      private:
        friend class PagedRowOffsets;

        explicit Checkpoint(const PagedRowOffsets& owner) noexcept
            : owner_(&owner), count_(owner.count_), previous_(owner.previous_) {}

        const PagedRowOffsets* owner_;
        std::size_t count_;
        std::uint64_t previous_;
        std::optional<Page> partial_;
    };

    PagedRowOffsets(std::size_t row_limit, std::uint64_t row_bytes) noexcept
        : row_limit_(row_limit), row_bytes_(row_bytes) {}

    [[nodiscard]] std::size_t size() const noexcept {
        return count_;
    }

    [[nodiscard]] bool has_pages() const noexcept {
        return sealed_pages(count_) != 0;
    }

    /// Only the unsealed page can be overwritten by further appends.
    [[nodiscard]] Checkpoint checkpoint() const noexcept {
        Checkpoint saved(*this);
        if (count_ > kPrefixRows && (count_ - kPrefixRows) % kRowsPerPage != 0) {
            assert(backing_);
            saved.partial_.emplace(backing_->tail);
        }
        return saved;
    }

    /// Hide discarded pages and restore the old partial window without native I/O.
    void restore(Checkpoint&& saved) noexcept {
        assert(saved.owner_ == this && saved.count_ <= count_);
        const auto retained = std::min(saved.count_, kPrefixRows);
        prefix_.erase(prefix_.begin() + static_cast<std::ptrdiff_t>(retained), prefix_.end());
        if (backing_) {
            if (saved.partial_) {
                backing_->tail = *saved.partial_;
            }
            const auto sealed = sealed_pages(saved.count_);
            for (auto& window : backing_->windows) {
                if (window.block && *window.block >= sealed) {
                    window.block.reset();
                }
            }
        }
        count_ = saved.count_;
        previous_ = saved.previous_;
        saved.owner_ = nullptr;
    }

    /// Accept a coordinate only after any completed page transfer succeeds.
    [[nodiscard]] Result<void> append(std::uint64_t offset) try {
        if (count_ >= row_limit_) {
            return failure_with_optional_text(ErrorCode::limit,
                                              "private SQL offset directory exceeds its row limit");
        }
        if (offset >= row_bytes_ || (count_ == 0 ? offset != 0 : offset <= previous_)) {
            return corrupt();
        }
        if (count_ < kPrefixRows) {
            prefix_.push_back(offset);
        } else {
            if (!backing_) {
                backing_ = std::make_unique<Backing>();
            }
            const auto relative = count_ - kPrefixRows;
            const auto slot = relative % kRowsPerPage;
            const auto bytes = std::span{backing_->tail}.subspan(kHeaderBytes + slot * sizeof(offset));
            core::write_le(bytes.first<sizeof(offset)>(), offset);
            if (slot + 1 == kRowsPerPage) {
                if (auto sealed = seal(relative / kRowsPerPage); !sealed) {
                    return sealed;
                }
            }
        }
        ++count_;
        previous_ = offset;
        return {};
    } catch (const std::bad_alloc&) {

        return failure_with_optional_text(ErrorCode::limit, "cannot allocate private SQL offset directory");
    }

    /// Resolve bounded private storage independently from any row payload.
    [[nodiscard]] Result<std::uint64_t> at(std::size_t ordinal) const {
        if (ordinal >= count_) {
            return corrupt();
        }
        if (ordinal < prefix_.size()) {
            return prefix_[ordinal];
        }
        const auto relative = ordinal - kPrefixRows;
        const auto block = relative / kRowsPerPage;
        const auto slot = relative % kRowsPerPage;
        const auto sealed = sealed_pages(count_);
        if (block == sealed) {
            return coordinate(backing_->tail, slot);
        }
        auto page = fault(block);
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        return coordinate(**page, slot);
    }

  private:
    [[nodiscard]] static std::size_t sealed_pages(std::size_t count) noexcept {
        return count > kPrefixRows ? (count - kPrefixRows) / kRowsPerPage : 0;
    }

    struct Window {
        std::optional<std::size_t> block;
        Page bytes{};
    };

    struct Backing {
        std::unique_ptr<vfs::detail::NativeFile> file;
        Page tail{};
        std::array<Window, kWindows> windows{};
        std::size_t replacement = 0;
    };

    [[nodiscard]] static std::unexpected<Error> corrupt() noexcept {
        return failure_with_optional_text(ErrorCode::corruption, "invalid private SQL frame coordinate");
    }

    [[nodiscard]] static Result<std::uint64_t> page_position(std::size_t block) {
        constexpr auto ceiling = platform::NativeFileBackend::maximum_offset();
        static_assert(ceiling >= kPageBytes);
        auto position =
            core::checked_multiply(static_cast<std::uint64_t>(block), static_cast<std::uint64_t>(kPageBytes));
        if (!position || *position > ceiling - kPageBytes) {
            return failure_with_optional_text(ErrorCode::limit,
                                              "private SQL offset page exceeds file extent");
        }
        return position;
    }

    [[nodiscard]] static std::uint32_t checksum(std::span<const std::byte, kPageBytes> page) noexcept {
        storage::detail::StorageCrc32c result;
        result.update(page.first<kIdentityBytes>());
        result.update(page.subspan<kHeaderBytes>());
        return result.checksum();
    }

    [[nodiscard]] Result<std::uint64_t> coordinate(const Page& page, std::size_t slot) const {
        const auto bytes = std::span{page}.subspan(kHeaderBytes + slot * sizeof(std::uint64_t));
        const auto offset = core::read_le<std::uint64_t>(bytes.first<sizeof(std::uint64_t)>());
        if (offset == 0 || offset >= row_bytes_) {
            return corrupt();
        }
        return offset;
    }

    [[nodiscard]] Result<void> seal(std::size_t block) {
        auto position = page_position(block);
        if (!position) {
            return std::unexpected(std::move(position.error()));
        }
        if (!backing_->file) {
            auto opened = vfs::detail::open_private_scratch_file();
            if (!opened) {
                return std::unexpected(std::move(opened.error()));
            }
            backing_->file = std::move(*opened);
        }
        std::span bytes{backing_->tail};
        core::write_le(bytes.first<sizeof(std::uint64_t)>(), static_cast<std::uint64_t>(block));
        core::write_le(bytes.subspan<sizeof(std::uint64_t), sizeof(std::uint32_t)>(),
                       static_cast<std::uint32_t>(kRowsPerPage));
        core::write_le(bytes.subspan<kIdentityBytes, sizeof(std::uint32_t)>(), checksum(bytes));
        return backing_->file->write(*position, bytes);
    }

    [[nodiscard]] Result<const Page*> fault(std::size_t block) const {
        auto& store = *backing_;
        for (const auto& window : store.windows) {
            if (window.block == block) {
                return &window.bytes;
            }
        }
        auto position = page_position(block);
        if (!position) {
            return std::unexpected(std::move(position.error()));
        }
        auto& window = store.windows[store.replacement];
        window.block.reset();
        if (auto loaded = store.file->read(*position, window.bytes); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        const std::span bytes{window.bytes};
        if (core::read_le<std::uint64_t>(bytes.first<sizeof(std::uint64_t)>()) != block ||
            core::read_le<std::uint32_t>(bytes.subspan<sizeof(std::uint64_t), sizeof(std::uint32_t)>()) !=
                kRowsPerPage ||
            core::read_le<std::uint32_t>(bytes.subspan<kIdentityBytes, sizeof(std::uint32_t)>()) !=
                checksum(bytes)) {
            return corrupt();
        }
        window.block = block;
        store.replacement = (store.replacement + 1) % kWindows;
        return &window.bytes;
    }

    const std::size_t row_limit_;
    const std::uint64_t row_bytes_;
    std::size_t count_ = 0;
    std::uint64_t previous_ = 0;
    std::vector<std::uint64_t> prefix_;
    std::unique_ptr<Backing> backing_;
};

} // namespace glifistore::detail
