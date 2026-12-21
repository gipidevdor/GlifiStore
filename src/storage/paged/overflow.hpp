// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace glifistore::storage::paged {

inline constexpr std::size_t kOverflowChunkBytes = kPagePayloadBytes - 40;
inline constexpr std::size_t kMaxOverflowChunks = (kPagePayloadBytes - 40) / 16;
inline constexpr std::uint64_t kMaxOverflowBytes = kMaxOverflowChunks * kOverflowChunkBytes;
static_assert(kMaxOverflowBytes <= std::numeric_limits<std::size_t>::max());

struct OverflowOwner {
    std::uint64_t table;
    std::uint64_t row;
    std::uint32_t column;
    std::uint64_t logical_bytes;
    bool operator==(const OverflowOwner&) const = default;
};

/// A checked leaf index. The view borrows immutable bytes from the supplied paged image.
class OverflowIndexView {
  public:
    [[nodiscard]] static Result<OverflowIndexView> open(std::span<const std::byte> page, PageRef ref,
                                                        Identity identity, OverflowOwner owner);

    /// Expose the checked value coordinate shared by every chunk.
    [[nodiscard]] OverflowOwner owner() const noexcept {
        return owner_;
    }

    /// Expose the database identity against which fragments must be opened.
    [[nodiscard]] Identity identity() const noexcept {
        return identity_;
    }

    /// Return the admitted chunk count for the logical value.
    [[nodiscard]] std::size_t size() const noexcept {
        return count_;
    }

    [[nodiscard]] std::optional<PageRef> chunk(std::size_t ordinal) const noexcept;

  private:
    friend class File;
    friend Result<std::span<const std::byte>> decode_overflow_chunk(std::span<const std::byte>, PageRef,
                                                                    Identity, OverflowOwner, std::uint32_t);

    /// Only the checked envelope reader may bypass the raw page decoder.
    [[nodiscard]] static Result<OverflowIndexView> open_body(std::span<const std::byte> body, PageRef ref,
                                                             Identity identity, OverflowOwner owner);
    [[nodiscard]] static Result<std::span<const std::byte>> open_chunk_body(std::span<const std::byte> body,
                                                                            PageRef ref, Identity identity,
                                                                            OverflowOwner owner,
                                                                            std::uint32_t ordinal);

    /// Keep the validated directory bytes borrowed and its ownership tuple by value.
    OverflowIndexView(std::span<const std::byte> body, OverflowOwner owner, Identity identity,
                      std::size_t count) noexcept
        : body_(body), owner_(owner), identity_(identity), count_(count) {}

    std::span<const std::byte> body_;
    OverflowOwner owner_;
    Identity identity_;
    std::size_t count_;
};

[[nodiscard]] Result<PageImage> encode_overflow_index(PageRef ref, Identity identity, OverflowOwner owner,
                                                      std::span<const PageRef> chunks);
[[nodiscard]] Result<PageImage> encode_overflow_chunk(PageRef ref, Identity identity, OverflowOwner owner,
                                                      std::uint32_t ordinal,
                                                      std::span<const std::byte> bytes);

/// Returns only the checked chunk bytes, borrowing the supplied immutable page.
[[nodiscard]] Result<std::span<const std::byte>> decode_overflow_chunk(std::span<const std::byte> page,
                                                                       PageRef ref, Identity identity,
                                                                       OverflowOwner owner,
                                                                       std::uint32_t ordinal);

/// Copy the reached checked chunks in logical order into caller-owned private staging.
template <typename Reader>
    requires requires(Reader& reader, PageRef ref, std::uint32_t ordinal, PageImage& scratch) {
        { reader(ref, ordinal, scratch) } -> std::same_as<Result<std::span<const std::byte>>>;
    }
[[nodiscard]] Result<void> read_checked_overflow_into(const OverflowIndexView& index, std::uint64_t offset,
                                                      std::span<std::byte> output, Reader&& read_chunk) {
    const auto owner = index.owner();
    if (offset > owner.logical_bytes || output.size() > owner.logical_bytes - offset) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "range exceeds paged overflow value"});
    }
    PageImage scratch;
    std::size_t written = 0;
    while (written < output.size()) {
        const auto ordinal = static_cast<std::uint32_t>(offset / kOverflowChunkBytes);
        const auto ref = index.chunk(ordinal);
        if (!ref) {
            return std::unexpected(Error{ErrorCode::corruption, "missing paged overflow chunk reference"});
        }
        auto chunk = read_chunk(*ref, ordinal, scratch);
        if (!chunk) {
            return std::unexpected(std::move(chunk.error()));
        }
        const auto skip = static_cast<std::size_t>(offset % kOverflowChunkBytes);
        const auto expected =
            std::min<std::uint64_t>(kOverflowChunkBytes, owner.logical_bytes - (offset - skip));
        if (chunk->size() != expected) {
            return page_error(ErrorCode::corruption, "checked overflow chunk extent differs");
        }
        const auto count = std::min(chunk->size() - skip, output.size() - written);
        std::ranges::copy(chunk->subspan(skip, count), output.subspan(written).begin());
        written += count;
        offset += count;
    }
    return {};
}

/// Fill caller-owned staging bytes from untyped checked page callbacks.
template <typename Reader>
    requires requires(Reader& reader, PageRef ref, PageKind kind, std::span<std::byte> output) {
        { reader(ref, kind, output) } -> std::same_as<Result<void>>;
    }
[[nodiscard]] Result<void> read_overflow_into(const OverflowIndexView& index, std::uint64_t offset,
                                              std::span<std::byte> output, Reader&& read_page) {
    return read_checked_overflow_into(
        index, offset, output,
        [&](PageRef ref, std::uint32_t ordinal, PageImage& scratch) -> Result<std::span<const std::byte>> {
            if (auto read = read_page(ref, PageKind::overflow_chunk, scratch); !read) {
                return std::unexpected(std::move(read.error()));
            }
            return decode_overflow_chunk(scratch, ref, index.identity(), index.owner(), ordinal);
        });
}

/// The callback retains an admitted immutable snapshot and fills one complete scratch page.
template <typename Reader>
    requires requires(Reader& reader, PageRef ref, PageKind kind, std::span<std::byte> output) {
        { reader(ref, kind, output) } -> std::same_as<Result<void>>;
    }
[[nodiscard]] Result<std::vector<std::byte>>
read_overflow_range(const OverflowIndexView& index, std::uint64_t offset, std::uint64_t length,
                    std::size_t byte_budget, Reader&& read_page) try {
    const auto owner = index.owner();
    if (offset > owner.logical_bytes || length > owner.logical_bytes - offset) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "range exceeds paged overflow value"});
    }
    if (length > byte_budget) {
        return std::unexpected(Error{ErrorCode::limit, "range exceeds paged overflow byte budget"});
    }
    std::vector<std::byte> result(static_cast<std::size_t>(length));
    if (auto read = read_overflow_into(index, offset, result, read_page); !read) {
        return std::unexpected(std::move(read.error()));
    }
    return result;
} catch (const std::bad_alloc&) {

    return glifistore::detail::failure_with_optional_text(ErrorCode::limit,
                                                          "cannot allocate paged overflow range");
}

} // namespace glifistore::storage::paged
