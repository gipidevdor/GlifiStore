// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/snapshot_file.hpp"
#include "storage/index/branch_page.hpp"
#include "storage/index/tree_insert.hpp"
#include "storage/index/tree_lookup.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::Result;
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
using glifistore::storage::detail::IndexInsertPlan;
using glifistore::storage::detail::IndexLeafEntry;
using glifistore::storage::detail::IndexLeafView;
using glifistore::storage::detail::initialize_index_leaf;
using glifistore::storage::detail::insert_index_leaf;
using glifistore::storage::detail::max_index_key_bytes;
using glifistore::storage::detail::plan_index_insert;

constexpr std::uint32_t kPageBytes = 4096;
constexpr std::size_t kKeyBytes = max_index_key_bytes(kPageBytes);
constexpr std::uint64_t kPageLimit = 64;
using WideKey = std::array<std::byte, kKeyBytes>;
using PageBytes = std::array<std::byte, kPageBytes>;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string{message});
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

/// Compares the returned diagnostic with the error expected by the fixture.
void expect_error(const Result<IndexInsertPlan>& plan, ErrorCode code, std::string_view description) {
    require(!plan && plan.error().code == code, description);
}

/// Encodes a fixture ordinal as an ordered index key.
WideKey key_for(unsigned number) {
    WideKey result{};
    result[0] = static_cast<std::byte>(number / 256);
    result[1] = static_cast<std::byte>(number % 256);
    return result;
}

struct ScratchDirectory {
    /// Creates a private scratch directory for the insertion fixture.
    ScratchDirectory() {
        const auto* environment = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const auto base = environment != nullptr ? std::filesystem::path{environment}
                                                 : std::filesystem::temp_directory_path();
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = base / ("glifistore-index-insert-" + std::to_string(stamp));
        require(std::filesystem::create_directories(path), "create owned insertion test scratch directory");
    }

    /// Removes the private fixture directory after its handles are released.
    ~ScratchDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }

    std::filesystem::path path;
};

/// Fills a leaf to force the insertion planner through a split.
PageId make_full_leaf(PageFile& file, unsigned base, PageId next = 0) {
    const auto leaf = take(file.allocate());
    PageBytes bytes{};
    take(initialize_index_leaf(bytes, next));
    for (unsigned offset = 0; offset < 8; offset += 2) {
        const auto number = base + offset;
        take(insert_index_leaf(bytes, {key_for(number), number + 1}));
    }
    take(file.write(leaf, bytes));
    return leaf;
}

/// Allocates the fresh destination IDs consumed by an insertion plan.
template <std::size_t Size> std::array<PageId, Size> reserve_pages(PageFile& file) {
    std::array<PageId, Size> ids{};
    for (auto& id : ids) {
        id = take(file.allocate());
    }
    return ids;
}

/// Writes the staged index images into the fixture file.
void install(PageFile& file, const IndexInsertPlan& plan) {
    for (const auto& image : plan.images) {
        take(file.write(image.id, image.bytes));
    }
    take(file.sync());
}

/// Checks that old tree agrees with the previously published point oracle after reopening.
void verifies_cascading_split(const std::filesystem::path& path) {
    auto file = take(PageFile::open(path, kPageBytes, kPageLimit));
    constexpr unsigned kFanout = 5;
    constexpr unsigned kStride = 10;
    std::array<PageId, kFanout * kFanout> leaf_ids{};
    PageId next = 0;
    for (unsigned remaining = kFanout * kFanout; remaining > 0; --remaining) {
        const auto index = remaining - 1;
        next = make_full_leaf(*file, index * kStride, next);
        leaf_ids[index] = next;
    }

    std::array<PageId, kFanout> branch_ids{};
    for (unsigned group = 0; group < kFanout; ++group) {
        const auto first = group * kFanout;
        std::array<WideKey, kFanout - 1> keys{};
        std::array<BranchSeparator, kFanout - 1> separators{};
        for (unsigned index = 1; index < kFanout; ++index) {
            keys[index - 1] = key_for((first + index) * kStride);
            separators[index - 1] = {keys[index - 1], leaf_ids[first + index]};
        }
        PageBytes bytes{};
        take(build_index_branch(bytes, leaf_ids[first], separators));
        branch_ids[group] = take(file->allocate());
        take(file->write(branch_ids[group], bytes));
    }

    const auto root = take(file->allocate());
    std::array<WideKey, kFanout - 1> root_keys{};
    std::array<BranchSeparator, kFanout - 1> root_separators{};
    for (unsigned index = 1; index < kFanout; ++index) {
        root_keys[index - 1] = key_for(index * kFanout * kStride);
        root_separators[index - 1] = {root_keys[index - 1], branch_ids[index]};
    }
    PageBytes root_bytes{};
    take(build_index_branch(root_bytes, branch_ids.front(), root_separators));
    take(file->write(root, root_bytes));
    take(file->sync());

    const auto reserved = reserve_pages<8>(*file);
    std::vector<std::vector<std::byte>> original;
    for (PageId id = 1; id <= root; ++id) {
        original.push_back(take(file->read(id)));
    }

    auto pool = take(BufferPool::create(file, 1));
    constexpr unsigned kInsertedNumber = 123;
    constexpr std::uint64_t kInsertedRecord = 90001;
    const auto key = key_for(kInsertedNumber);
    const auto rejected =
        plan_index_insert(*pool, root, 3, {key, kInsertedRecord}, std::span{reserved}.first(6));
    expect_error(rejected, ErrorCode::limit, "reservation exhaustion after both internal splits");
    const auto plan = take(plan_index_insert(*pool, root, 3, {key, kInsertedRecord}, reserved));
    require(plan.height == 4 && plan.root == reserved[6] && plan.images.size() == 7,
            "full leaf and two full ancestors produce seven images and a fourth level");
    for (std::size_t index = 0; index < plan.images.size(); ++index) {
        require(plan.images[index].id == reserved[index] && plan.images[index].bytes.size() == kPageBytes,
                "installation order consumes the reserved prefix and preserves geometry");
    }
    require(take(file->read(reserved.front())) == std::vector<std::byte>(kPageBytes),
            "successor page remains unwritten until caller installs the result");
    require(!take(find_index_record(*pool, root, 3, key)), "old root excludes insertion during planning");

    pool.reset();
    install(*file, plan);
    for (PageId id = 1; id <= root; ++id) {
        require(take(file->read(id)) == original[static_cast<std::size_t>(id - 1)],
                "rejected, successful and installed plans preserve source pages byte for byte");
    }
    require(take(file->read(reserved.back())) == std::vector<std::byte>(kPageBytes),
            "the unused reservation remains untouched");
    file.reset();

    file = take(PageFile::open(path, kPageBytes, kPageLimit));
    pool = take(BufferPool::create(file, 1));
    for (unsigned probe = 0; probe < kFanout * kFanout * kStride; ++probe) {
        const auto suffix = probe % kStride;
        const auto existing =
            suffix <= 6 && suffix % 2 == 0 ? std::optional<std::uint64_t>{probe + 1} : std::nullopt;
        const auto new_value = probe == kInsertedNumber ? std::optional{kInsertedRecord} : existing;
        const auto probe_key = key_for(probe);
        require(take(find_index_record(*pool, root, 3, probe_key)) == existing,
                "old tree agrees with the previously published point oracle after reopening");
        require(take(find_index_record(*pool, plan.root, plan.height, probe_key)) == new_value,
                "new tree agrees with the point oracle after reopening");
    }
}

/// Checks that the fitted promotion preserves the split pair and right-inclusive fence.
void verifies_fit_and_rejections(const std::filesystem::path& path) {
    auto file = take(PageFile::open(path, kPageBytes, kPageLimit));
    const auto leaf = take(file->allocate());
    const auto successor = take(file->allocate());
    const auto branch = take(file->allocate());
    const auto cyclic = take(file->allocate());
    const auto dangling = take(file->allocate());
    constexpr PageId kMissingChild = kPageLimit + 1;
    PageBytes original_leaf{};
    take(initialize_index_leaf(original_leaf, successor));
    take(insert_index_leaf(original_leaf, {key_for(2), 33}));
    take(file->write(leaf, original_leaf));
    PageBytes bytes{};
    take(initialize_index_leaf(bytes));
    take(file->write(successor, bytes));
    take(build_index_branch(bytes, leaf, {}));
    take(file->write(branch, bytes));
    take(build_index_branch(bytes, cyclic, {}));
    take(file->write(cyclic, bytes));
    take(build_index_branch(bytes, kMissingChild, {}));
    take(file->write(dangling, bytes));
    const auto full_child = make_full_leaf(*file, 10);
    const auto room_in_parent = take(file->allocate());
    take(build_index_branch(bytes, full_child, {}));
    take(file->write(room_in_parent, bytes));
    take(file->sync());

    const auto reserved = reserve_pages<4>(*file);
    auto pool = take(BufferPool::create(file, 1));
    const auto key = key_for(1);
    const auto leaf_plan = take(plan_index_insert(*pool, leaf, 1, {key, 7}, reserved));
    require(leaf_plan.root == reserved[0] && leaf_plan.height == 1 && leaf_plan.images.size() == 1,
            "root matching a leaf that fits has one image");
    const auto branch_plan = take(plan_index_insert(*pool, branch, 2, {key, 7}, reserved));
    require(branch_plan.root == reserved[1] && branch_plan.height == 2 && branch_plan.images.size() == 2,
            "replacing the branch's leftmost child fits without adding a separator or level");
    const auto fitted_promotion =
        take(plan_index_insert(*pool, room_in_parent, 2, {key_for(13), 77}, reserved));
    require(fitted_promotion.root == reserved[2] && fitted_promotion.height == 2 &&
                fitted_promotion.images.size() == 3,
            "a fitting parent accepts the promoted separator without splitting");
    const auto left_leaf = take(IndexLeafView::open(fitted_promotion.images[0].bytes));
    const auto right_leaf = take(IndexLeafView::open(fitted_promotion.images[1].bytes));
    const auto fitted_parent = take(IndexBranchView::open(fitted_promotion.images[2].bytes));
    require(fitted_parent.size() == 1 && fitted_parent.child_for(right_leaf[0].key) == reserved[1] &&
                left_leaf.next_page() == reserved[1] && right_leaf.next_page() == 0,
            "the fitted promotion preserves the split pair and right-inclusive fence");

    expect_error(plan_index_insert(*pool, leaf, 1, {key_for(2), 7}, {}), ErrorCode::constraint,
                 "duplicate detection precedes reservation exhaustion");
    expect_error(plan_index_insert(*pool, leaf, 1, {key, 7}, {}), ErrorCode::limit,
                 "insertion needs at least one reservation");
    expect_error(plan_index_insert(*pool, leaf, 1, {key, 7}, std::array{successor}),
                 ErrorCode::invalid_argument, "observed leaf successor cannot be a reserved page");
    expect_error(plan_index_insert(*pool, branch, 2, {key, 7}, std::array{leaf}), ErrorCode::invalid_argument,
                 "observed source child cannot be a reserved page");
    expect_error(plan_index_insert(*pool, branch, 2, {key, 7}, std::array{branch}),
                 ErrorCode::invalid_argument, "root cannot be a reserved page");
    expect_error(plan_index_insert(*pool, leaf, 1, {key, 7}, std::array{reserved[0], reserved[0]}),
                 ErrorCode::invalid_argument, "duplicate reservations are rejected");
    expect_error(plan_index_insert(*pool, leaf, 1, {key, 7}, std::array<PageId, 1>{0}),
                 ErrorCode::invalid_argument, "zero reservation is rejected");
    expect_error(plan_index_insert(*pool, leaf, 1, {key, 7}, std::array<PageId, 34>{}),
                 ErrorCode::invalid_argument, "reservation count is bounded");
    expect_error(plan_index_insert(*pool, leaf, 0, {key, 7}, reserved), ErrorCode::invalid_argument,
                 "zero source height is rejected");
    expect_error(plan_index_insert(*pool, leaf, 17, {key, 7}, reserved), ErrorCode::invalid_argument,
                 "source height past the bound is rejected");
    expect_error(plan_index_insert(*pool, kMissingChild, 1, {key, 7}, reserved), ErrorCode::invalid_argument,
                 "invalid root pin retains the pager diagnostic");
    expect_error(plan_index_insert(*pool, dangling, 2, {key, 7}, reserved), ErrorCode::corruption,
                 "declared child that cannot be pinned is corrupt");
    expect_error(plan_index_insert(*pool, cyclic, 2, {key, 7}, reserved), ErrorCode::corruption,
                 "an encountered path cycle is corrupt");
    expect_error(plan_index_insert(*pool, branch, 1, {key, 7}, reserved), ErrorCode::corruption,
                 "branch and leaf tags remain distinct at the declared horizon");
    const std::array<std::byte, kKeyBytes + 1> too_long{};
    expect_error(plan_index_insert(*pool, leaf, 1, {too_long, 7}, reserved), ErrorCode::limit,
                 "key width is checked against the pager geometry");
    {
        const auto unrelated = take(pool->pin(successor));
        expect_error(plan_index_insert(*pool, leaf, 1, {key, 7}, reserved), ErrorCode::busy,
                     "the planner does not invalidate an unrelated pin when the pool is busy");
    }
    require(take(file->read(leaf)) == std::vector(original_leaf.begin(), original_leaf.end()),
            "rejected requests preserve the complete source payload");
    pool.reset();
    install(*file, branch_plan);
    pool = take(BufferPool::create(file, 1));
    require(take(find_index_record(*pool, branch_plan.root, branch_plan.height, key)) == 7,
            "installing the fitted branch makes the inserted point visible");
    require(!take(find_index_record(*pool, branch, 2, key)),
            "installing the fitted branch leaves old root valid");
}

/// Checks that stale snapshot generation rejects before interpreting page identifiers.
void verifies_snapshot_reader(const std::filesystem::path& directory) {
    constexpr PageId kPartialPage = 7;
    constexpr PageId kRoot = 1;
    constexpr PageId kLeaf = 2;
    constexpr PageId kDangling = 3;
    const auto snapshot_path = directory / "direct-index.gsdb";
    std::vector<std::byte> original(6 * kSnapshotPageBytes + 1);
    original.back() = std::byte{0x5a};
    const auto image = [&](PageId id) {
        return std::span(original).subspan((id - 1) * kSnapshotPageBytes, kSnapshotPageBytes);
    };
    take(build_index_branch(image(kRoot), kLeaf, {}));
    take(build_index_branch(image(kDangling), kPartialPage, {}));
    take(initialize_index_leaf(image(kLeaf)));
    const auto snapshot_key = [](unsigned value) {
        std::array<std::byte, max_index_key_bytes(kSnapshotPageBytes)> key{};
        key.front() = static_cast<std::byte>(value);
        return key;
    };
    for (unsigned value : {2U, 4U, 6U, 8U}) {
        const auto key = snapshot_key(value);
        take(insert_index_leaf(image(kLeaf), {key, value}));
    }

    auto snapshot = take(SnapshotFile::open(snapshot_path));
    take(snapshot->commit(original, 1));
    constexpr std::array<PageId, 3> reserved{5, 4, 6};
    const auto key = snapshot_key(3);
    const auto existing_key = snapshot_key(4);
    const IndexLeafEntry entry{key, 33};
    const auto planned = take(plan_index_insert(*snapshot, kRoot, 2, entry, reserved, 1));

    auto paged = take(PageFile::open(directory / "direct-reference.pages", kSnapshotPageBytes, 6));
    for (PageId id = 1; id <= 6; ++id) {
        require(take(paged->allocate()) == id, "reference uses the same index page identifiers");
        take(paged->write(id, image(id)));
    }
    auto pool = take(BufferPool::create(paged, 1));
    const auto reference = take(plan_index_insert(*pool, kRoot, 2, entry, reserved));
    require(planned.height == reference.height && planned.root == reference.root &&
                planned.root == reserved.back() && planned.images.size() == reserved.size(),
            "direct and pinned planner form the same replacement root after a leaf split");
    require(std::ranges::equal(planned.images, reference.images,
                               [](const auto& left, const auto& right) {
                                   return left.id == right.id && left.bytes == right.bytes;
                               }),
            "direct and pinned planners produce the same ordered images byte for byte");

    expect_error(plan_index_insert(*snapshot, 0, 0, entry, {}, 0), ErrorCode::conflict,
                 "stale snapshot generation rejects before interpreting page identifiers");
    expect_error(plan_index_insert(*snapshot, kPartialPage, 1, entry, reserved, 1),
                 ErrorCode::invalid_argument, "partial final page is not an index root");
    expect_error(plan_index_insert(*snapshot, kDangling, 2, entry, reserved, 1), ErrorCode::corruption,
                 "branch cannot follow a child into the partial final page");
    expect_error(plan_index_insert(*snapshot, kRoot, 2, entry, std::array{kPartialPage}, 1),
                 ErrorCode::invalid_argument, "partial final page is not a usable reservation");
    expect_error(plan_index_insert(*snapshot, kRoot, 2, entry, std::array<PageId, 1>{8}, 1),
                 ErrorCode::invalid_argument, "reservations must belong to the full snapshot extent");
    expect_error(plan_index_insert(*snapshot, kRoot, 2, entry, std::array{kLeaf}, 1),
                 ErrorCode::invalid_argument, "a direct plan cannot overwrite a live child");
    expect_error(plan_index_insert(*snapshot, kRoot, 17, entry, reserved, 1), ErrorCode::invalid_argument,
                 "the direct planner retains the height bound");
    expect_error(plan_index_insert(*snapshot, kRoot, 2, {existing_key, 99}, reserved, 1),
                 ErrorCode::constraint, "duplicate keys retain their error under direct planning");
    const auto unchanged = take(snapshot->read());
    require(unchanged.generation == 1 && unchanged.payload == original &&
                !take(find_index_record(*snapshot, kRoot, 2, key, 1)),
            "planning preserves the original generation, bytes and visible root");

    std::array<SnapshotPageUpdate, reserved.size()> updates{};
    std::ranges::transform(planned.images, updates.begin(),
                           [](const auto& page) { return SnapshotPageUpdate{page.id - 1, page.bytes}; });
    std::ranges::sort(updates, {}, &SnapshotPageUpdate::index);
    take(snapshot->commit_page_images(updates, 2));
    snapshot.reset();
    snapshot = take(SnapshotFile::open(snapshot_path));
    const auto committed = take(snapshot->read());
    require(committed.generation == 2 && committed.payload.size() == original.size() &&
                committed.payload.back() == original.back() &&
                take(find_index_record(*snapshot, planned.root, planned.height, key, 2)) == 33 &&
                !take(find_index_record(*snapshot, kRoot, 2, key, 2)) &&
                take(find_index_record(*snapshot, kRoot, 2, existing_key, 2)) == 4,
            "legacy image installation reopens both roots without changing the old tree or final extent");
    const auto retry = snapshot->commit_page_images(updates, 2);
    require(!retry && retry.error().code == ErrorCode::conflict,
            "the original plan's generation cannot be committed again");
}

} // namespace

/// Runs staged insertion, split propagation and root growth cases.
int main() {
    try {
        const ScratchDirectory scratch;
        verifies_cascading_split(scratch.path / "cascading.pages");
        verifies_fit_and_rejections(scratch.path / "fitting.pages");
        verifies_snapshot_reader(scratch.path);
        std::cout << "B+Tree insertion, ancestor promotions, legacy planning, rejection and reopen passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
