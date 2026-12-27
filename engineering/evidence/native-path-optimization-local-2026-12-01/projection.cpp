#include "glifistore/database.hpp"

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

using namespace glifistore;

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

struct Workload {
    std::string_view mode;
    std::size_t width;
    std::size_t workers;
    std::size_t first_row;
    std::size_t result_rows;
};

void populate(Database& database, std::size_t width, std::size_t rows) {
    std::string schema = "CREATE TABLE rows (";
    for (std::size_t column = 0; column < width; ++column) {
        if (column != 0) {
            schema += ", ";
        }
        schema += "field_" + std::to_string(column) + " BIGINT NOT NULL";
    }
    schema += ") STORAGE ROW";
    auto writer = take(database.begin_transaction());
    take(writer.execute(schema));
    constexpr std::size_t batch = 500;
    require(rows % batch == 0, "rows must divide the insertion batch");
    std::string insert = "INSERT INTO rows VALUES ";
    for (std::size_t row = 0; row < batch; ++row) {
        insert += row == 0 ? "(" : ",(";
        for (std::size_t column = 0; column < width; ++column) {
            insert += column == 0 ? "?" : ",?";
        }
        insert += ')';
    }
    std::vector<Value> parameters(batch * width);
    for (std::size_t offset = 0; offset < rows; offset += batch) {
        for (std::size_t row = 0; row < batch; ++row) {
            const auto first = (offset + row) * width;
            for (std::size_t column = 0; column < width; ++column) {
                parameters[row * width + column] = static_cast<std::int64_t>(first + column);
            }
        }
        require(take(writer.execute(insert, std::span<const Value>(parameters))).affected_rows == batch,
                "inserted row count");
    }
    const auto committed = writer.commit();
    require(committed.has_value(), "commit prepared fixture");
}

void measure(const Workload& workload) {
    constexpr std::size_t rows = 50000;
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = workload.workers}));
    populate(database, workload.width, rows);
    const auto first = "field_" + std::to_string(workload.width - 1);
    const auto second = "field_" + std::to_string(workload.width - 2);
    auto query = "SELECT " + first + " AS a, " + second + " AS b, " + first + " AS c FROM rows";
    if (workload.first_row != 0) {
        query += " WHERE field_0 >= " + std::to_string((workload.first_row - 17) * workload.width) +
                 " OFFSET 17 ROWS FETCH NEXT " + std::to_string(workload.result_rows) + " ROWS ONLY";
    }
    const auto read = [&] {
        const auto start = std::chrono::steady_clock::now();
        auto result = take(database.query(query));
        const auto end = std::chrono::steady_clock::now();
        require(result.rows.size() == workload.result_rows &&
                    result.columns == std::vector<std::string>{"a", "b", "c"},
                "projection headers and row count");
        std::uint64_t digest = 0;
        for (std::size_t index = 0; index < result.rows.size(); ++index) {
            const auto row = workload.first_row + index;
            const auto expected = static_cast<std::int64_t>(row * workload.width + workload.width - 1);
            const auto& cells = result.rows[index].values;
            require(cells.size() == 3 && std::get<std::int64_t>(cells[0]) == expected &&
                        std::get<std::int64_t>(cells[1]) == expected - 1 &&
                        std::get<std::int64_t>(cells[2]) == expected,
                    "exact checked projection cells");
            digest += static_cast<std::uint64_t>(expected) * 3 - 1;
        }
        return std::pair{std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count(), digest};
    };

    static_cast<void>(read());
    for (unsigned sample = 0; sample < 9; ++sample) {
        const auto [elapsed, digest] = read();
        std::cout << workload.mode << ',' << workload.width << ',' << workload.workers << ',' << sample << ','
                  << elapsed << ',' << digest << '\n';
    }
}

void measure_count() {
    constexpr std::size_t rows = 50000;
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    populate(database, 2, rows);
    const auto count = [&] {
        const auto result = take(database.query("SELECT COUNT(field_0) AS total FROM rows"));
        require(result.rows.size() == 1 && result.columns == std::vector<std::string>{"total"} &&
                    result.rows.front().values == std::vector<Value>{std::int64_t{rows}},
                "exact non-nullable count");
    };
    count();
    constexpr std::int64_t repeats = 64;
    for (unsigned sample = 0; sample < 9; ++sample) {
        const auto start = std::chrono::steady_clock::now();
        for (std::int64_t iteration = 0; iteration < repeats; ++iteration) {
            count();
        }
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
        std::cout << "nonnull-count,2,1," << sample << ',' << elapsed.count() / repeats << ',' << rows
                  << '\n';
    }
}

} // namespace

int main(int argc, char** argv) try {
    constexpr std::array workloads{
        Workload{"wide-serial", 16, 1, 15017, 29000},
        Workload{"narrow-serial", 2, 1, 15017, 29000},
        Workload{"wide-parallel", 16, 4, 0, 50000},
    };
    require(argc == 2, "choose wide-serial, narrow-serial, wide-parallel or nonnull-count");
    if (std::string_view(argv[1]) == "nonnull-count") {
        measure_count();
        return 0;
    }
    for (const auto& workload : workloads) {
        if (workload.mode == argv[1]) {
            measure(workload);
            return 0;
        }
    }
    throw std::runtime_error("unknown workload");
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
