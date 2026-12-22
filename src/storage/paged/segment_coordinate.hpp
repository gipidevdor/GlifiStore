// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"
#include "storage/scalar_codec.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace glifistore::storage::paged {

/// A column's exact non-NULL coordinate has the same value domain and declared modifiers as its row.
[[nodiscard]] constexpr bool supports_segment_coordinate(SqlType type) noexcept {
    switch (type) {
    case SqlType::bigint:
    case SqlType::boolean:
    case SqlType::date:
    case SqlType::timestamp:
    case SqlType::decimal:
    case SqlType::time:
    case SqlType::time_with_zone:
    case SqlType::timestamp_with_zone:
    case SqlType::year_month_interval:
    case SqlType::day_time_interval:
        return true;
    case SqlType::real:
    case SqlType::text:
        return false;
    }
    return false;
}

/// The corresponding ordinary canonical tagged cell width before a nullable lane is omitted.
[[nodiscard]] constexpr std::size_t coordinate_cell_bytes(SqlType type) noexcept {
    switch (type) {
    case SqlType::boolean:
        return 2;
    case SqlType::date:
        return 5;
    case SqlType::decimal:
        return 10;
    case SqlType::bigint:
    case SqlType::timestamp:
    case SqlType::time:
    case SqlType::time_with_zone:
    case SqlType::timestamp_with_zone:
    case SqlType::year_month_interval:
    case SqlType::day_time_interval:
        return 9;
    case SqlType::real:
    case SqlType::text:
        return 0;
    }
    return 0;
}

/// Borrow an already typed cell and retain NULL separately from its coordinate.
[[nodiscard]] inline Result<std::optional<std::int64_t>> encode_segment_coordinate(const Column& column,
                                                                                   const Value& value) {
    if (!supports_segment_coordinate(column.type)) {
        return page_error(ErrorCode::invalid_argument, "unsupported paged segment scalar type");
    }
    if (std::holds_alternative<std::monostate>(value)) {
        if (!column.nullable) {
            return page_error(ErrorCode::invalid_argument, "paged segment scalar is unexpectedly NULL");
        }
        return std::nullopt;
    }
    if (value.index() != static_cast<std::size_t>(column.type) + 1) {
        return page_error(ErrorCode::invalid_argument, "paged segment scalar type differs from schema");
    }
    switch (column.type) {
    case SqlType::bigint:
        return std::get<std::int64_t>(value);
    case SqlType::boolean:
        return static_cast<std::int64_t>(std::get<bool>(value));
    case SqlType::date:
        return static_cast<std::int64_t>(std::get<Date>(value).days_since_epoch());
    case SqlType::decimal: {
        const auto& decimal = std::get<Decimal>(value);
        if (!detail::decimal_matches_column(decimal, column)) {
            return page_error(ErrorCode::invalid_argument, "paged segment DECIMAL differs from schema");
        }
        return decimal.coefficient();
    }
    case SqlType::timestamp:
        if (!glifistore::detail::matches_temporal_column_modifiers(value, column)) {
            return page_error(ErrorCode::invalid_argument, "paged segment temporal modifier differs");
        }
        return std::get<Timestamp>(value).microseconds_since_epoch();
    case SqlType::time:
    case SqlType::time_with_zone:
    case SqlType::timestamp_with_zone:
    case SqlType::year_month_interval:
    case SqlType::day_time_interval:
        if (!glifistore::detail::matches_temporal_column_modifiers(value, column)) {
            return page_error(ErrorCode::invalid_argument, "paged segment temporal modifier differs");
        }
        return detail::coordinate_value(column.type, value);
    default:
        return page_error(ErrorCode::invalid_argument, "unsupported paged segment scalar type");
    }
}

/// Check and reconstruct the exact logical value from an admitted signed coordinate.
[[nodiscard]] inline Result<Value> decode_segment_coordinate(const Column& column, std::int64_t coordinate) {
    switch (column.type) {
    case SqlType::bigint:
        return Value{coordinate};
    case SqlType::boolean:
        if (coordinate == 0 || coordinate == 1) {
            return Value{coordinate != 0};
        }
        break;
    case SqlType::date:
        if (std::in_range<std::int32_t>(coordinate)) {
            auto date = Date::from_days(static_cast<std::int32_t>(coordinate));
            if (date) {
                return Value{*date};
            }
        }
        break;
    case SqlType::decimal: {
        auto decimal = Decimal::from_parts(coordinate, column.decimal_scale);
        if (decimal && detail::decimal_matches_column(*decimal, column)) {
            return Value{*decimal};
        }
        break;
    }
    case SqlType::timestamp: {
        auto timestamp = Timestamp::from_microseconds(coordinate);
        if (timestamp) {
            const Value value{*timestamp};
            if (glifistore::detail::matches_temporal_column_modifiers(value, column)) {
                return value;
            }
        }
        break;
    }
    case SqlType::time:
    case SqlType::time_with_zone:
    case SqlType::timestamp_with_zone:
    case SqlType::year_month_interval:
    case SqlType::day_time_interval: {
        auto value = detail::decode_coordinate_value(column.type, coordinate);
        if (value && glifistore::detail::matches_temporal_column_modifiers(*value, column)) {
            return value;
        }
        break;
    }
    default:
        break;
    }
    return page_error(ErrorCode::corruption, "paged segment scalar coordinate differs from schema");
}

} // namespace glifistore::storage::paged
