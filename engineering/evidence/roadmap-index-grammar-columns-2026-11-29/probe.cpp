#include "glifistore/database.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {
using namespace glifistore;
using Clock = std::chrono::steady_clock;
constexpr std::int64_t kRows = 50000;
constexpr int kQueryIterations = 40;

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void check(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void require(bool criterion, const char* message) {
    if (!criterion) {
        throw std::runtime_error(message);
    }
}

void seed(const Database& database) {
    constexpr std::int64_t kBatchRows = 512;
    take(database.execute("CREATE TABLE items (score BIGINT, payload BIGINT) STORAGE COLUMN"));
    auto transaction = take(database.begin_transaction());
    for (std::int64_t first = 1; first <= kRows; first += kBatchRows) {
        std::string statement = "INSERT INTO items VALUES ";
        for (auto score = first; score < first + kBatchRows && score <= kRows; ++score) {
            if (score != first) {
                statement += ',';
            }
            statement += '(' + std::to_string(score) + ",5)";
        }
        take(transaction.execute(statement));
    }
    check(transaction.commit());
}

void query_exact(const Database& database, std::string_view query, std::int64_t expected,
                 std::span<const Value> parameters = {}) {
    const auto result = take(database.query(query, parameters));
    require(result.rows.size() == 1 && result.rows.front().values.size() == 1 &&
                result.rows.front().values.front() == Value{expected},
            "query result differs from fixture");
}

void emit(std::string_view mode, std::string_view phase, int iterations, Clock::duration elapsed,
          std::int64_t expected) {
    const auto nanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
    std::cout << mode << ',' << phase << ',' << kRows << ',' << iterations << ',' << nanoseconds << ','
              << expected << '\n';
}

void probe_queries(const Database& database, std::string_view mode) {
    struct QueryCase {
        std::string_view phase;
        std::string_view sql;
        std::int64_t expected;
    };

    const std::array<Value, 1> parameters{Value{kRows}};
    constexpr QueryCase cases[]{
        {"excluded", "SELECT COUNT(*) FROM items WHERE score > ?", 0},
        {"surviving", "SELECT COUNT(*) FROM items WHERE score >= ?", 1},
        {"scalar_expression", "SELECT COUNT(*) FROM items WHERE score + 0 > ?", 0},
    };
    for (const auto& test : cases) {
        query_exact(database, test.sql, test.expected, parameters);
        const auto begin = Clock::now();
        for (int iteration = 0; iteration < kQueryIterations; ++iteration) {
            query_exact(database, test.sql, test.expected, parameters);
        }
        emit(mode, test.phase, kQueryIterations, Clock::now() - begin, test.expected);
    }
}
} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 3, "usage: column-pruning-probe NEW_FILE borrowed-first|scalar-first");
        const auto path = std::filesystem::path(argv[1]);
        const std::string_view order = argv[2];
        require(order == "borrowed-first" || order == "scalar-first", "invalid mode order");
        require(!std::filesystem::exists(path), "probe file already exists");

        std::cout << "mode,phase,rows,iterations,elapsed_ns,expected_count\n";
        {
            auto memory = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
            seed(memory);
            const auto begin = Clock::now();
            check(memory.consolidate());
            const auto elapsed = Clock::now() - begin;
            query_exact(memory, "SELECT COUNT(*) FROM items", kRows);
            emit("memory", "consolidate", 1, elapsed, kRows);
        }
        {
            auto file = take(Database::open(path, DatabaseOptions{.max_workers = 1}));
            seed(file);
            check(file.consolidate());
        }
        const bool scalar_first = order == "scalar-first";
        for (const bool scalar : {scalar_first, !scalar_first}) {
            const std::string_view mode = scalar ? "scalar" : "borrowed";
            const DatabaseOptions options{.max_workers = 1, .enable_parallel_queries = scalar};
            const auto begin = Clock::now();
            auto file = take(Database::open(path, options));
            const auto elapsed = Clock::now() - begin;
            query_exact(file, "SELECT COUNT(*) FROM items", kRows);
            emit(mode, "file_reopen", 1, elapsed, kRows);
            probe_queries(file, mode);
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
