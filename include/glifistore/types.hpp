#pragma once

#include "glifistore/error.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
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

    /// Borrows one typed value until its row/value is mutated, relocated or destroyed.
    template <typename T>
        requires(std::same_as<T, std::monostate> || std::same_as<T, std::int64_t> ||
                 std::same_as<T, double> || std::same_as<T, std::string> || std::same_as<T, bool>)
    [[nodiscard]] Result<std::reference_wrapper<const T>> get(std::size_t index) const {
        if (index >= values.size()) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "row index is out of range"});
        }
        const auto* value = std::get_if<T>(&values[index]);
        if (!value) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "row value type does not match requested type"});
        }
        return std::cref(*value);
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
