// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Reuse the comparison executable's checked reference connection and statement owners.
// The renamed executable entry point and its CMake metadata are inactive in this probe.
#define GLIFISTORE_SQLCMP_FLAGS_HEX ""
#define GLIFISTORE_SQLCMP_CONFIG "Release"
#define GLIFISTORE_SQLCMP_COMPILER __VERSION__
#define GLIFISTORE_SQLCMP_CMAKE "unused"
#define GLIFISTORE_SQLCMP_SYSTEM "Darwin"
#define GLIFISTORE_SQLCMP_PROCESSOR "arm64"
#define GLIFISTORE_SQLCMP_REVISION "unused"
#define GLIFISTORE_SQLCMP_DIRTY "unused"
#define GLIFISTORE_SQLCMP_ASAN 0
#define GLIFISTORE_SQLCMP_TSAN 0
#define GLIFISTORE_SQLCMP_COVERAGE 0
#define GLIFISTORE_SQLCMP_FUZZING 0
#define main glifistore_reference_harness_main
#include GLIFISTORE_REFERENCE_HARNESS
#undef main

#include <stdexcept>
#include <sys/resource.h>
#include <type_traits>

namespace {

constexpr std::size_t kTimedSamples = 5;
constexpr std::int64_t kTupleFirst = 3;
constexpr std::int64_t kTupleSecond = 2;
constexpr std::int32_t kPeriodStart = 0;
constexpr std::int32_t kPeriodEnd = 31;

enum class Predicate { equality, ordering, prefix, repeat, overlaps };

struct Fixture {
    Predicate predicate;
    bool nullable;
};

template <typename T> T checked(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

Fixture fixture_for(std::string_view name) {
    if (name == "tuple-eq-packed") {
        return {Predicate::equality, false};
    }
    if (name == "tuple-eq-nullable") {
        return {Predicate::equality, true};
    }
    if (name == "tuple-lex-packed") {
        return {Predicate::ordering, false};
    }
    if (name == "tuple-lex-nullable") {
        return {Predicate::ordering, true};
    }
    if (name == "similar-prefix") {
        return {Predicate::prefix, true};
    }
    if (name == "similar-repeat") {
        return {Predicate::repeat, true};
    }
    if (name == "overlaps-nullable") {
        return {Predicate::overlaps, true};
    }
    throw std::runtime_error("unknown fixture");
}

std::size_t parse_rows(std::string_view input, Fixture fixture) {
    std::size_t rows = 0;
    const auto* const end = input.data() + input.size();
    const auto parsed = std::from_chars(input.data(), end, rows);
    const auto large = fixture.predicate == Predicate::repeat ? std::size_t{4000} : kMaximumRows;
    require(parsed.ec == std::errc{} && parsed.ptr == end && (rows == 1000 || rows == large),
            "row count outside the fixture population");
    return rows;
}

bool text_fixture(Fixture fixture) {
    return fixture.predicate == Predicate::prefix || fixture.predicate == Predicate::repeat;
}

std::string_view create_query(Fixture fixture, bool reference) {
    if (text_fixture(fixture)) {
        return "CREATE TABLE samples (label TEXT)";
    }
    if (fixture.predicate == Predicate::overlaps && !reference) {
        return "CREATE TABLE samples (a DATE, b DATE)";
    }
    return fixture.nullable ? "CREATE TABLE samples (a BIGINT, b BIGINT)"
                            : "CREATE TABLE samples (a BIGINT NOT NULL, b BIGINT NOT NULL)";
}

std::string_view count_query(Fixture fixture, bool reference) {
    switch (fixture.predicate) {
    case Predicate::equality:
        return "SELECT COUNT(*) AS matched FROM samples WHERE (a, b) = (?, ?)";
    case Predicate::ordering:
        return "SELECT COUNT(*) AS matched FROM samples WHERE (a, b) < (?, ?)";
    case Predicate::prefix:
        return reference
                   ? "SELECT COUNT(*) AS matched FROM samples WHERE label GLOB 'ab*' OR label GLOB 'cd*' "
                     "OR label GLOB 'ef*' OR label GLOB 'gh*' OR label GLOB 'ij*' OR label GLOB 'kl*' "
                     "OR label GLOB 'mn*' OR label GLOB 'op*'"
                   : "SELECT COUNT(*) AS matched FROM samples WHERE label SIMILAR TO "
                     "'(ab|cd|ef|gh|ij|kl|mn|op)%'";
    case Predicate::repeat:
        return reference
                   ? "SELECT COUNT(*) AS matched FROM samples WHERE length(label) > 1 AND label GLOB '*!' "
                     "AND substr(label, 1, length(label) - 1) NOT GLOB '*[^a-z]*'"
                   : "SELECT COUNT(*) AS matched FROM samples WHERE label SIMILAR TO "
                     "'(a|b|c|d|e|f|g|h|i|j|k|l|m|n|o|p|q|r|s|t|u|v|w|x|y|z)+!'";
    case Predicate::overlaps:
        return reference ? "WITH bounds AS (SELECT CASE WHEN a IS NULL OR b < a THEN b ELSE a END AS lo, "
                           "CASE WHEN a IS NULL OR b < a THEN a ELSE b END AS hi FROM samples) "
                           "SELECT COUNT(*) AS matched FROM bounds WHERE CASE "
                           "WHEN lo IS NULL THEN NULL WHEN lo < ?1 THEN hi > ?1 "
                           "WHEN lo = ?1 THEN CASE WHEN hi IS NULL THEN NULL ELSE 1 END "
                           "WHEN lo < ?2 THEN 1 WHEN hi IS NULL THEN NULL ELSE 0 END"
                         : "SELECT COUNT(*) AS matched FROM samples WHERE (a, b) OVERLAPS (?, ?)";
    }
    std::unreachable();
}

std::vector<Value> query_arguments(Fixture fixture, bool reference) {
    if (text_fixture(fixture)) {
        return {};
    }
    if (fixture.predicate == Predicate::overlaps) {
        if (reference) {
            return {Value{static_cast<std::int64_t>(kPeriodStart)},
                    Value{static_cast<std::int64_t>(kPeriodEnd)}};
        }
        // Reverse the bound inputs to exercise native endpoint normalization.
        return {Value{checked(glifistore::Date::from_days(kPeriodEnd))},
                Value{checked(glifistore::Date::from_days(kPeriodStart))}};
    }
    return {Value{kTupleFirst}, Value{kTupleSecond}};
}

constexpr std::array<std::string_view, 16> kLabels{
    "ab", "cdex", "efe", "ghsuffix", "ij+long", "kla", "mnxxx", "opq",
    "AB", "ac",   "ce",  "xop",      " xa",     "",    "a",     "zzon",
};

std::string repeated_label(std::size_t ordinal) {
    constexpr std::string_view alphabet = "abcdefghijklmnopqrstuvwxyz";
    std::string label;
    const auto length = 16 + ordinal % 5;
    label.reserve(length + 1);
    for (std::size_t index = 0; index < length; ++index) {
        label.push_back(alphabet[(ordinal + index) % alphabet.size()]);
    }
    if (ordinal % 7 == 0) {
        label[length / 2] = '1';
    }
    if (ordinal % 11 != 0) {
        label.push_back('!');
    }
    return label;
}

/// Check the fixed half-open period independently of either SQL evaluator.
bool overlap_oracle(std::int32_t first, std::int32_t last, bool null_first, bool null_last) {
    if (null_first || null_last) {
        const auto known = null_first ? last : first;
        return !(null_first && null_last) && kPeriodStart < known && known < kPeriodEnd;
    }
    const auto [low, high] = std::minmax(first, last);
    return low < kPeriodEnd && (low == high ? kPeriodStart <= low : kPeriodStart < high);
}

bool add_row(std::vector<Value>& arguments, Fixture fixture, std::size_t ordinal, bool reference) {
    if (text_fixture(fixture)) {
        if (ordinal % 13 == 0) {
            arguments.emplace_back();
            return false;
        }
        if (fixture.predicate == Predicate::repeat) {
            auto label = repeated_label(ordinal);
            const auto body = std::string_view(label).substr(0, label.size() - 1);
            const bool match = label.back() == '!' && std::ranges::all_of(body, [](char value) {
                                   return value >= 'a' && value <= 'z';
                               });
            arguments.emplace_back(std::move(label));
            return match;
        }
        const auto label = kLabels[ordinal % kLabels.size()];
        arguments.emplace_back(std::string(label));
        constexpr std::array<std::string_view, 8> prefixes{"ab", "cd", "ef", "gh", "ij", "kl", "mn", "op"};
        return std::ranges::any_of(prefixes,
                                   [label](std::string_view prefix) { return label.starts_with(prefix); });
    }
    if (fixture.predicate == Predicate::overlaps) {
        auto first = static_cast<std::int32_t>(ordinal % 241) - 120;
        auto last = first + static_cast<std::int32_t>(ordinal % 35);
        if (ordinal % 3 == 0) {
            std::swap(first, last);
        }
        const bool null_first = ordinal % 17 == 0;
        const bool null_last = ordinal % 19 == 0;
        const auto period_value = [reference](std::int32_t day, bool missing) -> Value {
            if (missing) {
                return {};
            }
            if (reference) {
                return static_cast<std::int64_t>(day);
            }
            return checked(glifistore::Date::from_days(day));
        };
        arguments.push_back(period_value(first, null_first));
        arguments.push_back(period_value(last, null_last));
        return overlap_oracle(first, last, null_first, null_last);
    }
    const auto first = static_cast<std::int64_t>((ordinal / 3) % 31) - 15;
    const auto last = static_cast<std::int64_t>(ordinal % 37) - 18;
    const bool null_first = fixture.nullable && ordinal % 19 == 0;
    const bool null_last = fixture.nullable && ordinal % 23 == 0;
    arguments.push_back(null_first ? Value{} : Value{first});
    arguments.push_back(null_last ? Value{} : Value{last});
    if (fixture.predicate == Predicate::equality) {
        return !null_first && !null_last && first == kTupleFirst && last == kTupleSecond;
    }
    return !null_first &&
           (first < kTupleFirst || (first == kTupleFirst && !null_last && last < kTupleSecond));
}

template <typename Insert>
    requires std::invocable<Insert, std::string_view, std::span<const Value>, std::size_t>
std::size_t seed_rows(Fixture fixture, std::size_t rows, bool reference, const Insert& insert) {
    std::vector<Value> arguments;
    const auto width = text_fixture(fixture) ? std::size_t{1} : std::size_t{2};
    const std::string_view tuple = width == 1 ? "(?)" : "(?, ?)";
    arguments.reserve(kBatchRows * width);
    std::size_t matches = 0;
    for (std::size_t begin = 0; begin < rows; begin += kBatchRows) {
        const auto count = std::min(rows - begin, kBatchRows);
        std::string sql = "INSERT INTO samples VALUES ";
        arguments.clear();
        for (std::size_t index = 0; index < count; ++index) {
            if (index != 0) {
                sql += ", ";
            }
            sql += tuple;
            matches += add_row(arguments, fixture, begin + index, reference);
        }
        insert(sql, std::span<const Value>(arguments), count);
    }
    return matches;
}

/// Bind owned seed values or query arguments until the checked statement completes.
void bind_reference(sqlite3* database, sqlite3_stmt* statement, std::span<const Value> arguments) {
    require(std::in_range<int>(arguments.size()) &&
                sqlite3_bind_parameter_count(statement) == static_cast<int>(arguments.size()),
            "reference parameter count differs");
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const auto slot = static_cast<int>(index + 1);
        const auto& argument = arguments[index];
        int status = SQLITE_OK;
        if (const auto* integer = std::get_if<std::int64_t>(&argument)) {
            status = sqlite3_bind_int64(statement, slot, *integer);
        } else if (const auto* label = std::get_if<std::string>(&argument)) {
            require(std::in_range<int>(label->size()), "reference TEXT exceeds the checked bind range");
            status =
                sqlite3_bind_text(statement, slot, label->c_str(), static_cast<int>(label->size()), nullptr);
        } else {
            require(std::holds_alternative<std::monostate>(argument), "unexpected reference seed value");
            status = sqlite3_bind_null(statement, slot);
        }
        if (status != SQLITE_OK) {
            throw std::runtime_error(sqlite_error(database, "Reference bind").message);
        }
    }
}

std::int64_t reference_count(sqlite3* database, sqlite3_stmt* statement, std::span<const Value> arguments) {
    bind_reference(database, statement, arguments);
    require(sqlite3_step(statement) == SQLITE_ROW && sqlite3_column_count(statement) == 1 &&
                sqlite3_column_type(statement, 0) == SQLITE_INTEGER,
            "reference COUNT result shape differs");
    const auto* name = sqlite3_column_name(statement, 0);
    require(name && std::string_view(name) == "matched", "reference COUNT column label differs");
    const auto count = static_cast<std::int64_t>(sqlite3_column_int64(statement, 0));
    require(sqlite3_step(statement) == SQLITE_DONE, "reference COUNT emitted an extra row");
    return count;
}

void check_native_count(const QueryResult& result, std::size_t expected) {
    require(result.columns == std::vector<std::string>{"matched"} && result.rows.size() == 1 &&
                result.rows.front().values.size() == 1,
            "native COUNT result shape differs");
    const auto* count = std::get_if<std::int64_t>(&result.rows.front().values.front());
    require(count && std::cmp_equal(*count, expected), "native COUNT differs from fixture oracle");
}

struct Observation {
    std::size_t count;
    std::array<std::int64_t, kTimedSamples> fresh{};
    std::optional<std::array<std::int64_t, kTimedSamples>> reused;
};

Observation run_native(Fixture fixture, std::size_t rows) {
    const auto database = checked(Database::open(":memory:", {.max_workers = 1}));
    checked(database.execute(create_query(fixture, false)));
    auto transaction = checked(database.begin_transaction());
    const auto expected = seed_rows(fixture, rows, false, [&](auto sql, auto values, auto count) {
        require(checked(transaction.execute(sql, values)).affected_rows == count,
                "native seed count differs");
    });
    checked(transaction.commit());
    const auto query = count_query(fixture, false);
    const auto arguments = query_arguments(fixture, false);
    for (std::size_t index = 0; index < 3; ++index) {
        check_native_count(checked(database.query(query, std::span<const Value>(arguments))), expected);
    }
    Observation result{expected, {}, std::nullopt};
    for (auto& sample : result.fresh) {
        const auto start = Clock::now();
        auto value = database.query(query, std::span<const Value>(arguments));
        sample = elapsed(start);
        check_native_count(checked(std::move(value)), expected);
    }
    return result;
}

Observation run_reference(Fixture fixture, std::size_t rows) {
    auto owner = checked(open_sqlite(":memory:"));
    auto* database = owner.get();
    const auto settings = checked(configure_sqlite(database, Mode::memory));
    require(settings.journal_mode == "memory", "reference fixture did not open in memory");
    checked(execute(database, create_query(fixture, true)));
    checked(execute(database, "BEGIN"));
    const auto expected = seed_rows(fixture, rows, true, [&](auto sql, auto values, auto count) {
        auto statement = checked(prepare(database, sql));
        bind_reference(database, statement.get(), values);
        require(sqlite3_step(statement.get()) == SQLITE_DONE &&
                    std::cmp_equal(sqlite3_changes(database), count),
                "reference seed count differs");
        checked(finish(database, statement));
    });
    checked(execute(database, "COMMIT"));
    const auto query = count_query(fixture, true);
    const auto arguments = query_arguments(fixture, true);
    auto reusable = checked(prepare(database, query));
    const auto fresh = [&] {
        auto statement = checked(prepare(database, query));
        const auto count = reference_count(database, statement.get(), arguments);
        checked(finish(database, statement));
        return count;
    };
    const auto reused = [&] {
        const auto count = reference_count(database, reusable.get(), arguments);
        require(sqlite3_reset(reusable.get()) == SQLITE_OK, "reference reset failed");
        return count;
    };
    for (std::size_t index = 0; index < 3; ++index) {
        require(std::cmp_equal(fresh(), expected) && std::cmp_equal(reused(), expected),
                "reference warm count differs");
    }
    Observation result{expected, {}, std::array<std::int64_t, kTimedSamples>{}};
    for (std::size_t index = 0; index < kTimedSamples; ++index) {
        const auto observe = [&](auto run, std::int64_t& sample) {
            const auto start = Clock::now();
            const auto count = run();
            sample = elapsed(start);
            require(std::cmp_equal(count, expected), "reference COUNT differs from fixture oracle");
        };
        if (index % 2 == 0) {
            observe(fresh, result.fresh[index]);
            observe(reused, (*result.reused)[index]);
        } else {
            observe(reused, (*result.reused)[index]);
            observe(fresh, result.fresh[index]);
        }
    }
    checked(finish(database, reusable));
    checked(close_sqlite(owner));
    return result;
}

void print_samples(std::span<const std::int64_t> samples) {
    std::cout << '[';
    std::string_view separator;
    for (const auto sample : samples) {
        std::cout << separator << sample;
        separator = ",";
    }
    std::cout << ']';
}

} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 4, "usage: predicate-compare native|reference FIXTURE ROWS");
        const std::string_view engine(argv[1]);
        require(engine == "reference" || engine == "native", "unknown engine");
        const std::string_view name(argv[2]);
        const auto fixture = fixture_for(name);
        const auto rows = parse_rows(argv[3], fixture);
        const auto observed =
            engine == "reference" ? run_reference(fixture, rows) : run_native(fixture, rows);
        struct rusage usage{};
        require(getrusage(RUSAGE_SELF, &usage) == 0, "could not read process peak");
        std::cout << "{\"rows\":" << rows << ",\"fixture\":" << json_string(name)
                  << ",\"count\":" << observed.count << ",\"peak_bytes\":" << usage.ru_maxrss
                  << ",\"fresh_samples_ns\":";
        print_samples(observed.fresh);
        if (observed.reused) {
            std::cout << ",\"reused_samples_ns\":";
            print_samples(*observed.reused);
            std::cout << ",\"reference_version\":" << json_string(sqlite3_libversion());
        }
        std::cout << "}\n";
        return std::cout ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
