#include "glifistore/sql/lexer.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

struct Workload {
    std::string name;
    std::string sql;
    std::size_t iterations;
};

std::string projection(std::string_view whitespace) {
    std::string sql = "SELECT";
    for (unsigned index = 0; index < 64; ++index) {
        sql += whitespace;
        sql += "metric_";
        sql += std::to_string(index);
        sql += index == 63 ? "" : ",";
    }
    sql += "\nFROM daily_metrics WHERE id > ?";
    return sql;
}

std::uint64_t token_digest(const std::vector<glifistore::sql::Token>& tokens) {
    std::uint64_t state = 0;
    for (const auto& token : tokens) {
        state = (state ^ token.offset) * 1099511628211ULL;
        state = (state ^ std::uint64_t(token.kind)) * 1099511628211ULL;
        for (const auto byte : token.text) {
            state = (state ^ static_cast<unsigned char>(byte)) * 1099511628211ULL;
        }
    }
    return state;
}

int main() {
    const std::array fixtures{
        Workload{"point", "SELECT id, name FROM customer WHERE id = ?", 50'000},
        Workload{"compact", projection(" "), 4'000},
        Workload{"indent-4", projection("\n    "), 4'000},
        Workload{"indent-16", projection("\n                "), 4'000},
        Workload{"indent-32-mixed", projection("\n \t  \t \t  \t \t  \t \t  \t \t  \t \t  \t \t "), 4'000},
        Workload{"padded-4KiB", "SELECT" + std::string(4096, ' ') + "id FROM customer WHERE id = ?", 3'000},
    };
    for (const auto& item : fixtures) {
        const auto expected = glifistore::sql::tokenize(item.sql);
        if (!expected) {
            throw std::runtime_error(expected.error().message);
        }
        const auto digest = token_digest(*expected);
        const auto begin = std::chrono::steady_clock::now();
        std::size_t calls = 0;
        for (std::size_t index = 0; index < item.iterations; ++index) {
            const auto outcome = glifistore::sql::tokenize(item.sql);
            if (!outcome || outcome->size() != expected->size() ||
                outcome->back().offset != item.sql.size()) {
                throw std::runtime_error("invalid token result");
            }
            calls += outcome->size();
        }
        const auto duration =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - begin);
        std::cout << item.name << ',' << item.sql.size() << ',' << item.iterations << ',' << calls << ','
                  << digest << ',' << duration.count() << '\n';
    }
}
