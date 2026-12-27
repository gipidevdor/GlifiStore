#include "core/table_columns.hpp"
#include "glifistore/database.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::Column;
using glifistore::Database;
using glifistore::DatabaseOptions;
using glifistore::QueryResult;
using glifistore::Value;
using glifistore::detail::TableColumns;

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void check(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

struct Sample {
    std::size_t repetitions;
    Clock::duration elapsed;
    std::uint64_t result;
};

template <typename Run> Sample time(std::size_t repetitions, Run run) {
    static_cast<void>(run(0));
    std::uint64_t result = 0;
    const auto start = Clock::now();
    for (std::size_t iteration = 0; iteration < repetitions; ++iteration) {
        result += run(iteration);
    }
    return {repetitions, Clock::now() - start, result};
}

[[nodiscard]] std::string name(std::size_t ordinal) {
    return "c" + std::to_string(ordinal);
}

[[nodiscard]] std::vector<Column> definitions(std::size_t width) {
    std::vector<Column> columns(width);
    for (std::size_t index = 0; index < width; ++index) {
        columns[index].name = name(index);
    }
    return columns;
}

[[nodiscard]] std::string schema(std::size_t width) {
    std::string sql = "CREATE TABLE t (c0 BIGINT PRIMARY KEY";
    for (std::size_t index = 1; index < width; ++index) {
        sql += ", " + name(index) + " BIGINT";
    }
    sql += ") STORAGE ROW";
    return sql;
}

template <typename Columns>
[[nodiscard]] std::size_t lookup(const Columns& columns, std::string_view target) {
    if constexpr (requires { columns.find_ordinal(target); }) {
        return columns.find_ordinal(target).value_or(columns.size());
    } else {
        for (std::size_t index = 0; index < columns.size(); ++index) {
            if (columns[index].name == target) {
                return index;
            }
        }
        return columns.size();
    }
}

Sample micro(std::string_view workload, std::size_t width) {
    if (workload == "adopt") {
        constexpr std::size_t kRepeats = 128;
        std::vector<std::vector<Column>> prepared(kRepeats, definitions(width));
        std::vector<TableColumns> owners(kRepeats);
        {
            TableColumns warm;
            warm = definitions(width);
        }
        std::uint64_t result = 0;
        const auto start = Clock::now();
        for (std::size_t sample = 0; sample < kRepeats; ++sample) {
            owners[sample] = std::move(prepared[sample]);
            result += owners[sample].size();
        }
        const auto elapsed = Clock::now() - start;
        check(result == kRepeats * width, "adopted schema widths");
        check(owners.back().begin()->name == "c0" && owners.back()[width - 1].name == name(width - 1),
              "schema stays in declaration order");
        return {kRepeats, elapsed, result};
    }

    TableColumns columns;
    columns = definitions(width);
    auto requested = definitions(width);
    requested.back().name = "unknown";
    return time(8192, [&](std::size_t sample) {
        const auto target = (sample * 239) % width;
        const auto expected = target == width - 1 ? width : target;
        const auto found = lookup(columns, requested[target].name);
        check(found == expected, "micro name resolution");
        return found;
    });
}

Sample sql(std::string_view workload, std::size_t width) {
    auto database = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    static_cast<void>(take(database.execute(schema(width))));
    const auto last = name(width - 1);
    const auto seed = "INSERT INTO t (c0, " + last + ") VALUES (1, 13), (2, 21), (3, 34)";
    check(take(database.execute(seed)).affected_rows == 3, "seed row count");
    const auto select = "SELECT c0, " + last + " FROM t WHERE c0 = ?";
    if (workload == "select") {
        return time(256, [&](std::size_t sample) {
            const auto key = static_cast<std::int64_t>(1 + sample % 3);
            const Value parameters[] = {key};
            const auto query = take(database.query(select, parameters));
            constexpr std::int64_t expected[] = {13, 21, 34};
            check(query.columns.size() == 2 && query.columns[0] == "c0" && query.columns[1] == last &&
                      query.rows.size() == 1 && query.rows.front().values.size() == 2 &&
                      query.rows.front().values[0] == Value{key} &&
                      query.rows.front().values[1] == Value{expected[key - 1]},
                  "public SELECT exact row and schema");
            return static_cast<std::uint64_t>(expected[key - 1]);
        });
    }

    std::string update = "UPDATE t SET ";
    std::string insert = "INSERT INTO t (c0";
    std::string values = ") VALUES (4";
    const auto count = std::min<std::size_t>(width - 1, 64);
    for (std::size_t index = 0; index < count; ++index) {
        const auto column = name(width - 1 - index);
        if (index != 0) {
            update += ", ";
        }
        update += column + " = " + column;
        insert += ", " + column;
        values += ", " + std::to_string(index + 41);
    }
    update += " WHERE c0 = ?";
    insert += values + ")";

    {
        auto transaction = take(database.begin_transaction());
        check(take(transaction.execute(insert)).affected_rows == 1, "public INSERT exact count");
        const Value inserted[] = {std::int64_t{4}};
        const auto query = take(transaction.query(select, inserted));
        check(query.rows.size() == 1 && query.rows.front().values.size() == 2 &&
                  query.rows.front().values[0] == Value{std::int64_t{4}} &&
                  query.rows.front().values[1] == Value{std::int64_t{41}},
              "public INSERT exact bound value");
        check(take(transaction.execute(update, 4)).affected_rows == 1, "public UPDATE exact count");
        transaction.rollback();
    }
    if (workload == "update") {
        return time(96, [&](std::size_t) {
            const auto result = take(database.execute(update, 0));
            check(result.affected_rows == 0, "public absent UPDATE count");
            return result.affected_rows;
        });
    }

    const auto reject = insert.insert(insert.find(") VALUES"), ", unknown");
    return time(96, [&](std::size_t) {
        const auto result = database.execute(reject);
        check(!result && result.error().code == glifistore::ErrorCode::invalid_argument &&
                  result.error().message == "unknown column: unknown",
              "public INSERT target diagnostic precedes value count");
        return result.error().message.size();
    });
}

} // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 3, "workload width");
        const std::string_view workload = argv[1];
        const auto width = static_cast<std::size_t>(std::stoul(argv[2]));
        check(width >= 2 && width <= 10000, "admitted width");
        const auto sample =
            workload == "adopt" || workload == "lookup" ? micro(workload, width) : sql(workload, width);
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(sample.elapsed).count();
        struct rusage usage{};
        check(getrusage(RUSAGE_SELF, &usage) == 0, "peak RSS");
        std::cout << workload << ',' << width << ',' << sample.repetitions << ',' << elapsed << ','
                  << usage.ru_maxrss << ',' << sample.result << '\n';
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
