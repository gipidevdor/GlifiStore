#include "glifistore/database.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace {

constexpr std::size_t kWidth = 10000;
constexpr std::array<std::string_view, 2> kWideTables{"sample_schema_a", "sample_schema_b"};

void require(bool condition, std::string_view diagnostic) {
    if (!condition) {
        throw std::runtime_error(std::string(diagnostic));
    }
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

std::string column_name(std::size_t column) {
    return "measurement_sensor_numeric_reading_" + std::to_string(column);
}

void seed(glifistore::Database& database) {
    auto writer = take(database.begin_transaction());
    for (const auto table : kWideTables) {
        const auto first = column_name(0);
        std::string sql = "CREATE TABLE ";
        sql += table;
        sql += " (" + first + " BIGINT PRIMARY KEY";
        for (std::size_t column = 1; column < kWidth; ++column) {
            sql += ", " + column_name(column) + " BIGINT";
        }
        sql += ") STORAGE ROW";
        take(writer.execute(sql));
        std::string insert = "INSERT INTO ";
        insert += table;
        insert += " (" + first + ", " + column_name(kWidth - 1) + ") VALUES (5, 29)";
        take(writer.execute(insert));
    }
    take(writer.execute("CREATE TABLE counter (id BIGINT PRIMARY KEY, version BIGINT) STORAGE ROW"));
    take(writer.execute("INSERT INTO counter VALUES (1, 0)"));
    success(writer.commit());
}

template <typename Session> std::int64_t scalar(Session& session, const std::string& sql) {
    const auto result = take(session.query(sql));
    require(result.columns.size() == 1 && result.rows.size() == 1 && result.rows[0].values.size() == 1,
            "scalar result shape");
    return std::get<std::int64_t>(result.rows[0].values[0]);
}

const char* counter_sql = "SELECT version FROM counter WHERE id = 1";

template <typename Session> void verify_wide(Session& session) {
    for (const auto table : kWideTables) {
        require(scalar(session, "SELECT COUNT(*) FROM " + std::string(table)) == 1, "wide table count");
        const auto selected = take(session.query("SELECT * FROM " + std::string(table)));
        require(selected.columns.size() == kWidth && selected.rows.size() == 1 &&
                    selected.rows[0].values.size() == kWidth,
                "wide projection geometry");
        for (std::size_t column = 0; column < kWidth; ++column) {
            require(selected.columns[column] == column_name(column), "wide schema name and order");
            const auto& cell = selected.rows[0].values[column];
            if (column == 0 || column == kWidth - 1) {
                require(std::get<std::int64_t>(cell) == (column == 0 ? 5 : 29), "wide stored endpoint");
            } else {
                require(std::holds_alternative<std::monostate>(cell), "wide stored NULL");
            }
        }
    }
}

void barrier(std::string_view marker) {
    std::cout << marker << '\n' << std::flush;
    require(std::cin.get() == '\n', "runner did not release RSS observation barrier");
}

} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 3, "usage: schema_rss --seed PATH | PATH PINS");
        const bool seed_only = std::string_view(argv[1]) == "--seed";
        const std::filesystem::path path = seed_only ? argv[2] : argv[1];
        const glifistore::DatabaseOptions options{.max_workers = 1};
        if (seed_only) {
            require(!std::filesystem::exists(path), "seed requires a fresh path");
            auto database = take(glifistore::Database::open(path, options));
            seed(database);
            verify_wide(database);
            require(scalar(database, counter_sql) == 0, "seed counter value");
            return 0;
        }
        std::size_t pins = 0;
        const std::string_view input = argv[2];
        const auto parsed = std::from_chars(input.begin(), input.end(), pins);
        require(parsed.ec == std::errc{} && parsed.ptr == input.end() && pins >= 2 && pins <= 32,
                "pins must be in 2..32");
        {
            auto database = take(glifistore::Database::open(path, options));
            if (path == ":memory:") {
                seed(database);
            }
            require(scalar(database, counter_sql) == 0, "initial counter value");
            barrier("seeded");

            std::vector<glifistore::Transaction> pinned;
            pinned.reserve(pins);
            for (std::size_t index = 0; index < pins; ++index) {
                pinned.push_back(take(database.begin_transaction()));
                require(scalar(pinned.back(), counter_sql) == static_cast<std::int64_t>(index),
                        "sampled counter value before next generation");
                const auto updated =
                    take(database.execute("UPDATE counter SET version = version + 1 WHERE id = 1"));
                require(updated.affected_rows == 1, "counter change affects one row");
            }
            barrier("pinned");

            for (std::size_t index = 0; index < pins; ++index) {
                require(scalar(pinned[index], counter_sql) == static_cast<std::int64_t>(index),
                        "counter version in each retained snapshot");
                for (const auto table : kWideTables) {
                    require(scalar(pinned[index], "SELECT COUNT(*) FROM " + std::string(table)) == 1,
                            "wide count in each retained snapshot");
                }
            }
            verify_wide(pinned.front());
            verify_wide(pinned.back());
            verify_wide(database);
            require(scalar(database, counter_sql) == static_cast<std::int64_t>(pins),
                    "current counter differs from pinned versions");
        }
        if (path != ":memory:") {
            auto reopened = take(glifistore::Database::open(path, options));
            verify_wide(reopened);
            require(scalar(reopened, counter_sql) == static_cast<std::int64_t>(pins),
                    "durable counter value");
        }
        std::cout << "verified," << pins << ',' << kWideTables.size() << ',' << kWidth << '\n';
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << '\n';
        return 1;
    }
}
