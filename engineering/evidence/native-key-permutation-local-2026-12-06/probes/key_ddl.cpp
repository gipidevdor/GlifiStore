// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/sql/parser.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>

namespace {
struct Shape {
    std::size_t columns;
    std::size_t keys;
    std::size_t scale;
    std::size_t offset;
    std::size_t duplicate_position = 0;
};

Shape workload(std::string_view name) {
    if (name == "wide_shuffled") {
        return {10'000, 10'000, 4093, 17};
    }
    if (name == "wide_dense") {
        return {10'000, 10'000, 1, 0};
    }
    if (name == "wide_sparse") {
        return {10'000, 3, 4093, 17};
    }
    if (name == "wide_duplicate") {
        return {10'000, 10'000, 4093, 17, 9'998};
    }
    if (name == "wide_early_duplicate") {
        return {10'000, 10'000, 4093, 17, 1};
    }
    if (name == "small") {
        return {5, 2, 2, 3};
    }
    if (name == "unary") {
        return {5, 1, 1, 2};
    }
    if (name == "legacy") {
        return {5, 0, 1, 2};
    }
    throw std::runtime_error("unknown fixture");
}

std::size_t component(const Shape& shape, std::size_t part) {
    return (part * shape.scale + shape.offset) % shape.columns;
}

std::string identifier(std::size_t ordinal) {
    return "tenant_column_" + std::to_string(10'000 + ordinal);
}

std::string statement(const Shape& shape, std::size_t& sentinel) {
    std::string sql = "CREATE TABLE fixtures (";
    for (std::size_t column = 0; column < shape.columns; ++column) {
        sql += column == 0 ? "" : ",";
        sql += identifier(column) + (column % 2 == 0 ? " BIGINT" : " TEXT");
        if (shape.keys == 0 && column == shape.offset) {
            sql += " PRIMARY KEY";
        }
    }
    if (shape.keys != 0) {
        sql += ",PRIMARY KEY (";
        for (std::size_t part = 0; part < shape.keys; ++part) {
            sql += part == 0 ? "" : ",";
            if (shape.duplicate_position != 0 && part == shape.duplicate_position) {
                sentinel = sql.size();
                sql += identifier(component(shape, 0));
            } else if (shape.duplicate_position != 0 && shape.duplicate_position + 2 == shape.keys &&
                       part + 1 == shape.keys) {
                sql += identifier(component(shape, 1));
            } else {
                sql += identifier(component(shape, part));
            }
        }
        sql += ")";
    }
    sql += ")";
    return sql;
}

void verify(const glifistore::Result<glifistore::sql::Statement>& result, const Shape& shape,
            std::size_t error_offset) {
    if (shape.duplicate_position != 0) {
        if (result || result.error().code != glifistore::ErrorCode::syntax ||
            result.error().message != "duplicate PRIMARY KEY column" ||
            result.error().offset != error_offset) {
            throw std::runtime_error("first duplicate diagnostic changed");
        }
        return;
    }
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    const auto& table = std::get<glifistore::sql::CreateTable>(*result);
    if (table.columns.size() != shape.columns ||
        table.primary_key_columns.size() != (shape.keys > 1 ? shape.keys : 0)) {
        throw std::runtime_error("schema shape changed");
    }
    if (shape.keys <= 1) {
        const auto& key = table.columns[shape.offset];
        if (!key.primary_key || key.nullable) {
            throw std::runtime_error("unary primary key changed");
        }
        return;
    }
    for (std::size_t part = 0; part < shape.keys; ++part) {
        const auto ordinal = component(shape, part);
        if (table.primary_key_columns[part] != ordinal || table.columns[ordinal].nullable ||
            table.columns[ordinal].primary_key) {
            throw std::runtime_error("primary-key components changed");
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        return 2;
    }
    try {
        const Shape shape = workload(argv[1]);
        std::size_t error_offset = 0;
        const auto sql = statement(shape, error_offset);
        verify(glifistore::sql::parse(sql), shape, error_offset);
        using Clock = std::chrono::steady_clock;
        std::array<std::int64_t, 41> ns{};
        for (auto& sample : ns) {
            const auto start = Clock::now();
            const auto result = glifistore::sql::parse(sql);
            const auto finish = Clock::now();
            sample = std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start).count();
            verify(result, shape, error_offset);
        }
        std::ranges::sort(ns);
        const auto rss = glifistore::platform::benchmark_resident_memory();
        if (!rss) {
            throw std::runtime_error(rss.error().message);
        }
        std::cout << argv[1] << ',' << ns[ns.size() / 2] << ',' << rss->peak_bytes << '\n';
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
