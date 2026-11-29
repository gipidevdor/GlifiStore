#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace glifistore {

using Value = std::variant<std::monostate, std::int64_t, double, std::string, bool>;
enum class SqlType : std::uint8_t { bigint, real, text, boolean };
enum class StorageMode : std::uint8_t { row, column, hybrid, automatic };

struct Column {
    std::string name;
    SqlType type;
    bool primary_key = false;
    bool nullable = true;
    std::uint32_t max_length = 0;
};

struct Row {
    std::vector<Value> values;

    template <typename T> const T& get(std::size_t index) const {
        return std::get<T>(values.at(index));
    }
};

struct QueryResult {
    std::vector<std::string> columns;
    std::vector<Row> rows;
    std::uint64_t affected_rows = 0;

    auto begin() const {
        return rows.begin();
    }

    auto end() const {
        return rows.end();
    }
};

} // namespace glifistore
