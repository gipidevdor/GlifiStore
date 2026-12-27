// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/overflow.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

namespace paged = glifistore::storage::paged;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;

constexpr paged::Identity kDatabase{70, 91};
constexpr paged::PageRef kIndex{473, 8};
constexpr std::array kRefs{paged::PageRef{470, 7}, paged::PageRef{469, 8}};
constexpr paged::OverflowOwner kOwner{37, 83, 0, paged::kOverflowChunkBytes + 5};
constexpr std::array kTail{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}, std::byte{5}};

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Requires the checked error code so a different failure does not satisfy the witness.
template <typename T> void rejects(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Writes a fixed-width field into the independent wire fixture.
template <typename T> void put(std::span<std::byte> bytes, std::size_t offset, T value) {
    static_assert(std::is_unsigned_v<T>);
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        bytes[offset + index] = static_cast<std::byte>(value % 256U);
        value = static_cast<T>(value / 256U);
    }
}

/// Assembles the independent overflow chunk prefix used by decoder tests.
void prefix(std::span<std::byte> body, std::uint32_t count_or_ordinal) {
    put(body, 0, std::uint16_t{1});
    put(body, 4, count_or_ordinal);
    put(body, 8, kOwner.table);
    put(body, 16, kOwner.row);
    put(body, 24, kOwner.column);
    put(body, 32, kOwner.logical_bytes);
}

/// Checks that index prefix and ordinal references match independent bytes.
void canonical_index() {
    const auto index = take(paged::encode_overflow_index(kIndex, kDatabase, kOwner, kRefs));
    std::array<std::byte, 72> body{};
    prefix(body, 2);
    put(body, 40, kRefs[0].id);
    put(body, 48, kRefs[0].birth);
    put(body, 56, kRefs[1].id);
    put(body, 64, kRefs[1].birth);
    require(index == take(paged::encode_page(paged::PageKind::overflow_index, kIndex, kDatabase, body)),
            "index prefix and ordinal references match independent bytes");
    const auto view = take(paged::OverflowIndexView::open(index, kIndex, kDatabase, kOwner));
    require(view.owner() == kOwner && view.identity() == kDatabase && view.size() == 2 &&
                view.chunk(0) == kRefs[0] && view.chunk(1) == kRefs[1] && !view.chunk(2),
            "index preserves identity and ordinal order rather than sorting the references");

    auto owner = kOwner;
    owner.column = 24;
    rejects(paged::OverflowIndexView::open(index, kIndex, kDatabase, owner), ErrorCode::corruption,
            "owner comparison binds the zero-based column ordinal");
    rejects(paged::OverflowIndexView::open(index, {kIndex.id, kIndex.birth + 1}, kDatabase, kOwner),
            ErrorCode::corruption, "index birth is bound");
    rejects(paged::OverflowIndexView::open(index, kIndex, {72, 91}, kOwner), ErrorCode::corruption,
            "index database identity is bound");
    auto references = kRefs;
    references[1].id = references[0].id;
    rejects(paged::encode_overflow_index(kIndex, kDatabase, kOwner, references), ErrorCode::invalid_argument,
            "duplicate physical IDs reject even with distinct births");
    put(body, 56, references[0].id);
    const auto duplicate = take(paged::encode_page(paged::PageKind::overflow_index, kIndex, kDatabase, body));
    rejects(paged::OverflowIndexView::open(duplicate, kIndex, kDatabase, kOwner), ErrorCode::corruption,
            "correctly sealed duplicate references still reject");
    references[1] = {kIndex.id, kIndex.birth};
    rejects(paged::encode_overflow_index(kIndex, kDatabase, kOwner, references), ErrorCode::invalid_argument,
            "index cannot point to its own address");
    references[1] = {kRefs[1].id, kIndex.birth + 1};
    rejects(paged::encode_overflow_index(kIndex, kDatabase, kOwner, references), ErrorCode::invalid_argument,
            "a future child birth rejects");

    owner = kOwner;
    owner.logical_bytes = paged::kMaxOverflowBytes;
    std::vector<paged::PageRef> full(paged::kMaxOverflowChunks);
    for (std::size_t ordinal = 0; ordinal < full.size(); ++ordinal) {
        full[ordinal] = {kIndex.id + ordinal + 1, kIndex.birth};
    }
    const auto maximum = take(paged::encode_overflow_index(kIndex, kDatabase, owner, full));
    require(take(paged::OverflowIndexView::open(maximum, kIndex, kDatabase, owner)).size() == full.size(),
            "maximum leaf capacity is admitted");
    ++owner.logical_bytes;
    rejects(paged::encode_overflow_index(kIndex, kDatabase, owner, full), ErrorCode::limit,
            "the next logical byte requires another leaf");
}

/// Checks that final short chunk matches independent bytes.
void canonical_chunk() {
    const auto page = take(paged::encode_overflow_chunk(kRefs[1], kDatabase, kOwner, 1, kTail));
    std::array<std::byte, 45> body{};
    prefix(body, 1);
    std::ranges::copy(kTail, body.begin() + 40);
    require(page == take(paged::encode_page(paged::PageKind::overflow_chunk, kRefs[1], kDatabase, body)),
            "final short chunk matches independent bytes");
    const auto decoded = take(paged::decode_overflow_chunk(page, kRefs[1], kDatabase, kOwner, 1));
    require(decoded.data() == page.data() + 104 && std::ranges::equal(decoded, kTail),
            "decoded tail borrows the checked body");
    rejects(paged::decode_overflow_chunk(page, kRefs[1], kDatabase, kOwner, 0), ErrorCode::corruption,
            "owner alone cannot supply another ordinal");
    rejects(paged::encode_overflow_chunk(kRefs[1], kDatabase, kOwner, 1, std::span(kTail).first(4)),
            ErrorCode::invalid_argument, "tail extent must be exact");
    const auto short_body = take(
        paged::encode_page(paged::PageKind::overflow_chunk, kRefs[1], kDatabase, std::span(body).first(44)));
    rejects(paged::decode_overflow_chunk(short_body, kRefs[1], kDatabase, kOwner, 1), ErrorCode::corruption,
            "checksummed short tail rejects");
    put(body, 28, std::uint32_t{1});
    const auto reserved =
        take(paged::encode_page(paged::PageKind::overflow_chunk, kRefs[1], kDatabase, body));
    rejects(paged::decode_overflow_chunk(reserved, kRefs[1], kDatabase, kOwner, 1), ErrorCode::corruption,
            "checksummed reserved bytes reject");
}

/// Checks range reads one complete chunk at a time.
void range_reads() {
    const auto index = take(paged::encode_overflow_index(kIndex, kDatabase, kOwner, kRefs));
    const auto view = take(paged::OverflowIndexView::open(index, kIndex, kDatabase, kOwner));
    std::array<std::byte, paged::kOverflowChunkBytes> content{};
    content[content.size() - 3] = std::byte{21};
    content[content.size() - 2] = std::byte{22};
    content.back() = std::byte{23};
    const auto first = take(paged::encode_overflow_chunk(kRefs[0], kDatabase, kOwner, 0, content));
    auto last = take(paged::encode_overflow_chunk(kRefs[1], kDatabase, kOwner, 1, kTail));
    std::vector<paged::PageRef> reads;
    const auto read = [&](paged::PageRef ref, paged::PageKind kind,
                          std::span<std::byte> out) -> Result<void> {
        require(kind == paged::PageKind::overflow_chunk && out.size() == paged::kPageBytes,
                "range reads one complete chunk at a time");
        reads.push_back(ref);
        if (ref == kRefs[0]) {
            std::ranges::copy(first, out.begin());
            return {};
        }
        if (ref == kRefs[1]) {
            std::ranges::copy(last, out.begin());
            return {};
        }
        return std::unexpected(Error{ErrorCode::io, "unknown chunk"});
    };
    require(take(paged::read_overflow_range(view, kOwner.logical_bytes, 0, 0, read)).empty() && reads.empty(),
            "empty end range has no I/O");
    rejects(paged::read_overflow_range(view, 0, 6, 5, read), ErrorCode::limit,
            "byte budget admitted before I/O");
    rejects(paged::read_overflow_range(view, std::numeric_limits<std::uint64_t>::max(), 2, 2, read),
            ErrorCode::invalid_argument, "range arithmetic cannot wrap");
    require(reads.empty(), "rejected ranges have no I/O");
    require(take(paged::read_overflow_range(view, paged::kOverflowChunkBytes + 3, 2, 2, read)) ==
                    std::vector{std::byte{4}, std::byte{5}} &&
                reads == std::vector{kRefs[1]},
            "tail-only read does not visit the first chunk");
    reads.clear();
    constexpr auto start = paged::kOverflowChunkBytes - 3;
    const std::vector expected{std::byte{21}, std::byte{22}, std::byte{23}, std::byte{1}, std::byte{2}};
    require(take(paged::read_overflow_range(view, start, 5, 5, read)) == expected &&
                std::ranges::equal(reads, kRefs),
            "a crossing range returns exactly selected bytes in order");

    last.back() = std::byte{1};
    rejects(paged::read_overflow_range(view, start, 5, 5, read), ErrorCode::corruption,
            "late corruption returns no partially copied range");
    const auto failure = [](paged::PageRef, paged::PageKind, std::span<std::byte>) -> Result<void> {
        return std::unexpected(Error{ErrorCode::io, "short native read"});
    };
    rejects(paged::read_overflow_range(view, start, 5, 5, failure), ErrorCode::io,
            "range read preserves native failures");
}

} // namespace

/// Runs exact overflow traversal, address checks and budget boundaries.
int main() {
    try {
        canonical_index();
        canonical_chunk();
        range_reads();
        std::cout << "paged overflow codec and range checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
