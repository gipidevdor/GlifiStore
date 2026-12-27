// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/row_cursor.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace paged = glifistore::storage::paged;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;

constexpr paged::Anchor kAnchor{8, 1000, {3, 5}, {1000, 8}};
constexpr paged::PageRef kDirectory{78, 7};
constexpr std::uint64_t kTable = 9;
constexpr paged::TableDescriptor kDescriptor{
    kTable, 2, 6, 9980, glifistore::StorageMode::hybrid, {998, 6}, kDirectory, {}, {987, 6}};

/// Raise a diagnostic if the cursor differs from the fixture.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwrap a checked operation and preserve its diagnostic.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Require the named failure category.
template <typename T> void rejects(const Result<T>& result, ErrorCode expected, std::string_view message) {
    require(!result && result.error().code == expected, message);
}

struct Pages {
    std::map<std::uint64_t, paged::PageImage> images;
    std::vector<paged::PageRef> visited;
    std::optional<paged::PageRef> fail;

    /// Encode checked leaf bytes under the named table and page.
    void leaf(paged::PageRef ref, std::initializer_list<paged::RowDirectoryEntry> entries) {
        const auto cells = std::span{entries.begin(), entries.size()};
        images.emplace(ref.id, take(paged::encode_row_directory_leaf(ref, kAnchor.identity, kTable, cells)));
    }

    /// Encode a branch. Caller-selected child fences may disagree with the child images.
    void branch(paged::PageRef ref, std::uint8_t height,
                std::initializer_list<paged::RowDirectoryChild> children) {
        const auto cells = std::span{children.begin(), children.size()};
        images.emplace(
            ref.id, take(paged::encode_row_directory_branch(ref, kAnchor.identity, kTable, height, cells)));
    }

    /// Report every demanded read so unchecked, speculative and extra reads are observable.
    [[nodiscard]] paged::RowDirectoryCursor::Reader reader() {
        return [this](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) -> Result<void> {
            visited.push_back(ref);
            require(kind == paged::PageKind::row_directory && bytes.size() == paged::kPageBytes,
                    "the cursor requests a complete directory page only");
            if (fail == ref) {
                return std::unexpected(Error{ErrorCode::io, "cut directory read", 17});
            }
            const auto page = images.find(ref.id);
            require(page != images.end(), "the cursor reads only the known fixture pages");
            std::ranges::copy(page->second, bytes.begin());
            return {};
        };
    }
};

/// Issue a V3 epoch containing optional reserved addresses.
[[nodiscard]] std::shared_ptr<const paged::RootEpoch> register_epoch(paged::EpochRegistry& registry,
                                                                     std::uint64_t credit = 0) {
    paged::RootSet roots{.generation = kAnchor.generation, .high_water = kAnchor.high_water};
    if (credit != 0) {
        roots.credits[0] = credit;
        roots.credit_count = 1;
    }
    return take(registry.register_epoch(kAnchor, roots));
}

/// Build one live row-record locator without requiring a payload page in the fixture.
[[nodiscard]] paged::RowDirectoryEntry record(std::uint64_t row, std::uint64_t page = 950) {
    return {row, 4, paged::RowRecordLocation{{page, 4}, 2}};
}

/// Build one directory tombstone.
[[nodiscard]] paged::RowDirectoryEntry tombstone(std::uint64_t row) {
    return {row, 4, paged::RowTombstone{}};
}

/// Check ordered visits across fragmented pages, pause/move and exact independent budgets.
void fragmented_tree() {
    auto registry = take(paged::EpochRegistry::create(kAnchor.identity, 1));
    Pages pages;
    constexpr paged::PageRef left{27, 6};
    constexpr paged::PageRef right{9, 6};
    constexpr paged::PageRef first{77, 5};
    constexpr paged::PageRef second{3, 5};
    constexpr paged::PageRef third{59, 5};
    constexpr paged::PageRef last{61, 5};
    const paged::RowDirectoryEntry segment{11, 4, paged::SegmentRowLocation{15, 8}};
    pages.branch(kDirectory, 2, {{3, left}, {20, right}});
    pages.branch(left, 1, {{3, first}, {11, second}});
    pages.branch(right, 1, {{20, third}, {9000, last}});
    pages.leaf(first, {record(3), tombstone(7), record(9)});
    pages.leaf(second, {segment, tombstone(16)});
    pages.leaf(third, {tombstone(20), record(22, 949)});
    pages.leaf(last, {record(9000, 948), tombstone(9004)});
    {
        auto cursor = take(
            paged::RowDirectoryCursor::open(register_epoch(*registry), kDescriptor, pages.reader(), {7, 9}));
        require(pages.visited.empty() && registry->oldest_live_generation() == kAnchor.generation,
                "open retains its epoch without reading a directory page");
        const auto first_row = take(cursor.next());
        require(first_row == record(3) &&
                    pages.visited == std::vector<paged::PageRef>{kDirectory, left, first},
                "first row reads only its path");
        auto moved = std::move(cursor);
        // The moved-from cursor owns no checkpoint and next() explicitly reports closed.
        // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        rejects(cursor.next(), ErrorCode::closed, "moving a cursor does not leave two active traversals");
        require(take(moved.next()) == record(9) && pages.visited.size() == 3,
                "advancing over a tombstone in one leaf requires no I/O");
        require(take(moved.next()) == segment && take(moved.next()) == record(22, 949) &&
                    take(moved.next()) == record(9000, 948),
                "remaining encounters retain typed locators and exact sparse identities");
        require(!take(moved.next()) && !take(moved.next()) &&
                    pages.visited ==
                        std::vector<paged::PageRef>{kDirectory, left, first, second, right, third, last},
                "exact page and entry budgets admit the trailing tombstone and clean end");
        require(first_row == record(3) && registry->oldest_live_generation() == kAnchor.generation,
                "frame reuse preserves emitted values and the retained checkpoint");
    }
    require(!registry->oldest_live_generation(), "destruction releases the retained epoch");
    pages.visited.clear();
    auto complete =
        take(paged::RowDirectoryCursor::open(register_epoch(*registry), kDescriptor, pages.reader(), {7, 9}));
    std::vector<paged::RowDirectoryEntry> received;
    const auto visit = [&](const paged::RowDirectoryEntry& entry) -> Result<void> {
        received.push_back(entry);
        return {};
    };
    require(complete.visit_all(visit).has_value() &&
                received == std::vector{record(3), record(9), segment, record(22, 949), record(9000, 948)} &&
                pages.visited ==
                    std::vector<paged::PageRef>{kDirectory, left, first, second, right, third, last},
            "complete visitor keeps individual locator order and exact page and slot budgets");
    require(complete.visit_all(visit).has_value() && received.size() == 5 && !take(complete.next()),
            "a completed visitor and individual reader share the clean end state");
}

/// A checked exact seek preserves one path for an ordered suffix and its independent limits.
void exact_seek() {
    auto registry = take(paged::EpochRegistry::create(kAnchor.identity, 1));
    const auto epoch = register_epoch(*registry);
    Pages pages;
    constexpr paged::PageRef left{27, 6};
    constexpr paged::PageRef right{9, 6};
    constexpr paged::PageRef first{77, 5};
    constexpr paged::PageRef second{3, 5};
    constexpr paged::PageRef third{59, 5};
    constexpr paged::PageRef last{61, 5};
    pages.branch(kDirectory, 2, {{3, left}, {20, right}});
    pages.branch(left, 1, {{3, first}, {11, second}});
    pages.branch(right, 1, {{20, third}, {9000, last}});
    pages.leaf(first, {record(3), record(9)});
    pages.leaf(second, {record(11), tombstone(16)});
    pages.leaf(third, {tombstone(20), record(22)});
    pages.leaf(last, {record(9000), tombstone(9004)});

    // The skipped prefix has an independent caller witness in the constructed-range route.
    pages.fail = first;
    auto cursor = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader(), {6, 5}));
    rejects(cursor.seek_exact(0), ErrorCode::invalid_argument, "seek requires a positive identity");
    require(pages.visited.empty(), "a rejected seek identity does no work");
    require(take(cursor.seek_exact(11)) &&
                pages.visited == std::vector<paged::PageRef>{kDirectory, left, second},
            "seek checks only the exact root path and leaves its first slot unvisited");
    rejects(cursor.seek_exact(22), ErrorCode::invalid_argument, "seek cannot reposition an active traversal");
    require(take(cursor.next()) == record(11) && pages.visited.size() == 3,
            "the exact start is returned without another page read");
    require(take(cursor.next()) == record(22) &&
                pages.visited == std::vector<paged::PageRef>{kDirectory, left, second, right, third},
            "the checked parent path continues across the next subtree without restarting");
    require(take(cursor.next()) == record(9000) &&
                pages.visited == std::vector<paged::PageRef>{kDirectory, left, second, right, third, last},
            "the next leaf consumes precisely one additional page read");
    rejects(cursor.next(), ErrorCode::limit, "the trailing tombstone requires another row visit");
    rejects(cursor.next(), ErrorCode::closed, "a failed suffix closes its retained path");

    pages.visited.clear();
    auto missing = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader(), {3, 0}));
    require(!take(missing.seek_exact(15)) && !take(missing.next()) &&
                pages.visited == std::vector<paged::PageRef>{kDirectory, left, second},
            "a missing exact slot closes cleanly without scanning successor leaves");
    pages.visited.clear();
    auto tomb = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader(), {3, 1}));
    require(take(tomb.seek_exact(20)), "an exact tombstone slot is a valid seek position");
    rejects(tomb.next(), ErrorCode::limit, "a tombstone consumes the first ordinary visit");
    require(pages.visited == std::vector<paged::PageRef>{kDirectory, right, third},
            "the positioned leaf is reused when the visit limit rejects its next slot");

    pages.visited.clear();
    pages.fail = second;
    auto bounded = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader(), {2, 1}));
    rejects(bounded.seek_exact(11), ErrorCode::limit,
            "page admission precedes the competing target I/O failure");
    require(pages.visited == std::vector<paged::PageRef>{kDirectory, left},
            "seek respects page allowance before invoking the target reader");
    pages.visited.clear();
    auto broken = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader(), {3, 1}));
    const auto failure = broken.seek_exact(11);
    require(!failure && failure.error().code == ErrorCode::io &&
                failure.error().message == "cut directory read" && failure.error().offset == 17,
            "the exact seek retains the first reached reader error");
    rejects(broken.next(), ErrorCode::closed, "a failed seek does not leave a partial path");

    pages.visited.clear();
    pages.fail.reset();
    pages.images.erase(right.id);
    pages.branch(right, 1, {{21, third}, {9000, last}});
    auto bad_edge = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader()));
    rejects(bad_edge.seek_exact(22), ErrorCode::corruption, "seek requires an exact inherited lower fence");
    require(pages.visited == std::vector<paged::PageRef>{kDirectory, right},
            "a false parent edge prevents opening its target leaf");
}

/// Exercise a leaf's maximum slot count and entry exhaustion including dead rows.
void wide_leaf_budget() {
    auto registry = take(paged::EpochRegistry::create(kAnchor.identity, 1));
    const auto epoch = register_epoch(*registry);
    Pages pages;
    std::vector<paged::RowDirectoryEntry> entries;
    for (std::size_t row = 1; row <= paged::kMaxRowDirectoryLeafEntries; ++row) {
        entries.push_back(row == 1 ? record(row) : tombstone(row));
    }
    pages.images.emplace(
        kDirectory.id, take(paged::encode_row_directory_leaf(kDirectory, kAnchor.identity, kTable, entries)));
    auto exact =
        take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader(), {1, entries.size()}));
    require(take(exact.next()) == record(1) && !take(exact.next()) && pages.visited.size() == 1,
            "an exact budget visits each slot of the widest leaf");

    auto exhausted =
        take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader(), {1, entries.size() - 1}));
    require(take(exhausted.next()) == record(1), "one-short budget retains its first live result");
    rejects(exhausted.next(), ErrorCode::limit, "a dead slot also consumes entry budget");
    rejects(exhausted.next(), ErrorCode::closed, "entry exhaustion closes the cursor");
    require(pages.visited.size() == 2, "entry exhaustion causes no extra page reads");

    auto visitor_exhausted =
        take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader(), {1, entries.size() - 1}));
    std::size_t visited = 0;
    const auto rejected =
        visitor_exhausted.visit_all([&](const paged::RowDirectoryEntry& entry) -> Result<void> {
            require(entry == record(1), "complete visitor receives only the live prefix");
            ++visited;
            return {};
        });
    require(!rejected && rejected.error().code == ErrorCode::limit && visited == 1 &&
                pages.visited.size() == 3,
            "visitor charges each trailing tombstone after emitting the available live prefix");
    rejects(visitor_exhausted.next(), ErrorCode::closed, "a failed complete visitor closes individual reads");

    auto page_limited = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader(), {0, 1}));
    rejects(page_limited.next(), ErrorCode::limit, "page budget rejects before calling the reader");
    require(pages.visited.size() == 3, "zero page budget causes no read");
}

/// A leaf proof never moves an invalid later table coordinate ahead of the checked prefix.
void ordered_leaf_rejections() {
    auto registry = take(paged::EpochRegistry::create(kAnchor.identity, 1));
    const auto epoch = register_epoch(*registry);
    auto table = kDescriptor;
    table.row_id_high_water = 3;
    auto newer = record(3);
    newer.version = kDirectory.birth;
    newer.location = paged::RowRecordLocation{{949, kDirectory.birth}, 1};
    for (const auto& later : {record(4), newer, record(3, kAnchor.high_water + 1)}) {
        Pages pages;
        pages.leaf(kDirectory, {record(1), record(2), later});
        auto step = take(paged::RowDirectoryCursor::open(epoch, table, pages.reader()));
        require(take(step.next()) == record(1) && take(step.next()) == record(2),
                "a declined leaf proof still exposes both prior live locators");
        const auto failure = step.next();
        rejects(failure, ErrorCode::corruption, "the unreached table or reference fault remains checked");
        for (const auto visits : {2U, 3U}) {
            auto visit = take(paged::RowDirectoryCursor::open(epoch, table, pages.reader(), {1, visits}));
            std::size_t count = 0;
            const auto checked = visit.visit_all([&](const paged::RowDirectoryEntry& entry) -> Result<void> {
                ++count;
                require(entry == record(count), "the shared checked page reference preserves the prefix");
                return {};
            });
            rejects(checked, visits == 2 ? ErrorCode::limit : ErrorCode::corruption,
                    "row-visit exhaustion still precedes the competing third locator");
            require(count == 2 && (visits == 2 || checked.error().message == failure.error().message),
                    "both locator routes reject at the exact same first diagnostic");
            rejects(visit.next(), ErrorCode::closed, "the failed visit closes its local path");
        }
    }
}

/// A checked row address may be a directory ancestor on the next leaf's replacement path.
void replaced_leaf_path() {
    auto registry = take(paged::EpochRegistry::create(kAnchor.identity, 1));
    const auto epoch = register_epoch(*registry);
    Pages pages;
    constexpr paged::PageRef left{27, 6};
    constexpr paged::PageRef right{950, 6};
    constexpr paged::PageRef first{34, 5};
    constexpr paged::PageRef second{35, 5};
    constexpr paged::PageRef third{36, 5};
    constexpr paged::PageRef last{37, 5};
    pages.branch(kDirectory, 2, {{1, left}, {5, right}});
    pages.branch(left, 1, {{1, first}, {3, second}});
    pages.branch(right, 1, {{5, third}, {7, last}});
    pages.leaf(first, {record(1), record(2)});
    pages.leaf(second, {record(3), record(4)});
    pages.leaf(third, {record(5), record(6)});
    pages.fail = last;
    auto cursor = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader()));
    std::size_t count = 0;
    const auto result = cursor.visit_all([&](const paged::RowDirectoryEntry& entry) -> Result<void> {
        ++count;
        require(entry == record(count), "repeated record references retain ordered identities");
        return {};
    });
    rejects(result, ErrorCode::corruption, "reused frame must reject a newly conflicting ancestor");
    require(count == 4 &&
                pages.visited == std::vector<paged::PageRef>{kDirectory, left, first, second, right, third},
            "an address proof expires before the next subtree and its competing later read");
    rejects(cursor.next(), ErrorCode::closed, "the invalid new path cannot emit additional rows");
}

/// Treat a canonical empty table separately from invalid checkpoint and descriptor bindings.
void admission() {
    auto registry = take(paged::EpochRegistry::create(kAnchor.identity, 1));
    const auto epoch = register_epoch(*registry, 87);
    Pages pages;
    auto table = kDescriptor;
    table.row_directory = {};
    table.segment_manifest = {};
    auto empty = take(paged::RowDirectoryCursor::open(epoch, table, pages.reader(), {0, 0}));
    require(!take(empty.next()) && !take(empty.next()) && pages.visited.empty(),
            "a null directory ends even when the RowId high water records old identities");
    rejects(paged::RowDirectoryCursor::open({}, table, pages.reader()), ErrorCode::invalid_argument,
            "cursor creation requires a retained checkpoint");
    rejects(paged::RowDirectoryCursor::open(epoch, table, {}), ErrorCode::invalid_argument,
            "cursor creation requires a reader");
    table.revision = kAnchor.generation + 1;
    rejects(paged::RowDirectoryCursor::open(epoch, table, pages.reader()), ErrorCode::invalid_argument,
            "future table revision cannot bind to an older checkpoint");
    for (const auto invalid : {paged::PageRef{0, 6}, paged::PageRef{87, 6}, kAnchor.root}) {
        table = kDescriptor;
        table.row_directory = invalid;
        rejects(paged::RowDirectoryCursor::open(epoch, table, pages.reader()), ErrorCode::invalid_argument,
                "null mismatch, reserve credit and root-set address cannot name a directory");
    }
    require(pages.visited.empty(), "invalid bindings perform no reads");
}

/// Check cross-page fences and reject wrong-role, stale or aliased references.
void invalid_edges() {
    auto registry = take(paged::EpochRegistry::create(kAnchor.identity, 1));
    const auto epoch = register_epoch(*registry);
    constexpr paged::PageRef first{31, 5};
    constexpr paged::PageRef last{37, 5};
    const auto reject = [&](Pages& pages, std::size_t reads) {
        auto cursor = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader()));
        rejects(cursor.next(), ErrorCode::corruption, "invalid directory edge returns no locator");
        rejects(cursor.next(), ErrorCode::closed, "checked corruption closes the cursor");
        require(pages.visited.size() == reads, "corruption stops at the checked boundary");
    };

    Pages lower;
    lower.branch(kDirectory, 1, {{1, first}, {6, last}});
    lower.leaf(first, {record(2)});
    reject(lower, 2);

    Pages upper;
    upper.branch(kDirectory, 2, {{1, first}, {6, last}});
    constexpr paged::PageRef inner{43, 5};
    constexpr paged::PageRef split{47, 5};
    upper.branch(first, 1, {{1, inner}, {4, split}});
    upper.leaf(inner, {tombstone(1)});
    upper.leaf(split, {record(4), record(6)});
    reject(upper, 4);

    Pages wrong_height;
    wrong_height.branch(kDirectory, 2, {{1, first}, {6, last}});
    wrong_height.leaf(first, {record(1)});
    reject(wrong_height, 2);

    Pages stale;
    stale.branch(kDirectory, 1, {{1, first}, {6, last}});
    stale.leaf({first.id, 4}, {record(1)});
    reject(stale, 2);

    Pages wrong_role;
    wrong_role.branch(kDirectory, 1, {{1, first}, {6, last}});
    wrong_role.images.emplace(first.id,
                              take(paged::encode_page(paged::PageKind::row, first, kAnchor.identity, {})));
    reject(wrong_role, 2);

    Pages aliased;
    constexpr paged::PageRef branch{52, 7};
    aliased.branch(kDirectory, 2, {{1, branch}, {6, last}});
    aliased.branch(branch, 1, {{1, kDirectory}, {3, last}});
    reject(aliased, 2);
}

/// Check row and child extent validation and preserve the original error of a later read.
void rejected_successor_and_locator() {
    auto registry = take(paged::EpochRegistry::create(kAnchor.identity, 1));
    const auto epoch = register_epoch(*registry);
    constexpr paged::PageRef first{31, 5};
    constexpr paged::PageRef last{37, 5};
    Pages pages;
    pages.branch(kDirectory, 1, {{1, first}, {7, last}});
    pages.leaf(first, {record(1)});
    pages.fail = last;
    auto cursor = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader()));
    require(take(cursor.next()) == record(1) && pages.visited.size() == 2,
            "stopping after a live row never opens its successor");
    const auto cut = cursor.next();
    rejects(cut, ErrorCode::io, "native read failure propagates through the cursor");
    require(cut.error().message == "cut directory read" && cut.error().offset == 17,
            "the first failure retains the original diagnostic");
    rejects(cursor.next(), ErrorCode::closed, "a rejected cursor cannot retry a partial traversal");
    require(pages.visited.size() == 3, "terminal error causes no retry read");
    pages.visited.clear();
    auto visitor = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, pages.reader()));
    const auto visitor_cut = visitor.visit_all([&](const paged::RowDirectoryEntry& entry) -> Result<void> {
        require(entry == record(1), "visitor reaches the checked prefix before the competing later read");
        return std::unexpected(Error{ErrorCode::limit, "visitor rejected prefix", 23});
    });
    require(!visitor_cut && visitor_cut.error().code == ErrorCode::limit &&
                visitor_cut.error().message == "visitor rejected prefix" &&
                visitor_cut.error().offset == 23 && pages.visited.size() == 2,
            "visitor rejection precedes the competing successor I/O error");
    rejects(visitor.next(), ErrorCode::closed, "the rejected visitor leaves no active cursor");

    Pages outside;
    outside.branch(kDirectory, 1, {{1, first}, {7, {kAnchor.high_water + 1, 5}}});
    outside.leaf(first, {record(1)});
    auto foreign = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, outside.reader()));
    require(take(foreign.next()) == record(1), "a checked earlier locator survives a bad successor");
    rejects(foreign.next(), ErrorCode::corruption, "successor address outside checkpoint is invalid");
    require(outside.visited.size() == 2, "out-of-extent successor is rejected before its read");

    for (const auto bad :
         {record(kDescriptor.row_id_high_water + 1), paged::RowDirectoryEntry{1, 7, paged::RowTombstone{}},
          record(1, kAnchor.high_water + 1)}) {
        Pages invalid;
        invalid.leaf(kDirectory, {bad});
        auto bounded = take(paged::RowDirectoryCursor::open(epoch, kDescriptor, invalid.reader()));
        rejects(bounded.next(), ErrorCode::corruption,
                "row ID, revision and record reference remain checked");
        require(invalid.visited.size() == 1, "invalid locator emits no record or segment read");
    }
}

} // namespace

int main() try {
    fragmented_tree();
    exact_seek();
    wide_leaf_budget();
    ordered_leaf_rejections();
    replaced_leaf_path();
    admission();
    invalid_edges();
    rejected_successor_and_locator();
    return EXIT_SUCCESS;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
