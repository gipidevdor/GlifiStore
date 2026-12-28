// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "core/state.hpp"
#include "glifistore/database.hpp"
#include "scratch_directory.hpp"

#include <array>
#include <barrier>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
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

/// Requires the checked error code so a different failure does not satisfy the witness.
template <typename T>
void rejects(const glifistore::Result<T>& result, glifistore::ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Extracts the single BIGINT result after checking the scalar shape.
template <typename Session> std::int64_t scalar(Session& session, std::string_view sql) {
    const auto result = take(session.query(sql));
    require(result.rows.size() == 1 && result.rows[0].values.size() == 1, "scalar query shape");
    return take(result.rows[0].template get<std::int64_t>(0)).get();
}

using Scratch = glifistore::test::ScratchDirectory;

/// Creates two independently writable tables with deterministic seed rows.
void create_pair(glifistore::Database& database) {
    take(database.execute("CREATE TABLE left_table (id BIGINT PRIMARY KEY, value BIGINT)"));
    take(database.execute("CREATE TABLE right_table (id BIGINT PRIMARY KEY, value BIGINT)"));
    take(database.execute("INSERT INTO left_table VALUES (1, 0)"));
    take(database.execute("INSERT INTO right_table VALUES (1, 0)"));
}

/// Checks same-snapshot disjoint writers both survive publication.
void disjoint_same_snapshot(const std::filesystem::path& path) {
    using namespace glifistore;
    auto database = take(Database::open(path));
    create_pair(database);
    auto reader = take(database.begin_transaction());
    auto left = take(database.begin_transaction());
    auto right = take(database.begin_transaction());
    take(left.execute("UPDATE left_table SET value = value + 1"));
    take(right.execute("UPDATE right_table SET value = value + 2"));
    success(left.commit());
    require(scalar(right, "SELECT value FROM right_table") == 2,
            "pending writer retains its own private writes");
    success(right.commit());
    require(scalar(database, "SELECT value FROM left_table") == 1 &&
                scalar(database, "SELECT value FROM right_table") == 2,
            "same-snapshot disjoint writers both survive publication");
    require(scalar(reader, "SELECT value FROM left_table") == 0 &&
                scalar(reader, "SELECT value FROM right_table") == 0,
            "old reader retains a consistent pre-write catalog");
    success(reader.commit());
    rejects(left.commit(), ErrorCode::closed, "committed writer is terminal");
    rejects(right.query("SELECT * FROM right_table"), ErrorCode::closed,
            "committed writer releases its snapshot");
}

/// Checks that cross-table read/write cycle rejects a writer.
void same_table_and_dependency_conflicts() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    create_pair(database);
    take(database.execute("INSERT INTO left_table VALUES (2, 0)"));
    auto first = take(database.begin_transaction());
    auto second = take(database.begin_transaction());
    take(first.execute("UPDATE left_table SET value = 1 WHERE id = 1"));
    take(second.execute("UPDATE left_table SET value = 2 WHERE id = 2"));
    success(first.commit());
    rejects(second.commit(), ErrorCode::conflict, "different rows in one table still conflict");
    rejects(second.execute("DELETE FROM right_table"), ErrorCode::closed, "conflict is terminal");
    require(scalar(database, "SELECT value FROM left_table WHERE id = 2") == 0,
            "conflicted candidate was not published");

    auto left = take(database.begin_transaction());
    auto right = take(database.begin_transaction());
    require(scalar(left, "SELECT value FROM right_table") == 0, "first cross dependency");
    require(scalar(right, "SELECT value FROM left_table WHERE id = 1") == 1, "second cross dependency");
    take(left.execute("UPDATE left_table SET value = 3 WHERE id = 1"));
    take(right.execute("UPDATE right_table SET value = 4"));
    success(left.commit());
    rejects(right.commit(), ErrorCode::conflict, "cross-table read/write cycle rejects a writer");

    auto stale = take(database.begin_transaction());
    require(scalar(stale, "SELECT value FROM right_table") == 0, "read records dependency");
    take(database.execute("UPDATE right_table SET value = 5"));
    take(database.execute("UPDATE right_table SET value = 0"));
    take(stale.execute("UPDATE left_table SET value = 6 WHERE id = 1"));
    rejects(stale.commit(), ErrorCode::conflict, "change-and-revert retains a revision conflict");
}

/// Checks that first out-of-range unsigned parameter rejects before applying the statement.
void integral_parameter_domains() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE integral_parameters (n BIGINT PRIMARY KEY, flag BOOLEAN)"));
    constexpr auto insert = "INSERT INTO integral_parameters VALUES (?, ?)";
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    take(database.execute(insert, u8'a', true));
    take(database.execute(insert, u'b', false));
    take(database.execute(insert, U'c', true));
    take(database.execute(insert, L'd', false));
    take(database.execute(insert, 'e', true));
    take(database.execute(insert, minimum, false));

    auto transaction = take(database.begin_transaction());
    const auto unsigned_bound = static_cast<std::uint64_t>(maximum);
    take(transaction.execute(insert, unsigned_bound, true));
    take(transaction.execute(insert, u'f', false));
    rejects(transaction.execute(insert, unsigned_bound + 1, false), ErrorCode::invalid_argument,
            "first out-of-range unsigned parameter rejects before applying the statement");
    require(scalar(transaction, "SELECT COUNT(*) FROM integral_parameters") == 8 &&
                scalar(database, "SELECT COUNT(*) FROM integral_parameters") == 6,
            "parameter rejection preserves preceding private writes and their isolation");
    success(transaction.commit());
    const auto rows = take(database.query("SELECT n, flag FROM integral_parameters ORDER BY n"));
    const std::array expected{minimum,           std::int64_t{97},  std::int64_t{98},  std::int64_t{99},
                              std::int64_t{100}, std::int64_t{101}, std::int64_t{102}, maximum};
    for (std::size_t index = 0; index < expected.size(); ++index) {
        require(take(rows.rows.at(index).get<std::int64_t>(0)).get() == expected[index] &&
                    take(rows.rows[index].get<bool>(1)).get() == (index % 2 != 0),
                "numeric character arguments remain BIGINT and bool remains BOOLEAN");
    }
}

/// Checks typed text, C strings and boundary-size owners round-trip exactly.
void text_parameter_domains() {
    using namespace glifistore;

    struct TextWithOtherConversions {
        std::string_view text;

        // C.46: competing implicit conversions witness the public parameter overload precedence.
        // NOLINTBEGIN(google-explicit-constructor)
        /// Supplies borrowed text for the preferred parameter conversion.
        operator std::string_view() const noexcept {
            return text;
        }

        /// Supplies a distinct owning value to distinguish the conversion branches.
        operator std::string() const {
            return "owning conversion";
        }

        /// Raises a diagnostic if a TEXT conversion reaches the Boolean overload.
        operator bool() const {
            throw std::runtime_error("TEXT parameter called the Boolean conversion");
        }

        // NOLINTEND(google-explicit-constructor)
    };

    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE text_arguments (id BIGINT PRIMARY KEY, value TEXT)"));
    constexpr auto insert = "INSERT INTO text_arguments VALUES (?, ?)";
    constexpr std::string_view embedded{"v\0w", 3};
    take(database.execute(insert, 1, TextWithOtherConversions{embedded}));
    const std::string borrowed{"caller-owned"};
    auto transaction = take(database.begin_transaction());
    take(transaction.execute(insert, 2, borrowed));
    take(transaction.execute(insert, 3, TextWithOtherConversions{"transaction view"}));
    take(transaction.execute(insert, 4, static_cast<const char*>(nullptr)));
    take(transaction.execute(insert, 5, "literal"));
    constexpr std::size_t kMaxTextBytes = 1024 * 1024;
    std::string oversized(kMaxTextBytes + 1, 'x');
    rejects(transaction.execute(insert, 6, oversized), ErrorCode::limit,
            "oversized string lvalue rejects before binding");
    rejects(transaction.execute(insert, 6, std::move(oversized)), ErrorCode::limit,
            "oversized string rvalue rejects before binding");
    // F.18: TEXT admission rejects the extent before moving from the offered object.
    // NOLINTBEGIN(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    require(oversized.size() == kMaxTextBytes + 1, "rejection preserves the offered string owner");
    rejects(transaction.execute(insert, 6, oversized.c_str()), ErrorCode::limit,
            "oversized C string rejects by the bounded scan");
    // NOLINTEND(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    require(scalar(transaction, "SELECT COUNT(*) FROM text_arguments") == 5 &&
                scalar(database, "SELECT COUNT(*) FROM text_arguments") == 1,
            "failed text binding preserves staged rows and isolation");
    take(transaction.execute(insert, 6, std::string(kMaxTextBytes, 'x')));
    success(transaction.commit());

    const auto rows = take(database.query("SELECT id, value FROM text_arguments ORDER BY id"));
    require(rows.rows.size() == 6 && take(rows.rows[0].get<std::string>(1)).get() == embedded &&
                take(rows.rows[1].get<std::string>(1)).get() == borrowed &&
                take(rows.rows[2].get<std::string>(1)).get() == "transaction view" &&
                std::holds_alternative<std::monostate>(rows.rows[3].values[1]) &&
                take(rows.rows[4].get<std::string>(1)).get() == "literal" &&
                take(rows.rows[5].get<std::string>(1)).get() ==
                    std::string_view{oversized}.substr(0, kMaxTextBytes),
            "typed text, C strings and boundary-size owners round-trip exactly");
}

/// Checks that one-shot client conversion failure uses the recoverable error channel.
void parameter_conversion_failures() {
    using namespace glifistore;

    struct ThrowingText {
        bool allocation_failure;

        // C.46: the public parameter's convertible_to constraint needs this implicit conversion.
        // NOLINTNEXTLINE(google-explicit-constructor)
        operator std::string_view() const {
            if (allocation_failure) {
                throw std::bad_alloc{};
            }
            throw std::runtime_error("client conversion failed");
        }
    };

    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE binding_faults (id BIGINT PRIMARY KEY, value TEXT)"));
    constexpr auto insert = "INSERT INTO binding_faults VALUES (?, ?)";
    rejects(database.execute(insert, 1, ThrowingText{true}), ErrorCode::limit,
            "one-shot text allocation failure uses the recoverable error channel");
    rejects(database.execute(insert, 1, ThrowingText{false}), ErrorCode::execution,
            "one-shot client conversion failure uses the recoverable error channel");

    auto transaction = take(database.begin_transaction());
    take(transaction.execute(insert, 1, "retained"));
    rejects(transaction.execute(insert, 2, ThrowingText{true}), ErrorCode::limit,
            "transaction text allocation failure uses the recoverable error channel");
    rejects(transaction.execute(insert, 2, ThrowingText{false}), ErrorCode::execution,
            "transaction client conversion failure uses the recoverable error channel");
    require(scalar(transaction, "SELECT COUNT(*) FROM binding_faults") == 1 &&
                scalar(database, "SELECT COUNT(*) FROM binding_faults") == 0,
            "failed binding preserves private writes and snapshot isolation");
    success(transaction.commit());
    const auto selected = take(database.query("SELECT value FROM binding_faults"));
    require(selected.rows.size() == 1 && take(selected.rows.front().get<std::string>(0)).get() == "retained",
            "only the successful statement reaches publication");
}

/// Checks that the typed append continuation also rejects an untyped parameter.
void valueless_parameter_admission() {
    using namespace glifistore;

    struct FailingText {
        /// Throws during string construction to exercise a valueless parameter.
        explicit operator std::string() const {
            throw std::runtime_error("intentional variant construction failure");
        }
    };

    std::array<Value, 1> parameters{true};
    try {
        parameters.front().emplace<std::string>(FailingText{});
    } catch (const std::runtime_error&) {
    }
    require(parameters.front().valueless_by_exception(), "the native fixture has no active alternative");

    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE untyped_arguments (id BIGINT, value TEXT)"));
    take(database.execute("INSERT INTO untyped_arguments VALUES (1, 'published')"));
    constexpr auto select = "SELECT ? FROM untyped_arguments";
    for (const auto& result :
         {database.query(select, parameters), database.execute(select, parameters.front())}) {
        rejects(result, ErrorCode::invalid_argument, "public read rejects an untyped parameter");
        require(result.error().message == "SQL value has no active alternative",
                "the validation boundary supplies the checked diagnostic");
    }
    rejects(database.query("SELECT", parameters), ErrorCode::syntax,
            "syntactically invalid SQL is rejected before parameter validation");

    auto transaction = take(database.begin_transaction());
    take(transaction.execute("INSERT INTO untyped_arguments VALUES (2, 'private')"));
    rejects(transaction.query(select, parameters), ErrorCode::invalid_argument,
            "explicit reads use the same value validation");
    rejects(transaction.execute("INSERT INTO untyped_arguments VALUES (3, ?)", parameters),
            ErrorCode::invalid_argument, "the typed append continuation also rejects an untyped parameter");
    require(scalar(transaction, "SELECT COUNT(*) FROM untyped_arguments") == 2 &&
                scalar(database, "SELECT COUNT(*) FROM untyped_arguments") == 1,
            "a rejected read or write preserves earlier private changes");
    success(transaction.commit());
    require(parameters.front().valueless_by_exception(), "validation preserves the borrowed parameter");
    const std::array<Value, 1> sql_null{std::monostate{}};
    const auto result = take(database.query(select, sql_null));
    require(result.rows.size() == 2 && std::holds_alternative<std::monostate>(result.rows[0].values[0]) &&
                std::holds_alternative<std::monostate>(result.rows[1].values[0]),
            "an active NULL alternative is successful on both rows");
}

/// Checks that one-shot reads return an owning result and explicit reads retain their prior snapshot.
void one_shot_read_admission(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "one-shot-reads.gsdb";
    {
        auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, value BIGINT) STORAGE ROW"));
        take(database.execute("INSERT INTO entries VALUES (1, 10), (2, 20)"));
    }
    auto database = take(Database::open(path));
    auto reader = take(database.begin_transaction());
    constexpr auto select = "SELECT value FROM entries WHERE id = ?";
    const std::array<Value, 1> id{std::int64_t{1}};
    const auto owned = take(database.query(select, id));
    const auto pinned = take(reader.query(select, id));
    require(owned.columns == pinned.columns && owned.rows.size() == 1 && pinned.rows.size() == 1 &&
                owned.rows[0].values == pinned.rows[0].values && owned.affected_rows == pinned.affected_rows,
            "one-shot and explicit query share the reopened paged SELECT result");
    for (const auto sql : {"SELECT", "DELETE FROM entries", "SELECT value FROM missing"}) {
        const auto direct = database.query(sql);
        const auto explicit_read = reader.query(sql);
        require(!direct && !explicit_read && direct.error().code == explicit_read.error().code &&
                    direct.error().offset == explicit_read.error().offset &&
                    direct.error().message == explicit_read.error().message,
                "one-shot syntax, statement kind and binding diagnostics match explicit reads");
    }
    take(database.execute("UPDATE entries SET value = 11 WHERE id = 1"));
    require(take(take(database.query(select, id)).rows[0].get<std::int64_t>(0)).get() == 11 &&
                take(take(reader.query(select, id)).rows[0].get<std::int64_t>(0)).get() == 10 &&
                take(owned.rows[0].get<std::int64_t>(0)).get() == 10,
            "one-shot reads return an owning result and explicit reads retain their prior snapshot");
    auto moved = std::move(database);
    // C.64: a moved-from Database explicitly rejects operations with closed.
    // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    rejects(database.query("SELECT"), ErrorCode::closed, "moved one-shot handle rejects before parsing");
    require(scalar(moved, "SELECT COUNT(*) FROM entries") == 2, "moved owner still admits reads");
    success(reader.commit());
}

/// Checks fixed-width UPDATE affects exactly one row.
void fixed_width_point_commits(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "fixed-width-point.gsdb";
    {
        auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE a_prefix (id BIGINT PRIMARY KEY, value BIGINT NOT NULL)"));
        take(database.execute("CREATE TABLE z_entries (id BIGINT PRIMARY KEY, value BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO a_prefix VALUES (1, 9)"));
        take(database.execute("INSERT INTO z_entries VALUES (1, 10), (2, 20)"));

        auto reader = take(database.begin_transaction());
        auto point = take(database.begin_transaction());
        const std::array<Value, 2> parameters{std::int64_t{7}, std::int64_t{1}};
        require(take(point.execute("UPDATE z_entries SET value = value + ? WHERE id = ?", parameters))
                        .affected_rows == 1,
                "fixed-width UPDATE affects exactly one row");
        require(!point.execute("UPDATE z_entries SET value = 1 / 0 WHERE id = 1"),
                "failed later statement keeps the staged point edit");
        require(scalar(point, "SELECT value FROM z_entries WHERE id = 1") == 17,
                "point transaction reads its own staged value");
        success(point.commit());
        require(scalar(reader, "SELECT value FROM z_entries WHERE id = 1") == 10 &&
                    scalar(database, "SELECT value FROM z_entries WHERE id = 1") == 17,
                "point publication preserves the old reader");
        success(reader.commit());

        auto stale = take(database.begin_transaction());
        take(stale.execute("UPDATE z_entries SET value = value + 1 WHERE id = 2"));
        take(stale.execute("UPDATE z_entries SET value = value + 2 WHERE id = 1"));
        take(database.execute("INSERT INTO a_prefix VALUES (2, 19), (3, 29)"));
        success(stale.commit());
        require(scalar(database, "SELECT COUNT(*) FROM a_prefix") == 3 &&
                    scalar(database, "SELECT value FROM z_entries WHERE id = 2") == 21 &&
                    scalar(database, "SELECT value FROM z_entries WHERE id = 1") == 19,
                "unrelated growth shifts the payload layout before merging the staged batch");

        auto multiple = take(database.begin_transaction());
        take(multiple.execute("UPDATE z_entries SET value = 28 WHERE id = 1"));
        take(multiple.execute("UPDATE a_prefix SET value = 10 WHERE id = 1"));
        take(multiple.execute("UPDATE z_entries SET value = 40 WHERE id = 2"));
        take(multiple.execute("UPDATE z_entries SET value = value + 2 WHERE id = 1"));
        take(multiple.execute("UPDATE a_prefix SET value = 9 WHERE id = 1"));
        require(!multiple.execute("UPDATE z_entries SET value = 1 / 0 WHERE id = 2") &&
                    scalar(multiple, "SELECT value FROM z_entries WHERE id = 1") == 30 &&
                    scalar(multiple, "SELECT value FROM z_entries WHERE id = 2") == 40,
                "repeated edits use the last private value and survive a failed subsequent statement");
        success(multiple.commit());
        auto abandoned = take(database.begin_transaction());
        take(abandoned.execute("UPDATE a_prefix SET value = 10 WHERE id = 1"));
        take(abandoned.execute("UPDATE z_entries SET value = 100 WHERE id = 2"));
        abandoned.rollback();
    }
    auto reopened = take(Database::open(path));
    require(scalar(reopened, "SELECT value FROM z_entries WHERE id = 1") == 30 &&
                scalar(reopened, "SELECT value FROM z_entries WHERE id = 2") == 40 &&
                scalar(reopened, "SELECT value FROM a_prefix WHERE id = 1") == 9,
            "both tables reopen with exact values after coalescing, stale merge and rollback");
    require(take(reopened.execute("UPDATE z_entries SET value = 41 WHERE id = 2")).affected_rows == 1 &&
                take(reopened.execute("UPDATE z_entries SET value = 42 WHERE id = 3")).affected_rows == 0,
            "reopened point metadata supports hits and ordinary handling of misses");
    require(scalar(reopened, "SELECT value FROM z_entries WHERE id = 2") == 41,
            "reopened point update preserves its exact target");
}

/// Checks that variable-width writes keep table conflict semantics.
void variable_width_point_commits(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "variable-width-point.gsdb";
    constexpr auto point = "UPDATE a_entries SET payload = ? WHERE id = ?";
    const auto payload = [](auto& session, std::int64_t key) {
        const std::array<Value, 1> parameters{key};
        return take(session.query("SELECT payload FROM a_entries WHERE id = ?", parameters))
            .rows.at(0)
            .values.at(0);
    };
    const std::string expanded = "a distinctly longer UTF-8 value";
    {
        auto database = take(Database::open(path));
        take(database.execute(
            "CREATE TABLE a_entries (id BIGINT PRIMARY KEY, payload TEXT NOT NULL, flag BIGINT NOT NULL)"));
        take(database.execute("CREATE TABLE z_other (id BIGINT PRIMARY KEY, n BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO a_entries VALUES (1, 'seed', 0), (3, 'keep', 0)"));
        take(database.execute("INSERT INTO z_other VALUES (1, 10)"));

        auto pinned = take(database.begin_transaction());
        auto writer = take(database.begin_transaction());
        require(take(writer.execute(point, expanded, 1)).affected_rows == 1,
                "growing point assignment stages exactly one row");
        const auto failed =
            writer.execute("UPDATE a_entries SET payload = 'wrong', flag = 1 / 0 WHERE id = 1");
        const auto ordinary =
            writer.execute("UPDATE a_entries SET payload = 'wrong', flag = 1 / 0 WHERE id + 0 = 1");
        require(!failed && !ordinary && failed.error().code == ordinary.error().code &&
                    failed.error().message == ordinary.error().message &&
                    payload(writer, 1) == Value{expanded},
                "a later assignment error agrees with ordinary evaluation and preserves the earlier write");
        require(take(writer.execute("UPDATE a_entries SET flag = 1 / 0 WHERE id = 2")).affected_rows == 0,
                "a checked miss skips row-dependent assignments");
        take(database.execute("UPDATE z_other SET n = 20 WHERE id = 1"));
        success(writer.commit());
        require(payload(pinned, 1) == Value{std::string{"seed"}} && payload(database, 1) == Value{expanded},
                "disjoint merge publishes the grown value while a reader retains the old row");
        success(pinned.commit());
        take(database.execute("UPDATE z_other SET n = 30 WHERE id = 1"));
    }

    auto reopened = take(Database::open(path));
    require(payload(reopened, 1) == Value{expanded} && scalar(reopened, "SELECT n FROM z_other") == 30,
            "reopening preserves the grown row and the fixed-width table after its coordinates move");
    auto writer = take(reopened.begin_transaction());
    auto conflicting = take(reopened.begin_transaction());
    take(writer.execute("UPDATE z_other SET n = 40 WHERE id = 1"));
    require(take(writer.execute(point, "x", 1)).affected_rows == 1,
            "reopened catalog admits contraction after a staged fixed-width update");
    take(writer.execute("UPDATE a_entries SET id = 4 WHERE id = 1"));
    require(take(writer.execute(point, "new key", 4)).affected_rows == 1 &&
                take(writer.execute(point, "missing", 1)).affected_rows == 0,
            "a private key mutation retires the superseded lookup");
    take(conflicting.execute(point, "competing", 3));
    success(writer.commit());
    rejects(conflicting.commit(), ErrorCode::conflict, "variable-width writes keep table conflict semantics");
    require(payload(reopened, 4) == Value{std::string{"new key"}} &&
                payload(reopened, 3) == Value{std::string{"keep"}} &&
                scalar(reopened, "SELECT n FROM z_other") == 40,
            "only the accepted replacements are visible");
}

/// Checks that ordinary fallback before commit preserves every preceding point.
void point_batch_limit_falls_back(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "point-limit.gsdb";
    constexpr auto row_count = std::int64_t{19};
    {
        auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, value BIGINT NOT NULL)"));
        std::string sql = "INSERT INTO entries VALUES (1, 0)";
        for (std::int64_t id = 2; id <= row_count; ++id) {
            sql += ", (" + std::to_string(id) + ", 0)";
        }
        take(database.execute(sql));
        auto transaction = take(database.begin_transaction());
        for (std::int64_t id = 1; id <= row_count; ++id) {
            const std::array<Value, 1> parameter{id};
            require(take(transaction.execute("UPDATE entries SET value = id WHERE id = ?", parameter))
                            .affected_rows == 1,
                    "every distinct write passes fixed-width admission or ordinary fallback");
        }
        success(transaction.commit());
    }
    auto reopened = take(Database::open(path));
    require(scalar(reopened, "SELECT SUM(value) FROM entries") == row_count * (row_count + 1) / 2,
            "ordinary fallback before commit preserves every preceding point");
}

/// Checks that reopen preserves the consolidated rows.
void blocked_rows_survive_consolidation(const Scratch& scratch) {
    using namespace glifistore;
    constexpr auto boundary = static_cast<std::int64_t>(detail::DeltaRows::kRowsPerBlock);
    constexpr auto count = 4 * boundary + 1;
    constexpr std::int64_t replacement = -7;
    const auto path = scratch.path() / "blocked-rows.gsdb";
    const auto at_boundary = "SELECT value FROM entries WHERE id = " + std::to_string(boundary);
    {
        auto database = take(Database::open(
            path, DatabaseOptions{.max_workers = 4, .enable_catalog_wide_consolidation = true}));
        take(database.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, value BIGINT NOT NULL) "
                              "STORAGE HYBRID"));
        std::string seed = "INSERT INTO entries VALUES ";
        for (std::int64_t id = 0; id < count; ++id) {
            if (id != 0) {
                seed += ',';
            }
            seed += '(' + std::to_string(id) + ',' + std::to_string(id) + ')';
        }
        take(database.execute(seed));

        auto reader = take(database.begin_transaction());
        const std::array<Value, 2> patch{replacement, boundary};
        require(take(database.execute("UPDATE entries SET value = ? WHERE id = ?", patch)).affected_rows == 1,
                "point update finds the first row of the second block");

        auto writer = take(database.begin_transaction());
        for (auto id : {count, count + 1}) {
            const std::array<Value, 2> suffix{id, id};
            require(take(writer.execute("INSERT INTO entries VALUES (?, ?)", suffix)).affected_rows == 1,
                    "staged append extends the partial tail");
        }
        success(writer.commit());
        success(database.consolidate());
        require(scalar(reader, at_boundary) == boundary &&
                    scalar(reader, "SELECT COUNT(*) FROM entries") == count &&
                    scalar(database, at_boundary) == replacement,
                "parallel consolidation and new publications preserve the pinned row blocks");
        success(reader.commit());
    }

    {
        auto file = take(storage::paged::File::open(path));
        const auto catalog = take(detail::recover_paged_catalog(*file));
        const auto& table = catalog.tables.at("entries");
        require(table.base && table.base->row_count == static_cast<std::size_t>(count + 2) &&
                    table.delta.empty(),
                "consolidation persists all blocks in the column segment");
    }
    const auto reopened = take(Database::open(path));
    const auto rows = take(reopened.query("SELECT id, value FROM entries ORDER BY id"));
    require(rows.rows.size() == static_cast<std::size_t>(count + 2),
            "reopen preserves the consolidated rows");
    for (std::size_t index = 0; index < rows.rows.size(); ++index) {
        const auto id = static_cast<std::int64_t>(index);
        require(take(rows.rows[index].get<std::int64_t>(0)).get() == id &&
                    take(rows.rows[index].get<std::int64_t>(1)).get() == (id == boundary ? replacement : id),
                "reopen preserves all row keys and the exact changed value");
    }
}

/// Checks the disjoint commit and append merge each publish once.
void validated_appends_reopen_and_merge(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "validated-appends.gsdb";
    {
        auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE a_prefix (id BIGINT PRIMARY KEY)"));
        take(database.execute("CREATE TABLE z_entries (id BIGINT PRIMARY KEY, value BIGINT NOT NULL)"));
        take(database.execute("INSERT INTO a_prefix VALUES (1)"));
        take(database.execute("INSERT INTO z_entries VALUES (1, 10)"));

        auto reader = take(database.begin_transaction());
        auto writer = take(database.begin_transaction());
        take(writer.execute("INSERT INTO z_entries VALUES (2, 20)"));
        require(take(writer.execute("INSERT INTO z_entries VALUES (3, 30)")).affected_rows == 1,
                "an ordered batch extends a previously validated candidate");
        rejects(writer.execute("INSERT INTO z_entries VALUES (4, 40), (5, 1 / 0)"),
                ErrorCode::invalid_argument, "a late expression error rejects the entire batch");
        rejects(writer.execute("INSERT INTO z_entries VALUES (4, 40), (5, ?)"), ErrorCode::invalid_argument,
                "a late missing bind rejects the entire batch");
        const std::array<Value, 1> extra{std::int64_t{777}};
        rejects(writer.execute("INSERT INTO z_entries VALUES (4, 40), (5, 50)", extra),
                ErrorCode::invalid_argument, "an extra bind rejects an otherwise valid batch");
        rejects(writer.execute("INSERT INTO z_entries VALUES (4, 40), (2, 99)"), ErrorCode::constraint,
                "a duplicate after a valid prefix preserves the earlier rows");
        require(scalar(writer, "SELECT COUNT(*) FROM z_entries") == 3 &&
                    scalar(writer, "SELECT SUM(value) FROM z_entries") == 60,
                "each rejected batch leaves the accepted private rows intact");

        take(writer.execute("INSERT INTO z_entries VALUES (4, 40), (5, 50)"));
        take(writer.execute("INSERT INTO z_entries VALUES (0, 0), (7, 70)"));
        take(writer.execute("INSERT INTO z_entries VALUES (8, 80)"));
        rejects(writer.execute("INSERT INTO z_entries VALUES (9, 90), (0, 99)"), ErrorCode::constraint,
                "inserting out of order still checks an earlier key on the next batch");
        take(database.execute("INSERT INTO a_prefix VALUES (2), (3)"));
        success(writer.commit());
        require(scalar(reader, "SELECT COUNT(*) FROM z_entries") == 1 &&
                    scalar(reader, "SELECT COUNT(*) FROM a_prefix") == 1,
                "both commits preserve the reader's pinned snapshot");
        success(reader.commit());
    }
    {
        auto file = take(storage::paged::File::open(path));
        require(take(file->anchor()).generation == 6,
                "the disjoint commit and append merge each publish once");
    }
    auto reopened = take(Database::open(path));
    const auto rows = take(reopened.query("SELECT id, value FROM z_entries ORDER BY id"));
    constexpr std::array<std::int64_t, 8> keys{0, 1, 2, 3, 4, 5, 7, 8};
    require(rows.rows.size() == keys.size(), "reopen preserves the exact number of accepted rows");
    for (std::size_t index = 0; index < keys.size(); ++index) {
        require(take(rows.rows[index].get<std::int64_t>(0)).get() == keys[index] &&
                    take(rows.rows[index].get<std::int64_t>(1)).get() == 10 * keys[index],
                "reopen preserves every accepted key and value");
    }
    require(scalar(reopened, "SELECT COUNT(*) FROM a_prefix") == 3,
            "append merge retains the disjoint commit that shifted the encoding");
}

/// Checks read-your-writes joins base and appended rows.
void validated_appends_with_base() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE entries (id BIGINT, weight DOUBLE, label TEXT, flag BOOLEAN)"));
    take(database.execute("INSERT INTO entries VALUES (1, 1.5, 'seed', TRUE)"));
    success(database.consolidate());
    auto writer = take(database.begin_transaction());
    take(writer.execute("INSERT INTO entries VALUES (2, NULL, 'x', FALSE)"));
    take(writer.execute("CREATE TABLE other_entries (id BIGINT NOT NULL, flag BOOLEAN)"));
    take(writer.execute("INSERT INTO other_entries VALUES (11, TRUE), (12, NULL)"));
    take(writer.execute("INSERT INTO entries VALUES (3, -0.5, NULL, TRUE), (4, 1.25, 'xyz', NULL)"));
    require(scalar(writer, "SELECT COUNT(*) FROM other_entries") == 2,
            "a new private owner and successive appends to both tables retain their geometry");
    const auto result = take(writer.query("SELECT id, weight, label, flag FROM entries ORDER BY id"));
    const std::array<std::vector<Value>, 4> expected{{
        {std::int64_t{1}, 1.5, std::string{"seed"}, true},
        {std::int64_t{2}, std::monostate{}, std::string{"x"}, false},
        {std::int64_t{3}, -0.5, std::monostate{}, true},
        {std::int64_t{4}, 1.25, std::string{"xyz"}, std::monostate{}},
    }};
    require(result.rows.size() == expected.size(), "read-your-writes joins base and appended rows");
    for (std::size_t index = 0; index < expected.size(); ++index) {
        require(result.rows[index].values == expected[index],
                "base and delta retain all encoded value types");
    }
    success(writer.commit());
}

/// Checks distinct new tables are merged without losing another creation.
void absent_observations_and_creation() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    create_pair(database);
    auto observer = take(database.begin_transaction());
    rejects(observer.query("SELECT * FROM missing_table"), ErrorCode::invalid_argument,
            "absent table observation fails as expected");
    take(observer.execute("UPDATE left_table SET value = 1"));
    take(database.execute("CREATE TABLE missing_table (id BIGINT)"));
    rejects(observer.commit(), ErrorCode::conflict, "failed absent read prevents stale write commit");

    auto first = take(database.begin_transaction());
    auto second = take(database.begin_transaction());
    take(first.execute("CREATE TABLE created (id BIGINT PRIMARY KEY)"));
    take(second.execute("CREATE TABLE created (id BIGINT PRIMARY KEY)"));
    take(first.execute("INSERT INTO created VALUES (1)"));
    require(scalar(first, "SELECT COUNT(*) FROM created") == 1, "read own created table");
    success(first.commit());
    rejects(second.commit(), ErrorCode::conflict, "same-name creation races conflict");

    auto left = take(database.begin_transaction());
    auto right = take(database.begin_transaction());
    take(left.execute("CREATE TABLE new_left (id BIGINT)"));
    take(right.execute("CREATE TABLE new_right (id BIGINT)"));
    success(right.commit());
    success(left.commit());
    require(scalar(database, "SELECT COUNT(*) FROM new_left") == 0 &&
                scalar(database, "SELECT COUNT(*) FROM new_right") == 0,
            "distinct new tables are merged without losing another creation");
}

/// Checks observation overflow did not discard an earlier valid statement.
void failed_statements_and_observation_bound() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    create_pair(database);
    auto transaction = take(database.begin_transaction());
    take(transaction.execute("UPDATE left_table SET value = 1"));
    rejects(transaction.execute("INSERT INTO left_table VALUES (2, 2), (1, 3)"), ErrorCode::constraint,
            "later invalid row preserves candidate");
    rejects(transaction.execute("UPDATE right_table SET value = 'wrong'"), ErrorCode::constraint,
            "failed write observes another table");
    take(database.execute("UPDATE right_table SET value = 4"));
    require(scalar(transaction, "SELECT COUNT(*) FROM left_table") == 1,
            "failed statement left previous successful statement intact");
    rejects(transaction.commit(), ErrorCode::conflict, "failed write observation is validated");
    require(scalar(database, "SELECT value FROM left_table") == 0,
            "dependency conflict discards all transaction-private writes");

    auto bounded = take(database.begin_transaction());
    take(bounded.execute("UPDATE left_table SET value = 9"));
    for (std::size_t index = 0; index < 255; ++index) {
        rejects(bounded.query("SELECT * FROM absent_" + std::to_string(index)), ErrorCode::invalid_argument,
                "failed missing-table reads consume a bounded observation slot");
    }
    rejects(bounded.query("SELECT * FROM one_name_too_many"), ErrorCode::limit,
            "observation set rejects its 257th distinct name");
    require(scalar(bounded, "SELECT value FROM left_table") == 9,
            "repeated admitted table remains accessible at the observation cap");
    success(bounded.commit());
    require(scalar(database, "SELECT value FROM left_table") == 9,
            "observation overflow did not discard an earlier valid statement");
}

/// Checks that merged admission failure preserves the preceding successful commit.
void merged_catalog_admission() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    auto setup = take(database.begin_transaction());
    for (std::size_t index = 0; index < 127; ++index) {
        take(setup.execute("CREATE TABLE initial_" + std::to_string(index) + " (id BIGINT)"));
    }
    success(setup.commit());
    auto first = take(database.begin_transaction());
    auto second = take(database.begin_transaction());
    take(first.execute("CREATE TABLE accepted (id BIGINT)"));
    take(second.execute("CREATE TABLE beyond_limit (id BIGINT)"));
    take(second.execute("INSERT INTO beyond_limit VALUES (6)"));
    take(second.execute("INSERT INTO beyond_limit VALUES (7)"));
    success(first.commit());
    rejects(second.commit(), ErrorCode::limit, "merged catalog rechecks the global table limit");
    require(scalar(second, "SELECT COUNT(*) FROM beyond_limit") == 2,
            "pre-persistence admission failure retains the previously accepted appends");
    second.rollback();
    require(scalar(database, "SELECT COUNT(*) FROM accepted") == 0,
            "merged admission failure preserves the preceding successful commit");
    rejects(database.query("SELECT * FROM beyond_limit"), ErrorCode::invalid_argument,
            "over-limit merge was never published");
}

/// Checks consolidation revisions invalidate prior table writers.
void consolidation_dependencies() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    create_pair(database);
    auto pending = take(database.begin_transaction());
    take(pending.execute("UPDATE left_table SET value = 1"));
    auto old = take(database.begin_transaction());
    success(database.consolidate());
    rejects(pending.commit(), ErrorCode::conflict, "consolidation revisions invalidate prior table writers");
    require(scalar(old, "SELECT value FROM left_table") == 0, "consolidation retains pinned readers");
    auto first = take(database.begin_transaction());
    auto second = take(database.begin_transaction());
    take(first.execute("UPDATE left_table SET value = 2"));
    take(second.execute("UPDATE right_table SET value = 3"));
    success(first.commit());
    success(second.commit());
    require(scalar(database, "SELECT value FROM left_table") == 2 &&
                scalar(database, "SELECT value FROM right_table") == 3,
            "disjoint writes still merge after consolidated storage");

    auto empty = take(Database::open(":memory:"));
    auto creator = take(empty.begin_transaction());
    take(creator.execute("CREATE TABLE later (id BIGINT)"));
    success(empty.consolidate());
    success(creator.commit());
}

/// Keeps pending writers on skipped tables eligible across a real consolidation.
void consolidation_skips_unselected_tables(const Scratch& scratch) {
    using namespace glifistore;
    for (const bool catalog_wide : {false, true}) {
        for (const bool durable : {false, true}) {
            const auto path =
                durable ? scratch.path() / (catalog_wide ? "eligible-wide.gsdb" : "eligible-table.gsdb")
                        : std::filesystem::path{":memory:"};
            DatabaseOptions options{.max_workers = 4, .enable_catalog_wide_consolidation = catalog_wide};
            options.parallel_thresholds.catalog_consolidation_min_cells = 1;
            options.parallel_thresholds.consolidation_min_rows = 1;
            const auto check_values = [durable](const Database& database) {
                require(scalar(database, "SELECT value FROM fixed_rows WHERE id = 1") == 11 &&
                            scalar(database, "SELECT SUM(value) FROM column_base") == 41 &&
                            scalar(database, "SELECT SUM(value) FROM active_delta") == (durable ? 1109 : 210),
                        "consolidation and both disjoint writes preserve exact values");
            };
            {
                auto database = take(Database::open(path, options));
                take(database.execute(
                    "CREATE TABLE fixed_rows (id BIGINT PRIMARY KEY, value BIGINT NOT NULL) STORAGE ROW"));
                take(database.execute("CREATE TABLE column_base "
                                      "(id BIGINT PRIMARY KEY, value BIGINT NOT NULL) STORAGE COLUMN"));
                take(database.execute("INSERT INTO fixed_rows VALUES (1, 10)"));
                take(database.execute("INSERT INTO column_base VALUES (1, 20)"));
                success(database.consolidate());
                take(database.execute("CREATE TABLE active_delta "
                                      "(id BIGINT PRIMARY KEY, value BIGINT NOT NULL) STORAGE HYBRID"));
                take(database.execute("INSERT INTO active_delta VALUES (1, 100), (2, 110)"));

                auto reader = take(database.begin_transaction());
                auto row_writer = take(database.begin_transaction());
                auto column_writer = take(database.begin_transaction());
                auto eligible_writer = take(database.begin_transaction());
                take(row_writer.execute("UPDATE fixed_rows SET value = 11 WHERE id = 1"));
                take(column_writer.execute("INSERT INTO column_base VALUES (2, 21)"));
                take(eligible_writer.execute("UPDATE active_delta SET value = 999 WHERE id = 1"));

                success(database.consolidate());
                require(row_writer.commit().has_value(), "real consolidation preserves a skipped ROW writer");
                require(column_writer.commit().has_value(),
                        "real consolidation preserves a writer on an already consolidated COLUMN");
                if (durable) {
                    success(eligible_writer.commit());
                } else {
                    rejects(eligible_writer.commit(), ErrorCode::conflict,
                            "ordinary resident table retains the consolidation revision conflict");
                }
                require(scalar(reader, "SELECT value FROM fixed_rows WHERE id = 1") == 10 &&
                            scalar(reader, "SELECT SUM(value) FROM column_base") == 20 &&
                            scalar(reader, "SELECT SUM(value) FROM active_delta") == 210,
                        "the pinned reader retains its pre-consolidation rows");
                check_values(database);
            }
            if (durable) {
                {
                    auto file = take(storage::paged::File::open(path));
                    const auto catalog = take(detail::recover_paged_catalog(*file));
                    const auto& row = catalog.tables.at("fixed_rows");
                    const auto& column = catalog.tables.at("column_base");
                    const auto& active = catalog.tables.at("active_delta");
                    require(!row.base && row.delta.size() == 1 && column.base &&
                                column.base->row_count == 1 && column.delta.size() == 1 && active.base &&
                                active.base->row_count == 2 && active.delta.empty(),
                            "durable consolidation moves only the selected delta into its column base");
                }
                check_values(take(Database::open(path, options)));
            }
        }
    }
}

/// Checks that no-op consolidation retains pinned rows, the pending write and the column base.
void no_op_consolidation(const Scratch& scratch) {
    using namespace glifistore;
    for (const bool catalog_wide : {false, true}) {
        const auto path = scratch.path() / (catalog_wide ? "compact-wide.gsdb" : "compact-table.gsdb");
        {
            auto database = take(Database::open(
                path, DatabaseOptions{.max_workers = 4, .enable_catalog_wide_consolidation = catalog_wide}));
            take(database.execute("CREATE TABLE retained_rows (value BIGINT) STORAGE ROW"));
            take(database.execute("INSERT INTO retained_rows VALUES (10)"));
            success(database.consolidate());
            take(database.execute("CREATE TABLE retained_columns (value BIGINT) STORAGE COLUMN"));
            take(database.execute("INSERT INTO retained_columns VALUES (20)"));
            success(database.consolidate());

            auto reader = take(database.begin_transaction());
            auto writer = take(database.begin_transaction());
            take(writer.execute("UPDATE retained_rows SET value = 11"));
            success(database.consolidate());
            success(writer.commit());
            success(database.consolidate());
            require(scalar(reader, "SELECT value FROM retained_rows") == 10 &&
                        scalar(database, "SELECT value FROM retained_rows") == 11 &&
                        scalar(database, "SELECT value FROM retained_columns") == 20,
                    "no-op consolidation retains pinned rows, the pending write and the column base");
        }
        auto file = take(storage::paged::File::open(path));
        require(take(file->anchor()).generation == 6,
                "only four setup statements, the real consolidation and the row update publish");
    }
}

/// Complete one bounded four-client schedule, including a clean exit from a failed phase.
template <typename Step>
    requires std::invocable<const Step&, std::size_t, std::int64_t>
void concurrent_rounds(std::int64_t rounds, const Step& step) {
    constexpr std::size_t participants = 4;
    std::barrier phases(static_cast<std::ptrdiff_t>(participants));
    std::array<std::exception_ptr, participants> failures{};
    std::vector<std::jthread> threads;
    threads.reserve(participants);
    try {
        for (std::size_t lane = 0; lane < participants; ++lane) {
            threads.emplace_back([&, lane] {
                try {
                    for (std::int64_t round = 0; round < rounds; ++round) {
                        phases.arrive_and_wait();
                        step(lane, round);
                        phases.arrive_and_wait();
                    }
                } catch (...) {
                    failures[lane] = std::current_exception();
                    phases.arrive_and_drop();
                }
            });
        }
    } catch (...) {
        for (std::size_t missing = threads.size(); missing < participants; ++missing) {
            phases.arrive_and_drop();
        }
        throw;
    }
    threads.clear();
    for (const auto& failure : failures) {
        if (failure) {
            std::rethrow_exception(failure);
        }
    }
}

/// Share one immutable SELECT across independent bindings and a pinned predecessor during publication.
void concurrent_prepared_reads(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::int64_t rounds = 8;
    auto db = take(Database::open(scratch.path() / "prepared-readers.gsdb", {.max_workers = 4}));
    take(db.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, score BIGINT NOT NULL) STORAGE ROW"));
    take(db.execute("INSERT INTO entries VALUES (1,11),(2,22)"));
    const auto statement = [&] {
        std::string source = "SELECT score FROM entries WHERE id = ?";
        const auto parsed = take(db.prepare(source));
        source.assign(source.size(), '!');
        return parsed;
    }();
    const auto copy = statement;
    auto pinned = take(db.begin_transaction());
    const auto read = [&](auto& owner, std::int64_t key) {
        const std::array<Value, 1> arguments{key};
        const auto result = take(owner.query(statement, std::span<const Value>{arguments}));
        require(result.rows.size() == 1 && result.rows.front().values.size() == 1,
                "each prepared invocation returns one matching cell");
        return take(result.rows.front().template get<std::int64_t>(0)).get();
    };
    require(read(pinned, 1) == 11, "the private reader owns the initial generation");
    concurrent_rounds(rounds, [&](std::size_t lane, std::int64_t round) {
        if (lane < 2) {
            const auto key = static_cast<std::int64_t>(lane + 1);
            const auto before = 11 * key + 100 * round;
            const auto value = read(db, key);
            require(value == before || value == before + 100,
                    "a one-shot reader sees its own binding in one reachable generation");
        } else if (lane == 2) {
            const auto key = 1 + round % 2;
            require(read(pinned, key) == 11 * key,
                    "the prepared tree must not capture a newer SQL generation");
        } else {
            const auto result = take(db.execute("UPDATE entries SET score = score + 100"));
            require(result.affected_rows == 2, "one publication advances both scores");
        }
    });
    const std::array<Value, 1> second{std::int64_t{2}};
    const auto latest = take(db.query(copy, std::span<const Value>{second}));
    require(latest.rows.size() == 1, "the copied handle still resolves its input key");
    const auto score = take(latest.rows.front().get<std::int64_t>(0)).get();
    require(score == 22 + 100 * rounds && read(pinned, 2) == 22,
            "a copied program owns syntax independently of both source bytes and the retained snapshot");
    success(pinned.commit());
}

/// Race column placement and checkpoint settlement against short writes and two analytical views.
void durable_mixed_publications(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::int64_t rows = 512;
    constexpr std::int64_t cycles = 3;
    const auto path = scratch.path() / "mixed-publications.gsdb";
    constexpr DatabaseOptions options{.max_workers = 4,
                                      .enable_paged_consolidation = true,
                                      .enable_deferred_checkpoint = true,
                                      .enable_automatic_group_commit = false};
    // Both sums come from one statement. A split publication would expose the wrong pair.
    const auto joined = [](auto& owner) {
        const auto result = take(owner.query("SELECT COUNT(*),SUM(f.qty),SUM(w.fee) FROM facts f "
                                             "JOIN weights w ON f.id = w.id"));
        require(result.rows.size() == 1 && result.rows.front().values.size() == 3,
                "the joined aggregate has one complete result");
        const auto& row = result.rows.front();
        return std::array{take(row.template get<std::int64_t>(0)).get(),
                          take(row.template get<std::int64_t>(1)).get(),
                          take(row.template get<std::int64_t>(2)).get()};
    };
    const auto expected = [](std::int64_t cycle, std::int64_t adjustment) {
        return std::array{std::int64_t{2}, 2 + cycle, 300 + 10 * cycle + adjustment};
    };
    constexpr auto aggregate = "SELECT SUM(qty) FROM facts";
    {
        auto db = take(Database::open(path, options));
        auto seed = take(db.begin_transaction());
        take(seed.execute("CREATE TABLE facts (id BIGINT PRIMARY KEY, qty BIGINT NOT NULL) STORAGE COLUMN"));
        take(seed.execute("CREATE TABLE weights (id BIGINT PRIMARY KEY, fee BIGINT NOT NULL) STORAGE ROW"));
        std::string insert = "INSERT INTO facts VALUES ";
        for (std::int64_t id = 1; id <= rows; ++id) {
            if (id > 1) {
                insert += ',';
            }
            insert += '(' + std::to_string(id) + ",1)";
        }
        take(seed.execute(insert));
        take(seed.execute("INSERT INTO weights VALUES (1,100),(2,200)"));
        success(seed.commit());
        success(db.consolidate());
        success(db.checkpoint());
        auto pinned = take(db.begin_transaction());
        require(joined(pinned) == expected(0, 0), "the reader starts on the placed predecessor");

        concurrent_rounds(4 * cycles, [&](std::size_t lane, std::int64_t step) {
            const auto cycle = step / 4;
            const auto phase = step % 4;
            if (lane == 0) {
                require(joined(pinned) == expected(0, 0) && scalar(pinned, aggregate) == rows,
                        "the original aggregate and join retain the same registered predecessor");
            } else if (lane == 1) {
                const auto visible = joined(db);
                const auto before = expected(cycle, cycle);
                const auto published = expected(cycle + 1, cycle);
                const auto settled = expected(cycle + 1, cycle + 1);
                const bool admitted = (phase == 0 && visible == before) ||
                                      (phase != 3 && visible == published) ||
                                      (phase >= 2 && visible == settled);
                require(admitted, "the current join cannot mix revisions of one two-table transaction");
                if (phase == 3) {
                    require(scalar(db, aggregate) == rows + cycle + 1, "placement preserves the exact sum");
                }
            } else if (lane == 2 && phase == 0) {
                auto writer = take(db.begin_transaction());
                take(writer.execute("UPDATE facts SET qty = qty + 1 WHERE id = 1"));
                take(writer.execute("UPDATE weights SET fee = fee + 10 WHERE id = 1"));
                success(writer.commit());
            } else if (lane == 2 && phase == 2) {
                // A disjoint ROW publication can precede, overlap or follow physical staging.
                auto writer = take(db.begin_transaction());
                take(writer.execute("UPDATE weights SET fee = fee + 1 WHERE id = 2"));
                success(writer.commit());
            } else if (lane == 3 && phase == 0) {
                require(!take(db.checkpoint_if_needed(std::numeric_limits<std::size_t>::max())),
                        "an unreachable threshold preserves any arriving publication debt");
            } else if (lane == 3 && phase == 2) {
                success(db.consolidate());
            } else if (lane == 3) {
                require(take(db.checkpoint_if_needed(1)) && !take(db.checkpoint_if_needed(1)),
                        "one admitted settlement drains all acknowledged records");
                rejects(db.reclaim_pages(), ErrorCode::busy,
                        "retirement cannot reuse a pinned reader's pages");
            }
        });
        require(joined(pinned) == expected(0, 0), "the retained predecessor survives every maintenance pass");
        pinned.rollback();
        require(take(db.reclaim_pages()) != 0, "dropping the predecessor permits a checked reserve census");
        success(db.checkpoint());
        success(db.check_integrity());
    }
    {
        const auto file = take(storage::paged::File::open(path));
        const auto catalog = take(detail::recover_paged_catalog(*file));
        const auto& facts = catalog.tables.at("facts");
        require(facts.base && facts.base->row_count == static_cast<std::size_t>(rows) && facts.delta.empty(),
                "the recovered physical segment covers every live analytical row");
    }
    auto reopened = take(Database::open(path, options));
    require(joined(reopened) == expected(cycles, cycles) && scalar(reopened, aggregate) == rows + cycles &&
                !take(reopened.checkpoint_if_needed(1)),
            "reopen exposes the exact logical successor with no outstanding redo");
    success(reopened.check_integrity());
}

/// Starts disjoint writers together and checks every committed table against its owner.
void threaded_disjoint_writers(const std::filesystem::path& path) {
    using namespace glifistore;
    constexpr std::size_t workers = 4;
    constexpr std::size_t rounds = 12;
    auto database = take(Database::open(path));
    for (std::size_t worker = 0; worker < workers; ++worker) {
        take(database.execute("CREATE TABLE worker_" + std::to_string(worker) +
                              " (id BIGINT PRIMARY KEY, value BIGINT)"));
        take(database.execute("INSERT INTO worker_" + std::to_string(worker) + " VALUES (1, 0)"));
    }
    std::barrier phases(static_cast<std::ptrdiff_t>(workers));
    std::array<std::exception_ptr, workers> failures{};
    std::vector<std::jthread> threads;
    threads.reserve(workers);
    try {
        for (std::size_t worker = 0; worker < workers; ++worker) {
            threads.emplace_back([&, worker] {
                try {
                    const auto name = "worker_" + std::to_string(worker);
                    for (std::size_t round = 0; round < rounds; ++round) {
                        auto transaction = take(database.begin_transaction());
                        take(transaction.execute("UPDATE " + name + " SET value = value + 1"));
                        phases.arrive_and_wait();
                        success(transaction.commit());
                        phases.arrive_and_wait();
                    }
                } catch (...) {
                    failures[worker] = std::current_exception();
                    phases.arrive_and_drop();
                }
            });
        }
    } catch (...) {
        // Release participants that could not be started before joining the existing ones.
        for (std::size_t missing = threads.size(); missing < workers; ++missing) {
            phases.arrive_and_drop();
        }
        throw;
    }
    threads.clear();
    for (const auto& failure : failures) {
        if (failure) {
            std::rethrow_exception(failure);
        }
    }
    for (std::size_t worker = 0; worker < workers; ++worker) {
        require(scalar(database, "SELECT value FROM worker_" + std::to_string(worker)) ==
                    static_cast<std::int64_t>(rounds),
                "all disjoint threaded writers commit without retries or lost updates");
    }
}

/// Checks that file reopen preserves both merged commits despite retained terminal handle.
void file_reopen_and_terminal_ownership(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "reopen.gsdb";
    std::optional<Transaction> retained;
    {
        auto database = take(Database::open(path));
        create_pair(database);
        retained.emplace(take(database.begin_transaction()));
        take(retained->execute("UPDATE left_table SET value = 7"));
        auto right = take(database.begin_transaction());
        take(right.execute("UPDATE right_table SET value = 8"));
        success(right.commit());
        success(retained->commit());
    }
    auto reopened = take(Database::open(path));
    require(scalar(reopened, "SELECT value FROM left_table") == 7 &&
                scalar(reopened, "SELECT value FROM right_table") == 8,
            "file reopen preserves both merged commits despite retained terminal handle");
    auto first = take(reopened.begin_transaction());
    auto second = take(reopened.begin_transaction());
    take(first.execute("UPDATE left_table SET value = 9"));
    take(second.execute("UPDATE right_table SET value = 10"));
    success(first.commit());
    success(second.commit());
    require(scalar(reopened, "SELECT value FROM left_table") == 9 &&
                scalar(reopened, "SELECT value FROM right_table") == 10,
            "transient revision initialization after reopen admits disjoint writers");
}

/// Check that packed deletes, sparse point edits and reopen use the same visible row coordinates.
void packed_primary_file_gaps(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.path() / "packed-primary-gaps.gsdb";
    {
        const auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE sample (score BIGINT NOT NULL, id BIGINT PRIMARY KEY)"));
        auto writer = take(database.begin_transaction());
        for (std::int64_t id = 0; id < 130; ++id) {
            take(writer.execute("INSERT INTO sample VALUES (?, ?)", 10 * id, id));
        }
        success(writer.commit());
    }
    {
        const auto database = take(Database::open(path));
        auto pinned = take(database.begin_transaction());
        auto writer = take(database.begin_transaction());
        require(take(writer.execute("DELETE FROM sample WHERE id = 63")).affected_rows == 1 &&
                    take(writer.execute("DELETE FROM sample WHERE id = 64")).affected_rows == 1 &&
                    take(writer.execute("UPDATE sample SET score = 671 WHERE id = 65")).affected_rows == 1,
                "packed point edits translate gaps across an integer block boundary");
        take(writer.execute("INSERT INTO sample VALUES (1300, 130)"));
        success(writer.commit());
        require(take(database.execute("UPDATE sample SET score = 902 WHERE id = 65")).affected_rows == 1,
                "a fixed persisted offset still resolves the surviving packed row");
        require(scalar(pinned, "SELECT COUNT(*) FROM sample") == 130 &&
                    scalar(pinned, "SELECT score FROM sample WHERE id = 65") == 650,
                "packed mutation preserves the pinned row values");
    }
    const auto reopened = take(Database::open(path));
    const auto result = take(reopened.query("SELECT id, score FROM sample ORDER BY id"));
    require(result.rows.size() == 129, "encoding skips both masked native rows");
    for (std::size_t row = 0; row < result.rows.size(); ++row) {
        const auto id = static_cast<std::int64_t>(row + (row >= 63 ? 2 : 0));
        const auto score = id == 65 ? 902 : 10 * id;
        require(take(result.rows[row].get<std::int64_t>(0)).get() == id &&
                    take(result.rows[row].get<std::int64_t>(1)).get() == score,
                "reopen preserves every packed key and the patched scalar");
    }
}

/// Verify unsorted point deletions preserve both encounter and key coordinates in each owner.
void permuted_primary_deletions() {
    using namespace glifistore;
    constexpr std::size_t count = 521;
    const auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE permuted (id BIGINT PRIMARY KEY, score BIGINT NOT NULL)"));
    std::array<std::int64_t, count> scores{};
    std::array<bool, count> present{};
    std::string insert = "INSERT INTO permuted VALUES ";
    std::vector<Value> values;
    for (std::size_t row = 0; row < count; ++row) {
        const auto key = (row * 37) % count;
        scores[key] = static_cast<std::int64_t>(row);
        present[key] = true;
        if (row != 0) {
            insert += ',';
        }
        insert += "(?, ?)";
        values.emplace_back(static_cast<std::int64_t>(key));
        values.emplace_back(scores[key]);
    }
    take(database.execute(insert, std::span<const Value>{values}));
    auto pinned = take(database.begin_transaction());
    auto writer = take(database.begin_transaction());
    constexpr auto erase = "DELETE FROM permuted WHERE id = ?";
    constexpr auto lookup = "SELECT score FROM permuted WHERE id = ?";
    const auto remove = [&](std::size_t key) {
        const std::array<Value, 1> arguments{static_cast<std::int64_t>(key)};
        require(take(writer.execute(erase, std::span<const Value>{arguments})).affected_rows == 1,
                "the live key is removed once");
        present[key] = false;
        require(take(writer.query(lookup, arguments)).rows.empty(),
                "the removed key is absent in the private lookup");
    };
    for (const auto key : {0U, 1U, 2U, 520U, 519U, 37U, 74U, 111U}) {
        remove(key);
    }
    require(take(writer.execute(erase, std::int64_t{1})).affected_rows == 0,
            "a repeated deletion uses a checked miss");
    for (std::size_t key = 0; key < count; ++key) {
        const std::array<Value, 1> arguments{static_cast<std::int64_t>(key)};
        const auto hit = take(writer.query(lookup, arguments));
        require(!present[key] ? hit.rows.empty()
                              : hit.rows.size() == 1 &&
                                    take(hit.rows.front().get<std::int64_t>(0)).get() == scores[key],
                "the fragmented permutation resolves exact survivors and misses");
    }

    std::size_t removed = 8;
    for (std::size_t key = 3; removed <= detail::DeltaRows::kRowsPerBlock; ++key) {
        if (present[key]) {
            remove(key);
            ++removed;
        }
    }
    require(take(writer.execute("UPDATE permuted SET score = -1 WHERE id = 128")).affected_rows == 1,
            "point edits after the gap-limit rebuild still find the surviving key");
    success(writer.commit());
    require(scalar(database, "SELECT COUNT(*) FROM permuted") == static_cast<std::int64_t>(count - removed) &&
                scalar(database, "SELECT score FROM permuted WHERE id = 128") == -1 &&
                scalar(pinned, "SELECT score FROM permuted WHERE id = 128") == scores[128] &&
                scalar(pinned, "SELECT score FROM permuted WHERE id = 1") == scores[1],
            "the successor and pinned predecessor retain their separate key order");
}

/// Verify physical borrowing and logical fallback when released TEXT rows mask original slots.
void permuted_text_row_coordinates() {
    using namespace glifistore;
    constexpr std::size_t count = 271;
    detail::Table original;
    original.columns = {{"key", SqlType::text, true, false, 0}};
    const auto key_at = [](std::size_t row) -> Value {
        return "key whose owned bytes overflow inline text capacity " + std::to_string(count - row);
    };
    for (std::size_t row = 0; row < count; ++row) {
        original.delta.push_back(Row{{key_at(row)}});
    }
    for (const bool initially_gapped : {false, true}) {
        auto table = original;
        if (initially_gapped) {
            require(table.delta.erase_one(0), "remove a physical row before building the permutation");
        }
        table.memory_primary_key = take(detail::build_memory_primary_key(table, 0, false));
        const auto pinned = table;
        for (const auto original_row : {3U, 1U, 64U}) {
            const auto key = key_at(original_row);
            const auto found = detail::probe_memory_primary_key(table, key);
            require(found.admitted && found.row, "the boxed key has a live deletion coordinate");
            auto successor = take(detail::prepare_primary_key_after_delete(table, *found.row));
            require(successor.order == pinned.memory_primary_key->order && successor.deletions,
                    "the successor shares the permutation before masking the boxed key");
            require(table.delta.erase_one(*found.row), "the removed TEXT slot releases its owned key");
            table.memory_primary_key = std::move(successor);
        }
        std::size_t live = 0;
        for (std::size_t row = 0; row < count; ++row) {
            const auto key = key_at(row);
            const auto found = detail::probe_memory_primary_key(table, key);
            const auto old = detail::probe_memory_primary_key(pinned, key);
            const bool missing = (initially_gapped && row == 0) || row == 1 || row == 3 || row == 64;
            require(found.admitted && found.row == (missing ? std::nullopt : std::optional{live}) &&
                        old.admitted &&
                        old.row == (initially_gapped && row == 0 ? std::nullopt
                                                                 : std::optional{row - initially_gapped}),
                    "both boxed owners resolve exact positions without reading an erased key");
            live += !missing;
        }
    }
}

} // namespace

/// Runs snapshot visibility, write conflicts and durable transaction cases.
int main() {
    try {
        const Scratch scratch;
        disjoint_same_snapshot(":memory:");
        disjoint_same_snapshot(scratch.path() / "disjoint.gsdb");
        fixed_width_point_commits(scratch);
        variable_width_point_commits(scratch);
        point_batch_limit_falls_back(scratch);
        blocked_rows_survive_consolidation(scratch);
        validated_appends_reopen_and_merge(scratch);
        validated_appends_with_base();
        same_table_and_dependency_conflicts();
        integral_parameter_domains();
        text_parameter_domains();
        parameter_conversion_failures();
        valueless_parameter_admission();
        one_shot_read_admission(scratch);
        absent_observations_and_creation();
        failed_statements_and_observation_bound();
        merged_catalog_admission();
        consolidation_dependencies();
        consolidation_skips_unselected_tables(scratch);
        no_op_consolidation(scratch);
        concurrent_prepared_reads(scratch);
        durable_mixed_publications(scratch);
        threaded_disjoint_writers(":memory:");
        threaded_disjoint_writers(scratch.path() / "threaded.gsdb");
        file_reopen_and_terminal_ownership(scratch);
        packed_primary_file_gaps(scratch);
        permuted_primary_deletions();
        permuted_text_row_coordinates();
        std::cout << "concurrent table writer tests passed\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
