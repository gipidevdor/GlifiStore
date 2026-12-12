// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#ifndef GLIFISTORE_SQLITE_REFERENCE
#define GLIFISTORE_SQLITE_REFERENCE 0
#endif
#if GLIFISTORE_SQLITE_REFERENCE
#include <sqlite3.h>
#endif

namespace {
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Value;

constexpr std::size_t kMaxScriptBytes = 16 * 1024 * 1024;
constexpr std::size_t kMaxSqlBytes = 1024 * 1024;
constexpr std::size_t kMaxRecords = 100000;
constexpr std::size_t kMaxCells = 1000000;
constexpr std::size_t kMaxScriptLines = kMaxCells + 4 * kMaxRecords;
constexpr std::size_t kMaxColumns = 256;
constexpr std::size_t kMaxResultBytes = 64 * 1024 * 1024;
constexpr std::size_t kMaxDiagnosticBytes = 512;

/// Attaches the source line to a checked script failure when one is available.
[[nodiscard]] Error failure(std::string message, std::size_t line = 0) {
    if (message.size() > kMaxDiagnosticBytes) {
        message.resize(kMaxDiagnosticBytes);
    }
    return {ErrorCode::invalid_argument, std::move(message), line};
}

/// Borrows the input between its leading and trailing whitespace runs.
[[nodiscard]] std::string_view trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text;
}

/// Compares an input word against a lowercase ASCII control spelling.
[[nodiscard]] bool matches_word(std::string_view input, std::string_view keyword) noexcept {
    return std::ranges::equal(input, keyword, [](char entered, char expected) {
        return (entered >= 'A' && entered <= 'Z' ? static_cast<char>(entered - 'A' + 'a') : entered) ==
               expected;
    });
}

enum class Engine : unsigned { glifistore = 1U, reference = 2U };

[[nodiscard]] constexpr unsigned engine_bit(Engine engine) noexcept {
    return static_cast<unsigned>(engine);
}

constexpr std::array kEngines{Engine::glifistore, Engine::reference};
constexpr unsigned kBothEngines = engine_bit(Engine::glifistore) | engine_bit(Engine::reference);
constexpr unsigned kAvailableEngines =
    GLIFISTORE_SQLITE_REFERENCE ? kBothEngines : engine_bit(Engine::glifistore);

[[nodiscard]] constexpr std::string_view engine_name(Engine engine) noexcept {
    return engine == Engine::glifistore ? "glifistore" : "reference";
}

/// Admits the upstream name at the input boundary for corpus and command compatibility.
[[nodiscard]] unsigned engine_condition(std::string_view text) noexcept {
    if (matches_word(text, "glifistore")) {
        return engine_bit(Engine::glifistore);
    }
    if (matches_word(text, "reference") || matches_word(text, "sqlite")) {
        return engine_bit(Engine::reference);
    }
    return 0;
}

struct ControlWords {
    std::array<std::string_view, 5> tokens{};
    std::size_t count = 0;

    [[nodiscard]] std::string_view operator[](std::size_t index) const noexcept {
        return tokens[index];
    }
};

/// Borrows the first five words and records whether the line has more.
[[nodiscard]] ControlWords words(std::string_view text) noexcept {
    ControlWords result;
    while (!(text = trim(text)).empty()) {
        if (result.count == result.tokens.size()) {
            ++result.count;
            break;
        }
        const auto end = text.find_first_of(" \t\r");
        result.tokens[result.count++] = text.substr(0, end);
        if (end == std::string_view::npos) {
            break;
        }
        text.remove_prefix(end);
    }
    return result;
}

enum class Sort { none, rows, values };

struct Record {
    std::size_t line = 0;
    bool query = false;
    bool success = true;
    std::string sql;
    std::string types;
    Sort sort = Sort::none;
    std::vector<std::string> expected;
    unsigned eligible_engines = kBothEngines;
};

using Script = std::vector<Record>;
using Labels = std::map<std::string_view, std::size_t>;

struct Line {
    std::string_view text;
    std::size_t number;
};

/// Advances through source views tied to one immutable script.
class ScriptLines {
  public:
    explicit ScriptLines(std::string_view input) noexcept : remaining_(input) {}

    [[nodiscard]] std::optional<Line> next() noexcept {
        if (remaining_.empty()) {
            return std::nullopt;
        }
        const auto end = remaining_.find('\n');
        auto text = remaining_.substr(0, end);
        remaining_.remove_prefix(end == std::string_view::npos ? remaining_.size() : end + 1);
        if (text.ends_with('\r')) {
            text.remove_suffix(1);
        }
        return Line{text, ++number_};
    }

    /// Skips comments and consumes the blank line that terminates the current record.
    [[nodiscard]] std::optional<Line> next_in_record() noexcept {
        while (const auto line = next()) {
            const auto body = trim(line->text);
            if (body.empty()) {
                break;
            }
            if (body.front() != '#') {
                return line;
            }
        }
        return std::nullopt;
    }

  private:
    std::string_view remaining_;
    std::size_t number_ = 0;
};

/// Checks script-wide bounds before any directive can report a grammar error.
[[nodiscard]] Result<std::size_t> admit_script(std::string_view input) {
    if (input.size() > kMaxScriptBytes) {
        return std::unexpected(failure("script exceeds 16 MiB"));
    }
    if (input.find('\0') != std::string_view::npos) {
        return std::unexpected(failure("NUL byte in script"));
    }

    ScriptLines lines(input);
    std::size_t records = 0;
    bool in_record = false;
    while (const auto line = lines.next()) {
        if (line->number > kMaxScriptLines) {
            return std::unexpected(failure("script line limit exceeded", line->number));
        }
        if (line->text.size() > kMaxSqlBytes) {
            return std::unexpected(failure("line exceeds 1 MiB", line->number));
        }
        const auto body = trim(line->text);
        if (body.empty()) {
            if (std::exchange(in_record, false) && ++records > kMaxRecords) {
                return std::unexpected(failure("record limit exceeded", line->number));
            }
        } else if (body.front() != '#') {
            in_record = true;
        }
    }
    records += in_record ? 1U : 0U;
    if (records == 0 || records > kMaxRecords) {
        return std::unexpected(failure("script must contain 1 through 100000 records"));
    }
    return records;
}

/// Builds one owned record from its admitted lines and verifies its query label.
[[nodiscard]] Result<void> parse_record(ScriptLines& lines, Line first, Script& script, Labels& labels) {
    Record record;
    record.line = first.number;
    auto tokens = words(first.text);
    auto line_number = first.number;
    std::size_t condition_count = 0;
    while (tokens[0] == "skipif" || tokens[0] == "onlyif") {
        if (tokens.count != 2 || tokens[1].size() > 64) {
            return std::unexpected(failure("invalid engine condition", line_number));
        }
        if (condition_count == 64) {
            return std::unexpected(failure("record condition limit exceeded", line_number));
        }
        ++condition_count;
        const auto engine = engine_condition(tokens[1]);
        record.eligible_engines &= tokens[0] == "onlyif" ? engine : ~engine;

        const auto next = lines.next_in_record();
        if (!next) {
            return std::unexpected(failure("engine condition has no record", record.line));
        }
        tokens = words(next->text);
        line_number = next->number;
    }
    std::string_view label;
    if (tokens[0] == "statement") {
        if (tokens.count != 2 || (tokens[1] != "ok" && tokens[1] != "error")) {
            return std::unexpected(failure("expected statement ok or statement error", record.line));
        }
        record.success = tokens[1] == "ok";
    } else if (tokens[0] == "query") {
        record.query = true;
        if (tokens.count < 2 || tokens.count > 4 || tokens[1].empty() || tokens[1].size() > kMaxColumns ||
            tokens[1].find_first_not_of("IRT") != std::string_view::npos) {
            return std::unexpected(failure("query requires 1 through 256 I/R/T columns", record.line));
        }
        record.types = tokens[1];
        if (tokens.count >= 3) {
            if (tokens[2] == "rowsort") {
                record.sort = Sort::rows;
            } else if (tokens[2] == "valuesort") {
                record.sort = Sort::values;
            } else if (tokens[2] != "nosort") {
                return std::unexpected(failure("unsupported query sort mode", record.line));
            }
        }
        if (tokens.count == 4) {
            if (tokens[3].size() > 128) {
                return std::unexpected(failure("query label exceeds 128 bytes", record.line));
            }
            label = tokens[3];
        }
    } else {
        constexpr std::string_view prefix = "unsupported SLT directive: ";
        const auto directive = tokens[0].substr(0, kMaxDiagnosticBytes - prefix.size());
        return std::unexpected(failure(std::string(prefix) + std::string(directive), record.line));
    }
    bool results = false;
    while (const auto line = lines.next_in_record()) {
        const auto text = line->text;
        if (record.query && !results && trim(text) == "----") {
            results = true;
            continue;
        }
        if (results) {
            if (record.expected.size() == kMaxCells) {
                return std::unexpected(failure("expected result cell limit exceeded", record.line));
            }
            record.expected.emplace_back(text);
            continue;
        }
        const auto separator_bytes = record.sql.empty() ? std::size_t{0} : std::size_t{1};
        const auto remaining = kMaxSqlBytes - record.sql.size();
        if (separator_bytes > remaining || text.size() > remaining - separator_bytes) {
            return std::unexpected(failure("SQL exceeds 1 MiB", record.line));
        }
        if (separator_bytes != 0) {
            record.sql += '\n';
        }
        record.sql += text;
    }
    if (trim(record.sql).empty()) {
        return std::unexpected(failure("record has no SQL", record.line));
    }
    if (record.query) {
        if (!results) {
            return std::unexpected(failure("query requires an explicit ---- results separator", record.line));
        }
        if (record.expected.size() % record.types.size() != 0) {
            return std::unexpected(failure("expected cells do not form complete rows", record.line));
        }
        if (record.expected.size() == 1) {
            const auto hash = words(record.expected.front());
            if (hash.count == 5 && hash[1] == "values" && hash[2] == "hashing" && hash[3] == "to") {
                return std::unexpected(failure("hashed results are outside this SLT subset", record.line));
            }
        }
        if (!label.empty()) {
            const auto [found, inserted] = labels.emplace(label, script.size());
            if (!inserted && script[found->second].expected != record.expected) {
                return std::unexpected(failure("query label has inconsistent expected values", record.line));
            }
        }
    }
    script.push_back(std::move(record));
    return {};
}

/// Admits the whole script, then builds its owned records without retaining a line table.
[[nodiscard]] Result<Script> parse(std::string_view input) {
    auto count = admit_script(input);
    if (!count) {
        return std::unexpected(std::move(count.error()));
    }
    Script script;
    script.reserve(*count);
    Labels labels;
    ScriptLines lines(input);
    while (const auto line = lines.next()) {
        const auto body = trim(line->text);
        if (body.empty() || body.front() == '#') {
            continue;
        }
        auto parsed = parse_record(lines, *line, script, labels);
        if (!parsed) {
            return std::unexpected(std::move(parsed.error()));
        }
    }
    return script;
}

/// Formats one typed result using the comparison corpus's canonical form.
[[nodiscard]] Result<std::string> canonical(const Value& value, char type) {
    if (std::holds_alternative<std::monostate>(value)) {
        return std::string("NULL");
    }
    if (type == 'I') {
        if (const auto* integer = std::get_if<std::int64_t>(&value)) {
            return std::to_string(*integer);
        }
        if (const auto* boolean = std::get_if<bool>(&value)) {
            return std::string(*boolean ? "1" : "0");
        }
        return std::unexpected(failure("I result requires integer or Boolean"));
    }
    if (type == 'R') {
        double real = 0;
        if (const auto* floating = std::get_if<double>(&value)) {
            real = *floating;
        } else if (const auto* integer = std::get_if<std::int64_t>(&value)) {
            real = static_cast<double>(*integer);
        } else {
            return std::unexpected(failure("R result requires a numeric value"));
        }
        if (!std::isfinite(real)) {
            return std::unexpected(failure("non-finite real result"));
        }
        std::array<char, 512> buffer{};
        const auto converted =
            std::to_chars(buffer.data(), buffer.data() + buffer.size(), real, std::chars_format::fixed, 3);
        if (converted.ec != std::errc{}) {
            return std::unexpected(failure("real result formatting failed"));
        }
        return std::string(buffer.data(), converted.ptr);
    }
    if (type == 'T') {
        const auto* text = std::get_if<std::string>(&value);
        if (!text) {
            return std::unexpected(failure("T result requires text"));
        }
        if (text->size() > kMaxSqlBytes) {
            return std::unexpected(failure("text result exceeds 1 MiB"));
        }
        if (text->empty()) {
            return std::string("(empty)");
        }
        std::string result(*text);
        for (auto& character : result) {
            const auto byte = static_cast<unsigned char>(character);
            if (byte < 32 || byte > 126) {
                character = '@';
            }
        }
        return result;
    }
    return std::unexpected(failure("unknown result type"));
}

/// Checks column count, renders cells and applies the record's sort mode.
[[nodiscard]] Result<std::vector<std::string>> render(const QueryResult& result, const Record& record) {
    if (result.columns.size() != record.types.size()) {
        return std::unexpected(failure("query column count differs from type string", record.line));
    }
    const auto columns = record.types.size();
    if (result.rows.size() > kMaxCells / columns) {
        return std::unexpected(failure("query result exceeds cell limit", record.line));
    }
    std::vector<std::vector<std::string>> rows;
    rows.reserve(result.rows.size());
    std::size_t rendered_bytes = 0;
    for (const auto& row : result.rows) {
        if (row.values.size() != columns) {
            return std::unexpected(failure("query returned a malformed row", record.line));
        }
        std::vector<std::string> values;
        values.reserve(columns);
        for (std::size_t index = 0; index < columns; ++index) {
            auto value = canonical(row.values[index], record.types[index]);
            if (!value) {
                return std::unexpected(std::move(value.error()));
            }
            if (value->size() > kMaxResultBytes - rendered_bytes) {
                return std::unexpected(failure("canonical result exceeds 64 MiB", record.line));
            }
            rendered_bytes += value->size();
            values.push_back(std::move(*value));
        }
        rows.push_back(std::move(values));
    }
    if (record.sort == Sort::rows) {
        std::ranges::sort(rows);
    }
    std::vector<std::string> values;
    values.reserve(result.rows.size() * columns);
    for (auto& row : rows) {
        for (auto& value : row) {
            values.push_back(std::move(value));
        }
    }
    if (record.sort == Sort::values) {
        std::ranges::sort(values);
    }
    return values;
}

class Adapter {
  public:
    virtual ~Adapter() = default;
    [[nodiscard]] virtual Result<void> statement(std::string_view sql) = 0;
    [[nodiscard]] virtual Result<QueryResult> query(std::string_view sql) = 0;
};

class GlifiStoreAdapter final : public Adapter {
  public:
    /// Takes ownership of the database used for this script run.
    explicit GlifiStoreAdapter(glifistore::Database database) : database_(std::move(database)) {}

    /// Executes a statement and checks its command outcome.
    [[nodiscard]] Result<void> statement(std::string_view sql) override {
        auto result = database_.execute(sql);
        if (!result) {
            return std::unexpected(std::move(result.error()));
        }
        if (!result->columns.empty()) {
            return std::unexpected(Error{ErrorCode::closed, "statement record returned query columns"});
        }
        return {};
    }

    /// Returns the native engine's owning result for script comparison.
    [[nodiscard]] Result<QueryResult> query(std::string_view sql) override {
        return database_.query(sql);
    }

  private:
    glifistore::Database database_;
};

#if GLIFISTORE_SQLITE_REFERENCE
struct CloseDatabase {
    /// Closes the independently owned reference database handle.
    void operator()(sqlite3* database) const {
        static_cast<void>(sqlite3_close(database));
    }
};

struct FinalizeStatement {
    /// Finalizes the independently owned reference statement.
    void operator()(sqlite3_stmt* statement) const {
        static_cast<void>(sqlite3_finalize(statement));
    }
};

using ReferenceDatabase = std::unique_ptr<sqlite3, CloseDatabase>;
using ReferenceStatement = std::unique_ptr<sqlite3_stmt, FinalizeStatement>;

/// Initializes the external reference library in the required threading configuration.
[[nodiscard]] Result<void> initialize_reference() {
    static const auto initialized = []() -> Result<void> {
        if (sqlite3_config(SQLITE_CONFIG_MEMSTATUS, 1) != SQLITE_OK) {
            return std::unexpected(
                Error{ErrorCode::closed,
                      "SQL reference memory accounting must be configured before initialization"});
        }
        if (sqlite3_initialize() != SQLITE_OK) {
            return std::unexpected(Error{ErrorCode::closed, "SQL reference initialization failed"});
        }
        return {};
    }();
    return initialized;
}

class ReferenceHeapBudget {
  public:
    ReferenceHeapBudget(const ReferenceHeapBudget&) = delete;
    ReferenceHeapBudget& operator=(const ReferenceHeapBudget&) = delete;

    /// Transfers responsibility for restoring the previous reference heap limits.
    ReferenceHeapBudget(ReferenceHeapBudget&& other) noexcept
        : previous_hard_(other.previous_hard_), previous_soft_(other.previous_soft_),
          active_(std::exchange(other.active_, false)) {}

    ReferenceHeapBudget& operator=(ReferenceHeapBudget&&) = delete;

    /// Restores the previous heap limits when the reference session ends.
    ~ReferenceHeapBudget() {
        if (active_) {
            static_cast<void>(sqlite3_hard_heap_limit64(previous_hard_));
            static_cast<void>(sqlite3_soft_heap_limit64(previous_soft_));
        }
    }

    /// Captures the current limits and installs the script's hard and soft heap bounds.
    [[nodiscard]] static Result<ReferenceHeapBudget> create() {
        ReferenceHeapBudget budget;
        budget.previous_hard_ = sqlite3_hard_heap_limit64(-1);
        budget.previous_soft_ = sqlite3_soft_heap_limit64(-1);
        if (budget.previous_hard_ < 0 || budget.previous_soft_ < 0) {
            return std::unexpected(Error{ErrorCode::closed, "cannot read SQL reference heap limits"});
        }
        const auto requested = static_cast<sqlite3_int64>(kMaxResultBytes);
        const auto limit = budget.previous_hard_ > 0 ? std::min(requested, budget.previous_hard_) : requested;
        budget.active_ = true;
        if (sqlite3_hard_heap_limit64(limit) < 0 || sqlite3_hard_heap_limit64(-1) != limit) {
            return std::unexpected(Error{ErrorCode::closed, "cannot install SQL reference heap budget"});
        }
        return budget;
    }

  private:
    ReferenceHeapBudget() = default;
    sqlite3_int64 previous_hard_ = 0;
    sqlite3_int64 previous_soft_ = 0;
    bool active_ = false;
};

/// Admits only the reference operations and database names supported by this runner.
int reference_authorizer(void*, int action, const char*, const char*, const char* database_name,
                         const char*) {
    if (database_name && std::string_view(database_name) == "temp") {
        return SQLITE_DENY;
    }
    switch (action) {
    case SQLITE_PRAGMA:
    case SQLITE_ATTACH:
    case SQLITE_DETACH:
    case SQLITE_CREATE_TEMP_INDEX:
    case SQLITE_CREATE_TEMP_TABLE:
    case SQLITE_CREATE_TEMP_TRIGGER:
    case SQLITE_CREATE_TEMP_VIEW:
    case SQLITE_DROP_TEMP_INDEX:
    case SQLITE_DROP_TEMP_TABLE:
    case SQLITE_DROP_TEMP_TRIGGER:
    case SQLITE_DROP_TEMP_VIEW:
        return SQLITE_DENY;
    default:
        return SQLITE_OK;
    }
}

class ReferenceAdapter final : public Adapter {
  public:
    /// Owns the reference database and installs its per-query execution controls.
    ReferenceAdapter(ReferenceHeapBudget budget, ReferenceDatabase database)
        : heap_budget_(std::move(budget)), database_(std::move(database)) {
        sqlite3_progress_handler(database_.get(), 1000, progress, &progress_calls_);
        static_cast<void>(
            sqlite3_limit(database_.get(), SQLITE_LIMIT_LENGTH, static_cast<int>(kMaxSqlBytes)));
        static_cast<void>(
            sqlite3_limit(database_.get(), SQLITE_LIMIT_SQL_LENGTH, static_cast<int>(kMaxSqlBytes)));
        static_cast<void>(sqlite3_limit(database_.get(), SQLITE_LIMIT_COLUMN, static_cast<int>(kMaxColumns)));
        static_cast<void>(sqlite3_limit(database_.get(), SQLITE_LIMIT_ATTACHED, 0));
    }

    /// Detaches the execution control callback before releasing the reference owner.
    ~ReferenceAdapter() override {
        sqlite3_progress_handler(database_.get(), 0, nullptr, nullptr);
    }

    /// Prepares and steps one reference statement under the execution cap.
    [[nodiscard]] Result<void> statement(std::string_view sql) override {
        auto prepared = prepare(sql);
        if (!prepared) {
            return std::unexpected(std::move(prepared.error()));
        }
        if (sqlite3_column_count(prepared->get()) != 0) {
            return std::unexpected(Error{ErrorCode::closed, "statement record returned query columns"});
        }
        const auto result = sqlite3_step(prepared->get());
        if (result != SQLITE_DONE) {
            return std::unexpected(reference_error("SQL reference statement"));
        }
        return {};
    }

    /// Materializes reference rows with checked type, cardinality and byte limits.
    [[nodiscard]] Result<QueryResult> query(std::string_view sql) override {
        auto prepared = prepare(sql);
        if (!prepared) {
            return std::unexpected(std::move(prepared.error()));
        }
        if (sqlite3_stmt_readonly(prepared->get()) == 0) {
            return std::unexpected(failure("query record requires read-only SQL"));
        }
        const auto column_count = sqlite3_column_count(prepared->get());
        if (column_count <= 0 || column_count > static_cast<int>(kMaxColumns)) {
            return std::unexpected(failure("query record requires result columns"));
        }
        const auto columns = static_cast<std::size_t>(column_count);
        QueryResult output;
        std::size_t result_bytes = 0;
        for (int index = 0; index < column_count; ++index) {
            const auto* name = sqlite3_column_name(prepared->get(), index);
            std::string column_name(name ? name : "");
            if (column_name.size() > kMaxResultBytes - result_bytes) {
                return std::unexpected(failure("SQL reference result metadata exceeds 64 MiB"));
            }
            result_bytes += column_name.size();
            output.columns.push_back(std::move(column_name));
        }
        for (;;) {
            const auto result = sqlite3_step(prepared->get());
            if (result == SQLITE_DONE) {
                return output;
            }
            if (result != SQLITE_ROW) {
                return std::unexpected(reference_error("SQL reference query"));
            }
            if (output.rows.size() == kMaxCells / columns) {
                return std::unexpected(failure("SQL reference result cell limit exceeded"));
            }
            glifistore::Row row;
            for (int index = 0; index < column_count; ++index) {
                const auto type = sqlite3_column_type(prepared->get(), index);
                if (type == SQLITE_NULL) {
                    row.values.emplace_back(std::monostate{});
                } else if (type == SQLITE_INTEGER) {
                    row.values.emplace_back(
                        static_cast<std::int64_t>(sqlite3_column_int64(prepared->get(), index)));
                } else if (type == SQLITE_FLOAT) {
                    const auto value = sqlite3_column_double(prepared->get(), index);
                    if (!std::isfinite(value)) {
                        return std::unexpected(failure("SQL reference returned non-finite real"));
                    }
                    row.values.emplace_back(value);
                } else if (type == SQLITE_TEXT) {
                    const auto* text = sqlite3_column_text(prepared->get(), index);
                    const auto bytes = sqlite3_column_bytes(prepared->get(), index);
                    if (bytes < 0 || static_cast<std::size_t>(bytes) > kMaxSqlBytes ||
                        (!text && (bytes != 0 || sqlite3_errcode(database_.get()) == SQLITE_NOMEM))) {
                        return std::unexpected(
                            failure("SQL reference text conversion failed or exceeded limit"));
                    }
                    if (static_cast<std::size_t>(bytes) > kMaxResultBytes - result_bytes) {
                        return std::unexpected(failure("SQL reference result text exceeds 64 MiB"));
                    }
                    result_bytes += static_cast<std::size_t>(bytes);
                    std::string value;
                    value.reserve(static_cast<std::size_t>(bytes));
                    for (int offset = 0; offset < bytes; ++offset) {
                        value.push_back(static_cast<char>(text[offset]));
                    }
                    row.values.emplace_back(std::move(value));
                } else {
                    return std::unexpected(failure("SQL reference BLOB results are outside the SLT subset"));
                }
            }
            output.rows.push_back(std::move(row));
        }
    }

  private:
    /// Stops reference execution when its remaining progress allowance reaches zero.
    static int progress(void* context) {
        auto& calls = *static_cast<std::size_t*>(context);
        ++calls;
        return calls > 100000 ? 1 : 0;
    }

    /// Maps the reference's failure category to the runner's checked diagnostic.
    [[nodiscard]] Error reference_error(std::string_view operation) const {
        auto error = failure(std::string(operation) + ": " + sqlite3_errmsg(database_.get()));
        switch (sqlite3_errcode(database_.get())) {
        case SQLITE_NOMEM:
        case SQLITE_FULL:
        case SQLITE_TOOBIG:
        case SQLITE_INTERRUPT:
            error.code = ErrorCode::limit;
            break;
        case SQLITE_BUSY:
        case SQLITE_LOCKED:
            error.code = ErrorCode::busy;
            break;
        case SQLITE_IOERR:
        case SQLITE_CANTOPEN:
            error.code = ErrorCode::io;
            break;
        case SQLITE_CONSTRAINT:
            error.code = ErrorCode::constraint;
            break;
        case SQLITE_AUTH:
            error.code = ErrorCode::closed;
            break;
        default:
            error.code = ErrorCode::execution;
            break;
        }
        return error;
    }

    /// Prepares one reference statement after checking SQL size and trailing text.
    [[nodiscard]] Result<ReferenceStatement> prepare(std::string_view sql) {
        if (sql.empty() || sql.size() > kMaxSqlBytes) {
            return std::unexpected(failure("SQL reference statement size limit"));
        }
        progress_calls_ = 0;
        sqlite3_stmt* raw = nullptr;
        const char* tail = nullptr;
        const auto result =
            sqlite3_prepare_v2(database_.get(), sql.data(), static_cast<int>(sql.size()), &raw, &tail);
        ReferenceStatement statement(raw);
        if (result != SQLITE_OK) {
            return std::unexpected(reference_error("SQL reference prepare"));
        }
        if (!statement) {
            return std::unexpected(Error{ErrorCode::closed, "record contains no SQL statement"});
        }
        const auto* end = sql.data() + sql.size();
        while (tail && tail < end) {
            sqlite3_stmt* extra = nullptr;
            const char* next = nullptr;
            const auto remaining = static_cast<int>(end - tail);
            const auto extra_result = sqlite3_prepare_v2(database_.get(), tail, remaining, &extra, &next);
            const ReferenceStatement extra_owner(extra);
            if (extra_result != SQLITE_OK || extra_owner) {
                return std::unexpected(failure("one SQL statement is required per record"));
            }
            if (!next || next <= tail) {
                break;
            }
            tail = next;
        }
        return statement;
    }

    // Reverse destruction closes the last owned connection before restoring limits.
    ReferenceHeapBudget heap_budget_;
    ReferenceDatabase database_;
    std::size_t progress_calls_ = 0;
};
#endif

/// Opens the selected in-memory engine with the runner's resource limits.
[[nodiscard]] Result<std::unique_ptr<Adapter>> connect(Engine engine) {
    if (engine == Engine::glifistore) {
        auto database = glifistore::Database::open(":memory:");
        if (!database) {
            return std::unexpected(std::move(database.error()));
        }
        return std::unique_ptr<Adapter>(std::make_unique<GlifiStoreAdapter>(std::move(*database)));
    }
#if GLIFISTORE_SQLITE_REFERENCE
    if (engine == Engine::reference) {
        const auto initialized = initialize_reference();
        if (!initialized) {
            return std::unexpected(initialized.error());
        }
        auto budget = ReferenceHeapBudget::create();
        if (!budget) {
            return std::unexpected(budget.error());
        }
        sqlite3* raw = nullptr;
        const auto status = sqlite3_open_v2(
            ":memory:", &raw, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr);
        ReferenceDatabase database(raw);
        if (status != SQLITE_OK || !database) {
            return std::unexpected(failure("cannot open SQL reference database"));
        }
        // Bound the reference database independently of GlifiStore's catalog limits.
        // These fixed setup pragmas run before any script SQL is accepted.
        if (sqlite3_exec(database.get(),
                         "PRAGMA page_size=4096; PRAGMA max_page_count=16384; PRAGMA temp_store=MEMORY;",
                         nullptr, nullptr, nullptr) != SQLITE_OK) {
            return std::unexpected(failure("cannot configure SQL reference size bound"));
        }
        if (sqlite3_set_authorizer(database.get(), reference_authorizer, nullptr) != SQLITE_OK) {
            return std::unexpected(failure("cannot restrict SQL reference to its in-memory database"));
        }
        return std::unique_ptr<Adapter>(
            std::make_unique<ReferenceAdapter>(std::move(*budget), std::move(database)));
    }
#endif
    return std::unexpected(failure("engine unavailable: " + std::string(engine_name(engine))));
}

struct Counts {
    std::size_t statements = 0;
    std::size_t queries = 0;
    std::size_t skipped = 0;
};

/// Applies record conditions and compares checked statements and canonical query results.
[[nodiscard]] Result<Counts> execute(const Script& script, Engine engine) {
    auto adapter = connect(engine);
    if (!adapter) {
        return std::unexpected(std::move(adapter.error()));
    }
    Counts counts;
    for (const auto& record : script) {
        if ((record.eligible_engines & engine_bit(engine)) == 0) {
            ++counts.skipped;
            continue;
        }
        if (!record.query) {
            auto result = (*adapter)->statement(record.sql);
            ++counts.statements;
            if (!result &&
                (result.error().code == ErrorCode::limit || result.error().code == ErrorCode::busy ||
                 result.error().code == ErrorCode::io || result.error().code == ErrorCode::corruption ||
                 result.error().code == ErrorCode::indeterminate ||
                 result.error().code == ErrorCode::closed)) {
                return std::unexpected(
                    failure("statement infrastructure failure: " + result.error().message, record.line));
            }
            if (static_cast<bool>(result) != record.success) {
                return std::unexpected(failure(record.success
                                                   ? "statement expected success: " + result.error().message
                                                   : "statement unexpectedly succeeded",
                                               record.line));
            }
        } else {
            auto result = (*adapter)->query(record.sql);
            if (!result) {
                return std::unexpected(failure("query failed: " + result.error().message, record.line));
            }
            auto values = render(*result, record);
            if (!values) {
                return std::unexpected(failure(values.error().message, record.line));
            }
            ++counts.queries;
            if (values->size() != record.expected.size()) {
                return std::unexpected(failure("query cell count differs: expected " +
                                                   std::to_string(record.expected.size()) + ", actual " +
                                                   std::to_string(values->size()),
                                               record.line));
            }
            for (std::size_t index = 0; index < values->size(); ++index) {
                if ((*values)[index] != record.expected[index]) {
                    return std::unexpected(failure("query value mismatch at cell " + std::to_string(index) +
                                                       ": expected [" + record.expected[index].substr(0, 80) +
                                                       "], actual [" + (*values)[index].substr(0, 80) + "]",
                                                   record.line));
                }
            }
        }
    }
    if (counts.queries == 0 && counts.statements == 0) {
        return std::unexpected(failure("no applicable records executed"));
    }
    return counts;
}

/// Reads the complete test script under the runner's input-size cap.
[[nodiscard]] Result<std::string> read_script(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return std::unexpected(failure("cannot open script"));
    }
    std::string text;
    std::array<char, 8192> chunk{};
    while (input) {
        input.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        const auto read = input.gcount();
        if (read < 0 || static_cast<std::size_t>(read) > kMaxScriptBytes - text.size()) {
            return std::unexpected(failure("script exceeds 16 MiB"));
        }
        text.append(chunk.data(), static_cast<std::size_t>(read));
    }
    if (!input.eof()) {
        return std::unexpected(failure("script read failed"));
    }
    return text;
}

/// Exercises script parsing, engine limits and exact comparison outcomes.
[[nodiscard]] Result<void> self_test() {
    const auto require = [](bool condition, std::string_view description) -> Result<void> {
        if (!condition) {
            return std::unexpected(failure("self-test: " + std::string(description)));
        }
        return {};
    };
    const auto valid =
        "statement ok\nCREATE TABLE samples (id INTEGER, label TEXT)\n\n"
        "statement ok\nINSERT INTO samples VALUES (2, 'same'), (1, 'same'), (1, 'same'), (NULL, '')\n\n"
        "query IT rowsort duplicate-label\nSELECT id, label FROM "
        "samples\n----\n1\nsame\n1\nsame\n2\nsame\nNULL\n(empty)\n\n"
        "query I\nSELECT COUNT(*) FROM samples\n----\n4\n\n"
        "statement error\nINSERT INTO missing VALUES (1)\n\n";
    auto parsed = parse(valid);
    if (!parsed) {
        return std::unexpected(parsed.error());
    }
    for (const auto engine : kEngines) {
        if ((kAvailableEngines & engine_bit(engine)) == 0) {
            continue;
        }
        auto run = execute(*parsed, engine);
        if (!run || run->statements != 3 || run->queries != 2 || run->skipped != 0) {
            return std::unexpected(failure("self-test common corpus failed on " +
                                           std::string(engine_name(engine)) +
                                           (run ? "" : ": " + run.error().message)));
        }
        auto wrong = *parsed;
        wrong[2].expected[0] = "wrong";
        auto checked = require(!execute(wrong, engine), "wrong values must fail");
        if (!checked) {
            return checked;
        }
        wrong = *parsed;
        wrong[2].expected.pop_back();
        checked = require(!execute(wrong, engine), "cardinality must fail");
        if (!checked) {
            return checked;
        }
        wrong = *parsed;
        wrong[2].types = "I";
        checked = require(!execute(wrong, engine), "column count must fail");
        if (!checked) {
            return checked;
        }
    }
    for (const auto invalid :
         {"", "# comments only\n", "hash-threshold 0\n", "halt\n", "loop 1 2\n",
          "query X\nSELECT id FROM samples\n", "query II\nSELECT id FROM samples\n----\n1\n",
          "statement ok\nCREATE TABLE t(n INTEGER)\n\nquery I\nSELECT n FROM t\n",
          "statement whatever\nSELECT 1\n", "skipif reference\n", "query I badsort\nSELECT id FROM samples\n",
          "query I\nSELECT id FROM samples\n----\n5 values hashing to aaa\n",
          "query I nosort same\nSELECT id FROM samples\n----\n1\n\nquery I nosort same\nSELECT id FROM "
          "samples\n----\n2\n"}) {
        const auto checked = require(!parse(invalid), "malformed or unsupported input must fail");
        if (!checked) {
            return checked;
        }
    }
    auto skipped = parse("skipif glifistore\nstatement ok\nCREATE TABLE skip (id INTEGER)\n");
    if (!skipped) {
        return std::unexpected(skipped.error());
    }
    auto checked = require(!execute(*skipped, Engine::glifistore), "all-skipped scripts must fail");
    if (!checked) {
        return checked;
    }
    checked = require(engine_condition("SQLITE") == engine_bit(Engine::reference) &&
                          engine_condition("ReFeReNcE") == engine_bit(Engine::reference),
                      "upstream and generic reference selectors must normalize identically");
    if (!checked) {
        return checked;
    }
    auto conditional = parse("# comments are preprocessing, including CRLF\r\n"
                             "statement ok\r\nCREATE TABLE chosen (id INTEGER)\r\n\r\n"
                             "onlyif GLIFISTORE\r\nstatement ok\r\nINSERT INTO chosen VALUES (1)\r\n\r\n"
                             "onlyif both\r\nstatement error\r\nnot valid SQL\r\n\r\n"
                             "skipif glifistore\r\nstatement error\r\nnot valid SQL\r\n\r\n"
                             "skipif unknown\r\nstatement ok\r\nINSERT INTO chosen VALUES (2)\r\n\r\n"
                             "query I nosort\r\nSELECT COUNT(*) FROM chosen\r\n----\r\n2\r\n");
    if (!conditional) {
        return std::unexpected(conditional.error());
    }
    auto conditional_run = execute(*conditional, Engine::glifistore);
    checked = require(conditional_run && conditional_run->statements == 3 && conditional_run->queries == 1 &&
                          conditional_run->skipped == 2,
                      "recognized and unknown engine conditions preserve their CRLF record behavior");
    if (!checked) {
        return checked;
    }

    const auto repeated_label = "query I nosort same\nSELECT 1\n----\n1\n\n"
                                "query I nosort other\nSELECT 2\n----\n2\n\n"
                                "query I nosort same\nSELECT 1\n----\n1";
    checked = require(parse(repeated_label).has_value(), "nonadjacent equal query labels are admitted");
    if (!checked) {
        return checked;
    }
    std::string excessive_line = "not-a-directive\n";
    excessive_line.append(kMaxSqlBytes + 1, 'x');
    const auto admission = parse(excessive_line);
    checked = require(!admission && admission.error().offset == 2 &&
                          admission.error().message == "line exceeds 1 MiB",
                      "whole-script bounds precede early directive errors");
    if (!checked) {
        return checked;
    }
    auto wrong_statement = parse("statement error\nSELECT COUNT(*) FROM missing\n");
    if (!wrong_statement) {
        return std::unexpected(wrong_statement.error());
    }
    // Missing-table SQL is an expected SQL failure; a successful SELECT placed
    // in a statement record below is an infrastructure/script failure instead.
    checked = require(static_cast<bool>(execute(*wrong_statement, Engine::glifistore)),
                      "actual SQL errors remain valid error expectations");
    if (!checked) {
        return checked;
    }
    auto wrong_record = parse("statement ok\nCREATE TABLE kind (id INTEGER)\n\n"
                              "statement error\nSELECT COUNT(*) FROM kind\n");
    if (!wrong_record) {
        return std::unexpected(wrong_record.error());
    }
    checked = require(!execute(*wrong_record, Engine::glifistore),
                      "wrong record kind is not accepted as an expected SQL error");
    if (!checked) {
        return checked;
    }
    auto empty = canonical(std::string{}, 'T');
    auto control = canonical(std::string("x\n\t"), 'T');
    auto real = canonical(1.25, 'R');
    auto boolean = canonical(true, 'I');
    checked = require(
        empty && *empty == "(empty)" && control && *control == "x@@" && real && *real == "1.250" && boolean &&
            *boolean == "1" && !canonical(std::string("1"), 'I') && !canonical(1.5, 'I') &&
            !canonical(std::numeric_limits<double>::infinity(), 'R') && !canonical(std::int64_t{1}, 'T'),
        "canonicalization must be explicit and type checked");
    if (!checked) {
        return checked;
    }
    Record record;
    record.types = "II";
    record.sort = Sort::rows;
    QueryResult result{{"a", "b"},
                       {{{std::int64_t{2}, std::int64_t{1}}},
                        {{std::int64_t{1}, std::int64_t{2}}},
                        {{std::int64_t{1}, std::int64_t{2}}}},
                       0};
    auto rendered = render(result, record);
    checked = require(rendered && *rendered == std::vector<std::string>{"1", "2", "1", "2", "2", "1"},
                      "rowsort preserves columns and duplicate rows");
    if (!checked) {
        return checked;
    }
    record.sort = Sort::values;
    rendered = render(result, record);
    checked = require(rendered && *rendered == std::vector<std::string>{"1", "1", "1", "2", "2", "2"},
                      "valuesort deliberately flattens cells");
    if (!checked) {
        return checked;
    }
#if GLIFISTORE_SQLITE_REFERENCE
    const auto initialized = initialize_reference();
    if (!initialized) {
        return initialized;
    }
    auto restore_budget = ReferenceHeapBudget::create();
    if (!restore_budget) {
        return std::unexpected(restore_budget.error());
    }
    const auto stricter_limit = std::min(sqlite3_hard_heap_limit64(-1), sqlite3_int64{2 * 1024 * 1024});
    if (sqlite3_hard_heap_limit64(stricter_limit) < 0) {
        return std::unexpected(failure("self-test cannot install stricter SQL reference budget"));
    }
    const auto prior_hard = sqlite3_hard_heap_limit64(-1);
    const auto prior_soft = sqlite3_soft_heap_limit64(-1);
    auto reference = connect(Engine::reference);
    if (!reference) {
        return std::unexpected(reference.error());
    }
    checked = require(
        !(*reference)->statement("CREATE TABLE forbidden (id INTEGER); INSERT INTO forbidden VALUES (1)") &&
            !(*reference)->query("CREATE TABLE forbidden (id INTEGER)") &&
            !(*reference)->query("SELECT 1; SELECT 2") && !(*reference)->query("SELECT x'00'"),
        "SQL reference adapter rejects multi-statements, write queries and blobs");
    if (!checked) {
        return checked;
    }
    checked = require(sqlite3_hard_heap_limit64(-1) == prior_hard,
                      "SQL reference adapter never loosens a preexisting stricter hard limit");
    if (!checked) {
        return checked;
    }
    for (const auto sql :
         {"CREATE TEMP TABLE quota_bypass(n INTEGER)", "CREATE TEMP VIEW quota_view AS SELECT 1 AS n",
          "PRAGMA max_page_count=99999", "ATTACH DATABASE ':memory:' AS other"}) {
        const auto denied = (*reference)->statement(sql);
        checked = require(!denied && denied.error().code == ErrorCode::closed,
                          "SQL reference profile denial is an infrastructure failure");
        if (!checked) {
            return checked;
        }
    }
    const auto temp_metadata = (*reference)->query("SELECT name FROM sqlite_temp_master");
    checked = require(!temp_metadata && temp_metadata.error().code == ErrorCode::closed,
                      "SQL reference TEMP metadata access is denied");
    if (!checked) {
        return checked;
    }
    reference->reset();
    checked =
        require(sqlite3_hard_heap_limit64(-1) == prior_hard && sqlite3_soft_heap_limit64(-1) == prior_soft,
                "SQL reference close restores both previous heap limits");
    if (!checked) {
        return checked;
    }
    auto denied_expectation = parse("statement error\nCREATE TEMP TABLE quota_bypass(n INTEGER)\n");
    if (!denied_expectation) {
        return std::unexpected(denied_expectation.error());
    }
    checked = require(!execute(*denied_expectation, Engine::reference),
                      "SQL reference profile denial cannot satisfy statement error");
    if (!checked) {
        return checked;
    }
#endif
    return {};
}
} // namespace

/// Selects the runner mode, executes the script and reports checked totals.
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--self-test") {
            const auto result = self_test();
            if (!result) {
                std::cerr << result.error().message << '\n';
                return 1;
            }
            std::cout << "SQL logic parser, normalization, adapter and negative checks passed\n";
            return 0;
        }
        unsigned engines = engine_bit(Engine::glifistore);
        int first_file = 1;
        if (argc >= 3 && std::string_view(argv[1]) == "--engine") {
            engines = matches_word(argv[2], "both") ? kBothEngines : engine_condition(argv[2]);
            first_file = 3;
        }
        if (argc <= first_file || engines == 0) {
            std::cerr << "usage: glifistore_sqllogictest [--engine glifistore|reference|both] script...\n"
                         "       glifistore_sqllogictest --self-test\n";
            return 2;
        }
        if ((engines & kAvailableEngines) != engines) {
            std::cerr << "SQL reference adapter was not enabled at configuration\n";
            return 2;
        }
        bool failed = false;
        for (int index = first_file; index < argc; ++index) {
            auto contents = read_script(argv[index]);
            auto script = contents ? parse(*contents) : Result<Script>(std::unexpected(contents.error()));
            if (!script) {
                std::cerr << argv[index] << ':' << script.error().offset << ": " << script.error().message
                          << '\n';
                failed = true;
                continue;
            }
            for (const auto selected : kEngines) {
                if ((engines & engine_bit(selected)) == 0) {
                    continue;
                }
                const auto result = execute(*script, selected);
                if (!result) {
                    std::cerr << argv[index] << ':' << result.error().offset << " [" << engine_name(selected)
                              << "]: " << result.error().message << '\n';
                    failed = true;
                } else {
                    std::cout << argv[index] << " [" << engine_name(selected)
                              << "]: passed; statements=" << result->statements
                              << ", queries=" << result->queries << ", skipped=" << result->skipped << '\n';
                }
            }
        }
        return failed ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << "SQL logic runner exception: "
                  << std::string_view(error.what()).substr(0, kMaxDiagnosticBytes) << '\n';
        return 1;
    }
}
