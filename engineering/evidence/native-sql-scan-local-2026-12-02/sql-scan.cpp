// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <glifistore/database.hpp>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <vector>

namespace {

template <typename T> T take(glifistore::Result<T> result) {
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
    std::string_view name;
    std::string_view sql;
    std::string_view argument;
    std::array<bool, 4> matches;
};

void scan(std::size_t rows, std::string_view selected) {
    constexpr std::string_view ascii = "prefix-needle-finish";
    constexpr std::string_view utf8 = "éééééééééééééééééééééééé";
    const std::array texts{std::string(ascii), "prefix-" + std::string(48, 'a'),
                           std::string(40, 'b') + "needle", std::string{}};
    const std::array utf_texts{std::string(utf8), "other-" + std::string(utf8), std::string(utf8) + "-tail",
                               std::string{}};
    const std::array cases{
        Workload{"ascii-empty", "SELECT COUNT(*) + 0 FROM fixture WHERE body LIKE ?", "", {0, 0, 0, 1}},
        Workload{
            "ascii-prefix", "SELECT COUNT(*) + 0 FROM fixture WHERE body LIKE ?", "prefix-%", {1, 1, 0, 0}},
        Workload{
            "ascii-island", "SELECT COUNT(*) + 0 FROM fixture WHERE body LIKE ?", "%needle%", {1, 0, 1, 0}},
        Workload{"unicode-prefix", "SELECT COUNT(*) + 0 FROM fixture WHERE utf LIKE ?", "é%", {1, 0, 1, 0}},
        Workload{"count-star", "SELECT COUNT(*) FROM fixture WHERE tag = ?", "match", {1, 1, 1, 0}},
        Workload{"count-column", "SELECT COUNT(id) FROM fixture WHERE tag = ?", "match", {1, 1, 1, 0}},
        Workload{"count-empty", "SELECT COUNT(*) FROM fixture WHERE tag = ?", "absent", {0, 0, 0, 0}},
        Workload{"count-generic", "SELECT COUNT(id) + 0 FROM fixture WHERE tag = ?", "match", {1, 1, 1, 0}},
    };
    require(selected.empty() || std::ranges::contains(cases, selected, &Workload::name), "unknown workload");
    auto database = take(glifistore::Database::open(":memory:", {.max_workers = 1}));
    take(database.execute("CREATE TABLE fixture (id BIGINT NOT NULL, body TEXT "
                          "NOT NULL, utf TEXT NOT NULL, "
                          "tag TEXT NOT NULL) STORAGE ROW"));
    {
        auto tx = take(database.begin_transaction());
        constexpr std::size_t batch = 128;
        for (std::size_t first = 0; first < rows; first += batch) {
            const auto count = std::min(rows - first, batch);
            std::string insert = "INSERT INTO fixture VALUES";
            std::vector<glifistore::Value> arguments;
            arguments.reserve(4 * count);
            for (std::size_t i = 0; i < count; ++i) {
                insert += i == 0 ? " (?, ?, ?, ?)" : ", (?, ?, ?, ?)";
                const auto kind = (first + i) % texts.size();
                arguments.emplace_back(static_cast<std::int64_t>(first + i));
                arguments.emplace_back(texts[kind]);
                arguments.emplace_back(utf_texts[kind]);
                arguments.emplace_back(std::string(kind == 3 ? "other" : "match"));
            }
            take(tx.execute(insert, arguments));
        }
        require(tx.commit().has_value(), "fixture commit failed");
    }
    const std::size_t repetitions = rows == 1 ? 16'384 : 8;
    for (const auto& test : cases) {
        if (!selected.empty() && selected != test.name) {
            continue;
        }
        std::int64_t expected = 0;
        for (std::size_t row = 0; row < rows; ++row) {
            expected += test.matches[row % test.matches.size()];
        }
        const std::array arguments{glifistore::Value{std::string(test.argument)}};
        const auto execute = [&] {
            const auto result = take(database.query(test.sql, arguments));
            require(result.rows.size() == 1 && result.rows.front().values.size() == 1 &&
                        take(result.rows.front().get<std::int64_t>(0)).get() == expected,
                    "scan count differs from the fixture oracle");
        };
        execute();
        const auto start = std::chrono::steady_clock::now();
        for (std::size_t iteration = 0; iteration < repetitions; ++iteration) {
            execute();
        }
        const std::chrono::duration<double, std::nano> elapsed = std::chrono::steady_clock::now() - start;
        std::cout << test.name << ',' << rows << ',' << repetitions << ',' << expected << ','
                  << elapsed.count() / static_cast<double>(repetitions) << '\n';
    }
    rusage usage{};
    require(getrusage(RUSAGE_SELF, &usage) == 0, "getrusage failed");
    std::cout << "peak," << rows << ',' << usage.ru_maxrss << '\n';
}

} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 2 || argc == 3, "usage: sql-scan 1|32768 [case]");
        const std::string_view rows = argv[1];
        require(rows == "1" || rows == "32768", "row count must be 1 or 32768");
        scan(rows == "1" ? 1 : 32768, argc == 3 ? std::string_view(argv[2]) : std::string_view{});
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
