#include "glifistore/storage/buffer_pool.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "storage/index/branch_page.hpp"
#include "storage/index/leaf_page.hpp"
#include "storage/index/tree_insert.hpp"
#include "storage/index/tree_lookup.hpp"
#include "storage/record/row_record_page.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::storage::BufferPool;
using glifistore::storage::kSnapshotPageBytes;
using glifistore::storage::PageFile;
using glifistore::storage::PageId;
using glifistore::storage::SnapshotFile;
using glifistore::storage::SnapshotPageUpdate;
using glifistore::storage::detail::BranchSeparator;
using glifistore::storage::detail::build_index_branch;
using glifistore::storage::detail::find_index_record;
using glifistore::storage::detail::IndexBranchView;
using glifistore::storage::detail::IndexLeafView;
using glifistore::storage::detail::initialize_index_leaf;
using glifistore::storage::detail::initialize_row_record_page;
using glifistore::storage::detail::insert_index_leaf;
using glifistore::storage::detail::insert_row_record;
using glifistore::storage::detail::insert_split_index_leaf;
using glifistore::storage::detail::plan_index_insert;
using glifistore::storage::detail::RowRecordPageView;
using glifistore::storage::detail::split_index_branch;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string{message});
    }
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

std::array<std::byte, 2> key_for(unsigned number) {
    return {static_cast<std::byte>(number / 256), static_cast<std::byte>(number % 256)};
}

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

struct Scratch {
    std::filesystem::path directory;

    Scratch() {
        const auto* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const auto root = configured == nullptr ? std::filesystem::temp_directory_path()
                                                : std::filesystem::path{configured};
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        directory = root / ("index-branch-" + std::to_string(stamp));
        require(std::filesystem::create_directories(directory), "create owned branch scratch directory");
    }

    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }
};

void reopened_pager_branch_routes_to_split_leaves() {
    const Scratch scratch;
    const auto path = scratch.directory / "branch.pages";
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

void same_v2_owner_persists_index_and_record_images() {
    const Scratch scratch;
    const auto index_path = scratch.directory / "index-planning.pages";
    const auto v2_path = scratch.directory / "records.gsdb";
    constexpr std::size_t kPageSize = kSnapshotPageBytes;
    std::vector<std::byte> original(7 * kPageSize + 1);
    const auto image = [&](std::size_t id) {
        return std::span(original).subspan((id - 1) * kPageSize, kPageSize);
    };
    take(initialize_index_leaf(image(2)));
    take(initialize_index_leaf(image(3)));
    take(initialize_row_record_page(image(4)));
    const auto first_key = key_for(3);
    const auto right_key = key_for(9);
    const auto inserted_key = key_for(6);
    const auto first_slot = take(insert_row_record(image(4), first_key));
    const auto right_slot = take(insert_row_record(image(4), right_key));
    take(insert_index_leaf(image(2), {first_key, first_slot}));
    take(insert_index_leaf(image(3), {right_key, right_slot}));
    const std::array separators{BranchSeparator{right_key, 3}};
    take(build_index_branch(image(1), 2, separators));
    take(build_index_branch(image(7), 8, {}));

    auto planning_file = take(PageFile::open(index_path, kPageSize, 6));
    for (PageId id = 1; id <= 6; ++id) {
        require(take(planning_file->allocate()) == id, "prepare known index page identifiers");
        if (id <= 3) {
            take(planning_file->write(id, image(id)));
        }
    }
    auto pool = take(BufferPool::create(planning_file, 1));
    const std::array<PageId, 2> reserved{5, 6};

    auto file = take(SnapshotFile::open(v2_path));
    take(file->commit(original, 1));
    require(take(find_index_record(*file, 1, 2, first_key, 1)) == first_slot &&
                !take(find_index_record(*file, 1, 2, inserted_key, 1)),
            "existing index paths use one v2 generation");
    std::array<std::byte, kPageSize> records;
    take(file->read_page(3, 1, records));
    const auto inserted_slot = take(insert_row_record(records, inserted_key));
    const auto plan = take(plan_index_insert(*pool, 1, 2, {inserted_key, inserted_slot}, reserved));
    require(plan.root == 6 && plan.height == 2 && plan.images.size() == 2,
            "private copied leaf and branch consume the two reserved images");

    const std::array after_images{SnapshotPageUpdate{3, records},
                                  SnapshotPageUpdate{plan.images[0].id - 1, plan.images[0].bytes},
                                  SnapshotPageUpdate{plan.images[1].id - 1, plan.images[1].bytes}};
    take(file->commit_page_images(after_images, 2));
    file.reset();
    file = take(SnapshotFile::open(v2_path));
    const auto current = take(file->layout());
    require(current.generation == 2 && current.payload_bytes == original.size(),
            "index and record changes reopen under the same v2 root generation");
    for (PageId root : {PageId{1}, plan.root}) {
        require(take(find_index_record(*file, root, 2, first_key, 2)) == first_slot &&
                    take(find_index_record(*file, root, 2, right_key, 2)) == right_slot,
                "both roots retain old point entries under the current v2 generation");
    }
    require(!take(find_index_record(*file, 1, 2, inserted_key, 2)) &&
                take(find_index_record(*file, plan.root, 2, inserted_key, 2)) == inserted_slot,
            "only the newly prepared root reaches the inserted record");
    take(file->read_page(3, 2, records));
    const auto rows = take(RowRecordPageView::open(records));
    const auto inserted = rows.find(inserted_slot);
    require(inserted && std::ranges::equal(*inserted, inserted_key),
            "returned slot borrows exact record bytes");
    const auto first = rows.find(first_slot);
    const auto right = rows.find(right_slot);
    require(first && right && std::ranges::equal(*first, first_key) && std::ranges::equal(*right, right_key),
            "existing record slots still name the original data");

    const auto stale = find_index_record(*file, 1, 2, first_key, 1);
    const auto partial_root = find_index_record(*file, 8, 1, first_key, 2);
    const auto partial_child = find_index_record(*file, 7, 2, first_key, 2);
    require(!stale && stale.error().code == ErrorCode::conflict && !partial_root &&
                partial_root.error().code == ErrorCode::invalid_argument && !partial_child &&
                partial_child.error().code == ErrorCode::corruption,
            "stale generations and incomplete page bounds reject before navigation");
}

} // namespace

int main() {
    try {
        canonical_bytes_and_corruption();
        routes_against_linear_reference();
        split_matches_occupied_byte_reference();
        reopened_pager_branch_routes_to_split_leaves();
        same_v2_owner_persists_index_and_record_images();
        std::cout << "Index branch encoding, routing, split and leaf composition passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
