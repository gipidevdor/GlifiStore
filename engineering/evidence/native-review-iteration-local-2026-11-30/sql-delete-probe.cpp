#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <glifistore/database.hpp>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using glifistore::Database;
using glifistore::Transaction;
using glifistore::Value;
using Clock = std::chrono::steady_clock;

constexpr std::size_t kRows = 2048;
constexpr std::size_t kIterations = 20;

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

struct Shape {
    std::string_view name;
    std::string_view sql;
    std::size_t deleted;
};

constexpr std::array kShapes{Shape{"none", "DELETE FROM fixtures WHERE id < 0", 0},
                             Shape{"half", "DELETE FROM fixtures WHERE id <= 1024", kRows / 2},
                             Shape{"all", "DELETE FROM fixtures", kRows}};

void insert(Database& database, std::size_t first, std::size_t count, const std::string& payload) {
    std::string sql = "INSERT INTO fixtures VALUES (?, ?)";
    std::vector<Value> parameters;
    parameters.reserve(count * 2);
    for (std::size_t row = 0; row < count; ++row) {
        if (row != 0) {
            sql += ", (?, ?)";
        }
        auto label = payload;
        label.back() = static_cast<char>('a' + (first + row) % 26);
        parameters.emplace_back(static_cast<std::int64_t>(first + row));
        parameters.emplace_back(std::move(label));
    }
    if (take(database.execute(sql, std::span<const Value>{parameters})).affected_rows != count) {
        throw std::runtime_error("fixture insert lost rows");
    }
}

void verify(Transaction& transaction, const Shape& shape, const std::string& payload) {
    const auto survivors = take(transaction.query("SELECT id, payload FROM fixtures ORDER BY id"));
    if (survivors.rows.size() != kRows - shape.deleted) {
        throw std::runtime_error("wrong survivor count");
    }
    for (std::size_t row = 0; row < survivors.rows.size(); ++row) {
        const auto id = row + shape.deleted + 1;
        auto expected = payload;
        expected.back() = static_cast<char>('a' + id % 26);
        if (survivors.rows[row].values != std::vector<Value>{static_cast<std::int64_t>(id), expected}) {
            throw std::runtime_error("wrong survivor values");
        }
    }
}

void measure(bool mixed) {
    auto database = take(Database::open(":memory:", glifistore::DatabaseOptions{.max_workers = 1}));
    take(database.execute(mixed ? "CREATE TABLE fixtures (id BIGINT PRIMARY KEY, payload TEXT) STORAGE HYBRID"
                                : "CREATE TABLE fixtures (id BIGINT PRIMARY KEY, payload TEXT) STORAGE ROW"));
    const std::string payload(4096, 'z');
    insert(database, 1, kRows / 2, payload);
    if (mixed) {
        if (const auto consolidated = database.consolidate(); !consolidated) {
            throw std::runtime_error(consolidated.error().message);
        }
    }
    insert(database, kRows / 2 + 1, kRows / 2, payload);
    for (const auto& shape : kShapes) {
        {
            auto warm = take(database.begin_transaction());
            if (take(warm.execute(shape.sql)).affected_rows != shape.deleted) {
                throw std::runtime_error("incorrect warm affected count");
            }
            verify(warm, shape, payload);
        }
        std::chrono::nanoseconds elapsed{};
        for (std::size_t iteration = 0; iteration < kIterations; ++iteration) {
            auto transaction = take(database.begin_transaction());
            const auto started = Clock::now();
            const auto deleted = take(transaction.execute(shape.sql));
            elapsed += std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
            if (deleted.affected_rows != shape.deleted) {
                throw std::runtime_error("incorrect timed affected count");
            }
            if (iteration == kIterations - 1) {
                verify(transaction, shape, payload);
            }
            transaction.rollback();
        }
        std::cout << (mixed ? "mixed" : "row") << ',' << shape.name << ',' << kRows << ',' << payload.size()
                  << ',' << kIterations << ',' << elapsed.count() << ',' << shape.deleted << '\n';
    }
}
} // namespace

int main() {
    try {
        std::cout << "layout,selection,rows,text_bytes,iterations,elapsed_ns,deleted\n";
        measure(false);
        measure(true);
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
