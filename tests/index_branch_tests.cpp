// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_row_replacements.hpp"
#include "catalog/paged_rows.hpp"
#include "catalog/row_record_codec.hpp"
#include "glifistore/storage/buffer_pool.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "scratch_directory.hpp"
#include "storage/index/branch_page.hpp"
#include "storage/index/leaf_page.hpp"
#include "storage/index/tree_lookup.hpp"
#include "storage/record/row_record_page.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <numeric>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::SqlType;
using glifistore::Value;
using glifistore::detail::encode_row_record;
using glifistore::detail::find_paged_bigint_row;
using glifistore::detail::pack_paged_row_locator;
using glifistore::detail::paged_bigint_key;
using glifistore::detail::PagedRowTree;
using glifistore::detail::plan_paged_bigint_insert;
using glifistore::storage::BufferPool;
using glifistore::storage::kSnapshotPageBytes;
using glifistore::storage::PageFile;
using glifistore::storage::PageId;
using glifistore::storage::SnapshotFile;
using glifistore::storage::SnapshotPageUpdate;
using glifistore::storage::detail::BranchSeparator;
using glifistore::storage::detail::build_index_branch;
using glifistore::storage::detail::encode_ordered_index_leaf;
using glifistore::storage::detail::erase_row_record;
using glifistore::storage::detail::find_index_record;
using glifistore::storage::detail::IndexBranchView;
using glifistore::storage::detail::IndexLeafEntry;
using glifistore::storage::detail::IndexLeafView;
using glifistore::storage::detail::initialize_index_leaf;
using glifistore::storage::detail::initialize_row_record_page;
using glifistore::storage::detail::insert_index_leaf;
using glifistore::storage::detail::insert_row_record;
using glifistore::storage::detail::insert_split_index_leaf;
using glifistore::storage::detail::max_fixed_index_leaf_entries;
using glifistore::storage::detail::split_index_branch;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string{message});
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

/// Encodes a fixture ordinal as an ordered index key.
std::array<std::byte, 2> key_for(unsigned number) {
    return {static_cast<std::byte>(number / 256), static_cast<std::byte>(number % 256)};
}

/// Checks that branch has the expected little-endian bytes and zero padding.
void canonical_bytes_and_corruption() {
    std::array<std::byte, 4096> expected{};
    const std::array header{std::byte{'G'}, std::byte{'S'},  std::byte{'B'},  std::byte{'1'}, std::byte{1},
                            std::byte{0},   std::byte{0xfe}, std::byte{0x0f}, std::byte{2},   std::byte{1}};
    std::ranges::copy(header, expected.begin());
    expected[16] = std::byte{0xfe};
    expected[17] = std::byte{0x0f};
    expected[18] = std::byte{2};
    expected[20] = std::byte{4};
    expected[21] = std::byte{3};
    const auto key = key_for(0x8586);
    std::ranges::copy(key, expected.end() - 2);

    const std::array separators{BranchSeparator{key, 0x0304}};
    auto page = expected;
    page.fill(std::byte{0xb5});
    take(build_index_branch(page, 0x0102, separators));
    require(page == expected, "branch has the expected little-endian bytes and zero padding");

    const auto view = take(IndexBranchView::open(page));
    require(view.size() == 1 && view.child_for({}) == 0x0102 && view.child_for(key) == 0x0304 &&
                view.child_for(key_for(0x8585)) == 0x0102 && view.child_for(key_for(0x8587)) == 0x0304,
            "lower fences use unsigned order and send equality right");

    for (auto offset : {0U, 4U, 6U, 16U, 18U, 29U}) {
        auto damaged = expected;
        damaged[offset] = std::byte{0xff};
        const auto decoded = IndexBranchView::open(damaged);
        require(!decoded && decoded.error().code == ErrorCode::corruption, "malformed branch bytes rejected");
    }
    for (auto offset : {8U, 20U}) {
        auto damaged = expected;
        std::ranges::fill(std::span{damaged}.subspan(offset, sizeof(PageId)), std::byte{});
        const auto decoded = IndexBranchView::open(damaged);
        require(!decoded && decoded.error().code == ErrorCode::corruption, "zero child is rejected");
    }
    const auto shortened = IndexBranchView::open(std::span{page}.first(4095));
    require(!shortened && shortened.error().code == ErrorCode::invalid_argument,
            "branch extent must be an admitted geometry");
}

/// Checks that binary branch route matches linear oracle.
void routes_against_linear_reference() {
    std::array<std::array<std::byte, 2>, 128> keys;
    std::array<BranchSeparator, 128> separators;
    for (std::size_t index = 0; index < keys.size(); ++index) {
        keys[index] = key_for(3 * static_cast<unsigned>(index) + 1);
        separators[index] = {keys[index], static_cast<PageId>(index + 2)};
    }
    for (const auto size : {4096U, 8192U, 16384U, 32768U}) {
        std::vector<std::byte> page(size);
        take(build_index_branch(page, 1, {}));
        {
            const auto view = take(IndexBranchView::open(page));
            require(view.size() == 0 && view.child_for(keys.back()) == 1, "empty branch routes leftmost");
        }
        take(build_index_branch(page, 1, separators));
        const auto view = take(IndexBranchView::open(page));
        require(view.leftmost_child() == 1 && view.size() == separators.size(), "full ordered branch opens");
        for (unsigned probe = 0; probe <= 3 * keys.size() + 1; ++probe) {
            PageId expected = 1;
            for (std::size_t index = 0; index < keys.size(); ++index) {
                if (3 * index + 1 <= probe) {
                    expected = separators[index].right_child;
                }
            }
            require(view.child_for(key_for(probe)) == expected, "binary branch route matches linear oracle");
        }
    }
}

/// Checks leaf and branch agree with unsigned linear comparison.
void fixed_key_routing_matches_unsigned_reference() {
    using glifistore::storage::detail::IndexKey;
    constexpr auto high_bit = std::uint64_t{1} << 63U;
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    constexpr std::array values{
        std::uint64_t{0}, std::uint64_t{0xff}, std::uint64_t{0x100}, high_bit - 1, high_bit, high_bit + 1,
        maximum};
    const auto big_endian = [](std::uint64_t value) {
        std::array<std::byte, 8> key{};
        for (auto& byte : key | std::views::reverse) {
            byte = static_cast<std::byte>(value & 0xffU);
            value >>= 8;
        }
        return key;
    };
    const auto before = [](IndexKey a, IndexKey b) {
        return std::ranges::lexicographical_compare(a, b, {}, std::to_integer<unsigned>,
                                                    std::to_integer<unsigned>);
    };
    std::array<std::array<std::byte, 8>, values.size()> keys;
    std::array<BranchSeparator, values.size()> separators;
    std::array<std::byte, 4097> leaf_storage{};
    std::array<std::byte, 4097> branch_storage{};
    auto leaf_page = std::span{leaf_storage}.subspan(1);
    auto branch_page = std::span{branch_storage}.subspan(1);
    take(initialize_index_leaf(leaf_page));
    for (std::size_t index = 0; index < keys.size(); ++index) {
        keys[index] = big_endian(values[index]);
        separators[index] = {keys[index], index + 2};
        take(insert_index_leaf(leaf_page, {keys[index], index + 2}));
    }
    take(build_index_branch(branch_page, 1, separators));
    const auto leaf = take(IndexLeafView::open(leaf_page));
    const auto branch = take(IndexBranchView::open(branch_page));
    const auto verify = [&](IndexKey probe) {
        const auto lower = std::ranges::count_if(keys, [&](IndexKey key) { return before(key, probe); });
        const auto upper = std::ranges::count_if(keys, [&](IndexKey key) { return !before(probe, key); });
        require(leaf.lower_bound(probe) == static_cast<std::size_t>(lower) &&
                    branch.child_for(probe) == static_cast<PageId>(upper + 1),
                "leaf and branch agree with unsigned linear comparison");
        const auto expected =
            lower == upper ? std::optional<PageId>{} : std::optional<PageId>{static_cast<PageId>(lower + 2)};
        require(leaf.find(probe) == expected, "leaf preserves equality and proper-prefix semantics");
    };
    for (const auto probe :
         {std::uint64_t{0}, std::uint64_t{1}, std::uint64_t{0xfe}, std::uint64_t{0xff}, std::uint64_t{0x100},
          std::uint64_t{0x101}, high_bit - 2, high_bit - 1, high_bit, high_bit + 1, high_bit + 2, maximum}) {
        const auto key = big_endian(probe);
        verify(key);
        verify(std::span{key}.first(7));
    }
    verify({});
    std::array<std::byte, 9> above_maximum;
    above_maximum.fill(std::byte{0xff});
    verify(above_maximum);
}

/// Checks promotion minimizes occupied byte imbalance.
void split_matches_occupied_byte_reference() {
    std::array<std::vector<std::byte>, 8> key_storage;
    std::array<BranchSeparator, 8> separators;
    constexpr std::array widths{910U, 25U, 50U, 620U, 960U, 900U, 750U, 540U};
    for (std::size_t index = 0; index < separators.size(); ++index) {
        key_storage[index].resize(widths[index], static_cast<std::byte>(index + 8));
        separators[index] = {key_storage[index], static_cast<PageId>(index + 101)};
    }
    std::vector<std::byte> left(4096, std::byte{0x61});
    std::vector<std::byte> right(4096, std::byte{0x72});
    const auto before_left = left;
    const auto before_right = right;
    const auto build = build_index_branch(left, 100, separators);
    require(!build && build.error().code == ErrorCode::limit && left == before_left,
            "over-capacity build leaves the full page unchanged");
    auto duplicate = separators;
    duplicate[2].key = duplicate[1].key;
    const auto bad = split_index_branch(left, right, 100, duplicate);
    require(!bad && bad.error().code == ErrorCode::invalid_argument && left == before_left &&
                right == before_right,
            "bad split order leaves both pages unchanged");
    const auto alias = split_index_branch(left, left, 100, separators);
    require(!alias && alias.error().code == ErrorCode::invalid_argument && left == before_left,
            "aliased split destination is rejected");
    const std::array overlapping{BranchSeparator{std::span{left}.first(1), 101}};
    const auto borrowed = build_index_branch(left, 100, overlapping);
    require(!borrowed && borrowed.error().code == ErrorCode::invalid_argument && left == before_left,
            "write cannot invalidate its input key");

    const auto extent = [](std::span<const unsigned> lengths) {
        return std::accumulate(lengths.begin(), lengths.end(), std::size_t{16},
                               [](std::size_t sum, unsigned width) { return sum + 12 + width; });
    };
    std::size_t expected = widths.size();
    auto best_difference = std::numeric_limits<std::size_t>::max();
    for (std::size_t index = 1; index + 1 < widths.size(); ++index) {
        const auto a = extent(std::span{widths}.first(index));
        const auto b = extent(std::span{widths}.subspan(index + 1));
        const auto difference = std::max(a, b) - std::min(a, b);
        if (std::max(a, b) <= left.size() && difference < best_difference) {
            best_difference = difference;
            expected = index;
        }
    }
    const auto split = take(split_index_branch(left, right, 100, separators));
    require(split == expected, "promotion minimizes occupied byte imbalance");
    {
        const auto left_view = take(IndexBranchView::open(left));
        const auto right_view = take(IndexBranchView::open(right));
        require(left_view.leftmost_child() == 100 &&
                    right_view.leftmost_child() == separators[split].right_child &&
                    left_view.size() == split && right_view.size() == separators.size() - split - 1,
                "promotion keeps both child sequences and transfers the right leftmost child");
        for (std::size_t index = 0; index < separators.size(); ++index) {
            const auto& entry = separators[index];
            const auto& view = index < split ? left_view : right_view;
            require(view.child_for(entry.key) == entry.right_child, "child for each fence is preserved");
        }
    }
    const std::array tie{separators[1], separators[2], separators[3], separators[4]};
    std::array<std::array<std::byte, 2>, 4> equal_keys;
    auto tied = tie;
    for (std::size_t index = 0; index < tied.size(); ++index) {
        equal_keys[index] = key_for(static_cast<unsigned>(index));
        tied[index].key = equal_keys[index];
    }
    require(take(split_index_branch(left, right, 100, tied)) == 1, "first feasible split resolves ties");

    const auto split_left = left;
    const auto split_right = right;
    std::array<std::vector<std::byte>, 10> wide_keys;
    std::array<BranchSeparator, 10> too_large;
    for (std::size_t index = 0; index < too_large.size(); ++index) {
        wide_keys[index].resize(1008, static_cast<std::byte>(index + 1));
        too_large[index] = {wide_keys[index], static_cast<PageId>(index + 101)};
    }
    const auto impossible = split_index_branch(left, right, 100, too_large);
    require(!impossible && impossible.error().code == ErrorCode::limit && left == split_left &&
                right == split_right,
            "unrepresentable split preserves both page images");
}

using Scratch = glifistore::test::ScratchDirectory;

/// Checks that reopened branch and leaf reject absent keys.
void reopened_pager_branch_routes_to_split_leaves() {
    const Scratch scratch;
    const auto path = scratch.path() / "branch.pages";
    auto file = take(PageFile::open(path, 4096, 4));
    const auto branch_id = take(file->allocate());
    const auto left_id = take(file->allocate());
    const auto right_id = take(file->allocate());
    auto pool = take(BufferPool::create(file, 3));
    {
        auto left = take(pool->pin(left_id));
        auto right = take(pool->pin(right_id));
        auto branch = take(pool->pin(branch_id));
        take(initialize_index_leaf(left.mutable_bytes()));
        for (unsigned key = 1; key < 64; ++key) {
            take(insert_index_leaf(left.mutable_bytes(), {key_for(3 * key), 1000 + key}));
        }
        take(insert_split_index_leaf(left.mutable_bytes(), right.mutable_bytes(), right_id,
                                     {key_for(3 * 64), 1064}));
        const auto right_view = take(IndexLeafView::open(right.bytes()));
        const std::array separators{BranchSeparator{right_view[0].key, right_id}};
        take(build_index_branch(branch.mutable_bytes(), left_id, separators));
    }
    take(pool->flush());
    pool.reset();
    file.reset();

    file = take(PageFile::open(path, 4096, 4));
    pool = take(BufferPool::create(file, 1));
    for (unsigned key = 0; key <= 3 * 65; ++key) {
        const auto record = take(find_index_record(*pool, branch_id, 2, key_for(key)));
        if (key >= 3 && key <= 3 * 64 && key % 3 == 0) {
            require(record == 1000 + key / 3, "reopened branch selects the original record");
        } else {
            require(!record, "reopened branch and leaf reject absent keys");
        }
    }
    const auto key = key_for(3);
    require(take(find_index_record(*pool, left_id, 1, key)) == 1001, "root leaf lookup");
    const auto wrong_height = find_index_record(*pool, branch_id, 1, key);
    require(!wrong_height && wrong_height.error().code == ErrorCode::corruption,
            "a branch cannot be interpreted as a leaf");
    for (const auto height : {0U, 17U}) {
        const auto invalid = find_index_record(*pool, branch_id, height, key);
        require(!invalid && invalid.error().code == ErrorCode::invalid_argument, "out-of-range index height");
    }
    {
        const auto held = take(pool->pin(left_id));
        const auto busy = find_index_record(*pool, branch_id, 2, key);
        require(!busy && busy.error().code == ErrorCode::busy, "descent preserves pool exhaustion");
    }
    for (const auto child : {PageId{4}, branch_id}) {
        {
            auto update = take(pool->pin(branch_id));
            take(build_index_branch(update.mutable_bytes(), child, {}));
        }
        const auto corrupt = find_index_record(*pool, branch_id, 2, key);
        require(!corrupt && corrupt.error().code == ErrorCode::corruption,
                "descent rejects an unallocated child and stops at a repeated branch");
    }
}

/// Checks that typed records and index changes reopen under one generation.
void same_snapshot_owner_persists_index_and_typed_record_images() {
    const Scratch scratch;
    const auto snapshot_path = scratch.path() / "records.gsdb";
    constexpr std::size_t kPageSize = kSnapshotPageBytes;
    constexpr PagedRowTree original_tree{1, 2, 1};
    const std::array<glifistore::Column, 4> schema{{{"id", SqlType::bigint, true, false},
                                                    {"label", SqlType::text},
                                                    {"score", SqlType::real},
                                                    {"active", SqlType::boolean}}};
    const std::array<Value, 4> first{std::int64_t{0}, std::string("first\0row", 9), 1.5, true};
    const std::array<Value, 4> right{std::int64_t{-1}, std::string("right row"), std::monostate{}, false};
    const std::array<Value, 4> inserted{std::int64_t{256}, std::string("new row"), -20.0, std::monostate{}};
    std::vector<std::byte> original(9 * kPageSize + 1);
    const auto image = [&](std::size_t id) {
        return std::span(original).subspan((id - 1) * kPageSize, kPageSize);
    };
    for (const auto page : {2U, 3U, 9U}) {
        take(initialize_index_leaf(image(page)));
    }
    for (const auto page : {4U, 5U}) {
        take(initialize_row_record_page(image(page)));
    }
    const auto first_key = paged_bigint_key(0);
    const auto right_key = paged_bigint_key(-1);
    require(first_key == std::array<std::byte, 8>{} && right_key.front() == std::byte{0xff} &&
                right_key.back() == std::byte{0xff} && paged_bigint_key(256)[1] == std::byte{1},
            "BIGINT point tokens have explicit little-endian bytes");
    const auto first_bytes = take(encode_row_record(first, schema, kPageSize));
    const auto right_bytes = take(encode_row_record(right, schema, kPageSize));
    const auto first_slot = take(insert_row_record(image(4), first_bytes));
    const auto right_slot = take(insert_row_record(image(5), right_bytes));
    const auto first_locator = take(pack_paged_row_locator(4, first_slot));
    const auto right_locator = take(pack_paged_row_locator(5, right_slot));
    require(first_locator == (std::uint64_t{4} << 16U) + first_slot,
            "record locator combines the one-based page and positive slot");
    require(!pack_paged_row_locator(0, 1) && !pack_paged_row_locator(1, 0) &&
                !pack_paged_row_locator(std::uint64_t{1} << 48U, 1),
            "record locator rejects nonrepresentable or zero coordinates");
    take(insert_index_leaf(image(2), {first_key, first_locator}));
    take(insert_index_leaf(image(3), {right_key, right_locator}));
    const std::array separators{BranchSeparator{right_key, 3}};
    take(build_index_branch(image(1), 2, separators));
    take(build_index_branch(image(8), 10, {}));
    const auto retired = take(insert_row_record(image(4), first_bytes));
    require(take(erase_row_record(image(4), retired)), "prepare a retired record slot");
    auto malformed_record = first_bytes;
    malformed_record.push_back(std::byte{});
    const auto malformed_slot = take(insert_row_record(image(4), malformed_record));
    const std::array broken{std::uint64_t{1},
                            std::uint64_t{4} << 16U,
                            take(pack_paged_row_locator(10, 1)),
                            take(pack_paged_row_locator(2, 1)),
                            take(pack_paged_row_locator(4, retired)),
                            first_locator,
                            take(pack_paged_row_locator(4, malformed_slot))};
    for (std::size_t index = 0; index < broken.size(); ++index) {
        const auto key = paged_bigint_key(static_cast<std::int64_t>(index) + 1);
        take(insert_index_leaf(image(9), {key, broken[index]}));
    }

    auto file = take(SnapshotFile::open(snapshot_path));
    take(file->commit(original, 1));
    const auto retained = take(find_paged_bigint_row(*file, original_tree, schema, 0));
    require(retained && std::ranges::equal(retained->values, first) &&
                !take(find_paged_bigint_row(*file, original_tree, schema, 256)),
            "the original generation yields an owned row and the new key is absent");
    auto invalid_schema = schema;
    invalid_schema[0].type = SqlType::real;
    const auto wrong_primary = find_paged_bigint_row(*file, original_tree, invalid_schema, 0);
    require(!wrong_primary && wrong_primary.error().code == ErrorCode::invalid_argument,
            "a point index requires a BIGINT primary column");
    for (std::size_t index = 0; index < broken.size(); ++index) {
        const auto key = static_cast<std::int64_t>(index) + 1;
        const auto invalid = find_paged_bigint_row(*file, {9, 1, 1}, schema, key);
        require(!invalid && invalid.error().code == ErrorCode::corruption,
                "bad, retired, foreign-key and malformed records reject reached locators");
    }
    const std::array<PageId, 2> reserved{7, 6};
    const auto duplicate = plan_paged_bigint_insert(*file, original_tree, schema, first, 5, reserved);
    const auto aliased =
        plan_paged_bigint_insert(*file, original_tree, schema, inserted, 5, std::array<PageId, 3>{7, 6, 5});
    const auto partial_record =
        plan_paged_bigint_insert(*file, original_tree, schema, inserted, 10, reserved);
    auto oversized = inserted;
    oversized[1] = std::string(kPageSize, 'a');
    const auto over_limit = plan_paged_bigint_insert(*file, original_tree, schema, oversized, 5, reserved);
    // A valid codec extent can still be larger than the free record-page space.
    oversized[1] = std::string(kPageSize - 32, 'a');
    const auto no_space = plan_paged_bigint_insert(*file, original_tree, schema, oversized, 5, reserved);
    require(!duplicate && duplicate.error().code == ErrorCode::constraint && !aliased &&
                aliased.error().code == ErrorCode::invalid_argument && !partial_record &&
                partial_record.error().code == ErrorCode::invalid_argument && !over_limit &&
                over_limit.error().code == ErrorCode::limit && !no_space &&
                no_space.error().code == ErrorCode::limit,
            "duplicate keys, reservations and record extent fail during private preparation");

    const auto plan = take(plan_paged_bigint_insert(*file, original_tree, schema, inserted, 5, reserved));
    require(plan.successor.root == 6 && plan.successor.height == 2 && plan.successor.generation == 2 &&
                plan.images.size() == 3 && plan.images[0].id == 5 && plan.images[1].id == 6 &&
                plan.images[2].id == 7,
            "the prepared row and path images are ordered by their logical installation address");
    const auto unchanged = take(file->read());
    require(unchanged.generation == 1 && unchanged.payload == original,
            "all preparation leaves the current generation and every source byte unchanged");
    std::vector<SnapshotPageUpdate> after_images;
    for (const auto& candidate : plan.images) {
        after_images.push_back({candidate.id - 1, candidate.bytes});
    }
    take(file->commit_page_images(after_images, plan.successor.generation));
    const auto repeat = file->commit_page_images(after_images, plan.successor.generation);
    require(!repeat && repeat.error().code == ErrorCode::conflict,
            "the same WAL owner rejects a stale prepared generation");
    file.reset();
    file = take(SnapshotFile::open(snapshot_path));
    const auto current = take(file->layout());
    require(current.generation == 2 && current.payload_bytes == original.size(),
            "typed records and index changes reopen under one generation");
    for (const auto& candidate : plan.images) {
        std::ranges::copy(candidate.bytes, image(static_cast<std::size_t>(candidate.id)).begin());
    }
    require(take(file->read()).payload == original,
            "the reopened payload consists of exactly the three planned replacements and original bytes");
    for (const auto root :
         {PagedRowTree{original_tree.root, original_tree.height, current.generation}, plan.successor}) {
        const auto left_row = take(find_paged_bigint_row(*file, root, schema, 0));
        const auto right_row = take(find_paged_bigint_row(*file, root, schema, -1));
        require(left_row && right_row && std::ranges::equal(left_row->values, first) &&
                    std::ranges::equal(right_row->values, right),
                "both roots retain the original typed values across record pages");
    }
    const auto new_row = take(find_paged_bigint_row(*file, plan.successor, schema, 256));
    require(new_row && std::ranges::equal(new_row->values, inserted) &&
                !take(find_paged_bigint_row(*file, {1, 2, 2}, schema, 256)),
            "only the prepared root reaches the inserted typed row");

    const auto stale = find_paged_bigint_row(*file, original_tree, schema, 0);
    const auto stale_plan = plan_paged_bigint_insert(*file, original_tree, schema, inserted, 5, reserved);
    const auto partial_root = find_paged_bigint_row(*file, {10, 1, 2}, schema, 0);
    const auto partial_child = find_paged_bigint_row(*file, {8, 2, 2}, schema, 0);
    require(!stale && stale.error().code == ErrorCode::conflict && !stale_plan &&
                stale_plan.error().code == ErrorCode::conflict && !partial_root &&
                partial_root.error().code == ErrorCode::invalid_argument && !partial_child &&
                partial_child.error().code == ErrorCode::corruption,
            "stale generations and incomplete page bounds reject before navigation");
    file.reset();
    require(std::ranges::equal(retained->values, first) && std::ranges::equal(new_row->values, inserted),
            "returned rows and TEXT survive page scratch and file owners");
}

/// Checks the sparse after-images reproduce complete canonical encoding byte for byte.
void sparse_row_replacements_match_complete_encoding() {
    using namespace glifistore;
    using namespace glifistore::detail;
    const Scratch scratch;
    for (const bool multipage : {false, true}) {
        CatalogState opened;
        opened.generation = 1;
        auto& table = opened.tables["items"];
        table.storage = StorageMode::row;
        table.columns = {{"id", SqlType::bigint, true, false},
                         {"label", SqlType::text, false, false},
                         {"score", SqlType::real, false, false},
                         {"active", SqlType::boolean, false, false}};
        const std::size_t rows = multipage ? 6 : 20;
        const std::size_t text_size = multipage ? 6000 : 100;
        for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
            table.delta.push_back(
                Row{{static_cast<std::int64_t>(ordinal), std::string(text_size, 'a'), 0.0, false}});
        }
        const auto encoded = take(encode_paged_catalog(opened));
        require(encoded && encoded->root == (multipage ? 5U : 3U), "fixture writes both paged geometries");
        const auto current = take(decode_paged_catalog(encoded->payload));
        const auto path = scratch.path() / (multipage ? "sparse-large.gsdb" : "sparse-small.gsdb");
        auto file = take(SnapshotFile::open(path));
        take(file->commit(encoded->payload, current.generation));

        auto target = current;
        target.generation = 2;
        const auto no_op = take(plan_paged_row_replacements(*file, current, target));
        require(no_op && no_op->size() == 1 && no_op->front().id == 1,
                "a no-op advances only the metadata image");

        auto& edited = target.tables.at("items").delta;
        edited.mutable_at(0)[3] = true;
        edited.mutable_at(1)[1] = std::string(text_size, 'b');
        edited.mutable_at(4)[2] = -0.0;
        const auto plan = take(plan_paged_row_replacements(*file, current, target));
        require(plan && plan->size() == (multipage ? 3U : 2U) && (*plan)[0].id == 1 && (*plan)[1].id == 2 &&
                    (!multipage || (*plan)[2].id == 4),
                "sparse preparation copies each touched record page once and excludes the leaf");

        auto resized = target;
        resized.tables.at("items").delta.mutable_at(0)[1] = std::string(text_size + 1, 'b');
        auto renamed = target;
        auto& schema = renamed.tables.at("items").columns;
        auto replacement_columns = std::vector<Column>(schema.begin(), schema.end());
        replacement_columns[1].name = "other";
        schema = std::move(replacement_columns);
        auto rekeyed = target;
        rekeyed.tables.at("items").delta.mutable_at(0)[0] = std::int64_t{-1};
        auto grown = target;
        const auto original_row = target.tables.at("items").delta[0];
        Row appended{std::vector<Value>(original_row.begin(), original_row.end())};
        appended.values[0] = static_cast<std::int64_t>(rows);
        grown.tables.at("items").delta.push_back(std::move(appended));
        require(!take(plan_paged_row_replacements(*file, current, resized)) &&
                    !take(plan_paged_row_replacements(*file, current, renamed)) &&
                    !take(plan_paged_row_replacements(*file, current, rekeyed)) &&
                    !take(plan_paged_row_replacements(*file, current, grown)),
                "row extent, schema, point identity and cardinality changes request full preparation");
        if (!multipage) {
            auto many = target;
            auto& changed_rows = many.tables.at("items").delta;
            for (std::size_t ordinal = 0; ordinal < rows; ++ordinal) {
                changed_rows.mutable_at(ordinal)[3] = true;
            }
            require(!take(plan_paged_row_replacements(*file, current, many)),
                    "a replacement batch larger than the admitted row bound falls back");
        }

        auto wrong_generation = target;
        wrong_generation.generation = 3;
        const auto conflict = plan_paged_row_replacements(*file, current, wrong_generation);
        require(!conflict && conflict.error().code == ErrorCode::conflict,
                "a sparse plan admits only the immediate generation successor");
        require(take(file->read()).payload == encoded->payload, "preparation does not publish its images");

        auto applied = encoded->payload;
        std::vector<SnapshotPageUpdate> updates;
        for (const auto& image : *plan) {
            const auto index = image.id - 1;
            const auto offset = static_cast<std::size_t>(index) * kSnapshotPageBytes;
            std::ranges::copy(image.bytes, std::span(applied).subspan(offset).begin());
            updates.push_back({index, image.bytes});
        }
        const auto rebuilt = take(encode_paged_catalog(target));
        require(rebuilt && applied == rebuilt->payload && rebuilt->root == encoded->root,
                "the sparse after-images reproduce complete canonical encoding byte for byte");
        take(file->commit_page_images(updates, target.generation));
        file.reset();
        file = take(SnapshotFile::open(path));
        const auto committed = take(file->read());
        require(committed.generation == target.generation && committed.payload == applied,
                "same-extent WAL persists exactly those row replacements across reopen");
        const auto decoded = take(decode_paged_catalog(committed.payload));
        const auto score = std::get<double>(decoded.tables.at("items").delta[4][2]);
        require(std::bit_cast<std::uint64_t>(score) == (std::uint64_t{1} << 63U),
                "signed zero reaches the canonical record bytes");

        auto broken = encoded->payload;
        const auto leaf = std::span(broken).last(kSnapshotPageBytes);
        const auto missing = paged_bigint_key(0);
        const auto foreign = paged_bigint_key(-1);
        require(take(storage::detail::erase_index_leaf(leaf, missing)), "prepare a missing live point key");
        take(insert_index_leaf(leaf, {foreign, take(pack_paged_row_locator(2, 1))}));
        auto bad_file = take(SnapshotFile::open(
            scratch.path() / (multipage ? "bad-sparse-large.gsdb" : "bad-sparse-small.gsdb")));
        take(bad_file->commit(broken, current.generation));
        const auto invalid = plan_paged_row_replacements(*bad_file, current, target);
        require(!invalid && invalid.error().code == ErrorCode::corruption &&
                    take(bad_file->read()).payload == broken,
                "a missing live key rejects private preparation even when leaf cardinality agrees");
    }
}

/// Checks complete leaf output and keeps rejected entry sequences out of the destination.
void complete_leaf_encoder() {
    std::array<std::byte, 4096> page;
    page.fill(std::byte{0x91});
    const auto prior = page;
    constexpr auto count = max_fixed_index_leaf_entries(page.size(), 2);
    std::array<std::array<std::byte, 2>, count + 1> keys;
    std::array<IndexLeafEntry, count + 1> entries;
    for (std::size_t index = 0; index < keys.size(); ++index) {
        keys[index] = key_for(static_cast<unsigned>(index));
        entries[index] = {keys[index], index + 1};
    }
    const auto too_many = encode_ordered_index_leaf(page, entries);
    require(!too_many && too_many.error().code == ErrorCode::limit && page == prior,
            "excess entries leave the replacement image untouched");
    const std::array reversed{entries[1], entries[0]};
    const auto inverted = encode_ordered_index_leaf(page, reversed);
    const std::array overlapping{IndexLeafEntry{std::span{page}.first<2>(), 1}};
    const auto aliased = encode_ordered_index_leaf(page, overlapping);
    require(!inverted && inverted.error().code == ErrorCode::invalid_argument && !aliased &&
                aliased.error().code == ErrorCode::invalid_argument && page == prior,
            "unordered and aliased inputs preserve the entire page");

    take(encode_ordered_index_leaf(page, std::span{entries}.first<count>(), 51));
    std::array<std::byte, 4096> incremental;
    take(initialize_index_leaf(incremental, 51));
    for (const auto& entry : std::span{entries}.first<count>() | std::views::reverse) {
        take(insert_index_leaf(incremental, entry));
    }
    require(page == incremental, "full ordered emission matches reverse incremental insertion exactly");
}

/// Compares every locator and leaf byte for ordered and inverted full-catalog inputs.
void paged_full_catalog_leaf_matches_incremental() {
    using namespace glifistore;
    using namespace glifistore::detail;
    using storage::detail::RowRecordPageView;
    for (const std::size_t row_count : {17U, 512U}) {
        for (const bool inverted : {false, true}) {
            CatalogState state;
            state.generation = 1;
            auto& table = state.tables["items"];
            table.storage = StorageMode::row;
            table.columns = {{"id", SqlType::bigint, true, false}, {"label", SqlType::text, false}};
            for (std::size_t ordinal = 0; ordinal < row_count; ++ordinal) {
                const auto rank = inverted ? (5 * ordinal + 1) % row_count : ordinal;
                // In token order, adjacent ranks share the low byte and differ at the sign bit.
                const auto bits =
                    static_cast<std::uint64_t>(rank / 2) | (static_cast<std::uint64_t>(rank % 2) << 63U);
                table.delta.push_back(
                    Row{{std::bit_cast<std::int64_t>(bits), std::string(143 + ordinal % 13, 'q')}});
            }
            const auto encoded = take(encode_paged_catalog(state));
            require(encoded && (row_count == 17 ? encoded->root == 3 : encoded->root > 3),
                    "test reaches both admitted paged catalog layouts");
            const auto image = std::span{encoded->payload};
            std::array<std::byte, kSnapshotPageBytes> incremental;
            take(initialize_index_leaf(incremental));
            std::size_t ordinal = 0;
            for (std::size_t page = 2; page < encoded->root; ++page) {
                const auto record_page = take(RowRecordPageView::open(
                    image.subspan((page - 1) * kSnapshotPageBytes, kSnapshotPageBytes)));
                for (std::size_t slot = 1; slot <= record_page.slot_count(); ++slot) {
                    require(ordinal < table.delta.size(), "no extra locator in the record pages");
                    const auto key = paged_bigint_key(std::get<std::int64_t>(table.delta[ordinal++][0]));
                    const auto locator = take(pack_paged_row_locator(page, static_cast<std::uint16_t>(slot)));
                    take(insert_index_leaf(incremental, {key, locator}));
                }
            }
            require(ordinal == row_count && std::ranges::equal(image.last<kSnapshotPageBytes>(), incremental),
                    "full catalog leaf binds each key to its original locator with identical bytes");
            const auto reopened = take(decode_paged_catalog(image));
            require(reopened.tables.at("items").delta.size() == row_count,
                    "the checked catalog decoder admits the equivalent image");
        }
    }
}

/// Checks that duplicate admission stays after its own record and before every subsequent row.
void paged_full_catalog_key_error_order() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr std::string_view duplicate = "duplicate persisted PRIMARY KEY";
    const auto state_with_keys = [](std::span<const std::int64_t> keys) {
        CatalogState state;
        state.generation = 1;
        auto& table = state.tables["items"];
        table.storage = StorageMode::row;
        table.columns = {{"id", SqlType::bigint, true, false}, {"label", SqlType::text, false}};
        for (const auto key : keys) {
            table.delta.push_back(Row{{key, std::string{"row"}}});
        }
        return state;
    };

    for (const auto& keys : {std::array<std::int64_t, 4>{2, 5, 6, 6}, std::array<std::int64_t, 4>{2, 5, 6, 2},
                             std::array<std::int64_t, 4>{2, 5, 1, 2}}) {
        auto state = state_with_keys(keys);
        state.tables.at("items").delta.push_back(Row{{false, std::string{"invalid key type"}}});
        const auto rejected = encode_paged_catalog(state);
        require(!rejected && rejected.error().code == ErrorCode::corruption &&
                    rejected.error().message == duplicate,
                "the encounter-ordered duplicate wins over a later malformed row");
    }
    auto state = state_with_keys(std::array<std::int64_t, 1>{2});
    state.tables.at("items").delta.push_back(Row{{std::int64_t{2}, std::string(kSnapshotPageBytes, 'x')}});
    const auto fallback = encode_paged_catalog(state);
    require(fallback && !*fallback, "record-capacity fallback wins over the same row's duplicate key");
}

/// Compares packed v2 full encoding, sparse updates and checked point reads with the reference image.
void packed_paged_row_roundtrip() {
    using namespace glifistore;
    using namespace glifistore::detail;
    CatalogState source;
    source.generation = 1;
    auto& table = source.tables["items"];
    table.storage = StorageMode::row;
    table.columns = {{"id", SqlType::bigint, true, false}, {"payload", SqlType::bigint, false, false}};
    for (const std::int64_t key : {8, -3, 5, 0}) {
        table.delta.push_back(Row{{key, -key}});
    }
    const auto legacy = take(encode_paged_catalog(source));
    require(legacy.has_value(), "boxed reference uses the paged format");
    const auto current = take(decode_paged_catalog(legacy->payload));
    const auto canonical = take(encode_paged_catalog(current));
    require(current.tables.at("items").delta.stores_bigints() && canonical &&
                canonical->payload == legacy->payload,
            "packed paged reopen emits the identical wire image");

    source.generation = 2;
    table.delta.mutable_at(1)[1] = std::int64_t{72};
    const auto target = take(decode_catalog(take(encode_catalog(source))));
    const auto expected = take(encode_paged_catalog(source));
    require(expected.has_value(), "boxed reference encodes the successor");

    const Scratch scratch;
    const auto file = take(SnapshotFile::open(scratch.path() / "packed-sparse.gsdb"));
    take(file->commit(legacy->payload, current.generation));
    const auto planned = take(plan_paged_row_replacements(*file, current, target));
    require(planned && planned->size() == 2, "packed sparse replacement stages header and touched record");
    std::vector<SnapshotPageUpdate> updates;
    for (const auto& image : *planned) {
        updates.push_back({image.id - 1, image.bytes});
    }
    take(file->commit_page_images(updates, target.generation));
    const auto reopened = take(file->read());
    require(reopened.payload == expected->payload, "packed sparse commit equals the complete legacy image");
    const auto found =
        take(find_paged_bigint_row(*file, {expected->root, 1, target.generation}, table.columns, -3));
    require(found && std::get<std::int64_t>(found->values[1]) == 72,
            "checked file lookup reads the exact updated packed row");
}

} // namespace

/// Runs branch routing and split invariants through checked page images.
int main() {
    try {
        canonical_bytes_and_corruption();
        routes_against_linear_reference();
        fixed_key_routing_matches_unsigned_reference();
        split_matches_occupied_byte_reference();
        reopened_pager_branch_routes_to_split_leaves();
        same_snapshot_owner_persists_index_and_typed_record_images();
        sparse_row_replacements_match_complete_encoding();
        complete_leaf_encoder();
        paged_full_catalog_leaf_matches_incremental();
        paged_full_catalog_key_error_order();
        packed_paged_row_roundtrip();
        std::cout << "Index branch encoding, routing, split and leaf composition passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
