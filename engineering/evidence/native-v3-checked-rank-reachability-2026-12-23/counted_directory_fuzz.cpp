// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/rows.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
using namespace glifistore;
namespace paged = glifistore::storage::paged;
constexpr paged::Identity kIdentity{412, 700};
constexpr std::uint64_t kTable = 29;
constexpr paged::PageRef kRoot{90, 8}, kLeft{4, 7}, kRight{5, 7}, kRecord{6, 6};
constexpr auto kMaxWord = std::numeric_limits<std::uint64_t>::max();
constexpr std::size_t kPrefixBytes = 16, kCountedBytes = 32, kCompactBytes = 33;
constexpr std::size_t kMaxInput = 4096;
static_assert(paged::kMaxCountedRowDirectoryBranchEntries == 509 &&
              paged::kMaxRowDirectoryBranchEntries == 679 && paged::kMaxRowDirectoryLeafEntries == 494);

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::logic_error(message);
    }
}

template <typename T> T take(Result<T> result) {
    require(result.has_value(), "valid counted directory fixture rejected");
    return std::move(*result);
}

[[nodiscard]] std::uint8_t byte_at(std::span<const std::uint8_t> data, std::size_t index) {
    return index < data.size() ? data[index] : 0;
}

/// The oracle uses explicit byte arithmetic, independent of production codecs.
void write_word(std::span<std::byte> bytes, std::size_t offset, std::uint64_t value, std::size_t width = 8) {
    require(offset <= bytes.size() && width <= bytes.size() - offset && width <= 8,
            "oracle write escapes buffer");
    for (std::size_t byte = 0; byte < width; ++byte) {
        bytes[offset + byte] = static_cast<std::byte>(value % 256);
        value /= 256;
    }
}

[[nodiscard]] std::uint64_t word(std::span<const std::byte> bytes, std::size_t offset,
                                 std::size_t width = 8) {
    require(offset <= bytes.size() && width <= bytes.size() - offset && width <= 8,
            "oracle read escapes buffer");
    std::uint64_t result = 0;
    for (std::size_t byte = width; byte != 0; --byte) {
        result = (result << 8) | std::to_integer<std::uint64_t>(bytes[offset + byte - 1]);
    }
    return result;
}

[[nodiscard]] std::vector<std::byte> body(std::size_t count, std::size_t extent, std::uint8_t height,
                                          std::uint8_t mode) {
    std::vector<std::byte> bytes(kPrefixBytes + count * extent);
    constexpr std::string_view tag = "GVD3";
    std::ranges::copy(std::as_bytes(std::span(tag)), bytes.begin());
    write_word(bytes, 4, count, 2);
    write_word(bytes, 6, height, 1);
    write_word(bytes, 7, mode, 1);
    write_word(bytes, 8, kTable);
    return bytes;
}

[[nodiscard]] bool header(std::span<const std::byte> bytes, std::uint8_t mode, std::size_t stride,
                          std::size_t min_slots, std::size_t max_slots) {
    constexpr std::string_view tag = "GVD3";
    if (bytes.size() < kPrefixBytes || !std::ranges::equal(bytes.first(4), std::as_bytes(std::span(tag))) ||
        word(bytes, 8) != kTable || word(bytes, 7, 1) != mode) {
        return false;
    }
    const auto count = word(bytes, 4, 2);
    return count >= min_slots && count <= max_slots && bytes.size() - kPrefixBytes == count * stride;
}

[[nodiscard]] bool qualifies_child(std::uint64_t page, std::uint64_t birth, paged::PageRef parent) {
    return page > 0 && page != parent.id && page <= paged::kMaxPageId && birth > 0 && birth <= parent.birth;
}

[[nodiscard]] std::optional<std::vector<paged::RowDirectoryChild>>
branch_oracle(std::span<const std::byte> bytes) {
    if (!header(bytes, 2, kCountedBytes, 2, paged::kMaxCountedRowDirectoryBranchEntries) ||
        word(bytes, 6, 1) == 0 || word(bytes, 6, 1) > paged::kMaxRowDirectoryHeight) {
        return std::nullopt;
    }
    std::vector<paged::RowDirectoryChild> children;
    std::uint64_t prior_minimum = 0, prior_total = 0, prior_count = 0;
    for (std::size_t offset = kPrefixBytes; offset < bytes.size(); offset += kCountedBytes) {
        const auto minimum = word(bytes, offset), id = word(bytes, offset + 8);
        const auto birth = word(bytes, offset + 16), total = word(bytes, offset + 24);
        if (minimum <= prior_minimum || !qualifies_child(id, birth, kRoot) || total < prior_total ||
            (prior_minimum != 0 && prior_count > minimum - prior_minimum)) {
            return std::nullopt;
        }
        const auto live = total - prior_total;
        if (live > kMaxWord - minimum + 1) {
            return std::nullopt;
        }
        children.push_back({minimum, {id, birth}, live});
        prior_minimum = minimum;
        prior_count = live;
        prior_total = total;
    }
    return children;
}

[[nodiscard]] std::optional<std::vector<paged::RowDirectoryEntry>>
leaf_oracle(std::span<const std::byte> bytes, paged::PageRef owner) {
    if (!header(bytes, 1, kCompactBytes, 1, paged::kMaxRowDirectoryLeafEntries) || word(bytes, 6, 1) != 0) {
        return std::nullopt;
    }
    std::vector<paged::RowDirectoryEntry> rows;
    std::uint64_t prior_id = 0;
    for (std::size_t offset = kPrefixBytes; offset < bytes.size(); offset += kCompactBytes) {
        const auto id = word(bytes, offset), version = word(bytes, offset + 8),
                   tag = word(bytes, offset + 16, 1);
        const auto first = word(bytes, offset + 17), second = word(bytes, offset + 25);
        if (id <= prior_id || version == 0 || version > owner.birth) {
            return std::nullopt;
        }
        paged::RowLocation location;
        if (tag == 0 && first == 0 && second == 0) {
            location = paged::RowTombstone{};
        } else if (tag == 1 && qualifies_child(first / 1024, second, owner) && second >= version &&
                   first % 1024 > 0 && first % 1024 <= paged::kMaxRowPageSlots) {
            location =
                paged::RowRecordLocation{{first / 1024, second}, static_cast<std::uint16_t>(first % 1024)};
        } else if (tag == 2 && first != 0) {
            location = paged::SegmentRowLocation{first, second};
        } else {
            return std::nullopt;
        }
        rows.push_back({id, version, location});
        prior_id = id;
    }
    return rows;
}

[[nodiscard]] std::uint64_t live(std::span<const paged::RowDirectoryEntry> rows) {
    return static_cast<std::uint64_t>(std::ranges::count_if(
        rows, [](const auto& row) { return !std::holds_alternative<paged::RowTombstone>(row.location); }));
}

[[nodiscard]] std::vector<std::byte> branch_body(std::span<const paged::RowDirectoryChild> children) {
    auto bytes = body(children.size(), kCountedBytes, 1, 2);
    std::uint64_t total = 0;
    for (std::size_t slot = 0; slot < children.size(); ++slot) {
        const auto offset = kPrefixBytes + slot * kCountedBytes;
        const auto child = children[slot];
        total += *child.live_rows;
        write_word(bytes, offset, child.minimum);
        write_word(bytes, offset + 8, child.page.id);
        write_word(bytes, offset + 16, child.page.birth);
        write_word(bytes, offset + 24, total);
    }
    return bytes;
}

/// Reseal targeted payload mutations, including CRC-correct invalid
/// coordinates.
void mutate(std::vector<std::byte>& bytes, std::span<const std::uint8_t> data, bool branch) {
    const auto stride = branch ? kCountedBytes : kCompactBytes;
    const auto slot = static_cast<std::size_t>(byte_at(data, 1)) % ((bytes.size() - kPrefixBytes) / stride);
    const auto offset = kPrefixBytes + slot * stride;
    std::uint64_t value = 0;
    for (std::size_t index = 0; index < 8; ++index) {
        value |= static_cast<std::uint64_t>(byte_at(data, 2 + index)) << (8 * index);
    }
    switch (byte_at(data, 0) % 12) {
    case 0:
        break;
    case 1:
        write_word(bytes, offset, value);
        break;
    case 2:
        write_word(bytes, offset + 8, value);
        break;
    case 3:
        write_word(bytes, offset + (branch ? 16 : 17), value);
        break;
    case 4:
        write_word(bytes, offset + (branch ? 24 : 25), value);
        break;
    case 5:
        write_word(bytes, 4, value, 2);
        break;
    case 6:
        write_word(bytes, 7, 3, 1);
        break;
    case 7:
        write_word(bytes, 6, branch ? 0 : 1, 1);
        break;
    case 8:
        write_word(bytes, 8, value);
        break;
    case 9:
        bytes.resize(static_cast<std::size_t>(value % bytes.size()));
        break;
    case 10:
        bytes[0] ^= static_cast<std::byte>(byte_at(data, 10));
        break;
    case 11:
        if (branch) {
            write_word(bytes, offset + 24, kMaxWord);
        } else {
            write_word(bytes, offset + 16, byte_at(data, 10), 1);
        }
        break;
    }
}

void check_branch_mutations(std::span<const std::uint8_t> data) {
    const auto count = byte_at(data, 11) == 255
                           ? paged::kMaxCountedRowDirectoryBranchEntries
                           : std::size_t{2} + static_cast<std::size_t>(byte_at(data, 11) % 15);
    std::vector<paged::RowDirectoryChild> children;
    for (std::size_t slot = 0; slot < count; ++slot) {
        children.push_back({1 + slot * 64, {1000 + slot, kRoot.birth - 1}, byte_at(data, 12 + slot) % 65U});
    }
    auto bytes = branch_body(children);
    if (count == paged::kMaxCountedRowDirectoryBranchEntries) {
        require(take(paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 1, children, true)) ==
                    take(paged::encode_page(paged::PageKind::row_directory, kRoot, kIdentity, bytes)),
                "the counted branch fits exactly its independent maximum fanout");
        auto excess = children;
        excess.push_back({1 + count * 64, {1000 + count, kRoot.birth - 1}, 0});
        const auto rejected = paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 1, excess, true);
        require(!rejected && rejected.error().code == ErrorCode::limit, "counted fanout excess must reject");
    }
    mutate(bytes, data, true);
    const auto expected = branch_oracle(bytes);
    const auto page = take(paged::encode_page(paged::PageKind::row_directory, kRoot, kIdentity, bytes));
    const auto actual = paged::RowDirectoryView::open(page, kRoot, kIdentity, kTable);
    require(actual.has_value() == expected.has_value(), "counted branch oracle admission differs");
    if (!expected) {
        require(actual.error().code == ErrorCode::corruption, "malformed counted branch outcome differs");
        return;
    }
    require(actual->counted_branch() && actual->size() == expected->size(),
            "accepted counted branch geometry differs");
    std::uint64_t total = 0;
    for (std::size_t slot = 0; slot < expected->size(); ++slot) {
        const auto child = (*expected)[slot];
        require(actual->child(slot) == child && actual->prefix_live_rows(slot) == total &&
                    actual->route(child.minimum)->child == child,
                "accepted child count, prefix or fence differs");
        total += *child.live_rows;
    }
    require(actual->live_rows() == total && actual->prefix_live_rows(expected->size()) == total &&
                !actual->prefix_live_rows(expected->size() + 1),
            "counted branch total differs");
}

struct Leaf {
    std::vector<paged::RowDirectoryEntry> rows;
    std::vector<std::byte> bytes;
};

[[nodiscard]] Leaf make_leaf(std::span<const std::uint8_t> data, std::uint64_t first, std::size_t select) {
    const auto count = std::size_t{1} + static_cast<std::size_t>(byte_at(data, select) % 16);
    Leaf result{{}, body(count, kCompactBytes, 0, 1)};
    for (std::size_t slot = 0; slot < count; ++slot) {
        const auto row = first + slot * 3;
        const auto offset = kPrefixBytes + slot * kCompactBytes;
        write_word(result.bytes, offset, row);
        write_word(result.bytes, offset + 8, 1);
        const auto tag = byte_at(data, select + 1 + slot) % 3U;
        write_word(result.bytes, offset + 16, tag, 1);
        paged::RowLocation location;
        switch (tag) {
        case 0:
            location = paged::RowTombstone{};
            break;
        case 1:
            location = paged::RowRecordLocation{kRecord, static_cast<std::uint16_t>(slot + 1)};
            write_word(result.bytes, offset + 17, kRecord.id * 1024 + slot + 1);
            write_word(result.bytes, offset + 25, kRecord.birth);
            break;
        case 2:
            location = paged::SegmentRowLocation{11, slot};
            write_word(result.bytes, offset + 17, 11);
            write_word(result.bytes, offset + 25, slot);
            break;
        default:
            throw std::logic_error("unexpected bounded location selector");
        }
        result.rows.push_back({row, 1, location});
    }
    return result;
}

void check_leaf_mutations(const Leaf& leaf, std::span<const std::uint8_t> data) {
    auto bytes = leaf.bytes;
    mutate(bytes, data, false);
    const auto expected = leaf_oracle(bytes, kLeft);
    const auto page = take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, bytes));
    const auto actual = paged::RowDirectoryView::open(page, kLeft, kIdentity, kTable);
    require(actual.has_value() == expected.has_value(), "compact leaf oracle admission differs");
    if (!expected) {
        require(actual.error().code == ErrorCode::corruption, "malformed compact leaf outcome differs");
        return;
    }
    require(actual->height() == 0 && actual->size() == expected->size() &&
                actual->live_rows() == live(*expected),
            "compact leaf live count differs");
    for (std::size_t slot = 0; slot < expected->size(); ++slot) {
        require(actual->entry(slot) == (*expected)[slot], "compact leaf slot differs");
    }
}

void check_rank(std::span<const std::uint8_t> data) {
    const auto left = make_leaf(data, 1, 32);
    const auto right = make_leaf(data, 100, 50);
    const auto left_count = live(left.rows), right_count = live(right.rows);
    const std::array children{paged::RowDirectoryChild{1, kLeft, left_count},
                              paged::RowDirectoryChild{100, kRight, right_count}};
    const auto left_page = take(paged::encode_row_directory_leaf(kLeft, kIdentity, kTable, left.rows));
    const auto right_page = take(paged::encode_row_directory_leaf(kRight, kIdentity, kTable, right.rows));
    require(left_page ==
                    take(paged::encode_page(paged::PageKind::row_directory, kLeft, kIdentity, left.bytes)) &&
                right_page ==
                    take(paged::encode_page(paged::PageKind::row_directory, kRight, kIdentity, right.bytes)),
            "independent valid leaf bytes differ");
    check_leaf_mutations(left, data);
    auto root = take(paged::encode_row_directory_branch(kRoot, kIdentity, kTable, 1, children, true));
    require(root == take(paged::encode_page(paged::PageKind::row_directory, kRoot, kIdentity,
                                            branch_body(children))),
            "independent valid counted branch bytes differ");
    const auto reader = [&](paged::PageRef ref, paged::PageKind kind,
                            std::span<std::byte> bytes) -> Result<void> {
        if (kind != paged::PageKind::row_directory || (ref != kRoot && ref != kLeft && ref != kRight)) {
            return std::unexpected(Error{ErrorCode::io, "unexpected directory rank read"});
        }
        std::ranges::copy(ref == kRoot ? root : ref == kLeft ? left_page : right_page, bytes.begin());
        return {};
    };
    std::vector<paged::RowDirectoryEntry> all = left.rows;
    all.insert(all.end(), right.rows.begin(), right.rows.end());
    const auto total = left_count + right_count;
    const auto end = all.back().row_id;
    const std::array queries{std::uint64_t{1},
                             left.rows.back().row_id,
                             std::uint64_t{2},
                             std::uint64_t{100},
                             end,
                             std::uint64_t{1} + byte_at(data, 66) % end};
    paged::RowDirectoryRankLookup rank{total, end, total};
    for (const auto key : queries) {
        const auto hit = std::ranges::find(all, key, &paged::RowDirectoryEntry::row_id);
        const auto expected = hit == all.end() ? std::nullopt : std::optional{*hit};
        const auto expected_rank =
            expected && !std::holds_alternative<paged::RowTombstone>(expected->location)
                ? std::optional{live(std::span(all).first(static_cast<std::size_t>(hit - all.begin())))}
                : std::nullopt;
        require(take(paged::lookup_row_directory(kRoot, kIdentity, kTable, key, reader, &rank)) == expected &&
                    rank.rank == expected_rank,
                "qualified directory rank or live locator differs");
    }
    if (total != 0) {
        auto false_counts = children;
        if (left_count != 0) {
            false_counts[0].live_rows = left_count - 1;
            false_counts[1].live_rows = right_count + 1;
        } else {
            false_counts[0].live_rows = 1;
            false_counts[1].live_rows = right_count - 1;
        }
        root = take(
            paged::encode_page(paged::PageKind::row_directory, kRoot, kIdentity, branch_body(false_counts)));
        const auto structurally_valid = take(paged::RowDirectoryView::open(root, kRoot, kIdentity, kTable));
        require(structurally_valid.live_rows() == total,
                "false balanced prefix must preserve the locally admitted total");
        const auto rejected = paged::lookup_row_directory(kRoot, kIdentity, kTable, 100, reader, &rank);
        require(!rejected && rejected.error().code == ErrorCode::corruption && !rank.rank,
                "rank path admits no reached false sibling count under an "
                "unchanged root total");
    }
    rank.rank = 0;
    require(!take(paged::lookup_row_directory({}, kIdentity, kTable, 1, reader, &rank)) && !rank.rank,
            "reused rank clears on an ordinary empty directory miss");
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    if (size > kMaxInput) {
        return 0;
    }
    const auto input = std::span(data, size);
    check_branch_mutations(input);
    check_rank(input);
    return 0;
}
