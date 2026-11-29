#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/database.hpp"
#include "glifistore/sql/parser.hpp"

#include <algorithm>
#include <array>
#include <bit>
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
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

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

void round_trip() {
    using namespace glifistore::detail;
    const auto original = sample();
    auto encoded = encode_catalog(original);
    require(encoded.has_value(), "encode mixed base/delta catalog");
    const auto decoded = decode_catalog(*encoded);
    require(decoded && decoded->generation == original.generation, "catalog generation round trip");
    const auto& table = decoded->tables.at("sample");
    require(table.base && table.base->row_count == 2 && table.delta.size() == 1,
            "physical base/delta layout preserved");
    const auto rows = materialize(table);
    const auto expected = materialize(original.tables.at("sample"));
    require(rows.size() == expected.size(), "no record duplicated or omitted by codec");
    for (std::size_t index = 0; index < rows.size(); ++index) {
        require(rows[index].values == expected[index].values, "typed record bytes round trip");
    }
    for (std::size_t bytes = 0; bytes < encoded->size(); ++bytes) {
        require(!decode_catalog(std::span<const std::byte>(*encoded).first(bytes)),
                "truncated payload accepted");
    }
    auto trailing = *encoded;
    trailing.push_back(std::byte{0});
    require(!decode_catalog(trailing), "trailing payload bytes accepted");
    auto invalid_boolean = *encoded;
    invalid_boolean.back() = std::byte{2};
    require(!decode_catalog(invalid_boolean), "noncanonical BOOLEAN accepted");
    auto excessive_tables = *encoded;
    excessive_tables[16] = std::byte{0xff};
    require(!decode_catalog(excessive_tables), "oversized table count accepted");
    auto bad_magic = *encoded;
    bad_magic[0] = std::byte{0};
    require(!decode_catalog(bad_magic), "unknown catalog format accepted");
}

void column_bounds_are_derived() {
    using namespace glifistore;
    using namespace glifistore::detail;
    CatalogState original;
    auto& table = original.tables["bounds"];
    table.columns = {{"n", SqlType::bigint}, {"absent", SqlType::bigint}, {"label", SqlType::text}};
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = 256;
    base->columns.resize(table.columns.size(), std::vector<Value>(base->row_count));
    base->columns[0].front() = std::numeric_limits<std::int64_t>::min();
    base->columns[0].back() = std::numeric_limits<std::int64_t>::max();
    base->columns[2].front() = std::string{"retained"};
    table.base = std::move(base);

    const auto payload = encode_catalog(original);
    require(payload.has_value(), "encode raw base without statistics");
    const auto decoded = decode_catalog(*payload);
    require(decoded.has_value(), "decode typed base and derive statistics");
    const auto& bounds = decoded->tables.at("bounds").base->bigint_bounds;
    require(bounds.size() == table.columns.size() && bounds[0].has_value && bounds[0].has_null &&
                bounds[0].minimum == std::numeric_limits<std::int64_t>::min() &&
                bounds[0].maximum == std::numeric_limits<std::int64_t>::max() && bounds[1].has_null &&
                !bounds[1].has_value && !bounds[2].has_value && !bounds[2].has_null,
            "decoder distinguishes BIGINT endpoints, all NULLs and ineligible columns");
    const auto reencoded = encode_catalog(*decoded);
    require(reencoded.has_value() && *reencoded == *payload,
            "derived statistics do not change canonical v2 bytes");
}

void golden_catalog_bytes_and_segment_bounds() {
    using namespace glifistore;
    using namespace glifistore::detail;

    const std::uint8_t fixture[] = {
        'G', 'S', 'C', 'A', 'T', '0', '0', '1',              // Catalog format.
        8,   7,   6,   5,   4,   3,   2,   1,                // Generation.
        1,   0,   0,   0,                                    // One table.
        1,   0,   0,   0,   't',                             // Table name.
        2,   5,   0,   0,   0,                               // HYBRID with five columns.
        1,   0,   0,   0,   'n', 0,   2,   0,    0,    0, 0, // Nullable BIGINT.
        1,   0,   0,   0,   'v', 2,   0,   0,    0,    0, 0, // Non-nullable TEXT.
        1,   0,   0,   0,   'b', 3,   0,   0,    0,    0, 0, // Non-nullable BOOLEAN.
        1,   0,   0,   0,   'i', 0,   0,   0,    0,    0, 0, // Non-nullable BIGINT.
        1,   0,   0,   0,   'r', 1,   0,   0,    0,    0, 0, // Non-nullable DOUBLE.
        1,   0,   0,   0,   0,   0,   0,   0,                // One base row.
        0,                                                   // NULL.
        3,   3,   0,   0,   0,   'A', 0,   0xff,             // Three text bytes, including NUL.
        4,   1,                                              // TRUE.
        1,   7,   0,   0,   0,   0,   0,   0,    0,          // BIGINT 7.
        2,   0,   0,   0,   0,   0,   0,   0xf4, 0x3f,       // DOUBLE 1.25.
        1,   0,   0,   0,   0,   0,   0,   0,                // One delta row.
        0,                                                   // NULL.
        3,   0,   0,   0,   0,                               // Empty text.
        4,   0,                                              // FALSE.
        1,   0,   0,   0,   0,   0,   0,   0,    0,          // BIGINT 0.
        2,   0,   0,   0,   0,   0,   0,   0,    0,          // DOUBLE 0.
    };
    const auto bytes = std::as_bytes(std::span(fixture));
    const auto decoded = decode_catalog(bytes);
    require(decoded && decoded->generation == 0x0102030405060708ULL && decoded->tables.size() == 1,
            "decode golden catalog header");
    const auto& table = decoded->tables.at("t");
    require(table.base && table.base->row_count == 1 && table.delta.size() == 1,
            "golden catalog base/delta layout");
    const auto rows = materialize(table);
    require(rows.size() == 2 &&
                rows[0].values == std::vector<Value>{std::monostate{}, std::string("A\0\xff", 3), true,
                                                     std::int64_t{7}, 1.25} &&
                rows[1].values ==
                    std::vector<Value>{std::monostate{}, std::string{}, false, std::int64_t{0}, 0.0},
            "golden catalog preserves counted text and exact scalar values");
    const auto extent = validate_catalog(*decoded);
    require(extent && *extent == bytes.size(), "count-only extent matches the golden payload");
    const auto encoded = encode_catalog(*decoded, *extent);
    require(encoded && std::ranges::equal(*encoded, bytes), "reserved encoding matches golden bytes");

    constexpr std::size_t delta_count_bytes = 8;
    constexpr std::size_t delta_cell_bytes = 1 + 5 + 2 + 9 + 9;
    const auto no_delta_count =
        decode_catalog(bytes.first(bytes.size() - delta_count_bytes - delta_cell_bytes));
    require(!no_delta_count && no_delta_count.error().code == ErrorCode::corruption &&
                no_delta_count.error().message == "truncated base column segment",
            "base admission requires space for the delta count");
    const auto short_delta = decode_catalog(bytes.first(bytes.size() - 1));
    require(!short_delta && short_delta.error().code == ErrorCode::corruption &&
                short_delta.error().message == "truncated delta records",
            "delta admission requires the full schema minimum width");
}

void malformed_state() {
    using namespace glifistore;
    auto state = sample();
    state.tables.at("sample").delta.mutable_at(0).values[0] = std::int64_t{1};
    require(!detail::encode_catalog(state), "duplicate PRIMARY KEY encoded");
    state = sample();
    state.tables.at("sample").delta.mutable_at(0).values[0] = std::monostate{};
    require(!detail::encode_catalog(state), "NULL PRIMARY KEY encoded");
    state = sample();
    state.tables.at("sample").delta.mutable_at(0).values[2] = std::numeric_limits<double>::infinity();
    require(!detail::encode_catalog(state), "infinite DOUBLE encoded");
    state = sample();
    state.tables.at("sample").delta.mutable_at(0).values[1] = std::string(101, 'a');
    require(!detail::encode_catalog(state), "VARCHAR constraint ignored by codec");
    state = sample();
    state.tables.at("sample").columns[1].name = state.tables.at("sample").columns[0].name;
    require(!detail::encode_catalog(state), "duplicate column name encoded");
    state = sample();
    auto ragged = std::make_shared<detail::ColumnSegment>(*state.tables.at("sample").base);
    ragged->columns[0].pop_back();
    state.tables.at("sample").base = std::move(ragged);
    require(!detail::encode_catalog(state), "ragged column segment encoded");
}

void count_only_validation() {
    using namespace glifistore;
    using namespace glifistore::detail;

    const auto require_rejection_parity = [](const CatalogState& state, std::string_view diagnostic) {
        const auto encoded = encode_catalog(state);
        const auto validated = validate_catalog(state);
        const auto reserved = encode_catalog(state, std::size_t{4096});
        require(!encoded && !validated && !reserved && encoded.error().message == diagnostic &&
                    validated.error().code == encoded.error().code &&
                    validated.error().message == encoded.error().message &&
                    validated.error().offset == encoded.error().offset &&
                    reserved.error().code == encoded.error().code &&
                    reserved.error().message == encoded.error().message &&
                    reserved.error().offset == encoded.error().offset,
                "count-only validation and reserved encoding preserve the first checked encoding error");
    };
    auto mixed = sample();
    const auto extent = validate_catalog(mixed);
    const auto ordinary = encode_catalog(mixed);
    require(extent && ordinary && *extent == ordinary->size(), "count matches mixed base/delta encoding");
    for (const auto hint : {*extent, std::size_t{1}, std::numeric_limits<std::size_t>::max()}) {
        const auto reserved = encode_catalog(mixed, hint);
        require(reserved && *reserved == *ordinary,
                "exact, undersized and oversized hints preserve canonical bytes");
    }
    mixed.tables.at("sample").delta.mutable_at(0).values[2] = std::numeric_limits<double>::infinity();
    require_rejection_parity(mixed, "non-finite persisted DOUBLE");
    mixed.tables.at("sample").delta.mutable_at(0).values[0] = std::int64_t{1};
    require_rejection_parity(mixed, "duplicate persisted PRIMARY KEY");

    CatalogState keys;
    Table table;
    table.columns = {{"v", SqlType::text, true, false, 0}};
    auto base = std::make_shared<ColumnSegment>();
    base->row_count = 1;
    base->columns = {{std::string(256, 'a')}};
    table.base = std::move(base);
    table.delta.push_back(Row{{std::string(256, 'b')}});
    keys.tables.emplace("keys", std::move(table));
    require(validate_catalog(keys).has_value() && encode_catalog(keys).has_value(),
            "key membership admits distinct borrowed TEXT values");
    keys.tables.at("keys").delta.mutable_at(0).values[0] = std::string(256, 'a');
    require_rejection_parity(keys, "duplicate persisted PRIMARY KEY");

    // Fixed format accounting for 64 tables with four-byte names and one one-byte column name.
    constexpr std::size_t header_bytes = 8 + 8 + 4;
    constexpr std::size_t table_bytes = (4 + 4) + (1 + 4) + (4 + 1 + 1 + 1 + 4) + 8 + (1 + 4) + 8;
    constexpr std::size_t table_count = 64;
    constexpr std::size_t last_text_bytes =
        kMaxSnapshotBytes - header_bytes - table_count * table_bytes - (table_count - 1) * kMaxTextBytes;
    static_assert(last_text_bytes > 0 && last_text_bytes < kMaxTextBytes);
    auto full = std::make_shared<ColumnSegment>();
    full->row_count = 1;
    full->columns = {{std::string(kMaxTextBytes, 'x')}};
    auto last = std::make_shared<ColumnSegment>();
    last->row_count = 1;
    last->columns = {{std::string(last_text_bytes, 'x')}};
    CatalogState bounded;
    for (std::size_t index = 0; index < table_count; ++index) {
        Table entry;
        entry.columns = {{"v", SqlType::text, false, true, 0}};
        entry.base = index + 1 == table_count ? last : full;
        bounded.tables.emplace("t" + std::to_string(100 + index), std::move(entry));
    }
    const auto full_extent = validate_catalog(bounded);
    require(full_extent && *full_extent == kMaxSnapshotBytes, "count-only accepts the exact 64 MiB cap");
    std::get<std::string>(last->columns[0][0]).push_back('x');
    const auto oversized = validate_catalog(bounded);
    require(!oversized && oversized.error().code == ErrorCode::limit &&
                oversized.error().message == "catalog snapshot exceeds 64 MiB limit",
            "count-only rejects one byte beyond the cap using shared input storage");
}

glifistore::Result<glifistore::QueryResult> execute(glifistore::detail::CatalogState& state,
                                                    std::string_view input,
                                                    std::span<const glifistore::Value> parameters = {}) {
    const auto statement = glifistore::sql::parse(input);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    return glifistore::detail::run_statement(state, *statement, parameters);
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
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

void const_snapshot_execution() {
    using namespace glifistore;
    auto mutable_state = sample();
    const auto before = detail::encode_catalog(mutable_state);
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
    const auto after_selection = detail::encode_catalog(mutable_state);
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
    occupying.request_stop();
    occupying.join();
    require(occupying_result && fallback && equal_result(*fallback) && workers.executor.get() == executor,
            "busy fallback must preserve the exact result and reuse the same pool");
}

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
    const auto before = detail::encode_catalog(state);
    require(before.has_value(), "encode before failing UPDATE");
    require(!execute(state, "UPDATE a SET name = 'changed', n = 1 / 0"),
            "failing prepared UPDATE was accepted");
    const auto after_failure = detail::encode_catalog(state);
    require(after_failure && *after_failure == *before, "failed prepared UPDATE published assignments");
}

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

void fixed_point_catalog_coordinates() {
    using namespace glifistore;
    detail::CatalogState state;
    take(execute(state, "CREATE TABLE preceding (description TEXT)"));
    take(execute(state, "INSERT INTO preceding VALUES ('changes the table offset')"));
    take(execute(state,
                 "CREATE TABLE point_values (id BIGINT PRIMARY KEY, value BIGINT NOT NULL) STORAGE ROW"));
    take(execute(state, "INSERT INTO point_values VALUES (-9, 17), (3, -42), (100, 43)"));

    const auto baseline = take(detail::encode_catalog(state));
    const auto indexed = take(detail::encode_indexed_catalog(state));
    require(baseline == indexed, "derived coordinates leave canonical bytes unchanged");
    auto reopened = take(detail::decode_catalog(indexed));
    const auto statement = take(sql::parse("UPDATE point_values SET value = ? WHERE id = ?"));
    const auto& update = std::get<sql::Update>(statement);
    const std::array<Value, 2> parameters{std::int64_t{867}, std::int64_t{3}};
    const auto planned =
        take(detail::prepare_fixed_point(state.tables.at("point_values"), update, parameters));
    const auto restored =
        take(detail::prepare_fixed_point(reopened.tables.at("point_values"), update, parameters));
    require(planned && restored && planned->offset == restored->offset && planned->row == 1 &&
                planned->column == 1 && planned->before == -42 && planned->after == 867,
            "encode and decode locate a signed key and the same value range");
    require(std::bit_cast<std::int64_t>(take(core::read_le<std::uint64_t>(indexed, planned->offset))) == -42,
            "retained offset reads the original BIGINT bits");
    auto patched = indexed;
    require(
        core::write_le<std::uint64_t>(patched, planned->offset, std::bit_cast<std::uint64_t>(planned->after))
            .has_value(),
        "patch the selected BIGINT bytes");
    require(take(detail::run_statement(reopened, statement, parameters)).affected_rows == 1 &&
                take(detail::encode_catalog(reopened)) == patched,
            "one fixed-width patch equals full SQL execution and encoding");

    const std::array<Value, 2> absent{std::int64_t{1}, std::int64_t{99}};
    require(!take(detail::prepare_fixed_point(state.tables.at("point_values"), update, absent)),
            "a missed key uses ordinary statement evaluation");
    const std::array<Value, 3> extra{parameters[0], parameters[1], std::int64_t{0}};
    const auto rejected = detail::prepare_fixed_point(state.tables.at("point_values"), update, extra);
    const auto ordinary_rejected = detail::run_statement(reopened, statement, extra);
    require(!rejected && !ordinary_rejected && rejected.error().code == ordinary_rejected.error().code &&
                rejected.error().message == ordinary_rejected.error().message,
            "localized evaluation retains existing unmatched-parameter diagnostics");

    take(execute(state, "INSERT INTO point_values VALUES (2, 10)"));
    const auto unsorted = take(detail::encode_indexed_catalog(state));
    require(!state.tables.at("point_values").fixed_point_layout &&
                !take(detail::decode_catalog(unsorted)).tables.at("point_values").fixed_point_layout,
            "ordinary encode and decode reject an unsorted layout only for point preparation");
}

void ordered_bigint_catalog_keys() {
    using namespace glifistore;
    using namespace glifistore::detail;

    constexpr std::size_t base_rows = 3;
    constexpr std::size_t key_bytes = 9;
    constexpr std::size_t row_bytes = key_bytes + 2;
    constexpr std::size_t delta_count_bytes = 8;
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    const std::array<std::int64_t, 6> increasing{minimum, -3, 0, 2, 5, maximum};
    const std::array<std::int64_t, 6> base_disorder{minimum, 0, -3, 2, 5, maximum};
    const std::array<std::int64_t, 6> delta_disorder{minimum, -3, 2, 0, 5, maximum};
    const std::array<std::int64_t, 6> late_disorder{minimum, -3, 0, 5, 2, maximum};

    const auto catalog = [](const auto& keys) {
        CatalogState state;
        Table table;
        table.columns = {{"id", SqlType::bigint, true, false, 0},
                         {"flag", SqlType::boolean, false, false, 0}};
        table.storage = StorageMode::hybrid;
        auto base = std::make_shared<ColumnSegment>();
        base->row_count = base_rows;
        base->columns.resize(table.columns.size());
        for (const auto key : std::span(keys).first(base_rows)) {
            base->columns[0].emplace_back(key);
            base->columns[1].emplace_back(false);
        }
        table.base = std::move(base);
        for (const auto key : std::span(keys).subspan(base_rows)) {
            table.delta.push_back(Row{{key, true}});
        }
        state.tables.emplace("keyed", std::move(table));
        return state;
    };

    for (const auto& keys : {increasing, base_disorder, delta_disorder, late_disorder}) {
        auto state = catalog(keys);
        const auto encoded = take(encode_indexed_catalog(state));
        require(take(validate_catalog(state)) == encoded.size(), "BIGINT count-only and encode share extent");
        const auto decoded = take(decode_catalog(encoded));
        const auto rows = materialize(decoded.tables.at("keyed"));
        require(rows.size() == keys.size() && take(encode_catalog(decoded)) == encoded,
                "all key orders retain canonical bytes");
        for (std::size_t index = 0; index < keys.size(); ++index) {
            require(std::get<std::int64_t>(rows[index].values[0]) == keys[index],
                    "catalog replay retains primary encounter order");
        }
    }

    const auto duplicate = [&](const auto& keys, std::size_t position, std::int64_t value) {
        auto state = catalog(keys);
        auto encoded = take(encode_catalog(state));
        auto& table = state.tables.at("keyed");
        const auto delta_begin = encoded.size() - (keys.size() - base_rows) * row_bytes;
        const auto key_begin = position < base_rows ? delta_begin - delta_count_bytes -
                                                          base_rows * row_bytes + position * key_bytes
                                                    : delta_begin + (position - base_rows) * row_bytes;
        require(core::write_le<std::uint64_t>(encoded, key_begin + 1, std::bit_cast<std::uint64_t>(value))
                    .has_value(),
                "write one corrupt primary field at its canonical offset");
        // A later malformed cell must not preempt the duplicate at its original key visit.
        encoded.back() = std::byte{2};
        table.delta.mutable_at(table.delta.size() - 1).values[1] = std::monostate{};
        if (position < base_rows) {
            auto changed = std::make_shared<ColumnSegment>(*table.base);
            changed->columns[0][position] = value;
            table.base = std::move(changed);
        } else {
            table.delta.mutable_at(position - base_rows).values[0] = value;
        }
        const auto rejected = [](const auto& result) {
            return !result && result.error().code == ErrorCode::corruption &&
                   result.error().message == "duplicate persisted PRIMARY KEY";
        };
        require(rejected(validate_catalog(state)) && rejected(encode_catalog(state)) &&
                    rejected(decode_catalog(encoded)),
                "a checked duplicate retains precedence over a later malformed cell");
        encoded[key_begin] = std::byte{0xff};
        const auto bad_tag = decode_catalog(encoded);
        require(!bad_tag && bad_tag.error().code == ErrorCode::corruption &&
                    bad_tag.error().message == "invalid persisted value tag",
                "key lookup must not preempt the current cell's wire admission");
    };
    duplicate(increasing, 2, -3);
    duplicate(increasing, 5, 5);
    duplicate(increasing, 3, minimum);
    duplicate(increasing, 5, 2);
    duplicate(base_disorder, 5, minimum);
    duplicate(delta_disorder, 5, 0);
    duplicate(late_disorder, 5, 5);
}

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
    const auto baseline = take(encode_catalog(original));
    auto candidate = original;
    const auto& before = table.delta;
    auto& edited = candidate.tables.at("samples").delta;
    require(&edited[0] == &before[0] && &edited[block] == &before[block] &&
                &edited[count - 1] == &before[count - 1],
            "candidate initially shares rows across all blocks");

    edited.mutable_at(block).values[1] = std::string{"changed"};
    require(&edited[0] == &before[0] && &edited[block] != &before[block] &&
                &edited[count - 1] == &before[count - 1],
            "indexed write detaches the affected block and keeps the other blocks shared");
    require(std::get<std::string>(edited[block + 1].values[1]).data() !=
                std::get<std::string>(before[block + 1].values[1]).data(),
            "the detached block owns its TEXT values");

    std::array<Row, 2> tail{Row{{static_cast<std::int64_t>(count), std::string{"tail"}}},
                            Row{{static_cast<std::int64_t>(count + 1), std::string{"next block"}}}};
    edited.append(tail);
    require(edited.size() == count + 2 && before.size() == count &&
                &edited[count - 1] != &before[count - 1] && &edited[0] == &before[0] &&
                std::get<std::int64_t>(edited[count].values[0]) == static_cast<std::int64_t>(count) &&
                std::get<std::int64_t>(edited[count + 1].values[0]) == static_cast<std::int64_t>(count + 1),
            "append copies the shared partial tail and crosses a block boundary in order");
    const auto encoded = take(encode_catalog(candidate));
    const auto reopened = take(decode_catalog(encoded));
    require(take(encode_catalog(reopened)) == encoded && take(encode_catalog(original)) == baseline,
            "detaching and extending preserve canonical encoding and the original catalog");
    edited.clear();
    require(edited.empty() && before.size() == count &&
                std::get<std::string>(before[block].values[1]) == body,
            "clearing the private candidate leaves all original rows alive");

    DeltaRows formerly_shared;
    formerly_shared.push_back(Row{{std::int64_t{1}}});
    const auto prior_address = reinterpret_cast<std::uintptr_t>(&formerly_shared[0]);
    {
        const auto other = formerly_shared;
        require(&other[0] == &formerly_shared[0], "the temporary owner shares its block");
    }
    formerly_shared.mutable_at(0).values[0] = std::int64_t{2};
    require(reinterpret_cast<std::uintptr_t>(&formerly_shared[0]) != prior_address &&
                std::get<std::int64_t>(formerly_shared[0].values[0]) == 2,
            "dropping the last alias does not thaw previously shared rows");
}
} // namespace

int main() {
    try {
        round_trip();
        column_bounds_are_derived();
        golden_catalog_bytes_and_segment_bounds();
        malformed_state();
        count_only_validation();
        typed_row_access();
        execution_semantics();
        bounded_aggregation();
        parameter_binding();
        const_snapshot_execution();
        select_worker_admission();
        narrow_updates();
        working_extent_publication();
        fixed_point_catalog_coordinates();
        ordered_bigint_catalog_keys();
        shared_delta_row_blocks();
        std::cout << "catalog codec layout, truncation and constraint tests passed\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
