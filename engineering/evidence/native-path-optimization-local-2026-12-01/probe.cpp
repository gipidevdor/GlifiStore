#include "glifistore/concurrency/parallel_executor.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/database.hpp"
#include "storage/column/bigint_column_block.hpp"
#include "storage/snapshot_checksum.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using namespace glifistore;
using glifistore::storage::detail::storage_crc32c;

template <typename T> T take(Result<T> result) {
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

void require(bool condition) {
    if (!condition) {
        throw std::runtime_error("native optimization fixture failed its exact oracle");
    }
}

void record(std::string_view name, std::size_t extent, std::size_t samples, Clock::duration elapsed) {
    std::cout << name << ',' << extent << ',' << samples << ','
              << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << '\n';
}

std::string insert_sql(std::string_view table, std::size_t rows, std::size_t columns) {
    std::string sql = "INSERT INTO " + std::string(table) + " VALUES ";
    for (std::size_t row = 0; row < rows; ++row) {
        sql += row == 0 ? "(?" : ", (?";
        for (std::size_t column = 1; column < columns; ++column) {
            sql += ", ?";
        }
        sql += ')';
    }
    return sql;
}

void append() {
    constexpr std::int64_t rows = 49'152;
    constexpr std::int64_t batch = 128;
    constexpr std::int64_t expected = rows * (rows - 1) / 2;
    constexpr std::size_t samples = 5;
    const auto insert = insert_sql("append_bench", batch, 2);
    std::vector<std::vector<Value>> parameters;
    for (std::int64_t first = 0; first < rows; first += batch) {
        auto& current = parameters.emplace_back();
        current.reserve(batch * 2);
        for (auto index = first; index < first + batch; ++index) {
            current.emplace_back(index);
            current.emplace_back(3 * index - 11);
        }
    }
    Clock::duration elapsed{};
    for (std::size_t sample = 0; sample < samples; ++sample) {
        auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
        take(
            database.execute("CREATE TABLE append_bench (n BIGINT NOT NULL, v BIGINT NOT NULL) STORAGE ROW"));
        auto transaction = take(database.begin_transaction());
        const auto start = Clock::now();
        for (const auto& values : parameters) {
            require(take(transaction.execute(insert, std::span<const Value>(values))).affected_rows == batch);
        }
        check(transaction.commit());
        elapsed += Clock::now() - start;
        const auto actual = take(database.query("SELECT COUNT(*), SUM(n), SUM(v) FROM append_bench"));
        require(actual.rows.size() == 1 &&
                actual.rows[0].values == std::vector<Value>{rows, expected, 3 * expected - 11 * rows});
        const auto copied = take(database.query("SELECT n, v FROM append_bench"));
        require(copied.rows.size() == rows);
        for (std::size_t index = 0; index < copied.rows.size(); ++index) {
            const auto number = static_cast<std::int64_t>(index);
            const auto& cells = copied.rows[index].values;
            require(cells.size() == 2 && cells[0] == Value{number} && cells[1] == Value{3 * number - 11});
        }
    }
    record("append-memory", rows, samples, elapsed);
}

void schedule() {
    auto executor = take(concurrency::ParallelExecutor::create(4));
    for (const auto count : {64U, 32771U, 131075U}) {
        const auto samples = count < 512 ? 400U : 60U;
        std::vector<std::uint64_t> output(count);
        Clock::duration elapsed{};
        for (unsigned sample = 0; sample < samples; ++sample) {
            const auto start = Clock::now();
            check(executor->parallel_for(output.size(), [&](std::size_t index) {
                output[index] = (index + 7) * (index + sample) + sample;
            }));
            elapsed += Clock::now() - start;
            for (std::size_t index = 0; index < output.size(); ++index) {
                require(output[index] == index * (index + 7) + sample * (index + 8));
            }
        }
        record("parallel-callbacks", count, samples, elapsed);
    }
}

void difference() {
    constexpr std::size_t samples = 20'000;
    for (const auto count : {4096U, 16384U}) {
        std::vector<std::byte> first(count + 1);
        std::vector<std::byte> second(count + 3);
        for (std::size_t index = 0; index < first.size(); ++index) {
            first[index] = std::byte((index * 37 + 3) % 251);
        }
        for (std::size_t index = 0; index < second.size(); ++index) {
            second[index] = std::byte((index * 13 + 19) % 241);
        }
        const auto before = std::span(first).subspan(1);
        const auto after = std::span(second).subspan(3);
        const auto expected = core::crc32c(before) ^ core::crc32c(after);
        unsigned long long witness = 0;
        const auto start = Clock::now();
        for (std::size_t sample = 0; sample < samples; ++sample) {
#if defined(GFS_PROBE_FUSED_CRC)
            witness += storage::detail::storage_crc32c_difference(before, after);
#else
            witness += storage_crc32c(before) ^ storage_crc32c(after);
#endif
        }
        record("crc-difference", count, samples, Clock::now() - start);
        require(witness == static_cast<unsigned long long>(expected) * samples);
    }
}

void nullable_block() {
    constexpr std::size_t samples = 500'000;
    for (const std::size_t rows : {3U, 256U}) {
        std::vector<std::int64_t> values(rows);
        std::vector<std::uint64_t> validity((rows + 63) / 64, ~std::uint64_t{0});
        validity.back() = (std::uint64_t{1} << ((rows - 1) % 64)) - 1;
        const auto block = take(
            storage::detail::encode_bigint_column_block(ColumnVector<const std::int64_t>{values, validity}));
        const auto tested = take(storage::detail::BigintColumnBlockView::open(block));
        require(tested.size() == rows && take(tested.value_at(rows - 2)) == 0 &&
                !take(tested.value_at(rows - 1)));
        const auto start = Clock::now();
        for (std::size_t sample = 0; sample < samples; ++sample) {
            require(take(storage::detail::BigintColumnBlockView::open(block)).size() == rows);
        }
        record("nullable-block-open", rows, samples, Clock::now() - start);
    }
}

} // namespace

int main() {
    try {
        append();
        schedule();
        difference();
        nullable_block();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
