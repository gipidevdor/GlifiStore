#include "glifistore/core/codec.hpp"
#include "glifistore/database.hpp"
#include "glifistore/storage/snapshot_file.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <memory>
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

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T>
T take(glifistore::Result<T> result, std::source_location location = std::source_location::current()) {
    if (!result) {
        throw std::runtime_error(result.error().message + " at test line " + std::to_string(location.line()));
    }
    return std::move(*result);
}

void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

struct Scratch {
    std::filesystem::path directory;

    Scratch() {
        const char* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const char* home = std::getenv("HOME");
        require(configured || home, "set GLIFISTORE_TEST_DIRECTORY");
        auto root = configured ? std::filesystem::path(configured)
                               : std::filesystem::path(home) / ".cache/glifistore-tests";
        directory =
            root / ("engine-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        require(std::filesystem::create_directories(directory), "create test scratch");
    }

    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }
};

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

void persistence(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.directory / "database.gsdb";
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
    const auto released_path = scratch.directory / "released.gsdb";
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

void native_bigint_delta(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.directory / "native-bigint-delta.gsdb";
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

void staged_native_bigint_batch(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.directory / "native-bigint-batch.gsdb";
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

void durable_paged_point_queries(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.directory / "paged-point-queries.gsdb";
    const auto expect_layout = [&](std::byte version) {
        auto file = take(storage::SnapshotFile::open(path));
        const auto snapshot = take(file->read());
        require(snapshot.payload.size() >= 8 && snapshot.payload[7] == version,
                "the catalog payload identifies its ordinary or paged representation");
        if (version == std::byte{'2'}) {
            require(snapshot.payload.size() == 3 * storage::kSnapshotPageBytes,
                    "the opted-in file stores a catalog, row page and point index in one snapshot");
        }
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
    expect_layout(std::byte{'1'});
    {
        auto database = take(Database::open(path, DatabaseOptions{.enable_paged_bigint_rows = true}));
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
    expect_layout(std::byte{'2'});
    {
        auto reopened = take(Database::open(path));
        expect_point(reopened, 0, 22);
        expect_point(reopened, 12, 120);
        take(reopened.execute("UPDATE page_items SET n = 23 WHERE id = 0"));
        expect_point(reopened, 0, 23);
    }
    expect_layout(std::byte{'2'});
    {
        auto reopened = take(Database::open(path));
        auto pinned = take(reopened.begin_transaction());
        take(reopened.execute("CREATE TABLE companion (id BIGINT PRIMARY KEY) STORAGE ROW"));
        take(reopened.execute("UPDATE page_items SET n = 24 WHERE id = 0"));
        expect_point(reopened, 0, 24);
        expect_point(pinned, 0, 23);
    }
    expect_layout(std::byte{'1'});
    auto ordinary = take(Database::open(path));
    expect_point(ordinary, 0, 24);
    require(take(ordinary.query("SELECT id FROM companion")).rows.empty(),
            "an ineligible new catalog reopens with both tables and ordinary row storage");
}

void multipage_catalog_point_queries(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.directory / "multipage-point-queries.gsdb";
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
    const auto check_layout = [&](std::uint32_t pages) {
        auto file = take(storage::SnapshotFile::open(path));
        const auto raw = take(file->read());
        const auto bytes = std::span(raw.payload);
        constexpr std::string_view magic = "GSCAT003";
        require(bytes.size() == (pages + 2) * storage::kSnapshotPageBytes &&
                    std::ranges::equal(bytes.first(magic.size()), std::as_bytes(std::span(magic))) &&
                    take(core::read_le<std::uint32_t>(bytes, 36)) == pages &&
                    take(core::read_le<std::uint64_t>(bytes, 24)) == pages + 2,
                "the persisted leaf follows exactly the admitted record pages");
        return raw.generation;
    };

    {
        auto database = take(Database::open(path, DatabaseOptions{.enable_paged_bigint_rows = true}));
        take(database.execute("CREATE TABLE entries (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL, "
                              "label TEXT NOT NULL) STORAGE ROW"));
        auto writer = take(database.begin_transaction());
        for (std::size_t row = 0; row < 3; ++row) {
            take(writer.execute("INSERT INTO entries VALUES (?, ?, ?)", keys[row], 10, label(row)));
        }
        success(writer.commit());
    }
    const auto original_generation = check_layout(3);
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
    require(check_layout(4) == original_generation + 2,
            "a sparse batch and a growing insert each publish one generation");
    auto reopened = take(Database::open(path));
    check_point(reopened, 0, 91);
    check_point(reopened, 1, 10);
    check_point(reopened, 2, 93);
    check_point(reopened, 3, 94);
}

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

void select_ordering(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.directory / "ordering.gsdb";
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

    std::string projection = "SELECT COUNT(*)";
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
    require(!exhausted && exhausted.error().code == ErrorCode::limit &&
                exhausted.error().message == "statement exceeds 10 million execution steps",
            "grouped TEXT key work draws from the aggregate work budget");
    const auto admitted = take(database.query("SELECT COUNT(*) FROM grouped_work GROUP BY label"));
    require(admitted.rows.size() == 1 && admitted.rows[0].values == std::vector<Value>{std::int64_t{2500}},
            "a later grouped query sees the same base and delta after work rejection");
}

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

void parallel_select_materialization(const Scratch& scratch) {
    using namespace glifistore;
    constexpr std::int64_t base_rows = 1031;
    constexpr DatabaseOptions options{.max_workers = 4,
                                      .enable_parallel_queries = true,
                                      .enable_catalog_wide_consolidation = true,
                                      .enable_parallel_select_scans = false};
    const auto path = scratch.directory / "parallel-engine.gsdb";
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

void memory_primary_key_updates() {
    using namespace glifistore;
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

void contiguous_column_count_budget(glifistore::DatabaseOptions options) {
    using namespace glifistore;
    auto database = take(Database::open(":memory:", options));
    take(database.execute("CREATE TABLE counted (n BIGINT) STORAGE HYBRID"));
    const auto count = [&] {
        const auto result = take(database.query("SELECT COUNT(n) FROM counted"));
        return take(result.rows.front().get<std::int64_t>(0)).get();
    };
    require(count() == 0, "COUNT over an empty group returns zero");
    std::string insert = "INSERT INTO counted VALUES (NULL)";
    for (std::size_t row = 1; row < 781; ++row) {
        insert += ", (1)";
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
    const auto exact = take(database.query(projection + ", COUNT(n) FROM counted"));
    require(exact.rows.size() == 1 && exact.rows.front().values.size() == 3200 &&
                std::ranges::all_of(exact.rows.front().values,
                                    [](const Value& value) { return value == Value{std::int64_t{1560}}; }),
            "contiguous COUNT preserves NULL handling and the exact aggregate work limit");

    const auto exhausted = database.query(projection + (options.enable_parallel_select_scans
                                                            ? ", COUNT(n), COUNT(*) FROM counted"
                                                            : ", 0, COUNT(n) FROM counted"));
    require(!exhausted && exhausted.error().code == ErrorCode::limit &&
                exhausted.error().message == "statement exceeds 10 million execution steps",
            "contiguous COUNT reports when the remaining budget cannot cover the next projection");
}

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

void column_statistics_pruning(const Scratch& scratch) {
    using namespace glifistore;
    const auto path = scratch.directory / "column-bounds.gsdb";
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
            require(ordinary.rows.size() == 1 && reference.rows.size() == 1 &&
                        ordinary.rows.front().values == std::vector<Value>{expected} &&
                        ordinary.rows.front().values == reference.rows.front().values,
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
        const auto incompatible = db.query(prefix + "n = 'text' FETCH FIRST 0 ROWS ONLY");
        require(!incompatible &&
                    incompatible.error().message == "comparison requires compatible operand types",
                "binding errors still precede zero FETCH");
    };

    for (const bool workers : {false, true}) {
        auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 2,
                                                                  .enable_parallel_queries = workers,
                                                                  .enable_parallel_select_scans = false}));
        take(db.execute("CREATE TABLE candidates (k BIGINT, n BIGINT) STORAGE HYBRID"));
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

void parallel_select_counts() {
    using namespace glifistore;
    constexpr DatabaseOptions defaults;
    static_assert(defaults.enable_parallel_select_scans && defaults.enable_parallel_consolidation_ranges &&
                  defaults.enable_parallel_snapshot_pages && defaults.enable_parallel_snapshot_checksum &&
                  defaults.enable_parallel_wal_frames);
    DatabaseOptions parallel{.max_workers = 16, .enable_parallel_queries = true};
    parallel.parallel_thresholds.select_scan_min_rows = 5;
    auto one_worker = parallel;
    one_worker.max_workers = 1;
    auto below_threshold = parallel;
    below_threshold.parallel_thresholds.select_scan_min_rows = 512;
    constexpr std::array<std::size_t ParallelThresholds::*, 10> threshold_fields{
        &ParallelThresholds::select_materialization_min_rows,
        &ParallelThresholds::select_materialization_min_cells,
        &ParallelThresholds::select_scan_min_rows,
        &ParallelThresholds::consolidation_min_rows,
        &ParallelThresholds::catalog_consolidation_min_cells,
        &ParallelThresholds::snapshot_min_shared_pages,
        &ParallelThresholds::snapshot_checksum_min_bytes,
        &ParallelThresholds::consolidation_range_min_rows,
        &ParallelThresholds::select_projection_min_cells,
        &ParallelThresholds::snapshot_wal_min_frames};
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
        success(database.consolidate());
        expect(take(database.query(count_columns)), base_counts, "counts cover an uneven column base");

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
        expect(take(pinned.execute(count_columns)), base_counts,
               "transaction execute counts the old snapshot");

        Result<QueryResult> concurrent;
        std::jthread reader([&] { concurrent = database.query(count_nulls); });
        auto current = database.query(count_columns);
        reader.join();
        expect(take(std::move(concurrent)), {std::int64_t{67}},
               "concurrent NULL scan includes base and delta");
        expect(take(std::move(current)), mixed_counts, "concurrent column counts preserve mixed input");
    }

    auto budget = below_threshold;
    budget.max_workers = 4;
    contiguous_column_count_budget(budget);
}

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
}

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
}

void mutation_staging_bounds() {
    using namespace glifistore;
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));

    constexpr std::size_t wide_columns = 1024;
    constexpr std::size_t wide_row_limit = 1'000'000 / wide_columns;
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
            "selected 1 MiB replacement fits the catalog allowance");
    const auto earlier_error = writer.execute("UPDATE text_write SET body = ?, score = 1 / id", payload);
    require(!earlier_error && earlier_error.error().message == "invalid BIGINT division",
            "assignment evaluation errors retain precedence before TEXT exhaustion");
    const auto rejected_update =
        writer.execute("UPDATE text_write SET body = ?, score = 1 / (65 - id)", payload);
    require(!rejected_update && rejected_update.error().code == ErrorCode::limit &&
                rejected_update.error().message == "catalog snapshot exceeds 64 MiB limit",
            "retained TEXT bytes prove an UPDATE will exceed the catalog bound before its last row");
    const auto changed = take(writer.query("SELECT id, body, score FROM text_write WHERE body IS NOT NULL"));
    require(changed.rows.size() == 1 && take(changed.rows.front().get<std::int64_t>(0)).get() == 0 &&
                take(changed.rows.front().get<std::string>(1)).get() == payload &&
                std::holds_alternative<std::monostate>(changed.rows.front().values[2]) &&
                take(db.query("SELECT id FROM text_write WHERE body IS NOT NULL")).rows.empty(),
            "rejected TEXT UPDATE preserves the exact earlier private row and published snapshot");
    success(writer.commit());
}

} // namespace

int main() {
    try {
        Scratch scratch;
        relational_and_transactions();
        persistence(scratch);
        native_bigint_delta(scratch);
        staged_native_bigint_batch(scratch);
        dense_native_bigint_sum();
        durable_paged_point_queries(scratch);
        multipage_catalog_point_queries(scratch);
        concurrent_snapshots();
        parameter_contract();
        select_result_windows();
        select_ordering(scratch);
        select_ordering_budget();
        grouping_comparison_budget();
        borrowed_delete_input();
        parallel_select_materialization(scratch);
        result_value_ownership();
        borrowed_expression_operands();
        memory_primary_key_updates();
        dense_memory_primary_keys();
        memory_point_extent_rebase();
        contiguous_column_count_budget({.enable_parallel_select_scans = false});
        parallel_consolidation();
        column_statistics_pruning(scratch);
        pruned_where_work_budget();
        filtered_bigint_count();
        parallel_select_counts();
        parallel_select_outputs();
        filtered_bigint_select_windows();
        text_predicate_comparison_budget();
        mutation_staging_bounds();
        std::cout << "engine tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
