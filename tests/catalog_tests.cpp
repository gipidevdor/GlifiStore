// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "core/bounded_borrowed_keys.hpp"
#include "core/composite_primary_key.hpp"
#include "core/deletion_boundaries.hpp"
#include "core/state.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <latch>
#include <limits>
#include <memory>
#include <semaphore>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace {
/// Compare both boundary projections and every one-step removal against explicit survivor ordinals.
consteval bool deleted_rank_laws() {
    using glifistore::detail::first_deletion_after;
    using glifistore::detail::PermutedKeyDeletion;
    using glifistore::detail::shift_later_deletion;
    constexpr std::uint32_t extent = 6;
    for (std::uint32_t mask = 0; mask < (1U << extent); ++mask) {
        std::array<std::uint32_t, extent> gaps{};
        std::array<PermutedKeyDeletion, extent> projected{};
        std::array<std::uint32_t, extent> survivors{};
        std::uint32_t live = 0;
        std::uint32_t removed = 0;
        for (std::uint32_t physical = 0; physical < extent; ++physical) {
            if ((mask & (1U << physical)) == 0) {
                survivors[live++] = physical;
            } else {
                gaps[removed] = live;
                projected[removed++] = {live, extent - physical};
            }
        }
        const auto plain = std::span{std::as_const(gaps)}.first(removed);
        const auto pairs = std::span{std::as_const(projected)}.first(removed);
        for (std::uint32_t rank = 0; rank < live; ++rank) {
            const auto upper = first_deletion_after(plain, rank);
            const auto prefix = static_cast<std::uint32_t>(upper - plain.begin());
            const auto projected_upper =
                first_deletion_after(pairs, rank, &PermutedKeyDeletion::rank_boundary);
            if (rank + prefix != survivors[rank] || prefix != projected_upper - pairs.begin()) {
                return false;
            }
            const auto next_mask = mask | (1U << survivors[rank]);
            std::uint32_t next_live = 0;
            std::uint32_t boundary = 0;
            for (std::uint32_t physical = 0; physical < extent; ++physical) {
                if ((next_mask & (1U << physical)) == 0) {
                    ++next_live;
                    continue;
                }
                const auto next_gap = boundary < prefix    ? plain[boundary]
                                      : boundary == prefix ? rank
                                                           : shift_later_deletion(plain[boundary - 1]);
                if (next_gap != next_live) {
                    return false;
                }
                ++boundary;
            }
            if (boundary != removed + 1) {
                return false;
            }
        }
    }
    return true;
}

static_assert(deleted_rank_laws());

/// Verify that dense and nullable summaries compose over any split of an admitted range.
consteval bool bigint_summary_laws() {
    using glifistore::Value;
    using glifistore::detail::BigintColumnBounds;
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    constexpr std::array<Value, 5> alphabet{std::monostate{}, low, std::int64_t{-1}, std::int64_t{0}, high};
    const auto same = [](const BigintColumnBounds& lhs, const BigintColumnBounds& rhs) {
        return lhs.minimum == rhs.minimum && lhs.maximum == rhs.maximum &&
               lhs.modular_sum == rhs.modular_sum && lhs.has_null == rhs.has_null &&
               lhs.has_value == rhs.has_value;
    };
    const auto summarize = [](std::span<const Value> cells) {
        BigintColumnBounds bounds;
        for (const auto& cell : cells) {
            bounds.include(cell);
        }
        return bounds;
    };
    for (const auto& first : alphabet) {
        for (const auto& second : alphabet) {
            for (const auto& third : alphabet) {
                const std::array values{first, second, third};
                const std::span cells{values};
                const auto expected = summarize(cells);
                if (!expected.has_null) {
                    const std::array dense{std::get<std::int64_t>(first), std::get<std::int64_t>(second),
                                           std::get<std::int64_t>(third)};
                    if (!same(BigintColumnBounds::from_dense(dense), expected)) {
                        return false;
                    }
                }
                for (std::size_t split = 0; split <= cells.size(); ++split) {
                    auto left = summarize(cells.first(split));
                    auto right = summarize(cells.subspan(split));
                    const auto previous_left = left;
                    left.merge(right);
                    right.merge(previous_left);
                    if (!same(left, expected) || !same(right, expected)) {
                        return false;
                    }
                }
                auto first_summary = summarize(cells.first(1));
                auto tail_summary = summarize(cells.subspan(1, 1));
                tail_summary.merge(summarize(cells.last(1)));
                first_summary.merge(tail_summary);
                if (!same(first_summary, expected)) {
                    return false;
                }
            }
        }
    }
    const auto wrapped = BigintColumnBounds::from_dense(std::array{low, high, std::int64_t{2}});
    return same(BigintColumnBounds::from_dense({}), {}) && wrapped.minimum == low &&
           wrapped.maximum == high && wrapped.modular_sum == 1 && wrapped.has_value && !wrapped.has_null;
}

static_assert(bigint_summary_laws());

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// A failed diagnostic allocation preserves a terminal outcome.
void checked_error_survives_allocation_failure() {
    using glifistore::ErrorCode;
    const auto unavailable = [] {
        const glifistore::test::AllocationFailure exhausted;
        return glifistore::detail::failure_with_optional_text(
            ErrorCode::indeterminate, "database requires close and reopen following a storage failure");
    }();
    require(unavailable.error().code == ErrorCode::indeterminate && unavailable.error().message.empty() &&
                unavailable.error().offset == 0,
            "allocation failure omits the diagnostic and preserves the chosen outcome");
}

/// Builds a mixed-layout catalog for exact codec round trips.
glifistore::detail::CatalogState sample() {
    using namespace glifistore;
    detail::CatalogState state;
    state.generation = 42;
    detail::Table table;
    table.columns = {{"id", SqlType::bigint, true, false, 0},
                     {"name", SqlType::text, false, true, 100},
                     {"value", SqlType::real, false, true, 0},
                     {"enabled", SqlType::boolean, false, true, 0}};
    table.storage = StorageMode::hybrid;
    auto base = std::make_shared<detail::ColumnSegment>();
    base->row_count = 2;
    base->columns = {{std::int64_t{1}, std::int64_t{2}},
                     {std::string{"one"}, std::monostate{}},
                     {1.25, -2.5},
                     {true, false}};
    table.base = std::move(base);
    table.delta.push_back(Row{{std::numeric_limits<std::int64_t>::min(), std::string{"three"}, 3.5, true}});
    state.tables.emplace("sample", std::move(table));
    return state;
}

/// Confirms bounded codec cuts return a resource error and leave witnesses private.
void validation_allocation_failure() {
    using namespace glifistore;
    using namespace glifistore::detail;

    auto state = sample();
    auto& first = state.tables["ordered"];
    first.columns = {{"id", SqlType::bigint, true, false}};
    first.delta.push_back(Row{{std::int64_t{1}}});
    const auto canonical = validate_catalog(state);
    require(canonical.has_value(), "validate the allocation fixture");

    const auto check_cuts = [](const auto& operation, const auto& verify) {
        constexpr std::size_t max_cuts = 128;
        for (std::size_t cut = 0; cut != max_cuts; ++cut) {
            const auto checked = [&] {
                const test::AllocationFailure exhausted{cut};
                return operation();
            }();
            verify(checked);
            if (checked) {
                require(cut > 0, "the allocation fixture must exercise at least one cut");
                return;
            }
            require(checked.error().code == ErrorCode::limit && checked.error().message.empty(),
                    "the validator reports allocation failure without allocating a diagnostic");
        }
        require(false, "the small fixture must succeed after its bounded allocation prefix");
    };

    check_cuts([&] { return validate_catalog(state); },
               [&](const auto& extent) {
                   require(!extent || *extent == *canonical, "validation retry preserves exact extent");
               });
    check_cuts([&] { return validate_memory_catalog(state, "ordered"); },
               [&](const auto& extent) {
                   require(extent ? (*extent == *canonical && first.memory_primary_key)
                                  : !first.memory_primary_key,
                           "only successful validation installs the ordered witness");
               });
}

/// Checks reopened schema reproduces the exact bytes.
void shared_table_columns() {
    using namespace glifistore;
    using namespace glifistore::detail;
    const auto pinned = sample();
    auto candidate = pinned;
    const auto& original = pinned.tables.at("sample").columns;
    auto& edited = candidate.tables.at("sample").columns;
    require(&edited[1] == &original[1], "catalog copies retain one column owner");
    const auto baseline = validate_catalog(pinned);

    std::vector<Column> replacement(edited.begin(), edited.end());
    replacement[1].name = std::string(80, 'n');
    const auto name = replacement[1].name;
    edited = std::move(replacement);
    require(&edited[1] != &original[1] && edited[1].name == name && original[1].name == "name",
            "replacing private metadata preserves the pinned schema");

    const auto unchanged = validate_catalog(pinned);
    const auto updated = validate_catalog(candidate);
    require(baseline && unchanged && updated && *unchanged == *baseline && *updated != *baseline,
            "private schema replacement leaves the original extent unchanged");
}

/// Checks rejection of malformed catalog state, including duplicate or NULL primary keys.
void malformed_state() {
    using namespace glifistore;
    auto state = sample();
    state.tables.at("sample").delta.mutable_at(0)[0] = std::int64_t{1};
    require(!detail::validate_catalog(state), "duplicate PRIMARY KEY encoded");
    state = sample();
    state.tables.at("sample").delta.mutable_at(0)[0] = std::monostate{};
    require(!detail::validate_catalog(state), "NULL PRIMARY KEY encoded");
    state = sample();
    state.tables.at("sample").delta.mutable_at(0)[2] = std::numeric_limits<double>::infinity();
    require(!detail::validate_catalog(state), "infinite DOUBLE encoded");
    state = sample();
    state.tables.at("sample").delta.mutable_at(0)[1] = std::string(101, 'a');
    require(!detail::validate_catalog(state), "VARCHAR constraint ignored by codec");
    state = sample();
    auto& columns = state.tables.at("sample").columns;
    auto duplicate = std::vector<Column>(columns.begin(), columns.end());
    duplicate[1].name = duplicate[0].name;
    columns = std::move(duplicate);
    require(!detail::validate_catalog(state), "duplicate column name encoded");
    state = sample();
    auto ragged = std::make_shared<detail::ColumnSegment>(*state.tables.at("sample").base);
    ragged->columns[0].pop_back();
    state.tables.at("sample").base = std::move(ragged);
    require(!detail::validate_catalog(state), "ragged column segment encoded");
}

/// Checks that count-only validation and reserved encoding preserve the first checked encoding error.
void count_only_validation() {
    using namespace glifistore;
    using namespace glifistore::detail;

    const auto require_rejection = [](const CatalogState& state, std::string_view diagnostic) {
        const auto validated = validate_catalog(state);
        require(!validated && validated.error().code == ErrorCode::corruption &&
                    validated.error().message == diagnostic && validated.error().offset == 0,
                "catalog validation reports the first checked failure");
    };
    auto mixed = sample();
    require(validate_catalog(mixed).has_value(), "admit the mixed base and delta");
    mixed.tables.at("sample").delta.mutable_at(0)[2] = std::numeric_limits<double>::infinity();
    require_rejection(mixed, "non-finite persisted DOUBLE");
    mixed.tables.at("sample").delta.mutable_at(0)[0] = std::int64_t{1};
    require_rejection(mixed, "duplicate persisted PRIMARY KEY");

    CatalogState keys;
    Table table;
    table.columns = {{"v", SqlType::text, true, false, 0}};
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = 1;
    base->columns = {{std::string(256, 'a')}};
    table.base = std::move(base);
    table.delta.push_back(Row{{std::string(256, 'b')}});
    keys.tables.emplace("keys", std::move(table));
    require(validate_catalog(keys).has_value(), "key membership admits distinct borrowed TEXT values");
    keys.tables.at("keys").delta.mutable_at(0)[0] = std::string(256, 'a');
    require_rejection(keys, "duplicate persisted PRIMARY KEY");

    // Account for 64 tables with four-byte names, one one-byte column name and five TEXT rows each.
    constexpr std::size_t header_bytes = 8 + 8 + 4;
    constexpr std::size_t table_metadata = (4 + 4) + (1 + 4) + (4 + 1 + 1 + 1 + 4) + 8 + 8;
    constexpr std::size_t table_count = 64;
    constexpr std::size_t text_rows = 5;
    constexpr std::size_t table_bytes = table_metadata + text_rows * (1 + 4);
    constexpr std::size_t last_text_bytes = kMaxCatalogBytes - header_bytes - table_count * table_bytes -
                                            (table_count * text_rows - 1) * kMaxTextBytes;
    static_assert(last_text_bytes > 0 && last_text_bytes < kMaxTextBytes);
    auto full = std::make_shared<ColumnSegment>();
    full->row_count = text_rows;
    full->columns.emplace_back(text_rows, std::string(kMaxTextBytes, 'x'));
    auto last = std::make_shared<ColumnSegment>(*full);
    auto& last_text = std::get<std::string>(last->columns.front().back());
    last_text.resize(last_text_bytes);
    CatalogState bounded;
    for (std::size_t index = 0; index < table_count; ++index) {
        Table entry;
        entry.columns = {{"v", SqlType::text, false, true, 0}};
        entry.base = index + 1 == table_count ? last : full;
        bounded.tables.emplace("t" + std::to_string(100 + index), std::move(entry));
    }
    const auto full_extent = validate_catalog(bounded);
    require(full_extent && *full_extent == kMaxCatalogBytes, "count-only accepts the exact 320 MiB cap");
    last_text.push_back('x');
    const auto oversized = validate_catalog(bounded);
    require(!oversized && oversized.error().code == ErrorCode::limit &&
                oversized.error().message == "catalog resident data exceeds 320 MiB limit",
            "count-only rejects one byte beyond the cap using shared input storage");

    constexpr std::size_t native_rows = 64;
    constexpr auto native_extent = table_metadata + native_rows * kCatalogBigintCellBytes;
    static_assert(last_text_bytes > native_extent);
    last_text.resize(last_text_bytes - native_extent + 1);
    Table native;
    native.columns = {{"v", SqlType::bigint, false, false}};
    native.delta = DeltaRows(DeltaRows::Format::bigints);
    for (std::size_t ordinal = 0; ordinal < native_rows; ++ordinal) {
        native.delta.append_bigints_row(1)[0] = static_cast<std::int64_t>(ordinal);
    }
    bounded.tables.emplace("t200", std::move(native));
    const auto rejected_span = validate_catalog(bounded);
    require(!rejected_span && rejected_span.error().code == ErrorCode::limit &&
                rejected_span.error().message == "catalog resident data exceeds 320 MiB limit",
            "native BIGINT emission retains the canonical rejection one byte over the cap");
}

/// Count identical physical cells once for each table that encodes them.
void catalog_cell_limit_across_tables() {
    using namespace glifistore;
    using namespace glifistore::detail;

    constexpr auto table_count = kMaxCells / kMaxRows;
    static_assert(table_count > 1 && table_count < kMaxTables && kMaxCells % kMaxRows == 0);
    Table table;
    table.columns = {{"v", SqlType::bigint, false, false}};
    auto shared = std::make_shared<ColumnSegment>();
    shared->row_count = kMaxRows;
    shared->prepare_columns(table.columns);
    shared->build_bigint_column(0).resize(kMaxRows, 7);
    table.base = std::move(shared);

    CatalogState catalog;
    for (std::size_t index = 0; index < table_count; ++index) {
        catalog.tables.emplace("t" + std::to_string(index), table);
    }
    auto& excess = catalog.tables["z"];
    excess.columns = table.columns;
    const auto exact = validate_catalog(catalog);
    require(exact && *exact < kMaxCatalogBytes,
            "the exact global cell allowance fits below the independent snapshot byte cap");

    excess.delta.push_back(Row{{std::int64_t{1}}});
    const auto rejected = validate_catalog(catalog);
    require(!rejected && rejected.error().code == ErrorCode::limit,
            "one additional cell in a separate table exhausts the global cell allowance");
}

/// Parses and applies one statement directly to the fixture catalog.
glifistore::Result<glifistore::QueryResult> execute(glifistore::detail::CatalogState& state,
                                                    std::string_view input,
                                                    std::span<const glifistore::Value> parameters = {}) {
    const auto statement = glifistore::sql::parse(input);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    return glifistore::detail::run_statement(state, *statement, parameters);
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Checks generic INSERT detects an embedded-zero key from the delta.
void generic_dml_primary_key_validation() {
    using namespace glifistore;
    using namespace glifistore::detail;

    CatalogState legacy_real;
    take(execute(legacy_real, "CREATE TABLE sample (id DOUBLE PRIMARY KEY, payload BIGINT NOT NULL)"));
    auto& rows = legacy_real.tables.at("sample").delta;
    rows.push_back(Row{{8.0, std::int64_t{1}}});
    rows.push_back(Row{{std::int64_t{4}, std::int64_t{2}}});
    rows.push_back(Row{{4.0, std::int64_t{3}}});
    require(take(execute(legacy_real, "UPDATE sample SET payload = payload + 1")).affected_rows == 3 &&
                std::holds_alternative<std::int64_t>(rows[1][0]) &&
                std::holds_alternative<double>(rows[2][0]),
            "disordered REAL keys keep distinct numeric variant identities");
    const auto duplicate = [](const Result<QueryResult>& result) {
        return !result && result.error().code == ErrorCode::constraint &&
               result.error().message == "duplicate PRIMARY KEY";
    };
    auto malformed = legacy_real;
    malformed.tables.at("sample").delta.push_back(Row{{std::int64_t{4}, std::monostate{}}});
    const auto earlier = execute(malformed, "UPDATE sample SET payload = payload WHERE FALSE");
    require(!earlier && earlier.error().message == "NULL violates constraint on payload",
            "a failing cell takes precedence over a duplicate key from the same row");
    rows.push_back(Row{{std::int64_t{4}, std::int64_t{4}}});
    rows.push_back(Row{{std::int64_t{6}, std::monostate{}}});
    require(duplicate(execute(legacy_real, "UPDATE sample SET payload = payload WHERE FALSE")),
            "an exact variant duplicate takes precedence over a failing later row");

    auto database = take(Database::open(":memory:"));
    take(
        database.execute("CREATE TABLE keyed (id TEXT PRIMARY KEY, payload BIGINT NOT NULL) STORAGE HYBRID"));
    const std::string first{"b\0base", 6};
    const std::string tail{"b\0tail", 6};
    take(database.execute("INSERT INTO keyed VALUES (?, 1), ('a', 2)", first));
    require(database.consolidate().has_value(), "consolidate TEXT key base");
    take(database.execute("INSERT INTO keyed VALUES (?, 3)", tail));
    auto writer = take(database.begin_transaction());
    require(duplicate(writer.execute("UPDATE keyed SET id = ? WHERE payload = 3", first)),
            "materialized UPDATE detects an embedded-zero key from the base");
    require(duplicate(writer.execute("INSERT INTO keyed VALUES (?, 4)", tail)),
            "generic INSERT detects an embedded-zero key from the delta");
    const auto bad_value = writer.execute("INSERT INTO keyed VALUES (?, 4), ('fresh', NULL)", first);
    require(!bad_value && bad_value.error().message == "NULL violates constraint on payload",
            "INSERT still evaluates and coerces rows before membership validation");
    require(take(writer.query("SELECT id FROM keyed WHERE payload = 3")).rows.front().values ==
                std::vector<Value>{tail},
            "failed DML leaves the candidate transaction unchanged");
    take(writer.execute("UPDATE keyed SET payload = 4 WHERE payload = 3"));
    require(writer.commit().has_value(), "successful mutation after checked DML failures commits");
    require(take(database.query("SELECT id FROM keyed WHERE payload = 4")).rows.front().values ==
                std::vector<Value>{tail},
            "the original TEXT key bytes remain unchanged");
}

template <typename T>
concept ReadableRowValue = requires(const glifistore::Row& row) { row.get<T>(0); };

static_assert(ReadableRowValue<std::monostate>);
static_assert(ReadableRowValue<std::int64_t>);
static_assert(ReadableRowValue<double>);
static_assert(ReadableRowValue<std::string>);
static_assert(ReadableRowValue<bool>);
static_assert(!ReadableRowValue<std::uint64_t>);
static_assert(!ReadableRowValue<std::string_view>);
static_assert(!ReadableRowValue<const std::string>);
static_assert(std::same_as<decltype(std::declval<const glifistore::Row&>().get<std::string>(0)),
                           glifistore::Result<std::reference_wrapper<const std::string>>>);

/// Checks that typed access and expected errors leave the row unchanged.
void typed_row_access() {
    using namespace glifistore;
    const Row row{{std::monostate{}, std::int64_t{42}, 1.25, std::string(65536, 'x'), true}};
    const auto before = row.values;
    take(row.get<std::monostate>(0));
    require(take(row.get<std::int64_t>(1)).get() == 42 && take(row.get<double>(2)).get() == 1.25 &&
                take(row.get<bool>(4)).get(),
            "typed row values are borrowed successfully");
    const auto text = take(row.get<std::string>(3));
    require(std::addressof(text.get()) == std::get_if<std::string>(&row.values[3]) &&
                text.get().size() == 65536,
            "typed text access borrows the stored string without copying");
    const auto missing = row.get<std::int64_t>(row.values.size());
    const auto excessive = row.get<bool>(std::numeric_limits<std::size_t>::max());
    const auto empty = Row{}.get<bool>(0);
    require(!missing && missing.error().code == ErrorCode::invalid_argument && !excessive &&
                excessive.error().code == ErrorCode::invalid_argument && !empty &&
                empty.error().code == ErrorCode::invalid_argument,
            "invalid row indices return expected errors");
    const auto wrong = row.get<double>(1);
    const auto null_as_text = row.get<std::string>(0);
    const auto text_as_null = row.get<std::monostate>(3);
    require(!wrong && wrong.error().code == ErrorCode::invalid_argument && !null_as_text &&
                null_as_text.error().code == ErrorCode::invalid_argument && !text_as_null &&
                text_as_null.error().code == ErrorCode::invalid_argument,
            "type mismatch and SQL NULL require exact typed access");
    require(row.values == before, "typed access and expected errors leave the row unchanged");
}

/// Checks exact mixed numeric comparison above DOUBLE integer precision, NULL logic and simultaneous assignments.
void execution_semantics() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (id BIGINT PRIMARY KEY, n BIGINT, flag BOOLEAN, description TEXT)"));
    take(execute(state, "INSERT INTO a VALUES (1, 9007199254740993, NULL, 'x'), (2, NULL, TRUE, 'y')"));
    const auto nulls =
        take(execute(state, "SELECT flag AND FALSE, flag OR TRUE, NOT flag, n = NULL FROM a WHERE id = 1"));
    require(!take(nulls.rows[0].get<bool>(0)).get() && take(nulls.rows[0].get<bool>(1)).get(),
            "SQL three-valued logic annihilators failed");
    require(std::holds_alternative<std::monostate>(nulls.rows[0].values[2]) &&
                std::holds_alternative<std::monostate>(nulls.rows[0].values[3]),
            "SQL NULL propagation failed");
    const auto exact =
        take(execute(state, "SELECT n > 9007199254740992.0, n = 9007199254740992.0 FROM a WHERE id=1"));
    require(take(exact.rows[0].get<bool>(0)).get() && !take(exact.rows[0].get<bool>(1)).get(),
            "mixed numeric comparison rounded BIGINT");
    const auto grouped = take(execute(state, "SELECT flag, COUNT(n), COUNT(*), SUM(n) FROM a GROUP BY flag"));
    require(grouped.rows.size() == 2, "NULL grouping failed");
    require(!execute(state, "SELECT SUM(description) FROM a WHERE FALSE"),
            "binder accepted invalid aggregate hidden by filter");
    require(!execute(state, "SELECT id, SUM(n) FROM a"), "ungrouped projection accepted");
    require(!execute(state, "SELECT COUNT(SUM(n)) FROM a"), "nested aggregate accepted");
    require(!execute(state, "SELECT n FROM a WHERE n"), "non-BOOLEAN predicate accepted");
    require(!execute(state, "SELECT id + 9223372036854775807 FROM a"), "BIGINT addition overflow accepted");
    require(!execute(state, "SELECT -9223372036854775808 / -1 FROM a"), "BIGINT division overflow accepted");
    require(!execute(state, "SELECT -9223372036854775808 * -1 FROM a"),
            "BIGINT multiplication overflow accepted");
    require(!execute(state, "SELECT 9223372036854775807 - -1 FROM a"),
            "BIGINT subtraction overflow accepted");
    require(!execute(state, "SELECT 1 / 0 FROM a"), "division by zero accepted");
    take(execute(state, "UPDATE a SET n = id, id = n WHERE id=1"));
    const auto simultaneous = take(execute(state, "SELECT id, n FROM a WHERE n=1"));
    require(take(simultaneous.rows[0].get<std::int64_t>(0)).get() == 9007199254740993 &&
                take(simultaneous.rows[0].get<std::int64_t>(1)).get() == 1,
            "UPDATE assignments were sequential");
}

/// Checks 100 COUNT evaluations use exactly the ten-million-unit budget.
void bounded_aggregation() {
    using namespace glifistore;
    constexpr std::size_t row_count = 99999;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (n BIGINT) STORAGE HYBRID"));
    auto base = std::make_shared<detail::ColumnSegment>();
    base->row_count = row_count;
    base->columns.emplace_back(row_count, Value{std::int64_t{1}});
    state.tables.at("a").base = std::move(base);
    std::string input = "SELECT COUNT(*)";
    for (int index = 1; index < 100; ++index) {
        input += ", COUNT(*)";
    }
    const auto exact = take(execute(state, input + " FROM a"));
    require(
        exact.rows.size() == 1 && exact.rows[0].values.size() == 100 &&
            std::ranges::all_of(exact.rows[0].values,
                                [](const Value& count) { return count == Value{std::int64_t{row_count}}; }),
        "100 COUNT evaluations use exactly the ten-million-unit budget");
    const auto excessive = execute(state, input + ", COUNT(*) FROM a");
    require(!excessive && excessive.error().code == ErrorCode::limit,
            "aggregate execution budget was not enforced across bulk counts");
    const auto later_error = execute(state, input + ", 1 / 0 FROM a");
    require(!later_error && later_error.error().code == ErrorCode::limit,
            "exhausted budget must precede a later expression error");
}

/// Binds positional parameters for an INSERT and a checked SELECT on the same catalog.
void parameter_binding() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (id BIGINT PRIMARY KEY, name TEXT)"));
    const std::array<Value, 2> values = {std::int64_t{42}, std::string{"Mario"}};
    take(execute(state, "INSERT INTO a VALUES (?, ?)", values));
    const auto selected =
        take(execute(state, "SELECT name FROM a WHERE id = ?", std::span<const Value>(values).first(1)));
    require(selected.rows.size() == 1 && take(selected.rows[0].get<std::string>(0)).get() == "Mario",
            "parameterized INSERT and SELECT binding failed");
    require(!execute(state, "SELECT name FROM a WHERE id = ?"), "missing parameter accepted");
    require(!execute(state, "SELECT name FROM a", values), "extra parameters accepted");
}

/// Compares const-snapshot SELECT with ordinary execution and checks source and result ownership.
void const_snapshot_execution() {
    using namespace glifistore;
    auto mutable_state = sample();
    const auto before = detail::validate_catalog(mutable_state);
    require(before.has_value(), "encode const snapshot fixture");
    const auto statement = sql::parse("SELECT id, name, value FROM sample WHERE id = ?");
    require(statement.has_value(), "parse const snapshot SELECT");
    const auto& command = std::get<sql::Select>(*statement);
    const std::array<Value, 1> parameters{std::int64_t{1}};
    const auto& snapshot = mutable_state;
    const auto borrowed = detail::run_select(snapshot, command, parameters);
    const auto existing = detail::run_statement(mutable_state, *statement, parameters);
    require(borrowed && existing && borrowed->columns == existing->columns && borrowed->rows.size() == 1 &&
                borrowed->rows.size() == existing->rows.size(),
            "const snapshot SELECT result dimensions differ");
    require(borrowed->rows[0].values == existing->rows[0].values &&
                take(borrowed->rows[0].get<std::string>(1)).get() == "one",
            "const snapshot SELECT values differ");
    const auto after_selection = detail::validate_catalog(mutable_state);
    require(after_selection && *after_selection == *before, "SELECT mutated the source catalog");
    require(!detail::run_select(snapshot, command, {}), "const snapshot accepted missing parameters");
    const std::array<Value, 2> extra{std::int64_t{1}, true};
    require(!detail::run_select(snapshot, command, extra), "const snapshot accepted extra parameters");
    const auto missing = sql::parse("SELECT * FROM missing");
    require(missing && !detail::run_select(snapshot, std::get<sql::Select>(*missing), {}),
            "const snapshot accepted missing table");

    detail::CatalogState rows;
    take(execute(rows, "CREATE TABLE a (id BIGINT PRIMARY KEY, name TEXT)"));
    const std::string long_text(65536, 'x');
    const std::array<Value, 2> values{std::int64_t{1}, long_text};
    take(execute(rows, "INSERT INTO a VALUES (?, ?)", values));
    const auto row_select = sql::parse("SELECT name FROM a WHERE id = 1");
    require(row_select.has_value(), "parse row snapshot SELECT");
    const auto result = detail::run_select(rows, std::get<sql::Select>(*row_select), {});
    require(result && result->rows.size() == 1 &&
                take(result->rows[0].get<std::string>(0)).get() == long_text,
            "borrowed delta SELECT lost string contents");
    take(execute(rows, "UPDATE a SET name = 'changed' WHERE id = 1"));
    require(take(result->rows[0].get<std::string>(0)).get() == long_text,
            "result string borrowed mutable source storage");
}

/// Exercises an eligible parallel SELECT and checks that the worker pool preserves base and delta row order.
void select_worker_admission() {
    using namespace glifistore;
    using namespace glifistore::detail;

    auto source = sample();
    const auto statement = take(sql::parse("SELECT id, name FROM sample"));
    const auto& selection = std::get<sql::Select>(statement);
    DatabaseState workers;
    workers.max_workers = 4;
    require(take(run_select(source, selection, {}, &workers)).rows.size() == 3 && !workers.executor,
            "below-threshold SELECT must leave the pool uncreated");

    auto& table = source.tables.at("sample");
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = 1025;
    base->columns.resize(table.columns.size());
    for (std::size_t row = 0; row < base->row_count; ++row) {
        base->columns[0].emplace_back(static_cast<std::int64_t>(row));
        base->columns[1].emplace_back(row % 7 == 0 ? Value{} : Value(std::string(35, 'x')));
        base->columns[2].emplace_back(1.25);
        base->columns[3].emplace_back(true);
    }
    table.base = std::move(base);
    const auto zero = take(sql::parse("SELECT id, name FROM sample FETCH FIRST 0 ROWS ONLY"));
    require(take(run_select(source, std::get<sql::Select>(zero), {}, &workers)).rows.empty() &&
                !workers.executor,
            "zero FETCH must finish before starting a pool");

    const auto reference = take(run_select(source, selection, {}));
    const auto equal_result = [&](const QueryResult& result) {
        return result.columns == reference.columns &&
               std::ranges::equal(result.rows, reference.rows, {}, &Row::values, &Row::values);
    };
    require(equal_result(take(run_select(source, selection, {}, &workers))) && workers.executor &&
                workers.executor->worker_count() == workers.max_workers,
            "eligible SELECT must create the bounded pool and preserve base and delta rows");
    workers.parallel_thresholds.select_scan_min_rows = 5;
    const auto count = take(sql::parse("SELECT COUNT(id), COUNT(name) FROM sample"));
    const auto& count_selection = std::get<sql::Select>(count);
    const auto count_reference = take(run_select(source, count_selection, {}));

    auto* const executor = workers.executor.get();
    std::latch entered{1};
    std::binary_semaphore release{0};
    bool callback_started = false;
    Result<void> occupying_result;
    std::jthread occupying([&](std::stop_token token) {
        const std::stop_callback on_stop(token, [&] { release.release(); });
        occupying_result = executor->parallel_for(1, [&](std::size_t) {
            callback_started = true;
            entered.count_down();
            release.acquire();
        });
        if (!callback_started) {
            entered.count_down();
        }
    });
    entered.wait();
    require(callback_started, "fixture must occupy the executor before the test query");
    const auto fallback = run_select(source, selection, {}, &workers);
    const auto count_fallback = run_select(source, count_selection, {}, nullptr, &workers);
    occupying.request_stop();
    occupying.join();
    require(occupying_result && fallback && equal_result(*fallback) && workers.executor.get() == executor,
            "busy fallback must preserve the exact result and reuse the same pool");
    require(
        count_fallback && count_fallback->columns == count_reference.columns &&
            std::ranges::equal(count_fallback->rows, count_reference.rows, {}, &Row::values, &Row::values),
        "busy count scan must preserve serial results");
}

/// Updates a narrow projection while preserving untouched cells and their owners.
void narrow_updates() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE a (id BIGINT PRIMARY KEY, name TEXT, n BIGINT)"));
    const std::string long_text(65536, 'x');
    const std::array<Value, 3> values{std::int64_t{1}, long_text, std::int64_t{7}};
    take(execute(state, "INSERT INTO a VALUES (?, ?, ?)", values));
    take(execute(state, "UPDATE a SET n = n + 1 WHERE id = 1"));
    const auto selected = take(execute(state, "SELECT name, n FROM a"));
    require(take(selected.rows[0].get<std::string>(0)).get() == long_text &&
                take(selected.rows[0].get<std::int64_t>(1)).get() == 8,
            "narrow UPDATE altered an untouched string column");
    const auto before = detail::validate_catalog(state);
    require(before.has_value(), "encode before failing UPDATE");
    require(!execute(state, "UPDATE a SET name = 'changed', n = 1 / 0"),
            "failing prepared UPDATE was accepted");
    const auto after_failure = detail::validate_catalog(state);
    require(after_failure && *after_failure == *before, "failed prepared UPDATE published assignments");
}

/// Verify that rewriting large TEXT cells does not allocate copies of the old payloads.
void shared_text_replacements_skip_old_payloads(bool consolidated) {
    using namespace glifistore;
    constexpr auto schema =
        "CREATE TABLE updates (id BIGINT PRIMARY KEY, a TEXT NOT NULL, b TEXT NOT NULL, flag BIGINT)";
    constexpr auto read = "SELECT a, b, flag FROM updates WHERE id = 1";
    const std::string left(96 * 1024, 'a');
    const std::string right(128 * 1024, 'b');
    const auto database = take(Database::open(":memory:"));
    take(database.execute(schema));
    take(database.execute("INSERT INTO updates VALUES (1, ?, ?, 10), (2, 'left', 'right', 20)", left, right));
    if (consolidated) {
        require(database.consolidate().has_value(), "test fixture has a consolidated base");
    }
    take(database.execute("INSERT INTO updates VALUES (3, 'delta left', 'delta right', 30)"));
    auto pinned = take(database.begin_transaction());
    auto writer = take(database.begin_transaction());

    const auto bounded = [&](std::string_view sql) {
        const test::AllocationFailure cut{test::AllocationLimits{.maximum_bytes = 64 * 1024}};
        return writer.execute(sql);
    };
    const auto failed = bounded("UPDATE updates SET a = 'new a' WHERE id = 1");
    require(!failed && failed.error().code == ErrorCode::limit &&
                take(writer.query(read)).rows.front().values ==
                    std::vector<Value>{left, right, std::int64_t{10}},
            "copy failure for a retained cell leaves the private row intact");
    const auto rejected = bounded("UPDATE updates SET b = 'bad b', a = 'bad a' WHERE 1 / (2 - id) > 0");
    require(!rejected && rejected.error().message == "invalid BIGINT division" &&
                take(writer.query(read)).rows.front().values ==
                    std::vector<Value>{left, right, std::int64_t{10}},
            "later predicate rejection discards the prepared replacement row");
    const auto hit = bounded("UPDATE updates SET b = 'new b', flag = flag + 1, a = 'new a' WHERE id = 1");
    require(hit && hit->affected_rows == 1, "no replaced TEXT is copied under the allocation cap");
    require(writer.commit().has_value(), "commit admitted ordered replacements");

    require(
        take(database.query(read)).rows.front().values ==
                std::vector<Value>{std::string{"new a"}, std::string{"new b"}, std::int64_t{11}} &&
            take(database.query("SELECT a, b, flag FROM updates WHERE id = 2")).rows.front().values ==
                std::vector<Value>{std::string{"left"}, std::string{"right"}, std::int64_t{20}} &&
            take(database.query("SELECT a, b, flag FROM updates WHERE id = 3")).rows.front().values ==
                std::vector<Value>{std::string{"delta left"}, std::string{"delta right"}, std::int64_t{30}} &&
            take(pinned.query(read)).rows.front().values == std::vector<Value>{left, right, std::int64_t{10}},
        "new, adjacent and pinned cells all keep their exact values");
}

/// Checks that a later-row UPDATE failure preserves every row in the prior working catalog.
void working_extent_publication() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE retained (id BIGINT PRIMARY KEY, body TEXT) STORAGE HYBRID"));
    auto writer = take(database.begin_transaction());
    take(writer.execute("INSERT INTO retained VALUES (1, 'first')"));
    const std::string body(32768, 'k');
    take(writer.execute("UPDATE retained SET body = ? WHERE id = 1", body));

    const auto rejected = writer.execute("INSERT INTO retained VALUES (2, ?), (1, 'duplicate')", body);
    require(!rejected && rejected.error().code == ErrorCode::constraint,
            "a later failed write leaves the previously validated candidate in place");
    constexpr std::string_view query = "SELECT id, body FROM retained ORDER BY id";
    const std::vector<Value> expected{std::int64_t{1}, body};
    const auto working = take(writer.query(query));
    require(working.rows.size() == 1 && working.rows.front().values == expected,
            "a read observes the last successful candidate after failed write");
    take(writer.execute("INSERT INTO retained VALUES (2, 'second')"));
    const auto failed_update = writer.execute("UPDATE retained SET body = 'changed' WHERE 1 / (2 - id) > 0");
    require(!failed_update && failed_update.error().message == "invalid BIGINT division",
            "a later UPDATE predicate error rejects the statement");
    const std::vector<Value> second{std::int64_t{2}, std::string{"second"}};
    const auto after_update = take(writer.query(query));
    require(after_update.rows.size() == 2 && after_update.rows[0].values == expected &&
                after_update.rows[1].values == second,
            "a later-row UPDATE failure preserves every row in the prior working catalog");
    require(take(database.query(query)).rows.empty(), "private candidate is unpublished before commit");
    require(writer.commit().has_value(), "memory commit accepts the previously validated candidate");
    const auto committed = take(database.query(query));
    require(committed.rows.size() == 2 && committed.rows[0].values == expected &&
                committed.rows[1].values == second,
            "publication uses the current validated candidate after a failed replacement");

    require(database.consolidate().has_value(), "build an immutable base for INSERT validation");
    auto mixed = take(database.begin_transaction());
    take(mixed.execute("INSERT INTO retained VALUES (3, 'delta')"));
    const auto duplicate_base = mixed.execute("INSERT INTO retained VALUES (4, 'candidate'), (1, 'base')");
    const auto duplicate_delta = mixed.execute("INSERT INTO retained VALUES (3, 'duplicate')");
    require(!duplicate_base && duplicate_base.error().code == ErrorCode::constraint && !duplicate_delta &&
                duplicate_delta.error().code == ErrorCode::constraint,
            "borrowed INSERT validation enforces uniqueness across base and delta");
    const auto after_inserts = take(mixed.query(query));
    require(after_inserts.rows.size() == 3 && after_inserts.rows[0].values == expected &&
                after_inserts.rows[1].values == second &&
                after_inserts.rows[2].values == std::vector<Value>{std::int64_t{3}, std::string{"delta"}},
            "failed mixed INSERTs retain the previous accepted base and delta rows");
}

/// Checks flat keyed appends across a shared tail, a deletion gap and a failed batch.
void packed_keyed_appends() {
    using namespace glifistore;
    auto database = take(Database::open(":memory:"));
    take(database.execute("CREATE TABLE a (id BIGINT PRIMARY KEY, payload BIGINT)"));
    std::string sql = "INSERT INTO a VALUES ";
    std::vector<Value> values;
    for (std::int64_t key = 0; key < 63; ++key) {
        sql += key == 0 ? "(?, ?)" : ", (?, ?)";
        values.emplace_back(key);
        values.emplace_back(-key);
    }
    require(take(database.execute(sql, std::span<const Value>(values))).affected_rows == 63,
            "first keyed append installs the flat positional batch");
    auto reader = take(database.begin_transaction());
    auto writer = take(database.begin_transaction());
    require(take(writer.execute("DELETE FROM a WHERE id = ?", 10)).affected_rows == 1,
            "private delete prepares a physical gap ahead of the tail");
    std::array<Value, 2> arguments{std::int64_t{63}, std::int64_t{-63}};
    require(take(writer.execute("INSERT INTO a VALUES (?, ?)", std::span<const Value>(arguments)))
                    .affected_rows == 1,
            "checked arguments fill the shared tail without allocating another block");
    arguments[1] = std::string{"reused input"};
    require(take(writer.execute("INSERT INTO a VALUES (?, ?)", 64, -64)).affected_rows == 1,
            "the next borrowed batch starts a new block while the first row keeps its own values");
    constexpr std::string_view append = "INSERT INTO a VALUES (?, ?), (?, ?)";
    const auto duplicate = writer.execute(append, 65, -65, 11, -11);
    require(!duplicate && duplicate.error().code == ErrorCode::constraint,
            "fallback reports a duplicate after a valid prefix without appending it");
    require(take(writer.execute(append, 66, -66, 65, -65)).affected_rows == 2,
            "fallback accepts unique keys in inverted order");
    require(writer.commit().has_value(), "validated appends and deletion publish together");
    const auto old_count = take(reader.query("SELECT COUNT(*) FROM a"));
    require(old_count.rows.front().values == std::vector<Value>{std::int64_t{63}},
            "pinned reader retains the original directory");
    const auto current = take(database.query("SELECT id, payload FROM a ORDER BY id"));
    require(current.rows.size() == 66, "exact successor row count");
    for (std::size_t row = 0; row < current.rows.size(); ++row) {
        const auto key = static_cast<std::int64_t>(row + (row >= 10 ? 1 : 0));
        require(current.rows[row].values == std::vector<Value>{key, -key},
                "every survivor and appended key retains its value and logical order");
    }
}

struct ConstantPrimaryKeyHash {
    inline static std::size_t calls = 0;

    /// Counts comparator calls so the fixture can distinguish the executed path.
    std::size_t operator()(const glifistore::Value&) const {
        ++calls;
        return 0;
    }
};

/// Checks growth reuses hashes and promotion caps the probe work.
void bounded_catalog_key_probe() {
    using namespace glifistore;
    using namespace glifistore::detail;

    std::array<Value, 40> keys;
    BoundedBorrowedKeys<ConstantPrimaryKeyHash> membership;
    membership.start(1);
    ConstantPrimaryKeyHash::calls = 0;
    for (std::size_t ordinal = 0; ordinal < keys.size(); ++ordinal) {
        keys[ordinal] = static_cast<std::int64_t>(ordinal);
        require(membership.insert(keys[ordinal]), "admit a unique colliding key through promotion");
    }
    require(ConstantPrimaryKeyHash::calls == 33, "growth reuses hashes and promotion caps the probe work");
    for (const auto& key : keys) {
        require(!membership.insert(key), "promotion retains every previously admitted key");
    }
    require(ConstantPrimaryKeyHash::calls == 33, "balanced membership never returns to probing");
}

/// Verify growth, ownership transfer and canonical roundtrip at the dense mapping threshold.
void dense_bigint_mapping_lifetime() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr auto threshold = platform::kMinimumDenseBigintMapping;
    constexpr auto rows = threshold + 1;

    CatalogState source;
    auto& table = source.tables["dense"];
    table.columns = {{"key", SqlType::bigint, true, false}};
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = rows;
    base->prepare_columns(table.columns);
    auto& cells = base->build_bigint_column(0);
    cells.reserve(threshold - 1);
    for (std::size_t row = 0; row + 1 < threshold; ++row) {
        cells.push_back(static_cast<std::int64_t>(row) - 700);
    }
    const auto initial = reinterpret_cast<std::uintptr_t>(cells.data());
    cells.reserve(rows);
    require(reinterpret_cast<std::uintptr_t>(cells.data()) != initial && cells.front() == -700 &&
                cells.back() == static_cast<std::int64_t>(threshold) - 702,
            "growing from ordinary storage preserves every initialized word");
    cells.push_back(static_cast<std::int64_t>(threshold) - 701);
    cells.push_back(std::numeric_limits<std::int64_t>::max());
    const auto* const mapped = cells.data();
    const auto copied = cells;
    DenseBigintColumn moved(std::move(cells));
    require(moved.data() == mapped && copied.data() != mapped && std::ranges::equal(moved, copied),
            "move transfers the large allocation while copy owns distinct signed words");
    cells = std::move(moved);
    table.base = base;
    const auto expected = validate_catalog(source);
    require(expected.has_value(), "mapped BIGINT buffer admits its complete extent");
    auto copy = source;
    copy.tables.clear();
    require(cells.data() == mapped && std::ranges::equal(cells, copied),
            "releasing a catalog copy preserves the pinned mapped owner");
}

/// Checks that indexed write detaches the affected block and keeps the other blocks shared.
void shared_delta_row_blocks() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr auto block = DeltaRows::kRowsPerBlock;
    constexpr auto count = 3 * block - 1;
    const std::string body(80, 'a');
    CatalogState original;
    auto& table = original.tables["samples"];
    table.columns = {{"id", SqlType::bigint, true, false, 0}, {"body", SqlType::text, false, false, 0}};
    for (std::size_t index = 0; index < count; ++index) {
        table.delta.push_back(Row{{static_cast<std::int64_t>(index), body}});
    }
    const auto baseline = take(validate_catalog(original));
    auto candidate = original;
    const auto& before = table.delta;
    auto& edited = candidate.tables.at("samples").delta;
    require(edited[0].data() == before[0].data() && edited[block].data() == before[block].data() &&
                edited[count - 1].data() == before[count - 1].data(),
            "candidate initially shares rows across all blocks");

    edited.mutable_at(block)[1] = std::string{"changed"};
    require(edited[0].data() == before[0].data() && edited[block].data() != before[block].data() &&
                edited[count - 1].data() == before[count - 1].data(),
            "indexed write detaches the affected block and keeps the other blocks shared");
    require(std::get<std::string>(edited[block + 1][1]).data() !=
                std::get<std::string>(before[block + 1][1]).data(),
            "the detached block owns its TEXT values");

    std::array<Row, 2> tail{Row{{static_cast<std::int64_t>(count), std::string{"tail"}}},
                            Row{{static_cast<std::int64_t>(count + 1), std::string{"next block"}}}};
    edited.append(tail);
    require(edited.size() == count + 2 && before.size() == count &&
                edited[count - 1].data() != before[count - 1].data() &&
                edited[0].data() == before[0].data() &&
                std::get<std::int64_t>(edited[count][0]) == static_cast<std::int64_t>(count) &&
                std::get<std::int64_t>(edited[count + 1][0]) == static_cast<std::int64_t>(count + 1),
            "append copies the shared partial tail and crosses a block boundary in order");
    require(validate_catalog(candidate).has_value() && take(validate_catalog(original)) == baseline,
            "detaching and extending preserve the original catalog extent");
    edited.clear();
    require(edited.empty() && before.size() == count && std::get<std::string>(before[block][1]) == body,
            "clearing the private candidate leaves all original rows alive");

    DeltaRows formerly_shared;
    formerly_shared.push_back(Row{{std::int64_t{1}}});
    const auto prior_address = reinterpret_cast<std::uintptr_t>(formerly_shared[0].data());
    {
        const auto other = formerly_shared;
        require(other[0].data() == formerly_shared[0].data(), "the temporary owner shares its block");
    }
    formerly_shared.mutable_at(0)[0] = std::int64_t{2};
    require(reinterpret_cast<std::uintptr_t>(formerly_shared[0].data()) != prior_address &&
                std::get<std::int64_t>(formerly_shared[0][0]) == 2,
            "dropping the last alias does not thaw previously shared rows");
}

/// Checks that first-group edit keeps adjacent untouched blocks and the second group shared.
void shared_delta_directory_groups() {
    using namespace glifistore;
    using glifistore::detail::DeltaRows;
    constexpr auto block = DeltaRows::kRowsPerBlock;
    constexpr auto second_group = 32 * block;
    constexpr auto second_section = 8 * second_group;
    constexpr auto count = second_section - 1;
    constexpr auto first_edit = block;
    constexpr auto second_edit = second_section - second_group + block;
    std::vector<Row> rows;
    rows.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        rows.push_back(Row{{static_cast<std::int64_t>(index)}});
    }
    const auto shares = [](const DeltaRows& left, const DeltaRows& right, std::size_t index) {
        return left[index].data() == right[index].data();
    };
    const DeltaRows original(std::move(rows));
    auto first = original;
    first.mutable_at(first_edit)[0] = std::int64_t{-1};
    require(!shares(first, original, first_edit) && shares(first, original, 0) &&
                shares(first, original, second_group - 1) && shares(first, original, second_group) &&
                shares(first, original, second_edit),
            "first-group edit keeps adjacent untouched blocks and the second group shared");

    auto second = first;
    second.mutable_at(second_edit)[0] = std::int64_t{-2};
    require(shares(second, first, first_edit) && shares(second, first, second_group) &&
                !shares(second, first, second_edit) && std::get<std::int64_t>(second[first_edit][0]) == -1 &&
                std::get<std::int64_t>(second[second_edit][0]) == -2 &&
                std::get<std::int64_t>(first[second_edit][0]) == static_cast<std::int64_t>(second_edit),
            "distant group edit keeps the first edit and untouched rows shared with prior owners");

    const auto frozen = second;
    std::array<Row, 2> extra{Row{{static_cast<std::int64_t>(count)}},
                             Row{{static_cast<std::int64_t>(count + 1)}}};
    second.append(extra);
    require(second.size() == count + 2 && frozen.size() == count && original.size() == count &&
                shares(second, frozen, first_edit) && shares(second, frozen, second_edit) &&
                !shares(second, frozen, count - 1) && shares(frozen, original, count - 1) &&
                std::get<std::int64_t>(second[count - 1][0]) == static_cast<std::int64_t>(count - 1) &&
                std::get<std::int64_t>(second[count][0]) == static_cast<std::int64_t>(count) &&
                std::get<std::int64_t>(second[count + 1][0]) == static_cast<std::int64_t>(count + 1),
            "frozen partial tail detaches on append across a directory section boundary");

    auto latest = second;
    latest.mutable_at(second_section)[0] = std::int64_t{-3};
    latest.mutable_at(first_edit)[0] = std::int64_t{-4};
    require(!shares(latest, second, second_section) && !shares(latest, second, first_edit) &&
                shares(latest, second, second_section - 1) && shares(latest, second, second_edit) &&
                std::get<std::int64_t>(latest[second_section][0]) == -3 &&
                std::get<std::int64_t>(latest[first_edit][0]) == -4 &&
                std::get<std::int64_t>(second[second_section][0]) ==
                    static_cast<std::int64_t>(second_section) &&
                std::get<std::int64_t>(second[first_edit][0]) == -1,
            "two section edits preserve inherited blocks and earlier values in both sections");
}

/// Compare copy-on-write deletions and tail appends against an independent dense sequence.
void shared_delta_deletion_gaps() {
    using namespace glifistore;
    using namespace glifistore::detail;
    constexpr auto block = DeltaRows::kRowsPerBlock;
    constexpr auto count = 3 * block - 1;
    CatalogState original;
    auto& table = original.tables["samples"];
    table.columns = {{"id", SqlType::bigint, true, false, 0}, {"body", SqlType::text, false, false, 0}};
    std::vector<Row> oracle;
    for (std::size_t index = 0; index < count; ++index) {
        oracle.push_back(Row{{static_cast<std::int64_t>(index), std::string(80, 'a')}});
    }
    table.delta = DeltaRows(oracle);
    const auto original_bytes = take(validate_catalog(original));
    auto candidate = original;
    auto& edited = candidate.tables.at("samples").delta;
    const auto verify = [&] {
        require(edited.size() == oracle.size(), "delete map preserves the logical row count");
        for (std::size_t index = 0; index < oracle.size(); ++index) {
            require(std::ranges::equal(edited[index], oracle[index].values),
                    "delete map preserves the exact survivor sequence");
        }
    };
    const auto erase = [&](std::size_t index) {
        require(edited.can_erase_one() && edited.erase_one(index), "admit a deletion below the gap cap");
        oracle.erase(oracle.begin() + static_cast<std::ptrdiff_t>(index));
        verify();
    };
    erase(block);
    require(edited[0].data() == table.delta[0].data() &&
                edited[block].data() != table.delta[block + 1].data() &&
                edited[2 * block - 1].data() == table.delta[2 * block].data(),
            "deletion detaches its block and shares untouched blocks on both sides");
    const auto first = edited;
    erase(block);
    erase(0);
    erase(edited.size() - 1);
    require(first.size() == count - 1 && first[block][0] == Value{static_cast<std::int64_t>(block + 1)},
            "later deletions leave the earlier gap map and rows unchanged");
    edited.mutable_at(block - 1)[1] = std::string{"replacement"};
    oracle[block - 1].values[1] = std::string{"replacement"};
    verify();

    const auto before_append = edited;
    std::array<Row, 2> tail{Row{{static_cast<std::int64_t>(count), std::string{"tail"}}},
                            Row{{static_cast<std::int64_t>(count + 1), std::string{"next block"}}}};
    oracle.insert(oracle.end(), tail.begin(), tail.end());
    edited.append(tail);
    verify();
    require(before_append.size() + 2 == edited.size() && before_append[1].data() == edited[1].data() &&
                before_append[before_append.size() - 1].data() != edited[before_append.size() - 1].data(),
            "append detaches the physical partial tail and shares an untouched block");

    for (std::size_t removed = 4; removed < 64; ++removed) {
        erase(removed % 2 == 0 ? 1 : edited.size() - 2);
    }
    require(!edited.can_erase_one() && !edited.erase_one(0) && !edited.erase_one(edited.size()),
            "the gap cap and out-of-range rejection leave the candidate unchanged");
    verify();
    auto compact = original;
    compact.tables.at("samples").delta = DeltaRows(std::move(oracle));
    const auto extent = take(validate_catalog(candidate));
    require(extent == take(validate_catalog(compact)) && take(validate_catalog(original)) == original_bytes,
            "the survivor sequence matches the dense oracle without changing the prior catalog");

    DeltaRows single;
    single.push_back(Row{{std::string(80, 'b')}});
    const auto retained = single;
    require(single.erase_one(0) && single.empty() && !single.can_erase_one() && retained.size() == 1,
            "the last deletion releases the successor's row owner");
    single.push_back(Row{{std::int64_t{42}}});
    require(single.size() == 1 && single[0][0] == Value{std::int64_t{42}},
            "append after empty uses a fresh map");

    DeltaRows packed(DeltaRows::Format::bigints);
    constexpr std::array<std::int64_t, 6> values{10, 20, 30, 40, 50, 60};
    packed.append_bigints(values, 1);
    const auto packed_snapshot = packed;
    require(packed.erase_one(2) && packed.erase_one(2) && packed.size() == 4,
            "packed deletion supports consecutive physical rows at one logical gap boundary");
    constexpr std::array<std::int64_t, 2> packed_tail{50, 60};
    require(packed.bigint_block_at(0).data() == packed_snapshot.bigint_block_at(0).data() &&
                std::ranges::equal(packed.bigint_block_at(0), std::span{values}.first(2)) &&
                std::ranges::equal(packed.bigint_block_at(2), packed_tail),
            "each native run is truncated at a gap and shares untouched storage");
    packed.mutable_bigints_at(2).front() = 510;
    require(packed.bigint_cell_at(2, 0) == 510 && packed_snapshot.bigint_cell_at(4, 0) == 50,
            "packed point mutation detaches only the physically translated block");
}

/// Exercise allocation failure, selective construction and private clearing in a boxed DELETE.
void shared_delete_omits_retired_text() {
    using namespace glifistore;
    using glifistore::detail::DeltaRows;
    const std::string left(32 * 1024, 'l');
    const std::string retired(128 * 1024, 'r');
    const std::string right(32 * 1024, 't');
    const DeltaRows pinned(
        {Row{{std::int64_t{1}, left}}, Row{{std::int64_t{2}, retired}}, Row{{std::int64_t{3}, right}}});
    auto edited = pinned;
    bool rejected = false;
    try {
        const test::AllocationFailure cut{test::AllocationLimits{.maximum_bytes = 16 * 1024}};
        static_cast<void>(edited.erase_one(1));
    } catch (const std::bad_alloc&) {
        rejected = true;
    }
    require(rejected && edited.size() == 3 && edited[1].data() == pinned[1].data() &&
                edited[2].data() == pinned[2].data(),
            "failure to copy a survivor leaves the pinned predecessor and its candidate unchanged");

    const auto erased = [&] {
        const test::AllocationFailure cut{test::AllocationLimits{.maximum_bytes = 64 * 1024}};
        return edited.erase_one(1);
    }();
    require(erased && edited.size() == 2 && std::ranges::equal(edited[0], pinned[0]) &&
                std::ranges::equal(edited[1], pinned[2]) && edited[0].data() != pinned[0].data() &&
                std::get<std::string>(pinned[1][1]) == retired,
            "the detached block copies both survivors and leaves the retired TEXT with the old owner");

    const auto* const private_survivor = edited[0].data();
    const auto erased_private = [&] {
        const test::AllocationFailure cut{test::AllocationLimits{.maximum_bytes = 16 * 1024}};
        return edited.erase_one(1);
    }();
    require(erased_private && edited.size() == 1 && edited[0].data() == private_survivor &&
                std::ranges::equal(edited[0], pinned[0]) && pinned.size() == 3,
            "a second deletion in the private block preserves its survivor without copying it");
}

/// Check that scalar deletions share blocks until a later write needs private cells.
void shared_scalar_delta_deletions() {
    using namespace glifistore;
    using glifistore::detail::DeltaRows;
    constexpr auto block = DeltaRows::kRowsPerBlock;
    constexpr auto count = 2 * block - 1;
    constexpr auto deleted = block / 2;
    std::vector<Row> rows;
    for (std::size_t index = 0; index < count; ++index) {
        rows.push_back(Row{{static_cast<std::int64_t>(index), std::monostate{}}});
    }
    const DeltaRows original(std::move(rows));
    auto edited = original;
    require(edited.erase_one(deleted) && edited[deleted - 1].data() == original[deleted - 1].data() &&
                edited[deleted].data() == original[deleted + 1].data(),
            "an inline scalar gap shares its block on both sides of the removed row");
    const auto one_gap = edited;
    require(edited.erase_one(deleted) && edited[deleted - 1].data() == original[deleted - 1].data() &&
                edited[deleted].data() == original[deleted + 2].data() &&
                one_gap[deleted].data() == original[deleted + 1].data(),
            "the second gap preserves both earlier ownership and shared survivor addresses");

    edited.mutable_at(deleted)[1] = std::int64_t{42};
    require(edited[deleted].data() != original[deleted + 2].data() &&
                edited[deleted][0] == Value{static_cast<std::int64_t>(deleted + 2)} &&
                edited[deleted][1] == Value{std::int64_t{42}} &&
                std::holds_alternative<std::monostate>(original[deleted + 2][1]),
            "a later write detaches the block and edits only the mapped survivor");
    const auto before_append = edited;
    std::array<Row, 2> added{Row{{static_cast<std::int64_t>(count), std::monostate{}}},
                             Row{{static_cast<std::int64_t>(count + 1), std::monostate{}}}};
    edited.append(added);
    require(edited.size() == count && before_append.size() == count - 2 &&
                edited[deleted].data() == before_append[deleted].data() &&
                edited[count - 3].data() != before_append[before_append.size() - 1].data() &&
                edited[count - 3][0] == Value{static_cast<std::int64_t>(count - 1)} &&
                edited[count - 2][0] == Value{static_cast<std::int64_t>(count)} &&
                edited[count - 1][0] == Value{static_cast<std::int64_t>(count + 1)},
            "append crosses the physical tail and preserves the mapped scalar edits");
}

/// Bound the dead cells of a wide table to one block and release the final row owner.
void wide_delta_deletion_gap_bound() {
    using namespace glifistore;
    using glifistore::detail::DeltaRows;
    constexpr std::size_t width = 513;
    DeltaRows two;
    two.append_empty_row(width).front() = std::int64_t{1};
    two.append_empty_row(width).front() = std::int64_t{2};
    auto three = two;
    three.append_empty_row(width).front() = std::int64_t{3};
    require(three.erase_one(0) && three.size() == 2 && !three.can_erase_one() && !three.erase_one(0) &&
                three[0][0] == Value{std::int64_t{2}} && three[1][0] == Value{std::int64_t{3}},
            "a one-row block layout admits only one gap while multiple rows survive");
    require(two.erase_one(0) && two.size() == 1 && two.can_erase_one() && two.erase_one(0) && two.empty(),
            "removing the final row can release a directory at its gap cap");
}

/// Retry every allocation cut at a packed backing boundary without changing pinned input.
void packed_backing_allocation_cuts() {
    using glifistore::detail::DeltaRows;
    constexpr std::size_t kWidth = 30;
    constexpr std::size_t kPrefix = 512;
    constexpr std::size_t kAppend = 32;
    DeltaRows original{DeltaRows::Format::bigints};
    const std::vector<std::int64_t> prefix(kPrefix * kWidth, -7);
    const std::vector<std::int64_t> suffix(kAppend * kWidth, 73);
    original.append_bigints(prefix, kWidth);
    const auto* const first = original.bigints_at(0).data();
    const auto* const last = original.bigints_at(kPrefix - 1).data();
    bool completed = false;
    for (std::size_t cut = 0; cut != 32; ++cut) {
        auto candidate = original;
        bool rejected = false;
        try {
            const glifistore::test::AllocationFailure failure(cut);
            candidate.append_bigints(suffix, kWidth);
        } catch (const std::bad_alloc&) {
            rejected = true;
        }
        require(original.size() == kPrefix && original.bigints_at(0).data() == first &&
                    original.bigints_at(kPrefix - 1).data() == last && last[kWidth - 1] == -7,
                "the admitted predecessor stays immutable at each allocation cut");
        if (rejected) {
            require(candidate.size() == kPrefix && candidate.bigints_at(kPrefix - 1).data() == last,
                    "allocation failure leaves all staged append slots unpublished");
            candidate.append_bigints(suffix, kWidth);
        }
        require(candidate.size() == kPrefix + kAppend && candidate.bigints_at(kPrefix).front() == 73 &&
                    candidate.bigints_at(kPrefix + kAppend - 1).back() == 73 &&
                    candidate.bigints_at(kPrefix - 1).data() == last,
                "a successful or retried append fills only the new checked slots");
        if (!rejected) {
            completed = true;
            break;
        }
    }
    require(completed, "the cut sweep reaches the successful packed append");
}

/// Checks a wide-row edit detaches only its two-slot or one-slot block.
void wide_delta_row_blocks() {
    using namespace glifistore;
    using namespace glifistore::detail;
    for (const auto width : {std::size_t{129}, std::size_t{513}}) {
        DeltaRows rows;
        rows.reserve(3, width);
        for (std::size_t index = 0; index < 3; ++index) {
            const auto cells = rows.append_empty_row(width);
            require(cells.size() == width && std::holds_alternative<std::monostate>(cells.back()),
                    "decode receives a fully initialized row of the admitted width");
            cells.front() = static_cast<std::int64_t>(index);
        }
        auto candidate = rows;
        candidate.mutable_at(1).back() = std::int64_t{42};
        const bool shared_first = candidate[0].data() == rows[0].data();
        require(shared_first == (width == 513) && candidate[1].data() != rows[1].data() &&
                    candidate[2].data() == rows[2].data(),
                "a wide-row edit detaches only its two-slot or one-slot block");
        require(std::holds_alternative<std::monostate>(rows[1].back()) &&
                    std::get<std::int64_t>(candidate[1].front()) == 1 &&
                    std::get<std::int64_t>(candidate[1].back()) == 42 &&
                    std::get<std::int64_t>(candidate[2].front()) == 2,
                "wide-row slices retain values at the block edge");
    }
}
} // namespace

/// Runs canonical catalog codec, validation and typed-value witnesses.
int main() {
    try {
        checked_error_survives_allocation_failure();
        generic_dml_primary_key_validation();
        validation_allocation_failure();
        dense_bigint_mapping_lifetime();
        packed_backing_allocation_cuts();
        shared_table_columns();
        malformed_state();
        count_only_validation();
        catalog_cell_limit_across_tables();
        typed_row_access();
        execution_semantics();
        bounded_aggregation();
        parameter_binding();
        const_snapshot_execution();
        select_worker_admission();
        narrow_updates();
        shared_text_replacements_skip_old_payloads(false);
        shared_text_replacements_skip_old_payloads(true);
        working_extent_publication();
        packed_keyed_appends();
        bounded_catalog_key_probe();
        shared_delta_row_blocks();
        shared_delta_directory_groups();
        shared_delta_deletion_gaps();
        shared_delete_omits_retired_text();
        shared_scalar_delta_deletions();
        wide_delta_deletion_gap_bound();
        wide_delta_row_blocks();
        std::cout << "catalog admission, shared ownership and SQL constraints passed\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
