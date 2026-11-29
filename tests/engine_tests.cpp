#include "glifistore/database.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <source_location>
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
        total += row.get<double>(1);
    }
    require(total == 1550.0, "group sum");
    auto filtered = take(database.query("SELECT SUM(importo) FROM fatture WHERE importo > 1000"));
    require(filtered.rows[0].get<double>(0) == 1200.0, "filter aggregate");
    auto old = take(database.begin_transaction());
    take(database.execute("INSERT INTO fatture VALUES (4, 9, 10.0)"));
    require(take(old.query("SELECT COUNT(*) FROM fatture")).rows[0].get<std::int64_t>(0) == 3,
            "pinned old snapshot");
    success(database.consolidate());
    require(take(database.query("SELECT COUNT(*) FROM fatture")).rows[0].get<std::int64_t>(0) == 4,
            "consolidation no duplicates");
    require(take(old.query("SELECT COUNT(*) FROM fatture")).rows[0].get<std::int64_t>(0) == 3,
            "consolidation preserves reader");
    {
        auto rollback = take(database.begin_transaction());
        take(rollback.execute("DELETE FROM fatture"));
    }
    require(take(database.query("SELECT COUNT(*) FROM fatture")).rows[0].get<std::int64_t>(0) == 4,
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
    require(take(database.query("SELECT COUNT(*) FROM fatture")).rows[0].get<std::int64_t>(0) == 4,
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
                empty_sum.rows[0].get<std::int64_t>(1) == 0,
            "empty aggregate NULL and zero");
    take(database.execute("INSERT INTO empty_table VALUES (NULL), (1)"));
    require(take(database.query("SELECT COUNT(id) FROM empty_table WHERE id IS NOT NULL"))
                    .rows[0]
                    .get<std::int64_t>(0) == 1,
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
        require(result.rows.size() == 1 && result.rows[0].get<std::string>(0) == "Mario",
                "reopen consolidated data");
        take(database.execute("UPDATE clienti SET nome = 'Luigi' WHERE id = 42"));
    }
    auto database = take(Database::open(path));
    require(take(database.query("SELECT nome FROM clienti")).rows[0].get<std::string>(0) == "Luigi",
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
        require(take(old.query("SELECT COUNT(*) FROM concurrent")).rows[0].get<std::int64_t>(0) == 0,
                "concurrent reader stays pinned");
    }
    writer.join();
    require(!failed, "concurrent writer succeeded");
    require(take(database.query("SELECT COUNT(*) FROM concurrent")).rows[0].get<std::int64_t>(0) == 32,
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
    require(values.rows[0].get<std::int64_t>(0) == 5, "scalar and range parameter overloads");
}

} // namespace

int main() {
    try {
        Scratch scratch;
        relational_and_transactions();
        persistence(scratch);
        concurrent_snapshots();
        parameter_contract();
        std::cout << "engine tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
