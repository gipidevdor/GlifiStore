// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_catalog_writer.hpp"
#include "catalog/paged_primary_read.hpp"
#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "scratch_directory.hpp"
#include "storage/paged/row_values.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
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

/// Verify both physical carriers through normal SQL publication, point witnesses and consolidation.
void compact_row_publication(const std::filesystem::path& path) {
    constexpr std::int64_t count = 600;
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    {
        const auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE compact_rows (id BIGINT PRIMARY KEY NOT NULL, "
                              "a BIGINT NOT NULL, b BIGINT NOT NULL)"));
        auto transaction = take(database.begin_transaction());
        std::string insert = "INSERT INTO compact_rows VALUES ";
        for (std::int64_t id = 1; id <= count; ++id) {
            if (id > 1) {
                insert += ',';
            }
            insert += '(' + std::to_string(id) + ',' + std::to_string(id == count ? maximum : -id) + ',' +
                      std::to_string(id) + ')';
        }
        take(transaction.execute(insert));
        success(transaction.commit());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto epoch = take(file->pin_root_epoch());
        const auto catalog = take(detail::read_paged_catalog_metadata(*file, *epoch, {}));
        require(catalog.tables.size() == 1, "compact fixture owns exactly one table");
        const auto& table = catalog.tables.front().table;
        const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_snapshot_page(*epoch, ref, kind, bytes);
        };
        const auto verify = [&](std::uint64_t id, std::byte mode, std::size_t extent) {
            const auto directory = take(paged::lookup_row_directory(
                table.row_directory, epoch->anchor().identity, table.table_id, id, read));
            require(directory.has_value(), "published RowId owns its locator");
            const auto location = std::get<paged::RowRecordLocation>(directory->location);
            paged::PageImage page;
            success(read(location.page, paged::PageKind::row, page));
            const auto rows = take(paged::RowPageView::open(page, location.page, epoch->anchor().identity,
                                                            table.table_id, table.schema_version));
            const auto record = rows.record(location.slot);
            require(record && record->row_id == id && record->version == directory->version &&
                        record->bytes.size() == extent && record->bytes[4] == mode,
                    "compact and full-range carriers coexist in the checked row graph");
        };
        verify(1, std::byte{2}, paged::compact_bigint_row_extent(3));
        verify(static_cast<std::uint64_t>(count), std::byte{0}, paged::inline_bigint_row_extent(3));
        const std::array<std::int64_t, 3> expected{1, -1, 1};
        const auto tagged = take(paged::encode_inline_bigint_row(expected));
        detail::PagedPrimaryReadWitness witness{};
        const auto found = take(detail::read_paged_primary_row(*file, "compact_rows", Value{std::int64_t{1}},
                                                               {}, &witness, tagged));
        require(found && found->values == std::vector<Value>(expected.begin(), expected.end()) &&
                    witness.row_id == 1,
                "the canonical tagged mutation witness accepts the exact compact row");
        const std::array<std::int64_t, 3> changed{1, -2, 1};
        const auto wrong = take(paged::encode_inline_bigint_row(changed));
        const auto rejected = detail::read_paged_primary_row(*file, "compact_rows", Value{std::int64_t{1}},
                                                             {}, &witness, wrong);
        require(!rejected && rejected.error().code == ErrorCode::corruption,
                "the compact row cannot authorize different expected signed values");
    }
    {
        const auto database = take(Database::open(path));
        auto pinned = take(database.begin_transaction());
        const std::array<Value, 1> replacement{maximum};
        take(database.execute("UPDATE compact_rows SET a=? WHERE id=1", replacement));
        const auto query = "SELECT id,a,b FROM compact_rows WHERE id=1";
        require(take(pinned.query(query)).rows.front().values ==
                        std::vector<Value>{std::int64_t{1}, std::int64_t{-1}, std::int64_t{1}} &&
                    take(database.query(query)).rows.front().values ==
                        std::vector<Value>{std::int64_t{1}, maximum, std::int64_t{1}},
                "a compact retained row and ordinary full-range successor remain isolated");
        pinned.rollback();
        success(database.consolidate());
        const auto result = take(database.query("SELECT id,a,b FROM compact_rows ORDER BY id"));
        require(result.rows.size() == static_cast<std::size_t>(count) &&
                    result.rows.front().values[1] == Value{maximum} &&
                    result.rows.back().values[1] == Value{maximum} &&
                    result.rows[1].values[1] == Value{std::int64_t{-2}},
                "consolidation retains all compact and full-range logical rows");
    }
}

/// Verify narrow, compact and full-range carriers under the same normal durable owner.
void narrow_row_publication(const std::filesystem::path& path) {
    constexpr std::int64_t count = 520;
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto wide32 = static_cast<std::int64_t>(std::numeric_limits<std::int32_t>::max());
    const auto cells = [](std::int64_t id) {
        std::array<std::int64_t, 8> values{id, -id, id, 3, 4, 5, 6, 7};
        if (id == 2) {
            values[1] = maximum;
        } else if (id == 3) {
            values[1] = wide32;
            values[2] = -wide32;
        } else if (id == count) {
            values[1] = maximum;
            values[2] = minimum;
        }
        return values;
    };
    {
        const auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE narrow_rows (id BIGINT PRIMARY KEY NOT NULL,"
                              "a BIGINT NOT NULL,b BIGINT NOT NULL,c BIGINT NOT NULL,d BIGINT NOT NULL,"
                              "e BIGINT NOT NULL,f BIGINT NOT NULL,g BIGINT NOT NULL)"));
        auto transaction = take(database.begin_transaction());
        std::string insert = "INSERT INTO narrow_rows VALUES ";
        std::vector<Value> values;
        for (std::int64_t id = 1; id <= count; ++id) {
            insert += id == 1 ? "(?,?,?,?,?,?,?,?)" : ",(?,?,?,?,?,?,?,?)";
            for (const auto value : cells(id)) {
                values.emplace_back(value);
            }
        }
        take(transaction.execute(insert, values));
        success(transaction.commit());
    }
    {
        const auto file = take(paged::File::open(path));
        const auto epoch = take(file->pin_root_epoch());
        const auto catalog = take(detail::read_paged_catalog_metadata(*file, *epoch, {}));
        require(catalog.tables.size() == 1, "narrow fixture owns one checked table");
        const auto& table = catalog.tables.front().table;
        const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            return file->read_snapshot_page(*epoch, ref, kind, bytes);
        };
        const auto verify = [&](std::int64_t id, std::byte mode, std::size_t extent) {
            const auto directory =
                take(paged::lookup_row_directory(table.row_directory, epoch->anchor().identity,
                                                 table.table_id, static_cast<std::uint64_t>(id), read));
            require(directory.has_value(), "published narrow row owns its locator");
            const auto location = std::get<paged::RowRecordLocation>(directory->location);
            paged::PageImage page;
            success(read(location.page, paged::PageKind::row, page));
            const auto rows = take(paged::RowPageView::open(page, location.page, epoch->anchor().identity,
                                                            table.table_id, table.schema_version));
            const auto record = rows.record(location.slot);
            require(record && record->row_id == static_cast<std::uint64_t>(id) &&
                        record->version == directory->version && record->bytes.size() == extent &&
                        record->bytes[4] == mode,
                    "all physical carriers share the checked directory and stable versions");
            const auto expected = cells(id);
            const auto tagged = take(paged::encode_inline_bigint_row(expected));
            detail::PagedPrimaryReadWitness witness{};
            const auto found =
                take(detail::read_paged_primary_row(*file, "narrow_rows", Value{id}, {}, &witness, tagged));
            require(found && found->values == std::vector<Value>(expected.begin(), expected.end()) &&
                        witness.row_id == static_cast<std::uint64_t>(id),
                    "canonical tagged point witness checks the exact published signed values");
        };
        verify(1, std::byte{3}, paged::narrow_bigint_row_extent(8, false));
        verify(2, std::byte{3}, paged::narrow_bigint_row_extent(8, true));
        verify(3, std::byte{2}, paged::compact_bigint_row_extent(8));
        verify(count, std::byte{0}, paged::inline_bigint_row_extent(8));
    }
    {
        const auto database = take(Database::open(path));
        auto pinned = take(database.begin_transaction());
        take(database.execute("UPDATE narrow_rows SET a=? WHERE id=2", minimum));
        require(take(pinned.query("SELECT a FROM narrow_rows WHERE id=2")).rows.front().values ==
                    std::vector<Value>{maximum},
                "old narrow exception remains visible on a pinned root");
        pinned.rollback();
        success(database.consolidate());
    }
    const auto database = take(Database::open(path));
    const auto result = take(database.query("SELECT id,a,b,c,d,e,f,g FROM narrow_rows ORDER BY id"));
    require(result.rows.size() == static_cast<std::size_t>(count), "all rows reopen after consolidation");
    for (std::int64_t id = 1; id <= count; ++id) {
        auto expected = cells(id);
        if (id == 2) {
            expected[1] = minimum;
        }
        require(result.rows[static_cast<std::size_t>(id - 1)].values ==
                    std::vector<Value>(expected.begin(), expected.end()),
                "every row retains its exact logical payload through replacement and consolidation");
    }
}

/// Verify actual run/index selection, exact native/generic page admission and retained ownership.
void overflow_publication(const std::filesystem::path& path, bool fragmented) {
    constexpr paged::Identity identity{62, 83};
    constexpr std::size_t length = 128 * 1024;
    constexpr auto count = (length - 1) / paged::kOverflowChunkBytes + 1;
    std::string payload(length, 't');
    payload[4001] = '\0';
    payload.back() = 'u';
    const std::vector<Value> expected{std::int64_t{1}, payload};
    const auto published = [&] {
        const auto writer = take(paged::File::create(path, identity));
        if (fragmented) {
            // Alternating Reserve addresses prevent a run even when all chunks fit in free space.
            constexpr std::uint64_t root_id = 41;
            const paged::Anchor anchor{1, root_id, identity, {root_id, 1}};
            paged::RootSet roots{.generation = 1, .high_water = root_id};
            std::vector<paged::PageImage> pages;
            for (std::uint64_t id = 1; id < root_id; ++id) {
                const bool reserve = id % 2 != 0;
                if (reserve) {
                    roots.credits[roots.credit_count++] = id;
                }
                pages.push_back(take(paged::encode_page(
                    reserve ? paged::PageKind::reserve : paged::PageKind::catalog, {id, 1}, identity, {})));
            }
            pages.push_back(take(paged::encode_root_set(anchor, roots)));
            success(writer->commit(anchor, pages));
        }
        detail::CatalogState input;
        auto& table = input.tables["notes"];
        table.storage = StorageMode::row;
        table.columns = {{"id", SqlType::bigint, true, false}, {"body", SqlType::text}};
        table.delta.push_back(Row{expected});
        const auto plan = take(detail::plan_catalog_additions(*writer, input));
        success(detail::publish_paged_catalog(*writer, plan));
        return plan.target();
    }();
    paged::PageRef first;
    {
        const auto file = take(paged::File::open(path));
        const auto epoch = take(file->pin_root_epoch());
        require(epoch->anchor() == published, "reopen retains the exact prepared overflow owner");
        std::size_t reads = 0;
        std::size_t indexes = 0;
        std::vector<paged::PageRef> chunks;
        const auto read = [&](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
            ++reads;
            indexes += static_cast<std::size_t>(kind == paged::PageKind::overflow_index);
            if (kind == paged::PageKind::overflow_chunk) {
                chunks.push_back(ref);
            }
            return file->read_snapshot_page(*epoch, ref, kind, bytes);
        };
        const auto catalog = take(detail::read_paged_catalog_metadata(*file, *epoch, {}));
        const auto& table = catalog.tables.front().table;
        const auto locator =
            take(paged::lookup_row_directory(table.row_directory, identity, table.table_id, 1, read));
        require(locator.has_value(), "the overflow row owns its published physical slot");
        const auto location = std::get<paged::RowRecordLocation>(locator->location);
        paged::PageImage scratch;
        success(read(location.page, paged::PageKind::row, scratch));
        const auto rows = take(
            paged::RowPageView::open(scratch, location.page, identity, table.table_id, table.schema_version));
        const auto record = rows.record(location.slot);
        require(record && record->bytes.size() == 8 + 9 + 25 &&
                    record->bytes[17] == (fragmented ? std::byte{5} : std::byte{14}),
                "the actual allocator selects indexed fallback or contiguous tag before publishing");
        reads = 0;
        auto generic = take(detail::PagedTableCursor::open(epoch, "notes", read));
        const auto binding = reads;
        const auto row = take(generic.find_primary(Value{std::int64_t{1}}));
        require(row && row->values == expected && indexes == static_cast<std::size_t>(fragmented) &&
                    chunks.size() == count,
                "the callback reaches exactly the expected index and complete chunk sequence");
        first = chunks.front();
        if (fragmented) {
            require(chunks[1].id != first.id + 1, "the fragmented Reserve control actually needs an index");
        } else {
            require(paged::valid_contiguous_overflow(first, location.page, length) &&
                        chunks.back().id == first.id + count - 1,
                    "the run fits its exact published row owner and contains no index page");
        }
        const auto total = reads;
        require(total > binding, "the point oracle includes physical row and overflow requests");
        for (auto budget = binding; budget <= total; ++budget) {
            const detail::PagedTableReadLimits limits{.max_page_reads = budget};
            auto ordinary = take(detail::PagedTableCursor::open(epoch, "notes", read, limits));
            auto native = take(detail::PagedTableCursor::open(epoch, "notes", *file, limits));
            const auto checked = ordinary.find_primary(Value{std::int64_t{1}});
            const auto direct = native.find_primary(Value{std::int64_t{1}});
            if (budget < total) {
                require(!checked && !direct && checked.error().code == ErrorCode::limit &&
                            direct.error().code == checked.error().code &&
                            direct.error().message == checked.error().message,
                        "both read strategies settle the same physical allowance at every reached page");
            } else {
                require(checked && direct && *checked && *direct && (**checked).values == expected &&
                            (**direct).values == expected,
                        "the exact budget admits identical complete native and generic values");
            }
        }
        const auto point = take(detail::read_paged_primary_row(*file, "notes", Value{std::int64_t{1}}));
        require(point && point->values == expected && take(detail::read_paged_catalog(*file)).live_rows == 1,
                "the mutation witness and complete catalog graph resolve the same value");
    }
    if (!fragmented) {
        const auto database = take(Database::open(path));
        auto older = take(database.begin_transaction());
        take(database.execute("UPDATE notes SET body='new' WHERE id=1"));
        const auto busy = database.reclaim_pages();
        require(!busy && busy.error().code == ErrorCode::busy &&
                    take(older.query("SELECT body FROM notes WHERE id=1")).rows.front().values ==
                        std::vector<Value>{payload},
                "a retained predecessor protects every contiguous chunk");
        older.rollback();
        require(take(database.reclaim_pages()) >= count,
                "released overflow chunks participate in reclamation");
        take(database.execute("INSERT INTO notes VALUES (?,?)", std::int64_t{2}, payload));
    }
    if (!fragmented) {
        const auto database = take(Database::open(path));
        const auto rows = take(database.query("SELECT id,body FROM notes ORDER BY id"));
        require(rows.rows.size() == 2 &&
                    rows.rows[0].values == std::vector<Value>{std::int64_t{1}, std::string("new")} &&
                    rows.rows[1].values == std::vector<Value>{std::int64_t{2}, payload},
                "reopen preserves updated and newly allocated values after physical reclamation");
    }
}

/// A checked shared column carrier stays live through a row override and reclaimed credit reuse.
void packed_segment_reclamation(const std::filesystem::path& path) {
    constexpr std::int64_t count = 4 * 1792;
    {
        const auto database = take(Database::open(path));
        take(database.execute("CREATE TABLE packed_live (id BIGINT PRIMARY KEY NOT NULL, "
                              "a BIGINT NOT NULL,b BIGINT NOT NULL,c BIGINT NOT NULL,d BIGINT NOT NULL,"
                              "e BIGINT NOT NULL,f BIGINT NOT NULL,g BIGINT NOT NULL)"));
        auto transaction = take(database.begin_transaction());
        constexpr std::int64_t batch = 256;
        for (std::int64_t first = 1; first <= count; first += batch) {
            std::string insert = "INSERT INTO packed_live VALUES ";
            for (std::int64_t id = first; id < first + batch; ++id) {
                if (id > first) {
                    insert += ',';
                }
                insert += '(' + std::to_string(id) + ',' + std::to_string(-id) + ',' + std::to_string(id) +
                          ",3,4,5,6,7)";
            }
            take(transaction.execute(insert));
        }
        success(transaction.commit());
        success(database.consolidate());
        auto older = take(database.begin_transaction());
        take(database.execute("UPDATE packed_live SET a=12345 WHERE id=1"));
        const auto busy = database.reclaim_pages();
        require(!busy && busy.error().code == ErrorCode::busy &&
                    take(older.query("SELECT a FROM packed_live WHERE id=1")).rows.front().values ==
                        std::vector<Value>{std::int64_t{-1}},
                "the older shared carrier remains protected until its snapshot retires");
        older.rollback();
        require(take(database.reclaim_pages()) != 0,
                "reclamation certifies dead pages while retaining shared carriers");
        const std::array<Value, 3> append{count + 1, -(count + 1), count + 1};
        take(database.execute("INSERT INTO packed_live VALUES (?,?,?,3,4,5,6,7)", append));
    }
    {
        const auto file = take(paged::File::open(path));
        const auto epoch = take(file->pin_root_epoch());
        const auto catalog = take(detail::read_paged_catalog_metadata(*file, *epoch, {}));
        require(catalog.tables.size() == 1, "reclaimed fixture retains one table");
        const auto& table = catalog.tables.front().table;
        paged::PageImage manifest;
        success(file->read_snapshot_page(*epoch, table.segment_manifest, paged::PageKind::segment_manifest,
                                         manifest));
        const auto mode = glifistore::core::read_le<std::uint32_t>(
            std::span{manifest}.subspan(paged::kPageHeaderBytes + 4).first<4>());
        require(mode == 2 && table.consolidated_rows == static_cast<std::uint64_t>(count),
                "the default packed segment survives an override and Reserve consumption");
    }
    const auto database = take(Database::open(path));
    const auto rows = take(database.query("SELECT id,a,b,c,d,e,f,g FROM packed_live ORDER BY id"));
    require(rows.rows.size() == static_cast<std::size_t>(count + 1), "reopen preserves every shared row");
    for (std::int64_t id = 1; id <= count + 1; ++id) {
        const auto expected = std::vector<Value>{id,
                                                 id == 1 ? std::int64_t{12345} : -id,
                                                 id,
                                                 std::int64_t{3},
                                                 std::int64_t{4},
                                                 std::int64_t{5},
                                                 std::int64_t{6},
                                                 std::int64_t{7}};
        require(rows.rows[static_cast<std::size_t>(id - 1)].values == expected,
                "every row retains its exact payload through checked carrier reachability");
    }
}

} // namespace

int main() try {
    const test::ScratchDirectory scratch;
    detail::CatalogState input;
    add_scalar_tables(input);
    add_extent_tables(input);
    verify_reopen(scratch.path() / "native-values.gsdb", input);
    compact_row_publication(scratch.path() / "compact-values.gsdb");
    narrow_row_publication(scratch.path() / "narrow-values.gsdb");
    overflow_publication(scratch.path() / "contiguous-overflow.gsdb", false);
    overflow_publication(scratch.path() / "fragmented-overflow.gsdb", true);
    packed_segment_reclamation(scratch.path() / "packed-reclaim.gsdb");
    return EXIT_SUCCESS;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
