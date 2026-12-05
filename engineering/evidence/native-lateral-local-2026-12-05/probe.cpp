// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using glifistore::Database;
using glifistore::Result;
using glifistore::Value;
using Clock = std::chrono::steady_clock;
using Pair = std::array<Value, 2>;

enum class Layout { packed, nullable, fragmented, primary_key, wide };
enum class Keys { sparse, dense, missing };

struct Workload {
    std::string_view name;
    std::size_t left_rows;
    std::size_t right_rows;
    Layout layout;
    Keys keys;
    std::size_t repetitions;
};

constexpr std::array workloads{
    Workload{"packed_simd_sparse", 8, 2049, Layout::packed, Keys::sparse, 65},
    Workload{"packed_simd_missing", 8, 2049, Layout::packed, Keys::missing, 65},
    Workload{"packed_sparse", 512, 1024, Layout::packed, Keys::sparse, 15},
    Workload{"packed_dense", 64, 257, Layout::packed, Keys::dense, 33},
    Workload{"packed_missing", 512, 1025, Layout::packed, Keys::missing, 15},
    Workload{"packed_tail", 12, 131, Layout::packed, Keys::sparse, 65},
    Workload{"packed_below_threshold", 8, 15, Layout::packed, Keys::sparse, 129},
    Workload{"packed_at_threshold", 8, 16, Layout::packed, Keys::sparse, 129},
    Workload{"packed_short", 3, 5, Layout::packed, Keys::sparse, 129},
    Workload{"empty_left", 0, 1024, Layout::packed, Keys::sparse, 129},
    Workload{"empty_right", 64, 0, Layout::packed, Keys::sparse, 65},
    Workload{"wide_fallback", 128, 513, Layout::wide, Keys::sparse, 33},
    Workload{"nullable_fallback", 128, 513, Layout::nullable, Keys::sparse, 33},
    Workload{"fragmented_fallback", 128, 513, Layout::fragmented, Keys::sparse, 33},
    Workload{"primary_key_control", 512, 1024, Layout::primary_key, Keys::sparse, 33},
};

constexpr std::string_view packed_query =
    "SELECT p.pid,d.payload FROM probe_points p LEFT JOIN LATERAL "
    "(SELECT l.k AS payload FROM lookup_values l WHERE l.k=p.k) d ON TRUE ORDER BY p.pid,d.payload";

constexpr std::string_view wide_query =
    "SELECT p.pid,d.payload FROM probe_points p LEFT JOIN LATERAL "
    "(SELECT l.payload FROM lookup_values l WHERE l.k=p.k) d ON TRUE ORDER BY p.pid,d.payload";

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(std::string(result.error().message));
    }
    return std::move(*result);
}

void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(std::string(result.error().message));
    }
}

/// The setup path is identical in the prior and candidate executables.
void insert(Database& database, std::string_view table, std::span<const Pair> rows,
            bool single_column = false) {
    constexpr std::size_t batch = 128;
    for (std::size_t first = 0; first < rows.size(); first += batch) {
        const auto count = std::min(batch, rows.size() - first);
        std::string sql = "INSERT INTO " + std::string(table) + " VALUES ";
        std::vector<Value> parameters;
        parameters.reserve(single_column ? count : count * 2);
        for (const auto& row : rows.subspan(first, count)) {
            if (!parameters.empty()) {
                sql += ',';
            }
            sql += single_column ? "(?)" : "(?,?)";
            parameters.push_back(row.front());
            if (!single_column) {
                parameters.push_back(row.back());
            }
        }
        static_cast<void>(take(database.execute(sql, parameters)));
    }
}

std::vector<Pair> make_probes(const Workload& workload) {
    std::vector<Pair> rows;
    rows.reserve(workload.left_rows);
    for (std::size_t index = 0; index < workload.left_rows; ++index) {
        const auto pid = static_cast<std::int64_t>(index);
        const auto key = workload.keys == Keys::dense     ? pid % 8 - 4
                         : workload.keys == Keys::missing ? -3000 - pid
                                                          : pid * 2 - 512;
        rows.push_back({pid, key});
    }
    return rows;
}

std::vector<Pair> make_targets(const Workload& workload) {
    std::vector<Pair> rows;
    rows.reserve(workload.right_rows);
    for (std::size_t index = 0; index < workload.right_rows; ++index) {
        const auto row = static_cast<std::int64_t>(index);
        const auto key = workload.keys == Keys::dense ? row % 8 - 4 : row - 512;
        const auto stored = workload.layout == Layout::nullable && index % 7 == 0 ? Value{} : Value{key};
        rows.push_back({stored, workload.layout == Layout::wide ? Value{row} : stored});
    }
    return rows;
}

Database prepare(const Workload& workload, std::span<const Pair> probes, std::span<const Pair> targets) {
    auto database = take(Database::open(":memory:", {.max_workers = 1}));
    static_cast<void>(
        take(database.execute("CREATE TABLE probe_points(pid BIGINT NOT NULL,k BIGINT NOT NULL)")));
    std::string declaration = "CREATE TABLE lookup_values(k BIGINT";
    if (workload.layout == Layout::primary_key) {
        declaration += " PRIMARY KEY";
    } else if (workload.layout != Layout::nullable) {
        declaration += " NOT NULL";
    }
    declaration += workload.layout == Layout::wide ? ",payload BIGINT NOT NULL)" : ")";
    static_cast<void>(take(database.execute(declaration)));
    if (workload.layout == Layout::fragmented) {
        const auto split = targets.size() / 2;
        insert(database, "lookup_values", targets.first(split), true);
        success(database.consolidate());
        insert(database, "lookup_values", targets.subspan(split), true);
    } else {
        insert(database, "lookup_values", targets, workload.layout != Layout::wide);
    }
    insert(database, "probe_points", probes);
    return database;
}

/// Independent pair enumeration, with the input ordinals already in the requested output order.
std::vector<Pair> oracle(std::span<const Pair> probes, std::span<const Pair> targets) {
    std::vector<Pair> expected;
    for (const auto& probe : probes) {
        const auto start = expected.size();
        for (const auto& target : targets) {
            if (probe[1] == target[0]) {
                expected.push_back({probe[0], target[1]});
            }
        }
        if (start == expected.size()) {
            expected.push_back({probe[0], Value{}});
        }
    }
    return expected;
}

std::int64_t observe(Database& database, std::string_view query, std::span<const Pair> expected) {
    const auto start = Clock::now();
    const auto result = database.query(query);
    const auto end = Clock::now();
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if (result->columns != std::vector<std::string>{"pid", "payload"} ||
        result->rows.size() != expected.size()) {
        throw std::runtime_error("lateral output shape differs from the independent oracle");
    }
    for (std::size_t index = 0; index < expected.size(); ++index) {
        if (!std::ranges::equal(result->rows[index].values, expected[index])) {
            throw std::runtime_error("lateral output row differs from the independent oracle");
        }
    }
    return std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) {
        throw std::runtime_error("usage: probe WORKLOAD");
    }
    const auto found = std::ranges::find(workloads, std::string_view(argv[1]), &Workload::name);
    if (found == workloads.end()) {
        throw std::runtime_error("unknown probe workload");
    }
    const auto probes = make_probes(*found);
    const auto targets = make_targets(*found);
    const auto start = Clock::now();
    auto database = prepare(*found, probes, targets);
    const auto prepared = Clock::now();
    const auto expected = oracle(probes, targets);

    const auto query = found->layout == Layout::wide ? wide_query : packed_query;
    const auto cold_query = observe(database, query, expected);
    static_cast<void>(observe(database, query, expected));
    std::vector<std::int64_t> warm_queries;
    warm_queries.reserve(found->repetitions);
    for (std::size_t run = 0; run < found->repetitions; ++run) {
        warm_queries.push_back(observe(database, query, expected));
    }
    const auto setup = std::chrono::duration_cast<std::chrono::nanoseconds>(prepared - start).count();
    std::cout << found->name << '\t' << expected.size() << '\t' << setup << '\t' << cold_query;
    for (const auto observation : warm_queries) {
        std::cout << '\t' << observation;
    }
    std::cout << '\n';
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
