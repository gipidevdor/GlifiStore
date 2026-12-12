// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_catalog_writer.hpp"
#include "core/state.hpp"
#include "scratch_directory.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace glifistore;
namespace paged = glifistore::storage::paged;

/// Raise a diagnostic if the reopened values differ from the input.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwrap a checked operation and preserve its diagnostic.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Preserve the diagnostic from a rejected publication.
void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

/// Compare every schema modifier independently of the schema encoding.
bool same_column(const Column& expected, const Column& actual) {
    return expected.name == actual.name && expected.type == actual.type &&
           expected.primary_key == actual.primary_key && expected.nullable == actual.nullable &&
           expected.max_length == actual.max_length &&
           expected.decimal_precision == actual.decimal_precision &&
           expected.decimal_scale == actual.decimal_scale &&
           expected.fractional_seconds_precision == actual.fractional_seconds_precision &&
           expected.interval_qualifier == actual.interval_qualifier;
}

/// Retain REAL signed zero and the declared scale of DECIMAL values.
bool same_value(const Value& expected, const Value& actual) {
    if (expected.index() != actual.index()) {
        return false;
    }
    if (const auto* real = std::get_if<double>(&expected)) {
        return std::bit_cast<std::uint64_t>(*real) == std::bit_cast<std::uint64_t>(std::get<double>(actual));
    }
    if (const auto* decimal = std::get_if<Decimal>(&expected)) {
        return decimal->scale() == std::get<Decimal>(actual).scale() && expected == actual;
    }
    return expected == actual;
}

/// Verify all typed rows, ordered identities and live unary indexes after a complete reopen.
void verify_reopen(const std::filesystem::path& path, const detail::CatalogState& input) {
    constexpr paged::Limits limits{.main_bytes = 8 * 1024 * 1024, .wal_bytes = 8 * 1024 * 1024};
    const auto published = [&] {
        const auto writer = take(paged::File::create(path, {51, 72}, limits));
        const auto plan = take(detail::plan_catalog_additions(*writer, input));
        success(detail::publish_paged_catalog(*writer, plan));
        return plan.target();
    }();
    const auto file = take(paged::File::open(path, limits));
    const auto anchor = take(file->anchor());
    require(anchor == published && anchor.generation == 1, "reopen exact published generation");

    auto table = input.tables.begin();
    std::uint64_t table_id = 1;
    std::size_t row_index = 0;
    std::size_t expected_rows = 0;
    std::size_t expected_keys = 0;
    const detail::PagedCatalogVisitor visitor{
        .table = [&](const paged::TableDescriptor& observed,
                     const paged::SchemaDefinition& schema) -> Result<void> {
            require(table != input.tables.end() && schema.table_name == table->first,
                    "catalog traversal preserves exact ordered table names");
            require(observed.table_id == table_id && observed.schema_version == 1 &&
                        observed.revision == anchor.generation &&
                        observed.requested_layout == table->second.storage &&
                        observed.segment_manifest.is_null(),
                    "row-backed profile preserves exact table identity and requested layout");
            require(schema.primary_key_columns.empty() &&
                        std::ranges::equal(schema.columns, table->second.columns, same_column),
                    "verified schema preserves types, attributes and the unary key");
            return {};
        },
        .row = [&](const paged::TableDescriptor& owner, std::uint64_t id, std::uint64_t version,
                   const Row& row) -> Result<void> {
            require(owner.table_id == table_id && version == anchor.generation && id == row_index + 1 &&
                        row_index < table->second.delta.size(),
                    "typed row belongs to its table, declared version and encounter position");
            const auto& delta = table->second.delta;
            if (delta.stores_bigints()) {
                require(row.values.size() == table->second.columns.size() &&
                            std::ranges::equal(row.values, delta.bigints_at(row_index),
                                               [](const Value& actual, std::int64_t expected) {
                                                   const auto* integer = std::get_if<std::int64_t>(&actual);
                                                   return integer && *integer == expected;
                                               }),
                        "native BIGINT input retains exact signed values");
            } else {
                require(std::ranges::equal(delta[row_index], row.values, same_value),
                        "row round trip preserves exact typed cells");
            }
            ++row_index;
            return {};
        },
        .finish_table = [&](const paged::TableDescriptor& descriptor,
                            const detail::PagedCatalogTableSummary& summary) -> Result<void> {
            const auto rows = table->second.delta.size();
            const auto keyed = std::ranges::any_of(table->second.columns, &Column::primary_key);
            require(row_index == rows && descriptor.row_id_high_water == rows && summary.live_rows == rows &&
                        summary.primary_keys == (keyed ? rows : 0) && summary.tombstones == 0,
                    "all admitted row versions and corresponding primary keys are reachable");
            expected_rows += rows;
            expected_keys += keyed ? rows : 0;
            ++table;
            ++table_id;
            row_index = 0;
            return {};
        },
    };
    const auto result = take(detail::read_paged_catalog(*file, {}, visitor));
    require(table == input.tables.end() && result.table_id_high_water == input.tables.size() &&
                result.tables == input.tables.size() && result.live_rows == expected_rows &&
                result.primary_keys == expected_keys && result.tombstones == 0,
            "reopened catalog verifies the complete native typed graph");
}

/// Exercise normalized, extreme and out-of-order temporal and numeric keys.
void add_scalar_tables(detail::CatalogState& state) {
    const auto old_date = take(Date::parse("0001-01-01"));
    const auto new_date = take(Date::parse("9999-12-31"));
    const auto old_instant = take(Timestamp::parse("1969-12-31 23:59:59.999999"));
    const auto new_instant = take(Timestamp::parse("9999-12-31 23:59:59.999999"));
    const auto amount = take(Decimal::parse("1.20"));

    auto& dates = state.tables["dates"];
    dates.storage = StorageMode::row;
    dates.columns = {{.name = "day", .type = SqlType::date, .primary_key = true, .nullable = false},
                     {.name = "instant", .type = SqlType::timestamp},
                     {.name = "amount", .type = SqlType::decimal, .decimal_precision = 8, .decimal_scale = 2},
                     {.name = "body", .type = SqlType::text}};
    dates.delta.push_back(Row{{new_date, new_instant, amount, std::string(4096, 'z')}});
    dates.delta.push_back(Row{{old_date, old_instant, std::monostate{}, std::monostate{}}});

    const auto add_keys = [&](std::string name, Column key, Value first, Value second) {
        auto& table = state.tables[std::move(name)];
        key.primary_key = true;
        key.nullable = false;
        table.columns = {std::move(key)};
        table.delta.push_back(Row{{std::move(first)}});
        table.delta.push_back(Row{{std::move(second)}});
    };
    add_keys("instants", {"instant", SqlType::timestamp}, new_instant, old_instant);
    add_keys("amounts",
             {.name = "number", .type = SqlType::decimal, .decimal_precision = 8, .decimal_scale = 2}, amount,
             take(Decimal::parse("-1.00")));
    add_keys("clocks", {"clock", SqlType::time}, take(Time::parse("23:59:59.999999")), Time{});
    add_keys("zoned_clocks",
             {.name = "clock", .type = SqlType::time_with_zone, .fractional_seconds_precision = 0},
             take(TimeWithZone::parse("00:00:00+14:00")), TimeWithZone{});
    add_keys("zoned_instants", {"instant", SqlType::timestamp_with_zone},
             take(TimestampWithZone::parse("1969-12-31 23:59:59.999999+00:00")), TimestampWithZone{});
    add_keys("month_intervals",
             {.name = "duration",
              .type = SqlType::year_month_interval,
              .interval_qualifier = {IntervalField::month, IntervalField::month, 2}},
             take(YearMonthInterval::from_coordinate(-14)), YearMonthInterval{});
    add_keys("microsecond_intervals",
             {.name = "duration",
              .type = SqlType::day_time_interval,
              .interval_qualifier = {.leading_precision = 1}},
             take(DayTimeInterval::from_coordinate(-86400000001)), DayTimeInterval{});
}

/// Exercise typed overflow, external names and keys, and packed rows across page boundaries.
void add_extent_tables(detail::CatalogState& state) {
    constexpr auto text_bytes = std::uint32_t{1024 * 1024};
    auto long_name = std::string(text_bytes, 'z');
    long_name[4006] = 0;
    auto& named = state.tables[std::move(long_name)];
    named.storage = StorageMode::column;
    named.columns = {{"real", SqlType::real}, {"key", SqlType::text, true, false, text_bytes}};
    auto long_key = std::string(text_bytes, 'z');
    long_key.back() = 'x';
    named.delta.push_back(Row{{-0.0, std::move(long_key)}});
    named.delta.push_back(Row{{0.0, std::string(8192, 'z')}});

    auto& wide = state.tables["wide"];
    Row wide_row;
    std::vector<Column> columns;
    for (std::size_t ordinal = 0; ordinal < 17; ++ordinal) {
        columns.push_back({std::to_string(ordinal), SqlType::text});
        wide_row.values.emplace_back(std::string(1024, static_cast<char>('a' + ordinal)));
    }
    wide.columns = std::move(columns);
    wide.delta.push_back(std::move(wide_row));

    auto& integers = state.tables["native_bigints"];
    integers.columns = {{"key", SqlType::bigint, true, false}, {"payload", SqlType::bigint, false, false}};
    integers.delta = detail::DeltaRows(detail::DeltaRows::Format::bigints);
    for (std::int64_t key = 700; key != 0; --key) {
        integers.delta.push_back(Row{{key, -key}});
    }
}

} // namespace

int main() try {
    const test::ScratchDirectory scratch;
    detail::CatalogState input;
    add_scalar_tables(input);
    add_extent_tables(input);
    verify_reopen(scratch.path() / "native-values.gsdb", input);
    return EXIT_SUCCESS;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
