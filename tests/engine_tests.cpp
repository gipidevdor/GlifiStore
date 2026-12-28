// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "core/state.hpp"
#include "execution/ordered_sort_work.hpp"
#include "execution/paged_ordinal_range.hpp"
#include "execution/paged_row_offsets.hpp"
#include "execution/paged_sql_cells.hpp"
#include "execution/resident_operator_rows.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"
#include "scratch_directory.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <future>
#include <initializer_list>
#include <iostream>
#include <latch>
#include <limits>
#include <locale.h>
#include <map>
#include <memory>
#include <new>
#include <numeric>
#include <optional>
#include <source_location>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace {

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T>
T take(glifistore::Result<T> result, std::source_location location = std::source_location::current()) {
    if (!result) {
        throw std::runtime_error(result.error().message + " at test line " + std::to_string(location.line()));
    }
    return std::move(*result);
}

/// Converts an unexpected failure into a test diagnostic.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

/// Checks allocation rejection at public boundaries and across private append preparation.
void checked_allocation_failures() {
    using namespace glifistore;
    const std::filesystem::path memory_path{":memory:"};
    const auto rejected_open = [&] {
        const test::AllocationFailure exhausted;
        return Database::open(memory_path);
    }();
    require(!rejected_open && rejected_open.error().code == ErrorCode::limit, "open allocation failure");

    auto database = take(Database::open(memory_path, {.max_workers = 1}));
    take(database.execute("CREATE TABLE allocation_items (id BIGINT PRIMARY KEY, label TEXT)"));
    const auto rejected_begin = [&] {
        const test::AllocationFailure exhausted;
        return database.begin_transaction();
    }();
    require(!rejected_begin && rejected_begin.error().code == ErrorCode::limit, "begin allocation failure");

    constexpr std::string_view select = "SELECT id FROM allocation_items";
    const auto rejected_query = [&] {
        const test::AllocationFailure exhausted;
        return database.query(select);
    }();
    require(!rejected_query && rejected_query.error().code == ErrorCode::limit, "query allocation failure");

    constexpr std::string_view append =
        "INSERT INTO allocation_items VALUES (2, 'retained row text exceeds a short string')";
    // Keep SQL setup outside the fault, and sweep cuts through parse and append allocations.
    std::size_t rejections = 0;
    bool admitted = false;
    for (std::size_t cut = 0; cut != 128; ++cut) {
        auto transaction = take(database.begin_transaction());
        take(transaction.execute("INSERT INTO allocation_items VALUES (1, 'earlier')"));
        auto result = [&] {
            const test::AllocationFailure exhausted{cut};
            return transaction.execute(append);
        }();
        if (result) {
            require(result->affected_rows == 1, "successful append count after allocation cuts");
            admitted = true;
            break;
        }
        require(result.error().code == ErrorCode::limit, "private append allocation failure");
        const auto visible = take(transaction.query(select));
        require(visible.rows.size() == 1 && take(visible.rows[0].get<std::int64_t>(0)).get() == 1,
                "failed append retains exactly the earlier private row");
        require(take(database.query(select)).rows.empty(), "failed append leaves published state untouched");
        ++rejections;
    }
    require(rejections > 1 && admitted, "allocation sweep crosses a successful append boundary");

    auto transaction = take(database.begin_transaction());
    take(transaction.execute("INSERT INTO allocation_items VALUES (1, 'earlier')"));
    const auto rejected_append = [&] {
        const test::AllocationFailure exhausted;
        return transaction.execute(append);
    }();
    require(!rejected_append && rejected_append.error().code == ErrorCode::limit, "allocation retry setup");
    take(transaction.execute(append));
    const auto rejected_publication = [&] {
        const test::AllocationFailure exhausted;
        return transaction.commit();
    }();
    require(!rejected_publication && rejected_publication.error().code == ErrorCode::limit &&
                take(database.query(select)).rows.empty(),
            "allocation failure before publication preserves the committed snapshot");
    success(transaction.commit());
    const auto published = take(database.query(select));
    require(published.rows.size() == 2 && take(published.rows[0].get<std::int64_t>(0)).get() == 1 &&
                take(published.rows[1].get<std::int64_t>(0)).get() == 2,
            "successful retry publishes both private rows exactly once");

    take(database.execute("CREATE TABLE other_items (id BIGINT)"));
    auto later = take(database.begin_transaction());
    take(later.execute("UPDATE allocation_items SET label = 'rebased' WHERE id = 2"));
    take(database.execute("INSERT INTO other_items VALUES (7)"));
    const auto rejected_merge = [&] {
        const test::AllocationFailure exhausted;
        return later.commit();
    }();
    require(!rejected_merge && rejected_merge.error().code == ErrorCode::limit, "merge allocation failure");
    constexpr std::string_view label = "SELECT label FROM allocation_items WHERE id = 2";
    require(take(take(later.query(label)).rows[0].get<std::string>(0)).get() == "rebased",
            "failed disjoint merge retains the private edit");
    require(take(take(database.query(label)).rows[0].get<std::string>(0)).get() ==
                "retained row text exceeds a short string",
            "failed disjoint merge preserves the published value");
    success(later.commit());
    require(take(take(database.query(label)).rows[0].get<std::string>(0)).get() == "rebased" &&
                take(take(database.query("SELECT id FROM other_items")).rows[0].get<std::int64_t>(0)).get() ==
                    7,
            "retry publishes the edit and preserves the disjoint writer");

    auto stale = take(database.begin_transaction());
    take(stale.execute("UPDATE allocation_items SET label = 'stale' WHERE id = 2"));
    take(database.execute("UPDATE allocation_items SET label = 'published' WHERE id = 2"));
    const auto rejected_conflict = [&] {
        const test::AllocationFailure exhausted;
        return stale.commit();
    }();
    require(!rejected_conflict && rejected_conflict.error().code == ErrorCode::conflict &&
                rejected_conflict.error().message.empty(),
            "terminal conflict survives an exhausted diagnostic allocation");
    const auto closed = stale.commit();
    require(!closed && closed.error().code == ErrorCode::closed, "a conflict closes the stale writer");
    const auto visible = take(database.query(label));
    require(visible.rows.size() == 1 && take(visible.rows[0].get<std::string>(0)).get() == "published",
            "a conflict retains the published value");
}

/// A failed append cannot turn one of the transaction's read dependencies into a write.
void failed_append_does_not_register_write() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:", {.max_workers = 1}));
    take(database.execute("CREATE TABLE prior_write (id BIGINT PRIMARY KEY, value BIGINT)"));
    take(database.execute("CREATE TABLE attempted_write (id BIGINT PRIMARY KEY, label TEXT)"));
    take(database.execute("CREATE TABLE peer_write (id BIGINT PRIMARY KEY, value BIGINT)"));
    take(database.execute("INSERT INTO prior_write VALUES (1, 0)"));
    take(database.execute("INSERT INTO peer_write VALUES (1, 0)"));

    constexpr std::string_view append = "INSERT INTO attempted_write VALUES (?, ?)";
    constexpr std::string_view read = "SELECT id FROM attempted_write";
    const std::array<Value, 2> values{std::int64_t{1}, std::string{"a label beyond inline storage"}};
    for (std::size_t cut = 0; cut != 128; ++cut) {
        auto first = take(database.begin_transaction());
        take(first.execute("UPDATE prior_write SET value = value + 1 WHERE id = 1"));
        require(take(first.query(read)).rows.empty(), "the append target is observed before the fault");
        auto peer = take(database.begin_transaction());
        require(take(peer.query(read)).rows.empty(), "the peer depends on the unchanged target");
        take(peer.execute("UPDATE peer_write SET value = value + 1 WHERE id = 1"));

        // Warm the exact syntax without publishing it, then sweep the private append allocations.
        for (std::size_t repeat = 0; repeat != 2; ++repeat) {
            auto warm = take(database.begin_transaction());
            take(warm.execute(append, values));
            warm.rollback();
        }
        const auto attempt = [&] {
            const test::AllocationFailure exhausted{cut};
            return first.execute(append, values);
        }();
        if (attempt) {
            require(cut > 1 && attempt->affected_rows == 1, "the sweep reaches a successful append");
            success(first.commit());
            const auto conflict = peer.commit();
            require(!conflict && conflict.error().code == ErrorCode::conflict,
                    "a real append conflicts with the peer that observed its target");
            return;
        }
        require(attempt.error().code == ErrorCode::limit && take(first.query(read)).rows.empty(),
                "allocation rejection preserves the private target rows");
        success(first.commit());
        require(peer.commit().has_value(), "a rejected append leaves its target revision unchanged");
    }
    require(false, "allocation sweep never reached the admitted append");
}

/// Preserves admitted public error codes when diagnostic allocation is exhausted.
void checked_admission_under_exhaustion() {
    using namespace glifistore;
    const auto under_exhaustion = [](auto&& run) {
        const test::AllocationFailure exhausted;
        return run();
    };
    const auto rejected_as = [](const auto& result, ErrorCode code) {
        return !result && result.error().code == code;
    };
    const std::filesystem::path memory_path{":memory:"};
    const std::filesystem::path empty_path;
    const auto invalid = Database::open(empty_path, {.max_workers = 17});
    require(!invalid && invalid.error().message == "database path is empty",
            "open validates the path before competing options");
    require(
        rejected_as(under_exhaustion([&] { return Database::open(empty_path, {.max_workers = 17}); }),
                    ErrorCode::invalid_argument) &&
            rejected_as(under_exhaustion([&] { return Database::open(memory_path, {.max_workers = 17}); }),
                        ErrorCode::invalid_argument),
        "invalid path and options survive diagnostic exhaustion");

    auto database = take(Database::open(memory_path, {.max_workers = 1}));
    take(database.execute("CREATE TABLE admission_items (id BIGINT PRIMARY KEY)"));
    constexpr std::string_view update = "DELETE FROM admission_items WHERE id = 0";
    take(database.execute(update));
    take(database.execute(update));
    require(
        rejected_as(under_exhaustion([&] { return database.query(update); }), ErrorCode::invalid_argument),
        "read-only rejection of cached syntax survives diagnostic exhaustion");

    auto transaction = take(database.begin_transaction());
    transaction.rollback();
    constexpr std::string_view read = "SELECT id FROM admission_items";
    require(rejected_as(under_exhaustion([&] { return transaction.execute(update); }), ErrorCode::closed) &&
                rejected_as(under_exhaustion([&] { return transaction.query(read); }), ErrorCode::closed) &&
                rejected_as(under_exhaustion([&] { return transaction.commit(); }), ErrorCode::closed),
            "inactive transaction operations keep the closed result");

    const auto owner = std::move(database);
    // C.64: a moved-from Database explicitly rejects operations with closed.
    // NOLINTBEGIN(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    require(rejected_as(under_exhaustion([&] { return database.begin_transaction(); }), ErrorCode::closed) &&
                rejected_as(under_exhaustion([&] { return database.query(read); }), ErrorCode::closed) &&
                rejected_as(under_exhaustion([&] { return database.checkpoint_if_needed(0); }),
                            ErrorCode::closed),
            "moved-from database keeps the closed result");
    // NOLINTEND(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    require(take(owner.query(read)).rows.empty(), "rejected operations preserve the live owner's catalog");
}

/// Checks that a single boxed TEXT lvalue can be used without copying its payload up front.
void borrowed_value_parameter() {
    using namespace glifistore;

    struct ObservedText {
        std::size_t& conversions;

        // C.46: the fixture models input admitted by the parameter's convertible_to constraint.
        // NOLINTNEXTLINE(google-explicit-constructor)
        operator std::string_view() const {
            ++conversions;
            return "seen";
        }
    };

    constexpr std::size_t maximum_text_bytes = 1024 * 1024;
    auto database = take(Database::open(":memory:", {.max_workers = 1}));
    take(database.execute("CREATE TABLE bound_items (label TEXT)"));
    take(database.execute("INSERT INTO bound_items VALUES ('short')"));
    const Value admitted{std::string(maximum_text_bytes, 'a')};
    Value oversized{std::string(maximum_text_bytes + 1, 'b')};
    constexpr std::string_view erase = "DELETE FROM bound_items WHERE label = ?";
    constexpr std::string_view erase_pair = "DELETE FROM bound_items WHERE label = ? AND ? = 0";
    constexpr std::string_view syntax = "SELECT FROM bound_items WHERE label = ?";

    const auto check = [&](auto& owner) {
        const auto execute = [&](std::string_view sql, auto& cell) {
            const test::AllocationFailure ceiling(test::AllocationLimits{.maximum_bytes = 64 * 1024});
            return owner.execute(sql, cell);
        };
        require(take(execute(erase, admitted)).affected_rows == 0, "admitted boxed TEXT requires no copy");
        const auto invalid = execute(syntax, oversized);
        require(!invalid && invalid.error().code == ErrorCode::syntax,
                "an oversized cell does not mask an earlier syntax error");
        const auto rejected = execute(erase, oversized);
        require(!rejected && rejected.error().code == ErrorCode::limit &&
                    rejected.error().message == "text exceeds 1 MiB limit",
                "execution validates the borrowed cell at the ordinary TEXT limit");

        require(take(owner.execute(erase_pair, admitted, 0)).affected_rows == 0,
                "the owning adapter admits exact-limit boxed TEXT");
        std::size_t conversions = 0;
        const auto rejected_copy = owner.execute(syntax, oversized, ObservedText{conversions});
        require(!rejected_copy && rejected_copy.error().code == ErrorCode::limit &&
                    rejected_copy.error().message == "text parameter exceeds 1 MiB" && conversions == 0,
                "copy extent is checked before the next conversion and SQL parsing");
        const auto earlier = owner.execute(erase_pair, std::numeric_limits<std::uint64_t>::max(), oversized);
        require(!earlier && earlier.error().code == ErrorCode::invalid_argument &&
                    earlier.error().message == "unsigned parameter exceeds BIGINT range",
                "an earlier binding diagnostic precedes the copy extent check");

        Value movable{std::get<std::string>(oversized)};
        const auto rejected_move = owner.execute(syntax, std::move(movable), 0);
        require(!rejected_move && rejected_move.error().code == ErrorCode::syntax,
                "moving a boxed value retains ordinary SQL validation order");
    };
    check(database);
    auto transaction = take(database.begin_transaction());
    check(transaction);
    success(transaction.commit());
    const auto published = take(database.query("SELECT label FROM bound_items"));
    require(published.rows.size() == 1 && take(published.rows[0].get<std::string>(0)).get() == "short" &&
                std::get<std::string>(admitted).size() == maximum_text_bytes &&
                std::get<std::string>(oversized).size() == maximum_text_bytes + 1,
            "borrowed parameters and published data retain their values");
}

using Scratch = glifistore::test::ScratchDirectory;

/// Checks grouped and empty aggregates, snapshot visibility, rollback and atomic rejection.
void relational_and_transactions() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute(
        "CREATE TABLE fatture (id BIGINT PRIMARY KEY, cliente BIGINT, importo DOUBLE) STORAGE HYBRID"));
    take(database.execute("INSERT INTO fatture VALUES (?, ?, ?)", 1, 42, 1200.0));
    take(database.execute("INSERT INTO fatture VALUES (2, 42, 300.0), (3, 7, 50.0)"));
    auto selected =
        take(database.query("SELECT cliente, SUM(importo), COUNT(*) FROM fatture GROUP BY cliente"));
    require(selected.rows.size() == 2, "two customer groups");
    double total = 0;
    for (const auto& row : selected) {
        total += take(row.get<double>(1)).get();
    }
    require(total == 1550.0, "group sum");
    auto filtered = take(database.query("SELECT SUM(importo) FROM fatture WHERE importo > 1000"));
    require(take(filtered.rows[0].get<double>(0)).get() == 1200.0, "filter aggregate");
    auto old = take(database.begin_transaction());
    take(database.execute("INSERT INTO fatture VALUES (4, 9, 10.0)"));
    require(take(take(old.query("SELECT COUNT(*) FROM fatture")).rows[0].get<std::int64_t>(0)).get() == 3,
            "pinned old snapshot");
    success(database.consolidate());
    require(take(take(database.query("SELECT COUNT(*) FROM fatture")).rows[0].get<std::int64_t>(0)).get() ==
                4,
            "consolidation no duplicates");
    require(take(take(old.query("SELECT COUNT(*) FROM fatture")).rows[0].get<std::int64_t>(0)).get() == 3,
            "consolidation preserves reader");
    {
        auto rollback = take(database.begin_transaction());
        take(rollback.execute("DELETE FROM fatture"));
    }
    require(take(take(database.query("SELECT COUNT(*) FROM fatture")).rows[0].get<std::int64_t>(0)).get() ==
                4,
            "destructor rollback");
    auto first = take(database.begin_transaction());
    auto second = take(database.begin_transaction());
    take(first.execute("UPDATE fatture SET importo = importo + 1 WHERE id = 1"));
    take(second.execute("DELETE FROM fatture WHERE id = 2"));
    success(first.commit());
    auto conflict = second.commit();
    require(!conflict && conflict.error().code == ErrorCode::conflict, "stale writer rejected");
    require(!second.query("SELECT * FROM fatture"), "conflicted transaction inactive");
    require(!database.execute("INSERT INTO fatture VALUES (5, 1, 1.0), (1, 1, 1.0)"),
            "duplicate multirow statement rejected");
    require(take(take(database.query("SELECT COUNT(*) FROM fatture")).rows[0].get<std::int64_t>(0)).get() ==
                4,
            "failed statement atomic");
    require(!database.query("DELETE FROM fatture"), "query rejects mutation");
    require(!database.execute("CREATE TABLE auto_table (id BIGINT) STORAGE AUTO"),
            "AUTO explicit unsupported");
    require(!database.query("SELECT missing FROM fatture WHERE FALSE"),
            "binding rejects hidden invalid column");
    take(database.execute("CREATE TABLE empty_table (id BIGINT)"));
    require(!database.query("SELECT missing FROM empty_table"), "binding on empty relation");
    auto empty_sum = take(database.query("SELECT SUM(id), COUNT(*) FROM empty_table"));
    require(std::holds_alternative<std::monostate>(empty_sum.rows[0].values[0]) &&
                take(empty_sum.rows[0].get<std::int64_t>(1)).get() == 0,
            "empty aggregate NULL and zero");
    take(database.execute("INSERT INTO empty_table VALUES (NULL), (1)"));
    require(take(take(database.query("SELECT COUNT(id) FROM empty_table WHERE id IS NOT NULL"))
                     .rows[0]
                     .get<std::int64_t>(0))
                    .get() == 1,
            "NULL predicate");
    take(database.execute("CREATE TABLE overflow (n BIGINT)"));
    take(database.execute("INSERT INTO overflow VALUES (9223372036854775807), (1)"));
    require(!database.query("SELECT SUM(n) FROM overflow"), "SUM overflow fails explicitly");
}

/// Consolidates and reopens stored rows, then checks the update and exclusive-handle lifetime.
void persistence(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "database.gsdb";
    {
        auto database = take(Database::open(path));
        take(database.execute(
            "CREATE TABLE clienti (id BIGINT PRIMARY KEY, nome VARCHAR(100)) STORAGE COLUMN"));
        take(database.execute("INSERT INTO clienti VALUES (?, ?)", 42, "Mario"));
        success(database.consolidate());
        require(!Database::open(path), "exclusive persistent handle");
    }
    {
        auto database = take(Database::open(path));
        auto result = take(database.query("SELECT nome FROM clienti WHERE id = 42"));
        require(result.rows.size() == 1 && take(result.rows[0].get<std::string>(0)).get() == "Mario",
                "reopen consolidated data");
        take(database.execute("UPDATE clienti SET nome = 'Luigi' WHERE id = 42"));
    }
    auto database = take(Database::open(path));
    require(take(take(database.query("SELECT nome FROM clienti")).rows[0].get<std::string>(0)).get() ==
                "Luigi",
            "reopen update");
    const auto released_path = scratch.path() / "released.gsdb";
    std::optional<Transaction> completed;
    {
        auto temporary = take(Database::open(released_path));
        completed.emplace(take(temporary.begin_transaction()));
        success(completed->commit());
    }
    auto reopened = take(Database::open(released_path));
    require(!completed->query("SELECT * FROM absent"),
            "committed handle is inactive and releases file owner");
}

/// Verify context transfer, retained state after a retryable failure and file release after completion.
void transaction_context_lifetime(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "transaction-context.gsdb";
    constexpr auto query = "SELECT payload FROM context_rows WHERE id = 1";
    const auto payload = [&](auto& owner) {
        const auto result = take(owner.query(query));
        require(result.rows.size() == 1, "the context retains exactly one fixture row");
        return std::get<std::string>(result.rows.front().values.front());
    };
    const auto closed = [](const auto& result) {
        return !result && result.error().code == ErrorCode::closed;
    };
    std::optional<Transaction> finished_read;
    std::optional<Transaction> finished_write;
    std::optional<Transaction> rolled_back;
    {
        auto db = take(Database::open(path));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE context_rows (id BIGINT PRIMARY KEY, payload TEXT)"));
        take(seed.execute("INSERT INTO context_rows VALUES (1, 'original')"));
        success(seed.commit());

        finished_read.emplace(take(db.begin_transaction()));
        rolled_back.emplace(take(db.begin_transaction()));
        take(rolled_back->execute("UPDATE context_rows SET payload = 'rolled back' WHERE id = 1"));
        rolled_back->rollback();
        rolled_back->rollback();

        auto source = take(db.begin_transaction());
        take(source.execute("UPDATE context_rows SET payload = 'published' WHERE id = 1"));
        auto moved = take(db.begin_transaction());
        take(moved.execute("UPDATE context_rows SET payload = 'discarded' WHERE id = 1"));
        moved = std::move(source);
        // C.64: a transferred transaction is inactive and rejects further operations with closed.
        // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        require(closed(source.query(query)) && closed(source.commit()) && payload(moved) == "published" &&
                    payload(db) == "original",
                "move assignment transfers the private writer and drops the displaced context");

        const auto rejected = [&] {
            const test::AllocationFailure exhausted;
            return moved.commit();
        }();
        require(!rejected && rejected.error().code == ErrorCode::limit && payload(moved) == "published" &&
                    payload(db) == "original",
                "retryable preparation failure keeps the writer's exact context");
        success(moved.commit());
        require(payload(*finished_read) == "original" && payload(db) == "published",
                "publication retains an older active reader until its own completion");
        success(finished_read->commit());

        finished_write.emplace(take(db.begin_transaction()));
        take(finished_write->execute("UPDATE context_rows SET payload = 'also discarded' WHERE id = 1"));
        *finished_write = std::move(moved);
        require(closed(finished_write->commit()) && payload(db) == "published",
                "moving a completed handle replaces an active destination with an inactive handle");
    }

    auto reopened = take(Database::open(path));
    require(payload(reopened) == "published" && closed(finished_read->query(query)) &&
                closed(finished_write->execute("invalid SQL")) && closed(rolled_back->commit()),
            "retained inactive handles release file authority and continue to reject work after reopen");
}

/// Checks native SUM reports prefix overflow before a compensating value.
void native_bigint_delta(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "native-bigint-delta.gsdb";
    const auto expect = [](const QueryResult& result,
                           std::initializer_list<std::initializer_list<std::int64_t>> expected,
                           std::string_view message) {
        require(result.rows.size() == expected.size(), message);
        std::size_t row_index = 0;
        for (const auto& values : expected) {
            const auto& row = result.rows[row_index++];
            require(row.values.size() == values.size(), message);
            std::size_t column = 0;
            for (const auto value : values) {
                require(take(row.get<std::int64_t>(column++)).get() == value, message);
            }
        }
    };
    constexpr std::string_view ordered = "SELECT a, b FROM native_rows ORDER BY a, b DESC";
    constexpr std::string_view grouped =
        "SELECT a, b, COUNT(*) FROM native_rows WHERE a < b GROUP BY a, b ORDER BY a, b DESC";
    {
        auto database = take(Database::open(path));
        take(database.execute(
            "CREATE TABLE native_rows (a BIGINT NOT NULL, b BIGINT NOT NULL) STORAGE HYBRID"));
        take(database.execute("INSERT INTO native_rows VALUES (1, 9), (1, 4), (2, 3), (8, 1)"));
        auto pinned = take(database.begin_transaction());
        require(take(database.execute("UPDATE native_rows SET a = b, b = a WHERE a < b AND b > 4"))
                        .affected_rows == 1,
                "a comparison evaluates both BIGINT operands and selects one update");
        expect(take(database.query(ordered)), {{1, 4}, {2, 3}, {8, 1}, {9, 1}},
               "simultaneous assignment uses the old values of both columns");
        require(take(database.execute("DELETE FROM native_rows WHERE a > b")).affected_rows == 2,
                "delete compares both BIGINT operands");
        take(database.execute("INSERT INTO native_rows VALUES (1, 4), (3, 2)"));
        success(database.consolidate());
        take(database.execute("INSERT INTO native_rows VALUES (1, 4), (1, 5), (2, 3), (4, 7)"));
        expect(take(database.query(grouped)), {{1, 5, 1}, {1, 4, 3}, {2, 3, 2}, {4, 7, 1}},
               "two-column groups merge base and delta rows in the selected order");
        expect(take(pinned.query(ordered)), {{1, 9}, {1, 4}, {2, 3}, {8, 1}},
               "pinned readers see the original native rows after mutation and consolidation");
    }
    auto reopened = take(Database::open(path));
    expect(take(reopened.query(grouped)), {{1, 5, 1}, {1, 4, 3}, {2, 3, 2}, {4, 7, 1}},
           "reopened base and delta preserve exact grouped values and order");
    require(take(reopened.execute("UPDATE native_rows SET a = b, b = a WHERE a = 4")).affected_rows == 1,
            "updating the reopened mixed representation succeeds");
    expect(take(reopened.query("SELECT a, b FROM native_rows WHERE a > b ORDER BY a, b")), {{3, 2}, {7, 4}},
           "an update of mixed storage preserves exact integer values");
    require(take(reopened.execute("DELETE FROM native_rows")).affected_rows == 8,
            "deleting all rows leaves an empty delta");
    constexpr std::string_view sum = "SELECT SUM(a) FROM native_rows";
    const auto empty = take(reopened.query(sum));
    require(empty.rows.size() == 1 && empty.rows.front().values == std::vector<Value>{std::monostate{}},
            "SUM of an empty native delta is NULL");
    take(reopened.execute("INSERT INTO native_rows VALUES (9223372036854775807, -1)"));
    expect(take(reopened.query(ordered)), {{std::numeric_limits<std::int64_t>::max(), -1}},
           "the emptied delta accepts new native rows");
    take(reopened.execute("INSERT INTO native_rows VALUES (1, 0), (-1, 0)"));
    const auto overflowing = reopened.query(sum);
    require(!overflowing && overflowing.error().code == ErrorCode::invalid_argument &&
                overflowing.error().message == "BIGINT overflow",
            "native SUM reports prefix overflow before a compensating value");
}

/// Checks that native batch preserves schema order across a block boundary.
void staged_native_bigint_batch(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "native-bigint-batch.gsdb";
    constexpr std::string_view tail = "SELECT a, b FROM batch WHERE a >= 62 ORDER BY a";
    const auto verify_tail = [&](auto& owner) {
        const auto result = take(owner.query(tail));
        require(result.rows.size() == 6, "only successful integer appends installed rows");
        for (std::size_t index = 0; index < result.rows.size(); ++index) {
            const auto key = static_cast<std::int64_t>(index) + 62;
            require(result.rows[index].values == std::vector<Value>{key, -key},
                    "native batch preserves schema order across a block boundary");
        }
    };
    {
        auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE batch (a BIGINT NOT NULL, b BIGINT NOT NULL) STORAGE ROW"));
        std::string seed = "INSERT INTO batch VALUES (0, 0)";
        for (int index = 1; index < 62; ++index) {
            seed += ",(" + std::to_string(index) + "," + std::to_string(-index) + ")";
        }
        take(database.execute(seed));
        auto pinned = take(database.begin_transaction());
        auto writer = take(database.begin_transaction());
        take(writer.execute("INSERT INTO batch VALUES (62, -62)"));
        require(
            take(writer.execute("INSERT INTO batch VALUES (?, ?), (?, ?), (?, ?)", 63, -63, 64, -64, 65, -65))
                    .affected_rows == 3,
            "fully positional BIGINT parameters extend the working delta");
        const auto bad_value = writer.execute("INSERT INTO batch VALUES (?, ?), (?, ?)", 999, 1, 999, "bad");
        const auto extra = writer.execute("INSERT INTO batch VALUES (?, ?)", 999, 1, 0);
        const auto missing = writer.execute("INSERT INTO batch VALUES (?, ?)", 999);
        require(!bad_value && bad_value.error().code == ErrorCode::constraint && !extra &&
                    extra.error().message == "SQL parameter count mismatch" && !missing &&
                    missing.error().message == "missing SQL parameter",
                "integer batch fallback preserves diagnostics and late rejection");
        take(writer.execute("INSERT INTO batch (b, a) VALUES (?, ?)", -66, 66));
        take(writer.execute("INSERT INTO batch VALUES (? + 1, ?)", 66, -67));
        verify_tail(writer);
        success(writer.commit());
        require(take(pinned.query(tail)).rows.empty(), "retained snapshot excludes appended integer cells");
    }
    auto reopened = take(Database::open(path));
    verify_tail(reopened);
}

/// Checks dense and ordinal-list SUM report signed prefix overflow before compensation.
void dense_native_bigint_sum() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(database.execute("CREATE TABLE dense_one (a BIGINT NOT NULL) STORAGE ROW"));
    take(database.execute("CREATE TABLE dense_two (a BIGINT NOT NULL, b BIGINT NOT NULL) STORAGE ROW"));
    std::string insert_one = "INSERT INTO dense_one VALUES ";
    std::string insert_two = "INSERT INTO dense_two VALUES ";
    // Two full 64-row windows and a three-row tail with different expected sums in the two columns.
    for (std::int64_t row = 0; row < 131; ++row) {
        if (row != 0) {
            insert_one += ", ";
            insert_two += ", ";
        }
        const auto a = std::to_string(row % 7 - 3);
        const auto b = std::to_string(2 * (row % 5) - 4);
        insert_one += "(" + a + ")";
        insert_two += "(" + a + ", " + b + ")";
    }
    take(database.execute(insert_one));
    take(database.execute(insert_two));
    const auto expect = [&](const std::string& sql, const std::vector<Value>& expected) {
        for (const auto suffix : {"", " WHERE TRUE"}) {
            const auto result = take(database.query(sql + suffix));
            require(result.rows.size() == 1 && result.rows.front().values == expected,
                    "dense and ordinal-list BIGINT sums match the exact expected values");
        }
    };
    expect("SELECT SUM(a) FROM dense_one", {std::int64_t{-5}});
    expect("SELECT SUM(a), SUM(b) FROM dense_two", {std::int64_t{-5}, std::int64_t{-4}});

    constexpr auto upper = std::numeric_limits<std::int64_t>::max();
    constexpr auto lower = std::numeric_limits<std::int64_t>::min();
    const std::array<Value, 6> boundaries{upper, lower + 4, std::int64_t{5}, std::int64_t{1}, -upper, upper};
    take(database.execute("INSERT INTO dense_two VALUES (?, ?), (?, ?), (?, ?)",
                          std::span<const Value>{boundaries}));
    expect("SELECT SUM(a), SUM(b) FROM dense_two", {std::int64_t{0}, std::int64_t{0}});
    take(database.execute("UPDATE dense_two SET a = 6, b = -1 WHERE a = 5 AND b = 1"));
    for (const auto sql : {"SELECT SUM(a) FROM dense_two", "SELECT SUM(b) FROM dense_two"}) {
        for (const auto suffix : {"", " WHERE TRUE"}) {
            const auto result = database.query(std::string(sql) + suffix);
            require(!result && result.error().code == ErrorCode::invalid_argument &&
                        result.error().message == "BIGINT overflow",
                    "dense and ordinal-list SUM report signed prefix overflow before compensation");
        }
    }

    take(database.execute("CREATE TABLE dense_budget (n BIGINT NOT NULL, edge BIGINT NOT NULL) STORAGE ROW"));
    std::string budget_rows = "INSERT INTO dense_budget VALUES (0, 9223372036854775807), (0, 1), (0, -1)";
    for (std::size_t row = 3; row < 1252; ++row) {
        budget_rows += ", (0, 0)";
    }
    take(database.execute(budget_rows));
    std::string preceding = "SELECT SUM(n)";
    for (std::size_t projection = 1; projection < 3992; ++projection) {
        preceding += ", SUM(n)";
    }
    // The 3992 preceding sums cost 2505 units each, leaving 39 after the final call's own charge.
    for (const auto final_sum : {", SUM(n)", ", SUM(n + 0)"}) {
        const auto limit = database.query(preceding + final_sum + " FROM dense_budget");
        require(!limit && limit.error().code == ErrorCode::limit &&
                    limit.error().message == "statement exceeds 10 million execution steps",
                "budget fallback preserves the execution-step diagnostic");
    }
    const auto overflow = database.query(preceding + ", SUM(edge) FROM dense_budget");
    require(!overflow && overflow.error().code == ErrorCode::invalid_argument &&
                overflow.error().message == "BIGINT overflow",
            "budget fallback reports an admitted prefix overflow before exhausting work");
}

/// Verify that packed global filters retain the same ordered aggregate members as boxed storage.
void packed_filtered_global_aggregate() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(database.execute("CREATE TABLE packed_group (id BIGINT PRIMARY KEY, flag BIGINT NOT NULL, "
                          "amount BIGINT NOT NULL) STORAGE HYBRID"));
    take(database.execute("CREATE TABLE boxed_group (id BIGINT PRIMARY KEY, flag BIGINT NOT NULL, "
                          "amount BIGINT) STORAGE ROW"));
    const auto flag = [](std::int64_t row) { return row % 7 == 4 ? std::int64_t{1} : std::int64_t{-1}; };
    std::string tuples;
    for (std::int64_t row = 0; row < 132; ++row) {
        if (row != 0) {
            tuples += ", ";
        }
        tuples += "(" + std::to_string(row) + ", " + std::to_string(flag(row)) + ", " +
                  std::to_string(row - 65) + ")";
    }
    take(database.execute("INSERT INTO packed_group VALUES " + tuples));
    take(database.execute("INSERT INTO boxed_group VALUES " + tuples));
    auto pinned = take(database.begin_transaction());
    for (const auto table : {"packed_group", "boxed_group"}) {
        for (const auto id : {63, 64}) {
            take(database.execute(std::string("DELETE FROM ") + table + " WHERE id = ?", id));
        }
    }
    const auto verify = [&](std::string_view predicate, std::span<const Value> parameters,
                            const auto& matches) {
        const auto expected = [&](bool skip_deleted) {
            std::int64_t sum = 0;
            std::int64_t count = 0;
            for (std::int64_t row = 0; row < 132; ++row) {
                if ((!skip_deleted || (row != 63 && row != 64)) && matches(row)) {
                    sum += row - 65;
                    ++count;
                }
            }
            return std::vector<Value>{count == 0 ? Value{} : Value{sum}, count};
        };
        const auto query = [&](std::string_view table) {
            return "SELECT SUM(amount), COUNT(*) FROM " + std::string(table) + " WHERE " +
                   std::string(predicate);
        };
        const auto native = take(database.query(query("packed_group"), parameters));
        const auto boxed = take(database.query(query("boxed_group"), parameters));
        const auto before = take(pinned.query(query("packed_group"), parameters));
        require(native.rows.size() == 1 && native.rows.front().values == expected(true) &&
                    boxed.rows.size() == 1 && boxed.rows.front().values == native.rows.front().values &&
                    before.rows.size() == 1 && before.rows.front().values == expected(false),
                "packed, boxed and pinned global aggregates preserve exact filtered members");
        const auto direct = "SELECT SUM(amount) AS total FROM packed_group WHERE " + std::string(predicate);
        const auto folded = take(database.query(direct, parameters));
        const auto old_folded = take(pinned.query(direct, parameters));
        require(folded.columns == std::vector<std::string>{"total"} && folded.rows.size() == 1 &&
                    folded.rows.front().values == std::vector<Value>{native.rows.front().values.front()} &&
                    old_folded.rows.size() == 1 &&
                    old_folded.rows.front().values == std::vector<Value>{before.rows.front().values.front()},
                "the direct sum folds the same members across gaps and retained views");
    };
    verify("flag IS NOT NULL", {}, [](std::int64_t) { return true; });
    verify("flag IS NULL", {}, [](std::int64_t) { return false; });
    const std::array end{Value{std::int64_t{68}}};
    verify("? > id", end, [](std::int64_t row) { return row < 68; });
    verify("flag < 0", {}, [&](std::int64_t row) { return flag(row) < 0; });
    verify("flag <= 1", {}, [](std::int64_t) { return true; });
    verify("flag > -1", {}, [&](std::int64_t row) { return flag(row) > -1; });
    verify("flag = -1", {}, [&](std::int64_t row) { return flag(row) == -1; });
    verify("flag <> -1", {}, [&](std::int64_t row) { return flag(row) != -1; });
    const std::array absent{Value{}};
    verify("flag = ?", absent, [](std::int64_t) { return false; });
    const auto zero = take(database.query("SELECT SUM(flag) FROM packed_group WHERE id = 4 OR id = 5"));
    const auto fixed = take(database.query("SELECT SUM(flag) FROM packed_group WHERE flag >= 1"));
    require(zero.rows.front().values == std::vector<Value>{std::int64_t{0}} &&
                fixed.rows.front().values == std::vector<Value>{std::int64_t{19}},
            "filtered sums preserve zero and read the selected operand when it is also the filter column");
    success(database.consolidate());
    verify("flag IS NOT NULL", {}, [](std::int64_t) { return true; });
    verify("flag < 0", {}, [&](std::int64_t row) { return flag(row) < 0; });
    verify("flag <= 1", {}, [](std::int64_t) { return true; });
    verify("flag > 1", {}, [](std::int64_t) { return false; });

    take(database.execute("CREATE TABLE edge_group (id BIGINT PRIMARY KEY, n BIGINT NOT NULL)"));
    take(
        database.execute("INSERT INTO edge_group VALUES (0, 9223372036854775807), (1, -1), (2, 2), (3, -2)"));
    for (const auto predicate : {"id >= 0", "id <> 1"}) {
        const auto overflow = database.query(std::string("SELECT SUM(n) FROM edge_group WHERE ") + predicate);
        require(!overflow && overflow.error().message == "BIGINT overflow",
                "the packed global filter retains the first overflowing prefix");
    }
    const auto skipped = take(database.query("SELECT SUM(n) FROM edge_group WHERE id <> 1 OFFSET 1 ROW"));
    require(skipped.rows.empty(), "offset skips the filtered global projection and its overflow");
}

/// Compare parallel proofs, nullable mixed layouts and ordered overflow replay with one worker.
void parallel_bigint_sum() {
    using namespace glifistore;
    constexpr std::int64_t rows = 8'193;
    std::array<std::int64_t, 4> expected{};
    for (const std::size_t workers : {1U, 4U}) {
        auto database = take(Database::open(
            ":memory:",
            DatabaseOptions{.max_workers = workers, .parallel_thresholds = {.select_scan_min_rows = 1'024}}));
        auto writer = take(database.begin_transaction());
        take(writer.execute("CREATE TABLE packed_sum (id BIGINT PRIMARY KEY, n BIGINT NOT NULL, "
                            "edge BIGINT NOT NULL) STORAGE ROW"));
        take(writer.execute("CREATE TABLE mixed_sum (id BIGINT PRIMARY KEY, n BIGINT, absent BIGINT, "
                            "tie DOUBLE NOT NULL) STORAGE HYBRID"));
        const auto append = [&](const std::string& table, std::int64_t first, std::int64_t end, bool boxed) {
            for (auto begin = first; begin < end; begin += 128) {
                std::string sql = "INSERT INTO " + table + " VALUES ";
                std::vector<Value> values;
                for (auto row = begin; row < std::min(end, begin + 128); ++row) {
                    sql += row == begin ? "" : ", ";
                    sql += boxed ? "(?, ?, ?, ?)" : "(?, ?, ?)";
                    values.emplace_back(row);
                    const auto value = row % 31 - 13;
                    values.push_back(boxed && row % 5 == 0 ? Value{} : Value{value});
                    values.push_back(boxed ? Value{} : Value{std::int64_t{0}});
                    if (boxed) {
                        values.emplace_back(row == 0 ? -0.0 : 0.0);
                    }
                    if (workers == 1) {
                        if (boxed) {
                            expected[3] += row % 5 == 0 ? 0 : value;
                        } else {
                            expected[0] += value;
                            expected[1] += value > 0 ? value : 0;
                            expected[2] += row != 1 && row != 4'096 ? value : 0;
                        }
                    }
                }
                take(writer.execute(sql, std::span<const Value>{values}));
            }
        };
        append("packed_sum", 0, rows, false);
        append("mixed_sum", 0, rows / 2, true);
        success(writer.commit());
        success(database.consolidate());
        writer = take(database.begin_transaction());
        append("mixed_sum", rows / 2, rows, true);
        success(writer.commit());

        const auto verify = [&](std::string_view sql, std::vector<Value> values) {
            const auto result = take(database.query(sql));
            require(result.rows.size() == 1 && result.rows.front().values == values,
                    "parallel signed proof preserves exact SUM and NULL");
        };
        verify("SELECT SUM(n) FROM packed_sum", {expected[0]});
        verify("SELECT SUM(n) FROM packed_sum WHERE n > 0", {expected[1]});
        verify("SELECT SUM(n) FROM packed_sum WHERE id <> 1 AND id <> 4096", {expected[2]});
        verify("SELECT SUM(n), SUM(absent) FROM mixed_sum", {expected[3], Value{}});
        verify("SELECT MIN(n), MAX(n), MAX(absent) FROM mixed_sum",
               {std::int64_t{-13}, std::int64_t{17}, Value{}});
        const auto signs = take(database.query("SELECT MIN(tie), MAX(tie) FROM mixed_sum"));
        require(std::ranges::all_of(signs.rows.front().values,
                                    [](const Value& value) { return std::signbit(std::get<double>(value)); }),
                "extrema retain the first equal DOUBLE representation across ranges");
        verify("SELECT SUM(edge) FROM packed_sum WHERE id <> -1", {std::int64_t{0}});
        constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
        take(database.execute("UPDATE packed_sum SET edge = ? WHERE id = 1023", minimum));
        verify("SELECT SUM(edge) FROM packed_sum", {minimum});
        take(database.execute("UPDATE packed_sum SET edge = -1 WHERE id = 1024"));
        take(database.execute("UPDATE packed_sum SET edge = 1 WHERE id = 1025"));
        for (const auto sql :
             {"SELECT SUM(edge) FROM packed_sum", "SELECT SUM(edge) FROM packed_sum WHERE id >= 0"}) {
            const auto failed = database.query(sql);
            require(!failed && failed.error().code == ErrorCode::invalid_argument &&
                        failed.error().message == "BIGINT overflow",
                    "parallel proof replays the first signed overflow before compensation");
        }
    }
}

/// Checks that a cached SUM charges all logical work and a fallback keeps prefix overflow precedence.
void consolidated_bigint_sum(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "consolidated-bigint-sum.gsdb";
    const DatabaseOptions options{
        .max_workers = 4,
        .parallel_thresholds = {.consolidation_min_rows = 64, .consolidation_range_min_rows = 256}};
    constexpr std::string_view direct = "SELECT SUM(n), SUM(empty_value) FROM column_sums";
    const auto verify = [&](auto& reader, std::int64_t expected) {
        const auto result = take(reader.query(direct));
        require(result.rows.size() == 1 &&
                    result.rows.front().values == std::vector<Value>{expected, Value{}},
                "consolidated SUM preserves signed, nullable and all-NULL values");
        const auto grouped =
            take(reader.query("SELECT edge, SUM(edge), COUNT(*) FROM column_sums WHERE edge <> 0 "
                              "GROUP BY edge ORDER BY edge"));
        constexpr std::array keys{std::int64_t{-1}, std::int64_t{1},
                                  std::numeric_limits<std::int64_t>::max()};
        require(grouped.rows.size() == keys.size(), "filtered BIGINT grouping keeps each distinct key");
        for (std::size_t row = 0; row < keys.size(); ++row) {
            require(grouped.rows[row].values == std::vector<Value>{keys[row], keys[row], std::int64_t{1}},
                    "filtered BIGINT grouping, SUM and counts agree across layouts");
        }
        const auto overflowing = reader.query("SELECT SUM(edge) FROM column_sums WHERE edge <> 0");
        require(!overflowing && overflowing.error().message == "BIGINT overflow",
                "filtered BIGINT SUM rejects the earlier overflowing prefix before cancellation");
        const auto whole = reader.query("SELECT SUM(edge) FROM column_sums WHERE edge IS NOT NULL");
        require(!whole && whole.error().code == overflowing.error().code &&
                    whole.error().message == overflowing.error().message,
                "proving the complete selection still checks SUM in encounter order");
    };
    std::int64_t expected = 0;
    {
        auto database = take(Database::open(path, options));
        take(database.execute(
            "CREATE TABLE column_sums (n BIGINT, empty_value BIGINT, edge BIGINT NOT NULL)"));
        std::string insert = "INSERT INTO column_sums VALUES ";
        for (std::size_t row = 0; row < 1252; ++row) {
            if (row != 0) {
                insert += ", ";
            }
            const auto value = static_cast<std::int64_t>(row % 11) - 5;
            if (row % 3 == 0) {
                insert += "(NULL";
            } else {
                insert += "(" + std::to_string(value);
                expected += value;
            }
            constexpr std::array edge{"9223372036854775807", "1", "-1"};
            insert += ", NULL, ";
            insert += row < edge.size() ? edge[row] : "0";
            insert += ")";
        }
        take(database.execute(insert));
        verify(database, expected);
        success(database.consolidate());
        verify(database, expected);
        const auto expression =
            take(database.query("SELECT SUM(n + 0), SUM(empty_value) FROM column_sums WHERE TRUE"));
        require(expression.rows.size() == 1 &&
                    expression.rows.front().values == std::vector<Value>{expected, Value{}},
                "the ordinary ordered evaluator agrees on the consolidated rows");

        std::string preceding = "SELECT SUM(n)";
        for (std::size_t projection = 1; projection < 3992; ++projection) {
            preceding += ", SUM(n)";
        }
        const auto work = database.query(preceding + ", SUM(n) FROM column_sums");
        const auto overflow = database.query(preceding + ", SUM(edge) FROM column_sums");
        require(!work && work.error().code == ErrorCode::limit &&
                    work.error().message == "statement exceeds 10 million execution steps" && !overflow &&
                    overflow.error().code == ErrorCode::invalid_argument &&
                    overflow.error().message == "BIGINT overflow",
                "a cached SUM charges all logical work and a fallback keeps prefix overflow precedence");

        auto pinned = take(database.begin_transaction());
        take(database.execute("INSERT INTO column_sums VALUES (17, NULL, 0)"));
        verify(database, expected + 17);
        success(database.consolidate());
        verify(database, expected + 17);
        verify(pinned, expected);
    }
    auto reopened = take(Database::open(path, options));
    verify(reopened, expected + 17);
}

/// Checks that duplicate key rejection remains atomic after publishing a paged generation.
void durable_paged_point_queries(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "paged-point-queries.gsdb";
    const auto expect_layout = [&] {
        auto file = take(storage::paged::File::open(path));
        const auto roots = take(file->root_set());
        require(roots.generation != 0 && !roots.catalog.is_null(),
                "public SQL publishes a native V3 catalog root");
    };
    const auto expect_point = [](auto& reader, std::int64_t key, std::int64_t value) {
        const std::array<Value, 1> parameter{key};
        const auto result = take(reader.query("SELECT n AS amount FROM page_items WHERE id = ?", parameter));
        require(result.columns == std::vector<std::string>{"amount"} && result.rows.size() == 1 &&
                    result.rows.front().values == std::vector<Value>{value},
                "a point query preserves the selected value and column alias");
    };

    {
        auto database = take(Database::open(path));
        take(database.execute(
            "CREATE TABLE page_items (id BIGINT PRIMARY KEY, n BIGINT NOT NULL) STORAGE ROW"));
        take(database.execute("INSERT INTO page_items VALUES (-1, 11), (0, 20), (256, 30)"));
        expect_point(database, 0, 20);
    }
    expect_layout();
    {
        auto database = take(Database::open(path));
        expect_point(database, 0, 20);
        take(database.execute("UPDATE page_items SET n = 21 WHERE id = 0"));
        expect_point(database, 0, 21);

        const auto reversed = take(database.execute("SELECT * FROM page_items WHERE ? = id", -1));
        require(reversed.columns == std::vector<std::string>{"id", "n"} && reversed.rows.size() == 1 &&
                    reversed.rows.front().values == std::vector<Value>{std::int64_t{-1}, std::int64_t{11}},
                "a reversed BIGINT key comparison preserves expanded star and signed values");
        const std::array<Value, 1> null{std::monostate{}};
        require(take(database.query("SELECT n FROM page_items WHERE id = 12")).rows.empty() &&
                    take(database.query("SELECT n FROM page_items WHERE id = ?", null)).rows.empty(),
                "absent index keys and NULL comparisons produce no rows");

        const auto fallback = take(database.query("SELECT n + 5 AS computed FROM page_items WHERE id = 0"));
        const auto range = take(database.query("SELECT COUNT(*) FROM page_items WHERE id >= 0"));
        require(fallback.rows.size() == 1 &&
                    fallback.rows.front().values == std::vector<Value>{std::int64_t{26}} &&
                    range.rows.size() == 1 &&
                    range.rows.front().values == std::vector<Value>{std::int64_t{2}} &&
                    take(database.query("SELECT n FROM page_items WHERE id = 0 ORDER BY n OFFSET 1 ROW"))
                        .rows.empty() &&
                    take(database.query("SELECT n FROM page_items WHERE id = 0 FETCH FIRST 0 ROWS ONLY"))
                        .rows.empty(),
                "computed projections, aggregates, order and windows retain their existing evaluation");
        const auto missing_column = database.query("SELECT missing FROM page_items WHERE id = 12");
        const auto missing_parameter = database.query("SELECT n FROM page_items WHERE id = ?");
        const std::array<Value, 1> extra{std::int64_t{1}};
        const auto extra_parameter = database.query("SELECT n FROM page_items WHERE id = 0", extra);
        require(!missing_column && missing_column.error().message == "unknown column: missing" &&
                    !missing_parameter && missing_parameter.error().message == "missing SQL parameter" &&
                    !extra_parameter && extra_parameter.error().message == "SQL parameter count mismatch",
                "ordinary binding and parameter diagnostics remain visible in the presence of a paged root");

        auto pinned = take(database.begin_transaction());
        auto writer = take(database.begin_transaction());
        take(writer.execute("UPDATE page_items SET n = 22 WHERE id = 0"));
        take(writer.execute("INSERT INTO page_items VALUES (12, 120)"));
        expect_point(writer, 0, 22);
        expect_point(writer, 12, 120);
        expect_point(database, 0, 21);
        require(take(database.query("SELECT n FROM page_items WHERE id = 12")).rows.empty(),
                "uncommitted rows remain invisible outside their writer");
        success(writer.commit());
        expect_point(database, 0, 22);
        expect_point(database, 12, 120);
        expect_point(pinned, 0, 21);
        require(take(pinned.query("SELECT n FROM page_items WHERE id = 12")).rows.empty(),
                "an older snapshot retains the point result and absence at its pinned generation");
        const auto duplicate = database.execute("INSERT INTO page_items VALUES (12, 1)");
        require(!duplicate && duplicate.error().code == ErrorCode::constraint,
                "duplicate key rejection remains atomic after publishing a paged generation");
        expect_point(database, 12, 120);
    }
    expect_layout();
    {
        auto reopened = take(Database::open(path));
        expect_point(reopened, 0, 22);
        expect_point(reopened, 12, 120);
        take(reopened.execute("UPDATE page_items SET n = 23 WHERE id = 0"));
        expect_point(reopened, 0, 23);
    }
    expect_layout();
    {
        auto reopened = take(Database::open(path));
        auto pinned = take(reopened.begin_transaction());
        take(reopened.execute("CREATE TABLE companion (id BIGINT PRIMARY KEY) STORAGE ROW"));
        take(reopened.execute("UPDATE page_items SET n = 24 WHERE id = 0"));
        expect_point(reopened, 0, 24);
        expect_point(pinned, 0, 23);
    }
    expect_layout();
    auto ordinary = take(Database::open(path));
    expect_point(ordinary, 0, 24);
    require(take(ordinary.query("SELECT id FROM companion")).rows.empty(),
            "a multi-table V3 catalog retains both tables after reopen");
}

/// Explicit programs own only syntax. Rebinding and private changes belong to each invocation.
void explicit_sql_preparation(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::string_view malformed = "SELECT key FROM";
    auto home = take(Database::open(":memory:"));
    const auto rejected = home.prepare(malformed);
    const auto reference = home.query(malformed);
    require(!rejected && !reference && rejected.error().code == reference.error().code &&
                rejected.error().offset == reference.error().offset &&
                rejected.error().message == reference.error().message,
            "preparation preserves the parser's first failure");
    const auto no_memory = [&] {
        const test::AllocationFailure exhausted;
        return home.prepare("SELECT id FROM programs");
    }();
    require(!no_memory && no_memory.error().code == ErrorCode::limit,
            "mandatory parsing reports allocation rejection");
    auto select = [&] {
        const auto temporary = take(Database::open(":memory:"));
        std::string sql = "SELECT v, '?' AS mark FROM programs WHERE id = ? ";
        sql.append(2050, ' ');
        auto statement = take(temporary.prepare(sql));
        sql.assign(sql.size(), 'x');
        return statement;
    }();
    const auto read = std::move(select);
    require(read.valid() && read.read_only() && read.parameter_count() == 1,
            "syntax survives source and owner");
    const auto elapsed = std::chrono::steady_clock::time_point::min();
    const auto late = home.query_with_admission(read, {.deadline = elapsed});
    require(!late && late.error().code == ErrorCode::timed_out,
            "an early memory decline precedes catalog binding");
    std::stop_source source;
    source.request_stop();
    const auto stopped =
        home.query_with_admission(malformed, {.deadline = elapsed, .stop = source.get_token()});
    require(!stopped && stopped.error().code == ErrorCode::cancelled,
            "caller withdrawal wins a tie before parsing");
    const auto copied_read = read;
    require(copied_read.valid() && copied_read.parameter_count() == 1,
            "a copied program can be invoked independently of its source");
    const auto add = take(home.prepare("INSERT INTO programs VALUES (?, ?)"));
    const auto edit = take(home.prepare("UPDATE programs SET v = ? WHERE id = ?"));
    require(!add.read_only() && add.parameter_count() == 2, "modification and arity are syntax facts");
    require(!home.execute(read, 1), "names are checked only at execution");
    const auto path = scratch.path() / "native-preparation.gsdb";
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE programs (id BIGINT PRIMARY KEY, v BIGINT NOT NULL) STORAGE ROW"));
        auto tx = take(db.begin_transaction());
        const auto forbidden = tx.query(add);
        const auto forbidden_pages = db.query_pages(add);
        require(!forbidden && !forbidden_pages && forbidden.error().code == ErrorCode::invalid_argument &&
                    forbidden_pages.error().code == forbidden.error().code,
                "read-only entry points reject mutation ahead of marker admission");
        take(tx.execute(add, 1, 21));
        const auto duplicate = tx.execute(add, 1, 10);
        require(!duplicate && duplicate.error().code == ErrorCode::constraint,
                "duplicate preserves staged state");
        require(take(db.execute(read, 1)).rows.empty(), "autocommit cannot see the earlier private insert");
        const auto copied = read;
        const auto expired = db.query_with_admission(copied, {.deadline = elapsed});
        require(!expired && expired.error().code == ErrorCode::timed_out,
                "a free file lane still checks expiry");
        const std::array params{Value{std::int64_t{1}}};
        require(take(db.query_with_admission(copied, {}, params)).rows.empty(),
                "prepared admission observes only the committed snapshot");
        auto pages = take(tx.query_pages(copied, params));
        const std::array edits{Value{std::int64_t{34}}, Value{std::int64_t{1}}};
        require(take(tx.execute_pages(edit, edits)).affected_rows() == 1, "one private replacement");
        const auto previous = take(pages.next());
        require(previous && previous->size() == 1 && previous->front().values[0] == Value{std::int64_t{21}},
                "earlier page output does not alias current private changes");
        require(take(tx.query(read, params)).rows.front().values[0] == Value{std::int64_t{34}},
                "transaction binds against its own current overlay");
        success(tx.commit());
        const auto shape = take(db.explain(read, params));
        require(shape.columns == std::vector<std::string>{"step", "parent", "operator", "keys", "detail"} &&
                    shape.affected_rows == 0 && shape.rows.size() == 2 &&
                    std::holds_alternative<std::monostate>(shape.rows[0].values[1]) &&
                    shape.rows[1].values[2] == Value{std::string{"TABLE"}},
                "a simple read shows the reached source");
        const auto rejected_plan = db.explain(add);
        const auto extra = db.explain("SELECT v FROM programs", params);
        const auto missing = db.explain("SELECT id FROM programs WHERE id = ?");
        require(!rejected_plan && rejected_plan.error().code == ErrorCode::invalid_argument && !extra &&
                    !missing && !db.explain("SELECT missing_key FROM programs"),
                "the plan rejects a write, extra cells, unbound markers and unknown columns");
        constexpr auto unexecuted = "SELECT 12 / (id - 1) FROM programs";
        require(take(db.explain(unexecuted)).rows.size() == 2 && !db.query(unexecuted),
                "the checked plan cannot reach a data-dependent failure");
        require(take(db.query("SELECT id FROM programs")).rows.size() == 1,
                "the admitted catalog stays intact");
        auto pages_after = take(db.execute_pages(read, params));
        require(take(pages_after.next())->front().values[0] == Value{std::int64_t{34}},
                "autocommit page admission shares the typed execution route");
        auto cancelled = take(db.begin_transaction());
        take(cancelled.execute(edit, 55, 1));
        cancelled.rollback();
        require(!cancelled.query(read, params), "a retained program cannot reactivate a transaction");
        const auto wrong = db.query(read);
        require(!wrong && wrong.error().code == ErrorCode::invalid_argument,
                "a binding error leaves subsequent calls reusable");
    }
    {
        const auto db = take(Database::open(path));
        require(take(db.execute(read, 1)).rows.front().values[0] == Value{std::int64_t{34}},
                "a reopened owner resolves the acknowledged value");
        take(home.execute("CREATE TABLE programs (v TEXT, id BIGINT PRIMARY KEY)"));
        take(home.execute("INSERT INTO programs VALUES ('fresh',1)"));
        require(take(home.execute(read, 1)).rows.front().values[0] == Value{std::string{"fresh"}},
                "new schema supplies the ordinal and domain each time");
    }
}

/// Run a binary bag through binding, page delivery, ordinary mutation and dependency validation.
void union_all_contract(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "binary-bag.gsdb";
    constexpr std::string_view source =
        "SELECT a.id AS item, a.note AS label FROM bag_a a WHERE a.id = ? "
        "UNION ALL SELECT b.id AS other_id, b.note AS other_label FROM bag_b b "
        "JOIN bag_a x ON b.id = x.id WHERE b.id = ?";
    const std::array<Value, 2> markers{std::int64_t{2}, std::int64_t{1}};
    const std::array expected{Row{{std::int64_t{2}, std::string{"left"}}},
                              Row{{std::int64_t{1}, std::string{"same"}}}};
    const auto check_output = [&](const Database& db) {
        const auto answer = take(db.query("SELECT id, note FROM bag_out ORDER BY id DESC"));
        require(std::ranges::equal(answer.rows, expected, {}, &Row::values, &Row::values),
                "only the acknowledged statement supplies the two destination rows");
    };
    const auto exercise = [&](const Database& db) {
        take(db.execute("CREATE TABLE bag_a (id BIGINT PRIMARY KEY, note TEXT)"));
        take(db.execute("CREATE TABLE bag_b (id BIGINT PRIMARY KEY, note TEXT)"));
        take(db.execute("CREATE TABLE bag_out (id BIGINT, note TEXT)"));
        take(db.execute("INSERT INTO bag_a VALUES (1,'same'), (2,'left')"));
        take(db.execute("INSERT INTO bag_b VALUES (1,'same'), (2,'right')"));
        const auto read = take(db.prepare(source));
        require(read.read_only() && read.parameter_count() == 2, "one marker domain spans both roots");
        const auto result = take(db.query(read, markers));
        require(result.columns == std::vector<std::string>{"item", "label"} &&
                    std::ranges::equal(result.rows, expected, {}, &Row::values, &Row::values),
                "first labels and encounter order survive a joined right source");
        const auto duplicate = take(db.execute(read, 1, 1));
        require(duplicate.rows.size() == 2 && duplicate.rows[0].values == expected.back().values &&
                    duplicate.rows[1].values == expected.back().values,
                "equal rows on opposite sides of the boundary are both emitted");
        auto pages = take(db.query_pages(read, markers));
        require(std::ranges::equal(pages.columns(), result.columns),
                "page labels come from the first source");
        std::size_t visited = 0;
        while (const auto batch = take(pages.next())) {
            for (const auto& row : *batch) {
                require(visited < expected.size() && expected[visited].values == row.values,
                        "pages preserve every branch value and position");
                ++visited;
            }
        }
        require(visited == expected.size(), "page replay reaches the right source exactly once");
        const auto plan = take(db.explain(read, markers));
        const auto child = [](const Row& row) {
            return row.values.size() == 5 && row.values[1] == Value{std::int64_t{0}} &&
                   row.values[2] == Value{std::string{"SELECT"}};
        };
        require(!plan.rows.empty() &&
                    plan.rows.front().values == std::vector<Value>{0, Value{}, "UNION ALL", 0, "append"} &&
                    std::ranges::count_if(plan.rows, child) == 2,
                "the append explanation exposes both immediate SELECT children");
        const auto nullable = take(db.query("SELECT NULL AS n, id FROM bag_a WHERE id = 1 "
                                            "UNION ALL SELECT id, NULL FROM bag_b WHERE id = 2"));
        const std::array nulls{Row{{Value{}, std::int64_t{1}}}, Row{{std::int64_t{2}, Value{}}}};
        require(std::ranges::equal(nullable.rows, nulls, {}, &Row::values, &Row::values),
                "NULL matches the known domain independently at either position");
        for (const auto* invalid :
             {"SELECT id FROM bag_a WHERE FALSE UNION ALL SELECT note FROM bag_b WHERE FALSE",
              "SELECT id FROM bag_a UNION ALL SELECT id, note FROM bag_b WHERE FALSE",
              "SELECT id, note FROM bag_a WHERE FALSE UNION ALL SELECT id, id FROM bag_b WHERE FALSE"}) {
            const auto answer = db.query(invalid);
            const auto rejected = db.query_pages(invalid);
            require(!answer && answer.error().code == ErrorCode::invalid_argument && !rejected &&
                        rejected.error().code == ErrorCode::invalid_argument,
                    "empty branches cannot conceal a degree or domain mismatch");
        }
        for (const auto* rejected :
             {"SELECT id FROM bag_a UNION ALL SELECT id FROM bag_b ORDER BY id",
              "SELECT id FROM bag_a OFFSET 1 ROW UNION ALL SELECT id FROM bag_b",
              "SELECT id FROM bag_a UNION ALL SELECT id FROM bag_b FETCH FIRST ROW ONLY",
              "SELECT id FROM bag_a UNION ALL SELECT id FROM bag_b UNION ALL SELECT id FROM bag_a"}) {
            const auto denied = db.prepare(rejected);
            require(!denied && denied.error().code == ErrorCode::unsupported,
                    "unsupported root windows and additional branches never expose a prefix");
        }
        const auto append = take(db.prepare("INSERT INTO bag_out (id, note) " + std::string(source)));
        require(!append.read_only() && append.parameter_count() == 2 && !db.query(append, markers),
                "query-only admission rejects the enclosing INSERT");
        const auto few = db.execute(append, 2);
        const auto failed = db.execute("INSERT INTO bag_out SELECT id, note FROM bag_a "
                                       "UNION ALL SELECT id / (id - 1), note FROM bag_b");
        require(!few && few.error().code == ErrorCode::invalid_argument && !failed &&
                    failed.error().message == "invalid BIGINT division" &&
                    take(db.query("SELECT id FROM bag_out")).rows.empty(),
                "a missing second marker or late expression error leaves the destination empty");
        auto prior = take(db.begin_transaction());
        require(take(prior.execute(append, markers)).affected_rows == 2,
                "the writing transaction counts both inputs");
        take(db.execute("UPDATE bag_b SET note = 'after' WHERE id = 1"));
        const auto conflict = prior.commit();
        require(!conflict && conflict.error().code == ErrorCode::conflict &&
                    take(db.query("SELECT id FROM bag_out")).rows.empty(),
                "the right-only dependency prevents publication of a stale batch");
        take(db.execute("UPDATE bag_b SET note = 'same' WHERE id = 1"));
        const auto stored = take(db.execute(append, markers));
        require(stored.affected_rows == 2 && stored.rows.empty(), "the bag is appended as one mutation");
        check_output(db);
        auto self = take(db.begin_transaction());
        const auto copied = take(self.execute("INSERT INTO bag_out SELECT id, note FROM bag_out "
                                              "UNION ALL SELECT id, note FROM bag_out"));
        require(copied.affected_rows == 4 && take(self.query("SELECT id FROM bag_out")).rows.size() == 6,
                "both self-copy operands see the pre-insert extent");
        self.rollback();
        check_output(db);
    };
    exercise(take(Database::open(":memory:")));
    exercise(take(Database::open(path)));
    check_output(take(Database::open(path)));
}

/// Check private and reopened bytes at the inline payload and sparse replacement boundaries.
void bounded_text_replacements(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "bounded-text-replacements.gsdb";
    constexpr auto update = "UPDATE notes SET body = ? WHERE id = ?";
    const auto payload = [](std::size_t length, std::size_t key) {
        std::string text(length, static_cast<char>('a' + key % 26));
        text[length / 2] = '\0';
        return text;
    };
    std::array<std::string, 65> expected;
    const auto verify = [](auto& reader, const auto& values) {
        const auto result = take(reader.query("SELECT id,body FROM notes ORDER BY id"));
        require(result.rows.size() == values.size(), "payload edits retain every key");
        for (std::size_t key = 0; key < values.size(); ++key) {
            const auto& row = result.rows[key];
            require(take(row.template get<std::int64_t>(0)).get() == static_cast<std::int64_t>(key) &&
                        take(row.template get<std::string>(1)).get() == values[key],
                    "the retained identity and every payload byte agree");
        }
    };
    {
        auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE notes (id BIGINT PRIMARY KEY, body TEXT NOT NULL) STORAGE ROW"));
        auto seed = take(db.begin_transaction());
        for (std::size_t key = 0; key < expected.size(); ++key) {
            expected[key] = payload(1023 + key % 2, key);
            take(seed.execute("INSERT INTO notes VALUES (?, ?)", static_cast<std::int64_t>(key),
                              expected[key]));
        }
        success(seed.commit());
        auto abandoned = take(db.begin_transaction());
        take(abandoned.execute(update, payload(1024, 8), 0));
        take(abandoned.execute(update, payload(1023, 9), 1));
        abandoned.rollback();
        verify(db, expected);
    }
    for (const std::size_t count : {1U, 64U, 65U}) {
        auto db = take(Database::open(path));
        verify(db, expected);
        auto old = take(db.begin_transaction());
        auto writer = take(db.begin_transaction());
        auto next = expected;
        for (std::size_t key = 0; key < count; ++key) {
            next[key] = payload(1024 - key % 2, key + count);
            const auto result = take(writer.execute(update, next[key], static_cast<std::int64_t>(key)));
            require(result.affected_rows == 1, "each distinct inline key replaces exactly one row");
        }
        next[0] = payload(1023, count + 1);
        take(writer.execute(update, next[0], 0));
        verify(writer, next);
        verify(db, expected);
        success(writer.commit());
        verify(old, expected);
        verify(db, next);
        expected = std::move(next);
    }
    {
        auto db = take(Database::open(path));
        verify(db, expected);
        auto writer = take(db.begin_transaction());
        take(writer.execute(update, std::string{}, 0));
        expected[0].clear();
        expected[1] = payload(1025, 1);
        take(writer.execute(update, expected[1], 1));
        verify(writer, expected);
        success(writer.commit());
    }
    auto reopened = take(Database::open(path));
    verify(reopened, expected);
    success(reopened.check_integrity());
}

/// A reported physical generation is borrowed from one durable owner, independently of SQL reads.
void physical_commit_receipts(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "commit-receipts.gsdb";
    constexpr DatabaseOptions options{.collect_commit_metrics = true};
    auto memory = take(Database::open(":memory:", options));
    take(memory.execute("CREATE TABLE items (id BIGINT)"));
    require(!take(memory.last_commit_metrics()), "in-memory writes do not publish a file receipt");
    {
        auto durable = take(Database::open(path, options));
        require(!take(durable.last_commit_metrics()), "a new file starts before the first receipt");
        take(durable.execute("CREATE TABLE items (id BIGINT)"));
        auto owner = std::move(durable);
        const auto created = take(owner.last_commit_metrics());
        require(created && created->frames > 0 && created->wal.write_bytes > 0 && created->main.writes != 0 &&
                    created->wal.syncs != 0,
                "CREATE records its checked physical transfers");
        auto tx = take(owner.begin_transaction());
        take(tx.execute("INSERT INTO items VALUES (42)"));
        tx.rollback();
        require(take(owner.last_commit_metrics())->generation == created->generation,
                "rollback never publishes speculative measurements");
        take(owner.execute("INSERT INTO items VALUES (43)"));
        const auto installed = take(owner.last_commit_metrics());
        require(installed && installed->generation == created->generation + 1,
                "the next successful installation replaces the prior receipt");
        auto reader = take(owner.begin_transaction());
        take(reader.query("SELECT id FROM items"));
        require(!take(reader.commit_with_metrics()), "read-only commit cannot inherit a prior receipt");
        auto closed = reader.commit_with_metrics();
        require(!closed && closed.error().code == ErrorCode::closed, "receipt follows transaction lifetime");
        auto writer = take(owner.begin_transaction());
        take(writer.execute("INSERT INTO items VALUES (45)"));
        const auto own = take(writer.commit_with_metrics());
        require(own && own->generation == installed->generation + 1 && own->wal.write_bytes != 0,
                "transaction captures its published generation");
        const auto& timing = own->schedule;
        require(timing.participants == 1 && timing.captured <= 1 &&
                    ((timing.capture_id == 0) == (timing.captured == 0)) &&
                    timing.initial_gate_wait_ns <= timing.preparation_ns &&
                    own->retirement_ns <= own->publication_ns,
                "a single writer owns a bounded schedule with nested intervals");
        require(take(owner.last_commit_metrics())->schedule.capture_id == timing.capture_id,
                "the owner and caller name the same queue capture");
        take(owner.execute("INSERT INTO items VALUES (46)"));
        success(owner.checkpoint());
        require(take(owner.last_commit_metrics())->generation == own->generation + 1 &&
                    own->generation == installed->generation + 1,
                "explicit retirement preserves the last commit receipt");
    }
    {
        const auto reopened = take(Database::open(path, options));
        require(!take(reopened.last_commit_metrics()), "metrics never survive owner replacement");
    }
    const auto ordinary = take(Database::open(path));
    auto disabled = take(ordinary.begin_transaction());
    take(disabled.execute("INSERT INTO items VALUES (44)"));
    require(!take(disabled.commit_with_metrics()), "disabled instrumentation returns no transaction receipt");
    require(!take(ordinary.last_commit_metrics()), "default publication has no instrumentation");
}

/// Check threshold admission on all three forms of acknowledged checkpoint debt.
void conditional_checkpoint(const Scratch& scratch) {
    using namespace glifistore;
    // A native try-lock may fail spuriously even with no competing owner.
    const auto try_with_retry = [](const Database& owner, std::size_t minimum) {
        auto result = owner.try_checkpoint_if_needed(minimum);
        for (std::size_t attempt = 1; attempt < 32 && !result && result.error().code == ErrorCode::busy;
             ++attempt) {
            result = owner.try_checkpoint_if_needed(minimum);
        }
        return result;
    };
    auto memory = take(Database::open(":memory:"));
    const auto invalid = memory.checkpoint_if_needed(0);
    const auto invalid_try = memory.try_checkpoint_if_needed(0);
    require(!invalid && invalid.error().code == ErrorCode::invalid_argument && !invalid_try &&
                invalid_try.error().code == ErrorCode::invalid_argument,
            "zero is an invalid checkpoint threshold even in memory");
    require(!take(memory.checkpoint_if_needed(1)) && !take(memory.try_checkpoint_if_needed(1)),
            "memory storage carries no acknowledged redo");
    constexpr auto query = "SELECT amount FROM edits WHERE id = 1";
    for (const bool retained : {false, true}) {
        const auto path = scratch.path() / (retained ? "retained-threshold.gsdb" : "deferred-threshold.gsdb");
        const auto wal = std::filesystem::path(path.string() + ".wal");
        {
            const auto db = take(Database::open(path, {.retain_small_redo = retained,
                                                       .enable_deferred_checkpoint = !retained,
                                                       .collect_commit_metrics = true}));
            require(!take(db.checkpoint_if_needed(1)), "fresh database has no acknowledged records");
            take(db.execute("CREATE TABLE edits (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL)"));
            take(db.execute("INSERT INTO edits VALUES (1, 10)"));
            success(db.checkpoint());
            auto pinned = take(db.begin_transaction());
            for (std::size_t count = 1; count <= 2; ++count) {
                take(db.execute("UPDATE edits SET amount = amount + 1 WHERE id = 1"));
                const auto receipt = take(db.last_commit_metrics());
                require(receipt && receipt->prior_records == count - 1 &&
                            receipt->protocol ==
                                (retained ? CommitProtocol::retained_redo : CommitProtocol::deferred_home),
                        "one physical record is added to the selected prefix");
                const auto extent = std::filesystem::file_size(wal);
                require(extent != 0 && !take(db.checkpoint_if_needed(count + 1)) &&
                            !take(db.checkpoint_if_needed(std::numeric_limits<std::size_t>::max())) &&
                            !take(try_with_retry(db, count + 1)) && std::filesystem::file_size(wal) == extent,
                        "declined thresholds preserve every retained byte");
            }
            const auto previous = take(db.last_commit_metrics());
            auto admitted = retained ? try_with_retry(db, 2) : db.checkpoint_if_needed(2);
            require(take(std::move(admitted)) && std::filesystem::file_size(wal) == 0 &&
                        !take(db.checkpoint_if_needed(1)) && !take(try_with_retry(db, 1)),
                    "an exact threshold settles the entire prefix once");
            const auto after = take(db.last_commit_metrics());
            require(previous && after && after->generation == previous->generation,
                    "conditional settlement preserves the last physical receipt");
            require(take(pinned.query(query)).rows.at(0).values.at(0) == Value{10} &&
                        take(db.query(query)).rows.at(0).values.at(0) == Value{12},
                    "retirement keeps the exact pinned and published views");
        }
        const auto reopened = take(Database::open(path));
        require(!take(reopened.checkpoint_if_needed(1)) &&
                    take(reopened.query(query)).rows.at(0).values.at(0) == Value{12},
                "reopen with an empty WAL binding owes no publication record");
    }

    const auto path = scratch.path() / "installed-threshold.gsdb";
    constexpr DatabaseOptions options{.enable_deferred_checkpoint = true, .collect_commit_metrics = true};
    const auto db = take(Database::open(path, options));
    take(db.execute("CREATE TABLE payload (v TEXT NOT NULL) STORAGE ROW"));
    success(db.checkpoint());
    const std::array<Value, 1> input{std::string(1024 * 1024, 'x')};
    take(db.execute("INSERT INTO payload VALUES (?)", input));
    const auto installed = take(db.last_commit_metrics());
    require(installed && installed->deferred_retirement && !take(db.checkpoint_if_needed(2)) &&
                take(try_with_retry(db, 1)) && !take(db.checkpoint_if_needed(1)),
            "one installed record awaiting retirement counts exactly once");
}

/// Checks that ordinary point read resolves the physical row and projected alias.
void ordinary_file_point_queries(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "ordinary-point-queries.gsdb";
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    const auto expect = [](auto& reader, std::int64_t key, std::int64_t value) {
        const std::array<Value, 1> parameter{key};
        const auto result = take(reader.query("SELECT v AS amount FROM items WHERE ? = id", parameter));
        require(result.columns == std::vector<std::string>{"amount"} && result.rows.size() == 1 &&
                    result.rows.front().values == std::vector<Value>{value},
                "ordinary point read resolves the physical row and projected alias");
    };
    {
        auto database = take(Database::open(path, DatabaseOptions{1}));
        take(database.execute(
            "CREATE TABLE items (v BIGINT NOT NULL, id BIGINT PRIMARY KEY NOT NULL) STORAGE ROW"));
        require(take(database.query("SELECT v FROM items WHERE id = 1")).rows.empty(),
                "an empty ordered table admits a point miss");
        take(database.execute("INSERT INTO items VALUES (10, ?), (20, -2), (30, ?)", smallest, largest));
        expect(database, smallest, 10);
        expect(database, largest, 30);
        const std::array<Value, 1> hit{std::int64_t{-2}};
        const auto counted = take(database.query("SELECT COUNT(v) FROM items WHERE id = ?", hit));
        require(counted.rows.front().values == std::vector<Value>{std::int64_t{1}},
                "filtered COUNT observes the one matched primary key");
        const std::array<Value, 1> null{std::monostate{}};
        require(
            take(database.query("SELECT v / 0 FROM items WHERE id = 0")).rows.empty() &&
                take(database.query("SELECT v / 0 FROM items WHERE id = ?", null)).rows.empty() &&
                take(database.query("SELECT v / 0 FROM items WHERE id = ? OFFSET 1 ROWS", hit)).rows.empty(),
            "key misses and offsets suppress projection evaluation");
        const auto failure = database.query("SELECT v / 0 FROM items WHERE id = ? FETCH FIRST ROW ONLY", hit);
        const std::array<Value, 1> unexpected_parameter{std::int64_t{5}};
        const auto extra = database.query("SELECT v FROM items WHERE id = 0", unexpected_parameter);
        require(!failure && failure.error().message == "invalid BIGINT division" && !extra &&
                    extra.error().message == "SQL parameter count mismatch",
                "point reads keep projection errors and final parameter checks");

        auto pinned = take(database.begin_transaction());
        auto writer = take(database.begin_transaction());
        take(writer.execute("UPDATE items SET v = 21 WHERE id = ?", -2));
        expect(writer, -2, 21);
        expect(database, -2, 20);
        success(writer.commit());
        expect(database, -2, 21);
        expect(pinned, -2, 20);
    }

    auto reopened = take(Database::open(path, DatabaseOptions{1}));
    expect(reopened, -2, 21);
    auto pinned = take(reopened.begin_transaction());
    auto writer = take(reopened.begin_transaction());
    take(writer.execute("UPDATE items SET id = 42 WHERE id = ?", smallest));
    expect(writer, 42, 10);
    expect(reopened, smallest, 10);
    success(writer.commit());
    expect(reopened, 42, 10);
    expect(pinned, smallest, 10);
}

/// Checks that the point index returns the full typed row across record pages.
void multipage_catalog_point_queries(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "multipage-point-queries.gsdb";
    constexpr std::size_t record_bytes = 8 * 1024;
    constexpr std::array<std::int64_t, 4> keys{-1, 256, 0, 512};
    const auto label = [](std::size_t row) {
        return std::string(record_bytes, static_cast<char>('a' + row));
    };
    const auto check_point = [&](auto& reader, std::size_t row, std::int64_t amount) {
        const std::array<Value, 1> key{keys[row]};
        const auto result = take(reader.query("SELECT id, amount, label FROM entries WHERE id = ?", key));
        require(result.rows.size() == 1 &&
                    result.rows.front().values == std::vector<Value>{keys[row], amount, label(row)},
                "the point index returns the full typed row across record pages");
    };
    const auto check_layout = [&] {
        auto file = take(storage::paged::File::open(path));
        const auto roots = take(file->root_set());
        require(roots.high_water > 0 && !roots.catalog.is_null(),
                "typed SQL rows publish behind a native V3 catalog root");
        return roots.generation;
    };

    {
        auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL, "
                              "label TEXT NOT NULL) STORAGE ROW"));
        auto writer = take(database.begin_transaction());
        for (std::size_t row = 0; row < 3; ++row) {
            take(writer.execute("INSERT INTO entries VALUES (?, ?, ?)", keys[row], 10, label(row)));
        }
        success(writer.commit());
    }
    const auto original_generation = check_layout();
    {
        auto database = take(Database::open(path));
        auto pinned = take(database.begin_transaction());
        auto writer = take(database.begin_transaction());
        take(writer.execute("UPDATE entries SET amount = 91 WHERE id = ?", keys[0]));
        take(writer.execute("UPDATE entries SET amount = 93 WHERE id = ?", keys[2]));
        check_point(writer, 0, 91);
        check_point(writer, 2, 93);
        check_point(database, 0, 10);
        success(writer.commit());
        check_point(database, 0, 91);
        check_point(database, 1, 10);
        check_point(database, 2, 93);
        check_point(pinned, 0, 10);
        check_point(pinned, 2, 10);

        take(database.execute("INSERT INTO entries VALUES (?, ?, ?)", keys[3], 94, label(3)));
        check_point(database, 3, 94);
        require(take(pinned.query("SELECT amount FROM entries WHERE id = 512")).rows.empty(),
                "an earlier snapshot stays fixed across both page updates and index root relocation");
    }
    require(check_layout() == original_generation + 2,
            "a sparse batch and a growing insert each publish one generation");
    auto reopened = take(Database::open(path));
    check_point(reopened, 0, 91);
    check_point(reopened, 1, 10);
    check_point(reopened, 2, 93);
    check_point(reopened, 3, 94);
}

/// Checks concurrent reader stays pinned.
void concurrent_snapshots() {
    auto database = take(glifistore::Database::open(":memory:"));
    take(database.execute("CREATE TABLE concurrent (id BIGINT PRIMARY KEY)"));
    auto old = take(database.begin_transaction());
    std::atomic<bool> failed = false;
    std::jthread writer([&] {
        for (std::int64_t index = 0; index < 32; ++index) {
            if (!database.execute("INSERT INTO concurrent VALUES (?)", index)) {
                failed = true;
            }
        }
    });
    for (int iteration = 0; iteration < 32; ++iteration) {
        require(take(take(old.query("SELECT COUNT(*) FROM concurrent")).rows[0].get<std::int64_t>(0)).get() ==
                    0,
                "concurrent reader stays pinned");
    }
    writer.join();
    require(!failed, "concurrent writer succeeded");
    require(
        take(take(database.query("SELECT COUNT(*) FROM concurrent")).rows[0].get<std::int64_t>(0)).get() ==
            32,
        "published all rows");
}

/// Checks scalar and range parameter overloads.
void parameter_contract() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE parameters (id BIGINT PRIMARY KEY, flag BOOLEAN)"));
    take(database.execute("INSERT INTO parameters VALUES (?, ?)", 42U, true));
    require(!database.execute("INSERT INTO parameters VALUES (?, ?)",
                              std::numeric_limits<std::uint64_t>::max(), false),
            "unsigned overflow rejected before binding");
    std::vector<Value> vector{std::int64_t{43}, false};
    take(database.execute("INSERT INTO parameters VALUES (?, ?)", vector));
    std::array<Value, 2> array{std::int64_t{44}, true};
    take(database.execute("INSERT INTO parameters VALUES (?, ?)", array));
    array[0] = std::int64_t{45};
    take(database.execute("INSERT INTO parameters VALUES (?, ?)", std::span<Value>(array)));
    array[0] = std::int64_t{46};
    auto transaction = take(database.begin_transaction());
    take(transaction.execute("INSERT INTO parameters VALUES (?, ?)", std::span<const Value>(array)));
    success(transaction.commit());
    auto values = take(database.query("SELECT COUNT(*) FROM parameters"));
    require(take(values.rows[0].get<std::int64_t>(0)).get() == 5, "scalar and range parameter overloads");
}

/// Checks that parameter rejection preserves its code and first diagnostic.
void rejected_parameter_contract() {
    using namespace glifistore;

    struct ConversionFailure {};

    struct TextConversion {
        std::size_t& calls;
        bool allocation_failure;

        // C.46: the parameter constraint admits implicit conversions so this fixture can test their failure.
        // NOLINTNEXTLINE(google-explicit-constructor)
        operator std::string_view() const {
            ++calls;
            if (allocation_failure) {
                throw std::bad_alloc{};
            }
            throw ConversionFailure{};
        }
    };

    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE bound (id BIGINT PRIMARY KEY, label TEXT, amount DOUBLE)"));
    auto transaction = take(database.begin_transaction());
    constexpr auto insert = "INSERT INTO bound VALUES (?, ?, ?)";
    const char* null_text = nullptr;
    take(transaction.execute(insert, 1, null_text, nullptr));
    take(transaction.execute(insert, 2, nullptr, 1.0));

    const auto rejects = [](const Result<QueryResult>& result, ErrorCode code, std::string_view diagnosis) {
        require(!result && result.error().code == code && result.error().message == diagnosis,
                "parameter rejection preserves its code and first diagnostic");
    };
    std::size_t conversion_calls = 0;
    rejects(transaction.execute(insert, std::numeric_limits<std::uint64_t>::max(),
                                TextConversion{conversion_calls, false}, nullptr),
            ErrorCode::invalid_argument, "unsigned parameter exceeds BIGINT range");
    require(conversion_calls == 0, "parameter binding stops before the next conversion");
    rejects(transaction.execute(insert, 3, TextConversion{conversion_calls, false}, nullptr),
            ErrorCode::execution, "parameter conversion failed");
    rejects(transaction.execute(insert, 3, TextConversion{conversion_calls, true}, nullptr), ErrorCode::limit,
            "insufficient memory to bind parameters");
    require(conversion_calls == 2, "each admitted user conversion runs once");
    const auto rejects_without_message = [&](auto& owner, bool allocation_failure, ErrorCode code) {
        const auto preceding_calls = conversion_calls;
        const auto result = [&] {
            const test::AllocationFailure exhausted{
                1}; // Admit the private vector and exhaust the diagnostic.
            return owner.execute(insert, 3, TextConversion{conversion_calls, allocation_failure}, nullptr);
        }();
        require(!result && result.error().code == code && result.error().message.empty() &&
                    conversion_calls == preceding_calls + 1,
                "a binding diagnostic allocation failure preserves the code and does not retry conversion");
    };
    rejects_without_message(database, false, ErrorCode::execution);
    rejects_without_message(database, true, ErrorCode::limit);
    rejects_without_message(transaction, false, ErrorCode::execution);
    rejects_without_message(transaction, true, ErrorCode::limit);
    const auto rejects_admission_without_message = [&](auto& owner) {
        constexpr char unterminated[] = {'n', 'o'};
        const auto array = [&] {
            const test::AllocationFailure exhausted{1};
            return owner.execute(insert, 4, unterminated, nullptr);
        }();
        const auto integer = [&] {
            const test::AllocationFailure exhausted{1};
            return owner.execute(insert, std::numeric_limits<std::uint64_t>::max(), nullptr, nullptr);
        }();
        rejects(array, ErrorCode::invalid_argument, "");
        rejects(integer, ErrorCode::invalid_argument, "");
    };
    rejects_admission_without_message(database);
    rejects_admission_without_message(transaction);
    rejects(transaction.execute(insert, 3, nullptr, std::numeric_limits<double>::quiet_NaN()),
            ErrorCode::invalid_argument, "non-finite DOUBLE values are unsupported");
    rejects(transaction.execute(insert, 3, nullptr, std::numeric_limits<double>::infinity()),
            ErrorCode::invalid_argument, "non-finite DOUBLE values are unsupported");

    std::string text(1024 * 1024, 'x');
    take(transaction.execute(insert, 3, text.c_str(), nullptr));
    text += 'x';
    rejects(transaction.execute(insert, 4, std::string_view{text}, nullptr), ErrorCode::limit,
            "text parameter exceeds 1 MiB");
    rejects(transaction.execute(insert, 4, text.c_str(), nullptr), ErrorCode::limit,
            "text parameter exceeds 1 MiB");
    const std::array<Value, 3> borrowed{std::int64_t{4}, std::move(text), Value{}};
    rejects(transaction.execute(insert, std::span{borrowed}), ErrorCode::limit, "text exceeds 1 MiB limit");
    const std::array<Value, 4> extra{std::int64_t{4}, Value{}, Value{}, std::int64_t{5}};
    rejects(transaction.execute(insert, std::span{extra}), ErrorCode::invalid_argument,
            "SQL parameter count mismatch");
    success(transaction.commit());

    const auto rows = take(database.query("SELECT id, label, amount FROM bound ORDER BY id"));
    require(rows.rows.size() == 3 &&
                rows.rows[0].values == std::vector<Value>{std::int64_t{1}, Value{}, Value{}} &&
                rows.rows[1].values == std::vector<Value>{std::int64_t{2}, Value{}, 1.0} &&
                take(rows.rows[2].get<std::string>(1)).get().size() == 1024 * 1024,
            "successful NULL and maximum TEXT binds survive all subsequent rejected statements");
}

/// Checks repeated syntax binds the column in the current database.
void repeated_statement_syntax() {
    using namespace glifistore;
    auto numbers = take(Database::open(":memory:"));
    auto words = take(Database::open(":memory:"));
    take(numbers.execute("CREATE TABLE sample (id BIGINT PRIMARY KEY, value BIGINT)"));
    take(words.execute("CREATE TABLE sample (id BIGINT PRIMARY KEY, value TEXT)"));
    take(numbers.execute("INSERT INTO sample VALUES (1, 21), (2, 22)"));
    take(words.execute("INSERT INTO sample VALUES (1, 'one')"));

    std::string sql = "SELECT value FROM sample WHERE id = ?";
    const std::array<Value, 1> first{std::int64_t{1}};
    for (unsigned repeat = 0; repeat < 3; ++repeat) {
        const auto result = take(numbers.query(sql, first));
        require(result.rows.size() == 1 && result.rows.front().values == std::vector<Value>{std::int64_t{21}},
                "repeated syntax evaluates against the current parameters");
    }
    const auto text = take(words.query(sql, first));
    require(text.rows.size() == 1 && text.rows.front().values == std::vector<Value>{std::string{"one"}},
            "repeated syntax binds the column in the current database");
    sql[sql.find('=')] = '>';
    const auto changed = take(numbers.query(sql, first));
    require(changed.rows.size() == 1 && changed.rows.front().values == std::vector<Value>{std::int64_t{22}},
            "changed bytes at the same address require ordinary parsing");

    constexpr std::string_view update = "UPDATE sample SET value = ? WHERE id = 1";
    take(numbers.execute(update, 41));
    take(numbers.execute(update, 42));
    const auto rejected = numbers.query(update);
    require(!rejected && rejected.error().code == ErrorCode::invalid_argument &&
                rejected.error().message == "query requires SELECT",
            "cached mutation retains the SELECT-only diagnostic before binding");
}

/// Admits only bounded batch syntax and binds it again on every execution.
void repeated_positional_insert_syntax() {
    using namespace glifistore;
    auto numbers = take(Database::open(":memory:"));
    auto words = take(Database::open(":memory:"));
    take(
        numbers.execute("CREATE TABLE wide_batch (a TEXT, b BIGINT, v BIGINT, tag TEXT, PRIMARY KEY (a,b))"));
    take(words.execute("CREATE TABLE wide_batch (a TEXT, b BIGINT, v TEXT, tag TEXT, PRIMARY KEY (a,b))"));

    constexpr std::size_t rows = 128;
    std::string sql = "INSERT INTO wide_batch VALUES (?,?,?,?)";
    std::vector<Value> values{std::string{"a"}, std::int64_t{0}, std::int64_t{10}, std::string{"tag"}};
    for (std::size_t row = 1; row < rows; ++row) {
        sql += ",(?,?,?,?)";
        const auto key = static_cast<std::int64_t>(row);
        values.insert(values.end(), {std::string{"a"}, key, key + 10, std::string{"tag"}});
    }
    require(sql.size() > 1024 && sql.size() <= 2048, "the 512-cell batch enters the extended size interval");
    const auto query_without_allocation = [&] {
        const test::AllocationFailure exhausted;
        return numbers.query(sql);
    };
    const auto cold = query_without_allocation();
    require(!cold && cold.error().code == ErrorCode::limit, "an unretained batch requires parser allocation");
    require(take(numbers.execute(sql, std::span{values})).affected_rows == rows, "the first batch executes");
    for (std::size_t cell = 0; cell < values.size(); cell += 4) {
        values[cell] = std::string{"b"};
    }
    require(take(numbers.execute(sql, std::span{values})).affected_rows == rows,
            "the second batch promotes exact syntax with different keys");
    const auto warm = query_without_allocation();
    require(!warm && warm.error().code == ErrorCode::invalid_argument,
            "the retained batch reaches the SELECT-only guard with no parser allocation");

    const auto wrong_type = words.execute(sql, std::span{values});
    require(!wrong_type && wrong_type.error().message == "value type does not match column v",
            "retained syntax binds against the current catalog");
    for (std::size_t cell = 2; cell < values.size(); cell += 4) {
        values[cell] = std::string{"word"};
    }
    require(take(words.execute(sql, std::span{values})).affected_rows == rows, "fresh TEXT bindings succeed");

    sql += ",(?,?,?,?)";
    const auto attempt_over_cap = words.execute(sql, std::span{values});
    const auto repeat_over_cap = words.execute(sql, std::span{values});
    const auto cold_over_cap = query_without_allocation();
    require(!attempt_over_cap && attempt_over_cap.error().message == "missing SQL parameter" &&
                !repeat_over_cap && repeat_over_cap.error().message == attempt_over_cap.error().message &&
                !cold_over_cap && cold_over_cap.error().code == ErrorCode::limit,
            "wider syntax above 512 leaves is parsed independently on each call");
    require(take(words.query("SELECT COUNT(*) FROM wide_batch")).rows.front().values ==
                std::vector<Value>{static_cast<std::int64_t>(rows)},
            "failed bindings leave the committed batch intact");
}

/// Check that a previously parsed statement cannot bypass the caller's current character locale.
void locale_sensitive_statement_syntax() {
    using namespace glifistore;

    class ThreadCtype {
      public:
        explicit ThreadCtype(const char* name) : locale_(newlocale(LC_CTYPE_MASK, name, nullptr)) {
            require(locale_ != nullptr, "native test character locale is available");
            previous_ = uselocale(locale_);
            if (!previous_) {
                freelocale(locale_);
                throw std::runtime_error("could not select the native test character locale");
            }
        }

        ThreadCtype(const ThreadCtype&) = delete;
        ThreadCtype& operator=(const ThreadCtype&) = delete;

        ~ThreadCtype() {
            static_cast<void>(uselocale(previous_));
            freelocale(locale_);
        }

      private:
        locale_t locale_;
        locale_t previous_;
    };

    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE locale_sample (id BIGINT)"));
    take(db.execute("INSERT INTO locale_sample VALUES (7)"));
    auto transaction = take(db.begin_transaction());
    std::string locale_sql = "SELECT";
    locale_sql.push_back(static_cast<char>(0xa0));
    locale_sql += "id FROM locale_sample";
    constexpr std::string_view text_sql = "SELECT 'caf\xc3\xa9' AS label FROM locale_sample";
    const std::vector<Value> accented{std::string{"caf\xc3\xa9"}};
    {
        const ThreadCtype utf8("C.UTF-8");
        require(take(db.query(locale_sql)).rows.front().values == std::vector<Value>{std::int64_t{7}} &&
                    take(transaction.query(locale_sql)).rows.front().values ==
                        std::vector<Value>{std::int64_t{7}},
                "repeated SQL is admitted by the native UTF-8 character classification");
    }
    {
        const ThreadCtype classic("C");
        const auto ordinary = sql::parse(locale_sql);
        const auto repeated = db.query(locale_sql);
        require(!ordinary && !repeated && repeated.error().code == ordinary.error().code &&
                    repeated.error().offset == ordinary.error().offset &&
                    repeated.error().message == ordinary.error().message &&
                    repeated.error().code == ErrorCode::syntax && repeated.error().offset == 6,
                "the same SQL bytes are reclassified after changing character locale");
        require(take(db.query(text_sql)).rows.front().values == accented,
                "UTF-8 bytes inside SQL quotes are admitted in the C locale");
    }
    {
        const ThreadCtype utf8("C.UTF-8");
        require(take(db.query(locale_sql)).rows.front().values == std::vector<Value>{std::int64_t{7}} &&
                    take(db.query(text_sql)).rows.front().values == accented,
                "switching back restores lexical admission and preserves quoted bytes");
    }
}

/// Checks CASE reports the first checked failure, including skipped bindings.
void sql_case_contract() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE choices (id BIGINT PRIMARY KEY, score BIGINT, label TEXT)"));
    take(database.execute("INSERT INTO choices VALUES (1,NULL,'a'), (2,7,'b'), (3,-1,'c')"));
    constexpr auto sql = "SELECT id, CASE WHEN score > 0 THEN 'positive' WHEN score IS NULL THEN 'missing' "
                         "ELSE 'other' END AS class, CASE label WHEN 'a' THEN id WHEN 'a' THEN 1 / 0 "
                         "WHEN 'b' THEN id * 10 END AS chosen FROM choices ORDER BY id";
    const auto verify = [&](const QueryResult& result, bool extra_row) {
        require(result.columns == std::vector<std::string>{"id", "class", "chosen"} &&
                    result.rows.size() == (extra_row ? 4U : 3U),
                "CASE rows preserve projected labels and cardinality");
        require(result.rows[0].values ==
                        std::vector<Value>{std::int64_t{1}, std::string{"missing"}, std::int64_t{1}} &&
                    result.rows[1].values ==
                        std::vector<Value>{std::int64_t{2}, std::string{"positive"}, std::int64_t{20}} &&
                    result.rows[2].values ==
                        std::vector<Value>{std::int64_t{3}, std::string{"other"}, std::monostate{}},
                "CASE handles UNKNOWN, first matching equality and omitted ELSE");
        if (extra_row) {
            require(result.rows[3].values ==
                        std::vector<Value>{std::int64_t{4}, std::string{"positive"}, std::int64_t{40}},
                    "CASE visits the mixed input snapshot");
        }
    };
    verify(take(database.query(sql)), false);
    auto pinned = take(database.begin_transaction());
    success(database.consolidate());
    take(database.execute("INSERT INTO choices VALUES (4,8,'b')"));
    verify(take(database.query(sql)), true);
    verify(take(pinned.query(sql)), false);
    success(database.consolidate());
    verify(take(database.query(sql)), true);

    const std::array<Value, 3> parameters{std::int64_t{9'007'199'254'740'993}, 9'007'199'254'740'992.0,
                                          std::int64_t{9'007'199'254'740'993}};
    const auto exact = take(database.query(
        "SELECT CASE ? WHEN ? THEN 1 WHEN ? THEN 2 WHEN 1 / 0 THEN 3 END FROM choices WHERE id = 1",
        parameters));
    require(exact.rows.front().values.front() == Value{std::int64_t{2}},
            "simple CASE compares exact mixed numerics and skips later keys");
    const auto lazy =
        take(database.query("SELECT CASE WHEN NULL THEN 1 / 0 WHEN FALSE THEN 1 / 0 ELSE score END, "
                            "CASE NULL WHEN NULL THEN 1 ELSE 2 END FROM choices WHERE id = 2"));
    require(lazy.rows.front().values == std::vector<Value>{std::int64_t{7}, std::int64_t{2}},
            "CASE skips rejected results and NULL equality never matches");
    require(take(database.query("SELECT COUNT(CASE WHEN score > 0 THEN score END) FROM choices"))
                    .rows.front()
                    .values.front() == Value{std::int64_t{2}},
            "CASE composes with the aggregate operand and group evaluator");

    const auto invalid = [&](std::string_view statement, std::string_view message) {
        const auto result = database.query(statement);
        require(!result && result.error().code == ErrorCode::invalid_argument &&
                    result.error().message == message,
                "CASE reports the first checked failure, including skipped bindings");
    };
    invalid("SELECT CASE WHEN 1 THEN 1 END FROM choices", "searched CASE WHEN requires BOOLEAN");
    invalid("SELECT CASE WHEN TRUE THEN 1 ELSE 'text' END FROM choices WHERE FALSE",
            "CASE results require a common scalar type");
    invalid("SELECT CASE WHEN TRUE THEN 1 ELSE missing END FROM choices", "unknown column: missing");
    invalid("SELECT CASE WHEN TRUE THEN 1 ELSE ? END FROM choices", "missing SQL parameter");
    invalid("SELECT CASE NULL WHEN 1 THEN 2 WHEN 'text' THEN 3 END FROM choices",
            "comparison requires compatible operand types");
    invalid("SELECT CASE 7 WHEN 1 / 0 THEN 0 WHEN 7 THEN 1 END FROM choices", "invalid BIGINT division");
    const auto failed_write =
        database.execute("UPDATE choices SET score = CASE WHEN id = 1 THEN 42 ELSE 1 / 0 END");
    require(!failed_write && failed_write.error().message == "invalid BIGINT division",
            "CASE reports an evaluated assignment error");
    require(take(database.query("SELECT score FROM choices WHERE id = 1")).rows.front().values.front() ==
                Value{std::monostate{}},
            "a rejected CASE assignment rolls back earlier rows in the statement");
}

/// Verify borrowed CASE operands, logical work and owned query results independently.
void sql_borrowed_case_contract() {
    using namespace glifistore;
    constexpr std::size_t row_count = 625;
    auto db = take(Database::open(":memory:", {.max_workers = 1}));
    take(db.execute("CREATE TABLE case_borrows (id BIGINT)"));
    std::string insert = "INSERT INTO case_borrows VALUES (0)";
    for (std::size_t ordinal = 1; ordinal < row_count; ++ordinal) {
        insert += ", (" + std::to_string(ordinal) + ")";
    }
    take(db.execute(insert));

    const std::array<Value, 2> text{std::string(4096, 'x'), std::string(4096, 'y')};
    constexpr std::string_view predicate =
        "SELECT COUNT(*) FROM case_borrows WHERE "
        "(CASE WHEN TRUE THEN CASE id WHEN 1 THEN ? ELSE ? END END) IS NOT NULL";
    const std::vector<Value> count{static_cast<std::int64_t>(row_count)};
    for (std::size_t pass = 0; pass < 2; ++pass) {
        const auto warmed = take(db.query(predicate, text));
        require(warmed.rows.size() == 1 && warmed.rows[0].values == count,
                "both selected parameter branches are present");
    }
    const auto bounded = [&] {
        const test::AllocationFailure exhausted{128};
        return db.query(predicate, text);
    }();
    require(bounded && bounded->rows.size() == 1 && bounded->rows[0].values == count,
            "nested CASE predicates borrow existing TEXT across repeated evaluation");

    const auto owned = [&] {
        std::array<Value, 1> parameter{std::string(4096, 'z')};
        return take(
            db.query("SELECT CASE WHEN TRUE THEN ? END FROM case_borrows FETCH FIRST ROW ONLY", parameter));
    }();
    require(owned.rows.size() == 1 && owned.rows[0].values == std::vector<Value>{std::string(4096, 'z')},
            "the projected value owns its TEXT after the parameter is released");
    const auto generated = take(db.query("SELECT COUNT(*) FROM case_borrows WHERE "
                                         "(CASE WHEN TRUE THEN id + 1 ELSE 1 / 0 END) > id"));
    require(generated.rows.size() == 1 && generated.rows[0].values == count,
            "a computed result uses scratch and a skipped arm has no runtime error");
    const auto failed = db.query("SELECT COUNT(*) FROM case_borrows WHERE "
                                 "(CASE WHEN id = 624 THEN 1 / 0 ELSE id + 1 END) > id");
    require(!failed && failed.error().message == "invalid BIGINT division",
            "a reached computed CASE failure retains its diagnostic");

    // Five predicate visits, one projection and 15,994 TEXT units per row use exactly 10 million steps.
    constexpr std::size_t width = 15'994 * 64;
    std::array<Value, 2> work{std::string(width, 'x'), std::string(width, 'y')};
    constexpr std::string_view work_sql =
        "SELECT id FROM case_borrows WHERE (CASE WHEN TRUE THEN ? END) <> ?";
    const auto admitted = take(db.query(work_sql, work));
    require(admitted.rows.size() == row_count, "a borrowed CASE comparison admits the exact work bound");
    std::get<std::string>(work[0]).append(64, 'x');
    std::get<std::string>(work[1]).append(64, 'y');
    const auto rejected = db.query(work_sql, work);
    require(!rejected && rejected.error().code == ErrorCode::limit &&
                rejected.error().message == "statement exceeds 10 million execution steps",
            "the borrowed comparison still charges the original TEXT prefix allowance");
}

/// Checks small LIKE results agree with the independent dynamic-programming oracle.
void sql_character_like_contract() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE patterns (id BIGINT PRIMARY KEY, label TEXT, mark BIGINT)"));
    take(database.execute("INSERT INTO patterns VALUES (1, 'ok', 0)"));
    const auto match = [&](std::string subject, std::string pattern) {
        const std::array<Value, 2> args{std::move(subject), std::move(pattern)};
        return database.query("SELECT ? LIKE ? FROM patterns WHERE id=1", args);
    };
    const auto with_escape = [&](Value subject, Value pattern, Value escape) {
        const std::array<Value, 3> args{std::move(subject), std::move(pattern), std::move(escape)};
        return database.query("SELECT ? LIKE ? ESCAPE ? FROM patterns WHERE id=1", args);
    };
    const auto cell = [](Result<QueryResult> result) {
        return take(std::move(result)).rows.front().values[0];
    };
    require(cell(match("", "")) == Value{true} && cell(match("", "%")) == Value{true} &&
                cell(match("", "_")) == Value{false} && cell(match("abc", "ABC%")) == Value{false},
            "LIKE honors empty subjects and patterns and compares literals case-sensitively");
    require(cell(match("ab", "ab%b")) == Value{false} && cell(match("ab", "a%%b")) == Value{true} &&
                cell(match("axb", "a_b")) == Value{true} && cell(match("ba", "a%")) == Value{false},
            "percent anchors cannot overlap and underscore consumes one character");
    require(cell(match("😀", "_")) == Value{true} && cell(match("é", "_")) == Value{true} &&
                cell(match("é", "_")) == Value{false} && cell(match("é", "__")) == Value{true},
            "underscore counts valid Unicode scalars, including four-byte scalars and combining marks");
    require(cell(match(std::string{"a\0b", 3}, "a_b")) == Value{true},
            "embedded zero is a character rather than a C string terminator");
    require(cell(with_escape(std::string{"!_%a"}, std::string{"!!!_!%a"}, std::string{"!"})) == Value{true} &&
                cell(with_escape(std::string{"a_b"}, std::string{"aé_b"}, std::string{"é"})) == Value{true} &&
                cell(with_escape(std::string{"%"}, std::string{"%%"}, std::string{"%"})) == Value{true},
            "ESCAPE quotes underscore, percent and itself, including when it is a multibyte scalar");
    const Value null_value;
    require(cell(with_escape(null_value, std::string{"!"}, std::string{"!"})) == null_value &&
                cell(with_escape(std::string{"text"}, std::string{"%"}, null_value)) == null_value &&
                cell(database.query("SELECT label NOT LIKE NULL FROM patterns WHERE id=1")) == null_value &&
                cell(database.query("SELECT label NOT LIKE 'O%' IS TRUE FROM patterns WHERE id=1")) ==
                    Value{true},
            "LIKE and NOT LIKE propagate NULL, with Boolean test precedence after the pattern");
    const auto rejected = [](const Result<QueryResult>& result, ErrorCode code) {
        require(!result && result.error().code == code, "unexpected LIKE rejection outcome");
    };
    rejected(with_escape(std::string{"a"}, std::string{"!a"}, std::string{"!"}), ErrorCode::invalid_argument);
    rejected(with_escape(std::string{"a"}, std::string{"!"}, std::string{"!"}), ErrorCode::invalid_argument);
    rejected(with_escape(std::string{"a"}, std::string{"a"}, std::string{}), ErrorCode::invalid_argument);
    rejected(with_escape(std::string{"a"}, std::string{"a"}, std::string{"éx"}), ErrorCode::invalid_argument);
    rejected(database.query("SELECT label LIKE 1 FROM patterns"), ErrorCode::invalid_argument);
    rejected(database.query("SELECT label LIKE '%' ESCAPE 1 FROM patterns"), ErrorCode::invalid_argument);
    for (const auto invalid :
         {std::string_view{"z\x80"}, std::string_view{"\xc0\xaf"}, std::string_view{"\xed\xa0\x80"},
          std::string_view{"\xf4\x90\x80\x80"}, std::string_view{"\xf0\x9f\x98"}}) {
        rejected(match(std::string{invalid}, "a"), ErrorCode::invalid_argument);
        rejected(match("", std::string{invalid}), ErrorCode::invalid_argument);
    }

    const auto enumerate = [](std::string_view letters) {
        std::vector<std::string> strings{""};
        std::size_t start = 0;
        for (std::size_t length = 1; length <= 3; ++length) {
            const auto stop = strings.size();
            for (; start < stop; ++start) {
                for (const auto letter : letters) {
                    strings.push_back(strings[start] + letter);
                }
            }
        }
        return strings;
    };
    const auto subjects = enumerate("ab");
    for (const auto& pattern : enumerate("ab%_")) {
        for (const auto& subject : subjects) {
            std::array<std::array<bool, 4>, 4> matches{};
            matches[0][0] = true;
            for (std::size_t atom = 1; atom <= pattern.size(); ++atom) {
                for (std::size_t offset = 0; offset <= subject.size(); ++offset) {
                    const auto symbol = pattern[atom - 1];
                    matches[atom][offset] =
                        symbol == '%'
                            ? matches[atom - 1][offset] || (offset != 0 && matches[atom][offset - 1])
                            : offset != 0 && matches[atom - 1][offset - 1] &&
                                  (symbol == '_' || subject[offset - 1] == symbol);
                }
            }
            require(cell(match(subject, pattern)) == Value{matches[pattern.size()][subject.size()]},
                    "small LIKE results agree with the independent dynamic-programming oracle");
        }
    }
    const auto literal = std::string(4096, 'a') + "b";
    require(cell(match(std::string(50'000, 'a'), "%" + literal + "%")) == Value{false},
            "unanchored literal search remains bounded on repeated prefixes");
    const auto head = std::string(64, 'x');
    const auto tail = std::string(64, 'y');
    const auto pattern = "%" + head + "_!" + tail + "%";
    require(cell(match("noise" + head + "é!" + tail + "noise", pattern)) == Value{true} &&
                cell(match("noise" + head + "é?" + tail + "noise", pattern)) == Value{false},
            "mixed matching crosses mask words and accepts multibyte single-character wildcards");
    rejected(match(std::string(400'000, 'x'), "%" + std::string(2048, 'x') + "_z%"), ErrorCode::limit);

    take(database.execute("INSERT INTO patterns VALUES (2, ?, 0)", std::string{"z\x80"}));
    success(database.consolidate());
    rejected(database.execute("UPDATE patterns SET mark=1 WHERE label LIKE '%'"),
             ErrorCode::invalid_argument);
    const auto marks = take(database.query("SELECT mark FROM patterns ORDER BY mark"));
    require(marks.rows.size() == 2 && marks.rows[0].values[0] == Value{std::int64_t{0}} &&
                marks.rows[1].values[0] == Value{std::int64_t{0}},
            "malformed consolidated character input rejects the whole UPDATE and remains stored");
    require(cell(database.query("SELECT label LIKE 'o%' FROM patterns WHERE id=1")) == Value{true},
            "a bounded LIKE predicate reads a consolidated value");
}

/// Check whole-term membership, admission and statement rollback for malformed text.
void sql_fulltext_contract() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(
        database.execute("CREATE TABLE documents (id BIGINT PRIMARY KEY, fulltext_match TEXT, mark BIGINT)"));
    take(database.execute("INSERT INTO documents VALUES (1, 'PANE fresco, caffè', 0), "
                          "(2, 'caffè panettone', 0), (3, NULL, 0), (4, 'caffè—pane', 0)"));
    const auto verify_matches = [&] {
        const auto result = take(
            database.query("SELECT id, FULLTEXT_MATCH(fulltext_match, ?) AS hit FROM documents ORDER BY id",
                           std::array<Value, 1>{std::string("caffè paNe pane")}));
        require(result.rows.size() == 4 && result.rows[0].values[1] == Value{true} &&
                    result.rows[1].values[1] == Value{false} && result.rows[2].values[1] == Value{} &&
                    result.rows[3].values[1] == Value{true},
                "unordered whole terms retain boundaries, accents, punctuation and SQL NULL");
        const auto count = take(database.query(
            "SELECT COUNT(*) FROM documents WHERE NOT FULLTEXT_MATCH(fulltext_match, 'caffè PANE')"));
        require(count.rows.front().values.front() == Value{std::int64_t{1}},
                "full-text filtering handles negation and excludes unknown");
    };
    verify_matches();
    success(database.consolidate());
    verify_matches();
    const auto matches = [&](const Value& document, const Value& query) {
        return database.query("SELECT FULLTEXT_MATCH(?, ?) FROM documents WHERE id=1",
                              std::array{document, query});
    };
    const auto check = [&](const Value& document, const Value& query, const Value& expected) {
        require(take(matches(document, query)).rows.front().values.front() == expected,
                "full-text term membership result");
    };
    std::string query;
    for (std::size_t term = 32; term != 0; --term) {
        query += " " + std::to_string(term);
    }
    check(query, query + " 1", true);
    const auto cap = matches(query, query + " 0");
    require(!cap && cap.error().code == ErrorCode::limit, "full-text distinct term cap");
    check(std::string(1024, 'a'), std::string(1024, 'A'), true);
    check(std::string{'a', '\0', 'b'}, std::string("b a"), true);
    check(std::string("caffè"), std::string("caffe"), false);
    check(std::string("CAFÈ"), std::string("cafè"), false);
    check(std::string{}, std::string("term"), false);
    check(std::string("term"), std::string("!%_"), false);
    const std::string invalid{"abc \xff", 5};
    check(Value{}, std::string(1025, 'x'), Value{});
    check(invalid, Value{}, Value{});
    const auto size = matches(invalid, std::string(1025, 'x'));
    const auto trailing = matches(invalid, std::string("abc"));
    const auto empty_query = matches(invalid, std::string{});
    const auto bad_query = matches(std::string{}, invalid);
    require(!size && size.error().code == ErrorCode::limit && !trailing && !bad_query && !empty_query &&
                trailing.error().message == "FULLTEXT_MATCH requires valid UTF-8" &&
                bad_query.error().message == trailing.error().message &&
                empty_query.error().message == trailing.error().message,
            "query admission precedes full subject validation, including a decided result");
    const auto bad_type = database.query("SELECT FULLTEXT_MATCH(NULL, id) FROM documents WHERE id=0");
    require(!bad_type && bad_type.error().message == "FULLTEXT_MATCH requires TEXT operands",
            "type admission precedes an empty result");
    take(database.execute("INSERT INTO documents VALUES (5, ?, 0)", invalid));
    const auto rejected =
        database.execute("UPDATE documents SET mark=1 WHERE FULLTEXT_MATCH(fulltext_match, 'pane')");
    const auto marks = take(database.query("SELECT SUM(mark) FROM documents"));
    require(!rejected && rejected.error().code == ErrorCode::invalid_argument &&
                marks.rows.front().values.front() == Value{std::int64_t{0}},
            "a rejected full-text mutation discards its candidate updates");
}

/// Check whole-string syntax, cached evaluation and atomic rejection of SIMILAR TO.
void sql_similar_contract() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE patterns (id BIGINT PRIMARY KEY, label TEXT, mark BIGINT)"));
    take(database.execute("INSERT INTO patterns VALUES (1, 'abab', 0), (2, 'éλ', 0), (3, NULL, 0), "
                          "(4, 'xab', 0), (5, 'abéμ', 0)"));
    const std::array<Value, 1> pattern{std::string{"(ab|é[λ-μ])+"}};
    const auto selected =
        take(database.query("SELECT id FROM patterns WHERE label SIMILAR TO ? ORDER BY id", pattern));
    require(selected.rows.size() == 3 && selected.rows[0].values[0] == Value{std::int64_t{1}} &&
                selected.rows[1].values[0] == Value{std::int64_t{2}} &&
                selected.rows[2].values[0] == Value{std::int64_t{5}},
            "cached SIMILAR TO honors whole-string anchors, ranges and NULLs");
    const auto matches = take(
        database.query("SELECT '' SIMILAR TO '(a|b)*', 'b' SIMILAR TO '[a-c^b]', 'λ' SIMILAR TO '[^a-z]', "
                       "'a.' SIMILAR TO 'a.', 'ab' SIMILAR TO 'a.', 'a|' SIMILAR TO 'aé|' ESCAPE 'é', "
                       "'éλx' NOT SIMILAR TO 'é_%', 'x-y' SIMILAR TO 'x~-y' ESCAPE '~', "
                       "'aaa' SIMILAR TO '(a?)+', NULL SIMILAR TO 'x{2}', '' SIMILAR TO '' "
                       "FROM patterns WHERE id=1"));
    require(matches.rows[0].values == std::vector<Value>{true, false, true, true, false, true, false, true,
                                                         true, std::monostate{}, true},
            "SIMILAR TO preserves Unicode, escapes, nullable fragments and SQL pattern punctuation");
    std::string choices = "(b";
    for (std::size_t position = 1; position < 63; ++position) {
        choices += "|b";
    }
    choices += "|_)";
    const std::string ranges = "[" + std::string(63, 'a') + "λ]";
    const std::array<Value, 6> boundaries{std::string{"x"}, choices,          std::string{"λ"},
                                          choices,          std::string{"λ"}, ranges};
    const auto indexed = take(database.query(
        "SELECT ? SIMILAR TO ?, ? SIMILAR TO ?, ? SIMILAR TO ? FROM patterns WHERE id=1", boundaries));
    require(indexed.rows[0].values == std::vector<Value>{true, true, true},
            "SIMILAR TO preserves the highest wildcard bit and maximum enumeration offset");
    const auto unsupported = database.query("SELECT 'aa' SIMILAR TO 'a{2}' FROM patterns WHERE id=1");
    const auto invalid = database.query("SELECT 'a' SIMILAR TO 'a||' FROM patterns WHERE id=1");
    const auto escape = database.query("SELECT 'a' SIMILAR TO 'a' ESCAPE '' FROM patterns WHERE id=1");
    const auto typed = database.query("SELECT id SIMILAR TO '%' FROM patterns WHERE id=1");
    require(!unsupported && unsupported.error().code == ErrorCode::unsupported && !invalid && !escape &&
                !typed && typed.error().message == "SIMILAR TO requires TEXT operands",
            "SIMILAR TO distinguishes unsupported syntax from invalid pattern and type diagnostics");
    const std::array<Value, 2> excessive{std::string(65, 'a'), "(" + std::string(65, 'a') + ")"};
    const auto capped = database.query("SELECT ? SIMILAR TO ? FROM patterns WHERE id=1", excessive);
    require(!capped && capped.error().code == ErrorCode::limit, "SIMILAR TO caps general pattern positions");
    success(database.consolidate());
    take(database.execute("INSERT INTO patterns VALUES (6, ?, 0)", std::string("ab\xff", 3)));
    const auto rejected = database.execute("UPDATE patterns SET mark=1 WHERE label SIMILAR TO '(ab)+'");
    require(!rejected && rejected.error().message == "SIMILAR TO requires valid UTF-8" &&
                take(database.query("SELECT mark FROM patterns WHERE id=1")).rows[0].values[0] ==
                    Value{std::int64_t{0}},
            "full subject validation rejects a private mutation with an invalid suffix");
}

/// Compare prepared character predicates with the ordinary row-sourced escape path.
void sql_constant_escape_scan_contract() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE escaped (id BIGINT PRIMARY KEY, label TEXT, quote TEXT)"));
    take(database.execute("INSERT INTO escaped VALUES (1, NULL, 'é'), (2, 'a_b', 'é'), (3, 'axb', 'é'), "
                          "(4, 'a|b', 'é')"));
    const auto equal_count = [&](std::string_view expression, std::string_view pattern, std::int64_t count) {
        const auto with = "SELECT COUNT(*) FROM escaped WHERE label " + std::string(expression);
        const std::array<Value, 2> constants{std::string(pattern), std::string("é")};
        const auto cached = take(database.query(with + " ? ESCAPE ?", constants));
        const auto ordinary = take(database.query(with + " ? ESCAPE quote", std::span{constants}.first(1)));
        require(cached.rows.front().values == std::vector<Value>{count} &&
                    cached.rows.front().values == ordinary.rows.front().values,
                "constant and row-sourced escapes select identical rows");
    };
    const auto verify_matches = [&] {
        equal_count("LIKE", "aé_b", 1);
        equal_count("NOT LIKE", "aé_b", 2);
        equal_count("SIMILAR TO", "(aé_b|aé|b)", 2);
        equal_count("NOT SIMILAR TO", "(aé_b|aé|b)", 1);
        equal_count("LIKE", "a_b", 3);
    };
    verify_matches();
    success(database.consolidate());
    verify_matches();
    require(take(database.query("SELECT id FROM escaped WHERE label LIKE 'a!_b' ESCAPE '!'"))
                    .rows.front()
                    .values == std::vector<Value>{std::int64_t{2}},
            "literal escape and new parameter bindings prepare independently");
    take(database.execute("CREATE TABLE unseen (label TEXT)"));
    take(database.execute("INSERT INTO unseen VALUES (NULL)"));
    require(
        take(database.query("SELECT label FROM unseen WHERE label SIMILAR TO '{' ESCAPE 'xx'"))
                .rows.empty() &&
            take(database.query("SELECT label FROM escaped WHERE label LIKE '%!' ESCAPE NULL")).rows.empty(),
        "a NULL subject or escape suppresses later character validation");
    take(database.execute("INSERT INTO escaped VALUES (5, ?, 'é')", std::string("\xff")));
    require(take(database.query("SELECT id FROM escaped WHERE label SIMILAR TO 'aé_b' ESCAPE 'é' "
                                "FETCH FIRST ROW ONLY"))
                    .rows.front()
                    .values == std::vector<Value>{std::int64_t{2}},
            "a bounded scan skips character validation for unvisited rows");
    const auto escape_error = database.query("SELECT id FROM escaped WHERE label SIMILAR TO '{' ESCAPE 'xx'");
    const auto pattern_error = database.query("SELECT id FROM escaped WHERE label LIKE 'aé' ESCAPE 'é'");
    const auto subject_error = database.query("SELECT id FROM escaped WHERE label LIKE 'aé_b' ESCAPE 'é'");
    require(!escape_error &&
                escape_error.error().message == "SIMILAR TO ESCAPE requires exactly one character" &&
                !pattern_error &&
                pattern_error.error().message == "LIKE pattern ends with its escape character" &&
                !subject_error && subject_error.error().message == "LIKE requires valid UTF-8",
            "lazy preparation preserves the escape, pattern and later subject diagnostics");

    take(database.execute("CREATE TABLE escape_work (label TEXT, quote TEXT)"));
    take(database.execute("INSERT INTO escape_work VALUES (?, 'é'), (?, 'é')", std::string(75'754, 'a'),
                          std::string(75'755, 'a')));
    std::string pattern = "(a";
    for (std::size_t position = 1; position < 64; ++position) {
        pattern += "|b";
    }
    pattern += ")*";
    const std::array<Value, 1> parameters{std::move(pattern)};
    // Each row charges 200 preparation and leaf visits and 66 units per subject byte.
    // The aggregate, unary and binary nodes, and literal fill the remaining six units.
    for (const auto* quote : {"'é'", "quote"}) {
        const auto where = std::string(" FROM escape_work WHERE label SIMILAR TO ? ESCAPE ") + quote;
        const auto complete = take(database.query("SELECT +COUNT(*) + 0" + where, parameters));
        const auto exhausted = database.query("SELECT +COUNT(*) + 0, 0" + where, parameters);
        require(complete.rows.front().values == std::vector<Value>{std::int64_t{2}} && !exhausted &&
                    exhausted.error().code == ErrorCode::limit,
                "preparation replay and the ordinary path agree at the exact work boundary");
    }
}

/// Checks a bounded DISTINCT prefix stops after its first representative.
void select_distinct_quantifier() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE copies (id BIGINT PRIMARY KEY, n BIGINT, text_value TEXT, "
                          "real_value DOUBLE PRECISION) STORAGE HYBRID"));
    take(database.execute("INSERT INTO copies VALUES (1, 3, 'a', ?), (2, 3, 'a', ?), (3, 1, 'a', 1.0), "
                          "(4, NULL, NULL, NULL), (5, 1, 'b', 1.0), (6, NULL, NULL, NULL)",
                          -0.0, 0.0));
    const auto first_cells = [](const QueryResult& result) {
        std::vector<Value> values;
        values.reserve(result.rows.size());
        for (const auto& row : result.rows) {
            values.push_back(row.values.front());
        }
        return values;
    };
    const auto distinct = "SELECT DISTINCT n AS value FROM copies";
    const std::vector<Value> representatives{std::int64_t{3}, std::int64_t{1}, std::monostate{}};
    require(first_cells(take(database.query(distinct))) == representatives,
            "DISTINCT retains the first representative and treats NULLs as equivalent");
    require(take(database.query("SELECT ALL n FROM copies")).rows.size() == 6,
            "explicit ALL retains duplicate and null rows");
    require(take(database.query("SELECT DISTINCT n, text_value FROM copies")).rows.size() == 4,
            "DISTINCT compares the complete projection");
    require(take(database.query("SELECT DISTINCT * FROM copies")).rows.size() == 6,
            "DISTINCT star sees all columns including the unique key");
    const auto real = take(database.query("SELECT DISTINCT real_value FROM copies"));
    require(real.rows.size() == 3 &&
                std::bit_cast<std::uint64_t>(std::get<double>(real.rows.front().values.front())) ==
                    std::bit_cast<std::uint64_t>(-0.0),
            "signed zero has one identity and retains the first value's bits");
    require(first_cells(take(database.query("SELECT DISTINCT n FROM copies OFFSET 1 ROW "
                                            "FETCH FIRST 2 ROWS ONLY"))) ==
                std::vector<Value>{std::int64_t{1}, std::monostate{}},
            "streaming windows count distinct rows");
    require(first_cells(take(database.query("SELECT DISTINCT n AS value FROM copies ORDER BY value "
                                            "DESC NULLS FIRST OFFSET 1 ROW FETCH NEXT ROW ONLY"))) ==
                std::vector<Value>{std::int64_t{3}},
            "ordered windows sort only unique representatives");
    require(take(database.query("SELECT DISTINCT n FROM copies WHERE id = 1 OFFSET 1 ROW")).rows.empty(),
            "point lookup cannot skip DISTINCT projection or retain an offset row");
    require(first_cells(take(database.query("SELECT DISTINCT COUNT(*) AS n FROM copies "
                                            "GROUP BY n HAVING COUNT(*) > 1"))) ==
                std::vector<Value>{std::int64_t{2}},
            "distinct grouped projections follow HAVING");
    auto skipped =
        database.query("SELECT DISTINCT 9 / (id - 1) FROM copies OFFSET 1 ROW FETCH FIRST ROW ONLY");
    require(!skipped && skipped.error().code == ErrorCode::invalid_argument,
            "distinct offset cannot hide an error while deciding the first identity");
    require(first_cells(take(database.query("SELECT ALL 9 / (id - 1) FROM copies OFFSET 1 ROW "
                                            "FETCH FIRST ROW ONLY"))) == std::vector<Value>{std::int64_t{9}},
            "explicit ALL retains the preceding streaming projection schedule");
    require(
        take(database.query("SELECT DISTINCT 9 / (id - 1) FROM copies FETCH FIRST 0 ROWS ONLY")).rows.empty(),
        "zero DISTINCT fetch skips candidate evaluation");

    success(database.consolidate());
    auto old = take(database.begin_transaction());
    take(database.execute("INSERT INTO copies VALUES (7, 3, 'a', 0.0), (8, 8, 'a', 8.0)"));
    require(first_cells(take(old.query(distinct))) == representatives,
            "a pinned snapshot reads its original distinct rows");
    const std::vector<Value> with_new{std::int64_t{3}, std::int64_t{1}, std::monostate{}, std::int64_t{8}};
    require(first_cells(take(database.query(distinct))) == with_new,
            "mixed layout resolves shared identities");
    success(database.consolidate());
    require(first_cells(take(database.query(distinct))) == with_new, "consolidation retains distinct rows");

    take(database.execute("CREATE TABLE distinct_work (id BIGINT NOT NULL)"));
    std::string insert = "INSERT INTO distinct_work VALUES (1)";
    for (std::size_t id = 2; id <= 384; ++id) {
        insert += ",(" + std::to_string(id) + ")";
    }
    take(database.execute(insert));
    const std::array<Value, 1> wide{std::string(1024 * 1024, 'x')};
    const auto capped = database.query("SELECT DISTINCT ? FROM distinct_work", wide);
    require(!capped && capped.error().code == ErrorCode::limit,
            "duplicate TEXT comparisons draw from the statement work allowance");
    require(
        take(database.query("SELECT DISTINCT ? FROM distinct_work FETCH FIRST ROW ONLY", wide)).rows.size() ==
            1,
        "a bounded DISTINCT prefix stops after its first representative");
    const auto packed = take(database.query("SELECT DISTINCT id, id AS copied FROM distinct_work "
                                            "ORDER BY id DESC FETCH FIRST ROW ONLY"));
    require(packed.rows.size() == 1 &&
                packed.rows.front().values == std::vector<Value>{std::int64_t{384}, std::int64_t{384}},
            "packed fallback keeps separate values for repeated projected ordinals");

    std::string text(4096, 'v');
    text[512] = '\0';
    take(database.execute("CREATE TABLE distinct_text (payload TEXT) STORAGE HYBRID"));
    take(database.execute("INSERT INTO distinct_text VALUES (?), (?)", text, text));
    success(database.consolidate());
    take(database.execute("INSERT INTO distinct_text VALUES (?), (NULL)", text));
    const auto borrowed = take(database.query("SELECT DISTINCT payload AS p, payload AS q FROM distinct_text "
                                              "ORDER BY p NULLS LAST"));
    const auto owning =
        take(database.query("SELECT DISTINCT CASE WHEN TRUE THEN payload ELSE NULL END AS p, payload AS q "
                            "FROM distinct_text ORDER BY p NULLS LAST"));
    take(database.execute("DELETE FROM distinct_text"));
    require(borrowed.columns == owning.columns && borrowed.rows.size() == 2 &&
                std::ranges::equal(borrowed.rows, owning.rows, {}, &Row::values, &Row::values) &&
                borrowed.rows.front().values == std::vector<Value>{text, text} &&
                borrowed.rows.back().values == std::vector<Value>{std::monostate{}, std::monostate{}},
            "borrowed DISTINCT retains independent binary TEXT and NULLs across base and delta");

    take(database.execute("CREATE TABLE distinct_dense (id BIGINT PRIMARY KEY, b BIGINT NOT NULL, "
                          "c BIGINT NOT NULL)"));
    take(database.execute("INSERT INTO distinct_dense VALUES (1, 1, 2), (2, 3, 2), (3, 1, 2)"));
    success(database.consolidate());
    const auto dense = take(database.query("SELECT DISTINCT b, c FROM distinct_dense ORDER BY b, c"));
    require(dense.rows.size() == 2 &&
                dense.rows.front().values == std::vector<Value>{std::int64_t{1}, std::int64_t{2}} &&
                dense.rows.back().values == std::vector<Value>{std::int64_t{3}, std::int64_t{2}},
            "borrowed DISTINCT keeps a separate value for each projected compact column");
}

/// Checks that invalid scope rejects before SELECT execution.
void select_relation_scope(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "scoped.gsdb";
    {
        auto database = take(Database::open(path, DatabaseOptions{.max_workers = 2}));
        take(database.execute("CREATE TABLE scoped (id INTEGER PRIMARY KEY, category TEXT, score BIGINT, "
                              "\"literal.dot\" BIGINT) STORAGE HYBRID"));
        take(database.execute("INSERT INTO scoped VALUES (1, 'b', 10, 100), (2, 'a', 20, 200), "
                              "(3, 'b', 30, 300)"));
        const auto point = "SELECT q.id FROM scoped AS q WHERE q.id = ?";
        const std::array<Value, 1> present{std::int64_t{2}};
        const auto one = take(database.query(point, present));
        require(one.columns == std::vector<std::string>{"id"} && one.rows.size() == 1 &&
                    one.rows[0].values == std::vector<Value>{std::int64_t{2}},
                "qualified point and unmodified labels");
        const auto stars = take(database.query("SELECT \"Q.1\".* FROM scoped \"Q.1\" WHERE \"Q.1\".id = 1"));
        require(stars.columns == std::vector<std::string>{"id", "category", "score", "literal.dot"} &&
                    stars.rows.size() == 1 &&
                    stars.rows.front().values == std::vector<Value>{std::int64_t{1}, std::string{"b"},
                                                                    std::int64_t{10}, std::int64_t{100}},
                "qualified star preserves schema order and quoted alias spelling");
        require(take(database.query("SELECT scoped.\"literal.dot\" FROM scoped WHERE scoped.id=3"))
                        .rows.front()
                        .values == std::vector<Value>{std::int64_t{300}},
                "a quoted dotted column remains one column name");
        const auto grouped =
            take(database.query("SELECT s.category AS label, MAX(s.score) AS high FROM scoped s "
                                "GROUP BY s.category HAVING COUNT(*) >= 1 ORDER BY s.category"));
        require(grouped.rows.size() == 2 &&
                    grouped.rows[0].values == std::vector<Value>{std::string{"a"}, std::int64_t{20}} &&
                    grouped.rows[1].values == std::vector<Value>{std::string{"b"}, std::int64_t{30}},
                "qualified sort uses the projected source column, even under an output alias");
        const auto duplicate =
            take(database.query("SELECT DISTINCT s.id AS first_id, s.id AS second_id FROM scoped s "
                                "ORDER BY s.id DESC OFFSET 1 ROW FETCH FIRST ROW ONLY"));
        require(duplicate.rows.size() == 1 &&
                    duplicate.rows.front().values == std::vector<Value>{std::int64_t{2}, std::int64_t{2}},
                "qualified sort has one identity even when the source column is projected twice");
        for (const auto* sql :
             {"SELECT scoped.id FROM scoped s", "SELECT non_scope.* FROM scoped",
              "SELECT id FROM scoped s WHERE other.id = 1 FETCH FIRST 0 ROWS ONLY",
              "SELECT id FROM scoped AS \"S\" WHERE s.id = 1", "SELECT s.id FROM scoped s GROUP BY other.id",
              "SELECT id, COUNT(*) FROM scoped s GROUP BY id, s.id",
              "SELECT COUNT(*) FROM scoped s HAVING COUNT(other.id) > 0",
              "SELECT id AS label FROM scoped s ORDER BY s.label",
              "SELECT id FROM scoped s ORDER BY s.category", "SELECT s.* AS label FROM scoped s"}) {
            const auto invalid = database.query(sql);
            require(!invalid && invalid.error().code == ErrorCode::invalid_argument,
                    "invalid scope rejects before SELECT execution");
        }
        success(database.consolidate());
        auto old = take(database.begin_transaction());
        take(database.execute("INSERT INTO scoped VALUES (4, 'c', 40, 400)"));
        const std::array<Value, 1> newer{std::int64_t{4}};
        require(take(old.query(point, newer)).rows.empty() &&
                    take(database.query(point, newer)).rows.size() == 1,
                "the alias borrows the right table generation on a cached parse");
        success(database.consolidate());
        require(take(database.query(point, newer)).rows.front().values == std::vector<Value>{std::int64_t{4}},
                "qualified point retains its consolidated storage path");
    }
    auto reopened = take(Database::open(path));
    require(take(reopened.query("SELECT rela.id FROM scoped rela ORDER BY rela.id")).rows.size() == 4,
            "reopened source scope uses the original catalog name");
}

/// Check ranking against explicit partition, peer, grouping and encounter-order oracles.
void select_ranking_functions() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE scores(id BIGINT, bucket TEXT, score BIGINT)"));
    take(database.execute("INSERT INTO scores VALUES (1,'a',7),(2,NULL,3),(3,'a',NULL),"
                          "(4,'a',7),(5,NULL,5),(6,'a',2)"));
    const auto verify = [&] {
        const auto result = take(database.query(
            "SELECT id,ROW_NUMBER() OVER (PARTITION BY s.bucket ORDER BY score DESC NULLS FIRST),"
            "RANK() OVER (PARTITION BY bucket ORDER BY score DESC NULLS FIRST),"
            "DENSE_RANK() OVER (PARTITION BY bucket ORDER BY score DESC NULLS FIRST),"
            "ROW_NUMBER() OVER (ORDER BY score ASC NULLS LAST,id DESC) FROM scores s"));
        constexpr std::array<std::array<std::int64_t, 5>, 6> expected{{{1, 2, 2, 2, 5},
                                                                       {2, 2, 2, 2, 2},
                                                                       {3, 1, 1, 1, 6},
                                                                       {4, 3, 2, 2, 4},
                                                                       {5, 1, 1, 1, 3},
                                                                       {6, 4, 4, 3, 1}}};
        require(result.rows.size() == expected.size(), "ranking preserves every input row");
        for (std::size_t row = 0; row < expected.size(); ++row) {
            require(result.rows[row].values.size() == expected[row].size(), "ranking width");
            for (std::size_t column = 0; column < expected[row].size(); ++column) {
                require(std::get<std::int64_t>(result.rows[row].values[column]) == expected[row][column],
                        "ranking honors NULL placement, peer ties, gaps, resets and independent windows");
            }
        }
    };
    verify();
    success(database.consolidate());
    verify();
    const auto grouped =
        take(database.query("SELECT bucket,COUNT(*),ROW_NUMBER() OVER(ORDER BY bucket NULLS FIRST)+5 AS n "
                            "FROM scores WHERE id<>4 GROUP BY bucket HAVING COUNT(*)>=2 ORDER BY n"));
    require(grouped.rows.size() == 2 &&
                grouped.rows[0].values == std::vector<Value>{Value{}, std::int64_t{2}, std::int64_t{6}} &&
                grouped.rows[1].values ==
                    std::vector<Value>{std::string{"a"}, std::int64_t{3}, std::int64_t{7}},
            "window expressions read surviving groups and retain their members for aggregate projection");
    const auto distinct = take(database.query(
        "SELECT DISTINCT RANK() OVER(PARTITION BY bucket ORDER BY score DESC NULLS FIRST) AS r "
        "FROM scores WHERE id<>2 ORDER BY r OFFSET 1 ROW FETCH FIRST 2 ROWS ONLY"));
    require(distinct.rows.size() == 2 && std::get<std::int64_t>(distinct.rows[0].values[0]) == 2 &&
                std::get<std::int64_t>(distinct.rows[1].values[0]) == 4,
            "rank sees qualifying rows before DISTINCT and post-window slicing");
    const auto offset = take(database.query(
        "SELECT ROW_NUMBER() OVER() FROM scores WHERE id>2 OFFSET 2 ROWS FETCH FIRST ROW ONLY"));
    require(offset.rows.size() == 1 && std::get<std::int64_t>(offset.rows.front().values[0]) == 3,
            "unordered row number uses filtered encounter order before OFFSET");
    const auto empty = take(database.query("SELECT ROW_NUMBER() OVER() FROM scores WHERE FALSE"));
    require(empty.rows.empty(), "empty window has no rows");
    for (const auto* invalid :
         {"SELECT RANK() OVER() FROM scores", "SELECT DENSE_RANK() OVER(PARTITION BY bucket) FROM scores",
          "SELECT RANK() OVER(ORDER BY missing) FROM scores FETCH FIRST 0 ROWS ONLY",
          "SELECT ROW_NUMBER() OVER(ORDER BY other.id) FROM scores",
          "SELECT id FROM scores WHERE ROW_NUMBER() OVER()=1",
          "SELECT COUNT(ROW_NUMBER() OVER()) FROM scores",
          "SELECT bucket FROM scores GROUP BY bucket HAVING RANK() OVER(ORDER BY bucket)>0",
          "SELECT ROW_NUMBER() OVER(ORDER BY score) FROM scores GROUP BY bucket"}) {
        const auto rejected = database.query(invalid);
        require(!rejected && rejected.error().code == ErrorCode::invalid_argument,
                "invalid window scope or shape rejected during binding");
    }
    const auto mutation = database.execute("UPDATE scores SET score=ROW_NUMBER() OVER()");
    require(!mutation && mutation.error().code == ErrorCode::invalid_argument,
            "window in an UPDATE cannot mutate rows");
    take(database.execute("CREATE TABLE peers(k BIGINT)"));
    std::string fixture = "INSERT INTO peers VALUES (1)";
    for (std::size_t row = 1; row < 1024; ++row) {
        fixture += ",(1)";
    }
    take(database.execute(fixture));
    std::string expensive = "SELECT RANK() OVER(ORDER BY k";
    for (std::size_t key = 1; key < 10000; ++key) {
        expensive += ",k";
    }
    expensive += ") FROM peers";
    const auto exhausted = database.query(expensive);
    require(!exhausted && exhausted.error().code == ErrorCode::limit,
            "window accounts for every key examined in an all-peers sort");
    require(take(database.query("SELECT COUNT(*) FROM peers")).rows.front().values ==
                std::vector<Value>{std::int64_t{1024}},
            "window work rejection retains catalog rows");
}

/// Exercise nested result cardinality, name scope, lazy demand, exact comparisons and reuse.
void select_subquery_contract() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:"));
    take(db.execute("CREATE TABLE outer_rows (v BIGINT)"));
    take(db.execute("INSERT INTO outer_rows VALUES (1)"));
    take(db.execute("CREATE TABLE members (k BIGINT, tag TEXT)"));
    take(db.execute("INSERT INTO members VALUES (NULL,'x'), (7,'x'), (7,'x'), (9007199254740993,'x')"));
    const auto one = [&](std::string_view sql, const std::vector<Value>& expected) {
        const auto result = take(db.query(sql));
        require(result.rows.size() == 1 && result.rows.front().values == expected, sql);
    };
    one("SELECT 7 IN (SELECT k FROM members), 8 NOT IN (SELECT k FROM members), "
        "NULL IN (SELECT k FROM members WHERE FALSE), NULL NOT IN (SELECT k FROM members WHERE FALSE), "
        "9007199254740992.0 IN (SELECT k FROM members WHERE k IS NOT NULL) FROM outer_rows",
        {true, std::monostate{}, false, true, false});
    one("SELECT (SELECT k FROM members WHERE FALSE), "
        "(SELECT DISTINCT k FROM members WHERE k = 7), "
        "(SELECT k FROM members ORDER BY k DESC FETCH FIRST ROW ONLY), "
        "CASE WHEN TRUE THEN v ELSE (SELECT 1 / 0 FROM members) END FROM outer_rows",
        {std::monostate{}, std::int64_t{7}, std::int64_t{9007199254740993}, std::int64_t{1}});
    one("SELECT EXISTS (SELECT 1 / 0, tag FROM members), "
        "EXISTS (SELECT COUNT(*) FROM members WHERE FALSE), "
        "EXISTS (SELECT k FROM members GROUP BY k HAVING COUNT(*) > 2), "
        "EXISTS (SELECT DISTINCT tag FROM members OFFSET 1 ROW), "
        "EXISTS (SELECT DISTINCT k FROM members OFFSET 2 ROWS), "
        "EXISTS (SELECT k FROM members FETCH FIRST 0 ROWS ONLY), "
        "EXISTS (SELECT 1 / 0 AS bad FROM members ORDER BY bad OFFSET 1 ROW) FROM outer_rows",
        {true, true, false, false, true, false, true});
    for (const auto* sql :
         {"SELECT (SELECT k, tag FROM members WHERE FALSE) FROM outer_rows",
          "SELECT 2 IN (SELECT tag FROM members WHERE FALSE) FROM outer_rows",
          "SELECT EXISTS (SELECT o.v FROM members) FROM outer_rows o",
          "SELECT CASE WHEN TRUE THEN 1 ELSE (SELECT missing FROM members) END FROM outer_rows"}) {
        const auto result = db.query(sql);
        require(!result && result.error().code == ErrorCode::invalid_argument, sql);
    }
    const auto multiple = db.query("SELECT (SELECT k FROM members WHERE k=7) FROM outer_rows");
    require(!multiple && multiple.error().code == ErrorCode::execution,
            "scalar cardinality retains duplicates");
    const std::array<Value, 3> parameters{std::int64_t{11}, std::int64_t{7}, std::int64_t{1}};
    const auto parameterized = take(db.query("SELECT ? + (SELECT (SELECT MAX(k) FROM members WHERE k = ?) "
                                             "FROM outer_rows) FROM outer_rows WHERE v=?",
                                             parameters));
    require(parameterized.rows.front().values.front() == Value{std::int64_t{18}},
            "nested query markers follow global source order");
    constexpr auto sliced = "SELECT (SELECT DISTINCT m.k FROM members m WHERE m.k >= ? ORDER BY k "
                            "OFFSET ? ROWS FETCH NEXT ? ROWS ONLY) FROM outer_rows";
    for (const auto offset : {std::int64_t{0}, std::int64_t{1}}) {
        const std::array<Value, 3> slice{std::int64_t{7}, offset, std::int64_t{1}};
        const auto result = take(db.query(sliced, slice));
        require(result.rows.size() == 1 &&
                    result.rows.front().values ==
                        std::vector<Value>{offset == 0 ? std::int64_t{7} : std::int64_t{9007199254740993}},
                "bound subquery ordering and pagination use each call's parameters");
    }
    one("SELECT (SELECT k FROM (SELECT k FROM members) AS copies WHERE k > 7) FROM outer_rows",
        {std::int64_t{9007199254740993}});
    const auto binding_error =
        db.query("SELECT CASE WHEN TRUE THEN v ELSE (SELECT missing FROM members WHERE absent IS NULL) END "
                 "FROM outer_rows");
    require(!binding_error && binding_error.error().message == "unknown column: missing",
            "an unvisited inner projection binds before its inner predicate");
    const auto evaluation_error =
        db.query("SELECT (SELECT 1 / 0 FROM members WHERE k = 7), 9223372036854775807 + 1 FROM outer_rows");
    require(!evaluation_error && evaluation_error.error().message == "invalid BIGINT division",
            "demanded evaluation errors precede the next projection's error");
    one("SELECT CASE WHEN TRUE THEN v ELSE (SELECT SUM(k) FROM members) END FROM outer_rows",
        {std::int64_t{1}});
    const auto empty_type = db.query("SELECT (SELECT tag FROM members WHERE FALSE) + 1 FROM outer_rows");
    require(!empty_type, "an empty scalar result retains its TEXT binding domain");
    auto observed = take(db.begin_transaction());
    take(observed.query("SELECT CASE WHEN TRUE THEN 1 ELSE (SELECT k FROM members) END FROM outer_rows"));
    take(db.execute("INSERT INTO members VALUES (2,'new')"));
    take(observed.execute("INSERT INTO outer_rows VALUES (2)"));
    const auto stale = observed.commit();
    require(!stale && stale.error().code == ErrorCode::conflict, "skipped inner source is a read dependency");
}

/// Check independently admissible membership results against the cumulative row and byte caps.
void select_subquery_retention_limits() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE dim (n BIGINT)"));
    auto writer = take(db.begin_transaction());
    std::string insert = "INSERT INTO dim VALUES (1)";
    for (std::size_t row = 1; row < 224; ++row) {
        insert += ",(1)";
    }
    take(writer.execute(insert));
    const auto check_membership = [&](const std::string& predicate, std::span<const Value> parameters,
                                      const Value& expected, std::string_view diagnostic) {
        constexpr auto from = " FROM dim FETCH FIRST ROW ONLY";
        const auto single =
            take(writer.query("SELECT " + predicate + from, parameters.first(parameters.size() / 2)));
        require(single.rows.size() == 1 && single.rows.front().values == std::vector<Value>{expected},
                "one member relation fits the statement allowance");
        const auto rejected = writer.query("SELECT " + predicate + ", " + predicate + from, parameters);
        require(!rejected && rejected.error().code == ErrorCode::limit &&
                    rejected.error().message == diagnostic,
                diagnostic);
        require(take(writer.query("SELECT COUNT(*) FROM dim")).rows.front().values ==
                        std::vector<Value>{std::int64_t{224}} &&
                    take(db.query("SELECT COUNT(*) FROM dim")).rows.front().values ==
                        std::vector<Value>{std::int64_t{0}},
                "subquery retention rejection preserves both private and published state");
    };
    // Each product contributes 50,176 NULL cells, without building any non-NULL index keys.
    check_membership("1 IN (SELECT NULL FROM dim a CROSS JOIN dim b)", {}, Value{},
                     "retained subquery rows exceed statement limit");
    // Each query owns 32 MiB of TEXT plus the logical cell headers from a single bound marker.
    const std::array<Value, 2> text{std::string(1024 * 1024, 'v'), std::string(1024 * 1024, 'v')};
    check_membership("'x' IN (SELECT ? FROM dim FETCH FIRST 32 ROWS ONLY)", text, false,
                     "retained subquery values exceed statement byte limit");

    const auto combined_limit = [&](std::string_view arm, std::span<const Value> supplied,
                                    std::string_view expected) {
        const auto both = std::string{arm} + " UNION ALL " + std::string{arm};
        const auto owned = writer.query(both, supplied);
        const auto pages = writer.query_pages(both, supplied);
        require(!owned && !pages && owned.error().code == ErrorCode::limit &&
                    pages.error().code == ErrorCode::limit && owned.error().message == expected &&
                    pages.error().message == expected,
                "both operands consume the same final output allowance");
    };
    combined_limit("SELECT a.n FROM dim a CROSS JOIN dim b", {}, "query result exceeds row or cell limit");
    take(writer.execute("CREATE TABLE bag_text (v BIGINT)"));
    std::string seed_text = "INSERT INTO bag_text VALUES (1)";
    for (std::size_t row = 1; row < 32; ++row) {
        seed_text += ",(1)";
    }
    take(writer.execute(seed_text));
    combined_limit("SELECT ? FROM bag_text", text, "query result exceeds 64 MiB limit");

    // The full first operand leaves no room for even one successfully evaluated right row.
    const auto populate = [&](std::string_view table, std::size_t count) {
        take(writer.execute("CREATE TABLE " + std::string{table} + " (v BIGINT)"));
        auto batch = "INSERT INTO " + std::string{table} + " VALUES (1)";
        for (std::size_t index = 1; index < count; ++index) {
            batch += ",(1)";
        }
        take(writer.execute(batch));
    };
    populate("bag_left", 400);
    populate("bag_right", 250);
    constexpr std::string_view prefix = "SELECT a.v FROM bag_left a CROSS JOIN bag_right b UNION ALL SELECT ";
    for (const auto* operation : {"1/(v-1)", "DISTINCT 1/(v-1)"}) {
        const auto sql = std::string{prefix} + operation + " FROM bag_text";
        const auto failure = writer.query(sql);
        require(!failure && failure.error().message == "invalid BIGINT division",
                "the first reached right projection precedes admission of the combined overflow row");
    }
}

/// Checks that unfiltered OFFSET preserves the first retained projection failure.
void select_result_windows() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE sample (id BIGINT PRIMARY KEY, grp BIGINT) STORAGE HYBRID"));
    take(database.execute("INSERT INTO sample VALUES (2, 1), (0, 0), (1, 1), (3, 2), (4, 2)"));

    const auto filtered = take(database.query("SELECT id FROM sample WHERE id > 0"));
    const std::array<Value, 3> parameters{std::int64_t{0}, std::int64_t{1}, std::int64_t{2}};
    const auto window = take(
        database.query("SELECT id FROM sample WHERE id > ? OFFSET ? ROW FETCH NEXT ? ROWS ONLY", parameters));
    require(window.columns == filtered.columns && window.rows.size() == 2 &&
                window.rows[0].values == filtered.rows[1].values &&
                window.rows[1].values == filtered.rows[2].values,
            "window counts only filtered rows and preserves projection metadata");
    const auto default_fetch =
        take(database.query("SELECT id FROM sample WHERE id > 0 FETCH FIRST ROW ONLY"));
    require(default_fetch.rows.size() == 1 && default_fetch.rows[0].values == filtered.rows[0].values,
            "omitted fetch count returns one row");
    const auto offset_only = take(database.execute("SELECT id FROM sample WHERE id > 0 OFFSET 3 ROWS"));
    require(offset_only.rows.size() == 1 && offset_only.rows[0].values == filtered.rows.back().values,
            "offset works through Database::execute as well as query");
    const auto zero_fetch =
        take(database.query("SELECT 1 / id AS quotient FROM sample FETCH FIRST 0 ROWS ONLY"));
    require(zero_fetch.rows.empty() && zero_fetch.columns == std::vector<std::string>{"quotient"},
            "zero FETCH retains metadata without evaluating projections");
    require(take(database.query("SELECT 1 / (id - 2) FROM sample WHERE id = 2 OFFSET 1 ROW")).rows.empty(),
            "skipped rows do not evaluate projections");
    require(take(database.query("SELECT id FROM sample OFFSET 9223372036854775807 ROWS "
                                "FETCH NEXT 9223372036854775807 ROWS ONLY"))
                .rows.empty(),
            "largest counts exhaust input without adding counters or allocating rows");

    const auto groups = take(database.query("SELECT grp, SUM(id), COUNT(*) FROM sample GROUP BY grp"));
    auto pinned = take(database.begin_transaction());
    success(database.consolidate());
    const auto grouped_window = take(pinned.query(
        "SELECT grp, SUM(id), COUNT(*) FROM sample GROUP BY grp OFFSET 1 ROW FETCH NEXT 1 ROW ONLY"));
    require(grouped_window.rows.size() == 1 && grouped_window.rows[0].values == groups.rows[1].values,
            "pinned snapshot window applies to complete groups");
    const auto consolidated =
        take(database.query("SELECT COUNT(*) FROM sample OFFSET 0 ROWS FETCH FIRST ROW ONLY"));
    require(consolidated.rows.size() == 1 && take(consolidated.rows[0].get<std::int64_t>(0)).get() == 5,
            "window counts aggregate results independently of base input rows");
    take(database.execute("INSERT INTO sample VALUES (5, 3)"));
    const auto unfiltered = take(
        database.query("SELECT 12 / (id - 2) AS quotient FROM sample OFFSET 4 ROWS FETCH NEXT 2 ROWS ONLY"));
    require(
        unfiltered.columns == std::vector<std::string>{"quotient"} && unfiltered.rows.size() == 2 &&
            unfiltered.rows[0].values == std::vector<Value>{std::int64_t{6}} &&
            unfiltered.rows[1].values == std::vector<Value>{std::int64_t{4}},
        "unfiltered OFFSET advances across the base and delta and leaves skipped projections unevaluated");
    const auto first_error = database.query("SELECT 12 / id FROM sample OFFSET 1 ROW FETCH FIRST ROW ONLY");
    require(!first_error && first_error.error().message == "invalid BIGINT division",
            "unfiltered OFFSET preserves the first retained projection failure");
    require(take(database.query("SELECT COUNT(*) FROM sample WHERE FALSE OFFSET 1 ROW")).rows.empty(),
            "offset skips the single aggregate result even when the input is empty");

    for (const Value& value :
         {Value{std::int64_t{-1}}, Value{1.0}, Value{false}, Value{}, Value{std::string{"1"}}}) {
        const std::array<Value, 1> invalid{value};
        const auto result = database.query("SELECT id FROM sample WHERE FALSE OFFSET ? ROWS", invalid);
        require(!result && result.error().code == ErrorCode::invalid_argument,
                "invalid count parameters fail even with empty input");
    }
    const auto missing_count = database.query("SELECT id FROM sample FETCH FIRST ? ROW ONLY");
    const auto extra_count = database.query("SELECT id FROM sample FETCH FIRST 0 ROWS ONLY", parameters);
    const auto invalid_column = database.query("SELECT missing FROM sample FETCH FIRST 0 ROWS ONLY");
    require(!missing_count && missing_count.error().code == ErrorCode::invalid_argument && !extra_count &&
                extra_count.error().code == ErrorCode::invalid_argument && !invalid_column &&
                invalid_column.error().code == ErrorCode::invalid_argument,
            "window binding still checks required arguments, exact arity and projection names");
}

/// Checks WHERE, projected alias ordering, second key and paging compose.
void select_ordering(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "ordering.gsdb";
    const auto ids = [](const QueryResult& result) {
        std::vector<std::int64_t> values;
        for (const auto& row : result.rows) {
            values.push_back(take(row.get<std::int64_t>(0)).get());
        }
        return values;
    };
    const std::array<Value, 3> counts{std::int64_t{1}, std::int64_t{1}, std::int64_t{3}};
    const auto ordered_page = [&](auto& session) {
        return ids(
            take(session.query("SELECT id, score AS points FROM scored WHERE id > ? "
                               "ORDER BY points DESC NULLS FIRST, id OFFSET ? ROW FETCH NEXT ? ROWS ONLY",
                               counts)));
    };
    {
        auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE scored (id BIGINT PRIMARY KEY, score BIGINT, label TEXT, "
                              "flag BOOLEAN) STORAGE HYBRID"));
        take(database.execute("INSERT INTO scored VALUES (4, 7, 'same', TRUE), (1, NULL, 'z', FALSE), "
                              "(3, 2, 'Beta', TRUE), (2, 7, 'alpha', FALSE), (5, NULL, 'z', TRUE), "
                              "(6, 1, 'alpha', TRUE)"));
        require(ordered_page(database) == std::vector<std::int64_t>{2, 4, 3},
                "WHERE, projected alias ordering, second key and paging compose");
        require(ids(take(database.query("SELECT * FROM scored ORDER BY score DESC, id"))) ==
                    std::vector<std::int64_t>{2, 4, 3, 6, 1, 5},
                "star names bind and DESC defaults to NULLS LAST");
        require(
            ids(take(database.query("SELECT id, score FROM scored ORDER BY score NULLS LAST, id DESC"))) ==
                std::vector<std::int64_t>{6, 3, 4, 2, 5, 1},
            "ascending order and explicit null placement apply before tie breaking");
        require(
            ids(take(database.query("SELECT id, label, flag FROM scored ORDER BY label, flag DESC, id"))) ==
                std::vector<std::int64_t>{3, 6, 2, 4, 5, 1},
            "TEXT byte ordering and BOOLEAN order compose");
        auto tied = ids(take(database.query(
            "SELECT id, score FROM scored ORDER BY score OFFSET 2 ROWS FETCH FIRST 2 ROWS ONLY")));
        std::ranges::sort(tied);
        require(tied == std::vector<std::int64_t>{2, 4}, "equivalent keys keep both rows");

        const auto groups =
            take(database.query("SELECT score, COUNT(*) AS n FROM scored WHERE id > 1 GROUP BY score "
                                "ORDER BY n DESC, score DESC NULLS FIRST FETCH FIRST 2 ROWS ONLY"));
        require(groups.rows.size() == 2 && take(groups.rows[0].get<std::int64_t>(0)).get() == 7 &&
                    take(groups.rows[0].get<std::int64_t>(1)).get() == 2 &&
                    std::holds_alternative<std::monostate>(groups.rows[1].values[0]) &&
                    take(groups.rows[1].get<std::int64_t>(1)).get() == 1,
                "group results sort by aggregate alias before paging");
        for (const auto sql :
             {"SELECT id FROM scored ORDER BY score", "SELECT id AS renamed FROM scored ORDER BY id",
              "SELECT id AS id, id FROM scored ORDER BY id", "SELECT id, score AS id FROM scored ORDER BY id",
              "SELECT id + 1 FROM scored ORDER BY expression",
              "SELECT id FROM scored WHERE FALSE ORDER BY missing FETCH FIRST 0 ROWS ONLY"}) {
            const auto rejected = database.query(sql);
            require(!rejected && rejected.error().code == ErrorCode::invalid_argument,
                    "hidden, synthetic, unknown and ambiguous keys fail binding");
        }
        const auto case_sensitive = take(database.query("SELECT id AS \"Id\" FROM scored ORDER BY \"Id\""));
        require(ids(case_sensitive) == std::vector<std::int64_t>{1, 2, 3, 4, 5, 6},
                "quoted alias binds without case folding");
        const auto beyond = take(database.query("SELECT id FROM scored ORDER BY id "
                                                "OFFSET 9223372036854775807 ROWS FETCH FIRST 1 ROW ONLY"));
        require(beyond.rows.empty(), "ordered OFFSET beyond the candidate extent is empty");
        const auto projection_error =
            database.query("SELECT id, 1 / (id - 6) FROM scored ORDER BY id FETCH FIRST ROW ONLY");
        require(!projection_error && projection_error.error().code == ErrorCode::invalid_argument,
                "positive ordered FETCH evaluates even candidates outside the page");
        const auto zero =
            take(database.query("SELECT id, 1 / (id - 6) FROM scored ORDER BY id FETCH FIRST 0 ROWS ONLY"));
        require(zero.rows.empty() && zero.columns.size() == 2,
                "zero ordered FETCH validates key and returns metadata without row evaluation");

        auto pinned = take(database.begin_transaction());
        success(database.consolidate());
        require(ordered_page(database) == std::vector<std::int64_t>{2, 4, 3},
                "consolidation preserves ordered page under unique keys");
        take(database.execute("INSERT INTO scored VALUES (7, NULL, 'later', FALSE)"));
        require(ordered_page(pinned) == std::vector<std::int64_t>{2, 4, 3} &&
                    ordered_page(database) == std::vector<std::int64_t>{7, 2, 4},
                "ordered page reads its transaction snapshot across base and delta");
    }
    auto reopened = take(Database::open(path));
    require(ordered_page(reopened) == std::vector<std::int64_t>{7, 2, 4},
            "total key gives the same ordered page after reopen");
}

/// Checks that compact ordering matches every exact cell of the owning full sort.
void compact_bigint_order_windows() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE ordering_rows (id BIGINT NOT NULL, score BIGINT NOT NULL)"));
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    take(database.execute("INSERT INTO ordering_rows VALUES (?, 9), (?, -9)", smallest, largest));
    std::string insert = "INSERT INTO ordering_rows VALUES (?, ?)";
    std::vector<Value> values;
    for (std::int64_t id = 0; id < 128; ++id) {
        if (id > 0) {
            insert += ", (?, ?)";
        }
        values.emplace_back(id);
        values.emplace_back(((id * 73) % 17) - 8);
    }
    take(database.execute(insert, std::span<const Value>{values}));

    const auto verify = [&](auto& source, std::string_view order, std::int64_t offset, std::int64_t fetch,
                            std::string_view predicate = {}, std::span<const Value> parameters = {}) {
        std::string full_sql = "SELECT id, score AS ranking FROM ordering_rows";
        if (!predicate.empty()) {
            full_sql += " WHERE ";
            full_sql += predicate;
        }
        full_sql += " ORDER BY ";
        full_sql += order;
        const auto full = take(source.query(full_sql, parameters));
        std::vector<Value> window(parameters.begin(), parameters.end());
        window.emplace_back(offset);
        window.emplace_back(fetch);
        const auto page = take(
            source.query(full_sql + " OFFSET ? ROWS FETCH NEXT ? ROWS ONLY", std::span<const Value>{window}));
        const auto begin = std::min(static_cast<std::size_t>(offset), full.rows.size());
        const auto end = std::min(full.rows.size(), begin + static_cast<std::size_t>(fetch));
        require(page.columns == full.columns && page.rows.size() == end - begin,
                "compact ordering owns the same metadata and bounded slice");
        for (auto index = begin; index < end; ++index) {
            require(page.rows[index - begin].values == full.rows[index].values,
                    "compact ordering matches every exact cell of the owning full sort");
        }
    };
    verify(database, "ranking DESC NULLS FIRST, id DESC", 1, 16);
    verify(database, "ranking, id", 7, 57);
    verify(database, "id DESC", 0, 4);
    verify(database, "ranking", 0, 16);
    verify(database, "ranking, id", 1, 64);
    verify(database, "ranking, id", 25, 96);
    verify(database, "ranking DESC, id", 98, 96, "id >= 0");
    verify(database, "ranking, id", largest, 4'096);
    verify(database, "ranking, id", 64, 4'097);
    verify(database, "ranking DESC NULLS FIRST, id DESC", 1, 16, "TRUE");
    verify(database, "ranking, id", 1, 2, "FALSE");
    verify(database, "ranking DESC, id", 0, 16, "NULL");
    const std::array<Value, 1> threshold{std::int64_t{3}};
    const std::array<Value, 1> absent{Value{}};
    verify(database, "ranking DESC, id", 1, 16, "? <= score", threshold);
    verify(database, "ranking DESC, id", largest, 96, "score >= ?", threshold);
    verify(database, "ranking DESC, id", 0, 16, "score >= ?", absent);
    verify(database, "ranking DESC, id", 3, 16, "id = 3");
    verify(database, "ranking DESC, id", 0, 16, "score IS NOT NULL");

    auto pinned = take(database.begin_transaction());
    success(database.consolidate());
    take(database.execute("INSERT INTO ordering_rows VALUES (128, 9)"));
    verify(database, "ranking DESC, id", 0, 16);
    verify(pinned, "ranking DESC, id", 0, 16);
    verify(database, "ranking DESC, id", 80, 96);
    verify(pinned, "ranking DESC, id", 80, 96);
    verify(database, "ranking DESC, id", largest, 96, "score >= ?", threshold);
    require(take(pinned.query("SELECT id, score FROM ordering_rows ORDER BY score FETCH FIRST 0 ROWS ONLY"))
                .rows.empty(),
            "zero window binds aliases and returns without visiting the input");

    const auto error =
        database.query("SELECT id, 1/id FROM ordering_rows ORDER BY id DESC FETCH FIRST ROW ONLY");
    require(!error && error.error().message == "invalid BIGINT division",
            "an unreturned failing projection remains observable");
    const auto predicate = database.query(
        "SELECT id, score FROM ordering_rows WHERE 1/id > 0 ORDER BY score FETCH FIRST ROW ONLY");
    require(!predicate && predicate.error().message == "invalid BIGINT division",
            "an unsupported failing predicate remains observable");

    std::string wide = "SELECT id AS projected_id";
    for (std::size_t column = 0; column < 8'000; ++column) {
        wide += ",id";
    }
    const auto cells =
        database.query(wide + " FROM ordering_rows ORDER BY projected_id FETCH FIRST ROW ONLY");
    require(!cells && cells.error().message == "query result exceeds row or cell limit",
            "candidate cell limit precedes a small ordered window");
    const auto exhausted = database.query(wide + " FROM ordering_rows ORDER BY projected_id "
                                                 "OFFSET 9223372036854775807 ROWS FETCH NEXT 96 ROWS ONLY");
    require(!exhausted && exhausted.error().code == cells.error().code &&
                exhausted.error().message == cells.error().message &&
                exhausted.error().offset == cells.error().offset,
            "exhausting the output window still validates the presort candidate extent");
    const auto sparse_wide = take(database.query(
        wide + " FROM ordering_rows WHERE id = 128 ORDER BY projected_id FETCH FIRST ROW ONLY"));
    require(sparse_wide.rows.size() == 1 && sparse_wide.rows.front().values.size() == 8'001,
            "a conservative compact admission decline leaves selective wide queries to ordinary execution");

    take(database.execute("CREATE TABLE ordering_nullable (id BIGINT NOT NULL, score BIGINT NOT NULL, "
                          "selector BIGINT)"));
    std::string nullable_seed = "INSERT INTO ordering_nullable VALUES (?, ?, ?)";
    std::vector<Value> nullable_values;
    for (std::int64_t id = 0; id < 128; ++id) {
        if (id > 0) {
            nullable_seed += ", (?, ?, ?)";
        }
        nullable_values.emplace_back(id);
        nullable_values.emplace_back(id % 5);
        nullable_values.push_back(id % 2 == 0 ? Value{} : Value{id});
        values[static_cast<std::size_t>(id * 2)] = id + 256;
        values[static_cast<std::size_t>(id * 2 + 1)] = id + 1024;
    }
    take(database.execute(nullable_seed, std::span<const Value>{nullable_values}));
    const auto nulls = take(database.query(
        "SELECT id, score FROM ordering_nullable WHERE selector IS NULL ORDER BY score DESC, id "
        "FETCH FIRST 2 ROWS ONLY"));
    require(nulls.rows.size() == 2 &&
                nulls.rows[0].values == std::vector<Value>{std::int64_t{4}, std::int64_t{4}} &&
                nulls.rows[1].values == std::vector<Value>{std::int64_t{14}, std::int64_t{4}},
            "a nullable BIGINT predicate can select exact matches on ordinary rows");
    const auto nullable_order = take(database.query(
        "SELECT id, selector FROM ordering_nullable WHERE TRUE ORDER BY selector NULLS FIRST, id DESC "
        "FETCH FIRST 2 ROWS ONLY"));
    require(nullable_order.rows.size() == 2 &&
                nullable_order.rows[0].values == std::vector<Value>{std::int64_t{126}, Value{}} &&
                nullable_order.rows[1].values == std::vector<Value>{std::int64_t{124}, Value{}},
            "a nullable sort key retains its ordinary placement and secondary key");
    take(database.execute(insert, std::span<const Value>{values}));
    verify(database, "ranking DESC, id", 0, 16, "score >= 1024");
    verify(pinned, "ranking DESC, id", 0, 16, "score >= 1024");
}

/// Checks that ordered BIGINT window keeps aliases, projected types and requested rows.
void ordered_bigint_range_reads(const Scratch& scratch) {
    using namespace glifistore;
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    constexpr auto page = "SELECT id AS search_key, n FROM entries WHERE id >= ? "
                          "ORDER BY search_key NULLS FIRST OFFSET ? ROWS FETCH NEXT ? ROWS ONLY";
    const auto query_page = [&](auto& session, std::int64_t key, std::int64_t skip, std::int64_t fetch) {
        const std::array<Value, 3> parameters{key, skip, fetch};
        return take(session.query(page, parameters));
    };
    constexpr std::string_view band = "SELECT id AS search_key, n FROM entries WHERE ? > id AND ? <= id";
    const auto query_band = [&](auto& session, std::string_view window, Value lower, Value upper) {
        const std::array<Value, 2> parameters{std::move(upper), std::move(lower)};
        return take(session.query(std::string{band} + std::string{window}, parameters));
    };
    const auto ids = [](const QueryResult& result) {
        std::vector<std::int64_t> output;
        for (const auto& row : result.rows) {
            output.push_back(take(row.get<std::int64_t>(0)).get());
        }
        return output;
    };
    const auto seed = [&](Database& database) {
        take(database.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY NOT NULL, n BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO entries VALUES (?, 10), (-7, 11), (-3, 12), (0, 13), "
                              "(3, 14), (11, 15), (?, 16)",
                              smallest, largest));
    };
    const auto verify = [&](const Database& database) {
        const auto point =
            take(database.query("SELECT n AS payload, id, n FROM entries WHERE ? = id FETCH FIRST ROW ONLY",
                                std::array<Value, 1>{std::int64_t{-3}}));
        const auto count =
            take(database.query("SELECT COUNT(*) FROM entries WHERE id = ?", std::array<Value, 1>{largest}));
        require(point.columns == std::vector<std::string>{"payload", "id", "n"} && point.rows.size() == 1 &&
                    point.rows.front().values ==
                        std::vector<Value>{std::int64_t{12}, std::int64_t{-3}, std::int64_t{12}} &&
                    take(database.query("SELECT n FROM entries WHERE id = ?",
                                        std::array<Value, 1>{std::int64_t{-2}}))
                        .rows.empty() &&
                    count.rows.size() == 1 &&
                    count.rows.front().values == std::vector<Value>{std::int64_t{1}},
                "ordered point lookup keeps the projected order, aliases and gapped or signed keys");
        const auto skipped =
            take(database.query("SELECT n FROM entries WHERE id = -3 OFFSET 1 ROW FETCH NEXT ROW ONLY"));
        const auto point_failure = database.query("SELECT n / 0 FROM entries WHERE id = -3");
        require(skipped.rows.empty() && skipped.columns == std::vector<std::string>{"n"} && !point_failure &&
                    point_failure.error().message == "invalid BIGINT division",
                "ordinary point projection preserves skipped rows and computed failures");
        const auto result = query_page(database, -3, 1, 2);
        require(result.columns == std::vector<std::string>{"search_key", "n"} &&
                    ids(result) == std::vector<std::int64_t>{0, 3} &&
                    result.rows[1].values == std::vector<Value>{std::int64_t{3}, std::int64_t{14}},
                "ordered BIGINT window keeps aliases, projected types and requested rows");
        require(ids(take(database.query("SELECT id FROM entries WHERE ? > id ORDER BY id FETCH NEXT 9 ROWS "
                                        "ONLY",
                                        std::array<Value, 1>{std::int64_t{-4}}))) ==
                        std::vector<std::int64_t>{smallest, -7} &&
                    ids(take(database.query("SELECT id FROM entries WHERE id <= ? ORDER BY id OFFSET 1 ROW "
                                            "FETCH FIRST 2 ROWS ONLY",
                                            std::array<Value, 1>{std::int64_t{-3}}))) ==
                        std::vector<std::int64_t>{-7, -3} &&
                    ids(take(database.query("SELECT id FROM entries WHERE id > ? ORDER BY id FETCH FIRST "
                                            "2 ROWS ONLY",
                                            std::array<Value, 1>{std::int64_t{-3}}))) ==
                        std::vector<std::int64_t>{0, 3},
                "signed gaps preserve strict and inclusive range endpoints and operand reversal");
        require(query_page(database, largest, 1, largest).rows.empty() &&
                    take(database.query("SELECT id FROM entries WHERE id < ? ORDER BY id FETCH FIRST ROW "
                                        "ONLY",
                                        std::array<Value, 1>{smallest}))
                        .rows.empty(),
                "an exhausted offset and an empty interval preserve result shape");
        require(ids(query_band(database, " ORDER BY search_key NULLS LAST", smallest, largest)) ==
                        std::vector<std::int64_t>{smallest, -7, -3, 0, 3, 11} &&
                    ids(query_band(database, " OFFSET 2 ROWS FETCH NEXT 2 ROWS ONLY", -7LL, 11LL)) ==
                        std::vector<std::int64_t>{0, 3} &&
                    ids(query_band(database, " ORDER BY search_key OFFSET 1 ROW", -7LL, 11LL)) ==
                        std::vector<std::int64_t>{-3, 0, 3},
                "two key endpoints give the exact ordered or streaming window, including without FETCH");
        const std::array<Value, 2> lower_and_upper{std::int64_t{3}, std::int64_t{3}};
        require(
            ids(take(database.query("SELECT id FROM entries WHERE id >= ? AND id <= ? ORDER BY id",
                                    lower_and_upper))) == std::vector<std::int64_t>{3} &&
                query_band(database, " ORDER BY search_key", largest, smallest).rows.empty() &&
                query_band(database, " OFFSET 9 ROWS FETCH NEXT ROW ONLY", smallest, largest).rows.empty() &&
                query_band(database, " ORDER BY search_key", std::monostate{}, largest).rows.empty(),
            "equal inclusive, inverted, NULL and exhausted key ranges remain exact");
        const auto invalid = database.query("SELECT id, 1 / (id - 11) FROM entries WHERE id >= -3 "
                                            "ORDER BY id FETCH FIRST ROW ONLY");
        require(!invalid && invalid.error().message == "invalid BIGINT division" &&
                    ids(take(database.query("SELECT id FROM entries WHERE id >= 3 ORDER BY id DESC FETCH "
                                            "FIRST 2 ROWS ONLY"))) == std::vector<std::int64_t>{largest, 11},
                "fallible projection and descending order retain the ordinary path");
    };
    auto memory = take(Database::open(":memory:"));
    seed(memory);
    verify(memory);
    auto old_memory = take(memory.begin_transaction());
    success(memory.consolidate());
    verify(memory);
    auto consolidated = take(memory.begin_transaction());
    take(memory.execute("INSERT INTO entries VALUES (2, 20)"));
    require(ids(query_page(memory, 0, 0, 4)) == std::vector<std::int64_t>{0, 2, 3, 11} &&
                ids(take(memory.query("SELECT id FROM entries WHERE id = 2"))) ==
                    std::vector<std::int64_t>{2} &&
                ids(query_page(consolidated, 0, 0, 4)) == std::vector<std::int64_t>{0, 3, 11, largest} &&
                ids(query_page(old_memory, 0, 0, 4)) == std::vector<std::int64_t>{0, 3, 11, largest},
            "a delta append uses ordinary ordering while retained snapshots preserve their exact window");
    require(ids(query_band(memory, " ORDER BY search_key", 0LL, 4LL)) == std::vector<std::int64_t>{0, 2, 3} &&
                ids(query_band(consolidated, " ORDER BY search_key", 0LL, 4LL)) ==
                    std::vector<std::int64_t>{0, 3},
            "a mixed owner falls back and the pinned base retains the witnessed key interval");
    take(memory.execute(
        "CREATE TABLE typed_entries (id BIGINT PRIMARY KEY, amount DECIMAL(8,2), ok BOOLEAN)"));
    take(memory.execute("INSERT INTO typed_entries VALUES (1, 1, FALSE), (5, 2, NULL), (9, 3, TRUE)"));
    const auto typed = take(memory.query("SELECT id, amount, ok FROM typed_entries "
                                         "WHERE id > 1 ORDER BY id FETCH FIRST ROW ONLY"));
    require(ids(typed) == std::vector<std::int64_t>{5} &&
                take(typed.rows.front().get<Decimal>(1)).get().to_string() == "2.00" &&
                std::holds_alternative<std::monostate>(typed.rows.front().values[2]),
            "a mixed fixed-width projection preserves the declared decimal scale and NULL");
    const auto path = scratch.path() / "ordered-bigint-range.gsdb";
    {
        auto file = take(Database::open(path));
        seed(file);
        verify(file);
        success(file.consolidate());
        verify(file);
    }
    auto file = take(Database::open(path));
    verify(file);
    auto old = take(file.begin_transaction());
    auto write = take(file.begin_transaction());
    take(write.execute("UPDATE entries SET id = 5 WHERE id = -7"));
    require(ids(query_page(write, 0, 0, 3)) == std::vector<std::int64_t>{0, 3, 5} &&
                ids(query_page(old, 0, 0, 3)) == std::vector<std::int64_t>{0, 3, 11} &&
                ids(query_band(write, " ORDER BY search_key", 0LL, 11LL)) ==
                    std::vector<std::int64_t>{0, 3, 5} &&
                ids(query_band(old, " ORDER BY search_key", 0LL, 11LL)) == std::vector<std::int64_t>{0, 3},
            "a private file row order change falls back while the retained snapshot stays ordered");
}

/// Compare checked TEXT windows with ordinary ordering on the same live and pinned owners.
void ordered_text_key_intervals(const Scratch& scratch) {
    using namespace glifistore;
    const std::string embedded{"a\0", 2};
    const std::string long_key(80, 'b');
    const auto seed = [&](Database& database) {
        take(database.execute("CREATE TABLE unary_window (code TEXT PRIMARY KEY, payload BIGINT NOT NULL)"));
        take(
            database.execute("INSERT INTO unary_window VALUES (?, 1), ('aa', 2), ('ab', 3), (?, 4), ('c', 5)",
                             embedded, long_key));
        take(database.execute("CREATE TABLE pair_window (tenant TEXT NOT NULL, code TEXT NOT NULL, "
                              "payload BIGINT NOT NULL, PRIMARY KEY (tenant, code))"));
        std::string sql = "INSERT INTO pair_window VALUES (?, ?, ?)";
        std::vector<Value> values;
        for (const auto* tenant : {"north", "south"}) {
            for (std::int64_t index = 100; index < 229; ++index) {
                if (!values.empty()) {
                    sql += ", (?, ?, ?)";
                }
                values.emplace_back(std::string{tenant});
                values.emplace_back(std::to_string(index));
                values.emplace_back(index);
            }
        }
        take(database.execute(sql, std::span<const Value>{values}));
    };
    const auto compare = [](auto& owner, std::string sql, std::string_view order,
                            std::span<const Value> bounds) {
        auto reference = take(owner.query(sql + " AND TRUE " + std::string{order}, bounds));
        auto result = take(owner.query(sql + " " + std::string{order}, bounds));
        require(std::ranges::equal(reference.rows, result.rows, {}, &Row::values, &Row::values),
                "the TEXT key window returns the ordinary candidate order and bytes");
        return result.rows;
    };
    const auto verify = [&](auto& owner) {
        constexpr auto unary = "SELECT code,payload FROM unary_window WHERE ? <= code AND code < ?";
        auto rows = compare(owner, unary, "ORDER BY code", std::array<Value, 2>{embedded, std::string{"b"}});
        require(rows.size() == 3 && rows.front().values == std::vector<Value>{embedded, 1},
                "the strict upper endpoint and binary TEXT order delimit the unary interval");
        require(
            compare(owner, unary, "ORDER BY code", std::array<Value, 2>{std::string{"z"}, embedded}).empty(),
            "inverted TEXT endpoints produce no rows");
        rows =
            compare(owner, unary, "ORDER BY code", std::array<Value, 2>{std::string{"b"}, std::string{"d"}});
        require(rows.size() == 2 && rows.front().values == std::vector<Value>{long_key, 4},
                "long sort keys keep the ordinary charged ordering");
        constexpr auto pair = "SELECT tenant,code,payload FROM pair_window WHERE ? = tenant "
                              "AND ? <= code AND ? >= code";
        const std::array<Value, 3> bounds{std::string{"north"}, std::string{"100"}, std::string{"228"}};
        rows =
            compare(owner, pair,
                    "ORDER BY tenant DESC,code,payload DESC OFFSET 127 ROWS FETCH NEXT 2 ROWS ONLY", bounds);
        require(rows.size() == 2 &&
                    rows.back().values == std::vector<Value>{std::string{"north"}, std::string{"228"}, 228},
                "the composite prefix picks one partition before clipping the result window");
        const auto reassociated =
            compare(owner,
                    "SELECT tenant,code,payload FROM pair_window WHERE ? >= code "
                    "AND (? <= code AND tenant = ?)",
                    "ORDER BY tenant DESC,code,payload DESC OFFSET 127 ROWS FETCH NEXT 2 ROWS ONLY",
                    std::array{bounds[2], bounds[1], bounds[0]});
        require(std::ranges::equal(rows, reassociated, {}, &Row::values, &Row::values),
                "reordered and reassociated comparisons retain the same slice");
        const auto incomplete = compare(owner,
                                        "SELECT tenant,code,payload FROM pair_window WHERE tenant = 'north' "
                                        "AND (code >= '227' AND tenant = 'north')",
                                        "ORDER BY code", {});
        require(incomplete.size() == 2 && incomplete.back().values == rows.back().values,
                "a repeated prefix member retains ordinary evaluation of the open interval");
        const auto invalid = owner.query("SELECT tenant,code,payload FROM pair_window "
                                         "WHERE ((code < '0' AND tenant = 'absent') AND code > '0') "
                                         "AND 1 / 0 = 0 ORDER BY code");
        require(!invalid && invalid.error().message == "invalid BIGINT division",
                "an extra fallible leaf retains eager evaluation for a contradictory window");
        constexpr std::string_view rejected_window =
            "SELECT code FROM pair_window WHERE tenant = 'absent' AND ";
        const auto division_first = owner.query(std::string{rejected_window} +
                                                "(1 / 0 = 0 AND -(-9223372036854775808) = 0) ORDER BY code");
        const auto overflow_first = owner.query(std::string{rejected_window} +
                                                "(-(-9223372036854775808) = 0 AND 1 / 0 = 0) ORDER BY code");
        require(!division_first && division_first.error().message == "invalid BIGINT division" &&
                    !overflow_first && overflow_first.error().message == "BIGINT negation overflow",
                "declined windows retain the first error of each source-ordered conjunction");
        require(compare(owner, pair, "ORDER BY code OFFSET 129 ROWS", bounds).empty(),
                "an exhausted offset discards every candidate in the matched prefix");
    };
    auto memory = take(Database::open(":memory:"));
    seed(memory);
    verify(memory);
    const auto path = scratch.path() / "ordered-text-key-intervals.gsdb";
    {
        auto file = take(Database::open(path));
        seed(file);
        verify(file);
    }
    auto file = take(Database::open(path));
    auto predecessor = take(file.begin_transaction());
    verify(file);
    take(file.execute("DELETE FROM pair_window WHERE (tenant,code) = ('north','227')"));
    verify(predecessor);
    const auto updated = take(file.query("SELECT code FROM pair_window WHERE tenant = 'north' "
                                         "AND code >= '227' AND code <= '228' ORDER BY code"));
    require(updated.rows.size() == 1 && updated.rows.front().values == std::vector<Value>{std::string{"228"}},
            "the current range resolves the ordered deletion through its own row owner");
}

/// Compare native short TEXT interval observations with the ordinary scalar evaluator.
void observed_text_intervals(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::size_t count = 520;
    const auto seed = [&](const Database& database) {
        take(database.execute("CREATE TABLE text_intervals (code TEXT PRIMARY KEY, n BIGINT NOT NULL, "
                              "body TEXT NOT NULL) STORAGE HYBRID"));
        std::string insert = "INSERT INTO text_intervals VALUES ";
        for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
            if (ordinal != 0) {
                insert += ',';
            }
            insert += "('k" + std::to_string(1000 + ordinal * 2) + "'," + std::to_string(ordinal) +
                      ",'value" + std::to_string(ordinal) + "')";
        }
        take(database.execute(insert));
    };
    const auto memory = take(Database::open(":memory:", {.max_workers = 1}));
    seed(memory);
    const auto path = scratch.path() / "observed-text-intervals.gsdb";
    constexpr auto sql = "SELECT code,n,body FROM text_intervals WHERE ? <= code AND code < ? ORDER BY code";
    constexpr auto ordinary =
        "SELECT code,n,body FROM text_intervals WHERE ? <= code AND code < ? AND TRUE ORDER BY code";
    const std::array<Value, 2> exact{std::string{"k1980"}, std::string{"k2010"}};
    const std::array<Value, 2> absent{std::string{"k1981"}, std::string{"k2009"}};
    const auto compare = [&](auto& owner, std::span<const Value> endpoints) {
        const auto expected = take(memory.query(ordinary, endpoints));
        const auto actual = take(owner.query(sql, endpoints));
        require(actual.columns == expected.columns &&
                    std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
                "the checked TEXT interval agrees with the ordinary complete scan and sort");
    };
    const auto compare_predicates = [&](auto& owner) {
        const auto verify = [&](std::string_view statement, std::span<const Value> parameters) {
            const auto expected = take(memory.query(statement, parameters));
            const auto actual = take(owner.query(statement, parameters));
            require(actual.columns == expected.columns &&
                        std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
                    "borrowed nonindexed TEXT preserves the ordinary matcher and owned rows");
        };
        const std::array<Value, 1> equal{std::string{"value494"}};
        const std::array<Value, 1> like{std::string{"value49%"}};
        verify("SELECT code,n,body FROM text_intervals WHERE body = ?", equal);
        verify("SELECT body,code,n,body FROM text_intervals WHERE body LIKE ? ORDER BY n", like);
    };
    {
        const auto file = take(Database::open(path, {.max_workers = 1}));
        seed(file);
        // A negative point confirms every source row, including the second TEXT lane.
        require(take(file.query("SELECT body FROM text_intervals WHERE code = 'missing'")).rows.empty(),
                "negative TEXT lookup observes the exact committed rows");
        compare(file, exact);
        compare(file, absent);
        compare(file, std::array<Value, 2>{std::string{"k2038"}, std::string{"z"}});
        compare(file, std::array<Value, 2>{std::string{"z"}, std::string{"a"}});
        compare_predicates(file);
        constexpr auto sliced = "SELECT body,code,n,body FROM text_intervals WHERE code > ? AND ? >= code "
                                "ORDER BY code OFFSET 3 ROWS FETCH NEXT 7 ROWS ONLY";
        const auto expected = take(memory.query(sliced, exact));
        auto pages = take(file.query_pages(sliced, exact));
        std::vector<Row> delivered;
        while (const auto page = take(pages.next())) {
            for (const auto& row : *page) {
                delivered.push_back(row);
            }
        }
        require(std::ranges::equal(pages.columns(), expected.columns) &&
                    std::ranges::equal(delivered, expected.rows, {}, &Row::values, &Row::values),
                "paged TEXT windows keep projected order, duplicate columns and exact slicing");
        success(file.consolidate());
        success(memory.consolidate());
        compare(file, exact);
        compare(file, absent);
        compare_predicates(file);
        const auto before = take(memory.query(ordinary, exact));
        auto pinned = take(file.begin_transaction());
        for (const auto* owner : {&file, &memory}) {
            take(owner->execute("UPDATE text_intervals SET body = 'changed' WHERE code = 'k1988'"));
        }
        compare(file, exact);
        compare(file, absent);
        const auto old = take(pinned.query(sql, exact));
        require(std::ranges::equal(old.rows, before.rows, {}, &Row::values, &Row::values),
                "the prior immutable TEXT order never lends successor payload bytes");
        const auto retained_body =
            take(pinned.query("SELECT body FROM text_intervals WHERE body = 'value494'"));
        require(retained_body.rows.size() == 1 &&
                    retained_body.rows.front().values == std::vector<Value>{std::string{"value494"}},
                "the checked nonindexed TEXT predicate uses its retained immutable source");
        for (const auto* owner : {&file, &memory}) {
            take(owner->execute("DELETE FROM text_intervals WHERE code = 'k1996'"));
        }
        compare(file, exact);
        compare(file, absent);
    }
    const auto reopened = take(Database::open(path, {.max_workers = 1}));
    compare(reopened, exact);
    compare(reopened, absent);
    compare_predicates(reopened);
}

/// Checks equivalent long TEXT keys consume the shared work budget before sorting completes.
void select_ordering_budget() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE work_items (label TEXT)"));
    const std::string shared_text(512 * 1024, 'a');
    std::array<Value, 8> parameters;
    for (auto& parameter : parameters) {
        parameter = shared_text;
    }
    take(
        database.execute("INSERT INTO work_items VALUES (?), (?), (?), (?), (?), (?), (?), (?)", parameters));
    std::string sql = "SELECT label FROM work_items ORDER BY label";
    for (std::size_t key = 1; key < 10000; ++key) {
        sql += ", label";
    }
    require(take(database.query(sql + " FETCH FIRST 0 ROWS ONLY")).rows.empty(),
            "configured key limit still allows validation with zero FETCH");
    const auto exhausted = database.query(sql + " FETCH FIRST ROW ONLY");
    require(!exhausted && exhausted.error().code == ErrorCode::limit,
            "equivalent long TEXT keys consume the shared work budget before sorting completes");
    const auto excess_keys = database.query(sql + ", label FETCH FIRST 0 ROWS ONLY");
    require(!excess_keys && excess_keys.error().code == ErrorCode::limit,
            "key-count cap is enforced before evaluating rows");
    const auto count = take(database.query("SELECT COUNT(*) FROM work_items"));
    require(take(count.rows[0].get<std::int64_t>(0)).get() == 8,
            "failed ordered query discards only its own scratch results");
}

/// Checks grouped TEXT key work draws from the aggregate work budget.
void grouping_comparison_budget() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE grouped_work (label TEXT) STORAGE HYBRID"));
    constexpr std::size_t kBatch = 1250;
    std::vector<Value> parameters(kBatch, std::string(1024, 'a'));
    std::string insert = "INSERT INTO grouped_work VALUES (?)";
    for (std::size_t row = 1; row < kBatch; ++row) {
        insert += ", (?)";
    }
    take(database.execute(insert, std::span<const Value>{parameters}));
    success(database.consolidate());
    take(database.execute(insert, std::span<const Value>{parameters}));

    constexpr std::string_view kSelectCount = "SELECT COUNT(*)";
    std::string projection{kSelectCount};
    constexpr std::size_t kProjections = 3990;
    for (std::size_t column = 1; column < kProjections; ++column) {
        projection += ", COUNT(*)";
    }
    // Aggregate work leaves 21,010 units. Even one 17-unit TEXT key comparison
    // per row after the first would exceed that balance.
    const auto plain = take(database.query(projection + " FROM grouped_work"));
    require(plain.rows.size() == 1 && plain.rows.front().values.size() == kProjections &&
                std::ranges::all_of(plain.rows.front().values,
                                    [](const Value& value) { return value == Value{std::int64_t{2500}}; }),
            "ungrouped aggregate fits the statement work budget");
    const auto exhausted = database.query(projection + " FROM grouped_work GROUP BY label");
    const auto reference_exhausted = database.query(
        "SELECT COUNT(*) + 0" + projection.substr(kSelectCount.size()) + " FROM grouped_work GROUP BY label");
    require(!exhausted && exhausted.error().code == ErrorCode::limit &&
                exhausted.error().message == "statement exceeds 10 million execution steps" &&
                !reference_exhausted && reference_exhausted.error().code == exhausted.error().code &&
                reference_exhausted.error().message == exhausted.error().message,
            "grouped TEXT key work draws from the aggregate work budget");
    const auto admitted = take(database.query("SELECT COUNT(*) FROM grouped_work GROUP BY label"));
    require(admitted.rows.size() == 1 && admitted.rows[0].values == std::vector<Value>{std::int64_t{2500}},
            "a later grouped query sees the same base and delta after work rejection");
}

/// Checks the exact comparison charge when a group lookup can reuse its predecessor.
void cached_grouping_comparison_budget(const Scratch& scratch) {
    using namespace glifistore;
    if (!platform::has_qualified_comparison_work()) {
        return;
    }
    constexpr std::size_t kRows = 18'796;
    constexpr std::size_t kProjections = 530;
    constexpr std::size_t kBatch = 256;
    // The first insert needs no comparison. Each duplicate compares both ways at the root.
    static_assert(kProjections * (kRows + 1) + 2 * (kRows - 1) == 10'000'000);
    const auto insert = [](std::size_t count) {
        std::string sql = "INSERT INTO charged_groups VALUES (0, 0)";
        for (std::size_t row = 1; row < count; ++row) {
            sql += ", (0, 0)";
        }
        return sql;
    };
    const auto seed = [&](const Database& db) {
        take(db.execute("CREATE TABLE charged_groups "
                        "(bucket BIGINT NOT NULL, payload BIGINT NOT NULL) STORAGE HYBRID"));
        take(db.execute("CREATE TABLE charged_dimension (id BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO charged_dimension VALUES (0)"));
        auto writer = take(db.begin_transaction());
        const auto batch = insert(kBatch);
        for (std::size_t row = 0; row < kRows / kBatch; ++row) {
            take(writer.execute(batch));
        }
        take(writer.execute(insert(kRows % kBatch)));
        success(writer.commit());
    };

    std::string projection = "SELECT COUNT(*)";
    for (std::size_t column = 1; column < kProjections; ++column) {
        projection += ", COUNT(*)";
    }
    const auto verify = [&](const Database& db) {
        constexpr auto suffix = " FROM charged_groups GROUP BY bucket";
        const auto result = take(db.query(projection + suffix));
        require(result.rows.size() == 1 &&
                    result.rows.front().values == std::vector<Value>(kProjections, std::int64_t{kRows}),
                "the repeated grouping key preserves every lookup charge at the admitted limit");
        const auto repeated = take(db.query(projection + suffix));
        require(repeated.rows.size() == 1 && repeated.rows.front().values == result.rows.front().values,
                "the completed grouping also fits the exact ordinary work limit");
        const auto rejected = db.query(projection + ", bucket" + suffix);
        require(!rejected && rejected.error().code == ErrorCode::limit &&
                    rejected.error().message == "statement exceeds 10 million execution steps",
                "one group-column visit beyond the same comparison work is rejected");
    };
    const auto verify_join = [&](const Database& db, bool equality = false) {
        const auto counts = kProjections - (equality ? 10 : 4);
        const std::size_t direct_columns = equality ? 6 : 3;
        // JOIN visits the left row and emits three cells. HAVING also demands membership.
        static_assert((kProjections - 4) * (kRows + 1) + 2 * (kRows - 1) + 4 * kRows + 4 == 10'000'000);
        // Two right keys cost two visits and one comparison to sort. Every probe
        // compares twice in lower_bound, once at its hit and once at the trailing miss.
        // A direct SUM visits every member twice; its prefix must retain that debit.
        static_assert((kProjections - 10) * (kRows + 1) + (2 * kRows + 1) + 2 * (kRows - 1) + 8 * kRows + 3 +
                          6 ==
                      10'000'000);
        std::string sql = "SELECT COUNT(*)";
        for (std::size_t column = 1; column < counts; ++column) {
            sql += ", COUNT(*)";
        }
        if (equality) {
            sql += ", SUM(g.payload)";
        }
        for (std::size_t column = 0; column < direct_columns; ++column) {
            sql += ", d.id";
        }
        const auto suffix =
            equality ? " FROM charged_groups g JOIN charged_dimension d ON g.bucket=d.id GROUP BY d.id"
                     : " FROM charged_groups g CROSS JOIN charged_dimension d GROUP BY d.id HAVING TRUE";
        const auto result = take(db.query(sql + suffix));
        std::vector<Value> expected(counts, static_cast<std::int64_t>(kRows));
        expected.resize(counts + direct_columns + static_cast<std::size_t>(equality), std::int64_t{0});
        require(result.rows.size() == 1 && result.rows.front().values == expected,
                "repeated paged JOIN membership preserves the exact comparison charge at the admitted limit");
        const auto rejected = db.query(sql + ", d.id" + suffix);
        require(!rejected && rejected.error().code == ErrorCode::limit &&
                    rejected.error().message == "statement exceeds 10 million execution steps",
                "one extra projection rejects after repeated JOIN key lookups");
    };
    const auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    seed(db);
    verify(db);
    verify_join(db);
    success(db.consolidate());
    verify(db);
    const auto path = scratch.path() / "charged-group-comparisons.gsdb";
    {
        const auto durable = take(Database::open(path, DatabaseOptions{.max_workers = 1}));
        seed(durable);
        verify(durable);
        success(durable.consolidate());
        verify(durable);
    }
    const auto reopened = take(Database::open(path, DatabaseOptions{.max_workers = 1}));
    verify(reopened);
    verify_join(reopened);
    take(reopened.execute("INSERT INTO charged_dimension VALUES (1)"));
    verify_join(reopened, true);
    constexpr std::array<std::int64_t, 24> extra_keys{-16, 16, -16, 16, -16, 16, 1,  2,  3,  4,  5,  6,
                                                      7,   8,  9,   10, 11,  12, 13, 14, 15, 17, 16, -16};
    std::string extra = "INSERT INTO charged_groups VALUES (-16, 0)";
    for (const auto key : std::span{extra_keys}.subspan(1)) {
        extra += ", (" + std::to_string(key) + ", 0)";
    }
    take(reopened.execute(extra));
    const auto groups = take(reopened.query("SELECT bucket, COUNT(*) FROM charged_groups GROUP BY bucket"));
    require(groups.rows.size() == 19 &&
                groups.rows.front().values == std::vector<Value>{std::int64_t{-16}, std::int64_t{4}} &&
                groups.rows[1].values == std::vector<Value>{std::int64_t{0}, std::int64_t{kRows}} &&
                groups.rows[17].values == std::vector<Value>{std::int64_t{16}, std::int64_t{4}} &&
                groups.rows.back().values == std::vector<Value>{std::int64_t{17}, std::int64_t{1}},
            "signed slot collisions and a growing paged tree preserve the original count buckets");
    for (std::size_t bucket = 1; bucket <= 15; ++bucket) {
        require(groups.rows[bucket + 1].values ==
                    std::vector<Value>{static_cast<std::int64_t>(bucket), std::int64_t{1}},
                "every new representative keeps its exact signed key and count");
    }
    const auto repeated = take(reopened.query("SELECT bucket, COUNT(*) FROM charged_groups GROUP BY bucket"));
    require(std::ranges::equal(repeated.rows, groups.rows, {}, &Row::values, &Row::values),
            "a grouping larger than the witness cap keeps ordinary counts on subsequent scans");

    take(reopened.execute("INSERT INTO charged_dimension VALUES (-16), (16), (16)"));
    // Independent ordinary signed matcher and native grouping map account for every comparison,
    // including the late new representatives, same-slot collisions and duplicate right keys.
    constexpr std::array<std::int64_t, 5> right_keys{0, 1, -16, 16, 16};
    std::vector<std::size_t> right{0, 1, 2, 3, 4};
    std::size_t debit = right.size();
    std::ranges::sort(right, [&](std::size_t left, std::size_t other) {
        ++debit;
        return right_keys[left] == right_keys[other] ? left < other : right_keys[left] < right_keys[other];
    });
    const auto less = [&](std::int64_t left, std::int64_t other) {
        ++debit;
        return left < other;
    };
    std::map<std::int64_t, std::size_t, std::remove_cvref_t<decltype(less)>> expected_groups(less);
    std::size_t matched = 0;
    const auto visit = [&](std::int64_t key) {
        ++debit;
        const auto first =
            std::lower_bound(right.cbegin(), right.cend(), key, [&](std::size_t other, std::int64_t value) {
                ++debit;
                return right_keys[other] < value;
            });
        for (auto item = first; item != right.cend(); ++item) {
            ++debit;
            if (right_keys[*item] != key) {
                break;
            }
            debit += 3;
            ++expected_groups[key];
            ++matched;
        }
    };
    for (std::size_t row = 0; row < kRows; ++row) {
        visit(0);
    }
    for (const auto key : extra_keys) {
        visit(key);
    }
    require(expected_groups.size() == 4 && matched > glifistore::detail::PagedSqlCells::kResidentEntries,
            "the exact grouping oracle crosses the paged threshold and four topologies");
    constexpr std::size_t budget = 10'000'000;
    const auto cardinality = expected_groups.size();
    const auto available = budget - debit - (2 * matched + cardinality);
    const auto counts = available / (matched + cardinality);
    const auto direct = (available % (matched + cardinality)) / cardinality;
    std::string sql = "SELECT SUM(g.payload)";
    for (std::size_t index = 0; index < counts; ++index) {
        sql += ", COUNT(*)";
    }
    for (std::size_t index = 0; index < direct; ++index) {
        sql += ", d.id";
    }
    constexpr auto suffix = " FROM charged_groups g JOIN charged_dimension d ON g.bucket=d.id GROUP BY d.id";
    const auto actual = take(reopened.query(sql + suffix));
    require(actual.rows.size() == cardinality, "phase replay retains every ordinary representative");
    std::size_t position = 0;
    for (const auto& [key, count] : expected_groups) {
        std::vector<Value> expected{std::int64_t{0}};
        expected.resize(1 + counts, static_cast<std::int64_t>(count));
        expected.resize(1 + counts + direct, key);
        require(actual.rows[position++].values == expected,
                "the bounded phase replay fits the ordinary comparison budget and exact ordered aggregates");
    }
    const auto rejected = reopened.query(sql + ", d.id" + suffix);
    require(!rejected && rejected.error().code == ErrorCode::limit &&
                rejected.error().message == "statement exceeds 10 million execution steps",
            "one extra group projection exceeds the independently charged multi-topology budget");

    // The full logical intermediate cap still governs a terminal fold with only one matched key.
    take(
        reopened.execute("INSERT INTO charged_dimension VALUES (0),(0),(0),(0),(0),(0),(0),(0),(0),(0),(0)"));
    const auto crowded = reopened.query("SELECT d.id, COUNT(*), SUM(g.payload)" + std::string(suffix));
    require(!crowded && crowded.error().code == ErrorCode::limit &&
                crowded.error().message == "JOIN intermediate exceeds row or cell limit",
            "the terminal fold retains complete pair admission before grouping");
}

/// Checks dense group counts across cache slots, incomplete calibration and signed bounds.
void dense_grouping_key_intervals() {
    using namespace glifistore;
    constexpr std::size_t kBatch = 128;
    constexpr std::size_t kRows = 4 * kBatch;
    std::string insert = "INSERT INTO dense_groups VALUES (?)";
    for (std::size_t row = 1; row < kBatch; ++row) {
        insert += ", (?)";
    }
    const auto verify = [&](std::span<const std::int64_t> keys, bool delayed = false) {
        auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
        take(db.execute("CREATE TABLE dense_groups (bucket BIGINT NOT NULL) STORAGE HYBRID"));
        auto writer = take(db.begin_transaction());
        std::vector<std::int64_t> counts(keys.size());
        std::array<Value, kBatch> batch;
        for (std::size_t row = 0; row < kRows; ++row) {
            const auto key = delayed && row < kBatch ? 0 : row % keys.size();
            batch[row % kBatch] = keys[key];
            ++counts[key];
            if (row % kBatch == kBatch - 1) {
                take(writer.execute(insert, batch));
            }
        }
        success(writer.commit());
        const auto check = [&] {
            const auto result = take(db.query("SELECT bucket, COUNT(*) FROM dense_groups GROUP BY bucket"));
            require(result.rows.size() == keys.size(), "dense grouping emits each present key");
            for (std::size_t index = 0; index < keys.size(); ++index) {
                require(result.rows[index].values == std::vector<Value>{keys[index], counts[index]},
                        "dense grouping preserves signed key order and exact counts");
            }
            const auto page = take(db.query("SELECT bucket, COUNT(*) FROM dense_groups GROUP BY bucket "
                                            "ORDER BY bucket DESC OFFSET 1 ROWS FETCH NEXT 1 ROW ONLY"));
            const auto penultimate = keys.size() - 2;
            require(page.rows.size() == 1 && page.rows.front().values ==
                                                 std::vector<Value>{keys[penultimate], counts[penultimate]},
                    "dense grouping pages the same ordered cardinalities");
        };
        check();
        success(db.consolidate());
        check();
    };
    constexpr std::array<std::int64_t, 4> crosses_zero{-2, -1, 0, 1};
    constexpr std::array<std::int64_t, 4> missing_key{-2, -1, 1, 2};
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    constexpr std::array<std::int64_t, 2> lower{smallest, smallest + 1};
    constexpr std::array<std::int64_t, 2> upper{largest - 1, largest};
    constexpr std::array<std::int64_t, 2> full_width{smallest, largest};
    verify(crosses_zero);
    verify(crosses_zero, true);
    verify(missing_key);
    verify(lower);
    verify(upper);
    verify(full_width);
}

/// Checks that HAVING preserves ordered-prefix overflow on BIGINT SUM.
void select_having_groups(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::string_view kGroupedPage =
        "SELECT g, SUM(amount) AS total FROM grouped_sales WHERE having = ? GROUP BY g "
        "HAVING SUM(amount) > ? ORDER BY total DESC OFFSET ? ROWS FETCH NEXT ? ROWS ONLY";
    const std::array<Value, 4> page_parameters{std::int64_t{7}, std::int64_t{0}, std::int64_t{1},
                                               std::int64_t{1}};
    const auto verify_page = [&](auto& owner, std::int64_t group, std::int64_t total) {
        const auto page = take(owner.query(kGroupedPage, page_parameters));
        require(page.columns == std::vector<std::string>{"g", "total"} && page.rows.size() == 1 &&
                    page.rows.front().values == std::vector<Value>{group, total},
                "HAVING filters groups before ordered OFFSET and FETCH");
    };
    const auto verify_one = [](const Result<QueryResult>& result, Value value, std::string_view message) {
        require(result && result->rows.size() == 1 &&
                    result->rows.front().values == std::vector<Value>{value},
                message);
    };
    const auto error_is = [](const Result<QueryResult>& result, ErrorCode code, std::string_view message) {
        require(!result && result.error().code == code, message);
    };

    const auto path = scratch.path() / "grouped-sales.gsdb";
    {
        DatabaseOptions options{.max_workers = 2, .enable_parallel_queries = true};
        options.parallel_thresholds.select_materialization_min_rows = 1;
        options.parallel_thresholds.select_materialization_min_cells = 1;
        auto database = take(Database::open(path, options));
        take(database.execute("CREATE TABLE grouped_sales (g BIGINT, amount BIGINT, having BIGINT)"));
        verify_one(database.query("SELECT COUNT(*) FROM grouped_sales HAVING COUNT(*) = 0"), std::int64_t{0},
                   "HAVING sees an empty implicit group");
        verify_one(database.query("SELECT CASE WHEN TRUE THEN 23 ELSE SUM(amount) END FROM grouped_sales"),
                   std::int64_t{23}, "an aggregate in an unchosen arm establishes the empty global group");
        require(take(database.query("SELECT COUNT(*) FROM grouped_sales GROUP BY g HAVING COUNT(*) = 0"))
                    .rows.empty(),
                "empty input creates no explicit groups");
        take(database.execute("INSERT INTO grouped_sales VALUES "
                              "(0, -4, 7), (1, 10, 7), (1, 5, 7), (2, NULL, 7), (3, -1, 7), (4, 20, 7), "
                              "(NULL, -1, 7)"));
        verify_page(database, 1, 15);
        success(database.consolidate());
        verify_page(database, 1, 15);
        auto old = take(database.begin_transaction());
        take(database.execute("INSERT INTO grouped_sales VALUES (1, 10, 7), (1, 100, 8)"));
        verify_page(database, 4, 20);
        verify_page(old, 1, 15);

        const auto unordered_page = take(database.query("SELECT g FROM grouped_sales GROUP BY g HAVING g = 1 "
                                                        "OFFSET 1 ROW FETCH NEXT ROW ONLY"));
        require(unordered_page.rows.empty(), "unordered pagination counts only admitted groups");
        verify_one(database.query("SELECT 1 / g FROM grouped_sales GROUP BY g HAVING g = 1"), std::int64_t{1},
                   "discarded group projections never run");
        verify_one(database.query("SELECT COUNT(*) FROM grouped_sales GROUP BY g HAVING g IS NULL"),
                   std::int64_t{1}, "HAVING can test a NULL grouping key");
        verify_one(
            database.query("SELECT COUNT(*) FROM grouped_sales WHERE amount > 999 HAVING COUNT(*) = 0"),
            std::int64_t{0}, "WHERE removes all rows before HAVING tests the global group");
        verify_one(database.query("SELECT 42 FROM grouped_sales WHERE FALSE HAVING TRUE"), std::int64_t{42},
                   "HAVING alone implies grouping even without aggregate calls");
        require(take(database.query("SELECT COUNT(*) FROM grouped_sales WHERE amount > 999 "
                                    "HAVING SUM(amount) >= 0"))
                    .rows.empty(),
                "an UNKNOWN HAVING result rejects its group");
        require(take(database.query("SELECT COUNT(*) FROM grouped_sales HAVING 1 / 0 > 0 "
                                    "FETCH FIRST 0 ROWS ONLY"))
                    .rows.empty(),
                "zero FETCH binds HAVING without runtime evaluation");
        const auto skipped_group =
            database.query("SELECT COUNT(*) FROM grouped_sales HAVING 1 / 0 > 0 OFFSET 1 ROW");
        require(!skipped_group && skipped_group.error().message == "invalid BIGINT division",
                "HAVING is evaluated before an unordered OFFSET can skip its group");
        error_is(
            database.query("SELECT COUNT(*) FROM grouped_sales HAVING amount > 0 FETCH FIRST 0 ROWS ONLY"),
            ErrorCode::invalid_argument, "ungrouped HAVING column rejected during binding");
        error_is(database.query("SELECT COUNT(*) AS n FROM grouped_sales HAVING n > 0"),
                 ErrorCode::invalid_argument, "projection aliases cannot resolve in HAVING");
        error_is(database.query("SELECT COUNT(*) FROM grouped_sales HAVING COUNT(SUM(amount)) > 0"),
                 ErrorCode::invalid_argument, "HAVING disallows nested aggregates");
        error_is(database.query("SELECT COUNT(*) FROM grouped_sales HAVING 1"), ErrorCode::invalid_argument,
                 "HAVING must be a nullable BOOLEAN expression");
        error_is(database.query("SELECT COUNT(*) FROM grouped_sales HAVING"), ErrorCode::syntax,
                 "HAVING requires an expression");
        error_is(database.query("SELECT COUNT(*) FROM grouped_sales HAVING TRUE HAVING FALSE"),
                 ErrorCode::syntax, "HAVING may occur only once");
        error_is(database.query(kGroupedPage, std::span{page_parameters}.first(3)),
                 ErrorCode::invalid_argument, "HAVING and pagination use call-local parameter arity");
    }
    auto reopened = take(Database::open(path));
    verify_page(reopened, 4, 20);
    auto memory = take(Database::open(":memory:"));
    take(memory.execute("CREATE TABLE sum_having (amount BIGINT)"));
    take(memory.execute("INSERT INTO sum_having VALUES (9223372036854775807), (1), (-1)"));
    const auto overflow = memory.query("SELECT COUNT(*) FROM sum_having HAVING SUM(amount) > 0");
    require(!overflow && overflow.error().code == ErrorCode::invalid_argument &&
                overflow.error().message == "BIGINT overflow",
            "HAVING preserves ordered-prefix overflow on BIGINT SUM");
}

/// Checks that no-match DELETE retains its write conflict observation.
void borrowed_delete_input() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(
        database.execute("CREATE TABLE remove_items (id BIGINT PRIMARY KEY, divisor BIGINT) STORAGE HYBRID"));
    take(database.execute("INSERT INTO remove_items VALUES (1, 1), (2, 0)"));
    success(database.consolidate());
    take(database.execute("INSERT INTO remove_items VALUES (3, 2), (4, 3)"));

    auto pinned = take(database.begin_transaction());
    auto writer = take(database.begin_transaction());
    const auto late_error = writer.execute("DELETE FROM remove_items WHERE id = 1 OR 1 / divisor > 1");
    require(!late_error && late_error.error().message == "invalid BIGINT division",
            "DELETE reports a later predicate error after an earlier match");
    const auto prior = take(writer.query("SELECT id FROM remove_items"));
    require(prior.rows.size() == 4, "failed DELETE leaves the complete private base and delta visible");
    const auto removed = take(writer.execute("DELETE FROM remove_items WHERE id = 1 OR id = 3"));
    require(removed.affected_rows == 2, "DELETE removes matches from both base and delta");
    const auto survivors = take(writer.query("SELECT id FROM remove_items"));
    require(survivors.rows.size() == 2 && survivors.rows[0].values == std::vector<Value>{std::int64_t{2}} &&
                survivors.rows[1].values == std::vector<Value>{std::int64_t{4}},
            "DELETE retains surviving base and delta rows in logical input order");
    success(writer.commit());
    require(take(pinned.query("SELECT id FROM remove_items")).rows.size() == prior.rows.size(),
            "the pinned snapshot retains rows removed by later publication");

    auto no_op = take(database.begin_transaction());
    require(take(no_op.execute("DELETE FROM remove_items WHERE id < 0")).affected_rows == 0,
            "delta-only DELETE with no matches reports zero affected rows");
    take(database.execute("UPDATE remove_items SET divisor = 5 WHERE id = 2"));
    const auto conflict = no_op.commit();
    require(!conflict && conflict.error().code == ErrorCode::conflict,
            "no-match DELETE retains its write conflict observation");
    require(take(database.execute("DELETE FROM remove_items")).affected_rows == 2 &&
                take(database.query("SELECT id FROM remove_items")).rows.empty(),
            "DELETE of all rows publishes an empty table");
}

/// Checks parallel SELECT sees the transaction's private delta only in that transaction.
void parallel_select_materialization(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::int64_t base_rows = 1031;
    constexpr DatabaseOptions options{.max_workers = 4,
                                      .enable_parallel_queries = true,
                                      .enable_catalog_wide_consolidation = true,
                                      .enable_parallel_select_scans = false};
    const auto path = scratch.path() / "parallel-engine.gsdb";
    auto serial = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    std::optional<Database> opened(take(Database::open(path, options)));
    auto& parallel = *opened;
    std::string insert = "INSERT INTO samples VALUES ";
    // Over 4,096 base cells and an uneven tail across 16 worker tasks.
    for (std::int64_t id = 0; id < base_rows; ++id) {
        if (id != 0) {
            insert += ',';
        }
        const auto label =
            id % 11 == 0 ? "NULL" : "'retained text payload number " + std::to_string(id) + "'";
        const auto amount = id % 3 == 0   ? "10000000000000000.0"
                            : id % 3 == 1 ? "1.0"
                                          : "-10000000000000000.0";
        insert += '(' + std::to_string(id) + ',' + label + ',' + amount + ',' +
                  (id % 2 == 0 ? "TRUE" : "FALSE") + ')';
    }
    for (auto* database : {&serial, &parallel}) {
        take(database->execute("CREATE TABLE samples (id BIGINT PRIMARY KEY, label TEXT, amount DOUBLE, "
                               "enabled BOOLEAN) STORAGE HYBRID"));
        take(database->execute("CREATE TABLE companion (id BIGINT PRIMARY KEY) STORAGE COLUMN"));
        take(database->execute("INSERT INTO companion VALUES (7)"));
        take(database->execute(insert));
        success(database->consolidate());
        take(database->execute("INSERT INTO samples VALUES (1031, 'first delta row', 2.0, TRUE), "
                               "(1032, NULL, 3.0, TRUE), (1033, 'last delta row', 4.0, FALSE)"));
    }
    const auto same_result = [](const QueryResult& expected, const QueryResult& actual) {
        require(expected.columns == actual.columns && expected.rows.size() == actual.rows.size() &&
                    expected.affected_rows == actual.affected_rows,
                "parallel and serial SELECT result shapes agree");
        for (std::size_t row = 0; row < expected.rows.size(); ++row) {
            require(expected.rows[row].values == actual.rows[row].values,
                    "parallel SELECT preserves the serial value and row sequence");
        }
    };
    for (const auto sql : {"SELECT * FROM samples",
                           "SELECT id, label FROM samples WHERE id >= 1029 "
                           "OFFSET 1 ROW FETCH FIRST 4 ROWS ONLY",
                           "SELECT id, label FROM samples WHERE label IS NOT NULL "
                           "ORDER BY id DESC OFFSET 1 ROW FETCH NEXT 7 ROWS ONLY",
                           "SELECT enabled, SUM(amount) AS subtotal, COUNT(label) AS named FROM samples "
                           "GROUP BY enabled ORDER BY enabled DESC",
                           "SELECT label, COUNT(*) AS n FROM samples WHERE id >= 1010 "
                           "GROUP BY label ORDER BY label ASC NULLS FIRST",
                           "SELECT COUNT(*), SUM(amount), COUNT(label) FROM samples",
                           "SELECT COUNT(*), SUM(amount) FROM samples WHERE FALSE",
                           "SELECT id, 1 / (id - 1031) FROM samples FETCH FIRST ROW ONLY",
                           "SELECT id, 1 / (id - 1031) FROM samples ORDER BY id FETCH FIRST 0 ROWS ONLY"}) {
        same_result(take(serial.query(sql)), take(parallel.query(sql)));
    }
    const auto failing_sql = "SELECT id, 1 / (id - 1031) FROM samples ORDER BY id FETCH FIRST ROW ONLY";
    const auto serial_error = serial.query(failing_sql);
    const auto parallel_error = parallel.query(failing_sql);
    require(!serial_error && !parallel_error && serial_error.error().code == parallel_error.error().code &&
                serial_error.error().message == parallel_error.error().message &&
                serial_error.error().offset == parallel_error.error().offset,
            "parallel SELECT preserves traversal-dependent SQL error outcomes");

    auto pinned = take(parallel.begin_transaction());
    auto pending = take(parallel.begin_transaction());
    take(pending.execute("INSERT INTO samples VALUES (1034, 'private text row', 5.0, TRUE)"));
    auto owned = take(pending.execute("SELECT label FROM samples WHERE id = 1034"));
    require(owned.rows.size() == 1 && take(owned.rows[0].get<std::string>(0)).get() == "private text row" &&
                take(parallel.query("SELECT label FROM samples WHERE id = 1034")).rows.empty(),
            "parallel SELECT sees the transaction's private delta only in that transaction");
    success(pending.commit());
    const auto old = take(pinned.query("SELECT id FROM samples WHERE id >= 1031"));
    same_result(take(serial.query("SELECT id FROM samples WHERE id >= 1031")), old);
    const auto newest = take(parallel.execute("SELECT id FROM samples WHERE id >= 1031"));
    require(newest.rows.size() == 4 && take(newest.rows.back().get<std::int64_t>(0)).get() == 1034,
            "parallel SELECT through execute sees the newly published delta row");
    take(parallel.execute("DELETE FROM samples WHERE id = 1034"));
    require(take(owned.rows[0].get<std::string>(0)).get() == "private text row",
            "parallel SELECT results retain owning text after the source changes");

    const auto read = "SELECT id, label FROM samples WHERE id >= 1000 ORDER BY id";
    const auto expected = take(serial.query(read));
    // Consolidate again because the preceding DELETE produced an ordinary row candidate.
    success(parallel.consolidate());
    Result<QueryResult> other;
    std::jthread reader([&] { other = parallel.query(read); });
    const auto current = take(parallel.query(read));
    reader.join();
    same_result(expected, current);
    same_result(expected, take(std::move(other)));

    pinned.rollback();
    opened.reset();
    const auto reopened = take(Database::open(path, options));
    same_result(expected, take(reopened.query(read)));
    same_result(take(serial.query("SELECT id FROM companion")),
                take(reopened.query("SELECT id FROM companion")));
}

/// Checks typed references borrow result-owned values after database lifetime.
void result_value_ownership() {
    using namespace glifistore;
    QueryResult result;
    {
        auto database = take(Database::open(":memory:"));
        take(database.execute("CREATE TABLE owned (id BIGINT, name TEXT)"));
        take(database.execute("INSERT INTO owned VALUES (42, 'retained')"));
        result = take(database.query("SELECT id, name FROM owned"));
    }
    require(result.rows.size() == 1, "result rows survive database destruction");
    const auto id = take(result.rows[0].get<std::int64_t>(0));
    const auto name = take(result.rows[0].get<std::string>(1));
    require(id.get() == 42 && name.get() == "retained" &&
                std::addressof(name.get()) == std::get_if<std::string>(&result.rows[0].values[1]),
            "typed references borrow result-owned values after database lifetime");
}

/// Checks that borrowed TEXT comparison preserves NULL and full bytewise comparison.
void borrowed_expression_operands() {
    using namespace glifistore;
    std::string label(96, 'q');
    label[47] = '\0';
    label[48] = '\'';
    label.back() = 'z';
    auto smaller = label;
    smaller.back() = 'y';

    QueryResult retained;
    {
        auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
        take(database.execute("CREATE TABLE items (id BIGINT PRIMARY KEY, body TEXT, alternate TEXT, "
                              "divisor BIGINT) STORAGE HYBRID"));
        take(database.execute("INSERT INTO items VALUES (1, ?, ?, 0), (2, NULL, ?, 0)", label, smaller,
                              label));
        success(database.consolidate());
        take(database.execute("INSERT INTO items VALUES (3, ?, ?, 0), (4, ?, ?, 0)", label, label, smaller,
                              label));

        std::array<Value, 1> bound{label};
        const auto truth = take(database.query(
            "SELECT id, body = ? AS matched, body IS NULL AS missing FROM items ORDER BY id", bound));
        require(truth.rows.size() == 4 &&
                    truth.rows[0].values == std::vector<Value>{std::int64_t{1}, true, false} &&
                    truth.rows[1].values == std::vector<Value>{std::int64_t{2}, std::monostate{}, true} &&
                    truth.rows[2].values == std::vector<Value>{std::int64_t{3}, true, false} &&
                    truth.rows[3].values == std::vector<Value>{std::int64_t{4}, false, false},
                "borrowed TEXT comparison preserves NULL and full bytewise comparison");
        retained = take(database.query(
            "SELECT id, body FROM items WHERE body = ? AND body >= alternate ORDER BY id", bound));
        require(retained.rows.size() == 2 && take(retained.rows[0].get<std::int64_t>(0)).get() == 1 &&
                    take(retained.rows[1].get<std::int64_t>(0)).get() == 3,
                "comparison operands stay valid across base and delta rows");

        const auto counts = take(database.query(
            "SELECT COUNT(body), COUNT(?), COUNT('quoted '' literal'), COUNT(divisor + 1) FROM items",
            bound));
        require(counts.rows.size() == 1 &&
                    counts.rows[0].values == std::vector<Value>{std::int64_t{3}, std::int64_t{4},
                                                                std::int64_t{4}, std::int64_t{4}},
                "COUNT observes nullable columns, parameters, literals and computed members");
        const auto eager = database.query("SELECT id FROM items WHERE FALSE AND 1 / divisor > 0");
        require(!eager && eager.error().message == "invalid BIGINT division",
                "AND still evaluates its right operand after a false left operand");
        const auto precedence =
            database.query("SELECT id FROM items WHERE 9223372036854775807 + id > 0 OR 1 / divisor > 0");
        require(!precedence && precedence.error().message == "BIGINT overflow",
                "a left operand failure precedes a right operand failure");

        take(database.execute("UPDATE items SET body = alternate, alternate = body WHERE id = 1"));
        const auto swapped = take(database.query("SELECT body, alternate FROM items WHERE id = 1"));
        require(swapped.rows.size() == 1 && swapped.rows[0].values == std::vector<Value>{smaller, label},
                "UPDATE retains independent owned assignment values before changing its source row");
    }
    require(take(retained.rows[0].get<std::string>(1)).get() == label &&
                take(retained.rows[1].get<std::string>(1)).get() == label,
            "projected TEXT remains owned after inputs and the database are destroyed");
}

/// Checks keyed updates, simultaneous assignments and preservation of the prior row on failure.
void memory_primary_key_updates() {
    using namespace glifistore;
    constexpr std::string_view rotate =
        "UPDATE cycle SET a = b, b = c + 1, c = d, d = e, e = f, f = g, g = h, h = i, i = a WHERE a > 0";
    for (const auto columns : {"a BIGINT, b BIGINT", "b BIGINT, a BIGINT"}) {
        auto source = take(Database::open(":memory:"));
        take(source.execute(std::string{"CREATE TABLE cycle ("} + columns +
                            ", c BIGINT, d BIGINT, e BIGINT, f BIGINT, g BIGINT, h BIGINT, i BIGINT)"));
        take(source.execute("INSERT INTO cycle (a,b,c,d,e,f,g,h,i) VALUES "
                            "(1,2,3,4,5,6,7,8,9), (10,NULL,12,13,14,15,16,17,18), (0,7,8,9,10,11,12,13,14)"));
        require(take(source.execute(rotate)).affected_rows == 2,
                "reordered UPDATE sources retain the original predicate");
        const auto result = take(source.query("SELECT a,b,h,i FROM cycle ORDER BY i"));
        require(result.rows.size() == 3 &&
                    result.rows[0].values == std::vector<Value>{std::int64_t{2}, std::int64_t{4},
                                                                std::int64_t{9}, std::int64_t{1}} &&
                    result.rows[1].values == std::vector<Value>{std::monostate{}, std::int64_t{13},
                                                                std::int64_t{18}, std::int64_t{10}} &&
                    result.rows[2].values == std::vector<Value>{std::int64_t{0}, std::int64_t{7},
                                                                std::int64_t{13}, std::int64_t{14}},
                "inline and overflow RHS ordinals read the old row in each schema");
    }
    auto db = take(Database::open(":memory:"));
    take(db.execute("CREATE TABLE ordered_points (id BIGINT PRIMARY KEY, score BIGINT NOT NULL, "
                    "peer BIGINT NOT NULL) STORAGE HYBRID"));
    take(db.execute("INSERT INTO ordered_points VALUES (10, 3, 7), (20, 5, 11), (30, 9, 13)"));
    take(db.execute("CREATE TABLE unordered_points (id BIGINT PRIMARY KEY, score BIGINT)"));
    take(db.execute("INSERT INTO unordered_points VALUES (30, 3), (10, 5), (20, 9)"));

    auto old = take(db.begin_transaction());
    auto ordered = take(db.begin_transaction());
    auto unordered = take(db.begin_transaction());
    const auto exact_row = [](auto& connection, std::int64_t key) {
        const std::array parameters{Value{key}};
        const auto result =
            take(connection.query("SELECT score, peer FROM ordered_points WHERE id = ?", parameters));
        require(result.rows.size() == 1, "primary key identifies exactly one row");
        return result.rows.front().values;
    };

    const auto assigned = take(ordered.execute(
        "UPDATE ordered_points SET score = peer + ? * (score - 1), peer = score * ? + 2 WHERE ? = id", 2, 4,
        10));
    require(assigned.affected_rows == 1 &&
                exact_row(ordered, 10) == std::vector<Value>{std::int64_t{11}, std::int64_t{14}},
            "both nested assignments read the original matched row");
    require(
        take(ordered.execute("UPDATE ordered_points SET score = score + 1 WHERE id = ?", 10)).affected_rows ==
                1 &&
            exact_row(ordered, 10) == std::vector<Value>{std::int64_t{12}, std::int64_t{14}} &&
            exact_row(db, 10) == std::vector<Value>{std::int64_t{3}, std::int64_t{7}},
        "repeated point updates observe private writes only in their transaction");
    const auto failed =
        ordered.execute("UPDATE ordered_points SET score = peer, peer = 1 / (id - id) WHERE id = 10");
    require(!failed && failed.error().message == "invalid BIGINT division" &&
                exact_row(ordered, 10) == std::vector<Value>{std::int64_t{12}, std::int64_t{14}},
            "a later assignment error preserves the prior private row");
    const auto missing = ordered.execute("UPDATE ordered_points SET score = ? WHERE id = 999");
    const auto unbound = ordered.execute("UPDATE ordered_points SET score = absent WHERE id = 999");
    const auto duplicate = ordered.execute("UPDATE ordered_points SET score = 1, score = 2 WHERE id = 999");
    const auto incompatible = ordered.execute("UPDATE ordered_points SET score = absent WHERE id = 'text'");
    const auto excess = ordered.execute("UPDATE ordered_points SET score = 1 WHERE id = 999", 1);
    require(!missing && missing.error().message == "missing SQL parameter" && !unbound &&
                unbound.error().message == "unknown column: absent" && !duplicate &&
                duplicate.error().message == "duplicate UPDATE assignment" && !incompatible &&
                incompatible.error().message == "comparison requires compatible operand types" && !excess &&
                excess.error().message == "SQL parameter count mismatch" &&
                take(ordered.execute("UPDATE ordered_points SET score = 1 / (id - id) WHERE id = 999"))
                        .affected_rows == 0 &&
                take(ordered.execute("UPDATE ordered_points SET score = 1 WHERE id = NULL")).affected_rows ==
                    0,
            "point misses preserve SQL binding, parameter checks and conditional evaluation");

    require(take(unordered.execute("UPDATE unordered_points SET score = score * 3 WHERE id = ?", 10))
                        .affected_rows == 1 &&
                take(unordered.execute("UPDATE unordered_points SET score = score + 20 WHERE id > 10"))
                        .affected_rows == 2,
            "nonordered keys and predicates with several matches update the intended rows");
    success(unordered.commit());
    success(ordered.commit());
    const auto unordered_rows = take(db.query("SELECT id, score FROM unordered_points ORDER BY id"));
    require(unordered_rows.rows.size() == 3 &&
                unordered_rows.rows[0].values == std::vector<Value>{std::int64_t{10}, std::int64_t{15}} &&
                unordered_rows.rows[1].values == std::vector<Value>{std::int64_t{20}, std::int64_t{29}} &&
                unordered_rows.rows[2].values == std::vector<Value>{std::int64_t{30}, std::int64_t{23}} &&
                exact_row(db, 10) == std::vector<Value>{std::int64_t{12}, std::int64_t{14}} &&
                exact_row(old, 10) == std::vector<Value>{std::int64_t{3}, std::int64_t{7}},
            "disjoint writers merge and the pinned snapshot retains its values");
    const auto duplicate_key = db.execute("UPDATE ordered_points SET id = 20 WHERE id = 10");
    require(
        !duplicate_key && duplicate_key.error().code == ErrorCode::constraint &&
            take(db.execute("UPDATE ordered_points SET id = 25 WHERE id = 10")).affected_rows == 1 &&
            take(db.execute("UPDATE ordered_points SET score = score + 100 WHERE id = 25")).affected_rows ==
                1 &&
            take(db.query("SELECT id FROM ordered_points WHERE id = 10")).rows.empty(),
        "key-changing updates enforce uniqueness and subsequent lookups follow the changed key");
    success(db.consolidate());
    require(exact_row(db, 25) == std::vector<Value>{std::int64_t{112}, std::int64_t{14}} &&
                take(db.execute("UPDATE ordered_points SET score = score + 2 WHERE id = 20")).affected_rows ==
                    1 &&
                take(db.query("SELECT SUM(score), COUNT(*) FROM ordered_points")).rows.front().values ==
                    std::vector<Value>{std::int64_t{128}, std::int64_t{3}} &&
                exact_row(old, 10) == std::vector<Value>{std::int64_t{3}, std::int64_t{7}},
            "column consolidation and subsequent updates preserve exact query results and old snapshots");

    take(db.execute("CREATE TABLE text_points (id TEXT PRIMARY KEY, score BIGINT)"));
    const std::string binary_key{"a\0b", 3};
    const std::array text_probe{Value{binary_key}};
    take(db.execute("INSERT INTO text_points VALUES (?, 1), ('a', 2)", binary_key));
    require(
        take(db.execute("UPDATE text_points SET score = score + 5 WHERE id = ?", binary_key)).affected_rows ==
                1 &&
            take(db.query("SELECT score FROM text_points WHERE id = ?", text_probe)).rows.front().values ==
                std::vector<Value>{std::int64_t{6}} &&
            take(db.query("SELECT score FROM text_points WHERE id = 'a'")).rows.front().values ==
                std::vector<Value>{std::int64_t{2}},
        "TEXT primary keys compare every byte");

    take(db.execute("CREATE TABLE real_points (id DOUBLE PRIMARY KEY, score BIGINT)"));
    take(db.execute("INSERT INTO real_points VALUES (0.0, 1), (9007199254740992.0, 2)"));
    require(
        take(db.execute("UPDATE real_points SET score = 3 WHERE id = ?", -0.0)).affected_rows == 1 &&
            take(db.execute("UPDATE real_points SET score = 4 WHERE id = ?", std::int64_t{9007199254740993}))
                    .affected_rows == 0 &&
            take(db.execute("UPDATE real_points SET score = 5 WHERE id = ?", std::int64_t{9007199254740992}))
                    .affected_rows == 1 &&
            take(db.query("SELECT SUM(score) FROM real_points")).rows.front().values ==
                std::vector<Value>{std::int64_t{8}},
        "REAL equality admits both zeros and preserves exact comparison with BIGINT");
}

/// Checks complete key tuples across segments, private updates and pinned generations.
void composite_primary_key_mutations() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:"));
    take(db.execute("CREATE TABLE scoped_keys (tenant BIGINT, code TEXT, payload BIGINT, "
                    "PRIMARY KEY (code, tenant)) STORAGE HYBRID"));
    require(take(db.execute("INSERT INTO scoped_keys VALUES (2, 'b', 20), (1, 'a', 10), (1, 'b', 11)"))
                    .affected_rows == 3,
            "complete tuples distinguish rows that share either component");
    success(db.consolidate());
    auto pinned = take(db.begin_transaction());
    auto writer = take(db.begin_transaction());
    constexpr auto count = "SELECT COUNT(*) FROM scoped_keys";
    const auto size = [&](auto& owner) {
        return std::get<std::int64_t>(take(owner.query(count)).rows.front().values.front());
    };
    const auto duplicate = [](const Result<QueryResult>& result) {
        return !result && result.error().code == ErrorCode::constraint &&
               result.error().message == "duplicate PRIMARY KEY";
    };
    require(
        take(writer.execute("INSERT INTO scoped_keys VALUES (2, 'a', 200), (3, 'b', 300)")).affected_rows ==
            2,
        "disordered tuples cross the base and delta successfully");
    const auto duplicate_batch = writer.execute("INSERT INTO scoped_keys VALUES (3, 'a', 301), (1, 'b', 99)");
    const auto duplicate_update =
        writer.execute("UPDATE scoped_keys SET tenant = 1 WHERE code = 'b' AND tenant = 2");
    require(duplicate(duplicate_batch) && duplicate(duplicate_update) && size(writer) == 5 && size(db) == 3,
            "duplicate insertion and update preserve the previous private and published rows");

    const auto null_insert = writer.execute("INSERT INTO scoped_keys (tenant, payload) VALUES (9, 9)");
    const auto null_update = writer.execute("UPDATE scoped_keys SET tenant = NULL WHERE code = 'a'");
    require(!null_insert && null_insert.error().code == ErrorCode::constraint &&
                null_insert.error().message == "NULL violates constraint on code" && !null_update &&
                null_update.error().code == ErrorCode::constraint &&
                null_update.error().message == "NULL violates constraint on tenant" && size(writer) == 5,
            "each member of a composite key implicitly excludes NULL");

    require(
        take(writer.execute("UPDATE scoped_keys SET tenant = 3 - tenant WHERE code = 'a'")).affected_rows ==
                2 &&
            take(writer.execute("DELETE FROM scoped_keys WHERE code = 'b' AND tenant = 1")).affected_rows ==
                1 &&
            take(writer.execute("INSERT INTO scoped_keys VALUES (1, 'b', 111)")).affected_rows == 1,
        "a statement can swap tuples and a later insert can reuse a deleted key");
    success(writer.commit());
    constexpr auto ordered = "SELECT tenant, code, payload FROM scoped_keys ORDER BY code, tenant";
    const auto rows = take(db.query(ordered));
    const auto old_rows = take(pinned.query(ordered));
    const std::vector<std::vector<Value>> expected{{std::int64_t{1}, std::string{"a"}, std::int64_t{200}},
                                                   {std::int64_t{2}, std::string{"a"}, std::int64_t{10}},
                                                   {std::int64_t{1}, std::string{"b"}, std::int64_t{111}},
                                                   {std::int64_t{2}, std::string{"b"}, std::int64_t{20}},
                                                   {std::int64_t{3}, std::string{"b"}, std::int64_t{300}}};
    const std::vector<std::vector<Value>> expected_old{{std::int64_t{1}, std::string{"a"}, std::int64_t{10}},
                                                       {std::int64_t{1}, std::string{"b"}, std::int64_t{11}},
                                                       {std::int64_t{2}, std::string{"b"}, std::int64_t{20}}};
    require(std::ranges::equal(rows.rows, expected, {}, &Row::values) &&
                std::ranges::equal(old_rows.rows, expected_old, {}, &Row::values),
            "tuple publication retains exact payloads and leaves the pinned predecessor intact");
}

/// Ordered TEXT append can borrow mixed positional values and preserve ordinary rejection order.
void text_primary_key_append(const Scratch& scratch) {
    using namespace glifistore;
    constexpr auto ordered = "SELECT code, payload, note FROM text_append ORDER BY code";
    const std::string binary{"b\0x", 3};
    const std::vector<std::vector<Value>> expected{
        {std::string{"a"}, std::int64_t{1}, std::string{"old"}},
        {std::string{"aa"}, std::int64_t{7}, std::monostate{}},
        {std::string{"b"}, std::monostate{}, std::string{"two"}},
        {binary, std::int64_t{3}, std::monostate{}},
        {std::string{"c"}, std::int64_t{4}, std::string{"four"}},
    };
    const auto path = scratch.path() / "text-primary-append.gsdb";
    for (const auto& target : {std::filesystem::path{":memory:"}, path}) {
        auto db = take(Database::open(target));
        take(db.execute("CREATE TABLE text_append (code TEXT PRIMARY KEY, payload BIGINT, note VARCHAR(4))"));
        take(db.execute("INSERT INTO text_append VALUES (?, ?, ?)", std::string{"a"}, 1, std::string{"old"}));
        auto pinned = take(db.begin_transaction());
        auto writer = take(db.begin_transaction());
        constexpr auto append = "INSERT INTO text_append VALUES (?, ?, ?), (?, ?, ?)";
        take(writer.execute(append, std::string{"b"}, nullptr, std::string{"two"}, binary, 3, nullptr));
        const auto rejected = writer.execute(append, binary, 8, std::string{"dup"}, std::string{"c"}, 4,
                                             std::string{"too long"});
        require(!rejected && rejected.error().code == ErrorCode::constraint &&
                    rejected.error().message == "VARCHAR byte length exceeded on note",
                "an oversized later value wins over an earlier duplicate during ordinary validation");
        const auto null_key =
            writer.execute("INSERT INTO text_append VALUES (?, ?, ?)", nullptr, 9, std::string{"zero"});
        require(!null_key && null_key.error().message == "NULL violates constraint on code",
                "the positional path preserves the key's non-null diagnostic");
        take(writer.execute("INSERT INTO text_append VALUES (?, ?, ?)", std::string{"c"}, 4,
                            std::string{"four"}));
        take(writer.execute("INSERT INTO text_append (payload, code) VALUES (?, ?)", 7, std::string{"aa"}));
        success(writer.commit());
        require(std::ranges::equal(take(db.query(ordered)).rows, expected, {}, &Row::values) &&
                    take(pinned.query(ordered)).rows.size() == 1,
                "ordered and inverted TEXT batches publish exactly once and keep the predecessor pinned");
    }
    const auto reopened = take(Database::open(path));
    require(std::ranges::equal(take(reopened.query(ordered)).rows, expected, {}, &Row::values),
            "the exact TEXT append extent is readable after reopen");
}

/// Exercises native ordered append and inverted borrowed TEXT and DOUBLE tuples.
void composite_primary_key_append() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:"));
    take(db.execute("CREATE TABLE native_keys (a BIGINT, b BIGINT, v BIGINT NOT NULL, PRIMARY KEY (b, a))"));
    auto writer = take(db.begin_transaction());
    require(take(writer.execute("INSERT INTO native_keys VALUES (?, ?, ?), (?, ?, ?), (?, ?, ?)", 3, 1, 1, 1,
                                2, 2, 2, 2, 3))
                        .affected_rows == 3 &&
                take(writer.execute("INSERT INTO native_keys VALUES (?, ?, ?)", 1, 3, 4)).affected_rows == 1,
            "positional BIGINT batches extend private tuples in constraint order");
    const auto duplicate = writer.execute("INSERT INTO native_keys VALUES (3, 3, 5), (1, 2, 6)");
    const auto first_error = writer.execute("INSERT INTO native_keys VALUES (1, 2, 5), (8, 8, 1 / 0)");
    require(!duplicate && duplicate.error().code == ErrorCode::constraint &&
                duplicate.error().message == "duplicate PRIMARY KEY" && !first_error &&
                first_error.error().message == "invalid BIGINT division" &&
                take(writer.query("SELECT COUNT(*) FROM native_keys")).rows.front().values ==
                    std::vector<Value>{std::int64_t{4}},
            "speculative ordering falls back without changing duplicate and expression outcomes");
    require(take(writer.execute("INSERT INTO native_keys VALUES (?, ?, ?), (?, ?, ?), (?, ?, ?)", 2, 4, 5, 2,
                                0, 6, 4, 1, 7))
                        .affected_rows == 3 &&
                take(writer.query("SELECT v FROM native_keys WHERE (a, b) = (2, 0)")).rows.front().values ==
                    std::vector<Value>{std::int64_t{6}},
            "positional BIGINT append merges an inverted incoming batch with an ordered owner");
    success(writer.commit());
    success(db.consolidate());
    const auto across_native = db.execute("INSERT INTO native_keys VALUES (2, 2, 8)");
    require(!across_native && across_native.error().message == "duplicate PRIMARY KEY",
            "native base and delta share one composite constraint");

    take(db.execute(
        "CREATE TABLE borrowed_keys (code TEXT, coordinate DOUBLE, PRIMARY KEY (code, coordinate))"));
    const std::string long_key(128 * 1024, 'z');
    take(db.execute("INSERT INTO borrowed_keys VALUES (?, 0.0)", long_key));
    success(db.consolidate());
    const std::string binary{"alpha\0x", 7};
    const auto borrowed = [&] {
        const test::AllocationFailure cut{test::AllocationLimits{.maximum_bytes = 64 * 1024}};
        return db.execute("INSERT INTO borrowed_keys VALUES ('alpha', 0.0), (?, 0.0)", binary);
    }();
    require(borrowed && borrowed->affected_rows == 2,
            "inversion borrows the long base key and compares embedded zero bytes");
    const auto negative_zero = db.execute("INSERT INTO borrowed_keys VALUES (?, ?)", binary, -0.0);
    require(!negative_zero && negative_zero.error().message == "duplicate PRIMARY KEY" &&
                take(db.query("SELECT COUNT(*) FROM borrowed_keys")).rows.front().values ==
                    std::vector<Value>{std::int64_t{3}},
            "composite equality treats both signs of zero as one key component");
}

/// Compare intersecting append partitions, rank-boundary rejection and parallel sorting.
void parallel_composite_append() {
    using namespace glifistore;
    constexpr std::size_t count = 2560;
    constexpr std::size_t slice_boundary = count / 4;
    std::string sql = "INSERT INTO parallel_keys VALUES (?, ?, ?)";
    for (std::size_t row = 1; row < count; ++row) {
        sql += ", (?, ?, ?)";
    }
    const auto batch = [](auto key) {
        std::vector<Value> values;
        values.reserve(3 * count);
        for (std::size_t row = 0; row < count; ++row) {
            const auto code = static_cast<std::int64_t>(key(row));
            values.emplace_back(code);
            values.emplace_back(-code);
            values.emplace_back(code * 3);
        }
        return values;
    };
    const auto evens = batch([](std::size_t row) { return 2 * row; });
    const auto duplicate =
        batch([](std::size_t row) { return 2 * row + static_cast<std::size_t>(row != slice_boundary); });
    const auto odds = batch([](std::size_t row) { return 2 * row + 1; });
    const auto reversed = batch([](std::size_t row) { return 3 * count - row - 1; });
    const auto exercise = [&](std::size_t workers) {
        auto db =
            take(Database::open(":memory:", {.max_workers = workers,
                                             .parallel_thresholds = {.write_preparation_min_rows = 4096}}));
        take(db.execute("CREATE TABLE parallel_keys (k BIGINT, tie BIGINT, v BIGINT NOT NULL, "
                        "PRIMARY KEY (k, tie))"));
        require(take(db.execute(sql, std::span<const Value>{evens})).affected_rows == count,
                "admit the ordered prefix");
        auto pinned = take(db.begin_transaction());
        const auto rejected = db.execute(sql, std::span<const Value>{duplicate});
        require(!rejected && rejected.error().code == ErrorCode::constraint &&
                    rejected.error().message == "duplicate PRIMARY KEY",
                "a duplicate at a merge boundary retains the ordinary atomic rejection");
        require(take(db.execute(sql, std::span<const Value>{odds})).affected_rows == count &&
                    take(db.execute(sql, std::span<const Value>{reversed})).affected_rows == count,
                "merge interleaved partitions and sort an inverted incoming batch");
        require(take(pinned.query("SELECT COUNT(*) FROM parallel_keys")).rows.front().values ==
                    std::vector<Value>{static_cast<std::int64_t>(count)},
                "partition workers retain the pinned predecessor");
        return take(db.query("SELECT k, v FROM parallel_keys ORDER BY k")).rows;
    };
    const auto serial = exercise(1);
    const auto parallel = exercise(4);
    require(serial.size() == 3 * count &&
                std::ranges::equal(serial, parallel, {}, &Row::values, &Row::values),
            "parallel sorting and ordinal partitioning preserve all serial rows");
}

/// Checks optimized tuple hits, misses, key-changing fallback and snapshot ownership.
void composite_primary_key_points() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:"));
    take(db.execute("CREATE TABLE tuple_points (tenant BIGINT, code TEXT, score BIGINT NOT NULL, "
                    "peer BIGINT NOT NULL, PRIMARY KEY (code, tenant)) STORAGE ROW"));
    take(db.execute(
        "INSERT INTO tuple_points VALUES (2, 'a', 20, 200), (1, 'b', 10, 100), (3, 'b', 30, 300)"));
    auto pinned = take(db.begin_transaction());
    auto writer = take(db.begin_transaction());
    auto competing = take(db.begin_transaction());
    const auto point = [](auto& owner, std::int64_t tenant, std::string_view code) {
        const std::array keys{Value{tenant}, Value{std::string{code}}};
        return take(owner.query("SELECT score, peer FROM tuple_points WHERE (tenant, code) = (?, ?)", keys));
    };
    require(
        take(competing.execute("DELETE FROM tuple_points WHERE (tenant, code) = (1, 'b')")).affected_rows ==
            1,
        "a competing writer can prepare against the same tuple generation");
    const auto updated = writer.execute("UPDATE tuple_points SET score = peer + 1, peer = score + 2 "
                                        "WHERE (?, ?) = (tenant, code)",
                                        1, "b");
    require(updated && updated->affected_rows == 1 &&
                point(writer, 1, "b").rows.front().values ==
                    std::vector<Value>{std::int64_t{101}, std::int64_t{12}} &&
                point(db, 1, "b").rows.front().values ==
                    std::vector<Value>{std::int64_t{10}, std::int64_t{100}},
            "point assignments read the old tuple regardless of predicate component order");

    const auto miss = writer.execute("UPDATE tuple_points SET score = 1 / (score - score) "
                                     "WHERE (tenant, code) = (999, 'b')");
    const auto null_miss = writer.execute("UPDATE tuple_points SET score = 1 / (score - score) "
                                          "WHERE (tenant, code) = (NULL, 'b')");
    const auto null_delete = writer.execute("DELETE FROM tuple_points WHERE (tenant, code) = (1, NULL)");
    const auto unknown = writer.execute("UPDATE tuple_points SET score = absent "
                                        "WHERE (tenant, code) = (999, 'b')");
    const auto division = writer.execute("UPDATE tuple_points SET score = 1 / (score - score) "
                                         "WHERE (tenant, code) = (1, 'b')");
    const auto excess = writer.execute("DELETE FROM tuple_points WHERE (tenant, code) = (999, 'b')", 23);
    require(miss && miss->affected_rows == 0 && null_miss && null_miss->affected_rows == 0 && null_delete &&
                null_delete->affected_rows == 0 && !unknown &&
                unknown.error().message == "unknown column: absent" && !division &&
                division.error().message == "invalid BIGINT division" && !excess &&
                excess.error().message == "SQL parameter count mismatch",
            "tuple probes preserve binding and conditional evaluation for hits, misses and NULL");

    const auto deleted = writer.execute("DELETE FROM tuple_points WHERE (code, tenant) = ('b', 3)");
    const auto duplicate = writer.execute("UPDATE tuple_points SET code = 'a', tenant = 2 "
                                          "WHERE (tenant, code) = (1, 'b')");
    const auto changed = writer.execute("UPDATE tuple_points SET code = '0' WHERE (tenant, code) = (1, 'b')");
    require(deleted && deleted->affected_rows == 1 && !duplicate &&
                duplicate.error().code == ErrorCode::constraint &&
                duplicate.error().message == "duplicate PRIMARY KEY" && changed &&
                changed->affected_rows == 1 && point(writer, 1, "b").rows.empty() &&
                point(writer, 1, "0").rows.front().values ==
                    std::vector<Value>{std::int64_t{101}, std::int64_t{12}},
            "key edits reject collisions and find the moved key in its new order");
    success(writer.commit());
    const auto conflict = competing.commit();
    require(!conflict && conflict.error().code == ErrorCode::conflict && point(db, 3, "b").rows.empty() &&
                point(db, 2, "a").rows.front().values ==
                    std::vector<Value>{std::int64_t{20}, std::int64_t{200}} &&
                point(pinned, 3, "b").rows.front().values ==
                    std::vector<Value>{std::int64_t{30}, std::int64_t{300}} &&
                point(pinned, 1, "b").rows.front().values ==
                    std::vector<Value>{std::int64_t{10}, std::int64_t{100}},
            "a tuple deletion preserves adjacent and pinned rows and rejects a conflicting commit");
}

/// Checks complete TEXT conjunctions and the ordinary checks on adjacent predicate shapes.
void composite_text_conjunction_points() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE named (tenant TEXT, code TEXT, payload BIGINT, "
                          "PRIMARY KEY (tenant, code)) STORAGE ROW"));
    take(database.execute("INSERT INTO named VALUES ('a','p',1),('a','q',2),('b','p',3)"));
    auto reader = take(database.begin_transaction());
    const auto query = "SELECT payload FROM named WHERE ? = code AND tenant = ?";
    const auto has_payload = [&](auto& owner, std::string_view code, std::string_view tenant,
                                 std::int64_t expected) {
        const std::array keys{Value{std::string{code}}, Value{std::string{tenant}}};
        const auto result = take(owner.query(query, keys));
        return result.rows.size() == 1 && result.rows.front().values == std::vector<Value>{expected};
    };
    const std::array missing{Value{std::string{"q"}}, Value{std::string{"b"}}};
    const std::array unknown_key{Value{std::string{"p"}}, Value{}};
    require(has_payload(database, "p", "b", 3) && take(database.query(query, missing)).rows.empty() &&
                take(database.query(query, unknown_key)).rows.empty(),
            "TEXT conjunctions find reordered hits and preserve both misses and NULL");
    const auto failure = database.query("SELECT payload FROM named WHERE "
                                        "tenant='absent' AND code='p' AND 1 / 0 = 0");
    require(
        !failure && failure.error().message == "invalid BIGINT division" &&
            take(database.query("SELECT payload FROM named WHERE tenant='a' AND tenant='a'")).rows.size() ==
                2,
        "other leaves and incomplete key conjunctions retain ordinary eager evaluation");
    const std::array removed{Value{std::string{"p"}}, Value{std::string{"a"}}};
    require(
        take(database.execute("UPDATE named SET payload=9 WHERE code='p' AND tenant='b'")).affected_rows ==
                1 &&
            take(database.execute("DELETE FROM named WHERE tenant='a' AND code='p'")).affected_rows == 1 &&
            has_payload(reader, "p", "b", 3) && has_payload(database, "p", "b", 9) &&
            take(database.query(query, removed)).rows.empty(),
        "conjunction mutations publish exactly one new row state while readers keep their owner");
}

/// Checks large borrowed permutations through masking, rebasing, allocation cuts and private publication.
void composite_primary_key_permutations() {
    using namespace glifistore;
    constexpr std::int64_t initial_rows = 384;
    auto db = take(Database::open(":memory:"));
    take(db.execute("CREATE TABLE shuffled_keys (tenant BIGINT, code TEXT, score BIGINT NOT NULL, "
                    "PRIMARY KEY (tenant, code)) STORAGE ROW"));
    const auto key_code = [](std::int64_t key) {
        return std::string(48, 'x') + static_cast<char>('0' + key % 8);
    };
    const auto append = [&](auto& owner, std::span<const std::int64_t> keys, std::int64_t increment) {
        std::string sql = "INSERT INTO shuffled_keys VALUES ";
        std::vector<Value> parameters;
        parameters.reserve(3 * keys.size());
        for (const auto key : keys) {
            sql += parameters.empty() ? "(?, ?, ?)" : ", (?, ?, ?)";
            parameters.emplace_back(key / 8);
            parameters.emplace_back(key_code(key));
            parameters.emplace_back(key + increment);
        }
        return owner.execute(sql, std::span<const Value>{parameters});
    };
    std::array<std::int64_t, initial_rows> shuffled;
    for (std::size_t row = 0; row < shuffled.size(); ++row) {
        shuffled[row] = (static_cast<std::int64_t>(row) * 73) % initial_rows;
    }
    require(take(append(db, shuffled, 0)).affected_rows == shuffled.size(),
            "arbitrary encounter order admits exactly one copy of each tuple");
    const auto get = [&](auto& owner, std::int64_t key) -> std::optional<std::int64_t> {
        const std::array parameters{Value{key / 8}, Value{key_code(key)}};
        const auto result =
            take(owner.query("SELECT score FROM shuffled_keys WHERE (tenant, code) = (?, ?)", parameters));
        require(result.rows.size() <= 1, "a looked-up tuple has at most one matching row");
        return result.rows.empty()
                   ? std::nullopt
                   : std::optional{take(result.rows.front().template get<std::int64_t>(0)).get()};
    };
    constexpr auto delete_key = "DELETE FROM shuffled_keys WHERE (?, ?) = (tenant, code)";
    const auto remove = [&](auto& owner, std::int64_t key) {
        return owner.execute(delete_key, key / 8, key_code(key));
    };

    const std::array deletion{Value{std::int64_t{73 / 8}}, Value{key_code(73)}};
    std::size_t failures = 0;
    bool admitted = false;
    for (std::size_t cut = 0; cut != 128; ++cut) {
        auto attempt = take(db.begin_transaction());
        const auto staged = [&] {
            const test::AllocationFailure exhausted{cut};
            return attempt.execute(delete_key, std::span<const Value>{deletion});
        }();
        if (staged) {
            require(staged->affected_rows == 1 && !get(attempt, 73) && get(db, 73) == 73,
                    "the prepared row and permutation change only in the private owner");
            attempt.rollback();
            admitted = true;
            break;
        }
        require(staged.error().code == ErrorCode::limit && get(attempt, 73) == 73 && get(db, 73) == 73,
                "an allocation cut leaves both the tuple and its lookup unchanged");
        ++failures;
    }
    require(failures > 1 && admitted, "allocation cuts cross successful preparation of a boxed deletion");

    auto pinned = take(db.begin_transaction());
    auto writer = take(db.begin_transaction());
    for (const auto key : {0, 1, 73}) {
        require(take(remove(writer, key)).affected_rows == 1 && !get(writer, key) && get(pinned, key) == key,
                "adjacent sorted ranks and encounter gaps retain independent coordinates");
    }
    require(take(writer.execute("UPDATE shuffled_keys SET score = score + 17 WHERE (code, tenant) = (?, ?)",
                                key_code(100), 100 / 8))
                        .affected_rows == 1 &&
                get(writer, 100) == 117 && get(pinned, 100) == 100,
            "non-key edits retain the shared masked order without publishing the replacement");

    const std::array<std::int64_t, 5> next{391, 1, 387, 0, 385};
    require(take(append(writer, next, 1000)).affected_rows == next.size() && get(writer, 391) == 1391 &&
                get(writer, 1) == 1001 && get(writer, 0) == 1000 && !get(writer, 73),
            "galloping append rebases visible ordinals and retains exact old and new tuples");
    const std::array<std::int64_t, 2> cross_collision{400, 100};
    const auto rejected_old = append(writer, cross_collision, 700);
    const std::array<std::int64_t, 3> batch_collision{402, 401, 402};
    const auto rejected_batch = append(writer, batch_collision, 800);
    require(!rejected_old && rejected_old.error().message == "duplicate PRIMARY KEY" && !rejected_batch &&
                rejected_batch.error().message == "duplicate PRIMARY KEY" && !get(writer, 400) &&
                !get(writer, 401) && !get(writer, 402) && get(writer, 100) == 117,
            "old and incoming duplicates leave all private rows and their order unchanged");

    for (std::int64_t key = 2; key < 67; ++key) {
        require(take(remove(writer, key)).affected_rows == 1 && !get(writer, key),
                "repeated point deletion and gap-limit rebuilding remove the intended tuple");
    }
    success(writer.commit());
    const auto totals = take(db.query("SELECT COUNT(*) FROM shuffled_keys"));
    require(totals.rows.front().values == std::vector<Value>{std::int64_t{321}} && get(db, 0) == 1000 &&
                get(db, 100) == 117 && !get(db, 66) && !get(db, 73) && get(pinned, 0) == 0 &&
                get(pinned, 66) == 66 && get(pinned, 73) == 73 && !get(pinned, 391),
            "publication after the gap limit preserves exact counts, replacements and pinned payloads");
}

/// Reopens a consolidated tuple containing every scalar type and checks its normalized identity.
void composite_primary_key_scalars(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "scalar-primary-tuples.gsdb";
    constexpr auto sql = "INSERT INTO scalar_keys VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
    const std::array original{Value{std::int64_t{-1}},
                              Value{0.0},
                              Value{std::string{"mixed\0key", 9}},
                              Value{true},
                              Value{take(Date::parse("2000-02-29"))},
                              Value{take(Timestamp::parse("1969-12-31T23:59:59.999999Z"))},
                              Value{take(Decimal::parse("1.2"))},
                              Value{take(Time::parse("23:59:59.999999"))},
                              Value{take(TimeWithZone::parse("10:00:00-14:00"))},
                              Value{take(TimestampWithZone::parse("1970-01-01 01:29:59.999999+01:30"))},
                              Value{take(YearMonthInterval::from_coordinate(-14))},
                              Value{take(DayTimeInterval::from_coordinate(90061000001))}};
    {
        auto db = take(Database::open(path));
        auto writer = take(db.begin_transaction());
        take(writer.execute("CREATE TABLE scalar_keys (id BIGINT, real_key DOUBLE, label TEXT, "
                            "ready BOOLEAN, day DATE, local_stamp TIMESTAMP, amount DECIMAL(8,2), "
                            "clock TIME, zoned_clock TIME WITH TIME ZONE, "
                            "zoned_stamp TIMESTAMP WITH TIME ZONE, months INTERVAL YEAR TO MONTH, "
                            "elapsed INTERVAL DAY TO SECOND, PRIMARY KEY (label, id, real_key, ready, day, "
                            "local_stamp, amount, clock, zoned_clock, zoned_stamp, months, elapsed))"));
        require(take(writer.execute(sql, std::span<const Value>{original})).affected_rows == 1,
                "all scalar alternatives form one checked tuple");
        success(writer.commit());
        success(db.consolidate());
    }
    auto db = take(Database::open(path));
    const auto stored = take(db.query("SELECT * FROM scalar_keys"));
    require(stored.rows.size() == 1 && std::ranges::equal(stored.rows.front().values, original) &&
                take(stored.rows.front().get<Decimal>(6)).get().to_string() == "1.20",
            "the consolidated tuple reopens with exact typed cells and declared scale");

    auto equivalent = original;
    equivalent[1] = -0.0;
    equivalent[6] = take(Decimal::parse("1.2000"));
    equivalent[8] = take(TimeWithZone::parse("00:00:00+00:00"));
    equivalent[9] = take(TimestampWithZone::parse("1969-12-31 23:59:59.999999+00:00"));
    auto writer = take(db.begin_transaction());
    const auto duplicate = writer.execute(sql, std::span<const Value>{equivalent});
    require(!duplicate && duplicate.error().code == ErrorCode::constraint &&
                duplicate.error().message == "duplicate PRIMARY KEY",
            "equivalent numeric and zoned key components compare equal after reopen");
    equivalent.back() = take(DayTimeInterval::from_coordinate(90061000002));
    require(take(writer.execute(sql, std::span<const Value>{equivalent})).affected_rows == 1,
            "the last component can distinguish every otherwise equal component");
    writer.rollback();
    require(take(db.query("SELECT COUNT(*) FROM scalar_keys")).rows.front().values ==
                std::vector<Value>{std::int64_t{1}},
            "the rolled back tuple leaves the original durable row visible");
}

/// Compares keyed deletion with ordinary predicates and checks retained transaction snapshots.
void memory_primary_key_deletes() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:"));
    take(db.execute("CREATE TABLE keyed_delete (id BIGINT PRIMARY KEY, body TEXT) STORAGE ROW"));
    take(db.execute("CREATE TABLE scalar_delete (id BIGINT PRIMARY KEY, body TEXT) STORAGE ROW"));
    constexpr std::int64_t rows = 130;
    std::string values;
    std::vector<Value> parameters;
    for (std::int64_t id = 1; id <= rows; ++id) {
        values += id == 1 ? "(?, ?)" : ", (?, ?)";
        parameters.emplace_back(id);
        parameters.push_back(id % 5 == 0 ? Value{} : Value{std::string(45, 'a') + std::to_string(id)});
    }
    take(db.execute("INSERT INTO keyed_delete VALUES " + values, std::span<const Value>{parameters}));
    take(db.execute("INSERT INTO scalar_delete VALUES " + values, std::span<const Value>{parameters}));

    constexpr auto point_sql = "DELETE FROM keyed_delete WHERE ? = id";
    constexpr auto read_keys = "SELECT id, body FROM keyed_delete";
    auto pinned = take(db.begin_transaction());
    auto writer = take(db.begin_transaction());
    const auto original = take(pinned.query(read_keys));
    for (const auto key : {64, 65, 1, 130, 999}) {
        const auto keyed = take(writer.execute(point_sql, key));
        const auto ordinary = take(writer.execute("DELETE FROM scalar_delete WHERE id IN (?)", key));
        require(keyed.affected_rows == ordinary.affected_rows &&
                    keyed.affected_rows == (key == 999 ? 0U : 1U),
                "point and ordinary predicates remove the same keys across block boundaries");
    }
    const auto missing = writer.execute(point_sql);
    const auto excess = writer.execute(point_sql, 66, 77);
    const auto invalid = writer.execute(point_sql, 66, std::numeric_limits<double>::infinity());
    const auto unknown = writer.execute("DELETE FROM keyed_delete WHERE absent = ?", 66);
    const auto incompatible = writer.execute(point_sql, "66");
    require(!missing && missing.error().message == "missing SQL parameter" && !excess &&
                excess.error().message == "SQL parameter count mismatch" && !invalid &&
                invalid.error().message == "non-finite DOUBLE values are unsupported" && !unknown &&
                unknown.error().message == "unknown column: absent" && !incompatible &&
                incompatible.error().message == "comparison requires compatible operand types" &&
                take(writer.execute("DELETE FROM keyed_delete WHERE id = NULL")).affected_rows == 0,
            "keyed deletion preserves parameter admission, binding and NULL precedence");
    const auto survivors = take(writer.query(read_keys));
    const auto ordinary = take(writer.query("SELECT id, body FROM scalar_delete"));
    require(std::cmp_equal(survivors.rows.size(), rows - 4) &&
                std::ranges::equal(survivors.rows, ordinary.rows, {}, &Row::values, &Row::values) &&
                std::cmp_equal(take(db.query(read_keys)).rows.size(), rows),
            "private deletions preserve encounter order and every surviving value");
    success(writer.commit());
    require(std::ranges::equal(take(pinned.query(read_keys)).rows, original.rows, {}, &Row::values,
                               &Row::values) &&
                std::ranges::equal(take(db.query(read_keys)).rows, survivors.rows, {}, &Row::values,
                                   &Row::values),
            "publication preserves the full old snapshot and installs the private survivor order");

    auto miss = take(db.begin_transaction());
    require(take(miss.execute(point_sql, 65)).affected_rows == 0, "a repeated point delete misses");
    take(db.execute("UPDATE keyed_delete SET body = 'changed' WHERE id = 66"));
    const auto conflict = miss.commit();
    require(!conflict && conflict.error().code == ErrorCode::conflict,
            "a point miss retains the table write observation");

    take(db.execute("CREATE TABLE indirect_delete (id DECIMAL(8,2) PRIMARY KEY, label BIGINT)"));
    take(db.execute("INSERT INTO indirect_delete VALUES (4, 40), (1, 10), (3, 30), (2, 20)"));
    auto indirect = take(db.begin_transaction());
    const auto one = take(Decimal::parse("1.000"));
    const auto three = take(Decimal::parse("3.0"));
    constexpr auto delete_indirect = "DELETE FROM indirect_delete WHERE id = ?";
    require(take(indirect.execute(delete_indirect, one)).affected_rows == 1 &&
                take(indirect.execute(delete_indirect, three)).affected_rows == 1,
            "indirect deletion resolves exact decimal keys after logical ordinals shift");
    const auto retained = take(indirect.query("SELECT label FROM indirect_delete"));
    require(retained.rows.size() == 2 && retained.rows[0].values == std::vector<Value>{std::int64_t{40}} &&
                retained.rows[1].values == std::vector<Value>{std::int64_t{20}},
            "indirect deletion preserves physical encounter order");
    indirect.rollback();
    require(take(db.query("SELECT label FROM indirect_delete")).rows.size() == 4,
            "rollback retains all indirect key entries and rows");
}

/// Exercises ordered, gapped and disordered native primary keys through ordinary SQL.
void packed_bigint_primary_key_mutations() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE native_keys (score BIGINT NOT NULL, id BIGINT PRIMARY KEY)"));
    std::string insert = "INSERT INTO native_keys VALUES (?, ?)";
    std::vector<Value> arguments;
    std::int64_t sum = 0;
    for (std::int64_t row = 1; row <= 130; ++row) {
        if (row != 1) {
            insert += ", (?, ?)";
        }
        arguments.emplace_back(row * 6);
        arguments.emplace_back(row * 2);
        sum += row * 6;
    }
    take(db.execute(insert, std::span<const Value>{arguments}));
    auto pinned = take(db.begin_transaction());
    require(
        take(db.execute("DELETE FROM native_keys WHERE id = ?", 128)).affected_rows == 1 &&
            take(db.execute("DELETE FROM native_keys WHERE id = ?", 130)).affected_rows == 1 &&
            take(db.execute("UPDATE native_keys SET score = score + 1 WHERE id = ?", 132)).affected_rows ==
                1 &&
            take(db.execute("INSERT INTO native_keys VALUES (?, ?)", 789, 262)).affected_rows == 1,
        "packed keys support point mutation and append across logical gaps");
    const auto window = take(
        db.query("SELECT id, score FROM native_keys WHERE id >= 126 ORDER BY id FETCH FIRST 3 ROWS ONLY"));
    require(window.rows.size() == 3 &&
                window.rows[0].values == std::vector<Value>{std::int64_t{126}, std::int64_t{378}} &&
                window.rows[1].values == std::vector<Value>{std::int64_t{132}, std::int64_t{397}} &&
                window.rows[2].values == std::vector<Value>{std::int64_t{134}, std::int64_t{402}},
            "ordered windows use the survivors' logical ordinals");
    require(take(db.query("SELECT COUNT(*), SUM(score) FROM native_keys")).rows.front().values ==
                    std::vector<Value>{std::int64_t{129}, sum - 384 - 390 + 1 + 789} &&
                take(pinned.query("SELECT score FROM native_keys WHERE id = 128")).rows.front().values ==
                    std::vector<Value>{std::int64_t{384}},
            "packed block reductions skip deleted rows and the pinned owner retains them");

    const auto duplicate = db.execute("INSERT INTO native_keys VALUES (1, 129), (1, 132)");
    require(!duplicate && duplicate.error().code == ErrorCode::constraint &&
                duplicate.error().message == "duplicate PRIMARY KEY" &&
                take(db.query("SELECT id FROM native_keys WHERE id = 129")).rows.empty(),
            "inversion replay rejects a duplicate in the native prefix and rolls back the batch");
    take(db.execute("INSERT INTO native_keys VALUES (11, 129)"));
    const auto late_error = db.execute("INSERT INTO native_keys VALUES (1, 132), (1 / 0, 9999)");
    require(!late_error && late_error.error().message == "invalid BIGINT division",
            "a later VALUES error still precedes candidate key validation");
    const auto key_update = db.execute("UPDATE native_keys SET id = 132 WHERE id = 129");
    require(!key_update && key_update.error().code == ErrorCode::constraint &&
                take(db.query("SELECT score FROM native_keys WHERE id = 129")).rows.front().values ==
                    std::vector<Value>{std::int64_t{11}},
            "a rejected key update preserves the indirect packed lookup");

    success(db.consolidate());
    const auto cross_segment = db.execute("INSERT INTO native_keys VALUES (22, 129)");
    require(!cross_segment && cross_segment.error().code == ErrorCode::constraint &&
                cross_segment.error().message == "duplicate PRIMARY KEY" &&
                take(db.execute("INSERT INTO native_keys VALUES (33, 131)")).affected_rows == 1 &&
                take(db.query("SELECT score FROM native_keys WHERE id = 131")).rows.front().values ==
                    std::vector<Value>{std::int64_t{33}},
            "a packed delta checks stable keys from the consolidated base");
}

/// Compare native grouping with the same keys in nullable boxed rows and pinned readers.
void native_bigint_group_keys() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE packed_groups (id BIGINT PRIMARY KEY, category BIGINT NOT NULL)"));
    take(db.execute("CREATE TABLE boxed_groups (id BIGINT PRIMARY KEY, category BIGINT)"));
    constexpr std::array keys{std::numeric_limits<std::int64_t>::max(), std::int64_t{-1},
                              std::numeric_limits<std::int64_t>::min(), std::int64_t{0}};
    std::string values;
    std::vector<Value> arguments;
    for (std::size_t row = 0; row < 139; ++row) {
        values += row == 0 ? "(?, ?)" : ", (?, ?)";
        arguments.emplace_back(static_cast<std::int64_t>(row));
        arguments.emplace_back(keys[row % keys.size()]);
    }
    take(db.execute("INSERT INTO packed_groups VALUES " + values, std::span<const Value>{arguments}));
    take(db.execute("INSERT INTO boxed_groups VALUES " + values, std::span<const Value>{arguments}));
    auto pinned = take(db.begin_transaction());
    const auto compare_groups = [](auto& owner) {
        const auto actual = take(owner.query("SELECT category, COUNT(*), SUM(id) FROM packed_groups "
                                             "WHERE id <> 0 GROUP BY category"));
        const auto reference = take(owner.query("SELECT category, COUNT(*), SUM(id) FROM boxed_groups "
                                                "WHERE id <> 0 GROUP BY category"));
        require(actual.rows.size() == 4 &&
                    std::ranges::equal(actual.rows, reference.rows, {}, &Row::values, &Row::values),
                "signed grouping retains exact keys, ordered groups and visible members");
        for (const auto* key : {"category", "id"}) {
            const auto select = std::string("SELECT ") + key + ", COUNT(*)";
            const auto suffix =
                std::string(" AS n FROM packed_groups GROUP BY ") + key + " FETCH FIRST 80 ROWS ONLY";
            const auto counts = take(owner.query(select + suffix));
            const auto members = take(owner.query(select + " + 0" + suffix));
            require(counts.columns == members.columns &&
                        std::ranges::equal(counts.rows, members.rows, {}, &Row::values, &Row::values),
                    "native count grouping preserves the result when lookup slots collide or groups grow");
        }
        return actual;
    };
    const auto initial = compare_groups(pinned);
    for (const auto id : {63, 64}) {
        take(db.execute("DELETE FROM packed_groups WHERE id = ?", id));
        take(db.execute("DELETE FROM boxed_groups WHERE id = ?", id));
    }
    const auto surviving = compare_groups(db);
    const auto pinned_after = compare_groups(pinned);
    success(db.consolidate());
    const auto consolidated = compare_groups(db);
    require(std::ranges::equal(initial.rows, pinned_after.rows, {}, &Row::values, &Row::values) &&
                std::ranges::equal(surviving.rows, consolidated.rows, {}, &Row::values, &Row::values) &&
                surviving.rows.back().values[1] != initial.rows.back().values[1],
            "gapped and consolidated grouping remain isolated from the pinned input");
}

/// Compares count-only grouping with member-based grouping on both key routes.
void grouped_count_cardinality() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute(
        "CREATE TABLE group_counts (id BIGINT PRIMARY KEY, bucket BIGINT NOT NULL) STORAGE HYBRID"));
    take(db.execute("CREATE TABLE text_counts (id BIGINT PRIMARY KEY, bucket TEXT) STORAGE HYBRID"));
    take(db.execute("INSERT INTO group_counts VALUES (0, 3), (1, -8), (2, 0), (3, 3), (4, -8), (5, 3)"));
    take(db.execute(
        "INSERT INTO text_counts VALUES (0, 'z'), (1, NULL), (2, 'a'), (3, 'z'), (4, NULL), (5, 'z')"));
    const auto verify = [&](std::string_view table, Value key, std::int64_t count) {
        const auto suffix = " FROM " + std::string(table) +
                            " WHERE id > 0 GROUP BY bucket "
                            "OFFSET 2 ROWS FETCH NEXT ROW ONLY";
        const auto result = take(db.query("SELECT bucket, COUNT(*) AS frequency" + suffix));
        const auto reference = take(db.query("SELECT bucket, COUNT(*) + 0 AS frequency" + suffix));
        require(result.rows.size() == 1 && result.rows.front().values == std::vector<Value>{key, count} &&
                    result.columns == reference.columns &&
                    std::ranges::equal(result.rows, reference.rows, {}, &Row::values, &Row::values),
                "count-only groups preserve representative values, counts, and the streaming window");
    };
    verify("group_counts", std::int64_t{3}, 2);
    verify("text_counts", std::string("z"), 2);
    success(db.consolidate());
    verify("group_counts", std::int64_t{3}, 2);
    verify("text_counts", std::string("z"), 2);
    take(db.execute("INSERT INTO group_counts VALUES (6, 3)"));
    take(db.execute("INSERT INTO text_counts VALUES (6, 'z')"));
    verify("group_counts", std::int64_t{3}, 3);
    verify("text_counts", std::string("z"), 3);
    const auto ordered =
        take(db.query("SELECT bucket, COUNT(*) AS frequency FROM text_counts GROUP BY bucket "
                      "ORDER BY frequency DESC FETCH FIRST ROW ONLY"));
    require(ordered.rows.size() == 1 &&
                ordered.rows.front().values == std::vector<Value>{std::string("z"), std::int64_t{4}},
            "ordered grouping uses cardinalities before selecting the result window");
    const auto empty =
        take(db.query("SELECT bucket, COUNT(*) FROM text_counts WHERE id < 0 GROUP BY bucket"));
    require(empty.rows.empty(), "explicit grouping over no matching rows returns no group");
}

/// Checks that dense key resolves the final row at both signed bounds and across zero.
void dense_memory_primary_keys() {
    using namespace glifistore;
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    for (const auto first : {smallest, std::int64_t{-1}, largest - 2}) {
        auto db = take(Database::open(":memory:"));
        take(db.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, n BIGINT) STORAGE ROW"));
        take(db.execute("INSERT INTO entries VALUES (?, 0), (?, 0), (?, 0)", first, first + 1, first + 2));
        auto old = take(db.begin_transaction());
        auto write = take(db.begin_transaction());
        constexpr std::string_view update = "UPDATE entries SET n = ? WHERE id = ?";
        require(take(write.execute(update, 7, first + 2)).affected_rows == 1,
                "dense key resolves the final row at both signed bounds and across zero");
        const auto missing = first == largest - 2 ? smallest : largest;
        require(take(write.execute(update, 11, missing)).affected_rows == 0,
                "a far key does not wrap into the dense row range");
        if (first == -1) {
            take(write.execute("INSERT INTO entries VALUES (4, 0)"));
            require(take(write.execute(update, 13, 2)).affected_rows == 0 &&
                        take(write.execute(update, 17, 4)).affected_rows == 1,
                    "an ordered append with a gap replaces the dense key witness");
        }
        success(write.commit());
        const std::array<Value, 1> key{first + 2};
        const auto last = take(db.query("SELECT n FROM entries WHERE id = ?", key));
        const auto retained = take(old.query("SELECT n FROM entries WHERE id = ?", key));
        require(take(last.rows.front().get<std::int64_t>(0)) == 7 &&
                    take(retained.rows.front().get<std::int64_t>(0)) == 0,
                "point publication separates old and new values at the dense ordinal");
    }

    auto db = take(Database::open(":memory:"));
    take(db.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, n BIGINT)"));
    take(db.execute("INSERT INTO entries VALUES (?, 0), (?, 0)", smallest, largest));
    require(take(db.execute("UPDATE entries SET n = 1 WHERE id = ?", largest)).affected_rows == 1 &&
                take(db.execute("UPDATE entries SET n = 2 WHERE id = ?", smallest + 1)).affected_rows == 0,
            "a sequence spanning the signed domain requires ordered search");
}

/// Checks that a non-null decimal key count keeps point cardinality for a hit and NULL.
void memory_primary_key_reads() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:"));
    take(db.execute("CREATE TABLE point_reads (id BIGINT PRIMARY KEY, score BIGINT)"));
    take(db.execute("INSERT INTO point_reads VALUES (40, 4), (10, 1), (30, 3), (20, 2)"));
    const std::array hit{Value{std::int64_t{30}}};
    const std::array miss{Value{std::int64_t{50}}};
    const std::array null_key{Value{}};
    const auto value = take(db.query("SELECT score * 2 AS doubled FROM point_reads WHERE ? = id "
                                     "FETCH FIRST ROW ONLY",
                                     hit));
    require(value.columns == std::vector<std::string>{"doubled"} && value.rows.size() == 1 &&
                value.rows.front().values == std::vector<Value>{std::int64_t{6}},
            "point lookup preserves the physical row and projected expression");
    const auto invalid = db.query("SELECT 1 / 0 FROM point_reads WHERE id = ?", hit);
    require(!invalid && invalid.error().message == "invalid BIGINT division" &&
                take(db.query("SELECT 1 / 0 FROM point_reads WHERE id = ?", miss)).rows.empty() &&
                take(db.query("SELECT 1 / 0 FROM point_reads WHERE id = ?", null_key)).rows.empty() &&
                take(db.query("SELECT 1 / 0 FROM point_reads WHERE id = ? OFFSET 1 ROWS", hit)).rows.empty(),
            "only a projected hit evaluates a fallible expression");
    const auto bad_name =
        db.query("SELECT absent FROM point_reads WHERE id = ? FETCH FIRST 0 ROWS ONLY", hit);
    const auto unbound = db.query("SELECT score FROM point_reads WHERE id = ? FETCH FIRST 0 ROWS ONLY");
    const std::array excess{hit.front(), hit.front()};
    const auto extra = db.query("SELECT score FROM point_reads WHERE id = ? FETCH FIRST 0 ROWS ONLY", excess);
    require(!bad_name && bad_name.error().message == "unknown column: absent" && !unbound &&
                unbound.error().message == "missing SQL parameter" && !extra &&
                extra.error().message == "SQL parameter count mismatch",
            "zero-point FETCH retains binding and parameter diagnostics");
    constexpr auto count = "SELECT COUNT(*) AS matches FROM point_reads WHERE id = ? ORDER BY matches";
    require(take(db.query(count, hit)).rows.front().values == std::vector<Value>{std::int64_t{1}} &&
                take(db.query(count, miss)).rows.front().values == std::vector<Value>{std::int64_t{0}} &&
                take(db.query(count, null_key)).rows.front().values == std::vector<Value>{std::int64_t{0}},
            "filtered COUNT(*) preserves one result for a hit, miss and NULL");

    take(db.execute("CREATE TABLE decimals_at_points (id DECIMAL(8,2) PRIMARY KEY, score BIGINT)"));
    take(db.execute("INSERT INTO decimals_at_points VALUES (2, 8), (1, 5)"));
    const std::array decimal_key{Value{take(Decimal::parse("1.000"))}};
    require(take(db.query("SELECT score FROM decimals_at_points WHERE id = ?", decimal_key))
                        .rows.front()
                        .values == std::vector<Value>{std::int64_t{5}} &&
                take(db.query("SELECT COUNT(*) FROM decimals_at_points WHERE ? = id", decimal_key))
                        .rows.front()
                        .values == std::vector<Value>{std::int64_t{1}},
            "point equality and count preserve decimal identity across scales");
    require(take(db.query("SELECT COUNT(id) FROM decimals_at_points WHERE ? = id", decimal_key))
                        .rows.front()
                        .values == std::vector<Value>{std::int64_t{1}} &&
                take(db.query("SELECT COUNT(id) FROM decimals_at_points WHERE id = ?", null_key))
                        .rows.front()
                        .values == std::vector<Value>{std::int64_t{0}},
            "a non-null decimal key count keeps point cardinality for a hit and NULL");
}

/// Checks that the next size-changing point write uses the rebased extent and preserves the old snapshot.
void memory_point_extent_rebase() {
    using namespace glifistore;
    const std::string larger(8192, 'g');
    const std::string original_shrink(173, 's');
    constexpr std::string_view grow_row = "SELECT body FROM grows WHERE id = 1";
    constexpr std::string_view shrink_row = "SELECT body FROM shrinks WHERE id = 1";
    const auto body = [](auto& connection, std::string_view sql) {
        const auto result = take(connection.query(sql));
        require(result.rows.size() == 1, "the TEXT point row remains visible");
        return take(result.rows.front().template get<std::string>(0)).get();
    };

    for (const bool grow_last : {false, true}) {
        auto db = take(Database::open(":memory:"));
        take(db.execute("CREATE TABLE grows (id BIGINT PRIMARY KEY, body TEXT NOT NULL)"));
        take(db.execute("CREATE TABLE shrinks (id BIGINT PRIMARY KEY, body TEXT NOT NULL)"));
        take(db.execute("INSERT INTO grows VALUES (1, 'seed')"));
        take(db.execute("INSERT INTO shrinks VALUES (1, ?)", original_shrink));
        auto old = take(db.begin_transaction());
        auto grow = take(db.begin_transaction());
        auto shrink = take(db.begin_transaction());
        require(take(grow.execute("UPDATE grows SET body = ? WHERE id = 1", larger)).affected_rows == 1 &&
                    take(shrink.execute("UPDATE shrinks SET body = 'x' WHERE id = 1")).affected_rows == 1,
                "private point writers prepare TEXT changes of opposite sizes");
        if (grow_last) {
            success(shrink.commit());
            success(grow.commit());
        } else {
            success(grow.commit());
            success(shrink.commit());
        }
        require(body(db, grow_row) == larger && body(db, shrink_row) == "x",
                "both disjoint TEXT writes survived either publication order");

        // The large old value must fit in the rebased extent before a point edit can subtract it.
        require(take(db.execute("UPDATE grows SET body = 'reset' WHERE id = 1")).affected_rows == 1 &&
                    body(db, grow_row) == "reset" && body(db, shrink_row) == "x" &&
                    body(old, grow_row) == "seed" && body(old, shrink_row) == original_shrink,
                "the next size-changing point write uses the rebased extent and preserves the old snapshot");
        if (grow_last) {
            auto mixed = take(db.begin_transaction());
            auto disjoint = take(db.begin_transaction());
            take(mixed.execute("UPDATE grows SET body = 'mixed' WHERE id = 1"));
            take(mixed.execute("INSERT INTO grows VALUES (2, ?)", larger));
            take(mixed.execute("UPDATE grows SET body = 'appended' WHERE id = 2"));
            take(disjoint.execute("UPDATE shrinks SET body = 'disjoint' WHERE id = 1"));
            success(disjoint.commit());
            success(mixed.commit());
            const auto grown = take(db.query("SELECT id, body FROM grows ORDER BY id"));
            require(grown.rows.size() == 2 &&
                        grown.rows[0].values == std::vector<Value>{std::int64_t{1}, std::string{"mixed"}} &&
                        grown.rows[1].values ==
                            std::vector<Value>{std::int64_t{2}, std::string{"appended"}} &&
                        body(db, shrink_row) == "disjoint",
                    "point edits surrounding an append merge with a disjoint published edit");
        }
    }
}

/// Checks that contiguous COUNT reports when the remaining budget cannot cover the next projection.
void contiguous_column_count_budget(glifistore::DatabaseOptions options) {
    using namespace glifistore;
    auto database = take(Database::open(":memory:", options));
    take(database.execute("CREATE TABLE counted (n BIGINT, required BIGINT NOT NULL) STORAGE HYBRID"));
    const auto count = [&] {
        const auto result = take(database.query("SELECT COUNT(n) FROM counted"));
        return take(result.rows.front().get<std::int64_t>(0)).get();
    };
    require(count() == 0, "COUNT over an empty group returns zero");
    std::string insert = "INSERT INTO counted VALUES (NULL, 1)";
    for (std::size_t row = 1; row < 781; ++row) {
        insert += ", (1, 1)";
    }
    take(database.execute(insert));
    require(count() == 780, "contiguous COUNT handles a delta-only column");
    success(database.consolidate());
    require(count() == 780, "contiguous COUNT handles a consolidated column");
    take(database.execute(insert));

    std::string projection = "SELECT COUNT(n)";
    for (std::size_t column = 1; column < 3199; ++column) {
        projection += ", COUNT(n)";
    }
    // Each COUNT has one expression step plus two steps per member. The last
    // of 3,200 projections consumes the final unit of the 10-million-step budget.
    const auto exact = take(database.query(projection + ", COUNT(required) FROM counted"));
    require(exact.rows.size() == 1 && exact.rows.front().values.size() == 3200 &&
                std::ranges::all_of(std::span(exact.rows.front().values).first(3199),
                                    [](const Value& value) { return value == Value{std::int64_t{1560}}; }) &&
                exact.rows.front().values.back() == Value{std::int64_t{1562}},
            "nullable and required counts share the exact aggregate work limit");

    const auto exhausted = database.query(projection + (options.enable_parallel_select_scans
                                                            ? ", COUNT(n), COUNT(required) FROM counted"
                                                            : ", 0, COUNT(required) FROM counted"));
    require(!exhausted && exhausted.error().code == ErrorCode::limit &&
                exhausted.error().message == "statement exceeds 10 million execution steps",
            "contiguous COUNT reports when the remaining budget cannot cover the next projection");
}

/// Checks that parallel consolidation retains older snapshots.
void parallel_consolidation() {
    using namespace glifistore;
    require(!Database::open(":memory:", DatabaseOptions{17}), "worker limit is explicit");
    auto serial = take(Database::open(":memory:", DatabaseOptions{1}));
    auto parallel = take(Database::open(":memory:", DatabaseOptions{4}));
    const std::string schema = "CREATE TABLE samples (id BIGINT PRIMARY KEY, label TEXT, amount DOUBLE, "
                               "enabled BOOLEAN) STORAGE HYBRID";
    take(serial.execute(schema));
    take(parallel.execute(schema));
    std::string insert = "INSERT INTO samples VALUES ";
    for (int index = 0; index < 384; ++index) {
        if (index != 0) {
            insert += ',';
        }
        insert += '(' + std::to_string(index) + ", 'value-" + std::to_string(index) + "', " +
                  std::to_string(index) + ".5, TRUE)";
    }
    take(serial.execute(insert));
    take(parallel.execute(insert));
    auto old = take(parallel.begin_transaction());
    success(serial.consolidate());
    success(parallel.consolidate());
    take(serial.execute("INSERT INTO samples VALUES (384, 'tail', 384.5, FALSE)"));
    take(parallel.execute("INSERT INTO samples VALUES (384, 'tail', 384.5, FALSE)"));
    success(serial.consolidate());
    success(parallel.consolidate());
    auto serial_rows = take(serial.query("SELECT * FROM samples"));
    auto parallel_rows = take(parallel.query("SELECT * FROM samples"));
    auto by_id = [](const Row& left, const Row& right) {
        return take(left.get<std::int64_t>(0)).get() < take(right.get<std::int64_t>(0)).get();
    };
    std::ranges::sort(serial_rows.rows, by_id);
    std::ranges::sort(parallel_rows.rows, by_id);
    require(serial_rows.rows.size() == 385 && parallel_rows.rows.size() == 385,
            "parallel consolidation row count");
    for (std::size_t index = 0; index < serial_rows.rows.size(); ++index) {
        require(serial_rows.rows[index].values == parallel_rows.rows[index].values,
                "serial and parallel layout equivalence");
    }
    require(take(take(old.query("SELECT COUNT(*) FROM samples")).rows[0].get<std::int64_t>(0)).get() == 384,
            "parallel consolidation retains older snapshots");
    require(take(take(parallel.query("SELECT COUNT(*) FROM samples WHERE label = 'value-42'"))
                     .rows[0]
                     .get<std::int64_t>(0))
                    .get() == 1,
            "moved text retained exactly");
}

/// Checks that pruning retains delta ordinal with ordering and row window.
void column_statistics_pruning(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "column-bounds.gsdb";
    const auto read_count = [](auto& db, std::string_view predicate, std::span<const Value> parameters = {}) {
        std::string query = "SELECT COUNT(*) FROM samples WHERE ";
        query += predicate;
        const QueryResult count = take(db.query(query, parameters));
        return take(count.rows.front().get<std::int64_t>(0)).get();
    };
    const auto verify_mixed = [&](const Database& db) {
        constexpr std::pair<std::string_view, std::int64_t> cases[] = {
            {"id < 1", 0},
            {"1 >= id", 1},
            {"256 < id", 2},
            {"id >= 256", 3},
            {"score IS NULL", 65},
            {"score IS NOT NULL", 193},
            {"absent IS NULL", 257},
            {"absent IS NOT NULL", 1},
            {"category != 7", 2},
            {"7 <> category", 2},
            {"category = 7", 256},
            {"score = NULL", 0},
            {"id < -9223372036854775808", 0},
            {"id >= 9223372036854775807", 0},
            {"id > 255.0", 3},
            {"amount > 1500.0", 1},
        };
        for (const auto& [predicate, expected] : cases) {
            require(read_count(db, predicate) == expected, predicate);
        }
        const std::array<Value, 1> threshold{std::int64_t{256}};
        const std::array<Value, 1> null{std::monostate{}};
        require(read_count(db, "id > ?", threshold) == 2 && read_count(db, "score = ?", null) == 0,
                "base exclusion with bound BIGINT and NULL parameters");
        const auto ordered = take(db.query("SELECT id FROM samples WHERE 256 < id ORDER BY id DESC "
                                           "OFFSET 1 ROW FETCH FIRST ROW ONLY"));
        require(ordered.rows.size() == 1 &&
                    ordered.rows.front().values == std::vector<Value>{std::int64_t{257}},
                "pruning retains delta ordinal with ordering and row window");
        const auto groups = take(db.query("SELECT category, COUNT(*) FROM samples "
                                          "WHERE id > 999 GROUP BY category"));
        require(groups.rows.empty(), "excluded base and delta leave no grouped result");
        const auto empty = take(db.query("SELECT SUM(1 / 0), COUNT(*) FROM samples WHERE id > 999"));
        require(empty.rows.size() == 1 &&
                    empty.rows.front().values == std::vector<Value>{std::monostate{}, std::int64_t{0}},
                "empty aggregate does not evaluate member errors");
        const auto projection_error = db.query("SELECT unknown FROM samples WHERE id > 999");
        require(!projection_error && projection_error.error().message == "unknown column: unknown",
                "binding still rejects hidden projection");
        const auto predicate_error = db.query("SELECT id FROM samples WHERE id = 'incompatible'");
        require(!predicate_error &&
                    predicate_error.error().message == "comparison requires compatible operand types",
                "binding still rejects mismatched comparisons");
        const auto compound = db.query("SELECT id FROM samples WHERE id > 999 AND 1 / 0 = 0");
        require(!compound && compound.error().message == "invalid BIGINT division",
                "compound predicate retains scalar evaluation and its error");
    };

    {
        auto db = take(Database::open(path, DatabaseOptions{.max_workers = 4}));
        take(db.execute("CREATE TABLE samples (id BIGINT PRIMARY KEY, score BIGINT, absent BIGINT, "
                        "category BIGINT, amount DOUBLE) STORAGE HYBRID"));
        std::string insert = "INSERT INTO samples VALUES ";
        for (std::int64_t id = 1; id <= 256; ++id) {
            if (id != 1) {
                insert += ',';
            }
            insert +=
                '(' + std::to_string(id) + ',' + (id % 4 == 0 ? "NULL" : std::to_string(id)) + ",NULL,7,1.5)";
        }
        take(db.execute(insert));
        success(db.consolidate());
        auto pinned = take(db.begin_transaction());
        take(db.execute("INSERT INTO samples VALUES (257, 2000, 5, 8, 2000.5), (258, NULL, NULL, 8, 2.5)"));
        verify_mixed(db);
        require(read_count(pinned, "id > 256") == 0 && read_count(pinned, "absent IS NOT NULL") == 0,
                "older immutable base keeps its rows and statistics");
    }

    verify_mixed(take(Database::open(path)));
    // A worker count of one leaves the opt-in materialization path on scalar evaluation.
    verify_mixed(
        take(Database::open(path, DatabaseOptions{.max_workers = 1, .enable_parallel_queries = true})));
}

/// Checks virtual base scan consumes the ordinary WHERE work budget.
void pruned_where_work_budget() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:"));
    auto insert = [](std::size_t count, std::string_view token) {
        std::string sql = "INSERT INTO samples VALUES ";
        sql += token;
        for (std::size_t row = 1; row < count; ++row) {
            sql += ',';
            sql += token;
        }
        return sql;
    };
    take(db.execute("CREATE TABLE samples (n BIGINT) STORAGE HYBRID"));
    take(db.execute(insert(256, "(1)")));
    success(db.consolidate());
    take(db.execute(insert(2502, "(2)")));
    std::string query = "SELECT COUNT(*)";
    for (std::size_t column = 1; column < 3992; ++column) {
        query += ", COUNT(*)";
    }
    // 3992 * 2503 aggregate units + 3 * 2758 predicate units exhaust the budget.
    // Forgetting the 768 units for omitted base predicates would admit the query.
    const auto result = db.query(query + " FROM samples WHERE n >= 2");
    require(!result && result.error().code == ErrorCode::limit &&
                result.error().message == "statement exceeds 10 million execution steps",
            "virtual base scan consumes the ordinary WHERE work budget");
}

/// Checks a filtered count over empty input still yields one zero.
void filtered_bigint_count() {
    using namespace glifistore;
    const auto verify = [](Database& db) {
        constexpr std::array<std::pair<std::string_view, std::int64_t>, 16> cases{{
            {"n = ?", 1},
            {"? = n", 1},
            {"n != ?", 1537},
            {"? <> n", 1537},
            {"n < ?", 1024},
            {"? > n", 1024},
            {"n <= ?", 1025},
            {"? >= n", 1025},
            {"n > ?", 513},
            {"? < n", 513},
            {"n >= ?", 514},
            {"? <= n", 514},
            {"n = -9223372036854775808", 512},
            {"n = 9223372036854775807", 1},
            {"n IS NULL", 513},
            {"n IS NOT NULL", 1538},
        }};
        const std::array<Value, 1> zero{std::int64_t{0}};
        const std::string prefix = "SELECT COUNT(*) AS matches FROM candidates WHERE ";
        for (const auto& [clause, expected] : cases) {
            const auto parameters = clause.find('?') == std::string_view::npos ? std::span<const Value>{}
                                                                               : std::span<const Value>{zero};
            const auto ordinary =
                take(db.query(prefix + std::string(clause) + " ORDER BY matches", parameters));
            const auto reference =
                take(db.query(prefix + "(" + std::string(clause) + ") OR FALSE", parameters));
            const auto present = take(db.query("SELECT COUNT(k) AS matches FROM candidates WHERE " +
                                                   std::string(clause) + " ORDER BY matches",
                                               parameters));
            require(ordinary.rows.size() == 1 && reference.rows.size() == 1 &&
                        ordinary.rows.front().values == std::vector<Value>{expected} &&
                        ordinary.rows.front().values == reference.rows.front().values &&
                        present.columns == ordinary.columns && present.rows.size() == 1 &&
                        present.rows.front().values == ordinary.rows.front().values,
                    clause);
            const auto projected_prefix = "SELECT k, n FROM candidates WHERE ";
            const auto direct = take(db.query(projected_prefix + std::string(clause), parameters));
            const auto interpreted =
                take(db.query(projected_prefix + ("(" + std::string(clause) + ") OR FALSE"), parameters));
            require(direct.columns == interpreted.columns &&
                        direct.rows.size() == static_cast<std::size_t>(expected) &&
                        std::ranges::equal(direct.rows, interpreted.rows, {}, &Row::values, &Row::values),
                    clause);
        }
        const std::array<Value, 1> null{std::monostate{}};
        const auto null_parameter = take(db.query(prefix + "? <= n", null));
        require(null_parameter.rows.front().values == std::vector<Value>{std::int64_t{0}},
                "NULL comparison contributes no matches");
        require(take(db.query("SELECT k, n FROM candidates WHERE ? <= n", null)).rows.empty(),
                "NULL comparison produces no ordinary SELECT rows");
        require(take(db.query(prefix + "n > 0 OFFSET 1 ROW")).rows.empty() &&
                    take(db.query(prefix + "n > 0 FETCH FIRST 0 ROWS ONLY")).rows.empty(),
                "the optimized aggregate still applies the existing row window");
        require(take(db.query("SELECT COUNT(n) FROM candidates WHERE n IS NULL")).rows.front().values ==
                        std::vector<Value>{std::int64_t{0}} &&
                    take(db.query("SELECT COUNT(k) FROM candidates WHERE n >= 0 OFFSET 1 ROW")).rows.empty(),
                "nullable operands and the existing window retain their semantics");
        const auto incompatible = db.query(prefix + "n = 'text' FETCH FIRST 0 ROWS ONLY");
        require(!incompatible &&
                    incompatible.error().message == "comparison requires compatible operand types",
                "binding errors still precede zero FETCH");
    };

    for (const bool workers : {false, true}) {
        auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 2,
                                                                  .enable_parallel_queries = workers,
                                                                  .enable_parallel_select_scans = false}));
        take(db.execute("CREATE TABLE candidates (k BIGINT NOT NULL, n BIGINT) STORAGE HYBRID"));
        const auto empty = take(db.query("SELECT COUNT(*) FROM candidates WHERE n >= 0"));
        require(empty.rows.front().values == std::vector<Value>{std::int64_t{0}},
                "a filtered count over empty input still yields one zero");
        constexpr std::string_view block = "(0, -9223372036854775808), (0, -1), (1, 1), (1, NULL)";
        std::string insert = "INSERT INTO candidates VALUES " + std::string(block);
        for (std::size_t repetition = 1; repetition < 512; ++repetition) {
            insert += ", ";
            insert += block;
        }
        take(db.execute(insert));
        success(db.consolidate());
        take(db.execute("INSERT INTO candidates VALUES (2, 9223372036854775807), (2, 0), (2, NULL)"));
        verify(db);
    }
}

/// Checks that scalar filtered counts match exact nullable and nonnullable reference results.
void filtered_scalar_cardinality() {
    using namespace glifistore;
    const std::string filter = " FROM states AS p WHERE p.label = ? AND p.approved IS TRUE";
    const std::array<Value, 1> parameters{std::string{"target"}};
    const auto verify = [&](auto& owner, std::int64_t matches, std::int64_t present) {
        const std::array<std::pair<std::string_view, std::int64_t>, 3> projections{
            {{"COUNT(*)", matches}, {"COUNT(p.id)", matches}, {"COUNT(p.n)", present}}};
        for (const auto& [projection, expected] : projections) {
            const auto select = "SELECT " + std::string(projection);
            const auto direct = take(owner.query(select + " AS n" + filter + " ORDER BY n", parameters));
            const auto computed =
                take(owner.query(select + " + 0 AS n" + filter + " ORDER BY n", parameters));
            require(direct.columns == std::vector<std::string>{"n"} && direct.columns == computed.columns &&
                        direct.rows.size() == 1 && computed.rows.size() == 1 &&
                        direct.rows.front().values == std::vector<Value>{expected} &&
                        direct.rows.front().values == computed.rows.front().values,
                    "scalar filtered counts match exact nullable and nonnullable reference results");
        }
    };

    for (const bool materialized : {false, true}) {
        DatabaseOptions options{.max_workers = 2, .enable_parallel_queries = materialized};
        options.parallel_thresholds.select_materialization_min_rows = 1;
        options.parallel_thresholds.select_materialization_min_cells = 1;
        auto database = take(Database::open(":memory:", options));
        take(database.execute("CREATE TABLE states (id BIGINT NOT NULL, label TEXT, approved BOOLEAN, "
                              "n BIGINT) STORAGE HYBRID"));
        verify(database, 0, 0);
        take(database.execute("INSERT INTO states VALUES (1, 'target', TRUE, 1), "
                              "(2, 'target', TRUE, NULL), (3, 'target', NULL, 3), (4, NULL, TRUE, 4)"));
        verify(database, 2, 1);
        success(database.consolidate());
        auto pinned = take(database.begin_transaction());
        take(database.execute("INSERT INTO states VALUES (5, 'target', TRUE, 5), (6, 'miss', TRUE, 6)"));
        verify(database, 3, 2);
        verify(pinned, 2, 1);
        const std::array<Value, 1> unknown_label{std::monostate{}};
        const auto no_matches = take(database.query("SELECT COUNT(*)" + filter, unknown_label));
        require(no_matches.rows.size() == 1 &&
                    no_matches.rows.front().values == std::vector<Value>{std::int64_t{0}},
                "an UNKNOWN comparison on nonempty input produces one zero count");

        require(take(database.query("SELECT DISTINCT COUNT(p.id) AS n" + filter +
                                        " ORDER BY n OFFSET 1 ROW FETCH NEXT ROW ONLY",
                                    parameters))
                    .rows.empty(),
                "DISTINCT and ordered windows count global aggregates rather than matching rows");
        require(take(database.query("SELECT COUNT(*)" + filter + " OFFSET 1 ROW", parameters)).rows.empty(),
                "unordered OFFSET skips the global aggregate");
        const std::string failing = "SELECT COUNT(*) FROM states WHERE "
                                    "CASE WHEN id = 6 THEN 1 / (id - id) > 0 ELSE approved END";
        const auto rejected = database.query(failing + " OFFSET 1 ROW");
        require(!rejected && rejected.error().code == ErrorCode::invalid_argument &&
                    rejected.error().message == "invalid BIGINT division",
                "the final predicate failure precedes skipping the aggregate");
        const auto zero_fetch = take(database.query(failing + " FETCH FIRST 0 ROWS ONLY"));
        require(zero_fetch.columns.size() == 1 && zero_fetch.rows.empty(),
                "zero FETCH binds the count and predicate without evaluating them");
        const auto unknown = database.query(
            "SELECT COUNT(*) FROM states WHERE unknown_column IS NULL FETCH FIRST 0 ROWS ONLY");
        require(!unknown && unknown.error().message == "unknown column: unknown_column",
                "binding errors precede zero FETCH for scalar filtered counts");
    }
}

/// Checks that scalar COUNT(column) charges the additional column visit for every match.
void filtered_scalar_cardinality_budget() {
    using namespace glifistore;
    // At 2,151 rows, 4,649 work units per match plus one aggregate visit equal the statement cap.
    constexpr std::size_t rows = 2'151;
    constexpr std::size_t units_per_match = 4'649;
    static_assert(rows * units_per_match + 1 == 10'000'000);
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE counted (id BIGINT NOT NULL)"));
    std::string insert = "INSERT INTO counted VALUES (1)";
    for (std::size_t row = 1; row < rows; ++row) {
        insert += ", (1)";
    }
    take(database.execute(insert));

    // A TEXT equality charges three expression visits and one unit per 64 inspected bytes.
    std::string text((units_per_match - 4) * 64, 'x');
    const std::array<Value, 2> star_args{text, text};
    constexpr auto star_query = "SELECT COUNT(*) FROM counted WHERE ? = ?";
    constexpr auto column_query = "SELECT COUNT(id) FROM counted WHERE ? = ?";
    const std::vector<Value> expected{static_cast<std::int64_t>(rows)};
    require(take(database.query(star_query, star_args)).rows.front().values == expected,
            "scalar COUNT(*) succeeds exactly at the statement work cap");
    const auto over_budget = database.query(column_query, star_args);
    require(!over_budget && over_budget.error().code == ErrorCode::limit &&
                over_budget.error().message == "statement exceeds 10 million execution steps",
            "scalar COUNT(column) charges the additional column visit for every match");

    // Remove one comparison unit per row to leave exactly enough for the bound column visit.
    text.resize(text.size() - 64);
    const std::array<Value, 2> column_args{text, text};
    require(take(database.query(column_query, column_args)).rows.front().values == expected,
            "scalar COUNT(column) succeeds exactly at the statement work cap");
}

/// Checks that a nullable comparison parameter matches no native BIGINT rows.
void dense_native_bigint_filtered_count() {
    using namespace glifistore;
    for (const std::size_t participants : {1U, 2U}) {
        DatabaseOptions options{.max_workers = participants};
        options.parallel_thresholds.select_scan_min_rows = 5;
        auto db = take(Database::open(":memory:", options));
        take(db.execute("CREATE TABLE single_key (n BIGINT NOT NULL) STORAGE ROW"));
        take(db.execute("CREATE TABLE paired_keys (other BIGINT NOT NULL, n BIGINT NOT NULL) STORAGE ROW"));
        std::string first = "INSERT INTO single_key VALUES ";
        std::string second = "INSERT INTO paired_keys VALUES ";
        for (std::int64_t row = 0; row < 131; ++row) {
            if (row != 0) {
                first += ", ";
                second += ", ";
            }
            const auto key = row == 63   ? std::numeric_limits<std::int64_t>::min()
                             : row == 64 ? std::numeric_limits<std::int64_t>::max()
                                         : row % 7 - 3;
            first += "(" + std::to_string(key) + ")";
            second += "(" + std::to_string(row) + ", " + std::to_string(key) + ")";
        }
        take(db.execute(first));
        take(db.execute(second));
        constexpr std::array<std::pair<std::string_view, std::int64_t>, 10> predicates{{
            {"n = ?", 19},
            {"n <> ?", 112},
            {"n < ?", 56},
            {"? >= n", 75},
            {"? < n", 56},
            {"n >= ?", 75},
            {"n = -9223372036854775808", 1},
            {"n = 9223372036854775807", 1},
            {"n IS NULL", 0},
            {"n IS NOT NULL", 131},
        }};
        const std::array<Value, 1> zero{std::int64_t{0}};
        for (const auto* table : {"single_key", "paired_keys"}) {
            for (const auto* expression : {"COUNT(*)", "COUNT(n)"}) {
                const auto prefix =
                    std::string("SELECT ") + expression + " AS matches FROM " + table + " WHERE ";
                for (const auto& [clause, expected] : predicates) {
                    const auto parameters =
                        clause.contains('?') ? std::span<const Value>{zero} : std::span<const Value>{};
                    const auto result = take(db.query(prefix + std::string(clause), parameters));
                    const auto reference =
                        take(db.query(prefix + "(" + std::string(clause) + ") OR FALSE", parameters));
                    require(result.rows.size() == 1 && reference.rows.size() == 1 &&
                                result.rows.front().values == std::vector<Value>{expected} &&
                                result.rows.front().values == reference.rows.front().values,
                            clause);
                }
                const std::array<Value, 1> null{std::monostate{}};
                const auto unknown = take(db.query(prefix + "n >= ?", std::span<const Value>{null}));
                require(unknown.rows.front().values == std::vector<Value>{std::int64_t{0}},
                        "a nullable comparison parameter matches no native BIGINT rows");
            }
        }
    }
}

/// Compares joined write masks with serial effects, errors and retained snapshots.
void parallel_write_predicate_preparation() {
    using namespace glifistore;
    constexpr std::int64_t rows = 1027;
    constexpr std::int64_t base_rows = 83;

    struct Schedule {
        std::size_t participants;
        std::size_t threshold;
        bool enabled;
    };

    constexpr std::array schedules{Schedule{1, 65, true}, Schedule{4, 65, true}, Schedule{4, 2048, true},
                                   Schedule{4, 65, false}};
    const auto same_rows = [](const auto& left, const auto& right) {
        return std::ranges::equal(left, right, {}, &Row::values, &Row::values);
    };
    for (const bool mixed : {false, true}) {
        for (const auto& schedule : schedules) {
            DatabaseOptions options{.max_workers = schedule.participants,
                                    .enable_parallel_writes = schedule.enabled};
            options.parallel_thresholds.write_preparation_min_rows = schedule.threshold;
            auto db = take(Database::open(":memory:", options));
            const auto schema =
                mixed ? "CREATE TABLE write_mask_rows (id BIGINT PRIMARY KEY, marker BIGINT, "
                        "score BIGINT NOT NULL) STORAGE HYBRID"
                      : "CREATE TABLE write_mask_rows (id BIGINT PRIMARY KEY, marker BIGINT NOT NULL, "
                        "score BIGINT NOT NULL) STORAGE ROW";
            take(db.execute(schema));
            const auto append = [&](std::int64_t first, std::int64_t last) {
                std::string sql = "INSERT INTO write_mask_rows VALUES ";
                std::vector<Value> values;
                values.reserve(static_cast<std::size_t>(last - first) * 3);
                for (auto id = first; id < last; ++id) {
                    sql += id == first ? "(?, ?, ?)" : ", (?, ?, ?)";
                    values.emplace_back(id);
                    if (id == 63) {
                        values.emplace_back(std::numeric_limits<std::int64_t>::min());
                    } else if (id == 64) {
                        values.emplace_back(std::numeric_limits<std::int64_t>::max());
                    } else if (mixed && id % 7 == 0) {
                        values.emplace_back();
                    } else {
                        values.emplace_back(id % 11 - 5);
                    }
                    values.emplace_back(id);
                }
                require(take(db.execute(sql, std::span<const Value>{values})).affected_rows ==
                            static_cast<std::size_t>(last - first),
                        "create the exact write-preparation fixture");
            };
            append(0, mixed ? base_rows : rows);
            if (mixed) {
                success(db.consolidate());
                append(base_rows, rows);
            }
            constexpr auto all = "SELECT id, marker, score FROM write_mask_rows ORDER BY id";
            const auto original = take(db.query(all)).rows;
            auto pinned = take(db.begin_transaction());
            auto updater = take(db.begin_transaction());
            auto eraser = take(db.begin_transaction());

            auto updated = original;
            std::vector<Row> without_nulls;
            std::vector<Row> survivors;
            std::size_t affected = 0;
            for (std::size_t i = 0; i < original.size(); ++i) {
                if (const auto* marker = std::get_if<std::int64_t>(&original[i].values[1])) {
                    without_nulls.push_back(original[i]);
                    if (*marker >= -2) {
                        survivors.push_back(original[i]);
                    }
                    if (*marker >= 0) {
                        updated[i].values[1] = *marker - 1;
                        updated[i].values[2] = *marker;
                        ++affected;
                    }
                }
            }
            require(take(updater.execute("UPDATE write_mask_rows SET marker = marker - 1, score = marker "
                                         "WHERE ? <= marker",
                                         0))
                                .affected_rows == affected &&
                        same_rows(take(updater.query(all)).rows, updated),
                    "matching rows use their own original marker for both replacements");
            const auto failing_update = updater.execute("UPDATE write_mask_rows SET score = 1 / (id - id) "
                                                        "WHERE marker >= ?",
                                                        0);
            require(!failing_update && failing_update.error().message == "invalid BIGINT division" &&
                        same_rows(take(updater.query(all)).rows, updated),
                    "a selected RHS failure leaves earlier private work intact");
            const auto excess = eraser.execute("DELETE FROM write_mask_rows WHERE marker < ?", -2, 0);
            const auto unsupported = eraser.execute("DELETE FROM write_mask_rows WHERE marker < 0 OR "
                                                    "1 / (1026 - id) > 0");
            require(!excess && excess.error().message == "SQL parameter count mismatch" && !unsupported &&
                        unsupported.error().message == "invalid BIGINT division" &&
                        same_rows(take(eraser.query(all)).rows, original),
                    "late binding counts and fallible predicates preserve the prior candidate");
            require(
                take(eraser.execute("DELETE FROM write_mask_rows WHERE marker IS NULL")).affected_rows ==
                        original.size() - without_nulls.size() &&
                    same_rows(take(eraser.query(all)).rows, without_nulls) &&
                    take(eraser.execute("DELETE FROM write_mask_rows WHERE marker < ?", -2)).affected_rows ==
                        without_nulls.size() - survivors.size() &&
                    same_rows(take(eraser.query(all)).rows, survivors),
                "nullable and signed masks preserve the exact encounter-ordered survivors");
            eraser.rollback();

            if (mixed && schedule.enabled && schedule.threshold <= static_cast<std::size_t>(rows)) {
                const std::string text(1U << 20U, 'x');
                const std::array<Value, 3> parameters{text, text, std::numeric_limits<std::int64_t>::min()};
                const auto work = updater.execute("UPDATE write_mask_rows SET score = CASE WHEN ? = ? THEN "
                                                  "score ELSE 0 END WHERE marker >= ?",
                                                  parameters);
                require(!work && work.error().code == ErrorCode::limit &&
                            work.error().message == "statement exceeds 10 million execution steps" &&
                            same_rows(take(updater.query(all)).rows, updated),
                        "predicate debit remains interleaved with RHS work at the execution limit");
            }
            success(updater.commit());
            require(same_rows(take(db.query(all)).rows, updated) &&
                        same_rows(take(pinned.query(all)).rows, original),
                    "publication and rollback preserve both exact catalog generations");
        }
    }
}

/// Refuses a large optional mask while a small ordinary point-shaped rebuild can still succeed.
void parallel_write_mask_allocation_fallback() {
    using namespace glifistore;
    constexpr std::int64_t batch_size = 512;
    constexpr std::int64_t rows = 16384;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 4}));
    take(db.execute(
        "CREATE TABLE write_mask_limit (id BIGINT PRIMARY KEY, marker BIGINT NOT NULL) STORAGE ROW"));
    std::string sql = "INSERT INTO write_mask_limit VALUES (?, ?)";
    for (std::int64_t index = 1; index < batch_size; ++index) {
        sql += ", (?, ?)";
    }
    auto writer = take(db.begin_transaction());
    std::vector<Value> values;
    values.reserve(batch_size * 2U);
    for (std::int64_t first = 0; first < rows; first += batch_size) {
        values.clear();
        for (std::int64_t id = first; id < first + batch_size; ++id) {
            values.emplace_back(id);
            values.emplace_back(id);
        }
        take(writer.execute(sql, std::span<const Value>{values}));
    }
    success(writer.commit());
    const auto result = [&] {
        const test::AllocationFailure ceiling{test::AllocationLimits{.maximum_bytes = 1536}};
        return db.execute("UPDATE write_mask_limit SET marker = marker + 1 WHERE marker = 0");
    }();
    require(result && result->affected_rows == 1 &&
                take(db.query("SELECT marker FROM write_mask_limit WHERE id = 0")).rows.front().values ==
                    std::vector<Value>{std::int64_t{1}},
            "allocation refusal for 2048 mask bytes falls back to one private BIGINT block edit");
}

/// Compare typed write preparation with ordinary selections across boxed base and delta rows.
void parallel_typed_write_predicates() {
    using namespace glifistore;
    constexpr std::size_t rows = 133;
    constexpr std::size_t base_rows = 83;
    constexpr std::int64_t exact_integer = 9007199254740993;
    const std::array<Value, 12> first{std::int64_t{9007199254740992},
                                      9007199254740992.0,
                                      std::string{"a\0\x80", 3},
                                      false,
                                      take(Date::parse("2000-02-29")),
                                      take(Timestamp::parse("1969-12-31T23:59:59.999999Z")),
                                      take(Decimal::parse("1.2")),
                                      take(Time::parse("10:22:30")),
                                      take(TimeWithZone::parse("10:00:00-14:00")),
                                      take(TimestampWithZone::parse("1970-01-01 01:00:00+01:00")),
                                      take(YearMonthInterval::from_coordinate(-12)),
                                      take(DayTimeInterval::from_coordinate(-1))};
    const std::array<Value, 12> second{exact_integer,
                                       9007199254740994.0,
                                       std::string{"a\0z", 3},
                                       true,
                                       take(Date::parse("2000-03-01")),
                                       take(Timestamp::parse("1970-01-01T00:00:00Z")),
                                       take(Decimal::parse("2.5")),
                                       take(Time::parse("10:22:31")),
                                       take(TimeWithZone::parse("00:00:00.000001+00:00")),
                                       take(TimestampWithZone::parse("1970-01-01 00:00:00.000001+00:00")),
                                       take(YearMonthInterval::from_coordinate(17)),
                                       take(DayTimeInterval::from_coordinate(1))};

    struct Predicate {
        std::string_view expression;
        std::vector<Value> arguments{};
    };

    const std::array predicates{
        Predicate{"label IS NULL"},
        Predicate{"on_day IS NOT NULL"},
        Predicate{"id IS NOT NULL"},
        Predicate{"real_no = NULL"},
        Predicate{"flag IS FALSE"},
        Predicate{"flag IS NOT TRUE"},
        Predicate{"flag IS UNKNOWN"},
        Predicate{"flag IS NOT UNKNOWN"},
        Predicate{"? < signed_no", {first[1]}},
        Predicate{"real_no > ?", {exact_integer}},
        Predicate{"label < ?", {first[2]}},
        Predicate{"long_label IS DISTINCT FROM ?", {std::string(129, 'q')}},
        Predicate{"long_label >= ?", {std::string(64, 'q')}},
        Predicate{"on_day >= ?", {second[4]}},
        Predicate{"? >= at_stamp", {first[5]}},
        Predicate{"amount = ?", {take(Decimal::parse("1.2000"))}},
        Predicate{"civil > ?", {first[7]}},
        Predicate{"wall_time IS NOT DISTINCT FROM ?", {take(TimeWithZone::parse("00:00:00+00:00"))}},
        Predicate{"moment = ?", {take(TimestampWithZone::parse("1969-12-31 19:00:00-05:00"))}},
        Predicate{"months <= ?", {first[10]}},
        Predicate{"elapsed <> ?", {second[11]}},
        Predicate{"amount IS DISTINCT FROM ?", {Value{}}}};

    const auto load = [&](Database& db) {
        take(db.execute(
            "CREATE TABLE typed_write_masks (id BIGINT PRIMARY KEY, signed_no BIGINT, "
            "real_no DOUBLE, label VARCHAR(20), flag BOOLEAN, on_day DATE, at_stamp TIMESTAMP, "
            "amount DECIMAL(12,4), civil TIME, wall_time TIME WITH TIME ZONE, "
            "moment TIMESTAMP WITH TIME ZONE, months INTERVAL YEAR TO MONTH, "
            "elapsed INTERVAL DAY TO SECOND, long_label TEXT, score BIGINT NOT NULL) STORAGE HYBRID"));
        const auto append = [&](std::size_t begin, std::size_t end) {
            std::string sql = "INSERT INTO typed_write_masks VALUES ";
            std::vector<Value> parameters;
            parameters.reserve((end - begin) * 15);
            for (auto row = begin; row < end; ++row) {
                if (row != begin) {
                    sql += ", ";
                }
                sql += "(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
                parameters.emplace_back(static_cast<std::int64_t>(row));
                for (std::size_t column = 0; column < first.size(); ++column) {
                    const auto selection = row + column;
                    parameters.push_back(selection % 9 == 0   ? Value{}
                                         : selection % 2 == 0 ? first[column]
                                                              : second[column]);
                }
                parameters.push_back(row % 7 == 0 ? Value{} : Value{std::string(63 + row % 4 * 66, 'q')});
                parameters.emplace_back(static_cast<std::int64_t>(row));
            }
            take(db.execute(sql, std::span<const Value>{parameters}));
        };
        append(0, base_rows);
        success(db.consolidate());
        append(base_rows, rows);
    };
    auto serial = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    load(serial);
    DatabaseOptions options{.max_workers = 4};
    options.parallel_thresholds.write_preparation_min_rows = 65;
    auto parallel = take(Database::open(":memory:", options));
    load(parallel);
    constexpr auto all = "SELECT id, score FROM typed_write_masks ORDER BY id";
    const auto original = take(serial.query(all)).rows;
    auto pinned = take(parallel.begin_transaction());
    for (const auto& test : predicates) {
        const auto predicate = std::string(test.expression);
        const auto expected = take(serial.query(
            "SELECT id FROM typed_write_masks WHERE " + predicate + " ORDER BY id", test.arguments));
        std::array<bool, rows> matched{};
        for (const auto& row : expected.rows) {
            const auto id = std::get<std::int64_t>(row.values.front());
            require(id >= 0 && id < static_cast<std::int64_t>(rows), "serial oracle row ordinal");
            matched[static_cast<std::size_t>(id)] = true;
        }
        auto updated = original;
        std::vector<Row> survivors;
        for (std::size_t row = 0; row < original.size(); ++row) {
            if (matched[row]) {
                updated[row].values[1] = static_cast<std::int64_t>(1000 + row);
            } else {
                survivors.push_back(original[row]);
            }
        }

        auto updater = take(parallel.begin_transaction());
        auto eraser = take(parallel.begin_transaction());
        const auto arguments = std::span<const Value>{test.arguments};
        require(
            take(updater.execute("UPDATE typed_write_masks SET score = id + 1000 WHERE " + predicate,
                                 arguments))
                        .affected_rows == expected.rows.size() &&
                std::ranges::equal(take(updater.query(all)).rows, updated, {}, &Row::values, &Row::values),
            test.expression);
        require(
            take(eraser.execute("DELETE FROM typed_write_masks WHERE " + predicate, arguments))
                        .affected_rows == expected.rows.size() &&
                std::ranges::equal(take(eraser.query(all)).rows, survivors, {}, &Row::values, &Row::values),
            test.expression);
        updater.rollback();
        eraser.rollback();
    }
    require(std::ranges::equal(take(pinned.query(all)).rows, original, {}, &Row::values, &Row::values) &&
                std::ranges::equal(take(parallel.query(all)).rows, original, {}, &Row::values, &Row::values),
            "typed predicate preparations preserve every original row after rollback");
}

/// Verify the variable TEXT debit is charged at the original work boundary before applying each RHS.
void parallel_write_text_debit() {
    using namespace glifistore;
    constexpr std::size_t rows = 640;
    constexpr std::size_t rhs_text_work = 15616;
    static_assert(rows * (rhs_text_work + 9) == 10'000'000);
    const std::string body(64, 'x');
    const std::string accepted(rhs_text_work * 64, 'a');
    const std::string rejected(accepted.size() + 64, 'a');
    // Length determines the debit even though the differing first byte settles the comparison.
    const std::array<Value, 3> fits{accepted, std::string(accepted.size(), 'b'), body};
    const std::array<Value, 3> exceeds{rejected, std::string(rejected.size(), 'b'), body};
    for (const std::size_t participants : {1U, 4U}) {
        DatabaseOptions options{.max_workers = participants};
        options.parallel_thresholds.write_preparation_min_rows = 65;
        auto db = take(Database::open(":memory:", options));
        take(db.execute("CREATE TABLE text_debit_rows (id BIGINT PRIMARY KEY, body TEXT NOT NULL, "
                        "score BIGINT NOT NULL) STORAGE ROW"));
        std::string insert = "INSERT INTO text_debit_rows VALUES (?, ?, 0)";
        std::vector<Value> parameters;
        parameters.reserve(rows * 2);
        for (std::size_t row = 0; row < rows; ++row) {
            if (row != 0) {
                insert += ", (?, ?, 0)";
            }
            parameters.emplace_back(static_cast<std::int64_t>(row));
            parameters.emplace_back(body);
        }
        take(db.execute(insert, std::span<const Value>{parameters}));
        auto writer = take(db.begin_transaction());
        constexpr auto update = "UPDATE text_debit_rows SET score = CASE WHEN ? = ? THEN score ELSE id END "
                                "WHERE body = ?";
        const auto over_budget = writer.execute(update, exceeds);
        require(!over_budget && over_budget.error().code == ErrorCode::limit &&
                    over_budget.error().message == "statement exceeds 10 million execution steps" &&
                    take(writer.query("SELECT MAX(score) FROM text_debit_rows")).rows.front().values ==
                        std::vector<Value>{std::int64_t{0}},
                "the per-row TEXT debit rejects a candidate after private progress");
        require(take(writer.execute(update, fits)).affected_rows == rows &&
                    take(writer.query("SELECT MAX(score) FROM text_debit_rows")).rows.front().values ==
                        std::vector<Value>{std::int64_t{639}},
                "the exact budget admits every row with the shorter RHS comparison");
        writer.rollback();
    }
}

/// Checks counts through execute cover nullable BIGINT and TEXT across base and delta.
void parallel_select_counts() {
    using namespace glifistore;
    constexpr DatabaseOptions defaults;
    static_assert(defaults.enable_parallel_select_scans && defaults.enable_parallel_consolidation_ranges);
    DatabaseOptions parallel{.max_workers = 16, .enable_parallel_queries = true};
    parallel.parallel_thresholds.select_scan_min_rows = 5;
    auto one_worker = parallel;
    one_worker.max_workers = 1;
    auto below_threshold = parallel;
    below_threshold.parallel_thresholds.select_scan_min_rows = 512;
    constexpr std::array<std::size_t ParallelThresholds::*, 9> threshold_fields{
        &ParallelThresholds::select_materialization_min_rows,
        &ParallelThresholds::select_materialization_min_cells,
        &ParallelThresholds::select_scan_min_rows,
        &ParallelThresholds::consolidation_min_rows,
        &ParallelThresholds::catalog_consolidation_min_cells,
        &ParallelThresholds::consolidation_range_min_rows,
        &ParallelThresholds::select_projection_min_cells,
        &ParallelThresholds::write_preparation_min_rows,
        &ParallelThresholds::append_preparation_min_key_cells};
    for (const auto field : threshold_fields) {
        auto invalid = parallel;
        invalid.parallel_thresholds.*field = 0;
        const auto rejected = Database::open(":memory:", invalid);
        require(!rejected && rejected.error().code == ErrorCode::invalid_argument &&
                    rejected.error().message == "parallel thresholds must be positive",
                "every parallel threshold must be positive");
    }

    const auto expect = [](const QueryResult& result, const std::vector<Value>& values,
                           std::string_view message) {
        require(result.rows.size() == 1 && result.rows.front().values == values, message);
    };
    constexpr auto count_columns = "SELECT COUNT(n), COUNT(label), COUNT(*) FROM scan_counts";
    constexpr auto count_tail = "SELECT COUNT(*) AS matches FROM scan_counts WHERE ? <= n ORDER BY matches";
    constexpr auto count_nulls = "SELECT COUNT(*) FROM scan_counts WHERE n IS NULL";
    constexpr auto count_present = "SELECT COUNT(label) FROM scan_counts WHERE n IS NOT NULL";
    constexpr auto count_nullable_tail = "SELECT COUNT(label) FROM scan_counts WHERE ? <= n";
    const std::array<Value, 1> threshold{std::int64_t{1000}};

    std::string insert = "INSERT INTO scan_counts VALUES ";
    for (std::size_t row = 0; row < 259; ++row) {
        if (row != 0) {
            insert += ',';
        }
        insert += '(' + std::to_string(row) + ',' + (row % 4 == 0 ? "NULL" : std::to_string(row)) + ',' +
                  (row % 3 == 0 ? "'present'" : "NULL") + ')';
    }
    const std::vector<Value> base_counts{std::int64_t{194}, std::int64_t{87}, std::int64_t{259}};
    const std::vector<Value> mixed_counts{std::int64_t{199}, std::int64_t{91}, std::int64_t{266}};

    for (const auto& options : {parallel, one_worker, below_threshold}) {
        auto database = take(Database::open(":memory:", options));
        take(database.execute("CREATE TABLE scan_counts (id BIGINT, n BIGINT, label TEXT) STORAGE HYBRID"));
        expect(take(database.query(count_columns)), {std::int64_t{0}, std::int64_t{0}, std::int64_t{0}},
               "empty input yields one row of zero counts");
        take(database.execute(insert));
        expect(take(database.query(count_columns)), base_counts, "counts cover a row-only delta");
        expect(take(database.query(count_nulls)), {std::int64_t{65}},
               "NULL predicate covers a row-only delta");
        expect(take(database.query(count_present)), {std::int64_t{65}},
               "a filtered nullable column counts present TEXT without retaining matches");
        expect(take(database.query("SELECT COUNT(n) FROM scan_counts WHERE n IS NULL")), {std::int64_t{0}},
               "same-column NULL matches contribute zero to COUNT(column)");
        expect(take(database.query("SELECT COUNT(n) FROM scan_counts WHERE n IS NOT NULL")),
               {std::int64_t{194}}, "same-column present matches are counted once");
        success(database.consolidate());
        expect(take(database.query(count_columns)), base_counts, "counts cover an uneven column base");
        expect(take(database.query(count_present)), {std::int64_t{65}},
               "filtered count covers the same visible rows after consolidation");

        auto pinned = take(database.begin_transaction());
        take(database.execute("INSERT INTO scan_counts VALUES (259, NULL, 'first'), (260, 1000, NULL), "
                              "(261, 2000, 'third'), (262, 2000, 'fourth'), (263, -1, NULL), "
                              "(264, NULL, NULL), (265, 3000, 'last')"));
        expect(take(database.execute(count_columns)), mixed_counts,
               "counts through execute cover nullable BIGINT and TEXT across base and delta");
        expect(take(database.query(count_tail, threshold)), {std::int64_t{4}},
               "a bound predicate counts only the delta when column bounds exclude the base");
        expect(take(pinned.query(count_tail, threshold)), {std::int64_t{0}},
               "a pinned count keeps the old base and delta");
        expect(take(database.query(count_nullable_tail, threshold)), {std::int64_t{3}},
               "a nullable count prunes the base and counts present matches in the delta");
        expect(take(pinned.query(count_nullable_tail, threshold)), {std::int64_t{0}},
               "a pinned nullable count keeps its immutable base");
        expect(take(pinned.execute(count_columns)), base_counts,
               "transaction execute counts the old snapshot");
        const auto reference = take(database.query("SELECT COUNT(label) + 0 AS result FROM scan_counts "
                                                   "WHERE n IS NOT NULL"));
        expect(reference, {std::int64_t{68}}, "ordinary members confirm the exact mixed count");
        require(take(database.query("SELECT COUNT(label) FROM scan_counts WHERE n IS NULL OFFSET 1 ROW"))
                    .rows.empty(),
                "positive OFFSET skips an otherwise eligible nullable aggregate");

        Result<QueryResult> concurrent;
        std::jthread reader([&] { concurrent = database.query(count_present); });
        auto current = database.query(count_columns);
        reader.join();
        expect(take(std::move(concurrent)), reference.rows.front().values,
               "concurrent nullable count agrees with the ordinary members across base and delta");
        expect(take(std::move(current)), mixed_counts, "concurrent column counts preserve mixed input");
    }

    auto budget = below_threshold;
    budget.max_workers = 4;
    contiguous_column_count_budget(budget);
}

/// Checks serial and parallel SELECT values and encounter order agree.
void parallel_select_outputs() {
    using namespace glifistore;
    DatabaseOptions workers{.max_workers = 4};
    workers.parallel_thresholds.select_scan_min_rows = 64;
    workers.parallel_thresholds.select_projection_min_cells = 64;
    auto serial = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    auto parallel = take(Database::open(":memory:", workers));
    const auto insert = [](Database& db, std::size_t begin, std::size_t end) {
        std::string statement = "INSERT INTO outputs VALUES ";
        for (auto id = begin; id < end; ++id) {
            if (id != begin) {
                statement += ',';
            }
            statement += '(' + std::to_string(id) + ',' + (id % 3 == 0 ? "1," : "0,") +
                         (id % 7 == 0 ? "NULL," : std::to_string(id) + ',') +
                         (id % 2 == 0 ? "-0.0,TRUE," : "0.0,FALSE,") + (id % 5 == 0 ? "NULL)" : "'text')");
        }
        require(take(db.execute(statement)).affected_rows == end - begin, "SELECT fixture inserted");
    };
    for (auto* db : {&serial, &parallel}) {
        take(db->execute("CREATE TABLE outputs (id BIGINT, g BIGINT, n BIGINT, d DOUBLE, b BOOLEAN, "
                         "label TEXT) STORAGE HYBRID"));
        insert(*db, 0, 253);
        success(db->consolidate());
        insert(*db, 253, 271);
    }
    const auto same_result = [](const QueryResult& reference, const QueryResult& actual) {
        require(reference.columns == actual.columns && reference.rows.size() == actual.rows.size(),
                "serial and parallel SELECT shapes agree");
        for (std::size_t index = 0; index < reference.rows.size(); ++index) {
            const auto& expected = reference.rows[index].values;
            const auto& values = actual.rows[index].values;
            require(expected == values, "serial and parallel SELECT values and encounter order agree");
            for (std::size_t column = 0; column < expected.size(); ++column) {
                if (const auto* real = std::get_if<double>(&expected[column])) {
                    require(std::bit_cast<std::uint64_t>(*real) ==
                                std::bit_cast<std::uint64_t>(std::get<double>(values[column])),
                            "parallel SELECT preserves every DOUBLE bit, including signed zero");
                }
            }
        }
    };
    const std::string_view projection = "SELECT id AS original, n, d, b, id AS repeated FROM outputs "
                                        "OFFSET 241 ROWS FETCH NEXT 24 ROWS ONLY";
    const std::string_view grouped =
        "SELECT g, COUNT(n), COUNT(label), COUNT(*), SUM(d) FROM outputs GROUP BY g ORDER BY g";
    for (auto sql :
         {projection, grouped, std::string_view{"SELECT id FROM outputs WHERE n IS NULL ORDER BY id DESC"},
          std::string_view{"SELECT id, label FROM outputs WHERE n >= 112"},
          std::string_view{"SELECT id FROM outputs WHERE n > 254"},
          std::string_view{"SELECT 100 / (id - 269) FROM outputs WHERE n >= 0 "
                           "OFFSET 4 ROWS FETCH NEXT 64 ROWS ONLY"},
          std::string_view{"SELECT id FROM outputs OFFSET 9223372036854775807 ROWS"}}) {
        same_result(take(serial.query(sql)), take(parallel.query(sql)));
    }
    const std::array<Value, 1> limit{std::int64_t{113}};
    const auto reversed = "SELECT id, d FROM outputs WHERE ? <= n";
    same_result(take(serial.query(reversed, limit)), take(parallel.query(reversed, limit)));

    const auto ordered_error = "SELECT 100 / (id - 269) AS score FROM outputs WHERE n >= 0 "
                               "ORDER BY score FETCH FIRST ROW ONLY";
    const auto expected_error = serial.query(ordered_error);
    const auto actual_error = parallel.query(ordered_error);
    require(!expected_error && !actual_error && expected_error.error().code == actual_error.error().code &&
                expected_error.error().message == actual_error.error().message &&
                expected_error.error().offset == actual_error.error().offset &&
                actual_error.error().message == "invalid BIGINT division",
            "ordered projection errors outside FETCH still have the same diagnostic");

    const auto reference = take(serial.query(projection));
    require(reference.rows.size() == 24 &&
                std::bit_cast<std::uint64_t>(std::get<double>(reference.rows[1].values[2])) ==
                    std::bit_cast<std::uint64_t>(-0.0),
            "the projected window crosses base and delta and includes signed negative zero");
    Result<QueryResult> other;
    std::jthread reader([&] { other = parallel.query(grouped); });
    same_result(reference, take(parallel.query(projection)));
    reader.join();
    same_result(take(serial.query(grouped)), take(std::move(other)));
}

/// Checks an ordered SELECT evaluates all matching projections before its result slice.
void filtered_bigint_select_windows() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE candidates (id BIGINT, n BIGINT, divisor BIGINT) STORAGE HYBRID"));
    take(db.execute("INSERT INTO candidates VALUES (1, -1, 0), (2, NULL, 0), (3, 0, 2)"));
    success(db.consolidate());
    take(db.execute("INSERT INTO candidates VALUES (4, 1, 0), (5, 2, 4)"));

    const auto first =
        take(db.query("SELECT 12 / divisor FROM candidates WHERE n >= 0 FETCH FIRST ROW ONLY"));
    require(first.rows.size() == 1 && first.rows.front().values == std::vector<Value>{std::int64_t{6}},
            "FILTER FETCH stops before evaluating a later projection with an error");
    const auto offset = take(db.query("SELECT 12 / divisor FROM candidates WHERE n > 0 "
                                      "OFFSET 1 ROW FETCH FIRST ROW ONLY"));
    require(offset.rows.size() == 1 && offset.rows.front().values == std::vector<Value>{std::int64_t{3}},
            "OFFSET discards the first matching row without evaluating its projection");
    const auto ordered = db.query("SELECT id, 12 / divisor FROM candidates WHERE n >= 0 "
                                  "ORDER BY id FETCH FIRST ROW ONLY");
    require(!ordered && ordered.error().message == "invalid BIGINT division",
            "an ordered SELECT evaluates all matching projections before its result slice");
    const auto sorted = take(db.query("SELECT id FROM candidates WHERE n IS NOT NULL "
                                      "ORDER BY id DESC OFFSET 1 ROW FETCH FIRST 2 ROWS ONLY"));
    require(sorted.rows.size() == 2 && sorted.rows[0].values == std::vector<Value>{std::int64_t{4}} &&
                sorted.rows[1].values == std::vector<Value>{std::int64_t{3}},
            "direct NULL-test filtering preserves ordered slice results");
    require(take(db.query("SELECT 12 / divisor FROM candidates WHERE n IS NULL FETCH FIRST 0 ROWS ONLY"))
                .rows.empty(),
            "zero FETCH returns before evaluating projection and predicate values");
    const std::array<Value, 1> null_filter{Value{}};
    const auto no_match = take(
        db.query("SELECT 12 / divisor AS result FROM candidates WHERE ? = n ORDER BY result OFFSET 1 ROW",
                 null_filter));
    require(
        no_match.rows.empty() && no_match.columns == std::vector<std::string>{"result"},
        "reversed NULL comparison retains ordered metadata and skips every potentially failing projection");
}

/// Checks new predicates use exact mixed integer comparison and canonical temporal ordering.
void scalar_comparison_predicates() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE predicates (id BIGINT PRIMARY KEY, v BIGINT, lo BIGINT, hi BIGINT)"));
    take(db.execute("INSERT INTO predicates VALUES (1,3,3,5),(2,7,9,5),(3,0,NULL,5),(4,7,NULL,5),"
                    "(5,3,5,NULL),(6,7,5,NULL),(7,NULL,NULL,5),(8,NULL,2,5),(9,5,1,5)"));
    const Value nil{};
    const std::int64_t first = 1;
    const std::vector<std::vector<Value>> expected{
        {first, true, false, true, false, false, true},
        {std::int64_t{2}, false, true, true, false, true, false},
        {std::int64_t{3}, nil, nil, nil, nil, true, false},
        {std::int64_t{4}, false, true, nil, nil, true, false},
        {std::int64_t{5}, false, true, nil, nil, true, false},
        {std::int64_t{6}, nil, nil, nil, nil, true, false},
        {std::int64_t{7}, nil, nil, nil, nil, false, true},
        {std::int64_t{8}, nil, nil, nil, nil, true, false},
        {std::int64_t{9}, true, false, true, false, true, false},
    };
    const auto sql = "SELECT id, v BETWEEN lo AND hi, v NOT BETWEEN ASYMMETRIC lo AND hi,"
                     "v BETWEEN SYMMETRIC lo AND hi, v NOT BETWEEN SYMMETRIC lo AND hi,"
                     "v IS DISTINCT FROM lo, v IS NOT DISTINCT FROM lo FROM predicates ORDER BY id";
    const std::array<Value, 2> bounds{std::int64_t{2}, std::int64_t{6}};
    for (const bool consolidated : {false, true}) {
        if (consolidated) {
            success(db.consolidate());
        }
        const auto result = take(db.query(sql));
        require(result.rows.size() == expected.size(), "comparison predicates return every source row");
        for (std::size_t row = 0; row < expected.size(); ++row) {
            require(result.rows[row].values == expected[row],
                    "comparison predicates preserve typed truth tables");
        }
        const auto selected = take(db.query(
            "SELECT COUNT(*) FROM predicates WHERE v BETWEEN ? + 1 AND (? + 1) AND id <= 2", bounds));
        require(selected.rows.front().values == std::vector<Value>{std::int64_t{2}},
                "BETWEEN bounds and outer conjunction retain parameter order and inclusive endpoints");
    }

    const auto exact = take(db.query("SELECT 9007199254740993 BETWEEN "
                                     "9007199254740992.0 AND 9007199254740992.0,"
                                     "9007199254740993 IS DISTINCT FROM 9007199254740992.0,"
                                     "0 IS NOT DISTINCT FROM -0.0,"
                                     "DATE '2000-01-03' BETWEEN DATE '2000-01-01' AND DATE '2000-01-03' "
                                     "FROM predicates FETCH FIRST ROW ONLY"));
    require(exact.rows.front().values == std::vector<Value>{false, true, true, true},
            "new predicates use exact mixed integer comparison and canonical temporal ordering");
    const auto incompatible_range = db.query("SELECT NULL BETWEEN 1 AND 'a' FROM predicates");
    const auto incompatible_pair = db.query("SELECT id IS DISTINCT FROM 'a' FROM predicates");
    require(!incompatible_range && !incompatible_pair &&
                incompatible_range.error().message == "comparison requires compatible operand types" &&
                incompatible_pair.error().message == "comparison requires compatible operand types",
            "both predicate forms reject incompatible scalar operands at binding");
    const auto first_error =
        db.query("SELECT NULL BETWEEN -(-9223372036854775808) AND (1 / 0) FROM predicates");
    require(!first_error && first_error.error().message == "BIGINT negation overflow",
            "NULL range value keeps ordered evaluation of both bounds");
    const auto distinct_error = db.query("SELECT NULL IS DISTINCT FROM (1 / 0) FROM predicates");
    require(!distinct_error && distinct_error.error().message == "invalid BIGINT division",
            "NULL-safe comparison still evaluates both source operands");
    auto writer = take(db.begin_transaction());
    const auto failed = writer.execute("UPDATE predicates SET v = 99 WHERE id BETWEEN 1 AND (8 / (8 - id))");
    require(!failed && failed.error().message == "invalid BIGINT division" &&
                take(writer.query("SELECT v FROM predicates WHERE id = 1")).rows.front().values ==
                    std::vector<Value>{std::int64_t{3}},
            "a late BETWEEN operand error discards earlier candidate updates");
}

/// Checks that IN uses exact numeric and canonical typed equality.
void scalar_in_lists() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE in_cases (id BIGINT PRIMARY KEY, v BIGINT, w BIGINT)"));
    take(db.execute("INSERT INTO in_cases VALUES (1,5,7),(2,4,4),(3,NULL,5),(4,8,NULL),(5,9,NULL)"));
    const Value nil{};
    const std::vector<std::vector<Value>> expected{
        {std::int64_t{1}, true, false, nil, false}, {std::int64_t{2}, true, false, nil, true},
        {std::int64_t{3}, nil, nil, nil, nil},      {std::int64_t{4}, nil, nil, nil, true},
        {std::int64_t{5}, nil, nil, true, true},
    };
    const auto sql = "SELECT id, v IN (5,w), v NOT IN (5,w), v IN (NULL,9,9), v NOT IN (5,5) "
                     "FROM in_cases ORDER BY id";
    const std::array<Value, 4> inputs{std::int64_t{1}, std::int64_t{1}, std::int64_t{5}, std::int64_t{1}};
    for (const bool consolidated : {false, true}) {
        if (consolidated) {
            success(db.consolidate());
        }
        const auto result = take(db.query(sql));
        require(result.rows.size() == expected.size(), "IN retains every projected row");
        for (std::size_t row = 0; row < expected.size(); ++row) {
            require(result.rows[row].values == expected[row], "IN and NOT IN retain SQL NULL truth tables");
        }
        const auto found = take(
            db.query("SELECT id FROM in_cases WHERE id IN (?, ? + 1, ?) AND id > ? ORDER BY id", inputs));
        require(found.rows.size() == 2 && found.rows.front().values == std::vector<Value>{std::int64_t{2}} &&
                    found.rows.back().values == std::vector<Value>{std::int64_t{5}},
                "IN list parameters bind in source order before subsequent predicates");
    }
    const auto grouped =
        take(db.query("SELECT SUM(id) IN (14, 15), COUNT(*) NOT IN (4, NULL) FROM in_cases"));
    require(grouped.rows.front().values == std::vector<Value>{true, nil},
            "IN reuses the surrounding aggregate context");
    const auto exact =
        take(db.query("SELECT 9007199254740993 IN (9007199254740992.0, -0.0), 0 IN (-0.0, 1.0), "
                      "DATE '2000-01-03' IN (DATE '2000-01-01', DATE '2000-01-03', NULL), "
                      "CAST('1.01' AS DECIMAL(5,2)) IN (CAST('1.010' AS DECIMAL(6,3))) FROM in_cases FETCH "
                      "FIRST ROW ONLY"));
    require(exact.rows.front().values == std::vector<Value>{false, true, true, true},
            "IN uses exact numeric and canonical typed equality");
    const auto incompatible = db.query("SELECT NULL IN (1, 'a') FROM in_cases");
    require(!incompatible && incompatible.error().message == "comparison requires compatible operand types",
            "NULL in the search position does not waive binding the list comparison domain");
    const auto first_error = db.query("SELECT 5 IN (5, -(-9223372036854775808), 1 / 0) FROM in_cases");
    const auto unknown_error = db.query("SELECT NULL NOT IN (5, 1 / 0) FROM in_cases");
    require(!first_error && first_error.error().message == "BIGINT negation overflow" && !unknown_error &&
                unknown_error.error().message == "invalid BIGINT division",
            "a known match or NULL preserves the first checked list evaluation failure");
    auto writer = take(db.begin_transaction());
    const auto failed = writer.execute("UPDATE in_cases SET v = 99 WHERE id IN (1, 2 / (3 - id))");
    require(!failed && failed.error().message == "invalid BIGINT division" &&
                take(writer.query("SELECT v FROM in_cases WHERE id = 1")).rows.front().values ==
                    std::vector<Value>{std::int64_t{5}},
            "a late list evaluation error rolls back private candidate mutations");
}

/// Checks that IN retains TEXT work charges for each comparison after finding a match.
void scalar_in_work_budget() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE in_work (a TEXT) STORAGE ROW"));
    constexpr std::size_t row_count = 96;
    constexpr std::size_t text_bytes = 64 * 1024;
    std::string insert = "INSERT INTO in_work VALUES (?)";
    for (std::size_t row = 1; row < row_count; ++row) {
        insert += ", (?)";
    }
    {
        const std::vector<Value> arguments(row_count, Value{std::string(text_bytes, 'a')});
        take(db.execute(insert, std::span<const Value>{arguments}));
    }
    std::string query = "SELECT COUNT(*) FROM in_work WHERE a IN (a";
    for (std::size_t index = 1; index < 100; ++index) {
        query += ",a";
    }
    const auto admitted = take(db.query(query + ")"));
    require(admitted.rows.front().values == std::vector<Value>{static_cast<std::int64_t>(row_count)},
            "one hundred charged TEXT comparisons per reached row stay within work allowance");
    const auto nested_count = "(" + query + "))";
    const auto reused = take(db.query("SELECT " + nested_count + " FROM in_work FETCH FIRST 2 ROWS ONLY"));
    require(reused.rows.size() == 2 && reused.rows.front().values == admitted.rows.front().values &&
                reused.rows.back().values == admitted.rows.front().values,
            "repeated demands reuse the completed subquery within the shared allowance");
    const auto nested_limit =
        db.query("SELECT " + nested_count + ", " + nested_count + " FROM in_work FETCH FIRST ROW ONLY");
    require(!nested_limit && nested_limit.error().code == ErrorCode::limit,
            "independent subquery occurrences charge a single statement allowance");
    const auto capped = db.query(query + ",a,a)");
    require(!capped && capped.error().code == ErrorCode::limit,
            "IN retains TEXT work charges for each comparison after finding a match");
    std::string tuple_query = "SELECT COUNT(*) FROM in_work WHERE (1,a) IN ((1,a)";
    for (std::size_t index = 1; index < 100; ++index) {
        tuple_query += ",(1,a)";
    }
    const auto tuple_admitted = take(db.query(tuple_query + ")"));
    require(tuple_admitted.rows.front().values == std::vector<Value>{static_cast<std::int64_t>(row_count)},
            "row IN admits charged comparisons in the statement allowance");
    const auto tuple_capped = db.query(tuple_query + ",(1,a),(1,a))");
    require(!tuple_capped && tuple_capped.error().code == ErrorCode::limit,
            "row IN retains checked candidate comparisons after finding a match");
}

/// Verify SQL tuple comparisons, membership, ranges and row NULL tests across row owners.
void row_value_predicates() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE tuple_cases (id BIGINT PRIMARY KEY, a BIGINT, b BIGINT)"));
    take(db.execute("INSERT INTO tuple_cases VALUES (1,NULL,NULL),(2,NULL,2),(3,1,NULL),(4,1,2),(5,2,1)"));
    const Value unknown{};
    const std::vector<std::vector<Value>> expected{
        {std::int64_t{1}, unknown, unknown, unknown, true, false, true, unknown},
        {std::int64_t{2}, unknown, unknown, unknown, false, false, false, unknown},
        {std::int64_t{3}, unknown, unknown, true, false, false, true, unknown},
        {std::int64_t{4}, true, false, true, false, true, true, true},
        {std::int64_t{5}, false, true, true, false, true, true, unknown},
    };
    for (const bool consolidated : {false, true}) {
        if (consolidated) {
            success(db.consolidate());
        }
        const auto result =
            take(db.query("SELECT id, (a,b) = (1,2), (a,b) <> (1,2), (a,b) < (2,2), "
                          "(a,b) IS NULL, (a,b) IS NOT NULL, (a,b) IS DISTINCT FROM (NULL,2), "
                          "(a,b) IN ((1,2),(2,NULL)) FROM tuple_cases ORDER BY id"));
        require(result.rows.size() == expected.size(), "row predicates preserve the input row count");
        for (std::size_t row = 0; row < expected.size(); ++row) {
            require(result.rows[row].values == expected[row], "row predicates preserve exact NULL semantics");
        }
        const auto range = take(db.query("SELECT id FROM tuple_cases "
                                         "WHERE (a,b) BETWEEN SYMMETRIC (2,2) AND (1,0) ORDER BY id"));
        require(range.rows.size() == 2 && range.rows.front().values == std::vector<Value>{std::int64_t{4}} &&
                    range.rows.back().values == std::vector<Value>{std::int64_t{5}},
                "row BETWEEN uses lexicographic bounds and reverses symmetric endpoints");
    }

    const auto literals =
        take(db.query("SELECT (NULL,1) = (4,2), (NULL,1) <= (4,2), (4,NULL) > (3,NULL), "
                      "(1,NULL) BETWEEN (2,0) AND (NULL,0), (1,NULL) NOT IN ((2,NULL),(3,NULL)), "
                      "(1,NULL) NOT IN ((2,NULL),(1,2)), ROW(1,NULL) IS NOT DISTINCT FROM ROW(1,NULL) "
                      "FROM tuple_cases FETCH FIRST ROW ONLY"));
    require(literals.rows.front().values ==
                std::vector<Value>{false, unknown, true, false, true, unknown, true},
            "decisive equality and ordering positions have different NULL behavior");

    take(db.execute("CREATE TABLE tuple_packed (a BIGINT NOT NULL, b BIGINT NOT NULL) STORAGE ROW"));
    take(db.execute("INSERT INTO tuple_packed VALUES (1,2),(2,1)"));
    const std::array<Value, 5> packed_parameters{std::int64_t{1}, std::int64_t{2}, std::int64_t{1},
                                                 std::int64_t{2}, std::int64_t{1}};
    const auto packed = take(
        db.query("SELECT COUNT(*) FROM tuple_packed WHERE (a,b,a,b,a) = (?,?,?,?,?)", packed_parameters));
    require(packed.rows.front().values == std::vector<Value>{std::int64_t{1}},
            "wide scratch retains separate boxed packed fields and parameter order");
    const auto mismatched = db.query("SELECT (a,b) = (1,2,3) FROM tuple_cases");
    require(!mismatched && mismatched.error().message == "row predicate operands require the same degree",
            "row predicate shape fails before field evaluation");
    const auto incompatible = db.query("SELECT (a,b) = (1,'x') FROM tuple_cases");
    require(!incompatible && incompatible.error().message == "comparison requires compatible operand types",
            "row comparison checks corresponding scalar types");
    require(!db.query("SELECT (a,b) FROM tuple_cases"), "constructed rows require a row predicate");

    auto writer = take(db.begin_transaction());
    take(writer.execute("UPDATE tuple_cases SET b = 99 WHERE id = 4"));
    const auto rejected = writer.execute("DELETE FROM tuple_cases WHERE (id, 1 / (id - 5)) < (100,10)");
    require(!rejected && rejected.error().message == "invalid BIGINT division",
            "a decisive row comparison retains checked failures of later operands");
    const auto retained = take(writer.query("SELECT COUNT(*), MAX(b) FROM tuple_cases"));
    require(retained.rows.front().values == std::vector<Value>{std::int64_t{5}, std::int64_t{99}},
            "failed row predicate preserves the earlier private write");
}

/// Compare bound BIGINT scans with the ordinary row predicate on each physical input.
void bound_bigint_row_predicates() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE bound_rows (id BIGINT PRIMARY KEY, a BIGINT, b BIGINT)"));
    take(db.execute("INSERT INTO bound_rows VALUES (1,NULL,NULL),(2,NULL,2),(3,1,NULL),(4,1,2),"
                    "(5,2,1),(6,-9223372036854775808,9223372036854775807)"));
    take(db.execute("CREATE TABLE bound_packed (id BIGINT NOT NULL, a BIGINT NOT NULL, b BIGINT NOT NULL) "
                    "STORAGE ROW"));
    take(db.execute("INSERT INTO bound_packed VALUES (1,1,2),(2,2,1),(3,-9223372036854775808,0)"));

    struct Probe {
        std::string_view predicate;
        std::string_view reflected;
        std::array<Value, 2> keys;
    };

    const Value null{};
    const Value one{std::int64_t{1}};
    const Value two{std::int64_t{2}};
    const std::array probes{
        Probe{"(r.a,r.b) = (?,?)", "(?,?) = (r.a,r.b)", {one, two}},
        Probe{"(r.a,r.b) <> (?,?)", "(?,?) != (r.a,r.b)", {null, two}},
        Probe{"(?,?) < (r.a,r.b)", "(r.a,r.b) > (?,?)", {one, two}},
        Probe{"(r.a,r.b) < (?,?)", "(?,?) > (r.a,r.b)", {null, two}},
        Probe{"(r.a,r.b) <= (?,?)",
              "(?,?) >= (r.a,r.b)",
              {std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::max()}},
        Probe{"(r.a,r.b) >= (?,?)", "(?,?) <= (r.a,r.b)", {one, null}},
        Probe{"(r.a,r.b) IS DISTINCT FROM (?,?)", "(?,?) IS DISTINCT FROM (r.a,r.b)", {null, two}},
        Probe{"(?,?) IS NOT DISTINCT FROM (r.a,r.b)", "(r.a,r.b) IS NOT DISTINCT FROM (?,?)", {one, null}},
    };
    const auto compare = [&](std::string_view source) {
        for (const auto& probe : probes) {
            std::string sql = "SELECT id FROM ";
            sql += source;
            sql += " AS r WHERE ";
            const auto leaf = std::string(probe.predicate);
            constexpr std::string_view window = " ORDER BY id FETCH FIRST 3 ROWS ONLY";
            const auto bound = take(db.query(sql + leaf + std::string(window), probe.keys));
            const auto generic =
                take(db.query(sql + "(" + leaf + ") IS TRUE" + std::string(window), probe.keys));
            const auto reflected =
                take(db.query(sql + std::string(probe.reflected) + std::string(window), probe.keys));
            require(bound.columns == generic.columns && generic.columns == reflected.columns &&
                        std::ranges::equal(generic.rows, reflected.rows, {}, &Row::values, &Row::values) &&
                        std::ranges::equal(bound.rows, generic.rows, {}, &Row::values, &Row::values),
                    "reflected and ordinary tuple predicates agree through the result window");
        }
    };
    compare("bound_packed");
    compare("bound_rows");
    success(db.consolidate());
    take(db.execute("INSERT INTO bound_rows VALUES (7,1,2)"));
    compare("bound_rows");
    const std::array constants{null, two};
    const auto different =
        take(db.query("SELECT COUNT(*) FROM bound_rows AS r WHERE (r.a,r.b) <> (?,?)", constants));
    require(different.rows.front().values == std::vector<Value>{std::int64_t{2}},
            "a known unequal field still selects rows after an earlier UNKNOWN comparison");
    const auto unknown = db.query("SELECT id FROM bound_rows AS r WHERE (wrong.a,r.b) = (1,2)");
    require(!unknown && unknown.error().message == "unknown relation qualifier: wrong",
            "a prepared row scan preserves qualifier checks");
}

/// Checks truth test produces the expected non-NULL Boolean.
void boolean_truth_predicates() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE truth_cases (id BIGINT PRIMARY KEY, v BOOLEAN)"));
    take(db.execute("INSERT INTO truth_cases VALUES (1, TRUE),(2, FALSE),(3, NULL)"));
    const std::vector<std::vector<Value>> expected{
        {std::int64_t{1}, true, false, false, true, false, true},
        {std::int64_t{2}, false, true, true, false, false, true},
        {std::int64_t{3}, false, true, false, true, true, false},
    };
    for (const bool consolidated : {false, true}) {
        if (consolidated) {
            success(db.consolidate());
        }
        const auto result = take(db.query("SELECT id, v IS TRUE, v IS NOT TRUE, v IS FALSE, v IS NOT FALSE, "
                                          "v IS UNKNOWN, v IS NOT UNKNOWN FROM truth_cases ORDER BY id"));
        require(result.rows.size() == expected.size(), "truth tests retain every input row");
        for (std::size_t row = 0; row < expected.size(); ++row) {
            require(result.rows[row].values == expected[row],
                    "truth test produces the expected non-NULL Boolean");
        }
        const auto selected = take(db.query("SELECT id FROM truth_cases WHERE "
                                            "id < 2 IS TRUE OR v IS UNKNOWN AND id BETWEEN 3 AND 3 IS TRUE "
                                            "ORDER BY id"));
        require(selected.rows.size() == 2 &&
                    selected.rows.front().values == std::vector<Value>{std::int64_t{1}} &&
                    selected.rows.back().values == std::vector<Value>{std::int64_t{3}},
                "truth tests apply to the full comparison and BETWEEN expressions");
    }
    const auto incompatible = db.query("SELECT id IS TRUE FROM truth_cases");
    require(!incompatible && incompatible.error().message == "truth test requires BOOLEAN",
            "truth tests reject an incompatible scalar operand");
    const std::array<Value, 1> parameter{Value{}};
    const auto untyped =
        take(db.query("SELECT ? IS UNKNOWN FROM truth_cases FETCH FIRST ROW ONLY", parameter));
    require(untyped.rows.front().values == std::vector<Value>{true},
            "untyped NULL acts as an unknown Boolean");
    const auto eager = db.query("SELECT (1 / (id - 1) = 0) IS TRUE FROM truth_cases");
    require(!eager && eager.error().message == "invalid BIGINT division",
            "truth tests preserve checked failures of the evaluated operand");
}

/// Compares bound ranges against SQL oracles on packed, mixed and columnar input.
void bound_select_ranges() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE packed_ranges (n BIGINT NOT NULL)"));
    take(db.execute("INSERT INTO packed_ranges VALUES (?), (0), (?)",
                    std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::max()));
    require(
        take(db.execute("SELECT COUNT(*) FROM packed_ranges WHERE ? < n AND ? >= n",
                        std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::max()))
                .rows.front()
                .values == std::vector<Value>{std::int64_t{2}},
        "packed range compares signed extrema without moving endpoints");

    take(db.execute("CREATE TABLE range_cells (id BIGINT, n BIGINT, label TEXT)"));
    const std::string low{"a\0", 2};
    const std::string high{"a\xff", 2};
    take(db.execute("INSERT INTO range_cells VALUES (1, -3, ?), (2, NULL, NULL), (3, 5, ?)", low, high));
    success(db.consolidate());
    take(db.execute("INSERT INTO range_cells VALUES (4, 5, ?), (5, 6, 'z')", std::string{"a\x80", 2}));
    const auto text = take(db.execute("SELECT id FROM range_cells AS r WHERE ? > r.label AND ? <= r.label "
                                      "OFFSET 1 ROW FETCH FIRST ROW ONLY",
                                      high, low));
    require(text.rows.size() == 1 && text.rows.front().values == std::vector<Value>{std::int64_t{4}},
            "reversed binary TEXT endpoints preserve NULL, equality and streaming order");
    const auto sum = take(db.query("SELECT COUNT(*), SUM(id) FROM range_cells WHERE n >= 5 AND n <= 5"));
    require(sum.rows.front().values == std::vector<Value>{std::int64_t{2}, std::int64_t{7}},
            "combined aggregates retain range matches in base and delta");
    for (const auto predicate : {"n >= NULL AND n <= 5", "n > 5 AND n < 5", "n > 4.5 AND n < 5"}) {
        require(take(db.query(std::string{"SELECT id FROM range_cells WHERE "} + predicate)).rows.empty(),
                "NULL, inverted and mixed numeric bounds preserve SQL predicate outcomes");
    }
    const auto unsupported = db.query("SELECT id FROM range_cells WHERE n < -100 AND n >= 1 / (id - 1)");
    require(!unsupported && unsupported.error().message == "invalid BIGINT division",
            "an unsupported bound still evaluates after a failed companion inequality");
}

/// Checks symmetric and bound ranges settle both TEXT comparisons within the statement budget.
void text_predicate_comparison_budget() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE text_comparison (a TEXT, b TEXT) STORAGE ROW"));
    constexpr std::size_t row_count = 96;
    constexpr std::size_t text_bytes = 64 * 1024;
    std::string insert = "INSERT INTO text_comparison VALUES (?, ?)";
    for (std::size_t row = 1; row < row_count; ++row) {
        insert += ", (?, ?)";
    }
    {
        const std::vector<Value> arguments(row_count * 2, Value{std::string(text_bytes, 'a')});
        take(db.execute(insert, std::span<const Value>{arguments}));
    }
    std::string predicate = "a = b";
    for (std::size_t index = 1; index < 100; ++index) {
        predicate += " AND a = b";
    }
    const std::vector<Value> count{static_cast<std::int64_t>(row_count)};
    const auto admitted = take(db.query("SELECT COUNT(*) FROM text_comparison WHERE " + predicate));
    require(admitted.rows.front().values == count, "admitted long TEXT comparisons preserve equality");
    const std::string projected = "SELECT CASE WHEN " + predicate + " THEN 1 ELSE 0 END FROM text_comparison";
    const std::string bound(text_bytes, 'a');
    const std::string range = projected + " WHERE a >= ? AND a <= ?";
    require(take(db.execute(projected + " WHERE a >= ?", bound)).rows.size() == row_count &&
                take(db.execute(range + " FETCH FIRST ROW ONLY", bound, bound)).rows.size() == 1,
            "the projected scan fits a single bound and a short range stops before later charges");
    const auto range_exhausted = db.execute(range, bound, bound);
    require(!range_exhausted && range_exhausted.error().code == ErrorCode::limit &&
                range_exhausted.error().message == "statement exceeds 10 million execution steps",
            "a bound range charges both TEXT comparisons on every reached row");
    predicate += " AND a = b AND a = b";
    const auto exhausted = db.query("SELECT COUNT(*) FROM text_comparison WHERE " + predicate);
    require(!exhausted && exhausted.error().code == ErrorCode::limit &&
                exhausted.error().message == "statement exceeds 10 million execution steps",
            "TEXT predicates charge the potential prefix to the statement budget");
    auto writer = take(db.begin_transaction());
    const auto denied = writer.execute("DELETE FROM text_comparison WHERE " + predicate);
    require(!denied && denied.error().code == ErrorCode::limit &&
                take(writer.query("SELECT COUNT(*) FROM text_comparison")).rows.front().values == count,
            "late TEXT budget failure preserves the transaction's rows");
    const auto null = take(db.query("SELECT COUNT(*) FROM text_comparison WHERE a = NULL"));
    require(null.rows.front().values == std::vector<Value>{std::int64_t{0}},
            "NULL comparisons produce no matching rows");

    std::string interval = "a BETWEEN SYMMETRIC b AND b";
    const std::string prefix = "SELECT COUNT(*) FROM text_comparison WHERE ";
    for (std::size_t index = 1; index < 50; ++index) {
        interval += " AND a BETWEEN SYMMETRIC b AND b";
    }
    require(take(db.query(prefix + interval)).rows.front().values == count,
            "symmetric ranges reuse both TEXT comparison signs within the statement budget");
    const auto too_many = db.query(prefix + interval + " AND a BETWEEN SYMMETRIC b AND b");
    require(!too_many && too_many.error().code == ErrorCode::limit,
            "symmetric ranges charge the TEXT prefix of each distinct comparison");
}

/// Checks that rejected TEXT UPDATE preserves the exact earlier private row and published snapshot.
void mutation_staging_bounds() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));

    constexpr std::size_t wide_columns = 10'000;
    constexpr std::size_t wide_row_limit = 30'000'000 / wide_columns;
    std::string schema = "CREATE TABLE wide_write (id BIGINT PRIMARY KEY";
    for (std::size_t column = 1; column < wide_columns; ++column) {
        schema += ", c" + std::to_string(column) + " BIGINT";
    }
    schema += ") STORAGE ROW";
    take(db.execute(schema));
    auto writer = take(db.begin_transaction());
    require(take(writer.execute("INSERT INTO wide_write (id) VALUES (0)")).affected_rows == 1,
            "admitted sparse INSERT retains one cell per schema column");
    std::string oversized = "INSERT INTO wide_write (id) VALUES (1)";
    for (std::size_t row = 2; row < wide_row_limit; ++row) {
        oversized += ", (" + std::to_string(row) + ")";
    }
    oversized += ", (?)";
    const auto rejected_insert = writer.execute(oversized);
    require(!rejected_insert && rejected_insert.error().code == ErrorCode::limit &&
                rejected_insert.error().message == "table exceeds row or cell limit",
            "unavoidable INSERT cell excess precedes evaluation of the missing parameter");
    const auto retained = take(writer.query("SELECT id FROM wide_write"));
    require(retained.rows.size() == 1 &&
                retained.rows.front().values == std::vector<Value>{std::int64_t{0}} &&
                take(db.query("SELECT id FROM wide_write")).rows.empty(),
            "rejected sparse INSERT preserves earlier private rows and published visibility");
    success(writer.commit());

    take(db.execute("CREATE TABLE text_write (id BIGINT PRIMARY KEY, body TEXT, score BIGINT) STORAGE ROW"));
    constexpr std::size_t text_rows = 66; // Exhaust 64 MiB before reaching the final row.
    std::string insert = "INSERT INTO text_write (id) VALUES (0)";
    for (std::size_t row = 1; row < text_rows; ++row) {
        insert += ", (" + std::to_string(row) + ")";
    }
    take(db.execute(insert));
    writer = take(db.begin_transaction());
    const std::string payload(1024 * 1024, 'x');
    require(take(writer.execute("UPDATE text_write SET body = ? WHERE id = 0", payload)).affected_rows == 1,
            "selected 1 MiB replacement fits the statement staging allowance");
    const auto earlier_error = writer.execute("UPDATE text_write SET body = ?, score = 1 / id", payload);
    require(!earlier_error && earlier_error.error().message == "invalid BIGINT division",
            "assignment evaluation errors retain precedence before TEXT exhaustion");
    const auto rejected_update =
        writer.execute("UPDATE text_write SET body = ?, score = 1 / (65 - id)", payload);
    require(!rejected_update && rejected_update.error().code == ErrorCode::limit &&
                rejected_update.error().message == "statement TEXT staging exceeds 64 MiB limit",
            "retained TEXT bytes exhaust the statement staging bound before the last row");
    const auto changed = take(writer.query("SELECT id, body, score FROM text_write WHERE body IS NOT NULL"));
    require(changed.rows.size() == 1 && take(changed.rows.front().get<std::int64_t>(0)).get() == 0 &&
                take(changed.rows.front().get<std::string>(1)).get() == payload &&
                std::holds_alternative<std::monostate>(changed.rows.front().values[2]) &&
                take(db.query("SELECT id FROM text_write WHERE body IS NOT NULL")).rows.empty(),
            "rejected TEXT UPDATE preserves the exact earlier private row and published snapshot");
    success(writer.commit());
}

/// Verify wide base-and-delta mutations under a cap that excludes whole-row staging.
void wide_base_mutation_rebuild() {
    using namespace glifistore;
    constexpr std::size_t width = 30;
    constexpr std::int64_t base_rows = 1536;
    constexpr std::int64_t batch_rows = 32;
    constexpr auto rows = base_rows + batch_rows;
    constexpr std::size_t block_limit = 512 * sizeof(Value);
    static_assert(static_cast<std::size_t>(base_rows) * sizeof(Row) > block_limit);

    std::string pattern = "(?";
    for (std::size_t column = 1; column < width; ++column) {
        pattern += ", ?";
    }
    pattern += ')';
    std::string insert = "INSERT INTO wide_rebuild VALUES " + pattern;
    for (std::int64_t row = 1; row < batch_rows; ++row) {
        insert += ", " + pattern;
    }
    const auto parameters = [](std::int64_t first) {
        std::vector<Value> values;
        values.reserve(static_cast<std::size_t>(batch_rows) * width);
        for (auto row = first; row < first + batch_rows; ++row) {
            for (std::size_t column = 0; column < width; ++column) {
                values.emplace_back(row + static_cast<std::int64_t>(column));
            }
        }
        return values;
    };
    constexpr auto boundary_rows = "SELECT id, v1, v2 FROM wide_rebuild WHERE id IN (1, ?) ORDER BY id";
    constexpr auto update = "UPDATE wide_rebuild SET v1 = v2, v2 = v1 WHERE id IN (1, ?)";
    const auto same_rows = [](std::span<const Row> left, std::span<const Row> right) {
        return std::ranges::equal(left, right, {}, &Row::values, &Row::values);
    };
    for (const bool keyed : {false, true}) {
        auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
        std::string schema = keyed ? "CREATE TABLE wide_rebuild (id BIGINT PRIMARY KEY NOT NULL"
                                   : "CREATE TABLE wide_rebuild (id BIGINT NOT NULL";
        for (std::size_t column = 1; column < width; ++column) {
            schema += ", v" + std::to_string(column) + " BIGINT NOT NULL";
        }
        take(db.execute(schema + ')'));
        auto seed = take(db.begin_transaction());
        for (std::int64_t first = 0; first < base_rows; first += batch_rows) {
            const auto bound = parameters(first);
            take(seed.execute(insert, std::span<const Value>{bound}));
        }
        success(seed.commit());
        success(db.consolidate());
        const auto bound = parameters(base_rows);
        take(db.execute(insert, std::span<const Value>{bound}));

        constexpr auto last = rows - 1;
        const std::array<Value, 1> boundary{last};
        auto pinned = take(db.begin_transaction());
        auto writer = take(db.begin_transaction());
        const auto initial = take(pinned.query(boundary_rows, boundary));
        const auto rejected =
            writer.execute("UPDATE wide_rebuild SET v1 = 1 / (id - ?) WHERE id >= ?", last, last - 1);
        require(!rejected && rejected.error().message == "invalid BIGINT division" &&
                    same_rows(take(writer.query(boundary_rows, boundary)).rows, initial.rows),
                "failure on a later delta row preserves the base and delta values");

        Result<QueryResult> changed;
        {
            const test::AllocationFailure cut(test::AllocationLimits{.maximum_bytes = block_limit});
            changed = writer.execute(update, last);
        }
        require(take(std::move(changed)).affected_rows == 2,
                "wide UPDATE builds final blocks without a full temporary row vector");
        auto expected = initial.rows;
        for (auto& row : expected) {
            std::swap(row.values[1], row.values[2]);
        }
        require(same_rows(take(writer.query(boundary_rows, boundary)).rows, expected) &&
                    same_rows(take(pinned.query(boundary_rows, boundary)).rows, initial.rows),
                "wide UPDATE uses original RHS cells across both layouts and keeps the pinned reader");
        success(writer.commit());
        success(db.consolidate());
        {
            const test::AllocationFailure cut(test::AllocationLimits{.maximum_bytes = block_limit});
            changed = db.execute("DELETE FROM wide_rebuild WHERE id < 0");
        }
        require(take(std::move(changed)).affected_rows == 0 &&
                    same_rows(take(db.query(boundary_rows, boundary)).rows, expected) &&
                    take(db.query("SELECT COUNT(*) FROM wide_rebuild")).rows.front().values ==
                        std::vector<Value>{rows},
                "no-match DELETE rebuilds the base through final blocks and preserves every row");
    }
}

/// Check the detached and ordinary INSERT paths at the retained TEXT boundary.
void insert_retained_text_bounds() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE staged_text (id BIGINT, body TEXT, score BIGINT)"));
    take(db.execute("CREATE TABLE fallback_text (id BIGINT PRIMARY KEY, body TEXT, score BIGINT)"));
    take(db.execute("INSERT INTO fallback_text VALUES (0, 'published', 0)"));
    success(db.consolidate());
    auto reader = take(db.begin_transaction());
    auto writer = take(db.begin_transaction());
    take(writer.execute("INSERT INTO staged_text VALUES (0, 'private', 0)"));
    take(writer.execute("INSERT INTO fallback_text VALUES (1, 'private', 1)"));

    constexpr auto admitted_texts = 64;
    constexpr auto text_bytes = 1024 * 1024;
    const std::vector<Value> parameters(admitted_texts + 1, Value{std::string(text_bytes, 'x')});
    const std::span<const Value> bound{parameters};
    const auto insert_prefix = [](std::string_view table) {
        std::string sql = "INSERT INTO ";
        sql += table;
        sql += " VALUES ";
        for (auto row = 0; row < admitted_texts; ++row) {
            sql += "(" + std::to_string(row + 2) + ", ?, 0), ";
        }
        return sql;
    };

    const auto staged = insert_prefix("staged_text");
    const auto decisive_expression = writer.execute(staged + "(66, ?, 1 / 0)", bound);
    require(!decisive_expression && decisive_expression.error().message == "invalid BIGINT division",
            "INSERT retains source evaluation order in the decisive row");
    const auto decisive_type = writer.execute(staged + "(66, NULL, ?)", bound);
    require(!decisive_type && decisive_type.error().code == ErrorCode::constraint &&
                decisive_type.error().message == "value type does not match column score",
            "INSERT still coerces the discarded TEXT cell against its actual target");
    for (const auto& prefix : {staged, insert_prefix("fallback_text")}) {
        const auto rejected = writer.execute(prefix + "(66, ?, 0), (67, NULL, 1 / 0)", bound);
        require(!rejected && rejected.error().code == ErrorCode::limit &&
                    rejected.error().message == "statement TEXT staging exceeds 64 MiB limit",
                "INSERT rejects the first impossible complete row before evaluating later rows");
    }

    const auto private_staged = take(writer.query("SELECT body FROM staged_text"));
    const auto private_fallback = take(writer.query("SELECT body FROM fallback_text ORDER BY body"));
    require(private_staged.rows.size() == 1 &&
                private_staged.rows.front().values == std::vector<Value>{std::string{"private"}} &&
                private_fallback.rows.size() == 2 &&
                private_fallback.rows.front().values == std::vector<Value>{std::string{"private"}} &&
                private_fallback.rows.back().values == std::vector<Value>{std::string{"published"}},
            "rejected statements leave the prior transaction candidate intact");
    success(writer.commit());
    require(take(db.query("SELECT id FROM staged_text")).rows.size() == 1 &&
                take(reader.query("SELECT id FROM staged_text")).rows.empty() &&
                take(reader.query("SELECT id FROM fallback_text")).rows.size() == 1,
            "retained readers cannot observe abandoned inserts or later commits");
}

/// Check OVERLAPS truth, temporal arithmetic and mutation rollback.
void temporal_overlaps_predicates() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:"));
    take(db.execute("CREATE TABLE periods (id BIGINT PRIMARY KEY, a DATE, b DATE, c DATE, d DATE, "
                    "s1 DATE, e1 DATE, s2 DATE, e2 DATE)"));
    constexpr std::string_view add = "INSERT INTO periods VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)";
    const std::array<Value, 4> endpoints{Value{}, take(Date::from_days(0)), take(Date::from_days(1)),
                                         take(Date::from_days(2))};
    const auto normalize = [](std::size_t start, std::size_t end) {
        if (start == 0 || (end != 0 && end < start)) {
            std::swap(start, end);
        }
        return std::pair{start, end};
    };
    auto writer = take(db.begin_transaction());
    // Enumerate NULL, reversal, equality, adjacency and containment on both sides.
    for (std::size_t row = 0; row < 256; ++row) {
        const auto a = row / 64;
        const auto b = row / 16 % 4;
        const auto c = row / 4 % 4;
        const auto d = row % 4;
        const auto [s1, e1] = normalize(a, b);
        const auto [s2, e2] = normalize(c, d);
        const std::array<Value, 9> args{static_cast<std::int64_t>(row),
                                        endpoints[a],
                                        endpoints[b],
                                        endpoints[c],
                                        endpoints[d],
                                        endpoints[s1],
                                        endpoints[e1],
                                        endpoints[s2],
                                        endpoints[e2]};
        take(writer.execute(add, std::span<const Value>(args)));
    }
    success(writer.commit());
    const auto actual = take(db.query("SELECT id, (a, b) OVERLAPS (c, d) FROM periods ORDER BY id"));
    // Use ordinary scalar predicates as an independent three-valued overlap oracle.
    const auto expected = take(db.query("SELECT id, ((s1 > s2 AND NOT (s1 >= e2 AND e1 >= e2)) OR "
                                        "(s2 > s1 AND NOT (s2 >= e1 AND e2 >= e1)) OR "
                                        "(s1 = s2 AND (e1 <> e2 OR e1 = e2))) FROM periods ORDER BY id"));
    require(actual.rows.size() == 256 &&
                std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
            "OVERLAPS matches the independent truth rule for every endpoint combination");
    const std::array<Value, 2> window{endpoints[1], endpoints[3]};
    const auto direct = take(db.query("SELECT id FROM periods WHERE (a, b) OVERLAPS (?, ?) ORDER BY id",
                                      std::span<const Value>(window)));
    const auto generic = take(db.query("SELECT id FROM periods WHERE ((a, b) OVERLAPS (?, ?)) IS TRUE "
                                       "ORDER BY id",
                                       std::span<const Value>(window)));
    require(std::ranges::equal(direct.rows, generic.rows, {}, &Row::values, &Row::values),
            "bound OVERLAPS agrees with the generic predicate on nullable columns and parameters");
    const auto fixed_true = take(db.query("SELECT COUNT(*) FROM periods WHERE "
                                          "(DATE '2000-01-03', DATE '2000-01-01') OVERLAPS "
                                          "(DATE '2000-01-02', DATE '2000-01-04')"));
    const auto fixed_false = take(db.query("SELECT COUNT(*) FROM periods WHERE "
                                           "(DATE '2000-01-01', DATE '2000-01-02') OVERLAPS "
                                           "(DATE '2000-01-02', DATE '2000-01-04')"));
    const auto fixed_unknown = take(db.query("SELECT COUNT(*) FROM periods WHERE "
                                             "(NULL, NULL) OVERLAPS (DATE '2000-01-01', DATE '2000-01-04')"));
    require(fixed_true.rows.front().values == std::vector<Value>{std::int64_t{256}} &&
                fixed_false.rows.front().values == std::vector<Value>{std::int64_t{0}} &&
                fixed_unknown.rows.front().values == std::vector<Value>{std::int64_t{0}},
            "fixed OVERLAPS cardinality keeps the original TRUE, FALSE and UNKNOWN selection");
    const auto lengths = take(db.query("SELECT (DATE '2000-02-28', INTERVAL '1' DAY) OVERLAPS "
                                       "(DATE '2000-02-29', DATE '2000-03-01'), "
                                       "(TIMESTAMP '2000-02-29 12:00:00', INTERVAL '-12' HOUR) OVERLAPS "
                                       "(TIMESTAMP '2000-02-29 00:00:00', TIMESTAMP '2000-02-29 00:00:00'), "
                                       "(TIME '08:00:00+02:00', TIME '13:00:00+02:00') OVERLAPS "
                                       "(TIME '07:00:00+00:00', TIME '07:00:00+00:00') "
                                       "FROM periods WHERE id = 0"));
    require(lengths.rows.size() == 1 && lengths.rows.front().values == std::vector<Value>{false, true, true},
            "interval ends, leap-day boundaries and zoned clocks use exact coordinates");
    const auto mixed = db.query("SELECT (DATE '2000-01-01', DATE '2000-01-02') OVERLAPS "
                                "(TIME '00:00:00', TIME '01:00:00') FROM periods");
    const auto invalid_length = db.query("SELECT (TIME '00:00:00', INTERVAL '1' MONTH) OVERLAPS "
                                         "(TIME '00:00:00', TIME '01:00:00') FROM periods");
    require(!mixed && !invalid_length, "OVERLAPS rejects domains and lengths that cannot share an axis");

    take(db.execute(
        "CREATE TABLE edits (id BIGINT PRIMARY KEY, from_day DATE, span INTERVAL DAY, flag BIGINT)"));
    take(db.execute("INSERT INTO edits VALUES (1, DATE '2000-01-01', INTERVAL '1' DAY, 0), "
                    "(2, DATE '9999-12-31', INTERVAL '1' DAY, 0)"));
    const auto rejected = db.execute("UPDATE edits SET flag = 1 WHERE (from_day, span) OVERLAPS "
                                     "(DATE '2000-01-01', DATE '2000-01-01')");
    const auto retained = take(db.query("SELECT SUM(flag) FROM edits"));
    require(!rejected && retained.rows.front().values == std::vector<Value>{std::int64_t{0}},
            "a later duration overflow discards earlier effects of the same UPDATE");
}

/// Checks Gregorian month clamping, negative epochs, DATE promotion and UTC calendar arithmetic.
void temporal_arithmetic_contract() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(
        database.execute("CREATE TABLE temporal_math (id BIGINT PRIMARY KEY, elapsed INTERVAL DAY TO SECOND, "
                         "months INTERVAL YEAR TO MONTH)"));
    take(database.execute("INSERT INTO temporal_math VALUES "
                          "(1, INTERVAL '2' SECOND, INTERVAL '2' MONTH), "
                          "(2, INTERVAL '-3' SECOND, INTERVAL '1' YEAR), (3, NULL, NULL)"));

    const auto calendar = take(database.query(
        "SELECT DATE '2024-01-31' + INTERVAL '1' MONTH, INTERVAL '1' MONTH + DATE '2023-01-31', "
        "DATE '2024-03-31' - INTERVAL '1' MONTH, DATE '1969-12-31' + INTERVAL '25:01:02.000003' HOUR TO "
        "SECOND, "
        "TIMESTAMP '1969-12-31 23:59:59.999999' + INTERVAL '2' MONTH, "
        "TIMESTAMP '2024-03-01 01:00:00.000001+02:00' + INTERVAL '1' MONTH, "
        "TIMESTAMP '1969-12-31 23:59:59.999999+00:00' + INTERVAL '0.000001' SECOND "
        "FROM temporal_math FETCH FIRST ROW ONLY"));
    require(calendar.rows.front().values ==
                std::vector<Value>{
                    take(Date::parse("2024-02-29")), take(Date::parse("2023-02-28")),
                    take(Date::parse("2024-02-29")), take(Timestamp::parse("1970-01-01 01:01:02.000003")),
                    take(Timestamp::parse("1970-02-28 23:59:59.999999")),
                    take(TimestampWithZone::parse("2024-03-29 23:00:00.000001+00:00")), TimestampWithZone{}},
            "Gregorian month clamp, negative epoch, DATE promotion and UTC calendar arithmetic");

    const auto clocks = take(database.query(
        "SELECT TIME '00:00:00' - INTERVAL '0.000001' SECOND, "
        "INTERVAL '24:00:00.000002' HOUR TO SECOND + TIME '23:59:59.999999', "
        "TIME '01:00:00+01:00' - INTERVAL '0.000001' SECOND, TIME '00:00:00' - TIME '23:59:59.999999', "
        "TIME '02:00:00+01:00' - TIME '03:00:00+02:00', DATE '1970-01-01' - DATE '1970-01-02', "
        "TIMESTAMP '1970-01-01 00:00:00' - TIMESTAMP '1969-12-31 23:59:59.999999', "
        "TIMESTAMP '1970-01-01 00:59:59.999999+01:00' - TIMESTAMP '1970-01-01 00:00:00+00:00' "
        "FROM temporal_math FETCH FIRST ROW ONLY"));
    require(clocks.rows.front().values ==
                std::vector<Value>{take(Time::parse("23:59:59.999999")), take(Time::from_coordinate(1)),
                                   take(TimeWithZone::parse("23:59:59.999999+00:00")),
                                   take(DayTimeInterval::from_coordinate(-86399999999)), DayTimeInterval{},
                                   take(DayTimeInterval::from_coordinate(-86400000000)),
                                   take(DayTimeInterval::from_coordinate(1)),
                                   take(DayTimeInterval::from_coordinate(-1))},
            "clock wrap, same-type signed differences and normalized offset identity");

    const auto intervals =
        take(database.query("SELECT -months, +(elapsed), months * -2, 2 * months, elapsed / -2, "
                            "elapsed + INTERVAL '0.000003' SECOND, months - INTERVAL '1' MONTH, "
                            "elapsed + NULL, NULL * months, id FROM temporal_math ORDER BY id"));
    require(intervals.rows.front().values ==
                    std::vector<Value>{take(YearMonthInterval::from_coordinate(-2)),
                                       take(DayTimeInterval::from_coordinate(2000000)),
                                       take(YearMonthInterval::from_coordinate(-4)),
                                       take(YearMonthInterval::from_coordinate(4)),
                                       take(DayTimeInterval::from_coordinate(-1000000)),
                                       take(DayTimeInterval::from_coordinate(2000003)),
                                       take(YearMonthInterval::from_coordinate(1)), Value{}, Value{},
                                       std::int64_t{1}} &&
                std::ranges::all_of(
                    std::span{intervals.rows.back().values}.first(9),
                    [](const Value& value) { return std::holds_alternative<std::monostate>(value); }),
            "interval signs, scaling, same-family arithmetic and NULL propagation");
    const auto aggregate =
        take(database.query("SELECT SUM(months), SUM(elapsed), SUM(elapsed / 1) FROM temporal_math"));
    const auto empty =
        take(database.query("SELECT SUM(months), SUM(elapsed) FROM temporal_math WHERE id < 0"));
    require(aggregate.rows.front().values ==
                    std::vector<Value>{take(YearMonthInterval::from_coordinate(14)),
                                       take(DayTimeInterval::from_coordinate(-1000000)),
                                       take(DayTimeInterval::from_coordinate(-1000000))} &&
                empty.rows.front().values == std::vector<Value>{Value{}, Value{}},
            "exact interval SUM and empty aggregate behavior");

    const auto too_early = database.query("SELECT DATE '0001-01-31' - INTERVAL '1' MONTH FROM temporal_math");
    const auto too_late = database.query("SELECT TIMESTAMP '9999-12-31 23:59:59.999999' + "
                                         "INTERVAL '0.000001' SECOND FROM temporal_math");
    const auto inexact = database.query("SELECT months / 3 FROM temporal_math WHERE id = 1");
    const auto scaling_overflow =
        database.query("SELECT months * -9223372036854775808 FROM temporal_math WHERE id = 1");
    require(!too_early && too_early.error().code == ErrorCode::limit && !too_late &&
                too_late.error().code == ErrorCode::limit && !inexact &&
                inexact.error().code == ErrorCode::invalid_argument && !scaling_overflow &&
                scaling_overflow.error().code == ErrorCode::limit &&
                !database.query("SELECT months + elapsed FROM temporal_math") &&
                !database.query("SELECT TIME '00:00:00' + months FROM temporal_math") &&
                !database.query("SELECT months * 1.5 FROM temporal_math"),
            "calendar and signed limits, exact division and incompatible operators");

    const auto failed_update =
        database.execute("UPDATE temporal_math SET months = months / (id - 2) WHERE id < 3");
    const auto retained = take(database.query("SELECT months FROM temporal_math WHERE id = 1"));
    require(!failed_update && failed_update.error().code == ErrorCode::invalid_argument &&
                take(retained.rows.front().get<YearMonthInterval>(0)).get().coordinate() == 2,
            "interval divide-by-zero rolls back earlier rows in the statement");

    take(database.execute("CREATE TABLE interval_total (value INTERVAL YEAR TO MONTH) STORAGE ROW"));
    take(database.execute("INSERT INTO interval_total VALUES (INTERVAL '9223372036854775807' MONTH), "
                          "(INTERVAL '1' MONTH), (INTERVAL '-1' MONTH)"));
    const auto sum_overflow = database.query("SELECT SUM(value) FROM interval_total");
    require(!sum_overflow && sum_overflow.error().code == ErrorCode::limit,
            "interval SUM reports overflow in encounter order even when a later row cancels it");
}

/// Checks that DECIMAL rejects overflow, invalid scales, mixed arithmetic and inexact casts.
void decimal_arithmetic_contract() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE arithmetic (amount DECIMAL(8,3), round BIGINT PRIMARY KEY)"));
    take(database.execute("INSERT INTO arithmetic VALUES (CAST('1.250' AS DECIMAL(8,3)), 1), "
                          "(CAST('-1.250' AS DECIMAL(8,3)), 2), (NULL, 3)"));

    struct ArithmeticCase {
        std::string_view expression;
        std::string_view left;
        std::string_view right;
        std::string_view expected;
    };

    constexpr std::array cases{
        ArithmeticCase{"? * ?", "1.25", "-2.0", "-2.500"},
        ArithmeticCase{"? * ?", "999999999999999999", "1.0", "999999999999999999"},
        ArithmeticCase{"? * ?", "100000000.000000000", "100000000.000000000", "10000000000000000.0"},
        ArithmeticCase{"? * ?", "0.999999999999999999", "0.999999999999999999", "0.999999999999999998"},
        ArithmeticCase{"? * ?", "-0.000000000000000001", "0.5", "-0.000000000000000001"},
        ArithmeticCase{"? * ?", "0.000000000000000001", "0.49", "0.000000000000000000"},
        ArithmeticCase{"? * ?", "0.12", "8.33333333333333333", "1.00000000000000000"},
        ArithmeticCase{"? / ?", "2", "3", "0.666667"},
        ArithmeticCase{"? / ?", "-1", "2000000", "-0.000001"},
        ArithmeticCase{"? / ?", "1", "2000001", "0.000000"},
        ArithmeticCase{"? / ?", "999999999999999998", "999999999999999999", "1.000000"},
        ArithmeticCase{"? / ?", "0.001000001", "-2", "-0.000500001"},
        ArithmeticCase{"? / ?", "0", "0.000000000000000001", "0.000000000000000000"},
    };
    for (const auto& test : cases) {
        const std::array inputs{Value{take(Decimal::parse(test.left))},
                                Value{take(Decimal::parse(test.right))}};
        const auto result = take(database.query(std::string("SELECT ") + std::string(test.expression) +
                                                    " FROM arithmetic FETCH FIRST ROW ONLY",
                                                inputs));
        require(take(result.rows.front().get<Decimal>(0)).get().to_string() == test.expected,
                "DECIMAL multiplication and division preserve their prescribed scales and rounding");
    }

    const auto rounded = take(database.query("SELECT ROUND(amount, 1), ROUND(amount), ROUND(amount, NULL), "
                                             "amount / amount, amount * amount, round FROM arithmetic "
                                             "ORDER BY round"));
    require(rounded.rows.size() == 3 && rounded.rows[2].values.size() == 6, "DECIMAL projection shape");
    const auto& positive = rounded.rows[0];
    const auto& negative = rounded.rows[1];
    require(take(positive.get<Decimal>(0)).get().to_string() == "1.3" &&
                take(negative.get<Decimal>(0)).get().to_string() == "-1.3" &&
                take(positive.get<Decimal>(1)).get().to_string() == "1" &&
                take(negative.get<Decimal>(1)).get().to_string() == "-1" &&
                std::holds_alternative<std::monostate>(positive.values[2]) &&
                take(positive.get<Decimal>(3)).get().to_string() == "1.000000" &&
                take(positive.get<Decimal>(4)).get().to_string() == "1.562500" &&
                take(negative.get<std::int64_t>(5)).get() == 2 &&
                std::ranges::all_of(
                    std::span(rounded.rows[2].values).first(5),
                    [](const Value& value) { return std::holds_alternative<std::monostate>(value); }),
            "ROUND ties, DECIMAL NULL propagation and the contextual ROUND identifier");
    const auto grouped = take(database.query("SELECT ROUND(SUM(ROUND(amount, 1)), 2) FROM arithmetic"));
    require(take(grouped.rows[0].get<Decimal>(0)).get().to_string() == "0.00",
            "ROUND composes with SUM and preserves exact scale growth");

    const auto multiply_overflow = database.query("SELECT CAST('999999999999999999' AS DECIMAL) * "
                                                  "CAST('1.01' AS DECIMAL(3,2)) FROM arithmetic");
    const auto divide_overflow =
        database.query("SELECT CAST('1' AS DECIMAL) / "
                       "CAST('0.000000000000000001' AS DECIMAL(18,18)) FROM arithmetic");
    const auto round_overflow = database.query("SELECT ROUND(CAST('999999999999999999' AS DECIMAL), 1) "
                                               "FROM arithmetic");
    require(!multiply_overflow && multiply_overflow.error().code == ErrorCode::limit && !divide_overflow &&
                divide_overflow.error().code == ErrorCode::limit && !round_overflow &&
                round_overflow.error().code == ErrorCode::limit &&
                !database.query("SELECT ROUND(amount, -1) FROM arithmetic") &&
                !database.query("SELECT ROUND(amount, 19) FROM arithmetic") &&
                !database.query("SELECT ROUND(amount, 1.0) FROM arithmetic") &&
                !database.query("SELECT amount * 2 FROM arithmetic") &&
                !database.query("SELECT CAST(amount AS DECIMAL(8,1)) FROM arithmetic"),
            "DECIMAL rejects overflow, invalid scales, mixed arithmetic and inexact casts");
    const auto failed_update = database.execute(
        "UPDATE arithmetic SET amount = ROUND(amount / CAST(round - 2 AS DECIMAL), 3) WHERE round < 3");
    const auto retained = take(database.query("SELECT amount FROM arithmetic WHERE round = 1"));
    require(!failed_update && failed_update.error().code == ErrorCode::invalid_argument &&
                take(retained.rows.front().get<Decimal>(0)).get().to_string() == "1.250",
            "DECIMAL division by zero rolls back statement rows evaluated earlier");
}

/// Checks typed paged row updates and the exact values read after file reopen.
void typed_scalar_contract(const Scratch& scratch) {
    using namespace glifistore;
    const auto early = take(Date::parse("1969-12-31"));
    const auto leap = take(Date::parse("2000-02-29"));
    const auto before_epoch = take(Timestamp::parse("1969-12-31T23:59:59.999999Z"));
    const auto after_epoch = take(Timestamp::parse("2000-02-29T12:34:56.000001Z"));
    const auto amount = take(Decimal::parse("1.2"));
    const std::array before_parameters{Value{before_epoch}};
    const std::array early_parameters{Value{early}};
    const auto path = scratch.path() / "typed-scalars.gsdb";
    for (const auto& owner : {std::filesystem::path{":memory:"}, path}) {
        DatabaseOptions options{.max_workers = 2};
        options.parallel_thresholds.select_projection_min_cells = 1;
        auto database = take(Database::open(owner, options));
        take(database.execute(
            "CREATE TABLE calendar (day DATE PRIMARY KEY, instant TIMESTAMP WITHOUT TIME ZONE, "
            "amount DECIMAL(8,2)) STORAGE HYBRID"));
        take(database.execute("INSERT INTO calendar VALUES (?, ?, ?)", early, before_epoch, amount));
        take(database.execute(
            "INSERT INTO calendar VALUES "
            "(DATE '2000-02-29', TIMESTAMP '2000-02-29 12:34:56.000001', CAST('0.30' AS NUMERIC(8,2))), "
            "(DATE '9999-12-31', NULL, NULL)"));

        const auto sorted = take(database.query(
            "SELECT day, instant, amount FROM calendar WHERE instant >= ? ORDER BY day", before_parameters));
        require(sorted.rows.size() == 2 && take(sorted.rows[0].get<Date>(0)).get() == early &&
                    take(sorted.rows[0].get<Timestamp>(1)).get().microseconds_since_epoch() == -1 &&
                    take(sorted.rows[0].get<Decimal>(2)).get().to_string() == "1.20" &&
                    take(sorted.rows[1].get<Date>(0)).get() == leap &&
                    take(sorted.rows[1].get<Timestamp>(1)).get() == after_epoch,
                "temporal order, typed parameters and declared decimal scale");
        const auto projected = take(database.query("SELECT day, instant, amount FROM calendar"));
        require(projected.rows.size() == 3 && projected.rows[0].values == sorted.rows[0].values &&
                    projected.rows[1].values == sorted.rows[1].values &&
                    std::holds_alternative<std::monostate>(projected.rows[2].values[2]),
                "parallel fixed-width projection preserves the new scalar variants");
        const auto summary = take(database.query("SELECT SUM(amount), COUNT(instant) FROM calendar"));
        require(take(summary.rows[0].get<Decimal>(0)).get().to_string() == "1.50" &&
                    take(summary.rows[0].get<std::int64_t>(1)).get() == 2,
                "exact decimal SUM and temporal COUNT");
        const auto empty =
            take(database.query("SELECT SUM(amount) FROM calendar WHERE day < DATE '0001-01-01'"));
        require(std::holds_alternative<std::monostate>(empty.rows[0].values[0]), "empty decimal SUM");
        const auto duplicate = database.execute("INSERT INTO calendar VALUES (?, NULL, NULL)", early);
        require(!duplicate && duplicate.error().code == ErrorCode::constraint, "DATE primary key identity");
        require(
            !database.execute("INSERT INTO calendar VALUES (DATE '2010-01-01', NULL, 1), "
                              "(DATE '2010-01-02', NULL, CAST('0.001' AS DECIMAL(9,3)))") &&
                take(database.query("SELECT day FROM calendar WHERE day = DATE '2010-01-01'")).rows.empty(),
            "inexact declared decimal scale rolls back all rows in the statement");
        require(!database.query("SELECT day FROM calendar WHERE day = '1969-12-31'") &&
                    !database.query("SELECT CAST('999999999999999999' AS DECIMAL) + CAST('1' AS DECIMAL) "
                                    "FROM calendar"),
                "checked rejection of decimal addition overflow and text-date comparison");
        const auto cancellation = take(database.query(
            "SELECT CAST('100000000000000000' AS DECIMAL(18)) "
            "- CAST('99999999999999999.9' AS DECIMAL(18,1)) FROM calendar FETCH FIRST ROW ONLY"));
        require(take(cancellation.rows[0].get<Decimal>(0)).get().to_string() == "0.1",
                "decimal alignment permits an exact representable difference");

        auto pinned = take(database.begin_transaction());
        take(database.execute(
            "UPDATE calendar SET amount = amount + CAST('0.01' AS DECIMAL(8,2)) WHERE day = ?", early));
        const auto old = take(pinned.query("SELECT amount FROM calendar WHERE day = ?", early_parameters));
        const auto current =
            take(database.query("SELECT amount FROM calendar WHERE day = ?", early_parameters));
        require(take(old.rows[0].get<Decimal>(0)).get().to_string() == "1.20" &&
                    take(current.rows[0].get<Decimal>(0)).get().to_string() == "1.21",
                "pinned scalar values across an exact point update");
        pinned.rollback();
        success(database.consolidate());

        take(database.execute("CREATE TABLE decimal_keys (k DEC(8,2) PRIMARY KEY)"));
        take(database.execute("INSERT INTO decimal_keys VALUES (1)"));
        const auto equivalent = take(Decimal::parse("1.000"));
        const std::array equivalent_parameters{Value{equivalent}};
        require(!database.execute("INSERT INTO decimal_keys VALUES (?)", equivalent) &&
                    take(database.query("SELECT k FROM decimal_keys WHERE k = ?", equivalent_parameters))
                            .rows.size() == 1,
                "numeric DECIMAL identity across scales");
    }

    {
        auto reopened = take(Database::open(path));
        const auto restored =
            take(reopened.query("SELECT day, instant, amount FROM calendar WHERE day = ?", early_parameters));
        require(restored.rows.size() == 1 && take(restored.rows[0].get<Date>(0)).get() == early &&
                    take(restored.rows[0].get<Timestamp>(1)).get() == before_epoch &&
                    take(restored.rows[0].get<Decimal>(2)).get().to_string() == "1.21",
                "consolidated temporal and decimal catalog reopens exactly");
    }

    const auto paged_path = scratch.path() / "paged-typed-scalars.gsdb";
    {
        auto database = take(Database::open(paged_path));
        take(database.execute(
            "CREATE TABLE typed (id BIGINT PRIMARY KEY, day DATE, instant TIMESTAMP, n DECIMAL(8,2)) "
            "STORAGE ROW"));
        take(database.execute("INSERT INTO typed VALUES (?, ?, ?, ?)", 1, early, before_epoch, amount));
        take(database.execute("UPDATE typed SET day = ?, instant = ? WHERE id = 1", leap, after_epoch));
    }
    {
        const auto snapshot = take(storage::paged::File::open(paged_path));
        const auto roots = take(snapshot->root_set());
        require(!roots.catalog.is_null(), "typed fields publish in the V3 catalog");
    }
    auto paged = take(Database::open(paged_path));
    const auto restored = take(paged.query("SELECT day, instant, n FROM typed WHERE id = 1"));
    require(restored.rows.size() == 1 && take(restored.rows[0].get<Date>(0)).get() == leap &&
                take(restored.rows[0].get<Timestamp>(1)).get() == after_epoch &&
                take(restored.rows[0].get<Decimal>(2)).get().to_string() == "1.20",
            "paged typed row update and reopen preserve exact values");
}

/// Checks that concurrent named zone bindings preserve exact result values.
void named_zone_contract() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute(
        "CREATE TABLE zone_events (id BIGINT PRIMARY KEY, instant TIMESTAMP WITH TIME ZONE)"));
    take(database.execute("INSERT INTO zone_events VALUES "
                          "(1, TIMESTAMP '2025-01-15 12:34:56.123456' AT TIME ZONE 'Europe/Rome'), "
                          "(2, TIMESTAMP '2025-07-15 12:34:56.123456' AT TIME ZONE 'Europe/Rome'), "
                          "(3, NULL)"));
    constexpr auto rebound =
        "SELECT id, instant, instant AT TIME ZONE 'Europe/Rome' FROM zone_events ORDER BY id";
    const auto restored = take(database.query(rebound));
    require(restored.rows.size() == 3 &&
                take(restored.rows[0].get<TimestampWithZone>(1)).get().to_string() ==
                    "2025-01-15 11:34:56.123456+00:00" &&
                take(restored.rows[1].get<TimestampWithZone>(1)).get().to_string() ==
                    "2025-07-15 10:34:56.123456+00:00" &&
                take(restored.rows[1].get<Timestamp>(2)).get().to_string() == "2025-07-15T12:34:56.123456Z" &&
                std::holds_alternative<std::monostate>(restored.rows[2].values[2]),
            "named zone conversions preserve microseconds and distinguish seasonal offsets");

    const auto boundaries = take(database.query(
        "SELECT TIMESTAMP '2025-03-30 00:59:59.999999+00:00' AT TIME ZONE 'Europe/Rome', "
        "TIMESTAMP '2025-03-30 01:00:00+00:00' AT TIME ZONE 'Europe/Rome', "
        "TIMESTAMP '1970-01-01 00:00:00.000001' AT TIME ZONE 'Africa/Monrovia', "
        "TIMESTAMP '2050-07-01 12:00:00' AT TIME ZONE 'Europe/Rome', "
        "TIMESTAMP '0001-01-01 00:00:00' AT TIME ZONE 'Etc/UTC' FROM zone_events WHERE id = 1"));
    const auto& boundary = boundaries.rows[0];
    require(take(boundary.get<Timestamp>(0)).get().to_string() == "2025-03-30T01:59:59.999999Z" &&
                take(boundary.get<Timestamp>(1)).get().to_string() == "2025-03-30T03:00:00Z" &&
                take(boundary.get<TimestampWithZone>(2)).get().to_string() ==
                    "1970-01-01 00:44:30.000001+00:00" &&
                take(boundary.get<TimestampWithZone>(3)).get().to_string() == "2050-07-01 10:00:00+00:00" &&
                take(boundary.get<TimestampWithZone>(4)).get().to_string() == "0001-01-01 00:00:00+00:00",
            "named rules retain transition edges, historical offset seconds and recurrence rules");

    const auto reject = [&](std::string_view query, ErrorCode code) {
        const auto result = database.query(query);
        require(!result && result.error().code == code, "named zone conversion must reject");
    };
    reject("SELECT TIMESTAMP '2025-03-30 02:30:00' AT TIME ZONE 'Europe/Rome' FROM zone_events",
           ErrorCode::invalid_argument);
    reject("SELECT TIMESTAMP '2025-10-26 02:30:00' AT TIME ZONE 'Europe/Rome' FROM zone_events",
           ErrorCode::invalid_argument);
    reject("SELECT TIMESTAMP '2011-12-30 12:00:00' AT TIME ZONE 'Pacific/Apia' FROM zone_events",
           ErrorCode::invalid_argument);
    reject("SELECT TIMESTAMP '2025-04-06 01:45:00' AT TIME ZONE 'Australia/Lord_Howe' FROM zone_events",
           ErrorCode::invalid_argument);
    reject("SELECT instant AT TIME ZONE 'Europe/Unknown' FROM zone_events WHERE id = -1",
           ErrorCode::invalid_argument);
    reject("SELECT instant AT TIME ZONE '../Europe/Rome' FROM zone_events", ErrorCode::invalid_argument);
    reject("SELECT instant AT TIME ZONE 'PST' FROM zone_events", ErrorCode::invalid_argument);
    reject("SELECT TIME '12:00:00' AT TIME ZONE 'UTC' FROM zone_events", ErrorCode::unsupported);

    const auto rollback = database.execute(
        "INSERT INTO zone_events VALUES (4, TIMESTAMP '0001-01-01 00:00:00' AT TIME ZONE 'UTC'), "
        "(5, TIMESTAMP '2025-03-30 02:00:00' AT TIME ZONE 'Europe/Rome')");
    require(!rollback && take(database.query("SELECT id FROM zone_events WHERE id >= 4")).rows.empty(),
            "nonexistent local timestamp aborts all rows in the statement");

    Result<QueryResult> concurrent;
    std::jthread other([&] { concurrent = database.query(rebound); });
    const auto caller = take(database.query(rebound));
    other.join();
    const auto parallel = take(std::move(concurrent));
    require(caller.columns == parallel.columns &&
                std::ranges::equal(caller.rows, parallel.rows, {}, &Row::values, &Row::values),
            "concurrent named zone bindings preserve exact result values");
}

/// Checks fixed-offset primary key duplicate and lookup use normalized identity.
void fixed_offset_and_interval_contract(const Scratch& scratch) {
    using namespace glifistore;
    const auto clock = take(Time::parse("23:59:59.999999"));
    const auto utc_clock = take(TimeWithZone::parse("10:00:00-14:00"));
    const auto utc_stamp = take(TimestampWithZone::parse("1970-01-01 01:29:59.999999+01:30"));
    const auto months = take(YearMonthInterval::from_coordinate(-14));
    const auto duration = take(DayTimeInterval::from_coordinate(90061000001));
    const auto path = scratch.path() / "fixed-offset-and-interval.gsdb";
    {
        DatabaseOptions options{.max_workers = 2};
        options.parallel_thresholds.select_projection_min_cells = 1;
        auto database = take(Database::open(path, options));
        take(database.execute("CREATE TABLE events (id BIGINT PRIMARY KEY, civil TIME WITHOUT TIME ZONE, "
                              "clock TIME WITH TIME ZONE, instant TIMESTAMP WITH TIME ZONE, "
                              "months INTERVAL YEAR TO MONTH, elapsed INTERVAL DAY TO SECOND) STORAGE ROW"));
        take(database.execute("INSERT INTO events VALUES (?, ?, ?, ?, ?, ?)", 1, clock, utc_clock, utc_stamp,
                              months, duration));
        take(database.execute(
            "INSERT INTO events VALUES (2, TIME '00:00:00', TIME '01:00:00+01:00', "
            "TIMESTAMP '1969-12-31 23:59:59.999999+00:00', INTERVAL '-14' MONTH, "
            "INTERVAL '25:01:01.000001' HOUR TO SECOND), (3, NULL, NULL, NULL, NULL, NULL)"));
        const auto all = take(database.query("SELECT civil, clock, instant, months, elapsed FROM events"));
        require(all.rows.size() == 3 &&
                    all.rows[0].values == std::vector<Value>{clock, utc_clock, utc_stamp, months, duration} &&
                    all.rows[1].values[1] == all.rows[0].values[1] &&
                    all.rows[1].values[2] == all.rows[0].values[2] &&
                    all.rows[1].values[3] == all.rows[0].values[3] &&
                    all.rows[1].values[4] == all.rows[0].values[4] &&
                    std::holds_alternative<std::monostate>(all.rows[2].values[4]),
                "fixed-width projections agree for equivalent offsets and interval qualifiers");
        const auto groups = take(database.query(
            "SELECT clock, instant, months, elapsed, COUNT(*) FROM events WHERE clock IS NOT NULL "
            "GROUP BY clock, instant, months, elapsed"));
        require(groups.rows.size() == 1 && take(groups.rows[0].get<std::int64_t>(4)).get() == 2,
                "canonical time and interval grouping");
        const auto sorted = take(database.query("SELECT civil FROM events WHERE civil IS NOT NULL "
                                                "ORDER BY civil"));
        require(sorted.rows.size() == 2 && take(sorted.rows[0].get<Time>(0)).get().coordinate() == 0 &&
                    take(sorted.rows[1].get<Time>(0)).get() == clock,
                "civil TIME orders by its microsecond coordinate");
        require(!database.execute("UPDATE events SET civil = ? WHERE id = 1", utc_clock) &&
                    !database.query("SELECT * FROM events WHERE months = elapsed"),
                "assignment and comparison keep distinct temporal and interval families");
        auto before = take(database.begin_transaction());
        take(database.execute("UPDATE events SET months = INTERVAL '-15' MONTH WHERE id = 1"));
        const auto pinned = take(before.query("SELECT months FROM events WHERE id = 1"));
        require(pinned.rows[0].values[0] == Value{months}, "pinned interval survives a point update");
        before.rollback();
    }
    {
        auto database = take(Database::open(path));
        const std::array params{Value{utc_stamp}};
        const auto stored = take(database.query("SELECT civil, clock, instant, months, elapsed FROM events "
                                                "WHERE id = 1 AND instant = ?",
                                                params));
        require(stored.rows.size() == 1 && take(stored.rows[0].get<Time>(0)).get() == clock &&
                    take(stored.rows[0].get<TimeWithZone>(1)).get() == utc_clock &&
                    take(stored.rows[0].get<TimestampWithZone>(2)).get() == utc_stamp &&
                    take(stored.rows[0].get<YearMonthInterval>(3)).get().coordinate() == -15 &&
                    take(stored.rows[0].get<DayTimeInterval>(4)).get() == duration,
                "V3 update and reopen preserve all five scalar families");
    }
    auto memory = take(Database::open(":memory:"));
    take(memory.execute("CREATE TABLE instants (instant TIMESTAMP WITH TIME ZONE PRIMARY KEY, n BIGINT)"));
    take(memory.execute("INSERT INTO instants VALUES (?, 1)", utc_stamp));
    const auto duplicate =
        memory.execute("INSERT INTO instants VALUES (TIMESTAMP '1969-12-31 23:59:59.999999+00:00', 2)");
    require(!duplicate && duplicate.error().code == ErrorCode::constraint &&
                take(memory.query("SELECT n FROM instants WHERE instant = "
                                  "TIMESTAMP '1969-12-31 23:59:59.999999+00:00'"))
                        .rows.size() == 1,
            "fixed-offset primary key duplicate and lookup use normalized identity");
}

/// Checks that rejected precision leaves the earlier row set.
void temporal_precision_contract(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "temporal-precision.gsdb";
    const auto civil = take(Timestamp::from_microseconds(-1000));
    const auto instant = take(TimestampWithZone::from_coordinate(-100'000));
    const auto clock = take(Time::parse("12:00:00"));
    const auto zoned_clock = take(TimeWithZone::parse("14:00:00.01+02:00"));
    const auto months = take(YearMonthInterval::from_coordinate(120));
    const auto duration = take(DayTimeInterval::from_coordinate(-599'990'000));
    const auto rejected = [](const Result<QueryResult>& result, std::string_view message) {
        require(!result && result.error().code == ErrorCode::constraint, message);
    };
    {
        auto database = take(Database::open(path));
        take(database.execute(
            "CREATE TABLE precision_contract (id BIGINT PRIMARY KEY, fine TIMESTAMP(3) WITHOUT TIME ZONE, "
            "instant TIMESTAMP(1) WITH TIME ZONE, civil TIME(0), shifted TIME(2) WITH TIME ZONE, "
            "years INTERVAL YEAR(2), duration INTERVAL MINUTE(1) TO SECOND(2)) STORAGE ROW"));
        take(database.execute("INSERT INTO precision_contract VALUES (?, ?, ?, ?, ?, ?, ?)", 1, civil,
                              instant, clock, zoned_clock, months, duration));

        rejected(database.execute("INSERT INTO precision_contract (id, civil) "
                                  "VALUES (2, TIME '00:00:00'), (3, TIME '00:00:00.1')"),
                 "inexact time rejects the whole multirow insert");
        require(take(database.query("SELECT id FROM precision_contract")).rows.size() == 1,
                "rejected precision leaves the earlier row set");
        rejected(database.execute("UPDATE precision_contract SET years = INTERVAL '1' MONTH WHERE id = 1"),
                 "a YEAR column requires whole years");
        rejected(database.execute("UPDATE precision_contract SET years = INTERVAL '100' YEAR WHERE id = 1"),
                 "interval column checks source leading magnitude");
        rejected(database.execute("UPDATE precision_contract SET duration = INTERVAL '10:00' MINUTE TO "
                                  "SECOND WHERE id = 1"),
                 "minute range checks its leading field");
        rejected(database.execute("UPDATE precision_contract SET duration = INTERVAL '0.001' SECOND "
                                  "WHERE id = 1"),
                 "interval assignment checks fractional precision");
        take(database.execute("UPDATE precision_contract SET shifted = TIME '14:00:00.020000+02:00' "
                              "WHERE id = 1"));
    }
    {
        auto database = take(Database::open(path));
        const auto stored = take(database.query(
            "SELECT fine, instant, civil, shifted, years, duration FROM precision_contract WHERE id = 1"));
        require(stored.rows.size() == 1 &&
                    stored.rows[0].values ==
                        std::vector<Value>{civil, instant, clock,
                                           take(TimeWithZone::parse("12:00:00.02+00:00")), months, duration},
                "reopened paged catalog retains precise coordinates through a sparse replacement");
        rejected(database.execute("UPDATE precision_contract SET fine = "
                                  "TIMESTAMP '1969-12-31 23:59:59.999999' WHERE id = 1"),
                 "reopened civil timestamp enforces signed fractional precision");
        rejected(database.execute("UPDATE precision_contract SET instant = "
                                  "TIMESTAMP '1970-01-01 01:29:59.990000+01:30' WHERE id = 1"),
                 "reopened zoned timestamp enforces normalized UTC precision");
        rejected(database.execute("UPDATE precision_contract SET shifted = "
                                  "TIME '14:00:00.021+02:00' WHERE id = 1"),
                 "reopened zoned time enforces normalized UTC precision");
        rejected(database.execute("UPDATE precision_contract SET years = INTERVAL '2' MONTH WHERE id = 1"),
                 "reopened interval keeps its exact field restriction");
    }
}

/// Checks min and max stay contextual column names.
void sql_min_max_contract() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE extrema (id BIGINT, g BIGINT, n BIGINT, label TEXT, "
                          "amount DECIMAL(8,2), day DATE, r DOUBLE, min BIGINT, max BIGINT)"));
    take(database.execute("INSERT INTO extrema VALUES "
                          "(1,1,7,'zeta', CAST('1.10' AS DECIMAL(8,2)), DATE '2024-01-03',-0.0,12,22), "
                          "(2,1,-9,'alpha', CAST('-2.50' AS DECIMAL(8,2)), DATE '1969-12-31',0.0,13,23), "
                          "(3,1,NULL,NULL,NULL,NULL,NULL,14,24), (4,2,NULL,NULL,NULL,NULL,NULL,15,25)"));
    constexpr auto typed = "SELECT MIN(n) AS low, MAX(n) AS high, MIN(label), MAX(label), "
                           "MIN(amount), MAX(day), MIN(r) FROM extrema";
    const auto verify_initial = [&](const QueryResult& result) {
        require(result.columns == std::vector<std::string>{"low", "high", "min(label)", "max(label)",
                                                           "min(amount)", "max(day)", "min(r)"} &&
                    result.rows.size() == 1,
                "extrema projections expose aliases and aggregate names");
        const auto& row = result.rows.front();
        require(row.values == std::vector<Value>{std::int64_t{-9}, std::int64_t{7}, std::string{"alpha"},
                                                 std::string{"zeta"}, take(Decimal::parse("-2.50")),
                                                 take(Date::parse("2024-01-03")), -0.0} &&
                    std::bit_cast<std::uint64_t>(std::get<double>(row.values.back())) ==
                        std::bit_cast<std::uint64_t>(-0.0),
                "extrema compare typed values and retain the first equal representation");
    };
    verify_initial(take(database.query(typed)));
    require(take(database.query("SELECT min, max, \"min\", \"max\" FROM extrema WHERE id = 1"))
                    .rows.front()
                    .values ==
                std::vector<Value>{std::int64_t{12}, std::int64_t{22}, std::int64_t{12}, std::int64_t{22}},
            "min and max stay contextual column names");

    const std::vector<Value> null_pair(2);
    require(take(database.query("SELECT MIN(n), MAX(NULL) FROM extrema WHERE id > 10")).rows.front().values ==
                null_pair,
            "empty aggregate produces one row of NULL extrema");
    require(take(database.query("SELECT MIN(n), MAX(n) FROM extrema WHERE g = 2")).rows.front().values ==
                null_pair,
            "nonempty all-NULL group produces NULL extrema");
    const std::array<Value, 1> parameters{std::int64_t{10}};
    require(
        take(database.query("SELECT MIN(n + ?), MAX(n * n) FROM extrema", parameters)).rows.front().values ==
            std::vector<Value>{std::int64_t{1}, std::int64_t{81}},
        "computed extrema retain their owned values across iterations");

    auto old = take(database.begin_transaction());
    success(database.consolidate());
    verify_initial(take(database.query(typed)));
    take(database.execute("INSERT INTO extrema VALUES (5,1,11,'beta',NULL,NULL,NULL,16,26)"));
    const auto grouped = take(database.query("SELECT g, MIN(n), MAX(n), COUNT(n) FROM extrema "
                                             "GROUP BY g ORDER BY g"));
    require(
        grouped.rows.size() == 2 &&
            grouped.rows[0].values ==
                std::vector<Value>{std::int64_t{1}, std::int64_t{-9}, std::int64_t{11}, std::int64_t{3}} &&
            grouped.rows[1].values == std::vector<Value>{std::int64_t{2}, Value{}, Value{}, std::int64_t{0}},
        "groups reduce across consolidated and delta rows with NULL omission");
    verify_initial(take(old.query(typed)));

    for (const auto* sql : {"SELECT MIN(*) FROM extrema", "SELECT MAX(MIN(id)) FROM extrema",
                            "SELECT id FROM extrema WHERE MAX(id) > 0", "SELECT MAX(missing) FROM extrema"}) {
        require(!database.query(sql), "invalid aggregate operands and contexts reject");
    }
    const auto unsafe_operand = database.query("SELECT MAX(10 / (id - 2)) FROM extrema");
    require(!unsafe_operand && unsafe_operand.error().message == "invalid BIGINT division",
            "extrema evaluate operand failures in encounter order");

    take(database.execute("CREATE TABLE packed_extrema (n BIGINT NOT NULL)"));
    take(database.execute(
        "INSERT INTO packed_extrema VALUES (3), (-9223372036854775808), (9223372036854775807)"));
    require(take(database.query("SELECT MIN(n), MAX(n) FROM packed_extrema")).rows.front().values ==
                std::vector<Value>{std::numeric_limits<std::int64_t>::min(),
                                   std::numeric_limits<std::int64_t>::max()},
            "packed BIGINT extrema preserve scratch values across iterations");

    std::string insert = "INSERT INTO packed_extrema VALUES (0)";
    for (std::size_t row = 1; row < 608; ++row) {
        insert += ",(0)";
    }
    take(database.execute(insert));
    const std::array<Value, 1> long_text{std::string(1024 * 1024, 'x')};
    require(take(database.query("SELECT MIN(?) FROM packed_extrema", long_text)).rows.front().values ==
                std::vector<Value>{long_text.front()},
            "extrema charge long TEXT comparisons up to the statement boundary");
    take(database.execute("INSERT INTO packed_extrema VALUES (0)"));
    const auto text_limit = database.query("SELECT MAX(?) FROM packed_extrema", long_text);
    require(!text_limit && text_limit.error().code == ErrorCode::limit,
            "extrema reject once TEXT comparisons exceed the statement allowance");
}

/// Checks typed predicates, grouping and HAVING precede the ordered result window.
void typed_query_and_rollback(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "typed-query-and-rollback.gsdb";
    const auto january = take(TimestampWithZone::parse("2025-01-15 11:00:00+00:00"));
    const auto february = take(TimestampWithZone::parse("2025-02-15 11:00:00+00:00"));
    const auto first_group = take(YearMonthInterval::from_coordinate(1));
    const auto second_group = take(YearMonthInterval::from_coordinate(2));
    const std::array<Value, 5> parameters{january, february, take(Decimal::parse("-1.000")), std::int64_t{1},
                                          std::int64_t{1}};
    constexpr auto grouped =
        "SELECT q.period, SUM(q.amount) AS total, MIN(q.instant) AS first_instant FROM settlement AS q "
        "WHERE q.instant IN (?, ?) OR q.instant IS NULL GROUP BY q.period "
        "HAVING SUM(q.amount) >= ? ORDER BY total DESC OFFSET ? ROWS FETCH NEXT ? ROWS ONLY";
    const auto verify_group = [&](auto& owner, YearMonthInterval period, std::string_view total,
                                  TimestampWithZone instant) {
        const QueryResult result = take(owner.query(grouped, parameters));
        require(result.columns == std::vector<std::string>{"period", "total", "first_instant"} &&
                    result.rows.size() == 1 &&
                    take(result.rows[0].get<YearMonthInterval>(0)).get() == period &&
                    take(result.rows[0].get<Decimal>(1)).get().to_string() == total &&
                    take(result.rows[0].get<TimestampWithZone>(2)).get() == instant,
                "typed predicates, grouping and HAVING precede the ordered result window");
    };
    const auto verify_identity = [](Database& owner) {
        const auto result = take(owner.query(
            "SELECT DISTINCT CASE WHEN id = 1 THEN ROUND(amount, 2) ELSE amount END AS amount_key, instant "
            "FROM settlement WHERE id <= 4 ORDER BY amount_key DESC NULLS LAST"));
        require(result.rows.size() == 3 && take(result.rows[0].get<Decimal>(0)).get().to_string() == "1.25" &&
                    take(result.rows[1].get<Decimal>(0)).get().to_string() == "-0.500" &&
                    result.rows[2].values == std::vector<Value>{Value{}, Value{}},
                "DISTINCT merges equal decimal and zoned values and retains the first written scale");
    };
    {
        auto database = take(Database::open(path));
        take(
            database.execute("CREATE TABLE settlement (id BIGINT PRIMARY KEY, period INTERVAL YEAR TO MONTH, "
                             "amount DECIMAL(8,3), instant TIMESTAMP WITH TIME ZONE) STORAGE HYBRID"));
        take(database.execute(
            "INSERT INTO settlement VALUES "
            "(1, INTERVAL '1' MONTH, CAST('1.250' AS DECIMAL(8,3)), TIMESTAMP '2025-01-15 12:00:00+01:00'), "
            "(2, INTERVAL '1' MONTH, CAST('1.250' AS DECIMAL(8,3)), TIMESTAMP '2025-01-15 10:00:00-01:00'), "
            "(3, INTERVAL '2' MONTH, CAST('-0.500' AS DECIMAL(8,3)), ?), "
            "(4, INTERVAL '2' MONTH, NULL, NULL)",
            february));
        verify_group(database, second_group, "-0.500", february);
        verify_identity(database);
        success(database.consolidate());
        auto pinned = take(database.begin_transaction());
        auto writer = take(database.begin_transaction());
        take(writer.execute("INSERT INTO settlement VALUES (5, INTERVAL '2' MONTH, 5, ?)", february));
        const auto rejected = writer.execute(
            "UPDATE settlement SET amount = CASE WHEN id = 2 "
            "THEN amount / CAST('0' AS DECIMAL) ELSE amount + CAST('1' AS DECIMAL) END WHERE id <= 2");
        require(!rejected && rejected.error().code == ErrorCode::invalid_argument &&
                    rejected.error().message == "DECIMAL division by zero",
                "reached DECIMAL division rejects the typed update");
        verify_group(writer, first_group, "2.500", january);
        verify_group(database, second_group, "-0.500", february);
        success(writer.commit());
        verify_group(pinned, second_group, "-0.500", february);
        verify_group(database, first_group, "2.500", january);
        verify_identity(database);
    }
    auto reopened = take(Database::open(path));
    verify_group(reopened, first_group, "2.500", january);
    verify_identity(reopened);
}

/// Packed JOIN stages read consolidated and delta cells and retain the joined row order.
void packed_join_intermediates() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE join_left (id BIGINT PRIMARY KEY, score BIGINT NOT NULL)"));
    take(database.execute("CREATE TABLE join_right (id BIGINT PRIMARY KEY, points BIGINT NOT NULL)"));
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    take(database.execute("INSERT INTO join_left VALUES (3, ?), (1, 21), (2, 22)", low));
    take(database.execute("INSERT INTO join_right VALUES (1, ?), (3, 43), (4, 44)", high));
    success(database.consolidate());
    auto prior = take(database.begin_transaction());
    take(database.execute("INSERT INTO join_left VALUES (4, 24), (5, 25)"));
    take(database.execute("INSERT INTO join_right VALUES (2, 42)"));

    constexpr auto joined = "SELECT id, a.id AS left_id, b.id AS right_id, a.score, b.points "
                            "FROM join_left a JOIN join_right b USING (id)";
    const auto result = take(database.query(joined));
    const std::array expected{
        Row{{std::int64_t{3}, std::int64_t{3}, std::int64_t{3}, low, std::int64_t{43}}},
        Row{{std::int64_t{1}, std::int64_t{1}, std::int64_t{1}, std::int64_t{21}, high}},
        Row{{std::int64_t{2}, std::int64_t{2}, std::int64_t{2}, std::int64_t{22}, std::int64_t{42}}},
        Row{{std::int64_t{4}, std::int64_t{4}, std::int64_t{4}, std::int64_t{24}, std::int64_t{44}}},
    };
    require(std::ranges::equal(result.rows, expected, {}, &Row::values, &Row::values),
            "packed joins preserve original values, merged keys and encounter order");
    require(std::ranges::equal(take(prior.query(joined)).rows, std::span{expected}.first(2), {}, &Row::values,
                               &Row::values),
            "packed joins borrow both operands from the retained snapshot");

    const auto chained = take(database.query("SELECT COUNT(*), MIN(a.score), MAX(b.points) "
                                             "FROM join_left a JOIN join_right b ON a.id=b.id "
                                             "JOIN join_left c ON b.id=c.id"));
    require(chained.rows.size() == 1 &&
                chained.rows.front().values == std::vector<Value>{std::int64_t{4}, low, high},
            "chained joins and aggregates consume packed intermediates");
    const auto extended = take(database.query("SELECT a.id, b.points FROM join_left a "
                                              "LEFT JOIN join_right b ON a.id=b.id WHERE a.id=5"));
    require(extended.rows.size() == 1 &&
                extended.rows.front().values == std::vector<Value>{std::int64_t{5}, std::monostate{}},
            "outer JOIN retains the generic representation for null extension");
}

/// Verify narrow derived joins against the visible file generation and private operand owners.
void derived_join_file_ranges(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::int64_t original_id = 24;
    constexpr std::int64_t moved_id = 97;
    constexpr auto sql = "SELECT a.id,b.v FROM (SELECT id FROM joined_range WHERE id >= ? AND id < ?) a "
                         "JOIN (SELECT id,v FROM joined_range WHERE ? > id AND ? <= id) b "
                         "ON a.id=b.id ORDER BY a.id";
    const auto path = scratch.path() / "derived-join-file-ranges.gsdb";
    {
        auto file = take(Database::open(path, DatabaseOptions{.max_workers = 1}));
        take(file.execute("CREATE TABLE joined_range (id BIGINT PRIMARY KEY, v BIGINT NOT NULL, "
                          "untouched BIGINT NOT NULL)"));
        std::string insert = "INSERT INTO joined_range VALUES (?,?,?)";
        std::vector<Value> values{std::int64_t{0}, std::int64_t{100}, std::int64_t{1'000}};
        for (std::int64_t id = 1; id < 96; ++id) {
            insert += ",(?,?,?)";
            values.emplace_back(id);
            values.emplace_back(id + 100);
            values.emplace_back(id + 1'000);
        }
        take(file.execute(insert, std::span<const Value>{values}));
    }
    auto file = take(Database::open(path, DatabaseOptions{.max_workers = 1}));
    const auto join = [&](auto& owner, std::int64_t lower, std::int64_t upper) {
        const std::array<Value, 4> endpoints{lower, upper, upper, lower};
        return take(owner.query(sql, endpoints));
    };
    const auto check = [&](auto& owner, std::int64_t lower, std::int64_t upper) {
        const auto result = join(owner, lower, upper);
        require(result.rows.size() == static_cast<std::size_t>(upper - lower),
                "derived join preserves the admitted range cardinality");
        for (auto id = lower; id < upper; ++id) {
            require(result.rows[static_cast<std::size_t>(id - lower)].values ==
                        std::vector<Value>{id, (id == moved_id ? original_id : id) + 100},
                    "derived join preserves the projected cells in key order");
        }
    };
    check(file, 24, 40);
    check(file, 24, 40);
    const auto reordered = take(file.query(
        "SELECT a.v,a.id FROM (SELECT v,id FROM joined_range WHERE id >= 24 AND id < 40) a ORDER BY a.id"));
    require(reordered.rows.size() == 16 &&
                reordered.rows.front().values == std::vector<Value>{std::int64_t{124}, std::int64_t{24}},
            "a reused range keeps the directed projection ordinals");
    const auto exclusive = take(file.query(
        "SELECT a.id FROM (SELECT id FROM joined_range WHERE id > 24 AND id < 40) a ORDER BY a.id"));
    require(exclusive.rows.size() == 15 &&
                exclusive.rows.front().values == std::vector<Value>{std::int64_t{25}},
            "narrow range reuse distinguishes endpoint inclusivity");
    check(file, 0, 64);
    check(file, 0, 65);
    const auto check_broad = [](const Database& owner) {
        const auto expected = take(owner.query("SELECT id,v,v AS echo FROM joined_range"));
        const auto actual =
            take(owner.query("SELECT a.id,a.v,a.echo FROM "
                             "(SELECT v AS echo,id,v FROM joined_range WHERE id>=0 AND id<1000) a"));
        require(actual.columns == expected.columns &&
                    std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
                "broad derived range transfers repeated lanes in encounter order");
    };
    check_broad(file);
    require(join(file, 40, 40).rows.empty(), "empty derived operands admit an empty match sequence");
    require(join(file, 41, 40).rows.empty(), "a reversed range retains no candidate rows");
    {
        auto delta = take(file.begin_transaction());
        success(file.consolidate());
        check(file, 15, 35);
        check(delta, 15, 35);
        check_broad(file);
    }
    take(file.execute("INSERT INTO joined_range VALUES (96,196,1096)"));
    check(file, 94, 97);

    const auto lateral = take(
        file.query("SELECT a.id,b.v FROM (SELECT id FROM joined_range WHERE id >= 24 AND id < 40) a "
                   "JOIN LATERAL (SELECT v FROM joined_range t WHERE t.id=a.id) b ON TRUE ORDER BY a.id"));
    require(std::ranges::equal(lateral.rows, join(file, 24, 40).rows, {}, &Row::values, &Row::values),
            "dependent right rows borrow the active short derived left input");

    const auto invalid =
        file.query("SELECT a.id FROM (SELECT id FROM joined_range WHERE id >= 40 AND id < 40) a CROSS JOIN "
                   "(SELECT 1 / (id - 24) AS v FROM joined_range WHERE id >= 24 AND id < 25) b");
    require(!invalid && invalid.error().message == "invalid BIGINT division",
            "an empty left operand preserves independent right projection failures");

    auto predecessor = take(file.begin_transaction());
    auto writer = take(file.begin_transaction());
    take(writer.execute("UPDATE joined_range SET id = ? WHERE id = ?", moved_id, original_id));
    require(join(writer, 24, 25).rows.empty(), "a private row reordering has no published key witness");
    check(writer, moved_id, moved_id + 1);
    check(predecessor, 24, 25);
    success(writer.commit());
    require(join(file, 24, 25).rows.empty(), "an identical narrow interval binds the new epoch after commit");
    check(file, moved_id, moved_id + 1);
    check(predecessor, 24, 25);
    check_broad(file);
    take(file.execute("CREATE TABLE inverted_range (id BIGINT PRIMARY KEY NOT NULL,v BIGINT NOT NULL) "
                      "STORAGE ROW"));
    take(file.execute("INSERT INTO inverted_range VALUES (5,10),(1,20),(9,30),(7,40)"));
    const auto inverted = take(file.query("SELECT s.id,s.v FROM (SELECT id,v FROM inverted_range "
                                          "WHERE id>=0 AND id<1000) s"));
    const auto ordinary_inverted = take(file.query("SELECT id,v FROM inverted_range"));
    require(std::ranges::equal(inverted.rows, ordinary_inverted.rows, {}, &Row::values, &Row::values) &&
                inverted.rows.size() == 4,
            "broad typed candidate inversion discards its prefix before ordinary encounter fallback");
}

/// Check private coordinates across all owner states and through an indexed SELECT intermediate.
void paged_indexed_row_offsets(const Scratch& scratch) {
    using namespace glifistore;
    using detail::PagedRowOffsets;
    constexpr auto prefix = PagedRowOffsets::kPrefixRows;
    constexpr auto stride = PagedRowOffsets::kRowsPerPage;
    constexpr auto count = prefix + 6 * stride + 7;
    const auto offset_at = [](std::size_t ordinal) -> std::uint64_t {
        return static_cast<std::uint64_t>(ordinal) * 17;
    };
    PagedRowOffsets offsets{count, offset_at(count)};
    require(!offsets.append(1) && offsets.size() == 0, "offset owner starts at the first frame");
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        success(offsets.append(offset_at(ordinal)));
        if (ordinal + 1 == prefix + stride - 1) {
            require(!offsets.has_pages() && take(offsets.at(ordinal)) == offset_at(ordinal),
                    "the resident prefix and partial page need no offset descriptor");
        }
    }
    require(offsets.has_pages() && offsets.size() == count, "whole offset pages cross the private file");
    for (std::size_t index = 0; index < count; ++index) {
        const auto ordinal = (index * (count - 1) + prefix) % count;
        require(take(offsets.at(ordinal)) == offset_at(ordinal),
                "reverse replay preserves checked coordinates across prefix, windows and tail");
    }
    const auto beyond = offsets.append(offset_at(count));
    require(!beyond && beyond.error().code == ErrorCode::limit && !offsets.at(count),
            "offset limits reject without adding an ordinal");
    PagedRowOffsets small{3, 32};
    success(small.append(0));
    success(small.append(16));
    require(!small.append(15) && !small.append(32) && small.size() == 2,
            "out-of-order and out-of-extent coordinates preserve the accepted prefix");

    constexpr auto rows = prefix + stride + 8;
    auto file = take(Database::open(scratch.path() / "indexed-row-offsets.gsdb"));
    take(file.execute("CREATE TABLE indexed_rows (id BIGINT PRIMARY KEY, points BIGINT NOT NULL)"));
    auto seed = take(file.begin_transaction());
    constexpr std::size_t batch_rows = 2'000;
    for (std::size_t start = 0; start < rows; start += batch_rows) {
        std::string insert = "INSERT INTO indexed_rows VALUES ";
        for (auto ordinal = start; ordinal < std::min(start + batch_rows, rows); ++ordinal) {
            if (ordinal != start) {
                insert += ',';
            }
            insert += "(" + std::to_string(ordinal) + "," + std::to_string(3 * ordinal) + ")";
        }
        take(seed.execute(insert));
    }
    success(seed.commit());
    const auto result = take(file.query("SELECT id, points FROM (SELECT id, points FROM indexed_rows) q "
                                        "ORDER BY id DESC OFFSET 1 ROW FETCH NEXT 3 ROWS ONLY"));
    require(result.rows.size() == 3, "the staged indexed source keeps its final window");
    for (std::size_t index = 0; index < result.rows.size(); ++index) {
        const auto ordinal = static_cast<std::int64_t>(rows - index - 2);
        require(result.rows[index].values == std::vector<Value>{ordinal, 3 * ordinal},
                "staged row payloads follow the original encounter coordinates");
    }
}

/// Check a single private view across named, derived, correlated and paged SELECT results.
void paged_transaction_overlay_queries(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "transaction-overlay-query.gsdb";
    const auto database = take(Database::open(path, {.max_workers = 1}));
    take(database.execute("CREATE TABLE overlay_anchor (id BIGINT NOT NULL) STORAGE ROW"));
    take(database.execute(
        "CREATE TABLE overlay_value (id BIGINT NOT NULL, payload BIGINT NOT NULL) STORAGE ROW"));
    take(database.execute(
        "CREATE TABLE overlay_keyed (id BIGINT PRIMARY KEY, payload BIGINT NOT NULL) STORAGE ROW"));
    take(database.execute("INSERT INTO overlay_anchor VALUES (1), (2)"));
    take(database.execute("INSERT INTO overlay_value VALUES (1,10), (2,20)"));
    take(database.execute("INSERT INTO overlay_keyed VALUES (1,100), (2,200)"));
    constexpr auto range =
        "SELECT k.id,k.payload FROM (SELECT id,payload FROM overlay_keyed WHERE id >= 1 AND id < 3) k "
        "ORDER BY k.id";
    const auto committed_range = take(database.query(range));
    require(committed_range.rows.size() == 2, "committed range evidence is available before private edits");

    auto earlier = take(database.begin_transaction());
    auto writer = take(database.begin_transaction());
    take(writer.execute("INSERT INTO overlay_value VALUES (1,30), (3,7)"));
    take(writer.execute("UPDATE overlay_value SET payload = payload + 1 WHERE id = 1 AND payload = 30"));
    take(writer.execute("DELETE FROM overlay_value WHERE id = 2"));
    take(writer.execute("UPDATE overlay_keyed SET payload = 999 WHERE id = 1"));
    take(writer.execute("DELETE FROM overlay_keyed WHERE id = 2"));
    take(writer.execute("INSERT INTO overlay_keyed VALUES (2,888)"));
    const auto duplicate = writer.execute("UPDATE overlay_keyed SET id = 2 WHERE id = 1");
    require(!duplicate && duplicate.error().code == ErrorCode::constraint,
            "a rejected private key rewrite preserves earlier admitted writes");
    const auto private_range = take(writer.query(range));
    const std::array expected_range{Row{{std::int64_t{1}, std::int64_t{999}}},
                                    Row{{std::int64_t{2}, std::int64_t{888}}}};
    require(std::ranges::equal(private_range.rows, expected_range, {}, &Row::values, &Row::values) &&
                take(writer.query("SELECT payload FROM overlay_keyed WHERE id = 2")).rows.front().values ==
                    std::vector<Value>{std::int64_t{888}},
            "private range and exact key results use the transaction owner");

    take(writer.execute("CREATE TABLE overlay_private (id BIGINT NOT NULL) STORAGE ROW"));
    require(take(writer.query("SELECT id FROM overlay_private")).rows.empty(),
            "a private CREATE supplies its schema before the first append");
    take(writer.execute("INSERT INTO overlay_private VALUES (1), (3), (4)"));
    const auto joined = take(writer.query("SELECT a.id,v.payload FROM overlay_anchor a "
                                          "JOIN overlay_value v ON a.id=v.id ORDER BY a.id,v.payload"));
    const std::array expected_join{Row{{std::int64_t{1}, std::int64_t{10}}},
                                   Row{{std::int64_t{1}, std::int64_t{31}}}};
    require(std::ranges::equal(joined.rows, expected_join, {}, &Row::values, &Row::values),
            "a JOIN combines the pinned committed source with the writer's private replacement");
    const auto summaries =
        take(writer.query("SELECT COUNT(*), (SELECT MAX(payload) FROM overlay_value), "
                          "EXISTS (SELECT id FROM overlay_private WHERE id = 4) FROM overlay_value"));
    require(summaries.rows.front().values == std::vector<Value>{std::int64_t{3}, std::int64_t{31}, true},
            "scalar and existence subqueries read the same private sources as the outer aggregate");
    require(take(earlier.query("SELECT COUNT(*) FROM overlay_value")).rows.front().values ==
                    std::vector<Value>{std::int64_t{2}} &&
                !database.query("SELECT id FROM overlay_private FETCH FIRST 0 ROWS ONLY"),
            "other readers retain the committed namespace and rows");

    constexpr auto sql = "SELECT p.id, picked.n, p.id IN (SELECT v.id FROM overlay_value v) AS included "
                         "FROM (SELECT id FROM overlay_private) p LEFT JOIN LATERAL "
                         "(SELECT MAX(v.payload) AS n FROM overlay_value v WHERE v.id = p.id) picked ON TRUE "
                         "ORDER BY p.id";
    const auto direct = take(writer.query(sql));
    const std::array expected{Row{{std::int64_t{1}, std::int64_t{31}, true}},
                              Row{{std::int64_t{3}, std::int64_t{7}, true}},
                              Row{{std::int64_t{4}, Value{}, false}}};
    require(std::ranges::equal(direct.rows, expected, {}, &Row::values, &Row::values),
            "derived, LATERAL and membership operators see the same transaction replacement");
    auto pages = take(writer.query_pages(sql));
    require(std::ranges::equal(pages.columns(), direct.columns), "private page output retains bound names");
    writer.rollback();
    const auto batch = take(pages.next());
    require(batch && std::ranges::equal(*batch, expected, {}, &Row::values, &Row::values) &&
                !take(pages.next()),
            "private page output retains its admitted typed rows after rollback");
    require(std::ranges::equal(take(earlier.query(range)).rows, committed_range.rows, {}, &Row::values,
                               &Row::values),
            "the pinned earlier owner retains its committed range");
}

/// Compare native and paged sort and search traces, including nontrivial Row records.
void paged_ordinal_comparison_trace() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr std::array<std::size_t, 6> distant{0, 527, 1'054, 1'842, 2'594, 4'199};
    for (const auto windows : std::array<std::size_t, 3>{1, 2, 3}) {
        auto cells = take(PagedSqlCells::open(4'200, windows));
        for (const auto position : distant) {
            success(cells.write(position, -static_cast<std::int64_t>(position) - 1));
        }
        for (const auto position : distant) {
            require(take(cells.read(position)) == -static_cast<std::int64_t>(position) - 1,
                    "private SQL cells evict and reload within the admitted window count");
        }
    }
    if (!platform::has_qualified_comparison_work()) {
        return;
    }
    using Pair = std::pair<std::size_t, std::size_t>;
    bool different_heap_traces = false;
    for (const auto extent : std::array<std::size_t, 9>{0, 1, 7, 23, 24, 128, 129, 2048, 4114}) {
        for (const auto pattern : {0, 1, 2, 3}) {
            const auto key = [&](std::size_t ordinal) {
                if (pattern == 0) {
                    return ordinal;
                }
                if (pattern == 1) {
                    return extent - ordinal;
                }
                if (pattern == 3) {
                    return std::min(ordinal, extent - ordinal);
                }
                return (ordinal * 537 + ordinal / 7) % 31;
            };
            auto coordinates = take(PagedSqlCells::open(extent, 2));
            const auto store = [&](std::size_t slot, std::size_t ordinal) {
                success(coordinates.write(slot, static_cast<std::int64_t>(ordinal)));
            };
            const auto load = [&](std::size_t slot) {
                return static_cast<std::size_t>(take(coordinates.read(slot)));
            };
            std::vector<std::size_t> native;
            std::vector<Row> boxed;
            for (std::size_t ordinal = 0; ordinal < extent; ++ordinal) {
                native.push_back(ordinal);
                boxed.push_back(Row{{static_cast<std::int64_t>(ordinal)}});
            }
            std::vector<Pair> native_trace;
            std::vector<Pair> row_trace;
            std::ranges::sort(native, [&](std::size_t left, std::size_t right) {
                native_trace.emplace_back(left, right);
                return key(left) < key(right);
            });
            const auto read_boxed = [](const Row& row) {
                return static_cast<std::size_t>(std::get<std::int64_t>(row.values.front()));
            };
            std::ranges::sort(boxed, [&](const Row& left, const Row& right) {
                const Pair pair{read_boxed(left), read_boxed(right)};
                row_trace.push_back(pair);
                return key(pair.first) < key(pair.second);
            });
            different_heap_traces |= pattern == 3 && native_trace != row_trace;
            const auto verify_sort = [&](auto& range, const auto& trace, const auto& expected,
                                         const auto& read, const auto& write) {
                static_assert(std::ranges::random_access_range<std::remove_reference_t<decltype(range)>>);
                for (std::size_t ordinal = 0; ordinal < extent; ++ordinal) {
                    write(ordinal, ordinal);
                }
                std::size_t visited = 0;
                std::ranges::sort(range, [&](std::size_t left, std::size_t right) {
                    require(visited < trace.size() && trace[visited] == Pair{left, right},
                            "qualified ordinal sort retains its carrier's original ordered comparison pairs");
                    ++visited;
                    return key(left) < key(right);
                });
                require(visited == trace.size(), "paged sort finishes with its carrier's comparison count");
                for (std::size_t ordinal = 0; ordinal < extent; ++ordinal) {
                    require(read(ordinal) == expected(ordinal),
                            "qualified ties preserve the corresponding ordinary sort permutation");
                }
            };
            auto paged_rows = paged_row_ordinal_range(extent, load, store);
            const auto expected_row = [&](std::size_t ordinal) { return read_boxed(boxed[ordinal]); };
            verify_sort(paged_rows, row_trace, expected_row, load, store);
            auto paged = PagedOrdinalRange{extent, load, store};
            verify_sort(
                paged, native_trace, [&](std::size_t ordinal) { return native[ordinal]; }, load, store);
            std::vector<std::uint32_t> resident(extent);
            const auto resident_load = [&](std::size_t slot) {
                return static_cast<std::size_t>(resident[slot]);
            };
            const auto resident_store = [&](std::size_t slot, std::size_t ordinal) {
                resident[slot] = static_cast<std::uint32_t>(ordinal);
            };
            auto resident_rows = paged_row_ordinal_range(extent, resident_load, resident_store);
            verify_sort(resident_rows, row_trace, expected_row, resident_load, resident_store);
            ResidentOperatorBudget budget(extent * sizeof(std::size_t));
            if (extent != 0) {
                auto native_owner = ResidentOperatorArray<std::size_t>::try_open(budget, extent);
                require(native_owner.has_value() && budget.available() == 0,
                        "right permutation retains its exact shared resident allocation");
                const auto entries = native_owner->cells();
                const auto read = [&](std::size_t position) { return entries[position]; };
                const auto write = [&](std::size_t position, std::size_t ordinal) {
                    entries[position] = ordinal;
                };
                auto resident_index = PagedOrdinalRange{extent, read, write};
                verify_sort(
                    resident_index, native_trace, [&](std::size_t ordinal) { return native[ordinal]; }, read,
                    write);
                native_owner.reset();
                require(budget.available() == budget.capacity(),
                        "retire the complete resident permutation lease");
            }
            for (const auto probe : std::array<std::size_t, 4>{0, 17, 30, extent}) {
                std::vector<Pair> trace;
                const auto hit = std::lower_bound(native.cbegin(), native.cend(), probe,
                                                  [&](std::size_t other, std::size_t sought) {
                                                      trace.emplace_back(other, sought);
                                                      return key(other) < sought;
                                                  });
                std::size_t visited = 0;
                const auto found = std::lower_bound(
                    paged.begin(), paged.end(), probe, [&](std::size_t other, std::size_t sought) {
                        require(visited < trace.size() && trace[visited] == Pair{other, sought},
                                "paged search preserves midpoint order");
                        ++visited;
                        return key(other) < sought;
                    });
                require(visited == trace.size() && found - paged.begin() == hit - native.cbegin(),
                        "paged search returns the native boundary and comparison count");
            }
        }
    }
    require(different_heap_traces, "the pathological input exercises the distinct native heap schedules");
}

/// Verify that checked record moves preserve native comparison pairs and the complete permutation.
void paged_record_comparison_trace() {
    using namespace glifistore;
    using namespace glifistore::detail;
    const auto single = [] { return Row{{std::int64_t{-16}}}; };
    const auto single_payload = single().values.capacity() * sizeof(Value);
    const auto first_lease = sizeof(Row) + single_payload;
    const auto complete_growth = first_lease + 2 * sizeof(Row) + single_payload;
    {
        ResidentOperatorBudget budget(2 * first_lease);
        ResidentOperatorRows first(&budget);
        ResidentOperatorRows second(&budget);
        auto a = single();
        auto b = single();
        auto declined = single();
        require(first.try_append(a) && second.try_append(b) && budget.available() == 0,
                "two competing row owners reserve exactly the shared admitted capacity");
        require(!first.try_append(declined) && declined.values == single().values && first.size() == 1,
                "exhausted resident authority preserves the preceding owner and an incoming row");
        auto moved = std::move(first);
        require(moved.size() == 1 && budget.available() == 0,
                "moving a resident owner transfers exactly its existing lease");
        second.clear();
        require(budget.available() == first_lease && second.try_append(declined) && budget.available() == 0,
                "retiring a complete owner makes the exact admission reusable");
        moved.clear();
        second.clear();
        require(budget.available() == budget.capacity(), "all retired row leases restore the initial credit");
    }
    for (const bool admitted : {false, true}) {
        ResidentOperatorBudget budget(complete_growth - static_cast<std::size_t>(!admitted));
        ResidentOperatorRows rows(&budget);
        auto a = single();
        auto b = single();
        require(rows.try_append(a), "admit the initial exact resident descriptor");
        require(rows.try_append(b) == admitted,
                "descriptor growth charges both old and replacement arrays until retirement");
        if (admitted) {
            require(rows.size() == 2 && budget.available() == sizeof(Row) &&
                        rows[1].values == single().values,
                    "successful growth retires only the preceding descriptor array");
        } else {
            require(rows.size() == 1 && b.values == single().values &&
                        budget.available() == complete_growth - 1 - first_lease,
                    "failed growth changes neither admitted nor unadmitted ownership");
        }
    }
    {
        ResidentOperatorBudget budget;
        ResidentOperatorRows rows(&budget);
        auto row = single();
        const auto admitted = [&] {
            const glifistore::test::AllocationFailure exhausted;
            return rows.try_append(row);
        }();
        require(!admitted && budget.available() == ResidentOperatorBudget::kStatementBytes &&
                    row.values == single().values && rows.size() == 0,
                "descriptor allocation failure releases private credit before ordinary spill");
    }
    {
        constexpr std::size_t entries = 16;
        constexpr std::size_t cell_bytes = sizeof(std::int64_t);
        ResidentOperatorBudget budget(first_lease + entries * cell_bytes);
        ResidentOperatorRows rows(&budget);
        auto row = single();
        require(rows.try_append(row), "resident key arrays compete with retained row credit");
        require(!ResidentOperatorArray<std::int64_t>::try_open(budget, entries + 1) &&
                    !ResidentOperatorArray<std::int64_t>::try_open(budget, 0) &&
                    !ResidentOperatorArray<std::int64_t>::try_open(budget,
                                                                   std::numeric_limits<std::size_t>::max()) &&
                    budget.available() == entries * cell_bytes,
                "array admission declines at one excess cell, zero or overflow without changing ownership");
        const auto exhausted = [&] {
            const glifistore::test::AllocationFailure cut;
            return ResidentOperatorArray<std::int64_t>::try_open(budget, entries);
        }();
        require(!exhausted && budget.available() == entries * cell_bytes,
                "optional array acquisition returns its reservation on allocation refusal");
        auto keys = ResidentOperatorArray<std::int64_t>::try_open(budget, entries);
        require(keys && budget.available() == 0 && !ResidentOperatorArray<std::size_t>::try_open(budget, 1),
                "complete right key allocation competes with the next optional permutation");
        keys->cells().front() = std::numeric_limits<std::int64_t>::min();
        keys->cells().back() = std::numeric_limits<std::int64_t>::max();
        require(keys->cells().front() == std::numeric_limits<std::int64_t>::min() &&
                    keys->cells().back() == std::numeric_limits<std::int64_t>::max(),
                "qualified array keeps complete signed key coordinates");
        keys.reset();
        rows.clear();
        require(budget.available() == budget.capacity(),
                "row and array retirement restore the full shared credit");
        ResidentOperatorBudget zero(0);
        require(!ResidentOperatorArray<std::size_t>::try_open(zero, 1),
                "the zero-credit route preserves ordinary paged ownership");
    }
    {
        using RowCells = std::array<std::int64_t, 3>;
        constexpr RowCells first{std::numeric_limits<std::int64_t>::min(), 0, 7};
        constexpr RowCells second{8, -9, std::numeric_limits<std::int64_t>::max()};
        constexpr auto bytes = sizeof(first);
        for (const bool complete : {false, true}) {
            ResidentOperatorBudget budget(3 * bytes - static_cast<std::size_t>(!complete));
            ResidentBigintRows rows(first.size(), &budget);
            const auto append = [&](const RowCells& values) {
                return rows.try_append(
                    [&](std::span<std::int64_t> output) { std::ranges::copy(values, output.begin()); });
            };
            require(append(first) && budget.available() == budget.capacity() - bytes,
                    "packed row capacity accounts for its complete signed cell extent");
            require(append(second) == complete && std::ranges::equal(rows.row(0), first),
                    "packed growth keeps the preceding prefix and requires both allocation capacities");
            if (complete) {
                require(rows.size() == 2 && budget.available() == bytes &&
                            std::ranges::equal(rows.row(1), second),
                        "packed growth retains exact rows and releases the preceding array lease");
            } else {
                require(rows.size() == 1 && budget.available() == budget.capacity() - bytes,
                        "refused packed growth preserves size and credit");
            }
            auto moved = std::move(rows);
            require(std::ranges::equal(moved.row(0), first), "packed ownership moves the signed prefix");
            moved.clear();
            require(budget.available() == budget.capacity(), "packed retirement restores the same credit");
        }
        ResidentOperatorBudget budget(bytes);
        ResidentBigintRows rows(first.size(), &budget);
        bool filled = false;
        const auto append = [&] {
            return rows.try_append([&](std::span<std::int64_t> output) {
                filled = true;
                std::ranges::copy(first, output.begin());
            });
        };
        const auto refused = [&] {
            const glifistore::test::AllocationFailure cut;
            return append();
        }();
        require(!refused && !filled && rows.size() == 0 && budget.available() == bytes,
                "packed allocation refusal never invokes the row producer or retains credit");
        ResidentOperatorBudget zero(0);
        ResidentBigintRows none(first.size(), &zero);
        require(!none.try_append([&](std::span<std::int64_t>) { filled = true; }) && !filled,
                "zero packed credit declines before the first row producer invocation");
    }
    {
        ResidentOperatorPool pool;
        constexpr std::size_t participants = 6;
        std::latch claimed(static_cast<std::ptrdiff_t>(participants));
        std::latch retire(1);
        std::array<std::size_t, participants> amounts{};
        std::array<bool, participants> retained{};
        std::array<std::future<void>, participants> jobs;
        try {
            for (std::size_t index = 0; index < participants; ++index) {
                jobs[index] = std::async(std::launch::async, [&, index] {
                    try {
                        const auto claim = pool.claim();
                        ResidentOperatorBudget budget(claim.bytes());
                        ResidentOperatorRows rows(&budget);
                        amounts[index] = claim.bytes();
                        auto row = single();
                        retained[index] = rows.try_append(row);
                        claimed.count_down();
                        retire.wait();
                    } catch (...) {
                        claimed.count_down();
                        throw;
                    }
                });
            }
        } catch (...) {
            // Release every started claim before joining its owning thread on test setup failure.
            retire.count_down();
            throw;
        }
        claimed.wait();
        const auto exhausted = pool.available() == 0;
        retire.count_down();
        for (auto& job : jobs) {
            job.get();
        }
        constexpr auto full = ResidentOperatorBudget::kStatementBytes;
        require(exhausted && std::ranges::count(amounts, full) == 4 && std::ranges::count(amounts, 0) == 2 &&
                    std::ranges::count(retained, true) == 4,
                "six simultaneous claims bound active residency and permit zero-capacity paging admission");
        require(pool.available() == pool.capacity(), "all concurrent statement claims release their credit");
        const auto next = pool.claim();
        require(next.bytes() == full && pool.available() == pool.capacity() - full,
                "retired statement credit is immediately reusable");
    }
    using Record = std::array<std::int64_t, 3>;
    using Pair = std::pair<std::int64_t, std::int64_t>;
    constexpr Record extrema{std::numeric_limits<std::int64_t>::min(),
                             std::numeric_limits<std::int64_t>::max(), 0};
    auto partial = take(PagedSqlCells::open(5));
    success(partial.write_record(0, extrema));
    require(take(partial.read_record<3>(0)) == extrema, "a complete record retains its signed cells");
    const auto short_read = partial.read_record<3>(1);
    const auto short_write = partial.write_record(1, extrema);
    require(!short_read && !short_write && short_read.error().code == ErrorCode::corruption &&
                short_write.error().code == ErrorCode::corruption,
            "a partial final record cannot be read or changed");
    // Runtime record widths may split between checked pages and cross their eviction horizon.
    constexpr auto page = PagedSqlCells::kEntriesPerPage;
    constexpr auto span_extent = 3 * page + 13;
    std::vector<std::int64_t> expected_cells(span_extent);
    for (std::size_t cell = 0; cell < expected_cells.size(); ++cell) {
        expected_cells[cell] = extrema[cell % extrema.size()];
    }
    for (const auto windows : std::array<std::size_t, 2>{1, 2}) {
        auto source = take(PagedSqlCells::open_dense(span_extent, windows));
        success(source.write_range(0, expected_cells));
        std::array<std::int64_t, 7> crossing{};
        success(source.read_range(page - 3, crossing));
        require(std::ranges::equal(crossing, std::span{expected_cells}.subspan(page - 3, crossing.size())),
                "runtime typed records retain their signed cells across page boundaries");
        std::vector<std::int64_t> observed(span_extent);
        success(source.read_range(0, observed));
        require(observed == expected_cells, "runtime typed spans replay their complete evicted pages");
        require(!source.write_range(span_extent - 1, extrema) &&
                    !source.read_range(span_extent - 1, crossing) &&
                    take(source.read(span_extent - 1)) == expected_cells.back(),
                "an out-of-extent span rejects before changing an admitted cell");
        success(source.write_range(span_extent, {}));
        success(source.read_range(span_extent, {}));
    }
    require(!PagedSqlCells::open(PagedSqlCells::kMaxDenseEntries) &&
                !PagedSqlCells::open_dense(PagedSqlCells::kMaxDenseEntries + 1),
            "scalar and dense scratch authorities have separate checked capacities");
    auto wide = take(PagedSqlCells::open_dense(PagedSqlCells::kMaxDenseEntries, 1));
    const auto suffix = PagedSqlCells::kMaxDenseEntries - extrema.size();
    success(wide.write_range(suffix, extrema));
    // Force the last sparse page out of its one window before revisiting it.
    success(wide.write(0, 7));
    Record wide_tail{};
    success(wide.read_range(suffix, wide_tail));
    require(wide_tail == extrema, "large typed scratch extents resolve the exact admitted final page");
    if (!platform::has_qualified_comparison_work()) {
        return;
    }

    enum class Pattern { shuffled, equal, organ_pipe };
    const auto less = [](const Record& left, const Record& right) {
        return left[0] == right[0] ? left[1] < right[1] : left[0] < right[0];
    };
    constexpr std::array<std::size_t, 7> extents{0, 7, 23, 24, 170, 171, 4'114};
    for (const auto extent : extents) {
        for (const auto pattern : {Pattern::shuffled, Pattern::equal, Pattern::organ_pipe}) {
            auto cells = take(PagedSqlCells::open(extent * extrema.size(), 2));
            const auto load = [&](std::size_t slot) { return take(cells.read_record<3>(slot)); };
            const auto store = [&](std::size_t slot, const Record& value) {
                success(cells.write_record(slot, value));
            };
            std::vector<Record> native;
            native.reserve(extent);
            for (std::size_t ordinal = 0; ordinal < extent; ++ordinal) {
                const auto source = static_cast<std::int64_t>(ordinal);
                Record record{static_cast<std::int64_t>((ordinal * 537 + ordinal / 7) % 31) - 15,
                              static_cast<std::int64_t>((ordinal * 29) % 17) - 8, source};
                if (pattern == Pattern::equal) {
                    record = {extrema[0], extrema[1], source};
                } else if (pattern == Pattern::organ_pipe) {
                    record = {static_cast<std::int64_t>(std::min(ordinal, extent - ordinal)), 0, source};
                }
                native.push_back(record);
                store(ordinal, record);
            }
            auto paged = paged_record_range(extent, load, store);
            static_assert(std::same_as<std::ranges::range_value_t<decltype(paged)>, Record>);
            if (extent == 171 && pattern == Pattern::equal) {
                struct WorkExhausted {};

                const auto failure = [&](auto& range) -> std::optional<std::pair<Pair, int>> {
                    int remaining = 91;
                    std::optional<std::pair<Pair, int>> rejected;
                    try {
                        std::ranges::sort(range, [&](const Record& left, const Record& right) {
                            const auto charge = [&](int key) {
                                if (remaining == 0) {
                                    rejected.emplace(Pair{left[2], right[2]}, key);
                                    throw WorkExhausted{};
                                }
                                --remaining;
                            };
                            charge(1);
                            if (left[0] == right[0]) {
                                charge(2);
                            }
                            return less(left, right);
                        });
                    } catch (const WorkExhausted&) {
                        return rejected;
                    }
                    return std::nullopt;
                };
                auto resident = native;
                const auto native_failure = failure(resident);
                const auto paged_failure = failure(paged);
                require(native_failure && native_failure->second == 2 && native_failure == paged_failure,
                        "both record carriers reject on the same pair and second-key charge");
                for (std::size_t ordinal = 0; ordinal < extent; ++ordinal) {
                    store(ordinal, native[ordinal]);
                }
            }
            std::vector<Pair> trace;
            std::ranges::sort(native, [&](const Record& left, const Record& right) {
                trace.emplace_back(left[2], right[2]);
                return less(left, right);
            });
            std::size_t visited = 0;
            std::ranges::sort(paged, [&](const Record& left, const Record& right) {
                require(visited < trace.size() && trace[visited] == Pair{left[2], right[2]},
                        "qualified record sort compares the same candidate pair at each step");
                ++visited;
                return less(left, right);
            });
            require(visited == trace.size(), "paged records preserve the exact comparison count");
            for (std::size_t ordinal = 0; ordinal < extent; ++ordinal) {
                require(load(ordinal) == native[ordinal], "checked moves preserve the native record order");
            }
        }
    }
}

/// Seed large operator fixtures within the SQL token and expression bounds.
template <typename AppendRow>
    requires std::invocable<const AppendRow&, std::string&, std::int64_t>
void seed_paged_operator_rows(const glifistore::Database& database, std::string_view prefix,
                              std::int64_t count, const AppendRow& append, std::int64_t batch_rows = 2'000) {
    require(batch_rows > 0 && batch_rows <= 2'000, "bounded operator fixture batch");
    auto transaction = take(database.begin_transaction());
    for (std::int64_t first = 0; first < count; first += batch_rows) {
        std::string insert(prefix);
        for (auto row = first; row < std::min(first + batch_rows, count); ++row) {
            if (row != first) {
                insert += ',';
            }
            append(insert, row);
        }
        take(transaction.execute(insert));
    }
    success(transaction.commit());
}

/// Fault exact RowId coordinates on both sides of sealed sparse run pages.
void paged_sparse_row_id_coordinates(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "paged-sparse-row-ids.gsdb";
    constexpr auto count = std::int64_t{10'000};
    const auto file = take(Database::open(path, {.max_workers = 1}));
    take(file.execute("CREATE TABLE fragmented_rows (id BIGINT PRIMARY KEY, keep BOOLEAN NOT NULL, "
                      "payload BIGINT NOT NULL) STORAGE ROW"));
    seed_paged_operator_rows(file, "INSERT INTO fragmented_rows VALUES ", count,
                             [&](std::string& insert, std::int64_t ordinal) {
                                 const auto key = count - ordinal;
                                 insert += '(' + std::to_string(key);
                                 insert += ordinal % 2 == 0 ? ",FALSE," : ",TRUE,";
                                 insert += std::to_string(10 * key) + ')';
                             });
    take(file.execute("DELETE FROM fragmented_rows WHERE NOT keep"));
    constexpr auto sql = "SELECT d.payload FROM (SELECT payload FROM fragmented_rows WHERE id = ?) d";
    for (const auto key : std::array<std::int64_t, 4>{9999, 717, 1, 2}) {
        const std::array<Value, 1> parameters{key};
        const auto result = take(file.query(sql, parameters));
        if (key == 2) {
            require(result.rows.empty(), "sparse RowId point lookup excludes the historical gap");
        } else {
            require(result.rows.size() == 1 && result.rows.front().values == std::vector<Value>{10 * key},
                    "paged RowId runs recover the exact live encounter ordinal");
        }
    }
}

/// A durable preserving stage marks disjoint bitmap pages and emits every unmatched row once.
void paged_preserved_right_membership(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "paged-preserved-right.gsdb";
    const auto file = take(Database::open(path, {.max_workers = 1}));
    take(file.execute("CREATE TABLE right_side (id BIGINT NOT NULL) STORAGE ROW"));
    take(file.execute("CREATE TABLE left_side (id BIGINT NOT NULL) STORAGE ROW"));
    take(file.execute("INSERT INTO left_side VALUES (1),(1),(32769),(65990)"));
    constexpr auto count = std::int64_t{66'050};
    seed_paged_operator_rows(
        file, "INSERT INTO right_side VALUES ", count,
        [](std::string& insert, std::int64_t row) { insert += '(' + std::to_string(row) + ')'; });
    const auto result = take(file.query("SELECT COUNT(*),COUNT(p.id),MAX(r.id) FROM left_side p "
                                        "RIGHT JOIN right_side r ON p.id=r.id"));
    require(result.rows.size() == 1 &&
                result.rows.front().values == std::vector<Value>{count + 1, std::int64_t{4}, count - 1},
            "paged right accounting distinguishes duplicate pairs from unmatched rows");
}

/// Check repeated signed group keys, topology invalidation and membership replay on a paged JOIN.
void paged_grouped_join_members(const Scratch& scratch) {
    using namespace glifistore;
    constexpr auto options = DatabaseOptions{.max_workers = 1};
    constexpr auto samples = std::int64_t{530};
    constexpr auto copies_per_key = std::int64_t{32};
    constexpr auto missing_interval = std::int64_t{41};
    // Duplicate right keys cross the paged membership threshold with a small durable fixture.
    constexpr auto missing = (samples + missing_interval - 1) / missing_interval;
    static_assert((samples - missing) * copies_per_key >
                  static_cast<std::int64_t>(detail::PagedSqlCells::kResidentEntries));
    const auto memory = take(Database::open(":memory:", options));
    const auto file = take(Database::open(scratch.path() / "paged-grouped-join.gsdb", options));
    for (const auto* database : {&memory, &file}) {
        take(database->execute("CREATE TABLE group_sample (id BIGINT NOT NULL, bucket BIGINT NOT NULL, "
                               "amount BIGINT) STORAGE ROW"));
        take(database->execute("CREATE TABLE group_dimension (id BIGINT NOT NULL) STORAGE ROW"));
        seed_paged_operator_rows(*database, "INSERT INTO group_sample VALUES ", samples,
                                 [](std::string& insert, std::int64_t row) {
                                     const auto key = row % missing_interval == 0 ? 9 : (row * 5) % 17 - 8;
                                     insert += '(' + std::to_string(row) + ',' + std::to_string(key) + ',';
                                     insert += row % 11 == 0 ? "NULL" : std::to_string(row % 29 - 14);
                                     insert += ')';
                                 });
        seed_paged_operator_rows(*database, "INSERT INTO group_dimension VALUES ", 17 * copies_per_key,
                                 [](std::string& insert, std::int64_t row) {
                                     insert += '(' + std::to_string(row % 17 - 8) + ')';
                                 });
    }

    constexpr std::string_view inner = " FROM group_sample s JOIN group_dimension d ON s.bucket=d.id";
    constexpr std::string_view outer = " FROM group_sample s LEFT JOIN group_dimension d ON s.bucket=d.id";
    constexpr std::string_view grouping = " GROUP BY d.id ORDER BY d.id";
    const auto compare = [&](std::string_view from, std::string_view where, std::string_view projection,
                             std::size_t groups) {
        const auto sql = "SELECT " + std::string(projection) + std::string(from) + std::string(where) +
                         std::string(grouping);
        const auto expected = take(memory.query(sql));
        const auto actual = take(file.query(sql));
        require(actual.columns == expected.columns && actual.rows.size() == groups &&
                    std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
                "paged JOIN preserves signed group order, first representatives and aggregate membership");
    };
    constexpr auto projection = "d.id, COUNT(*), SUM(s.amount), COUNT(s.amount), MIN(s.id)";
    // Removing key 7 retains sixteen groups and colliding signed keys -8 and 8.
    compare(inner, " WHERE d.id <> 7",
            "d.id, COUNT(*), SUM(s.amount), COUNT(s.amount), MIN(s.id), ROW_NUMBER() OVER (ORDER BY d.id)",
            16);
    compare(inner, "", "d.id, COUNT(*)", 17);
    compare(outer, " WHERE d.id < 3 OR d.id IS NULL", projection, 12);

    const auto verify_rejection = [&](std::string_view where, std::string_view message) {
        const auto sql = "SELECT d.id, SUM(9223372036854775807 + s.id)" + std::string(inner) +
                         std::string(where) + std::string(grouping);
        const auto expected = memory.query(sql);
        const auto actual = file.query(sql);
        require(!expected && !actual && expected.error().code == actual.error().code &&
                    expected.error().message == message && actual.error().message == message,
                "group membership replay keeps the first aggregate or late predicate failure");
    };
    verify_rejection(" WHERE d.id <> 7", "BIGINT overflow");
    verify_rejection(" WHERE d.id <> 7 AND 1 / (s.id - " + std::to_string(samples - 1) + ") > -2",
                     "invalid BIGINT division");
}

/// Cross the private typed-cell page windows and check exact grouped or ordered page replay.
void paged_operator_cells(const Scratch& scratch, std::string_view sql) {
    using namespace glifistore;
    const auto path = scratch.path() / "paged-operator-cells.gsdb";
    constexpr auto options = DatabaseOptions{.max_workers = 1};
    const auto memory = take(Database::open(":memory:", options));
    const auto file = take(Database::open(path, options));
    for (const auto* database : {&memory, &file}) {
        take(database->execute("CREATE TABLE cell_source (id BIGINT NOT NULL, score BIGINT) STORAGE ROW"));
        take(database->execute("CREATE TABLE cell_probe (id BIGINT NOT NULL, score BIGINT) STORAGE ROW"));
        seed_paged_operator_rows(*database, "INSERT INTO cell_source VALUES ", 18'000,
                                 [](std::string& insert, std::int64_t row) {
                                     insert += '(' + std::to_string(row) + ',';
                                     insert += row % 37 == 0 ? "NULL" : std::to_string((row * 37) % 199 - 99);
                                     insert += ')';
                                 });
        take(database->execute("INSERT INTO cell_probe VALUES (1,-1000),(2,-99),(3,NULL),(4,50)"));
    }
    const auto expected = take(memory.query(sql));
    auto pages = take(file.query_pages(sql));
    require(std::ranges::equal(pages.columns(), expected.columns),
            "private typed cells preserve typed page labels");
    std::size_t visited = 0;
    while (const auto batch = take(pages.next())) {
        for (const auto& row : *batch) {
            require(visited < expected.rows.size() && row.values == expected.rows[visited].values,
                    "private typed cells preserve sorted page replay");
            ++visited;
        }
    }
    require(visited == expected.rows.size(), "private typed cells replay each admitted row");
}

/// Compare compact record paging against the same query on the resident engine.
void paged_compact_order_windows(const Scratch& scratch) {
    using namespace glifistore;
    constexpr auto options = DatabaseOptions{.max_workers = 1};
    const auto memory = take(Database::open(":memory:", options));
    const auto file = take(Database::open(scratch.path() / "paged-compact-order.gsdb", options));
    constexpr auto resident = static_cast<std::int64_t>(detail::PagedSqlCells::kResidentEntries);
    constexpr auto rows = resident + 256;
    for (const auto* database : {&memory, &file}) {
        take(database->execute("CREATE TABLE compact_input (id BIGINT NOT NULL, score BIGINT NOT NULL, "
                               "part BIGINT NOT NULL) STORAGE ROW"));
        seed_paged_operator_rows(*database, "INSERT INTO compact_input VALUES ", rows,
                                 [](std::string& insert, std::int64_t row) {
                                     const auto score = row == 0   ? std::numeric_limits<std::int64_t>::min()
                                                        : row == 1 ? std::numeric_limits<std::int64_t>::max()
                                                                   : (row * 73 + row / 7) % 31 - 15;
                                     insert += '(' + std::to_string(row) + ',' + std::to_string(score) + ',' +
                                               std::to_string(row % 7) + ')';
                                 });
    }
    // The column aliases keep the named relation in the general durable SELECT route.
    constexpr auto source = "SELECT id, score, part FROM compact_input AS r(id, score, part)";
    const auto syntax = take(sql::parse(source));
    require(std::get<sql::Select>(syntax).from != nullptr, "the fixture binds a durable relational source");
    const auto compare = [&](std::string_view suffix, std::span<const Value> parameters = {}) {
        const auto statement = std::string(source) + std::string(suffix);
        const auto expected = take(memory.query(statement, parameters));
        auto pages = take(file.query_pages(statement, parameters));
        require(std::ranges::equal(pages.columns(), expected.columns),
                "compact candidate paging preserves the result schema");
        std::size_t visited = 0;
        while (const auto batch = take(pages.next())) {
            for (const auto& row : *batch) {
                require(visited < expected.rows.size() && row.values == expected.rows[visited].values,
                        "compact paging preserves signed order and the native order of tied rows");
                ++visited;
            }
        }
        require(visited == expected.rows.size(), "compact paging delivers the complete window");
    };
    compare(" ORDER BY score DESC, part OFFSET 5 ROWS FETCH NEXT 520 ROWS ONLY");
    constexpr auto filtered = " WHERE id >= ? ORDER BY score OFFSET 7 ROWS FETCH NEXT 519 ROWS ONLY";
    const std::array<Value, 1> one_more{rows - resident - 1};
    const std::array<Value, 1> exact_prefix{rows - resident};
    compare(filtered, one_more);
    compare(filtered, exact_prefix);
    const std::array<Value, 2> empty_window{exact_prefix.front(), Value{rows}};
    compare(" WHERE id >= ? ORDER BY score OFFSET ? ROWS FETCH NEXT 1 ROWS ONLY", empty_window);

    const auto statement = std::string(source) + filtered;
    const std::array<Value, 2> extra{one_more.front(), Value{0}};
    const auto expected = memory.query(statement, extra);
    const auto rejected = file.query_pages(statement, extra);
    require(!expected && !rejected && expected.error().code == rejected.error().code &&
                expected.error().message == rejected.error().message,
            "final parameter rejection leaves the staged compact result private");

    constexpr auto scalar = "SELECT id, score, part FROM compact_input";
    require(!std::get<sql::Select>(take(sql::parse(scalar))).from,
            "the fixed-width sort fixture binds the scalar durable route");
    const auto compare_owning = [&](std::string_view statement, const QueryResult& reference) {
        const auto owning = take(file.query(statement));
        require(owning.columns == reference.columns &&
                    std::ranges::equal(owning.rows, reference.rows, {}, &Row::values, &Row::values),
                "bounded signed payload ordering preserves exact owning output");
    };
    const auto compare_pages = [&](std::string_view statement, std::span<const std::string> columns,
                                   std::span<const Row> expected_rows) {
        auto pages = take(file.query_pages(statement));
        require(std::ranges::equal(pages.columns(), columns),
                "bounded signed payload ordering preserves page labels");
        std::size_t visited = 0;
        while (const auto batch = take(pages.next())) {
            for (const auto& row : *batch) {
                require(visited < expected_rows.size() && row.values == expected_rows[visited].values,
                        "bounded signed payload ordering preserves page ties and exact values");
                ++visited;
            }
        }
        require(visited == expected_rows.size(), "bounded signed payload ordering delivers the exact window");
    };
    const auto full = std::string(scalar) + " ORDER BY score DESC NULLS FIRST, part ASC NULLS LAST";
    const auto reference = take(memory.query(full));
    require(reference.rows.size() == static_cast<std::size_t>(rows), "complete ordinary ordering oracle");
    compare_owning(full, reference);
    compare_pages(full, reference.columns, reference.rows);
    compare_pages(full + " OFFSET 5 ROWS FETCH NEXT 520 ROWS ONLY", reference.columns,
                  std::span{reference.rows}.subspan(5, 520));
    const auto direct = std::string(scalar) + " OFFSET 63 ROWS FETCH NEXT 257 ROWS ONLY";
    const auto streaming = take(memory.query(direct));
    compare_owning(direct, streaming);
    compare_pages(direct, streaming.columns, streaming.rows);
    std::string expensive = std::string(scalar) + " ORDER BY part";
    for (std::size_t key = 1; key < 512; ++key) {
        expensive += ",part";
    }
    const auto reference_failure = memory.query(expensive);
    const auto compact_failure = file.query_pages(expensive);
    require(!reference_failure && !compact_failure && reference_failure.error().code == ErrorCode::limit &&
                reference_failure.error().message == "statement exceeds 10 million execution steps" &&
                compact_failure.error().code == reference_failure.error().code &&
                compact_failure.error().message == reference_failure.error().message,
            "compact payload compares with the same work exhaustion boundary");
    compare_pages(expensive + " OFFSET " + std::to_string(rows) + " ROWS", reference.columns, {});
    success(file.consolidate());
    compare_owning(full, reference);
    compare_owning(direct, streaming);
    constexpr auto sparse_rows = std::int64_t{256};
    const auto erase = "DELETE FROM compact_input WHERE id >= " + std::to_string(sparse_rows);
    for (const auto* database : {&memory, &file}) {
        require(take(database->execute(erase)).affected_rows == static_cast<std::size_t>(rows - sparse_rows),
                "deletion retains a sparse live prefix below the original identity high water");
    }
    const auto sparse = take(memory.query(full));
    compare_pages(full, sparse.columns, sparse.rows);
    require(sparse.rows.size() == static_cast<std::size_t>(sparse_rows), "sparse ordinary ordering oracle");
    std::string wide = "SELECT id,score,part";
    for (std::size_t column = 0; column < 30; ++column) {
        wide += ",id AS copy_" + std::to_string(column);
    }
    static_assert(static_cast<std::size_t>(rows) * (33 * sizeof(std::int64_t) + sizeof(std::uint32_t)) >
                  4 * 1024 * 1024);
    wide += " FROM compact_input ORDER BY id DESC FETCH FIRST 5 ROWS ONLY";
    const auto fallback = take(memory.query(wide));
    compare_pages(wide, fallback.columns, fallback.rows);
}

/// Compare dense primary-range ranking, including declined or retired native proofs.
void paged_dense_ranked_ranges(const Scratch& scratch) {
    using namespace glifistore;
    constexpr auto options = DatabaseOptions{.max_workers = 1};
    constexpr auto rows = std::int64_t{512};
    constexpr auto lowest = std::numeric_limits<std::int64_t>::min();
    constexpr auto highest = std::numeric_limits<std::int64_t>::max();
    const auto memory = take(Database::open(":memory:", options));
    const auto seed_all = [&](const Database& database) {
        for (const auto* name : {"rank_source", "rank_low", "rank_high", "rank_small"}) {
            take(database.execute("CREATE TABLE " + std::string(name) +
                                  " (id BIGINT PRIMARY KEY NOT NULL, score BIGINT NOT NULL, "
                                  "bucket BIGINT NOT NULL)" +
                                  (std::string_view{name} == "rank_small" ? " STORAGE ROW" : "")));
        }
        auto transaction = take(database.begin_transaction());
        const auto seed = [&](std::string_view name, std::int64_t first, std::int64_t count) {
            std::string insert = "INSERT INTO " + std::string(name) + " VALUES ";
            for (std::int64_t row = 0; row < count; ++row) {
                if (row != 0) {
                    insert += ',';
                }
                insert += '(' + std::to_string(first + row) + ',' + std::to_string(row * 11 % 23 - 11) + ',' +
                          std::to_string(row % 3) + ')';
            }
            take(transaction.execute(insert));
        };
        seed("rank_source", -256, rows);
        seed("rank_low", lowest, rows);
        seed("rank_high", highest - rows + 1, rows);
        seed("rank_small", 0, 64);
        success(transaction.commit());
    };
    seed_all(memory);
    const auto same_error = [](const Error& actual, const Error& expected) {
        return actual.code == expected.code && actual.message == expected.message &&
               actual.offset == expected.offset;
    };

    struct RankedCase {
        std::string_view table;
        std::string_view predicate;
        Value parameter;
        std::string_view slice{};
    };

    const std::array cases{
        RankedCase{"rank_source", "id <= ?", std::int64_t{-129}},
        RankedCase{"rank_source", "? > id", std::int64_t{-128}, " OFFSET 5 ROWS FETCH NEXT 17 ROWS ONLY"},
        RankedCase{"rank_source", "id >= ?", std::int64_t{128}},
        RankedCase{"rank_source", "? < id", std::int64_t{127}},
        RankedCase{"rank_source", "id = ?", std::int64_t{5}},
        RankedCase{"rank_source", "id <= ?", std::int64_t{-128}},
        RankedCase{"rank_source", "id >= ?", std::int64_t{127}},
        RankedCase{"rank_source", "id = ?", highest},
        RankedCase{"rank_source", "id < ?", lowest},
        RankedCase{"rank_source", "id > ?", highest},
        RankedCase{"rank_source", "id <= ?", std::monostate{}},
        RankedCase{"rank_small", "id <= ?", std::int64_t{7}},
        RankedCase{"rank_low", "id <= ?", lowest + 3},
        RankedCase{"rank_high", "id >= ?", highest - 3},
    };

    struct RankedQuery {
        std::string statement;
        std::array<Value, 1> parameters;
        QueryResult expected;
    };

    std::vector<RankedQuery> queries;
    queries.reserve(cases.size());
    for (const auto& test : cases) {
        auto statement = "SELECT id,ROW_NUMBER() OVER(ORDER BY score DESC,id), "
                         "RANK() OVER(PARTITION BY bucket ORDER BY score), "
                         "DENSE_RANK() OVER(PARTITION BY bucket ORDER BY score DESC) FROM " +
                         std::string(test.table) + " WHERE " + std::string(test.predicate) + " ORDER BY id" +
                         std::string(test.slice);
        std::array parameters{test.parameter};
        auto expected = take(memory.query(statement, parameters));
        queries.push_back({std::move(statement), std::move(parameters), std::move(expected)});
    }
    const auto compare = [](const Database& database, const RankedQuery& query, bool owning = false) {
        const auto& expected = query.expected;
        if (owning) {
            const auto actual = take(database.query(query.statement, query.parameters));
            require(actual.columns == expected.columns &&
                        std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
                    "dense range ranking preserves exact owning output");
        }
        auto pages = take(database.query_pages(query.statement, query.parameters));
        require(std::ranges::equal(pages.columns(), expected.columns),
                "dense range ranking preserves paged labels");
        std::size_t visited = 0;
        while (const auto batch = take(pages.next())) {
            for (const auto& row : *batch) {
                require(visited < expected.rows.size() && row.values == expected.rows[visited].values,
                        "dense range ranking preserves complete partitions, peers and encounter order");
                ++visited;
            }
        }
        require(visited == expected.rows.size(), "dense range ranking delivers every admitted row");
    };
    const auto verify = [&](const Database& database) {
        for (std::size_t index = 0; index < queries.size(); ++index) {
            compare(database, queries[index], index == 0);
        }
        constexpr auto rejected_select = "SELECT id,ROW_NUMBER() OVER(ORDER BY score DESC,id), "
                                         "1 / (id + 250) FROM rank_source WHERE id <= ? ORDER BY id";
        const std::array<Value, 1> parameters{std::int64_t{-129}};
        const auto expected = memory.query(rejected_select, parameters);
        const auto rejected = database.query(rejected_select, parameters);
        const auto rejected_pages = database.query_pages(rejected_select, parameters);
        require(!expected && !rejected && !rejected_pages && same_error(expected.error(), rejected.error()) &&
                    same_error(expected.error(), rejected_pages.error()),
                "dense ranked inputs preserve later projection failure");
        constexpr auto ranked_select = "SELECT id,ROW_NUMBER() OVER(ORDER BY score DESC,id) "
                                       "FROM rank_source WHERE id <= ? ORDER BY id";
        const std::array<Value, 2> extra{parameters.front(), std::int64_t{0}};
        const auto expected_extra = memory.query(ranked_select, extra);
        const auto rejected_extra = database.query_pages(ranked_select, extra);
        require(!expected_extra && !rejected_extra &&
                    same_error(expected_extra.error(), rejected_extra.error()),
                "dense ranked inputs preserve final parameter rejection");
    };
    const auto path = scratch.path() / "paged-ranked-ranges.gsdb";
    {
        const auto file = take(Database::open(path, options));
        seed_all(file);
        verify(file);
        success(file.consolidate());
        verify(file);
    }
    const auto reopened = take(Database::open(path, options));
    // The first owning read starts with the reopened owner, and paged replay
    // and a different reflected bound then exercise the checked observation.
    compare(reopened, queries[0], true);
    compare(reopened, queries[1]);
    for (const auto* database : {&memory, &reopened}) {
        take(database->execute("DELETE FROM rank_source WHERE id = -255"));
    }
    auto& sparse = queries.front();
    sparse.expected = take(memory.query(sparse.statement, sparse.parameters));
    compare(reopened, sparse);
}

/// Several simultaneously retained named sources cross the statement's shared resident allowance.
void paged_resident_operator_pressure(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::size_t sources = 14;
    constexpr std::size_t row_bytes = 80 * 1024;
    static_assert(sources * row_bytes > detail::ResidentOperatorBudget::kStatementBytes);
    static_assert(row_bytes < detail::ResidentOperatorRows::kMaxBytes);
    const auto memory = take(Database::open(":memory:", {.max_workers = 1}));
    const auto durable = take(Database::open(scratch.path() / "operator-pressure.gsdb", {.max_workers = 1}));
    for (const auto* database : {&memory, &durable}) {
        auto transaction = take(database->begin_transaction());
        for (std::size_t index = 0; index < sources; ++index) {
            const auto table = "pressure_" + std::to_string(index);
            take(transaction.execute("CREATE TABLE " + table +
                                     " (id BIGINT NOT NULL, payload TEXT NOT NULL) STORAGE ROW"));
            const std::array<Value, 2> row{std::int64_t{7}, std::string(row_bytes, 'x')};
            take(transaction.execute("INSERT INTO " + table + " VALUES (?, ?)", row));
        }
        success(transaction.commit());
    }

    std::string from = " FROM pressure_0 p0";
    for (std::size_t index = 1; index < sources; ++index) {
        const auto suffix = std::to_string(index);
        from += " JOIN pressure_" + suffix + " p" + suffix + " ON p0.id=p" + suffix + ".id";
    }
    const auto query = "SELECT p0.id,p13.payload,p3.payload" + from;
    const auto expected = take(memory.query(query));
    const auto actual = take(durable.query(query));
    require(actual.columns == expected.columns && actual.rows.size() == 1 &&
                std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
            "shared resident pressure spills competing owners with unchanged joined values");
    const auto failing = "SELECT 1 / (p0.id-p13.id)" + from;
    const auto first_error = memory.query(failing);
    const auto spilled_error = durable.query(failing);
    require(!first_error && !spilled_error && first_error.error().code == spilled_error.error().code &&
                first_error.error().message == spilled_error.error().message,
            "resident credit pressure preserves the ordinary first logical failure");
    const auto repeated = take(durable.query("SELECT COUNT(*) FROM pressure_13"));
    require(repeated.rows.size() == 1 && repeated.rows.front().values == std::vector<Value>{std::int64_t{1}},
            "retiring spilled owners leaves subsequent statements readable");
}

/// A propagated direct-column fact uses the same native rows at every resident credit level.
void paged_native_join_rows(const Scratch& scratch) {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr auto joins = " JOIN packed_dim d ON s.bucket=d.id JOIN packed_tier t ON d.factor=t.id";
    const auto narrow = std::string("SELECT s.id,d.factor,t.factor,s.bucket FROM "
                                    "(SELECT id,bucket FROM packed_fact WHERE id>=10 AND id<42) s") +
                        joins + " ORDER BY s.id";
    const auto complete = std::string("SELECT s.id,d.factor,t.factor,s.bucket FROM "
                                      "(SELECT id,bucket FROM packed_fact) s") +
                          joins + " ORDER BY s.id";
    const std::string extended = "SELECT s.id,s.factor,t.factor FROM "
                                 "(SELECT f.id,d.factor FROM packed_fact f LEFT JOIN packed_dim d "
                                 "ON f.bucket=d.id) s LEFT JOIN packed_tier t ON s.factor=t.id ORDER BY s.id";
    const std::string expression = "SELECT s.id,s.bucket FROM (SELECT id,CASE WHEN id=256 THEN NULL ELSE "
                                   "bucket END AS bucket FROM packed_fact) s LEFT JOIN packed_dim d "
                                   "ON s.bucket=d.id ORDER BY s.id";
    const auto broad =
        std::string("SELECT s.id,s.echo,t.factor,s.bucket FROM "
                    "(SELECT bucket AS echo,id,bucket FROM packed_fact WHERE id>=10 AND id<250) s") +
        joins + " ORDER BY s.id";
    const auto broad_empty = std::string("SELECT s.id,s.bucket FROM (SELECT id,bucket FROM packed_fact "
                                         "WHERE id>=250 AND id<10) s") +
                             joins;
    const auto failing =
        std::string(
            "SELECT 1/(s.id-s.id) FROM (SELECT id,bucket FROM packed_fact WHERE id>=0 AND id<257) s") +
        joins;
    constexpr auto empty_group =
        "SELECT s.k,d.factor FROM (SELECT MAX(id) AS k FROM packed_fact WHERE id<0) s "
        "LEFT JOIN packed_dim d ON s.k=d.id";
    const std::array queries{narrow, complete,   extended, expression, std::string(empty_group),
                             broad,  broad_empty};

    const auto seed = [](const Database& database) {
        take(database.execute("CREATE TABLE packed_fact (id BIGINT PRIMARY KEY NOT NULL,"
                              "bucket BIGINT NOT NULL)"));
        take(database.execute("CREATE TABLE packed_dim (id BIGINT PRIMARY KEY NOT NULL,"
                              "factor BIGINT NOT NULL)"));
        take(database.execute("CREATE TABLE packed_tier (id BIGINT PRIMARY KEY NOT NULL,"
                              "factor BIGINT NOT NULL)"));
        seed_paged_operator_rows(
            database, "INSERT INTO packed_fact VALUES ", 257, [](std::string& insert, std::int64_t row) {
                insert += '(' + std::to_string(row) + ',' + std::to_string(row == 256 ? 99 : row % 8) + ')';
            });
        seed_paged_operator_rows(
            database, "INSERT INTO packed_dim VALUES ", 8, [](std::string& insert, std::int64_t row) {
                insert += '(' + std::to_string(row) + ',' + std::to_string(row % 4) + ')';
            });
        seed_paged_operator_rows(
            database, "INSERT INTO packed_tier VALUES ", 4, [](std::string& insert, std::int64_t row) {
                insert += '(' + std::to_string(row) + ',' + std::to_string(row * 7) + ')';
            });
        success(database.consolidate());
    };
    const auto memory = take(Database::open(":memory:", {.max_workers = 1}));
    seed(memory);
    std::vector<QueryResult> expected;
    for (const auto& query : queries) {
        expected.push_back(take(memory.query(query)));
    }
    require(expected.front().rows.size() == 32 && expected[1].rows.size() == 256 &&
                expected[2].rows.size() == 257 && expected[3].rows.size() == 257 &&
                expected[2].rows.back().values ==
                    std::vector<Value>{std::int64_t{256}, std::monostate{}, std::monostate{}} &&
                expected[3].rows.back().values == std::vector<Value>{std::int64_t{256}, std::monostate{}} &&
                expected[4].rows.size() == 1 &&
                expected[4].rows.front().values == std::vector<Value>{std::monostate{}, std::monostate{}} &&
                expected[5].rows.size() == 240 && expected[6].rows.empty(),
            "typed derived columns retain outer extension and scalar/aggregate NULL semantics");
    for (std::size_t row = 0; row < expected.front().rows.size(); ++row) {
        const auto id = static_cast<std::int64_t>(row) + 10;
        require(expected.front().rows[row].values == std::vector<Value>{id, id % 4, (id % 4) * 7, id % 8},
                "the reference three-way derived result preserves the original projected lanes");
    }
    for (std::size_t row = 0; row < expected[5].rows.size(); ++row) {
        const auto id = static_cast<std::int64_t>(row) + 10;
        require(expected[5].rows[row].values == std::vector<Value>{id, id % 8, (id % 4) * 7, id % 8},
                "the broad projected reference keeps repeated and reordered signed lanes");
    }
    const auto first_error = memory.query(failing);
    require(!first_error && first_error.error().message == "invalid BIGINT division",
            "derived JOIN reference reaches its expected first projection failure");
    const auto path = scratch.path() / "packed-native-join.gsdb";
    {
        const auto database = take(Database::open(path, {.max_workers = 1}));
        seed(database);
        auto pages = take(database.query_pages(narrow));
        std::size_t visited = 0;
        while (const auto batch = take(pages.next())) {
            for (const auto& row : *batch) {
                require(visited < expected.front().rows.size() &&
                            row.values == expected.front().rows[visited++].values,
                        "derived native intermediate yields the owning public paged result");
            }
        }
        require(visited == expected.front().rows.size(), "owning paged result retains every packed row");
    }
    const auto file = take(storage::paged::File::open(path));
    const auto epoch = take(file->pin_root_epoch());
    for (const auto bytes : std::array<std::size_t, 3>{0, 96, ResidentOperatorBudget::kStatementBytes}) {
        ResidentOperatorPool pool(bytes);
        PagedJoinRangeCache ranges;
        PagedOrderedRangeCache ordered;
        PagedTableBindingCache bindings;
        const auto execute = [&](const std::string& statement) {
            const auto syntax = take(sql::parse(statement));
            auto result = run_paged_query(*file, epoch, std::get<sql::Select>(syntax), {}, ranges, ordered,
                                          bindings, pool);
            require(pool.available() == pool.capacity(),
                    "native and promoted row owners restore exact credit");
            return result;
        };
        for (std::size_t index = 0; index < queries.size(); ++index) {
            const auto actual = take(execute(queries[index]));
            require(actual.columns == expected[index].columns &&
                        std::ranges::equal(actual.rows, expected[index].rows, {}, &Row::values, &Row::values),
                    "native derived and ordinary nullable stages preserve result cells at all credit levels");
        }
        const auto fault = execute(failing);
        require(!fault && fault.error().code == first_error.error().code &&
                    fault.error().message == first_error.error().message &&
                    fault.error().offset == first_error.error().offset,
                "native and promoted stages return the same first failing projection");
    }
}

/// Complete private children survive multi-stage coordinate demand and ordinary depth fallback.
void paged_pair_pipeline(const Scratch& scratch) {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr std::int64_t rows = 5000;
    constexpr auto options = DatabaseOptions{.max_workers = 1};
    const auto path = scratch.path() / "native-pair-pipeline.gsdb";
    const auto memory = take(Database::open(":memory:", options));
    const auto seed = [&](const Database& database) {
        take(database.execute("CREATE TABLE pipeline_fact (id BIGINT PRIMARY KEY NOT NULL,"
                              "bucket BIGINT NOT NULL)"));
        take(database.execute("CREATE TABLE pipeline_dim (id BIGINT PRIMARY KEY NOT NULL,"
                              "bucket BIGINT NOT NULL,factor BIGINT NOT NULL) STORAGE ROW"));
        take(database.execute("CREATE TABLE pipeline_tier (id BIGINT PRIMARY KEY NOT NULL,"
                              "value BIGINT NOT NULL)"));
        seed_paged_operator_rows(
            database, "INSERT INTO pipeline_fact VALUES ", rows, [](std::string& insert, std::int64_t row) {
                insert += '(' + std::to_string(row) + ',' + std::to_string(row % 8) + ')';
            });
        take(database.execute("INSERT INTO pipeline_dim VALUES "
                              "(0,0,0),(1,1,1),(2,2,2),(3,3,3),(4,4,0),(5,5,1),(6,6,2),(7,7,3),(8,2,3)"));
        // The small binding retains fragmented RowIds and exact encounter ordering.
        take(database.execute("DELETE FROM pipeline_dim WHERE id=4"));
        take(database.execute("INSERT INTO pipeline_tier VALUES (0,-7),(1,0),(2,7),(3,14)"));
        success(database.consolidate());
    };
    seed(memory);
    {
        const auto disk = take(Database::open(path, options));
        seed(disk);
    }

    constexpr auto source = " FROM (SELECT id,bucket FROM pipeline_fact) s";
    constexpr auto left = " JOIN pipeline_dim d ON s.bucket=d.bucket";
    constexpr auto tier = " JOIN pipeline_tier t ON d.factor=t.id";
    const auto projection = std::string("SELECT s.id,d.id,t.value") + source;
    const auto ordinary = projection + left + tier;
    const auto associated =
        projection + " JOIN (pipeline_dim d JOIN pipeline_tier t ON d.factor=t.id) ON s.bucket=d.bucket";
    const auto deep = ordinary + " JOIN pipeline_tier u ON t.id=u.id"
                                 " JOIN pipeline_tier v ON u.id=v.id"
                                 " JOIN pipeline_tier w ON v.id=w.id";
    const auto empty = projection + " JOIN pipeline_dim d ON s.id=d.id+100000" + tier;
    const std::string small_hit = "SELECT d.id,t.value FROM "
                                  "(SELECT id,factor FROM pipeline_dim WHERE id=8) d"
                                  " JOIN pipeline_tier t ON d.factor=t.id";
    const std::string small_miss = "SELECT d.id,t.value FROM "
                                   "(SELECT id,factor FROM pipeline_dim WHERE id=4) d"
                                   " JOIN pipeline_tier t ON d.factor=t.id";
    const auto failure = std::string("SELECT 1/(s.id-s.id)") + source + left + tier;
    const auto broad = std::string("SELECT s.id,d.id,t.value FROM (SELECT id,bucket FROM pipeline_fact "
                                   "WHERE id>=0 AND id<10000) s") +
                       left + tier;
    const std::array queries{ordinary, associated, deep, empty, small_hit, small_miss, broad};
    std::vector<QueryResult> expected;
    for (const auto& query : queries) {
        expected.push_back(take(memory.query(query)));
    }
    std::size_t visited = 0;
    for (std::int64_t row = 0; row < rows; ++row) {
        const auto bucket = row % 8;
        if (bucket == 4) {
            continue;
        }
        require(visited < expected.front().rows.size() &&
                    expected.front().rows[visited++].values ==
                        std::vector<Value>{row, bucket, bucket % 4 * 7 - 7},
                "pair pipeline retains each ordinary match in encounter order");
        if (bucket == 2) {
            require(visited < expected.front().rows.size() &&
                        expected.front().rows[visited++].values ==
                            std::vector<Value>{row, std::int64_t{8}, std::int64_t{14}},
                    "pair pipeline retains a second match of a duplicate key");
        }
    }
    require(visited == expected.front().rows.size() && expected[3].rows.empty() &&
                expected[4].rows.size() == 1 &&
                expected[4].rows.front().values == std::vector<Value>{std::int64_t{8}, std::int64_t{14}} &&
                expected[5].rows.empty() &&
                std::ranges::equal(expected[6].rows, expected.front().rows, {}, &Row::values, &Row::values),
            "pair pipeline oracle consumes every match, including a complete transferred broad operand");
    const auto expected_error = memory.query(failure);
    require(!expected_error && expected_error.error().message == "invalid BIGINT division",
            "ordinary pipeline reaches its first failing projection");
    const auto file = take(storage::paged::File::open(path));
    const auto epoch = take(file->pin_root_epoch());
    for (const auto bytes : std::array<std::size_t, 2>{0, ResidentOperatorBudget::kStatementBytes}) {
        ResidentOperatorPool pool(bytes);
        PagedJoinRangeCache ranges;
        PagedOrderedRangeCache ordered;
        PagedTableBindingCache bindings;
        const auto execute = [&](const std::string& statement) {
            const auto syntax = take(sql::parse(statement));
            auto result = run_paged_query(*file, epoch, std::get<sql::Select>(syntax), {}, ranges, ordered,
                                          bindings, pool);
            require(pool.available() == pool.capacity(), "retired child owners release every row lease");
            return result;
        };
        for (std::size_t query = 0; query < queries.size(); ++query) {
            const auto actual = take(execute(queries[query]));
            require(actual.columns == expected[query].columns &&
                        std::ranges::equal(actual.rows, expected[query].rows, {}, &Row::values, &Row::values),
                    "coordinate and ordinary pipeline stages preserve every typed cell and ordinal");
        }
        const auto fault = execute(failure);
        require(!fault && expected_error.error().code == fault.error().code &&
                    expected_error.error().message == fault.error().message &&
                    expected_error.error().offset == fault.error().offset,
                "completed coordinate pipeline preserves the ordinary first logical failure");
    }
}

/// Settle a separately computed JOIN debit exactly to the ordinary statement work cap.
template <std::invocable<const std::string&> Query>
void verify_exact_join_work(const Query& query, std::string_view suffix, std::size_t debit,
                            std::size_t matches) {
    using namespace glifistore;
    constexpr std::size_t budget = 10'000'000;
    require(debit < budget && matches != 0, "compound key reference comparison remains admitted");
    const auto counts = (budget - debit) / (matches + 1);
    const auto literals = (budget - debit) % (matches + 1);
    require(counts > 1 && 2 * counts + literals + 1 <= 8'192,
            "compound matcher work-limit oracle remains inside the parser's expression allowance");
    std::string sql = "SELECT COUNT(*)";
    for (std::size_t projection = 1; projection < counts; ++projection) {
        sql += ", COUNT(*)";
    }
    for (std::size_t projection = 0; projection < literals; ++projection) {
        sql += ", 0";
    }
    auto expected = std::vector<Value>(counts, static_cast<std::int64_t>(matches));
    expected.resize(counts + literals, std::int64_t{0});
    const auto result = take(query(sql + std::string(suffix)));
    require(result.rows.size() == 1 && result.rows.front().values == expected,
            "compound tuple matching preserves the reference comparison and exact work boundary");
    const auto rejected = query(sql + ", 0" + std::string(suffix));
    require(!rejected && rejected.error().code == ErrorCode::limit &&
                rejected.error().message == "statement exceeds 10 million execution steps",
            "one additional compound query projection exceeds the exact reference charge");
}

/// Reproduce the ordinary compound matcher debit independently of its cached right tuples.
void paged_compound_join_work(const Scratch& scratch) {
    using namespace glifistore;
    using Key = std::array<std::int64_t, 2>;
    constexpr std::array<Key, 8> right_keys{
        {{-3, 0},
         {-3, 0},
         {-3, 1},
         {0, 0},
         {0, 1},
         {4, -2},
         {4, 3},
         {std::numeric_limits<std::int64_t>::max(), std::numeric_limits<std::int64_t>::min()}}};
    constexpr std::size_t left_count = 4'200;
    std::vector<std::size_t> permutation;
    permutation.reserve(right_keys.size());
    for (std::size_t row = 0; row < right_keys.size(); ++row) {
        permutation.push_back(row);
    }
    // Both complete components are present. The original visitor charges two units per right tuple.
    std::size_t debit = 2 * right_keys.size();
    const auto compare = [&](const Key& lhs, const Key& rhs) {
        for (std::size_t lane = 0; lane < lhs.size(); ++lane) {
            ++debit;
            if (lhs[lane] != rhs[lane]) {
                return lhs[lane] < rhs[lane] ? -1 : 1;
            }
        }
        return 0;
    };
    std::ranges::sort(permutation, [&](std::size_t lhs, std::size_t rhs) {
        const auto order = compare(right_keys[lhs], right_keys[rhs]);
        return order == 0 ? lhs < rhs : order < 0;
    });
    std::size_t matches = 0;
    for (std::size_t row = 0; row < left_count; ++row) {
        debit += 2;
        const auto& key = right_keys[row % right_keys.size()];
        const auto first = std::lower_bound(
            permutation.cbegin(), permutation.cend(), key,
            [&](std::size_t ordinal, const Key& probe) { return compare(right_keys[ordinal], probe) < 0; });
        for (auto item = first; item != permutation.cend(); ++item) {
            if (compare(right_keys[*item], key) != 0) {
                break;
            }
            ++matches;
            debit += 4;
        }
    }
    constexpr auto suffix = " FROM tuple_left JOIN tuple_right USING (k,q)";
    const auto memory = take(Database::open(":memory:", {.max_workers = 1}));
    const auto durable = take(Database::open(scratch.path() / "compound-work.gsdb", {.max_workers = 1}));
    for (const auto* database : {&memory, &durable}) {
        take(database->execute("CREATE TABLE tuple_left (k BIGINT NOT NULL,q BIGINT NOT NULL) STORAGE ROW"));
        take(database->execute("CREATE TABLE tuple_right (k BIGINT NOT NULL,q BIGINT NOT NULL) STORAGE ROW"));
        const auto append = [&](std::string& insert, std::int64_t row) {
            const auto& key = right_keys[static_cast<std::size_t>(row) % right_keys.size()];
            insert += '(' + std::to_string(key[0]) + ',' + std::to_string(key[1]) + ')';
        };
        seed_paged_operator_rows(*database, "INSERT INTO tuple_left VALUES ",
                                 static_cast<std::int64_t>(left_count), append, 1'024);
        seed_paged_operator_rows(*database, "INSERT INTO tuple_right VALUES ",
                                 static_cast<std::int64_t>(right_keys.size()), append);
        verify_exact_join_work([&](const std::string& statement) { return database->query(statement); },
                               suffix, debit, matches);
        // The direct derived projection evaluates exactly two nonnull cells per input row.
        // Its propagated column facts allow the same packed intermediate and terminal matcher.
        constexpr auto derived = " FROM (SELECT k,q FROM tuple_left) a JOIN tuple_right USING (k,q)";
        verify_exact_join_work([&](const std::string& statement) { return database->query(statement); },
                               derived, debit + 2 * left_count, matches);
    }
}

/// Compare a large compound stage in one independently repeated resident credit regime.
void paged_resident_join_arrays(const Scratch& scratch, std::size_t bytes, bool exact_work) {
    using namespace glifistore;
    using namespace glifistore::detail;
    using Key = std::array<std::int64_t, 2>;
    constexpr std::size_t groups = 64;
    constexpr std::size_t budget = 10'000'000;
    const auto key = [](std::size_t ordinal) -> Key {
        const auto group = ordinal % groups;
        return {group == 0   ? std::numeric_limits<std::int64_t>::min()
                : group == 1 ? std::numeric_limits<std::int64_t>::max()
                             : static_cast<std::int64_t>(group / 4) - 8,
                static_cast<std::int64_t>(group % 4) - 2};
    };
    const auto reference_debit = [&](std::size_t rows) {
        std::size_t debit = 2 * rows;
        const auto compare = [&](const Key& lhs, const Key& rhs) {
            for (std::size_t lane = 0; lane < lhs.size(); ++lane) {
                ++debit;
                if (lhs[lane] != rhs[lane]) {
                    return lhs[lane] < rhs[lane] ? -1 : 1;
                }
            }
            return 0;
        };
        std::vector<std::size_t> permutation(rows);
        std::iota(permutation.begin(), permutation.end(), std::size_t{0});
        std::ranges::sort(permutation, [&](std::size_t left, std::size_t right) {
            const auto order = compare(key(left), key(right));
            return order == 0 ? left < right : order < 0;
        });
        std::size_t matches = 0;
        for (std::size_t group = 0; group < groups; ++group) {
            debit += 2;
            const auto probe = key(group);
            const auto first = std::lower_bound(
                permutation.cbegin(), permutation.cend(), probe,
                [&](std::size_t ordinal, const Key& sought) { return compare(key(ordinal), sought) < 0; });
            for (auto item = first; item != permutation.cend(); ++item) {
                if (compare(key(*item), probe) != 0) {
                    break;
                }
                ++matches;
                debit += 6;
            }
        }
        require(matches == rows, "each repeated right key has exactly one supplying left row");
        return debit;
    };
    // Select a deterministic extent with a small remainder at the existing parser and work caps.
    std::size_t count = PagedSqlCells::kResidentEntries + 256;
    auto debit = reference_debit(count);
    const auto fits_oracle = [&] {
        return 2 * ((budget - debit) / (count + 1)) + (budget - debit) % (count + 1) + 1 <= 8'192;
    };
    for (std::size_t attempt = 0; !fits_oracle() && attempt < 32; ++attempt) {
        ++count;
        debit = reference_debit(count);
    }
    require(fits_oracle(), "large compound exact-work fixture fits the parser allowance");
    constexpr auto suffix = " FROM credit_left a JOIN credit_right b USING (k,q)";
    const auto query = "SELECT a.id,b.rid,a.k,a.q" + std::string(suffix) + " ORDER BY a.k DESC,a.q";
    const auto window = query + " OFFSET 5 ROWS FETCH NEXT 5200 ROWS ONLY";
    const auto nullable = "SELECT b.rid,a.k,a.q FROM (SELECT id,k,CASE WHEN id=0 THEN NULL ELSE q END AS q "
                          "FROM credit_left) a LEFT JOIN credit_right b USING (k,q) "
                          "ORDER BY a.k,b.rid FETCH FIRST 10 ROWS ONLY";
    const auto seed = [&](const Database& database) {
        take(database.execute("CREATE TABLE credit_left (id BIGINT NOT NULL,k BIGINT NOT NULL,"
                              "q BIGINT NOT NULL) STORAGE ROW"));
        take(database.execute("CREATE TABLE credit_right (rid BIGINT NOT NULL,k BIGINT NOT NULL,"
                              "q BIGINT NOT NULL) STORAGE ROW"));
        const auto append = [&](std::string& insert, std::int64_t row) {
            const auto tuple = key(static_cast<std::size_t>(row));
            insert += '(' + std::to_string(row) + ',' + std::to_string(tuple[0]) + ',' +
                      std::to_string(tuple[1]) + ')';
        };
        seed_paged_operator_rows(database, "INSERT INTO credit_left VALUES ", groups, append);
        seed_paged_operator_rows(database, "INSERT INTO credit_right VALUES ",
                                 static_cast<std::int64_t>(count), append, 1'024);
    };
    QueryResult expected;
    QueryResult expected_window;
    QueryResult expected_nullable;
    if (!exact_work) {
        const auto memory = take(Database::open(":memory:", {.max_workers = 1}));
        seed(memory);
        expected = take(memory.query(query));
        expected_nullable = take(memory.query(nullable));
        require(expected.rows.size() == count,
                "complete output crosses the qualified compact sort threshold");
        if (bytes == ResidentOperatorBudget::kStatementBytes) {
            expected_window = take(memory.query(window));
        }
    }
    const auto compare = [](const QueryResult& actual, const QueryResult& reference) {
        require(actual.columns == reference.columns &&
                    std::ranges::equal(actual.rows, reference.rows, {}, &Row::values, &Row::values),
                "admitted and spilled JOIN arrays preserve exact qualified sort order and cells");
    };
    const auto path = scratch.path() / "resident-join-arrays.gsdb";
    {
        const auto database = take(Database::open(path, {.max_workers = 1}));
        seed(database);
        if (!exact_work && bytes == ResidentOperatorBudget::kStatementBytes) {
            auto pages = take(database.query_pages(window));
            require(std::ranges::equal(pages.columns(), expected_window.columns),
                    "compact join pages retain labels");
            std::size_t visited = 0;
            while (const auto batch = take(pages.next())) {
                for (const auto& row : *batch) {
                    require(visited < expected_window.rows.size() &&
                                row.values == expected_window.rows[visited++].values,
                            "compact join pages retain the complete ordered slice");
                }
            }
            require(visited == expected_window.rows.size(), "compact join slice owns its admitted result");
        }
    }
    const auto file = take(storage::paged::File::open(path));
    const auto epoch = take(file->pin_root_epoch());
    ResidentOperatorPool pool(bytes);
    PagedJoinRangeCache ranges;
    PagedOrderedRangeCache ordered;
    PagedTableBindingCache bindings;
    const auto execute = [&](const std::string& statement) {
        const auto syntax = take(sql::parse(statement));
        auto result =
            run_paged_query(*file, epoch, std::get<sql::Select>(syntax), {}, ranges, ordered, bindings, pool);
        require(pool.available() == pool.capacity(),
                "completion or rejection retires every array and row lease");
        return result;
    };
    if (exact_work) {
        verify_exact_join_work(execute, suffix, debit, count);
        return;
    }
    compare(take(execute(query)), expected);
    compare(take(execute(nullable)), expected_nullable);
    const auto rejected = execute("SELECT 1 / 0" + std::string(suffix));
    require(!rejected && rejected.error().code == ErrorCode::invalid_argument &&
                rejected.error().message == "invalid BIGINT division",
            "completed compound matching preserves the first projection failure at all credit levels");
}

/// Verify that the total ON preview preserves eager expression debit and ordered duplicate pairs.
void paged_total_join_conjunction(const std::filesystem::path& path) {
    using namespace glifistore;
    if (path == ":memory:") {
        const auto owner = take(Database::open(path, {.max_workers = 1, .enable_join_window_pruning = true}));
        constexpr std::int64_t hot = 320;
        constexpr std::int64_t extent = hot + 64;
        for (const std::string_view table : {"skew_left", "skew_right"}) {
            take(owner.execute("CREATE TABLE " + std::string(table) +
                               " (id BIGINT NOT NULL,k BIGINT NOT NULL,q BIGINT NOT NULL) STORAGE ROW"));
            const auto append_row = [table](std::string& sql, std::int64_t row) {
                sql += '(' + std::to_string(row);
                if (row < hot) {
                    sql += ",0,0)";
                } else {
                    sql += table == "skew_left" ? ",1,1)" : ",1,0)";
                }
            };
            seed_paged_operator_rows(owner, "INSERT INTO " + std::string(table) + " VALUES ", extent,
                                     append_row);
        }
        // The tied prefix fails the strict residual. Every pair still pays the full ON debit.
        constexpr std::size_t hits = (extent - hot) * (extent - hot);
        constexpr std::size_t charge = extent + 7 * extent * extent + 6 * hits;
        verify_exact_join_work([&](const std::string& sql) { return owner.query(sql); },
                               " FROM skew_left a JOIN skew_right b ON a.k=b.k AND a.q>b.q", charge, hits);
    }
    constexpr std::int64_t count = 256;
    constexpr std::size_t matches = static_cast<std::size_t>(count) * static_cast<std::size_t>(count / 8);
    constexpr std::size_t debit =
        static_cast<std::size_t>(count) + 7 * static_cast<std::size_t>(count * count) + 6 * matches;
    const auto database = take(Database::open(path, {.max_workers = 1}));
    constexpr std::string_view from = " FROM on_left a JOIN on_right b ON ";
    constexpr std::string_view equality = "a.k=b.k AND a.q=b.q";
    take(database.execute("CREATE TABLE on_left (id BIGINT NOT NULL,k BIGINT NOT NULL,q BIGINT NOT NULL) "
                          "STORAGE ROW"));
    take(database.execute("CREATE TABLE on_right (id BIGINT NOT NULL,k BIGINT NOT NULL,q BIGINT NOT NULL) "
                          "STORAGE ROW"));
    const auto append = [](std::string& insert, std::int64_t row) {
        const auto group = row % 8;
        const auto k = group == 0 ? std::numeric_limits<std::int64_t>::min() : group / 2;
        const auto q = group == 7 ? std::numeric_limits<std::int64_t>::max() : group;
        insert += '(' + std::to_string(row) + ',' + std::to_string(k) + ',' + std::to_string(q) + ')';
    };
    seed_paged_operator_rows(database, "INSERT INTO on_left VALUES ", count, append);
    seed_paged_operator_rows(database, "INSERT INTO on_right VALUES ", count, append);
    const auto suffix = std::string(from) + std::string(equality);
    const auto typed = take(database.query("SELECT a.id,b.id" + suffix));
    const auto ordinary = take(database.query("SELECT a.id,b.id" + suffix + " AND TRUE"));
    require(typed.rows.size() == matches && typed.columns == ordinary.columns &&
                std::ranges::equal(typed.rows, ordinary.rows, {}, &Row::values, &Row::values),
            "pure ON tuple planning emits duplicates in the original nested candidate order");
    const auto associated =
        take(database.query("SELECT a.id,b.id" + std::string(from) + "a.k=b.k AND (a.q=b.q AND b.k=a.k)"));
    require(std::ranges::equal(typed.rows, associated.rows, {}, &Row::values, &Row::values),
            "total eager conjunction planning admits both tree associations and reflected columns");
    verify_exact_join_work([&](const std::string& statement) { return database.query(statement); }, suffix,
                           debit, matches);

    // Two singleton groups and three paired groups give fourteen equal-key blocks.
    // Removing the diagonal leaves two reflected orders with the same cardinality.
    constexpr auto equality_hits = 14 * static_cast<std::size_t>((count / 8) * (count / 8));
    constexpr auto residual_matches = (equality_hits - static_cast<std::size_t>(count)) / 2;
    constexpr auto residual_debit =
        static_cast<std::size_t>(count + 7 * count * count) + 6 * residual_matches;
    const auto residual = std::string(from) + "b.k=a.k AND b.id>a.id";
    const auto filtered = take(database.query("SELECT a.id,b.id" + residual));
    const auto nested = take(database.query("SELECT a.id,b.id" + residual + " AND TRUE"));
    require(filtered.rows.size() == residual_matches &&
                std::ranges::equal(filtered.rows, nested.rows, {}, &Row::values, &Row::values),
            "residual comparison preserves right encounter order and duplicate multiplicity");
    verify_exact_join_work([&](const std::string& statement) { return database.query(statement); }, residual,
                           residual_debit, residual_matches);
    const auto leading = std::string(from) + "a.id<b.id AND b.k=a.k";
    const auto leading_hits = take(database.query("SELECT a.id,b.id" + leading));
    require(std::ranges::equal(leading_hits.rows, nested.rows, {}, &Row::values, &Row::values),
            "a leading strict comparison preserves every original pair ordinal");
    verify_exact_join_work([&](const std::string& statement) { return database.query(statement); }, leading,
                           residual_debit, residual_matches);
    const auto extremes =
        take(database.query("SELECT a.id,b.id" + std::string(from) + "a.id=b.id AND b.k<a.q"));
    const auto rejected =
        take(database.query("SELECT a.id,b.id" + std::string(from) + "a.id=b.id AND b.q<a.k"));
    require(extremes.rows.size() == static_cast<std::size_t>(count) && rejected.rows.empty(),
            "reversed strict residuals compare signed extremes across validated input pages");
    constexpr auto inclusive_matches = residual_matches + static_cast<std::size_t>(count);
    constexpr auto inclusive_debit = residual_debit + 6 * static_cast<std::size_t>(count);
    for (const auto comparison : {"a.id<=b.id", "a.id>=b.id", "b.id<=a.id", "b.id>=a.id"}) {
        const auto inclusive = std::string(from) + "a.k=b.k AND " + comparison;
        const auto admitted = take(database.query("SELECT a.id,b.id" + inclusive));
        const auto leading_rows =
            take(database.query("SELECT a.id,b.id" + std::string(from) + comparison + " AND a.k=b.k"));
        const auto inclusive_oracle = take(database.query("SELECT a.id,b.id" + inclusive + " AND TRUE"));
        require(
            admitted.rows.size() == inclusive_matches &&
                std::ranges::equal(admitted.rows, inclusive_oracle.rows, {}, &Row::values, &Row::values) &&
                std::ranges::equal(leading_rows.rows, inclusive_oracle.rows, {}, &Row::values, &Row::values),
            "inclusive residuals retain the diagonal and nested order in either orientation");
    }
    verify_exact_join_work([&](const std::string& statement) { return database.query(statement); },
                           std::string(from) + "b.id<=a.id AND a.k=b.k", inclusive_debit, inclusive_matches);
    // Each two-column equality block has distinct ids. Exactly its diagonal survives an id tie.
    constexpr auto composite_matches = (matches + static_cast<std::size_t>(count)) / 2;
    constexpr auto composite_debit =
        static_cast<std::size_t>(count + 11 * count * count) + 6 * composite_matches;
    const auto composite = std::string(from) + "(a.k=b.k AND b.id>=a.id) AND b.q=a.q";
    const auto composite_oracle = take(database.query("SELECT a.id,b.id" + composite + " AND TRUE"));
    require(composite_oracle.rows.size() == composite_matches, "composite inequality oracle includes ties");
    for (const auto predicate :
         {"(a.k=b.k AND b.id>=a.id) AND b.q=a.q", "a.id<=b.id AND (b.k=a.k AND a.q=b.q)",
          "a.k=b.k AND (a.q=b.q AND a.id<=b.id)",
          "a.k=b.k AND b.id>=a.id AND a.q=b.q AND a.k=b.k AND b.k=a.k "
          "AND b.q=a.q AND b.k=a.k AND a.q=b.q"}) {
        const auto joined = take(database.query("SELECT a.id,b.id" + std::string(from) + predicate));
        require(std::ranges::equal(joined.rows, composite_oracle.rows, {}, &Row::values, &Row::values),
                "all positions of the range lane preserve composite candidate order and multiplicity");
    }
    verify_exact_join_work([&](const std::string& statement) { return database.query(statement); }, composite,
                           composite_debit, composite_matches);
    const auto two_ranges = take(database.query("SELECT a.id,b.id" + composite + " AND a.id>b.id"));
    require(two_ranges.rows.empty(), "a second contradictory comparison cannot replace the first residual");
    for (const auto comparison : {"<", "<="}) {
        const auto eager = database.query("SELECT a.id" + std::string(from) + "a.k=b.k AND a.q " +
                                          comparison + " b.q / (b.id - b.id) WHERE FALSE");
        require(!eager && eager.error().message == "invalid BIGINT division",
                "a fallible residual still runs before projection and filtering");
        const auto first_error = database.query("SELECT a.id" + std::string(from) + "a.q " + comparison +
                                                " b.q / (b.id - b.id) AND a.id=b.k WHERE FALSE");
        require(!first_error && first_error.error().message == "invalid BIGINT division",
                "a leading fallible comparison keeps its error on the first unequal candidate");
    }

    const auto skew = [](std::string& insert, std::int64_t row) {
        insert += '(' + std::to_string(-row - 1) + ", 0, 0)";
    };
    seed_paged_operator_rows(database, "INSERT INTO on_left VALUES ", 512, skew);
    seed_paged_operator_rows(database, "INSERT INTO on_right VALUES ", 512, skew);
    const auto reject = [&] {
        const auto capped = database.query("SELECT 1 / 0" + suffix);
        require(!capped && capped.error().code == ErrorCode::limit &&
                    capped.error().message == "JOIN intermediate exceeds row or cell limit",
                "skewed pure ON candidates retain intermediate-limit precedence before projection");
    };
    reject();
    seed_paged_operator_rows(database, "INSERT INTO on_left VALUES ", 768, skew);
    seed_paged_operator_rows(database, "INSERT INTO on_right VALUES ", 256, skew);
    reject();
}

bool run_paged_operator_test(std::string_view mode) {
    using TestCase = std::pair<std::string_view, std::string_view>;
    constexpr std::array cases{
        TestCase{"--paged-join",
                 "SELECT p.id,s.id FROM cell_probe p LEFT JOIN cell_source s ON p.score=s.score "
                 "ORDER BY p.id,s.id"},
        TestCase{"--paged-ranking", "SELECT d.id,RANK() OVER (ORDER BY d.id), "
                                    "DENSE_RANK() OVER (ORDER BY d.id), ROW_NUMBER() OVER () "
                                    "FROM (SELECT id,score FROM cell_source) d WHERE d.id <> 12 "
                                    "ORDER BY d.id FETCH FIRST 9 ROWS ONLY"},
        TestCase{"--paged-group", "SELECT d.k,MIN(d.score),ROW_NUMBER() OVER (ORDER BY d.k DESC) "
                                  "FROM (SELECT -id AS k,score FROM cell_source) d GROUP BY d.k "
                                  "ORDER BY d.k FETCH FIRST 9 ROWS ONLY"},
        TestCase{"--paged-membership",
                 "SELECT p.id,p.score IN (SELECT s.score FROM cell_source s) AS included "
                 "FROM cell_probe p ORDER BY p.id"},
    };
    const auto selected = std::ranges::find(cases, mode, &TestCase::first);
    if (selected == cases.end()) {
        return false;
    }
    Scratch scratch;
    if (mode == "--paged-join") {
        paged_sparse_row_id_coordinates(scratch);
        paged_preserved_right_membership(scratch);
    }
    if (mode == "--paged-group" || mode == "--paged-ranking") {
        // The extra fixtures own distinct scratch directories and database handles.
        // One independent participant checks them while the original coordinate
        // fixture runs. The future joins the worker on success or exception.
        auto additional = std::async(std::launch::async, [mode] {
            Scratch independent;
            if (mode == "--paged-group") {
                paged_grouped_join_members(independent);
            } else {
                paged_compact_order_windows(independent);
                paged_dense_ranked_ranges(independent);
            }
        });
        paged_operator_cells(scratch, selected->second);
        additional.get();
        return true;
    }
    paged_operator_cells(scratch, selected->second);
    return true;
}

/// Compare spooled relational sources against the resident operator across two committed epochs.
void paged_join_parity(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "paged-join.gsdb";
    const auto options = DatabaseOptions{.max_workers = 1};
    const auto seed = [&](const Database& database) {
        take(database.execute("CREATE TABLE paged_left (id BIGINT PRIMARY KEY, k BIGINT, label TEXT)"));
        take(database.execute("CREATE TABLE paged_right (rid BIGINT PRIMARY KEY, k BIGINT, qty BIGINT)"));
        take(database.execute("CREATE TABLE paged_empty (k BIGINT, payload TEXT)"));
        take(database.execute("CREATE TABLE paged_empty_fixed (id BIGINT NOT NULL)"));
        take(database.execute("CREATE TABLE paged_product (id BIGINT PRIMARY KEY, qty BIGINT NOT NULL) "
                              "STORAGE COLUMN"));
        take(database.execute("CREATE TABLE paged_typed (id BIGINT PRIMARY KEY, k BIGINT NOT NULL, "
                              "x BIGINT NOT NULL, y BIGINT NOT NULL, z BIGINT NOT NULL, lo BIGINT NOT NULL, "
                              "hi BIGINT NOT NULL) STORAGE COLUMN"));
        seed_paged_operator_rows(
            database, "INSERT INTO paged_typed VALUES ", 1'700,
            [](std::string& insert, std::int64_t row) {
                insert += '(' + std::to_string(row) + ',' + std::to_string(row % 5) +
                          ", -11, 12, 0, -9223372036854775808, 9223372036854775807)";
            },
            512);
        take(database.execute("CREATE TABLE paged_copies (k BIGINT NOT NULL, position BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO paged_copies VALUES "
                              "(1,-16),(1,-15),(1,-14),(1,-13),(1,-12),(1,-11),(1,-10),(1,-9),(0,0),(4,16)"));
        take(database.execute("CREATE TABLE paged_fold_keys (k BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO paged_fold_keys VALUES (1),(1),(1),(1),(1),(1),(1),(1),"
                              "(1),(1),(1),(1),(0),(4),(-9223372036854775808),(9223372036854775807)"));
        take(database.execute("CREATE TABLE paged_fold_left (k BIGINT NOT NULL,n BIGINT NOT NULL,"
                              "other BIGINT NOT NULL)"));
        seed_paged_operator_rows(
            database, "INSERT INTO paged_fold_left VALUES ", 256, [](std::string& insert, std::int64_t row) {
                constexpr std::array<std::string_view, 4> prefix{"(0,9223372036854775807,0)", "(0,1,0)",
                                                                 "(0,-1,0)", "(1,0,-9223372036854775808)"};
                insert += row < static_cast<std::int64_t>(prefix.size())
                              ? prefix[static_cast<std::size_t>(row)]
                              : "(4,0,0)";
            });
        take(database.execute("CREATE TABLE paged_run_cap (k BIGINT NOT NULL)"));
        seed_paged_operator_rows(database, "INSERT INTO paged_run_cap VALUES ", 64,
                                 [](std::string& insert, std::int64_t) { insert += "(1)"; });
        take(database.execute("CREATE TABLE paged_run_left (id BIGINT NOT NULL, k BIGINT)"));
        take(database.execute("CREATE TABLE paged_run_right (k BIGINT, payload BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO paged_run_right VALUES "
                              "(-9223372036854775808,1),(-16,2),(-16,3),(0,4),(16,5),(9223372036854775806,6),"
                              "(NULL,7)"));
        take(database.execute("CREATE TABLE paged_dense_low (k BIGINT, payload BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO paged_dense_low VALUES "
                              "(-9223372036854775806,1),(-9223372036854775808,2),"
                              "(-9223372036854775808,3),(NULL,4)"));
        take(database.execute("CREATE TABLE paged_dense_high (k BIGINT, payload BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO paged_dense_high VALUES "
                              "(9223372036854775807,1),(9223372036854775805,2),"
                              "(9223372036854775806,3),(NULL,4)"));
        take(database.execute("CREATE TABLE paged_dense_right (k BIGINT, payload BIGINT NOT NULL)"));
        take(database.execute("CREATE TABLE paged_tuple_left (id BIGINT NOT NULL,k BIGINT,q BIGINT)"));
        take(database.execute("CREATE TABLE paged_tuple_right (k BIGINT,q BIGINT,payload BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO paged_tuple_right VALUES "
                              "(-9223372036854775808,0,1),(-9223372036854775808,0,2),"
                              "(0,9223372036854775807,3),(0,NULL,4),(NULL,0,5),(16,-16,6),"
                              "(9223372036854775807,-9223372036854775808,7),(15,1,8)"));
        seed_paged_operator_rows(
            database, "INSERT INTO paged_tuple_left VALUES ", 256, [](std::string& insert, std::int64_t row) {
                constexpr std::array<std::string_view, 8> tuples{"-9223372036854775808,0",
                                                                 "0,9223372036854775807",
                                                                 "0,NULL",
                                                                 "NULL,0",
                                                                 "16,-16",
                                                                 "9223372036854775807,-9223372036854775808",
                                                                 "17,1",
                                                                 "-1,-1"};
                insert += '(' + std::to_string(row) + ',' +
                          std::string(tuples[static_cast<std::size_t>(row) % tuples.size()]) + ')';
            });
        seed_paged_operator_rows(database, "INSERT INTO paged_dense_right VALUES ", 67,
                                 [](std::string& insert, std::int64_t row) {
                                     const auto key = row == 32 ? 1 : 32 - row;
                                     insert += '(' + std::to_string(key) + ',' + std::to_string(row) + ')';
                                 });
        seed_paged_operator_rows(
            database, "INSERT INTO paged_run_left VALUES ", 256, [](std::string& insert, std::int64_t row) {
                constexpr std::array<std::string_view, 8> keys{
                    "-9223372036854775808", "-16", "0", "16", "32", "9223372036854775807", "NULL", "-1"};
                insert += '(' + std::to_string(row) + ',' +
                          std::string(keys[static_cast<std::size_t>(row / 2) % keys.size()]) + ')';
            });
        take(database.execute("INSERT INTO paged_left VALUES (3, 5, ?), (1, NULL, 'none'), "
                              "(8, 5, 'duplicate'), (7, -1, 'left only')",
                              std::string(9'000, 'p')));
        take(database.execute("INSERT INTO paged_right VALUES (3, 5, NULL), (1, 5, 23), (2, NULL, 5), "
                              "(9, 2, 70), (8, -9, 5)"));
        std::string insert = "INSERT INTO paged_product VALUES (0, 0)";
        for (std::size_t row = 1; row < 1'600; ++row) {
            insert += ",(" + std::to_string(row) + ", 1)";
        }
        take(database.execute(insert));
        success(database.consolidate());
        take(database.execute("DELETE FROM paged_product WHERE id = 1"));
        take(database.execute("INSERT INTO paged_product VALUES (4000, 4)"));
        take(database.execute("DELETE FROM paged_typed WHERE id = 501"));
        take(database.execute("INSERT INTO paged_typed VALUES (4000, 4, -11, 12, 0, -1, 1)"));
    };
    const auto memory = take(Database::open(":memory:", options));
    seed(memory);
    {
        const auto durable = take(Database::open(path, options));
        seed(durable);
    }
    const auto paged = take(Database::open(path, options));
    const auto verify = [&](auto& owner, std::string_view sql) {
        const auto expected = take(memory.query(sql));
        const auto actual = take(owner.query(sql));
        require(actual.columns == expected.columns &&
                    std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
                "paged JOIN preserves exact output labels and encounter values");
    };
    verify(paged, "SELECT l.*, r.* FROM paged_left l INNER JOIN paged_right r ON l.k = r.k");
    verify(paged, "SELECT l.id, r.rid, r.qty FROM paged_left l LEFT JOIN paged_right r ON l.k < r.k");
    verify(paged, "SELECT * FROM paged_left RIGHT JOIN paged_right USING (k)");
    constexpr auto full = "SELECT k, l.k AS lk, r.k AS rk, l.label, r.qty FROM paged_left l "
                          "FULL JOIN paged_right r USING (k)";
    verify(paged, full);
    verify(paged, "SELECT * FROM paged_left NATURAL LEFT JOIN paged_right");
    verify(paged, "SELECT l.id, r.rid FROM paged_left l CROSS JOIN paged_right r");
    verify(paged, "SELECT * FROM paged_empty FULL JOIN paged_left USING (k)");
    verify(paged, "SELECT l.k, COUNT(r.qty) AS n, SUM(r.qty) AS total FROM paged_left l "
                  "LEFT JOIN paged_right r ON l.k = r.k GROUP BY l.k "
                  "HAVING COUNT(*) > 0 ORDER BY n DESC, l.k");
    verify(paged, "SELECT l.id, r.rid, ROW_NUMBER() OVER (ORDER BY r.rid) AS n "
                  "FROM paged_left l FULL JOIN paged_right r ON l.k = r.k "
                  "ORDER BY l.id DESC, n OFFSET 2 ROWS FETCH NEXT 3 ROWS ONLY");
    verify(paged, "SELECT COUNT(*) FROM paged_product a JOIN paged_product b ON a.id = b.id");
    verify(paged, "SELECT a.id,b.x,a.lo,b.hi FROM paged_typed a JOIN paged_typed b ON a.id=b.id "
                  "ORDER BY a.id DESC");
    verify(paged, "SELECT a.id,b.label,a.x,a.lo,a.hi FROM paged_typed a LEFT JOIN paged_left b ON a.k=b.k");
    // Both the promoted right source and the short inline tuple owner must preserve ordinary pair order.
    const auto compare_tuples = [&](const std::string& projection, const std::string& sources,
                                    const std::string& predicate) {
        const auto sql = projection + sources + " USING (k,q)";
        verify(paged, sql);
        const auto typed = take(paged.query(sql));
        const auto ordinary = take(paged.query(projection + sources + " ON " + predicate + " AND TRUE"));
        require(typed.columns == ordinary.columns &&
                    std::ranges::equal(typed.rows, ordinary.rows, {}, &Row::values, &Row::values),
                "compound typed tuples retain the ordinary complete-key NULL and duplicate output order");
    };
    compare_tuples("SELECT a.id,b.payload", " FROM paged_tuple_left a FULL JOIN paged_tuple_right b",
                   "a.k=b.k AND a.q=b.q");
    verify(paged, "SELECT a.id,b.payload FROM paged_tuple_left a NATURAL FULL JOIN paged_tuple_right b");
    const auto selective = " FROM (SELECT id AS q,k FROM paged_typed WHERE id<32) a "
                           "FULL JOIN (SELECT id AS q,k,x FROM paged_typed) b";
    compare_tuples("SELECT a.q,b.q,b.x", selective, "a.k=b.k AND a.q=b.q");
    verify(paged, "SELECT a.id,b.x,a.lo,b.hi FROM paged_typed a NATURAL FULL JOIN paged_typed b "
                  "ORDER BY a.id DESC");
    verify(paged, "SELECT * FROM paged_product a JOIN paged_product b ON a.id = b.id "
                  "WHERE (a.id,b.qty) = (4000,4)");
    // The repeated right keys force pair cells beyond their resident page windows,
    // but keep the grouped intermediate within the bounded resident membership map.
    verify(paged, "SELECT d.position,COUNT(*),SUM(a.id),MIN(a.qty) FROM paged_product a "
                  "JOIN paged_copies d ON a.qty=d.k GROUP BY d.position ORDER BY d.position");
    verify(paged, "SELECT d.k,COUNT(*),SUM(a.id),SUM(a.id) FROM paged_product a "
                  "JOIN paged_copies d ON a.qty=d.k GROUP BY d.k ORDER BY d.k");
    // Sixteen right ordinals include duplicate hits, missing signed extremes and sparse left RowIds.
    // Twelve copies of each matching middle key cross the ordinary coordinate resident window.
    static_assert(12 * 1'598 > detail::PagedSqlCells::kResidentEntries);
    constexpr auto terminal =
        "SELECT d.k,COUNT(*),SUM(a.id) AS total,SUM(a.id) AS second_total FROM paged_product a "
        "JOIN paged_fold_keys d ON a.qty=d.k GROUP BY d.k ORDER BY total DESC,d.k";
    verify(paged, terminal);
    verify(paged, "SELECT d.k,COUNT(*),SUM(a.id) FROM paged_product a JOIN paged_fold_keys d ON a.qty=d.k "
                  "WHERE TRUE GROUP BY d.k ORDER BY d.k");
    verify(paged, "SELECT d.k,COUNT(*),SUM(a.id) FROM paged_product a JOIN paged_fold_keys d ON a.id=d.k "
                  "GROUP BY d.k ORDER BY d.k");
    verify(paged, "SELECT d.k,COUNT(*),SUM(a.id) FROM paged_product a JOIN paged_fold_keys d ON a.qty=d.k "
                  "GROUP BY d.k ORDER BY d.k DESC");
    for (const auto* owner : {&memory, &paged}) {
        take(owner->execute("INSERT INTO paged_fold_keys VALUES (1)"));
    }
    // The seventeenth right ordinal requires complete ordinary coordinates.
    verify(paged, terminal);
    verify(paged, "SELECT d.k,COUNT(*),SUM(a.n) FROM paged_fold_left a "
                  "JOIN paged_copies d ON a.k=d.k WHERE a.n <> 1 GROUP BY d.k ORDER BY d.k");
    for (const auto* sql : {"SELECT d.k,COUNT(*),SUM(a.n) FROM paged_fold_left a "
                            "JOIN paged_copies d ON a.k=d.k GROUP BY d.k ORDER BY d.k",
                            "SELECT d.k,COUNT(*),SUM(a.other) FROM paged_fold_left a "
                            "JOIN paged_copies d ON a.k=d.k GROUP BY d.k ORDER BY d.k"}) {
        const auto expected = memory.query(sql);
        const auto actual = paged.query(sql);
        require(!expected && !actual && expected.error().message == "BIGINT overflow" &&
                    actual.error().code == expected.error().code &&
                    actual.error().message == expected.error().message,
                "the terminal fold retains intermediate overflow, including duplicate right keys");
    }
    constexpr auto runs =
        "SELECT a.id,b.payload FROM paged_run_left a FULL JOIN paged_run_right b ON a.k=b.k";
    verify(paged, runs);
    const auto reused_runs = take(paged.query(runs));
    const auto ordinary_runs = take(paged.query(std::string(runs) + " AND TRUE"));
    require(reused_runs.columns == ordinary_runs.columns &&
                std::ranges::equal(reused_runs.rows, ordinary_runs.rows, {}, &Row::values, &Row::values),
            "repeated signed runs preserve ordinal order, collisions, duplicate matches and outer NULLs");
    const auto dense_matches = [&](std::string_view sql) {
        verify(paged, sql);
        const auto actual = take(paged.query(sql));
        const auto reference = take(paged.query(std::string(sql) + " AND TRUE"));
        require(actual.columns == reference.columns &&
                    std::ranges::equal(actual.rows, reference.rows, {}, &Row::values, &Row::values),
                "dense signed runs preserve the ordinary candidate order and outer extensions");
    };
    dense_matches("SELECT a.id,b.payload FROM paged_run_left a FULL JOIN paged_dense_low b ON a.k=b.k");
    dense_matches("SELECT a.id,b.payload FROM paged_run_left a RIGHT JOIN paged_dense_high b ON a.k=b.k");
    dense_matches("SELECT a.id,b.payload FROM (SELECT id FROM paged_product WHERE id<300) a "
                  "LEFT JOIN paged_dense_right b ON a.id=b.k");
    dense_matches("SELECT a.id,b.payload FROM (SELECT id,k FROM paged_run_left WHERE id<32) a "
                  "FULL JOIN paged_dense_low b ON a.k=b.k");
    verify(paged, "SELECT a.id AS left_id, b.id AS right_id FROM paged_product a "
                  "JOIN paged_product b ON a.id = b.id ORDER BY right_id DESC, left_id "
                  "OFFSET 5 ROWS FETCH NEXT 7 ROWS ONLY");
    for (const auto* predicate : {"", " WHERE a.id > 48"}) {
        std::string sql = "SELECT a.id AS left_id, b.id AS right_id, a.qty AS left_qty, b.qty AS right_qty "
                          "FROM paged_product a JOIN paged_product b ON a.id = b.id";
        sql += predicate;
        sql += " ORDER BY right_id DESC, left_id OFFSET 5 ROWS FETCH NEXT 1400 ROWS ONLY";
        const auto expected = take(memory.query(sql));
        auto pages = take(paged.query_pages(sql));
        require(std::ranges::equal(pages.columns(), expected.columns),
                "compact ordered pages retain the ordinary result names");
        std::size_t position = 0;
        std::size_t batches = 0;
        while (const auto page = take(pages.next())) {
            require(page->size() <= expected.rows.size() - position,
                    "compact ordered pages stay within the final window");
            for (const auto& row : *page) {
                require(row.values == expected.rows[position++].values,
                        "compact ordered pages keep the ordinary typed result order");
            }
            ++batches;
        }
        require(position == expected.rows.size() && batches > 1,
                "compact filtered and unfiltered windows deliver every row across pages");
    }
    verify(paged, "SELECT SUM(a.qty), COUNT(*), MIN(b.qty) "
                  "FROM paged_product a JOIN paged_product b ON a.id = b.id WHERE a.id > 48");
    verify(paged, "SELECT SUM(p.qty), COUNT(r.qty), MIN(p.id), ROW_NUMBER() OVER () "
                  "FROM paged_product p CROSS JOIN paged_right r "
                  "WHERE p.id > 48 AND r.qty IS NOT NULL HAVING COUNT(*) > 0");
    verify(paged, "SELECT SUM(p.qty), COUNT(r.qty), MIN(p.id) "
                  "FROM paged_product p CROSS JOIN paged_right r WHERE p.id > 4000");
    verify(paged,
           "SELECT SUM(a.qty) FROM paged_product a JOIN paged_product b ON a.id = b.id WHERE b.id > 0");
    verify(paged, "SELECT l.id, r.rid, c.id AS last_id FROM paged_left l "
                  "JOIN paged_right r ON l.k = r.k JOIN paged_left c ON c.k = r.k");
    verify(paged, "SELECT d.id, d.qty FROM (SELECT p.id, p.qty FROM paged_product p) d "
                  "ORDER BY d.qty DESC, d.id FETCH FIRST 7 ROWS ONLY");
    verify(paged, "SELECT d.id, d.qty FROM (SELECT DISTINCT p.id, p.qty FROM paged_product p "
                  "ORDER BY p.qty DESC, p.id OFFSET 3 ROWS FETCH NEXT 7 ROWS ONLY) d");
    verify(paged, "SELECT p.qty, SUM(p.id) AS total FROM paged_product p GROUP BY p.qty "
                  "HAVING SUM(p.id) >= 0 ORDER BY total");
    verify(paged, "SELECT p.id, RANK() OVER (PARTITION BY p.qty ORDER BY p.id DESC) AS placement "
                  "FROM paged_product p ORDER BY placement, p.id FETCH FIRST 11 ROWS ONLY");
    constexpr auto lateral =
        "SELECT l.id, picked.v FROM paged_left l LEFT JOIN LATERAL "
        "(SELECT r.qty + l.id AS v FROM paged_right r WHERE l.k = r.k "
        "ORDER BY v DESC NULLS LAST FETCH FIRST ROW ONLY) picked ON picked.v > 0 ORDER BY l.id";
    verify(paged, lateral);
    verify(paged, "SELECT l.id, picked.v FROM paged_left l LEFT JOIN LATERAL "
                  "(SELECT r.rid AS id, r.qty + l.id AS v FROM paged_right r WHERE l.k = r.k) picked "
                  "USING (id)");
    verify(paged, "SELECT p.id, d.rid FROM paged_product p LEFT JOIN LATERAL "
                  "(SELECT r.rid, r.qty FROM paged_right r JOIN paged_left l ON l.k = r.k "
                  "WHERE p.id = 0 AND r.qty IS NOT NULL) d ON TRUE FETCH FIRST 3 ROWS ONLY");
    constexpr auto nested =
        "SELECT l.id, (SELECT MAX(r.qty) FROM paged_right r) AS highest, "
        "l.k IN (SELECT r.k FROM paged_right r) AS present FROM paged_left l ORDER BY l.id";
    verify(paged, nested);
    verify(paged, "SELECT 9 IN (SELECT p.id FROM paged_product p CROSS JOIN paged_right r "
                  "WHERE p.id <> 10), 1 NOT IN (SELECT r.k FROM paged_right r), "
                  "NULL IN (SELECT e.k FROM paged_empty e) FROM paged_left FETCH FIRST ROW ONLY");
    verify(paged, "SELECT EXISTS (SELECT 1 / 0, l.label FROM paged_left l), "
                  "EXISTS (SELECT DISTINCT r.k FROM paged_right r OFFSET 2 ROWS), "
                  "EXISTS (SELECT DISTINCT e.k FROM paged_empty e), "
                  "CASE WHEN TRUE THEN 1 ELSE (SELECT 1 / 0 FROM paged_right) END "
                  "FROM paged_left FETCH FIRST ROW ONLY");
    verify(paged, "SELECT (SELECT COUNT(*) FROM paged_product p CROSS JOIN paged_empty_fixed e), "
                  "(SELECT qty FROM paged_product WHERE id = 4000), "
                  "(SELECT COUNT(*) FROM paged_product) FROM paged_left FETCH FIRST ROW ONLY");
    verify(paged, "SELECT 1 / (a.id - a.id) FROM paged_product a CROSS JOIN paged_product b "
                  "FETCH FIRST 0 ROWS ONLY");
    constexpr auto pair_limit =
        "SELECT SUM(9223372036854775807 + a.id) FROM paged_product a JOIN paged_run_cap b ON a.qty=b.k";
    const auto capped = memory.query(pair_limit);
    const auto capped_paged = paged.query(pair_limit);
    require(!capped && !capped_paged && capped.error().code == ErrorCode::limit &&
                capped_paged.error().code == capped.error().code &&
                capped.error().message == "JOIN intermediate exceeds row or cell limit" &&
                capped_paged.error().message == capped.error().message,
            "packed pair admission rejects the full intermediate before the aggregate failure");
    for (const auto* sql : {"SELECT l.id FROM paged_left l JOIN paged_right r "
                            "ON 1 / (l.id - 3) = r.rid FETCH FIRST 1 ROW ONLY",
                            "SELECT 1 / (a.id - a.id) FROM paged_product a CROSS JOIN paged_product b "
                            "FETCH FIRST 1 ROW ONLY",
                            "SELECT missing FROM paged_left l JOIN nonexistent l ON TRUE "
                            "FETCH FIRST 0 ROWS ONLY",
                            "SELECT (SELECT r.k FROM paged_right r WHERE r.k = 5) FROM paged_left",
                            "SELECT CASE WHEN TRUE THEN 1 ELSE (SELECT missing FROM paged_right) END "
                            "FROM paged_left",
                            "SELECT l.id FROM paged_left l LEFT JOIN LATERAL "
                            "(SELECT 1 / 0 AS bad FROM paged_right r WHERE r.k = l.k) d ON FALSE"}) {
        const auto expected = memory.query(sql);
        const auto actual = paged.query(sql);
        require(!expected && !actual && actual.error().code == expected.error().code &&
                    actual.error().message == expected.error().message,
                "paged JOIN preserves the first reached binding, pair or extent error");
    }
    auto old = take(paged.begin_transaction());
    take(paged.execute("INSERT INTO paged_right VALUES (4, -1, 1)"));
    verify(old, full);
    verify(old, lateral);
    verify(old, nested);
    take(memory.execute("INSERT INTO paged_right VALUES (4, -1, 1)"));
    verify(paged, full);
    verify(paged, lateral);
    verify(paged, nested);
}

/// Match the ordinary primary-probe prefix when a nested query nearly exhausts the work budget.
void paged_unordered_primary_work(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "paged-primary-work.gsdb";
    const auto options = DatabaseOptions{.max_workers = 1};
    constexpr std::size_t wide_rows = 316;
    constexpr std::size_t extra_rows = 192;
    const auto seed = [&](const Database& database) {
        take(database.execute("CREATE TABLE primary_work_items (id BIGINT PRIMARY KEY)"));
        take(database.execute("CREATE TABLE primary_work_text (key_value TEXT PRIMARY KEY)"));
        take(database.execute("CREATE TABLE primary_work_wide (a BIGINT NOT NULL, b BIGINT NOT NULL, "
                              "c BIGINT NOT NULL, d BIGINT NOT NULL, e BIGINT NOT NULL)"));
        take(database.execute("CREATE TABLE primary_work_extra (id BIGINT NOT NULL)"));
        std::string source = "INSERT INTO primary_work_items VALUES (511)";
        for (auto key = 510; key >= 0; --key) {
            source += ",(" + std::to_string(key) + ")";
        }
        take(database.execute(source));
        take(database.execute("DELETE FROM primary_work_items WHERE id = 510"));
        take(database.execute("INSERT INTO primary_work_text VALUES ('z'), ('a'), ('m'), ('b')"));
        take(database.execute("DELETE FROM primary_work_text WHERE key_value = 'a'"));

        std::string wide = "INSERT INTO primary_work_wide VALUES (1,2,3,4,5)";
        for (std::size_t row = 1; row < wide_rows; ++row) {
            wide += ",(1,2,3,4,5)";
        }
        take(database.execute(wide));
        std::string extra = "INSERT INTO primary_work_extra VALUES (1)";
        for (std::size_t row = 1; row < extra_rows; ++row) {
            extra += ",(1)";
        }
        take(database.execute(extra));
    };
    const auto memory = take(Database::open(":memory:", options));
    seed(memory);
    {
        const auto durable = take(Database::open(path, options));
        seed(durable);
    }
    const auto paged = take(Database::open(path, options));
    constexpr std::string_view wide_count =
        "(SELECT COUNT(*) FROM primary_work_wide a CROSS JOIN primary_work_wide b) + ";
    std::string sql = "SELECT ";
    for (std::size_t count = 0; count < 9; ++count) {
        sql += wide_count;
    }
    sql += "(SELECT COUNT(*) FROM primary_work_extra a CROSS JOIN primary_work_extra b) "
           "FROM primary_work_items WHERE id = ? FETCH FIRST ROW ONLY";
    const std::array<Value, 1> early{std::int64_t{509}};
    const std::array<Value, 1> late{std::int64_t{0}};
    const std::array<Value, 1> miss{std::int64_t{510}};
    constexpr auto expected = static_cast<std::int64_t>(9 * wide_rows * wide_rows + extra_rows * extra_rows);
    for (const auto* owner : {&memory, &paged}) {
        const auto hit = take(owner->query(sql, early));
        require(hit.rows.size() == 1 && hit.rows.front().values == std::vector<Value>{expected},
                "unordered primary hit debits only its checked live prefix across a row identity gap");
        const auto rejected = owner->query(sql, late);
        require(!rejected && rejected.error().code == ErrorCode::limit &&
                    rejected.error().message == "statement exceeds 10 million execution steps",
                "a later primary hit keeps the original nested-query work rejection");
        require(take(owner->query(sql, miss)).rows.empty(), "a deleted primary key is an exact miss");
        const auto text = take(owner->query("SELECT key_value, (SELECT COUNT(*) FROM primary_work_extra) "
                                            "FROM primary_work_text WHERE 'm' = key_value"));
        require(text.rows.size() == 1 &&
                    text.rows.front().values ==
                        std::vector<Value>{std::string{"m"}, static_cast<std::int64_t>(extra_rows)},
                "typed unordered TEXT probes resolve the staged row through the same live identity owner");
    }
}

/// Compare cold cursor results and first diagnostics against resident SQL evaluation.
void paged_select_scalar_parity(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "paged-select-scalar.gsdb";
    const std::string overflow(9000, 'x');
    const std::array<Value, 1> payload{overflow};
    const auto seed = [&](Database& database) {
        take(database.execute("CREATE TABLE paged_scalar "
                              "(id BIGINT PRIMARY KEY, n BIGINT, hint TEXT, flag BOOLEAN NOT NULL)"));
        take(
            database.execute("INSERT INTO paged_scalar VALUES (1, NULL, ?, TRUE), (-2, 20, 'middle', FALSE), "
                             "(3, 30, 'removed', TRUE), (4, 40, 'last', TRUE)",
                             std::span<const Value>{payload}));
        require(take(database.execute("DELETE FROM paged_scalar WHERE id = 3")).affected_rows == 1,
                "delete creates a gap before the last live identity");
        take(database.execute("CREATE TABLE paged_groups (tag TEXT, n BIGINT, score REAL)"));
        take(database.execute("INSERT INTO paged_groups VALUES (NULL, 1, -0.0), ('earlier', -2, 1.0), "
                              "(NULL, 1, 0.0), ('later', 1, NULL), ('earlier', -2, 1.0)"));
        take(database.execute("CREATE TABLE paged_text_predicate (a TEXT NOT NULL, id BIGINT PRIMARY KEY, "
                              "b TEXT NOT NULL) STORAGE HYBRID"));
        const std::array<Value, 3> text_values{std::string{"a\0\xff", 3}, overflow, std::string{"\xff", 1}};
        take(database.execute("INSERT INTO paged_text_predicate VALUES (?,1,'match'), (?,2,'match'), "
                              "('ordinary',3,?)",
                              text_values));
    };
    auto memory = take(Database::open(":memory:"));
    seed(memory);
    {
        auto durable = take(Database::open(path));
        seed(durable);
    }
    const auto paged = take(Database::open(path));
    const auto compare = [&](std::string_view query, std::span<const Value> parameters = {}) {
        const auto expected = take(memory.query(query, parameters));
        const auto actual = take(paged.query(query, parameters));
        require(actual.columns == expected.columns &&
                    std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
                "cold SELECT preserves exact labels, encounter order and typed values");
    };
    compare("SELECT p.id, p.n + 2 AS shifted, p.hint FROM paged_scalar AS p WHERE p.flag "
            "OFFSET 1 ROW FETCH FIRST 1 ROW ONLY");
    constexpr auto scalar = "SELECT p.id, CASE WHEN p.n IS NULL THEN p.id + ? ELSE p.n - p.id END "
                            "AS computed, p.id + p.id AS repeated FROM paged_scalar AS p "
                            "WHERE p.flag OR p.id + p.n > ? ORDER BY p.id";
    const std::array<Value, 2> scalar_first{std::int64_t{5}, std::int64_t{100}};
    const std::array<Value, 2> scalar_next{std::int64_t{8}, std::int64_t{0}};
    const std::vector<Row> scalar_first_rows{{{std::int64_t{1}, std::int64_t{6}, std::int64_t{2}}},
                                             {{std::int64_t{4}, std::int64_t{36}, std::int64_t{8}}}};
    const std::vector<Row> scalar_next_rows{{{std::int64_t{-2}, std::int64_t{22}, std::int64_t{-4}}},
                                            {{std::int64_t{1}, std::int64_t{9}, std::int64_t{2}}},
                                            {{std::int64_t{4}, std::int64_t{36}, std::int64_t{8}}}};
    for (const auto* owner : std::array<const Database*, 2>{&memory, &paged}) {
        const auto first = take(owner->query(scalar, scalar_first));
        const auto next = take(owner->query(scalar, scalar_next));
        require(std::ranges::equal(first.rows, scalar_first_rows, {}, &Row::values, &Row::values) &&
                    std::ranges::equal(next.rows, scalar_next_rows, {}, &Row::values, &Row::values),
                "private bound leaves preserve repeated ordinals, computed CASE and each parameter binding");
    }
    auto scalar_pages = take(paged.query_pages(scalar, scalar_next));
    const auto scalar_page = take(scalar_pages.next());
    require(scalar_page &&
                std::ranges::equal(*scalar_page, scalar_next_rows, {}, &Row::values, &Row::values) &&
                !take(scalar_pages.next()),
            "bound scalar roots execute through the completed paged result owner");
    compare("SELECT id, n, hint FROM paged_scalar WHERE n IS NULL");
    compare("SELECT n, hint FROM paged_scalar WHERE id = -2");
    compare("SELECT n FROM paged_scalar WHERE id = 3");
    compare("SELECT COUNT(*) AS live FROM paged_scalar");
    compare("SELECT COUNT(*) FROM paged_scalar OFFSET 1 ROW");
    compare("SELECT COUNT(*) FROM paged_scalar FETCH FIRST 0 ROWS ONLY");
    compare("SELECT 1 / (id - 1) FROM paged_scalar FETCH FIRST 0 ROWS ONLY");
    const std::array<Value, 1> lower{std::int64_t{21}};
    compare("SELECT COUNT(*) FROM paged_scalar WHERE n >= ?", lower);
    compare("SELECT id AS ordered_id, n, hint FROM paged_scalar ORDER BY hint DESC NULLS LAST, ordered_id "
            "OFFSET 1 ROW FETCH FIRST 1 ROW ONLY");
    compare("SELECT DISTINCT flag FROM paged_scalar OFFSET 1 ROW FETCH FIRST ROW ONLY");
    compare("SELECT DISTINCT flag AS marker FROM paged_scalar ORDER BY marker DESC");
    compare("SELECT COUNT(n), COUNT(flag), COUNT(*), SUM(n), MIN(hint), MAX(hint) FROM paged_scalar");
    compare("SELECT COUNT(n), COUNT(flag), SUM(n), MIN(hint), MAX(hint) FROM paged_scalar "
            "WHERE n IS NULL OR id < 4 HAVING COUNT(*) = 2");
    compare("SELECT COUNT(n), SUM(n), MIN(hint), MAX(hint) FROM paged_scalar WHERE id > 90");
    compare("SELECT DISTINCT MIN(hint) AS label FROM paged_scalar ORDER BY label OFFSET 1 ROW");
    compare("SELECT id, ROW_NUMBER() OVER () + ROW_NUMBER() OVER () AS rn FROM paged_scalar WHERE flag "
            "ORDER BY rn DESC FETCH FIRST ROW ONLY");
    compare("SELECT id, ROW_NUMBER() OVER () AS rn FROM paged_scalar OFFSET 1 ROW FETCH FIRST ROW ONLY");
    compare("SELECT COUNT(*) + ROW_NUMBER() OVER () FROM paged_scalar HAVING COUNT(*) > 0");
    compare("SELECT g.tag, g.n, COUNT(*) AS frequency FROM paged_groups g WHERE g.n != 0 "
            "GROUP BY g.tag, g.n HAVING COUNT(*) > 1 ORDER BY g.n DESC FETCH FIRST ROW ONLY");
    compare("SELECT DISTINCT COUNT(*) AS frequency FROM paged_groups GROUP BY tag "
            "OFFSET 1 ROW FETCH FIRST ROW ONLY");
    compare("SELECT n + COUNT(*) FROM paged_groups GROUP BY n HAVING COUNT(*) > 1");
    compare("SELECT n, COUNT(*) FROM paged_groups WHERE n > 91 GROUP BY n");
    compare("SELECT hint, COUNT(*) FROM paged_scalar GROUP BY hint ORDER BY hint");
    const std::array<Value, 1> binary{std::string{"a\0\xff", 3}};
    compare("SELECT a,id,b FROM paged_text_predicate WHERE a = ?", binary);
    compare("SELECT b,a,id,b FROM paged_text_predicate WHERE 'match' = b ORDER BY id");
    compare("SELECT DISTINCT b FROM paged_text_predicate WHERE b <> 'match'");
    compare("SELECT a,id,b FROM paged_text_predicate WHERE b LIKE 'm%' FETCH FIRST 2 ROWS ONLY");
    compare("SELECT id FROM paged_text_predicate WHERE b SIMILAR TO 'm%' FETCH FIRST ROW ONLY");
    compare("SELECT id FROM paged_scalar WHERE hint LIKE 'x%'");
    const auto paged_sql = "SELECT b,a,id,b FROM paged_text_predicate WHERE b = 'match' ORDER BY id";
    auto text_pages = take(paged.query_pages(paged_sql));
    const auto expected_text = take(memory.query(paged_sql));
    const auto text_page = take(text_pages.next());
    require(text_page && std::ranges::equal(*text_page, expected_text.rows, {}, &Row::values, &Row::values) &&
                !take(text_pages.next()),
            "paged TEXT output owns repeated columns and the ordinary overflow fallback");
    const auto zero = take(paged.query("SELECT score, COUNT(*) FROM paged_groups GROUP BY score"));
    require(zero.rows.size() == 3 && std::signbit(std::get<double>(zero.rows[1].values[0])) &&
                std::get<std::int64_t>(zero.rows[1].values[1]) == 2,
            "equal signed zero keys keep the exact first representation");
    const auto rejected_equal = [&](std::string_view query, std::span<const Value> parameters = {}) {
        const auto expected = memory.query(query, parameters);
        const auto actual = paged.query(query, parameters);
        require(!expected && !actual && actual.error().code == expected.error().code &&
                    actual.error().message == expected.error().message,
                "cold SELECT preserves the first ordinary diagnostic");
    };
    rejected_equal("SELECT 1 / (id - 1) FROM paged_scalar FETCH FIRST ROW ONLY");
    rejected_equal("SELECT CASE WHEN id = 1 THEN id ELSE 1 / (id - 4) END, 1 / (id - 1) "
                   "FROM paged_scalar WHERE flag OR id + n > 0");
    rejected_equal("SELECT id, 1 / (id - 4) FROM paged_scalar ORDER BY id FETCH FIRST ROW ONLY");
    rejected_equal("SELECT SUM(9223372036854775807 + id) FROM paged_scalar WHERE 1 / (id - 4) >= 0");
    rejected_equal("SELECT COUNT(*) + SUM(1 / (id - 4)) FROM paged_scalar");
    rejected_equal(
        "SELECT ROW_NUMBER() OVER () FROM paged_scalar WHERE 1 / (id - 4) = 0 FETCH FIRST ROW ONLY");
    rejected_equal("SELECT COUNT(*) / (n - 1) FROM paged_groups WHERE 1 / (n + 2) = 0 GROUP BY n");
    rejected_equal("SELECT missing FROM paged_scalar FETCH FIRST 0 ROWS ONLY");
    rejected_equal("SELECT id FROM paged_text_predicate WHERE b LIKE 'm%'");
    rejected_equal("SELECT id FROM paged_text_predicate WHERE b NOT LIKE 'm%'");
    rejected_equal("SELECT 1 / (id - 1) FROM paged_text_predicate WHERE b LIKE 'm%'");
    const std::array<Value, 2> invalid_pattern{std::string{"x\\"}, std::string{"\\"}};
    rejected_equal("SELECT id FROM paged_text_predicate WHERE b LIKE ? ESCAPE ?", invalid_pattern);
    const std::array<Value, 1> invalid{std::numeric_limits<double>::quiet_NaN()};
    rejected_equal("SELECT ? FROM missing_table", invalid);

    auto wide = take(Database::open(":memory:", {.max_workers = 1}));
    constexpr std::size_t wide_columns = 257;
    std::string wide_schema = "CREATE TABLE wide_scalar (";
    std::string wide_values = "INSERT INTO wide_scalar VALUES (";
    for (std::size_t column = 0; column < wide_columns; ++column) {
        if (column != 0) {
            wide_schema += ',';
            wide_values += ',';
        }
        wide_schema += "c" + std::to_string(column) + " BIGINT NOT NULL";
        wide_values += std::to_string(column);
    }
    take(wide.execute(wide_schema + ')'));
    take(wide.execute(wide_values + ')'));
    const auto wide_bound =
        take(wide.query("SELECT c256 - c0 + c256 FROM wide_scalar WHERE c256 + c0 = 256"));
    require(wide_bound.rows.size() == 1 &&
                wide_bound.rows.front().values == std::vector<Value>{std::int64_t{512}},
            "bound scalar leaves retain the exact wide-schema ordinal");
    constexpr std::size_t fallback_projections = 2049; // Two references each exceed the optional binding cap.
    std::string fallback = "SELECT c0+c256";
    for (std::size_t column = 1; column < fallback_projections; ++column) {
        fallback += ",c0+c256";
    }
    const auto wide_fallback = take(wide.query(fallback + " FROM wide_scalar"));
    require(wide_fallback.rows.size() == 1 && wide_fallback.rows.front().values ==
                                                  std::vector<Value>(fallback_projections, std::int64_t{256}),
            "declined scalar lowering retains the complete ordinary projection sequence");
}

/// Compare keyless append failures after spilling rows and prove that the private suffix is discarded.
void paged_insert_diagnostics(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "paged-insert-diagnostics.gsdb";
    const auto memory = take(Database::open(":memory:"));
    const auto durable = take(Database::open(path));
    for (const auto* owner : {&memory, &durable}) {
        take(owner->execute("CREATE TABLE z_values (id BIGINT, amount DECIMAL(8,3))"));
        take(owner->execute("CREATE TABLE a_values (id BIGINT NOT NULL, body VARCHAR(100000))"));
        take(owner->execute("INSERT INTO a_values VALUES (0, 'old')"));
        take(owner->execute("INSERT INTO z_values VALUES (9, -12)"));
    }
    const auto before = std::filesystem::file_size(path);
    const auto compare_error = [&](std::string_view sql, std::span<const Value> parameters = {}) {
        const auto expected = memory.execute(sql, parameters);
        const auto observed = durable.execute(sql, parameters);
        require(!expected && !observed && expected.error().code == observed.error().code &&
                    expected.error().message == observed.error().message,
                "the admitted paged INSERT preserves the ordinary first logical failure");
        require(std::filesystem::file_size(path) == before,
                "rejected typed input leaves the committed file extent unchanged");
    };
    const Value long_text{std::string(66'000, 'x')};
    const std::array parameters{long_text, long_text, long_text, long_text, Value{true}};
    compare_error("INSERT INTO a_values VALUES (1, ?), (2, ?), (3, ?), (1 / 0, ?)", parameters);
    compare_error("INSERT INTO a_values VALUES (1, ?), (2, ?), (3, ?), (4, ?)", parameters);
    compare_error("INSERT INTO a_values VALUES (NULL, 'missing')");
    compare_error("INSERT INTO a_values (id, id) VALUES (1, 2)");
    compare_error("INSERT INTO missing VALUES (1)");
    for (const auto* owner : {&memory, &durable}) {
        take(owner->execute("UPDATE a_values SET id = 1 WHERE id = 0"));
        take(owner->execute("INSERT INTO z_values (amount, id) VALUES (3, 10), (NULL, 11)"));
        take(owner->execute("INSERT INTO a_values (id) VALUES (2)"));
    }
    for (const auto query :
         {"SELECT id, body FROM a_values ORDER BY id", "SELECT id, amount FROM z_values ORDER BY id"}) {
        const auto expected = take(memory.query(query));
        const auto observed = take(durable.query(query));
        require(std::ranges::equal(expected.rows, observed.rows, {}, &Row::values, &Row::values),
                "rejected staging and a different publication preserve exact later typed appends");
    }
}

/// A durable schema publication keeps older names and descriptors bound to their original epoch.
void paged_create_keeps_existing_tables(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "paged-create.gsdb";
    const auto inspect = [&] {
        const auto file = take(storage::paged::File::open(path));
        return take(detail::read_paged_catalog_metadata(*file));
    };
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE z_existing (id BIGINT NOT NULL)"));
        take(db.execute("INSERT INTO z_existing VALUES (1), (2)"));
    }
    const auto original = inspect();
    {
        const auto db = take(Database::open(path));
        auto pinned = take(db.begin_transaction());
        const auto extent = std::filesystem::file_size(path);
        const auto duplicate = db.execute("CREATE TABLE z_existing (id BIGINT)", 7);
        const auto excess = db.execute("CREATE TABLE rejected (id BIGINT)", 7);
        require(!duplicate && duplicate.error().code == ErrorCode::constraint &&
                    duplicate.error().message == "table already exists" && !excess &&
                    excess.error().message == "SQL parameter count mismatch" &&
                    std::filesystem::file_size(path) == extent,
                "private CREATE failures preserve the first diagnostic and keep the catalog unchanged");
        take(db.execute("CREATE TABLE a_compound (id BIGINT, part BIGINT, PRIMARY KEY (id, part))"));
        const auto absent = pinned.query("SELECT id FROM a_compound");
        require(!absent && absent.error().code == ErrorCode::invalid_argument &&
                    take(pinned.query("SELECT id FROM z_existing")).rows.size() == 2 &&
                    take(db.query("SELECT id FROM a_compound")).rows.empty(),
                "paged CREATE adds the new table only to the acknowledged snapshot");
    }
    const auto created = inspect();
    require(created.tables.size() == 2 && created.tables.front().name == "a_compound" &&
                created.tables.front().table_id == original.table_id_high_water + 1 &&
                created.table_id_high_water == created.tables.front().table_id &&
                created.tables.back().descriptor == original.tables.front().descriptor &&
                created.tables.back().table == original.tables.front().table,
            "one paged CREATE issues exactly one TableId and retains the other table's exact descriptor");
    const auto reopened = take(Database::open(path));
    take(reopened.execute("INSERT INTO a_compound VALUES (1, 0), (1, 1)"));
    const auto repeated = reopened.execute("INSERT INTO a_compound VALUES (1, 0)");
    require(!repeated && repeated.error().code == ErrorCode::constraint &&
                take(reopened.query("SELECT id FROM z_existing")).rows.size() == 2,
            "paged CREATE reopens with its admitted compound key and unchanged data");
}

/// Force native commit staging and private sorted payload paging across TEXT overflow records.
void paged_sort_payload_parity(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::size_t row_count = 24;
    constexpr std::size_t text_bytes = 192 * 1024;
    const auto path = scratch.path() / "paged-sort-payload.gsdb";
    const auto seed = [&](const Database& database) {
        take(database.execute("CREATE TABLE staging_marker (v BIGINT)"));
        take(database.execute("CREATE TABLE payloads (id BIGINT, sort_key TEXT, body TEXT, b BOOLEAN, "
                              "d DATE, stamp TIMESTAMP, n DECIMAL(8,3), t TIME, tz TIME WITH TIME ZONE, "
                              "sz TIMESTAMP WITH TIME ZONE, ym INTERVAL YEAR TO MONTH, "
                              "dt INTERVAL DAY TO SECOND, r REAL)"));
        std::string sql = "INSERT INTO payloads VALUES ";
        std::vector<Value> values;
        std::string body(text_bytes, 'x');
        body[17] = '\0';
        for (std::size_t row = 0; row < row_count; ++row) {
            if (row != 0) {
                sql += ", ";
            }
            sql += "(?, ?, ?, FALSE, DATE '1999-02-04', TIMESTAMP '2000-12-01 09:00:30.3', "
                   "CAST('-2.100' AS DECIMAL(8,3)), TIME '05:40:00', TIME '05:00:00+02:00', "
                   "TIMESTAMP '2001-01-01 05:00:00+02:00', "
                   "INTERVAL '1-8' YEAR TO MONTH, INTERVAL '1 01:10:50.40' DAY TO SECOND, -0.0)";
            values.emplace_back(static_cast<std::int64_t>(row));
            values.emplace_back(row % 3 == 0 ? Value{} : Value{row % 2 == 0 ? "beta" : "alpha"});
            body.front() = static_cast<char>('a' + row);
            values.emplace_back(body);
        }
        require(take(database.execute(sql, values)).affected_rows == row_count,
                "wide fixture crosses the private catalog staging threshold");
    };
    const auto memory = take(Database::open(":memory:"));
    seed(memory);
    {
        const auto writer = take(Database::open(path));
        seed(writer);
    }
    const auto paged = take(Database::open(path));
    const auto query = "SELECT * FROM payloads ORDER BY sort_key DESC NULLS FIRST, sort_key ASC "
                       "OFFSET 2 ROWS FETCH FIRST 7 ROWS ONLY";
    const auto expected = take(memory.query(query));
    const auto actual = take(paged.query(query));
    require(actual.columns == expected.columns && actual.rows.size() == 7 &&
                std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
            "paged sort preserves exact typed payloads and encounter order of tied keys");
    require(std::get<std::string>(actual.rows.front().values[2])[17] == '\0' &&
                std::get<Decimal>(actual.rows.front().values[6]).scale() == 3 &&
                std::signbit(std::get<double>(actual.rows.front().values[12])),
            "SQL scratch preserves binary TEXT, DECIMAL scale and REAL bits");
    require(take(paged.query("SELECT * FROM payloads ORDER BY sort_key OFFSET 50 ROWS")).rows.empty(),
            "no payload is returned when the requested window lies beyond the sorted input");
    const auto compare = [&](std::string_view sql, std::span<const Value> parameters = {}) {
        const auto first = take(memory.query(sql, parameters));
        const auto second = take(paged.query(sql, parameters));
        require(first.columns == second.columns &&
                    std::ranges::equal(first.rows, second.rows, {}, &Row::values, &Row::values),
                "paged comparison keys and DISTINCT preserve typed window results");
    };
    constexpr auto identity_stream = "SELECT * FROM payloads OFFSET 1 ROW FETCH FIRST 4 ROWS ONLY";
    compare(identity_stream);
    constexpr auto identity_order = "SELECT * FROM payloads ORDER BY sort_key DESC NULLS FIRST, sort_key ASC";
    {
        const auto complete_order = take(paged.query(identity_order));
        const auto ordinary_order = take(memory.query(identity_order));
        require(
            complete_order.columns == ordinary_order.columns &&
                std::ranges::equal(complete_order.rows, ordinary_order.rows, {}, &Row::values, &Row::values),
            "complete owning ordering preserves every typed row and the tie permutation across large TEXT");
        auto ordered_pages = take(paged.query_pages(identity_order));
        require(std::ranges::equal(ordered_pages.columns(), complete_order.columns),
                "the paged fallback retains the same complete order labels");
        std::size_t visited = 0;
        std::size_t batches = 0;
        while (const auto next = take(ordered_pages.next())) {
            for (const auto& row : *next) {
                require(visited < complete_order.rows.size() &&
                            row.values == complete_order.rows[visited++].values,
                        "the page owner preserves the same comparison schedule and exact payloads");
            }
            ++batches;
        }
        require(visited == row_count && batches > 1, "the paged result keeps all rows in bounded batches");
    }
    const std::array<Value, 1> extra{std::int64_t{0}};
    const auto rejected_identity = memory.query(identity_stream, extra);
    const auto rejected_identity_pages = paged.query_pages(identity_stream, extra);
    require(!rejected_identity && !rejected_identity_pages &&
                rejected_identity.error().code == rejected_identity_pages.error().code &&
                rejected_identity.error().message == rejected_identity_pages.error().message,
            "identity projection preserves final parameter rejection and exposes no page reader");
    compare("SELECT body FROM payloads ORDER BY body DESC OFFSET 3 ROWS FETCH FIRST 2 ROWS ONLY");
    compare("SELECT DISTINCT body FROM payloads OFFSET 21 ROWS FETCH FIRST 2 ROWS ONLY");
    compare("SELECT DISTINCT sort_key, body FROM payloads ORDER BY sort_key NULLS LAST, body DESC "
            "OFFSET 1 ROW FETCH FIRST 4 ROWS ONLY");
    compare("SELECT body, COUNT(*) FROM payloads GROUP BY body ORDER BY body FETCH FIRST 3 ROWS ONLY");
    compare("SELECT sort_key, body, COUNT(*) FROM payloads GROUP BY sort_key, body "
            "ORDER BY sort_key NULLS FIRST, body DESC FETCH FIRST 3 ROWS ONLY");
    std::string duplicate(text_bytes, 'x');
    duplicate.front() = 'a';
    duplicate[17] = '\0';
    const std::array<Value, 1> bind{std::move(duplicate)};
    compare("SELECT DISTINCT CASE WHEN id = 23 THEN ? ELSE body END AS payload FROM payloads "
            "ORDER BY payload DESC FETCH FIRST ROW ONLY",
            bind);
    const auto failing = "SELECT id, sort_key, body, 1 / (id - 23) FROM payloads "
                         "ORDER BY sort_key FETCH FIRST ROW ONLY";
    const auto first = memory.query(failing);
    const auto second = paged.query(failing);
    require(!first && !second && first.error().code == second.error().code &&
                first.error().message == second.error().message,
            "first SQL diagnostic survives after staging has already begun");

    auto transaction = take(paged.begin_transaction());
    auto pages = take(transaction.query_pages("SELECT body FROM payloads ORDER BY body"));
    auto identity_pages = take(transaction.query_pages(identity_stream));
    transaction.rollback();
    auto deletion = take(paged.execute_pages("DELETE FROM payloads WHERE id = 0"));
    require(deletion.affected_rows() == 1 && !take(deletion.next()),
            "paged execution acknowledges a mutation count and an empty stream");
    const auto full = take(memory.query("SELECT body FROM payloads ORDER BY body"));
    require(pages.columns().size() == 1 && pages.columns().front() == "body",
            "paged output owns its columns independently of the snapshot");
    std::size_t visited = 0;
    std::size_t batches = 0;
    while (const auto next = take(pages.next())) {
        require(!next->empty() && next->size() <= 10 && next->size() <= full.rows.size() - visited,
                "wide result is delivered in byte-bounded complete batches");
        for (const auto& row : *next) {
            require(row.values == full.rows[visited++].values,
                    "paged output keeps exact values and order after a later commit");
        }
        ++batches;
    }
    require(batches > 1 && visited == row_count && !take(pages.next()),
            "end of stream is repeatable and contains every retained row");
    const auto expected_identity = take(memory.query(identity_stream));
    require(std::ranges::equal(identity_pages.columns(), expected_identity.columns),
            "streaming full-row projection retains the original labels");
    std::size_t identity_visited = 0;
    while (const auto next = take(identity_pages.next())) {
        for (const auto& row : *next) {
            require(identity_visited < expected_identity.rows.size() &&
                        row.values == expected_identity.rows[identity_visited++].values,
                    "the transferred cursor rows retain their complete payload after snapshot release");
        }
    }
    require(identity_visited == expected_identity.rows.size(),
            "streaming ownership preserves OFFSET and FETCH across private output pages");
    auto writer = take(paged.begin_transaction());
    take(writer.execute("UPDATE payloads SET sort_key = 'private' WHERE id = 1"));
    auto private_pages = take(writer.query_pages("SELECT sort_key FROM payloads WHERE id = 1"));
    writer.rollback();
    const auto private_page = take(private_pages.next());
    require(private_page && private_page->size() == 1 &&
                std::get<std::string>(private_page->front().values.front()) == "private",
            "paged output owns the checked transaction's private result");
    require(!paged.query_pages(failing), "a statement error exposes no partially prepared page reader");
    auto memory_pages = take(memory.query_pages("SELECT id FROM payloads ORDER BY id FETCH FIRST ROW ONLY"));
    const auto memory_page = take(memory_pages.next());
    require(memory_page && memory_page->size() == 1 && !take(memory_pages.next()),
            "the memory-only owner also delivers bounded result pages");
}

/// Compare compact physical lanes across filtering, projected expressions, grouping and replay.
void paged_bigint_projection_parity(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "paged-bigint-projection.gsdb";
    const auto seed = [](const Database& database) {
        take(database.execute("CREATE TABLE projected_lanes "
                              "(id BIGINT PRIMARY KEY, n BIGINT NOT NULL, filter_key BIGINT NOT NULL, "
                              "untouched BIGINT NOT NULL) STORAGE COLUMN"));
        take(database.execute("CREATE TABLE projected_empty (a BIGINT NOT NULL, b BIGINT NOT NULL) "
                              "STORAGE COLUMN"));
        take(database.execute("CREATE TABLE row_lanes (id BIGINT PRIMARY KEY, n BIGINT NOT NULL, "
                              "filter_key BIGINT NOT NULL, unused BIGINT NOT NULL) STORAGE ROW"));
        seed_paged_operator_rows(
            database, "INSERT INTO row_lanes VALUES ", 128, [](std::string& sql, std::int64_t row) {
                sql += '(' + std::to_string(row + 1) + ',' + std::to_string(row % 7 - 3) + ',' +
                       std::to_string(row % 5) + ',' + (row % 2 == 0 ? "9223372036854775807" : "1") + ')';
            });
        take(database.execute(
            "INSERT INTO projected_lanes VALUES (1, 9, -1, 9223372036854775807), (2, 7, 3, 71), "
            "(3, 7, 4, -71), (4, 9, 0, 44)"));
        success(database.consolidate());
        take(database.execute("UPDATE projected_lanes SET n = 9 WHERE id = 2"));
    };
    const auto memory = take(Database::open(":memory:"));
    seed(memory);
    {
        const auto durable = take(Database::open(path));
        seed(durable);
    }
    const auto paged = take(Database::open(path));
    const auto verify = [&](std::string_view sql, std::span<const Value> parameters = {}) {
        const auto expected = take(memory.query(sql, parameters));
        const auto actual = take(paged.query(sql, parameters));
        require(actual.columns == expected.columns &&
                    std::ranges::equal(actual.rows, expected.rows, {}, &Row::values, &Row::values),
                "projected segment lanes preserve full-schema results across an updated row");
    };
    verify("SELECT n AS picked FROM projected_lanes WHERE filter_key >= 0 ORDER BY picked");
    verify("SELECT n + filter_key FROM projected_lanes WHERE filter_key > 0 FETCH FIRST ROW ONLY");
    verify(
        "SELECT n + filter_key AS picked, n FROM projected_lanes WHERE filter_key + n >= 9 ORDER BY picked");
    verify("SELECT n,id,n FROM row_lanes WHERE filter_key >= 3 OFFSET 2 ROWS FETCH FIRST 5 ROWS ONLY");
    verify("SELECT n AS picked,id,n AS repeated FROM row_lanes WHERE filter_key <= 1 ORDER BY picked,id");
    verify("SELECT n,id FROM row_lanes WHERE filter_key IS NULL");
    verify("SELECT n,id FROM row_lanes WHERE filter_key IS NOT NULL FETCH FIRST 3 ROWS ONLY");
    constexpr auto native_projection = "SELECT n AS picked,id,n AS repeated FROM row_lanes "
                                       "WHERE filter_key = 3 ORDER BY picked,id";
    auto native_pages = take(paged.query_pages(native_projection));
    const auto expected_native = take(memory.query(native_projection));
    const auto native_page = take(native_pages.next());
    require(
        native_page &&
            std::ranges::equal(*native_page, expected_native.rows, {}, &Row::values, &Row::values) &&
            !take(native_pages.next()),
        "the fused native predicate and direct projection transfer complete paged rows in ordinary order");
    verify("SELECT n FROM projected_lanes WHERE id = 2");
    verify("SELECT 42 FROM projected_lanes FETCH FIRST 2 ROWS ONLY");
    verify("SELECT COUNT(*) FROM projected_lanes");
    verify("SELECT SUM(n), MIN(filter_key), SUM(n + filter_key) FROM projected_lanes WHERE filter_key >= 0");
    verify("SELECT n + ROW_NUMBER() OVER () FROM projected_lanes WHERE filter_key > 0");
    verify("SELECT n, COUNT(*) FROM projected_lanes WHERE filter_key >= 0 GROUP BY n HAVING n > 7");
    constexpr auto grouped = "SELECT n AS bucket, COUNT(*) AS frequency FROM projected_lanes "
                             "GROUP BY n ORDER BY bucket DESC";
    verify(grouped);
    verify(grouped);
    const std::array<Value, 1> increment{std::int64_t{3}};
    verify("SELECT COUNT(*) + ? AS shifted, n FROM projected_lanes GROUP BY n ORDER BY shifted", increment);
    verify("SELECT filter_key, COUNT(*) FROM projected_lanes GROUP BY filter_key ORDER BY filter_key");
    verify(grouped);
    verify("SELECT a, COUNT(*) FROM projected_empty GROUP BY a ORDER BY a");
    verify("SELECT a, COUNT(*) FROM projected_empty GROUP BY a ORDER BY a");
    const auto unexpected_group_parameter = paged.query(grouped, increment);
    const auto ordinary_group_parameter = memory.query(grouped, increment);
    require(!unexpected_group_parameter && !ordinary_group_parameter &&
                unexpected_group_parameter.error().code == ordinary_group_parameter.error().code &&
                unexpected_group_parameter.error().message == ordinary_group_parameter.error().message,
            "completed grouping preserves exact parameter admission");
    auto grouped_pages = take(paged.query_pages(grouped));
    const auto expected_groups = take(memory.query(grouped));
    const auto retained_groups = take(grouped_pages.next());
    require(retained_groups &&
                std::ranges::equal(*retained_groups, expected_groups.rows, {}, &Row::values, &Row::values) &&
                std::ranges::equal(grouped_pages.columns(), expected_groups.columns) &&
                !take(grouped_pages.next()),
            "a completed grouping stages independent ordered query pages");
    verify("SELECT SUM(n) FROM projected_lanes WHERE filter_key > 100");
    constexpr auto filtered_sum = "SELECT SUM(n) FROM projected_lanes WHERE n >= ?";
    const std::array<Value, 1> nine{std::int64_t{9}};
    const std::array<Value, 1> seven{std::int64_t{7}};
    const std::array<Value, 1> none{std::int64_t{10}};
    const std::array<Value, 1> absent{Value{}};
    verify(filtered_sum, nine);
    verify(filtered_sum, nine);
    verify("SELECT SUM(n) AS total FROM projected_lanes WHERE ? <= n", nine);
    verify(filtered_sum, seven);
    verify(filtered_sum, none);
    verify(filtered_sum, none);
    verify(filtered_sum, absent);
    verify(filtered_sum, absent);
    verify("SELECT SUM(n) FROM projected_lanes WHERE n > ?", nine);
    verify("SELECT SUM(n) FROM projected_lanes WHERE n >= ? FETCH FIRST 0 ROWS ONLY", nine);
    verify(filtered_sum, nine);
    auto pages = take(paged.query_pages(filtered_sum, nine));
    const auto old_rows = take(pages.next());
    require(old_rows && old_rows->size() == 1 &&
                old_rows->front().values == std::vector<Value>{std::int64_t{27}},
            "completed filtered SUM owns its paged result");
    require(!take(pages.next()), "completed filtered SUM emits precisely one row");
    const std::array<Value, 2> extra{nine.front(), std::int64_t{0}};
    const auto rejected_extra = paged.query(filtered_sum, extra);
    const auto expected_extra = memory.query(filtered_sum, extra);
    require(!rejected_extra && !expected_extra &&
                rejected_extra.error().code == expected_extra.error().code &&
                rejected_extra.error().message == expected_extra.error().message,
            "completed filtered SUM retains the ordinary final parameter check");
    const auto check_rejection = [&](std::string_view sql, std::string_view diagnostic) {
        const auto expected = memory.query(sql);
        const auto actual = paged.query(sql);
        require(!expected && !actual && expected.error().code == actual.error().code &&
                    expected.error().offset == actual.error().offset &&
                    expected.error().message == actual.error().message &&
                    actual.error().message == diagnostic,
                "direct compact SUM preserves the first ordinary diagnostic");
    };
    check_rejection("SELECT SUM(untouched) FROM projected_lanes WHERE id <> 4", "BIGINT overflow");
    check_rejection("SELECT SUM(untouched) FROM projected_lanes WHERE 1 / (id - 4) <= 0",
                    "invalid BIGINT division");
    check_rejection("SELECT SUM(untouched) FROM projected_lanes WHERE untouched >= 0", "BIGINT overflow");
    check_rejection("SELECT SUM(untouched) FROM projected_lanes WHERE untouched >= 0", "BIGINT overflow");
    check_rejection("SELECT SUM(untouched) FROM projected_lanes WHERE untouched <> 44", "BIGINT overflow");
    check_rejection("SELECT COUNT(*) / (n - 9) FROM projected_lanes GROUP BY n", "invalid BIGINT division");

    auto predecessor = take(paged.begin_transaction());
    const auto predecessor_result = take(predecessor.query(filtered_sum, nine));
    const auto predecessor_groups = take(predecessor.query(grouped));
    take(paged.execute("UPDATE projected_lanes SET n = 8 WHERE id = 1"));
    take(memory.execute("UPDATE projected_lanes SET n = 8 WHERE id = 1"));
    verify(filtered_sum, nine);
    verify(filtered_sum, nine);
    verify(grouped);
    verify(grouped);
    const auto pinned = take(predecessor.query(filtered_sum, nine));
    require(std::ranges::equal(pinned.rows, predecessor_result.rows, {}, &Row::values, &Row::values) &&
                pinned.rows.front().values == old_rows->front().values,
            "completed filtered SUM is scoped to the pinned source epoch");
    const auto pinned_groups = take(predecessor.query(grouped));
    require(std::ranges::equal(pinned_groups.rows, predecessor_groups.rows, {}, &Row::values, &Row::values),
            "completed grouping is scoped to its pinned epoch and original grouping lane");
}

/// Verify first-call direct SUM against ordinary replay across spilled and sparse membership pages.
void paged_filtered_sum_replay_parity(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::int64_t rows = 75'000;
    const auto database =
        take(Database::open(scratch.path() / "paged-filtered-sum-replay.gsdb", {.max_workers = 1}));
    take(database.execute("CREATE TABLE summed_rows (n BIGINT NOT NULL, payload BIGINT NOT NULL) "
                          "STORAGE COLUMN"));
    const auto cell = [](std::int64_t row) { return row % 10'000 == 5 ? 500 : row % 17 - 8; };
    seed_paged_operator_rows(database, "INSERT INTO summed_rows VALUES ", rows,
                             [&](std::string& insert, std::int64_t row) {
                                 insert += '(' + std::to_string(cell(row)) + ',' + std::to_string(row) + ')';
                             });
    constexpr std::string_view direct = "SELECT SUM(n) AS total FROM summed_rows WHERE n >= ?";
    constexpr std::string_view ordinary = "SELECT SUM(n) + 0 AS total FROM summed_rows WHERE n >= ?";
    const auto verify = [&](std::int64_t bound, std::optional<std::int64_t> tail) {
        std::int64_t expected = 0;
        for (std::int64_t row = 0; row < rows; ++row) {
            if (const auto value = cell(row); value >= bound) {
                expected += value;
            }
        }
        if (tail && *tail >= bound) {
            expected += *tail;
        }
        const std::array<Value, 1> parameters{bound};
        const auto actual = take(database.query(direct, parameters));
        const auto replay = take(database.query(ordinary, parameters));
        require(
            actual.columns == replay.columns && actual.rows.size() == 1 && replay.rows.size() == 1 &&
                actual.rows.front().values == std::vector<Value>{expected} &&
                actual.rows.front().values == replay.rows.front().values,
            "the first filtered SUM preserves ordinary signed fold order across private membership pages");
    };
    verify(-3, std::nullopt);
    verify(500, std::nullopt);
    success(database.consolidate());
    verify(-3, std::nullopt);
    verify(500, std::nullopt);
    take(database.execute("INSERT INTO summed_rows VALUES (500, 75000)"));
    verify(500, 500);
}

/// A terminal COUNT(*) settles the ordinary JOIN guards without retaining cells.
void count_join_cardinality() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE count_left (k BIGINT NOT NULL)"));
    take(database.execute("CREATE TABLE count_right (k BIGINT NOT NULL, v BIGINT NOT NULL)"));
    take(database.execute("CREATE TABLE count_empty (k BIGINT NOT NULL)"));
    take(database.execute("INSERT INTO count_left VALUES (1), (1), (2)"));
    take(database.execute("INSERT INTO count_right VALUES (1, 8), (2, 9), (1, 7), (3, 10)"));

    const auto compare = [&](std::string_view relation, std::int64_t expected) {
        const auto count = take(database.query("SELECT COUNT(*) FROM " + std::string{relation}));
        const auto materialized = take(database.query("SELECT COUNT(*) + 0 FROM " + std::string{relation}));
        require(count.rows.size() == 1 && count.rows.front().values == std::vector<Value>{expected} &&
                    std::ranges::equal(count.rows, materialized.rows, {}, &Row::values, &Row::values),
                "the counted terminal JOIN agrees with materialized rows");
    };
    compare("count_left a JOIN count_right b ON a.k=b.k", 5);
    compare("count_left a JOIN count_right b USING (k) JOIN count_left c ON a.k=c.k", 9);
    compare("count_left a CROSS JOIN count_right b", 12);
    compare("count_left a CROSS JOIN count_empty b", 0);
    compare("count_empty a JOIN count_right b ON a.k=b.k", 0);
    compare("count_left a JOIN count_right b ON a.k>b.k", 2);

    const std::string failing = " FROM count_left a JOIN count_right b ON b.v / (a.k-2) < 0";
    const auto rejected = database.query("SELECT COUNT(*)" + failing);
    const auto original = database.query("SELECT COUNT(*) + 0" + failing);
    require(!rejected && !original && rejected.error().code == original.error().code &&
                rejected.error().message == original.error().message,
            "COUNT(*) observes the same later ON error after earlier pairs matched");
    require(take(database.query("SELECT COUNT(*)" + failing + " FETCH FIRST 0 ROWS ONLY")).rows.empty() &&
                take(database.query("SELECT COUNT(*) FROM count_left CROSS JOIN count_right OFFSET 1 ROW"))
                    .rows.empty(),
            "terminal JOIN cardinality respects zero FETCH and the final OFFSET");

    take(database.execute("CREATE TABLE count_work (a BIGINT NOT NULL, b BIGINT NOT NULL, c BIGINT NOT NULL, "
                          "d BIGINT NOT NULL, e BIGINT NOT NULL)"));
    std::string insert = "INSERT INTO count_work VALUES (1,2,3,4,5)";
    for (std::size_t row = 1; row < 316; ++row) {
        insert += ",(1,2,3,4,5)";
    }
    take(database.execute(insert));
    constexpr auto count_subquery = "(SELECT COUNT(*) FROM count_work a CROSS JOIN count_work b)";
    std::string expression = "SELECT ";
    expression += count_subquery;
    for (std::size_t subquery = 1; subquery < 9; ++subquery) {
        expression += " + ";
        expression += count_subquery;
    }
    constexpr auto one_row = " FROM count_left FETCH FIRST ROW ONLY";
    const auto boundary = take(database.query(expression + one_row));
    require(boundary.rows.size() == 1 &&
                boundary.rows.front().values == std::vector<Value>{std::int64_t{9 * 316 * 316}},
            "nine counted products fit the shared statement work budget");
    const auto preceding_work = expression;
    expression += " + ";
    expression += count_subquery;
    const auto work = database.query(expression + one_row);
    require(!work && work.error().code == ErrorCode::limit &&
                work.error().message == "statement exceeds 10 million execution steps",
            "counting a product still charges every virtual joined cell");

    take(database.execute("CREATE TABLE range_work (id BIGINT PRIMARY KEY) STORAGE HYBRID"));
    auto writer = take(database.begin_transaction());
    std::string inserts = "INSERT INTO range_work VALUES (?)";
    constexpr std::size_t kBatch = 256;
    std::array<Value, kBatch> keys;
    for (std::size_t slot = 1; slot < keys.size(); ++slot) {
        inserts += ",(?)";
    }
    constexpr std::int64_t range_rows = 22'528;
    for (std::int64_t key = 0; key < range_rows;) {
        for (auto& value : keys) {
            value = ++key;
        }
        take(writer.execute(inserts, keys));
    }
    success(writer.commit());
    const auto range_query = [&](std::string_view suffix) {
        return database.query(preceding_work + " + (SELECT id FROM range_work WHERE id >= 1 AND id < 2" +
                              std::string{suffix} + ")" + one_row);
    };
    const auto filled = take(range_query(" FETCH FIRST ROW ONLY"));
    require(filled.rows.size() == 1 &&
                filled.rows.front().values == std::vector<Value>{std::int64_t{9 * 316 * 316 + 1}},
            "a filled streaming range pays only through the emitted row when earlier work nearly fills the "
            "budget");
    for (const auto suffix : {"", " FETCH FIRST 2 ROWS ONLY", " ORDER BY id FETCH FIRST ROW ONLY"}) {
        const auto exhausted = range_query(suffix);
        require(!exhausted && exhausted.error().code == ErrorCode::limit &&
                    exhausted.error().message == "statement exceeds 10 million execution steps",
                "an exhausted streaming range or any ordered range still pays all predicate visits");
    }
    const auto sum_query = [&](std::int64_t lower) {
        const std::array<Value, 1> parameters{lower};
        return database.query(preceding_work + " + (SELECT SUM(id) FROM range_work WHERE id >= ?)" + one_row,
                              parameters);
    };
    constexpr std::int64_t lower = 630;
    constexpr auto matched = range_rows - lower + 1;
    constexpr auto sum = matched * (lower + range_rows) / 2;
    const auto verify_sum_budget = [&] {
        const auto admitted = take(sum_query(lower));
        require(
            admitted.rows.size() == 1 &&
                admitted.rows.front().values == std::vector<Value>{std::int64_t{9 * 316 * 316 + sum}},
            "a filtered sum charges the same WHERE work and selected projection steps at the shared limit");
        const auto exhausted = sum_query(lower - 1);
        require(!exhausted && exhausted.error().code == ErrorCode::limit &&
                    exhausted.error().message == "statement exceeds 10 million execution steps",
                "one extra member can exhaust aggregate work after the admitted filter");
    };
    verify_sum_budget();
    success(database.consolidate());
    verify_sum_budget();

    take(database.execute("CREATE TABLE nullable_work (id BIGINT PRIMARY KEY, label TEXT) STORAGE HYBRID"));
    auto nullable_writer = take(database.begin_transaction());
    std::string insert_nullable = "INSERT INTO nullable_work VALUES (?, NULL)";
    for (std::size_t row = 1; row < kBatch; ++row) {
        insert_nullable += ", (?, NULL)";
    }
    for (std::int64_t key = 0; key < range_rows;) {
        for (auto& value : keys) {
            value = ++key;
        }
        take(nullable_writer.execute(insert_nullable, keys));
    }
    success(nullable_writer.commit());
    const auto nullable_query = [&](std::int64_t lower_bound) {
        const std::array<Value, 1> parameters{lower_bound};
        return database.query(preceding_work + " + (SELECT COUNT(label) FROM nullable_work WHERE id >= ?)" +
                                  one_row,
                              parameters);
    };
    const auto count = take(nullable_query(lower));
    require(count.rows.front().values == std::vector<Value>{std::int64_t{9 * 316 * 316}},
            "a filtered count of NULLs fits the same shared work as the ordered sum");
    const auto exhausted_count = nullable_query(lower - 1);
    require(!exhausted_count && exhausted_count.error().code == ErrorCode::limit &&
                exhausted_count.error().message == "statement exceeds 10 million execution steps",
            "one extra matching NULL charges both steps even when no selected value is present");
}

/// Verify parallel count probes, overflow replay and shared work ordering against one participant.
void parallel_join_cardinality() {
    using namespace glifistore;
    constexpr auto matched = "SELECT COUNT(*) FROM parallel_left a JOIN parallel_right b ON a.k=b.k";
    constexpr auto capped = "SELECT COUNT(*) FROM cap_left a JOIN cap_right b ON a.k=b.k";
    constexpr auto smallest = std::numeric_limits<std::int64_t>::min();
    constexpr auto largest = std::numeric_limits<std::int64_t>::max();
    const std::array<std::int64_t, 9> first{2, largest, 7, 0, smallest, -4, 2, 1, 7};
    const std::array<std::int64_t, 12> second{7, 7, -4, 7, largest, 7, 1, 7, smallest, 7, 7, 2};
    std::int64_t oracle = 0;
    for (const auto key : first) {
        oracle += std::ranges::count(second, key);
    }
    const auto populate = [](Database& database, std::string_view table, std::span<const std::int64_t> rows) {
        take(database.execute("CREATE TABLE " + std::string{table} + " (k BIGINT NOT NULL)"));
        std::string insert = "INSERT INTO " + std::string{table} + " VALUES (?)";
        std::vector<Value> parameters;
        parameters.reserve(rows.size());
        for (const auto row : rows) {
            if (!parameters.empty()) {
                insert += ",(?)";
            }
            parameters.emplace_back(row);
        }
        take(database.execute(insert, std::span<const Value>{parameters}));
    };
    for (const auto participants : std::array<std::size_t, 2>{1, 4}) {
        DatabaseOptions options{.max_workers = participants};
        options.parallel_thresholds.select_scan_min_rows = 1;
        auto database = take(Database::open(":memory:", options));
        populate(database, "parallel_left", first);
        populate(database, "parallel_right", second);
        const auto count = take(database.query(matched));
        require(count.rows.size() == 1 && count.rows.front().values == std::vector<Value>{oracle},
                "signed endpoints, misses and long duplicate runs retain exact cardinality");
        success(database.consolidate());
        require(take(database.query(matched)).rows.front().values == std::vector<Value>{oracle},
                "a native column base preserves parallel key probes");

        const std::vector<std::int64_t> left(401, 7);
        const std::vector<std::int64_t> right(251, 7);
        populate(database, "cap_left", left);
        populate(database, "cap_right", right);
        const auto row_limit = database.query(capped);
        require(!row_limit && row_limit.error().code == ErrorCode::limit &&
                    row_limit.error().message == "JOIN intermediate exceeds row or cell limit",
                "over-budget cardinality replays the original row guard");

        take(database.execute("CREATE TABLE probe_budget (a BIGINT NOT NULL, b BIGINT NOT NULL, "
                              "c BIGINT NOT NULL, d BIGINT NOT NULL, e BIGINT NOT NULL)"));
        std::string insert = "INSERT INTO probe_budget VALUES (1,2,3,4,5)";
        for (std::size_t row = 1; row < 314; ++row) {
            insert += ",(1,2,3,4,5)";
        }
        take(database.execute(insert));
        std::string budget = "SELECT ";
        for (std::size_t index = 0; index < 10; ++index) {
            budget += "(SELECT COUNT(*) FROM probe_budget a CROSS JOIN probe_budget b) + ";
        }
        const auto rejected =
            database.query(budget + '(' + capped + ") FROM parallel_left FETCH FIRST ROW ONLY");
        require(!rejected && rejected.error().code == ErrorCode::limit &&
                    rejected.error().message == "statement exceeds 10 million execution steps",
                "the earlier exhausted work budget wins over the later join row guard");
    }
}

/// Compare signed and nullable key scheduling against independent pair enumeration.
void indexed_bigint_join_keys() {
    using namespace glifistore;
    const auto smallest = std::numeric_limits<std::int64_t>::min();
    const auto largest = std::numeric_limits<std::int64_t>::max();
    const std::array<Value, 6> left_keys{std::monostate{},  largest, smallest,
                                         std::int64_t{-17}, largest, std::int64_t{-19}};
    const std::array<Value, 11> cycle{std::monostate{},  smallest,          smallest,
                                      largest,           std::int64_t{-17}, std::int64_t{-17},
                                      std::int64_t{-17}, std::int64_t{1},   std::int64_t{2},
                                      std::int64_t{3},   std::int64_t{4}};
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(database.execute("CREATE TABLE ordinal_left (i BIGINT PRIMARY KEY, k BIGINT) STORAGE COLUMN"));
    take(database.execute("CREATE TABLE ordinal_right (i BIGINT PRIMARY KEY, k BIGINT) STORAGE COLUMN"));
    const auto append = [&](std::string_view table, std::int64_t first, std::span<const Value> keys) {
        std::string sql = "INSERT INTO " + std::string{table} + " VALUES (?, ?)";
        std::vector<Value> parameters;
        parameters.reserve(keys.size() * 2);
        for (const auto& value : keys) {
            if (!parameters.empty()) {
                sql += ", (?, ?)";
            }
            parameters.emplace_back(first++);
            parameters.push_back(value);
        }
        take(database.execute(sql, std::span<const Value>{parameters}));
    };
    append("ordinal_left", 0, left_keys);
    std::array<Value, 97> right_keys;
    for (std::size_t row = 0; row < right_keys.size(); ++row) {
        right_keys[row] = cycle[row % cycle.size()];
    }

    const auto verify = [&](std::span<const Value> right) {
        std::vector<Row> expected;
        std::vector<bool> matched_right(right.size());
        for (std::size_t index = 0; index < left_keys.size(); ++index) {
            const auto left_id = static_cast<std::int64_t>(index);
            bool matched = false;
            for (std::size_t row = 0; row < right.size(); ++row) {
                if (!std::holds_alternative<std::monostate>(left_keys[index]) &&
                    left_keys[index] == right[row]) {
                    expected.push_back({{left_id, static_cast<std::int64_t>(row)}});
                    matched = true;
                    matched_right[row] = true;
                }
            }
            if (!matched) {
                expected.push_back({{left_id, std::monostate{}}});
            }
        }
        for (std::size_t row = 0; row < right.size(); ++row) {
            if (!matched_right[row]) {
                expected.push_back({{std::monostate{}, static_cast<std::int64_t>(row)}});
            }
        }
        for (const auto query : {"SELECT a.i, b.i FROM ordinal_left a FULL JOIN ordinal_right b ON a.k = b.k",
                                 "SELECT a.i, b.i FROM ordinal_left a FULL JOIN ordinal_right b USING (k)"}) {
            const auto actual = take(database.query(query));
            require(std::ranges::equal(expected, actual.rows, {}, &Row::values, &Row::values),
                    "the indexed signed key preserves NULLs, duplicates and exact outer encounter order");
        }
    };

    constexpr std::size_t block = 64;
    append("ordinal_right", 0, std::span{right_keys}.first(block));
    verify(std::span{right_keys}.first(block));
    success(database.consolidate());
    append("ordinal_right", block, std::span{right_keys}.subspan(block));
    verify(right_keys);
    success(database.consolidate());
    verify(right_keys);
}

/// Check exact intermediate admission and observable state after joined-source rejection.
void select_join_limits() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE join_input (k BIGINT PRIMARY KEY)"));
    std::string insert = "INSERT INTO join_input VALUES (0)";
    for (std::size_t row = 1; row < 317; ++row) {
        insert += ",(" + std::to_string(row) + ")";
    }
    take(database.execute(insert));
    auto transaction = take(database.begin_transaction());
    const auto product = transaction.query("SELECT COUNT(*) FROM join_input a CROSS JOIN join_input b");
    require(!product && product.error().code == ErrorCode::limit &&
                product.error().message == "JOIN intermediate exceeds row or cell limit",
            "reject exact Cartesian cardinality above the row cap");
    const auto natural_product = transaction.query(
        "SELECT COUNT(*) FROM join_input NATURAL JOIN (SELECT k AS other_key FROM join_input) AS separated");
    require(!natural_product && natural_product.error().code == ErrorCode::limit &&
                natural_product.error().message == "JOIN intermediate exceeds row or cell limit",
            "a NATURAL join with disjoint column names must preflight its product");
    const auto same =
        take(transaction.query("SELECT COUNT(*) FROM join_input a JOIN join_input b ON a.k=b.k"));
    require(same.rows.size() == 1 && take(same.rows[0].get<std::int64_t>(0)).get() == 317,
            "selective equality accepts a candidate product above the materialized row cap");
    take(transaction.execute("CREATE TABLE join_blob (content TEXT)"));
    const std::array<Value, 1> payload{std::string(1024 * 1024, 'x')};
    take(transaction.execute("INSERT INTO join_blob VALUES (?)", payload));
    const auto bytes = transaction.query("SELECT COUNT(*) FROM join_blob CROSS JOIN join_input");
    require(!bytes && bytes.error().code == ErrorCode::limit &&
                bytes.error().message == "JOIN intermediate exceeds 64 MiB limit",
            "repeated TEXT observes the joined payload cap");
    const auto clean = take(transaction.query("SELECT k FROM join_input WHERE k=316"));
    require(clean.rows.size() == 1 && take(clean.rows[0].get<std::int64_t>(0)).get() == 316,
            "join rejection preserves the live transaction");
    take(transaction.execute("CREATE TABLE join_singleton (k BIGINT NOT NULL)"));
    take(transaction.execute("INSERT INTO join_singleton VALUES (7)"));
    std::string sources = "SELECT a0.k, a63.k FROM join_singleton a0";
    for (std::size_t source = 1; source < 64; ++source) {
        sources += " CROSS JOIN join_singleton a" + std::to_string(source);
    }
    const auto boundary = take(transaction.query(sources));
    require(boundary.rows.size() == 1 &&
                boundary.rows.front().values == std::vector<Value>{std::int64_t{7}, std::int64_t{7}},
            "admit 64 independently qualified sources of the same table");
    const auto excess = transaction.query(sources + " CROSS JOIN missing_join_source a64");
    require(!excess && excess.error().code == ErrorCode::limit &&
                excess.error().message == "JOIN exceeds 64 sources",
            "reject excess source before binding or materializing");

    std::string nested;
    for (std::size_t block = 0; block != 5; ++block) {
        std::string qualified = "SELECT a0.k AS k FROM " + std::string(16, '(') + "join_singleton a0";
        for (std::size_t source = 1; source < 63; ++source) {
            qualified += " JOIN join_singleton a" + std::to_string(source);
        }
        qualified += nested.empty() ? " JOIN join_singleton a63" : " JOIN (" + nested + ") a63";
        for (std::size_t right = 63; right > 0; --right) {
            qualified += " ON a" + std::to_string(right - 1) + ".k=a" + std::to_string(right) + ".k";
        }
        qualified += std::string(16, ')');
        nested = std::move(qualified);
    }
    const auto nested_result = take(transaction.query(nested));
    require(nested_result.rows.size() == 1 &&
                nested_result.rows.front().values == std::vector<Value>{std::int64_t{7}},
            "admit 64 qualified sources and 16 table parentheses at each allowed SELECT depth");
}

} // namespace

/// Runs the public engine suite or a separately bounded execution profile.
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view{argv[1]} == "--adaptive-execution") {
            parallel_bigint_sum();
            parallel_join_cardinality();
            indexed_bigint_join_keys();
            parallel_typed_write_predicates();
            parallel_write_text_debit();
            std::cout << "adaptive execution tests passed\n";
            return 0;
        }
        if (argc == 2 && std::string_view{argv[1]} == "--paged-execution") {
            Scratch scratch;
            consolidated_bigint_sum(scratch);
            durable_paged_point_queries(scratch);
            explicit_sql_preparation(scratch);
            union_all_contract(scratch);
            bounded_text_replacements(scratch);
            physical_commit_receipts(scratch);
            conditional_checkpoint(scratch);
            ordinary_file_point_queries(scratch);
            multipage_catalog_point_queries(scratch);
            derived_join_file_ranges(scratch);
            paged_indexed_row_offsets(scratch);
            paged_transaction_overlay_queries(scratch);
            paged_ordinal_comparison_trace();
            paged_record_comparison_trace();
            paged_unordered_primary_work(scratch);
            paged_select_scalar_parity(scratch);
            paged_insert_diagnostics(scratch);
            paged_create_keeps_existing_tables(scratch);
            paged_sort_payload_parity(scratch);
            paged_bigint_projection_parity(scratch);
            select_ordering(scratch);
            ordered_bigint_range_reads(scratch);
            ordered_text_key_intervals(scratch);
            observed_text_intervals(scratch);
            cached_grouping_comparison_budget(scratch);
            std::cout << "paged execution tests passed\n";
            return 0;
        }
        if (argc == 2 && std::string_view{argv[1]} == "--paged-join-parity") {
            Scratch scratch;
            paged_join_parity(scratch);
            std::cout << "paged JOIN parity tests passed\n";
            return 0;
        }
        if (argc == 2 && std::string_view{argv[1]} == "--paged-compound-keys") {
            Scratch scratch;
            paged_resident_operator_pressure(scratch);
            paged_compound_join_work(scratch);
            paged_native_join_rows(scratch);
            paged_pair_pipeline(scratch);
            std::cout << "paged compound JOIN key tests passed\n";
            return 0;
        }
        if (argc == 3 && std::string_view{argv[1]} == "--paged-resident-join-arrays") {
            struct FixtureMode {
                std::string_view name;
                std::size_t bytes;
                bool exact_work;
            };

            constexpr auto statement_bytes = glifistore::detail::ResidentOperatorBudget::kStatementBytes;
            constexpr std::array modes{
                FixtureMode{"spill", 0, false},
                FixtureMode{"partial", 256 * 1024, false},
                FixtureMode{"resident", statement_bytes, false},
                FixtureMode{"spill_work", 0, true},
                FixtureMode{"resident_work", statement_bytes, true},
            };
            const auto mode = std::ranges::find(modes, std::string_view{argv[2]}, &FixtureMode::name);
            require(mode != modes.end(), "unknown resident JOIN array test regime");
            Scratch scratch;
            paged_resident_join_arrays(scratch, mode->bytes, mode->exact_work);
            std::cout << "paged resident JOIN array tests passed\n";
            return 0;
        }
        if ((argc == 2 || argc == 3) && std::string_view{argv[1]} == "--paged-compound-on") {
            const std::string_view backend = argc == 2 ? "both" : argv[2];
            require(backend == "both" || backend == "durable" || backend == "memory",
                    "compound ON expects durable, memory or both");
            if (backend != "durable") {
                paged_total_join_conjunction(":memory:");
            }
            if (backend != "memory") {
                Scratch scratch;
                paged_total_join_conjunction(scratch.path() / "total-on.gsdb");
            }
            std::cout << "paged compound JOIN ON tests passed\n";
            return 0;
        }
        if (argc == 2 && std::string_view{argv[1]} == "--paged-filtered-sum") {
            Scratch scratch;
            paged_filtered_sum_replay_parity(scratch);
            std::cout << "paged filtered SUM tests passed\n";
            return 0;
        }
        if (argc == 2 && run_paged_operator_test(argv[1])) {
            std::cout << "paged operator tests passed\n";
            return 0;
        }
        require(argc == 1, "unknown engine test option");
        Scratch scratch;
        checked_allocation_failures();
        failed_append_does_not_register_write();
        checked_admission_under_exhaustion();
        borrowed_value_parameter();
        relational_and_transactions();
        persistence(scratch);
        transaction_context_lifetime(scratch);
        native_bigint_delta(scratch);
        staged_native_bigint_batch(scratch);
        dense_native_bigint_sum();
        packed_filtered_global_aggregate();
        sql_min_max_contract();
        concurrent_snapshots();
        parameter_contract();
        rejected_parameter_contract();
        repeated_statement_syntax();
        repeated_positional_insert_syntax();
        locale_sensitive_statement_syntax();
        sql_case_contract();
        sql_borrowed_case_contract();
        sql_character_like_contract();
        sql_fulltext_contract();
        sql_similar_contract();
        sql_constant_escape_scan_contract();
        select_distinct_quantifier();
        select_relation_scope(scratch);
        packed_join_intermediates();
        count_join_cardinality();
        select_join_limits();
        select_ranking_functions();
        select_result_windows();
        select_subquery_contract();
        select_subquery_retention_limits();
        compact_bigint_order_windows();
        select_ordering_budget();
        grouping_comparison_budget();
        dense_grouping_key_intervals();
        select_having_groups(scratch);
        borrowed_delete_input();
        parallel_select_materialization(scratch);
        result_value_ownership();
        borrowed_expression_operands();
        memory_primary_key_updates();
        text_primary_key_append(scratch);
        composite_primary_key_mutations();
        composite_primary_key_append();
        parallel_composite_append();
        composite_primary_key_points();
        composite_text_conjunction_points();
        composite_primary_key_permutations();
        composite_primary_key_scalars(scratch);
        memory_primary_key_deletes();
        packed_bigint_primary_key_mutations();
        native_bigint_group_keys();
        grouped_count_cardinality();
        dense_memory_primary_keys();
        memory_primary_key_reads();
        memory_point_extent_rebase();
        contiguous_column_count_budget({.enable_parallel_select_scans = false});
        parallel_consolidation();
        column_statistics_pruning(scratch);
        pruned_where_work_budget();
        filtered_bigint_count();
        filtered_scalar_cardinality();
        filtered_scalar_cardinality_budget();
        dense_native_bigint_filtered_count();
        parallel_write_predicate_preparation();
        parallel_write_mask_allocation_fallback();
        parallel_select_counts();
        parallel_select_outputs();
        filtered_bigint_select_windows();
        scalar_comparison_predicates();
        scalar_in_lists();
        scalar_in_work_budget();
        row_value_predicates();
        bound_bigint_row_predicates();
        boolean_truth_predicates();
        bound_select_ranges();
        text_predicate_comparison_budget();
        mutation_staging_bounds();
        wide_base_mutation_rebuild();
        insert_retained_text_bounds();
        temporal_overlaps_predicates();
        temporal_arithmetic_contract();
        decimal_arithmetic_contract();
        typed_scalar_contract(scratch);
        named_zone_contract();
        fixed_offset_and_interval_contract(scratch);
        temporal_precision_contract(scratch);
        typed_query_and_rollback(scratch);
        std::cout << "engine tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
