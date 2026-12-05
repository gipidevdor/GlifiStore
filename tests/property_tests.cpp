// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/core/codec.hpp"
#include "glifistore/database.hpp"
#include "glifistore/scalars.hpp"
#include "glifistore/sql/lexer.hpp"
#include "glifistore/sql/parser.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace {

constexpr std::uint64_t kSeed = 0x4753444250524f50ULL;
constexpr std::size_t kCodecCasesPerWidth = 512;
constexpr std::size_t kNumericCases = 4096;
constexpr std::size_t kArbitrarySqlCases = 512;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Converts an unexpected failure into a test diagnostic.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

/// Compares little-endian bytes with an independent oracle and checks errors preserve the buffer.
template <glifistore::core::UnsignedInteger Integer> void codec_properties(std::mt19937_64& random) {
    for (std::size_t iteration = 0; iteration < kCodecCasesPerWidth; ++iteration) {
        const auto value = static_cast<Integer>(random());
        std::array<std::byte, 24> actual;
        actual.fill(std::byte{0xa5});
        auto expected = actual;
        const auto offset = static_cast<std::size_t>(random() % (actual.size() + 2));
        const bool fits = offset <= actual.size() && sizeof(Integer) <= actual.size() - offset;
        const auto written = glifistore::core::write_le<Integer>(actual, offset, value);
        require(written.has_value() == fits, "LE write range result differs from mathematical interval");
        if (fits) {
            // A division/remainder oracle does not reuse the codec's bit-shift algorithm.
            std::uint64_t remaining = value;
            for (std::size_t index = 0; index < sizeof(Integer); ++index) {
                expected[offset + index] = static_cast<std::byte>(remaining % 256);
                remaining /= 256;
            }
            require(actual == expected, "LE encoding or surrounding canaries differ from byte oracle");
            require(take(glifistore::core::read_le<Integer>(expected, offset)) == value,
                    "LE decoder differs from independently encoded value");
        } else {
            require(written.error().code == glifistore::ErrorCode::limit && actual == expected,
                    "failed LE write must preserve every output byte");
            const auto read = glifistore::core::read_le<Integer>(actual, offset);
            require(!read && read.error().code == glifistore::ErrorCode::corruption,
                    "out-of-range LE read must report corruption");
        }
        const auto before = actual;
        const auto excessive =
            glifistore::core::write_le<Integer>(actual, std::numeric_limits<std::size_t>::max(), value);
        require(!excessive && actual == before, "overflowing LE offset must not mutate output");
    }
}

/// Compares checked addition and multiplication against an exact wider integer oracle.
void arithmetic_properties(std::mt19937_64& random) {
    constexpr auto maximum = std::numeric_limits<std::uint32_t>::max();
    for (std::size_t iteration = 0; iteration < kNumericCases; ++iteration) {
        const auto left = static_cast<std::uint32_t>(iteration % 3 == 0 ? random() % 65536 : random());
        const auto right = static_cast<std::uint32_t>(iteration % 3 == 0 ? random() % 65536 : random());
        // uint64_t exactly represents every sum/product of two uint32_t values.
        const auto sum = static_cast<std::uint64_t>(left) + right;
        const auto product = static_cast<std::uint64_t>(left) * right;
        const auto added = glifistore::core::checked_add(left, right);
        const auto multiplied = glifistore::core::checked_multiply(left, right);
        require(added.has_value() == (sum <= maximum),
                "checked addition disagrees with wider integer oracle");
        require(multiplied.has_value() == (product <= maximum),
                "checked multiplication disagrees with wider integer oracle");
        if (added) {
            require(*added == sum, "successful addition changed its exact value");
        }
        if (multiplied) {
            require(*multiplied == product, "successful multiplication changed its exact value");
        }
    }
}

/// Checks DECIMAL comparison against exact common-scale integers and verifies text round trips.
void decimal_properties(std::mt19937_64& random) {
    constexpr std::array<std::int64_t, 7> powers{1, 10, 100, 1000, 10000, 100000, 1000000};
    for (std::size_t iteration = 0; iteration < kNumericCases; ++iteration) {
        const auto left_coefficient = static_cast<std::int64_t>(random() % 2000000001) - 1000000000;
        const auto right_coefficient = static_cast<std::int64_t>(random() % 2000000001) - 1000000000;
        const auto left_scale = static_cast<std::uint8_t>(random() % powers.size());
        const auto right_scale = static_cast<std::uint8_t>(random() % powers.size());
        const auto left = take(glifistore::Decimal::from_parts(left_coefficient, left_scale));
        const auto right = take(glifistore::Decimal::from_parts(right_coefficient, right_scale));
        // Coefficients are bounded to 1e9, so rescaling to six decimal places fits int64_t.
        const auto left_exact = left_coefficient * powers[6 - left_scale];
        const auto right_exact = right_coefficient * powers[6 - right_scale];
        require((left < right) == (left_exact < right_exact) &&
                    (left == right) == (left_exact == right_exact) &&
                    (left > right) == (left_exact > right_exact),
                "decimal comparison disagrees with common-scale integer oracle");
        const auto reparsed = take(glifistore::Decimal::parse(left.to_string()));
        require(reparsed.coefficient() == left.coefficient() && reparsed.scale() == left.scale(),
                "decimal text roundtrip must preserve coefficient and scale");
    }
}

/// Checks repeatable parser results and verifies lexer tokens borrow their exact source intervals.
void inspect_frontend(std::string_view input) {
    const auto first = glifistore::sql::parse(input);
    const auto second = glifistore::sql::parse(input);
    require(first.has_value() == second.has_value(), "parser acceptance changed on identical input");
    if (!first) {
        require(first.error().code == second.error().code && first.error().offset == second.error().offset &&
                    first.error().message == second.error().message,
                "parser diagnostics changed on identical input");
        require(first.error().offset <= input.size(), "parser error offset exceeds input");
    } else {
        require(first->index() == second->index(), "parser statement category changed on identical input");
    }
    const auto tokens = glifistore::sql::tokenize(input);
    if (!tokens) {
        require(!first, "parser accepted input rejected by its lexer");
        require(tokens.error().offset <= input.size(), "lexer error offset exceeds input");
        return;
    }
    require(!tokens->empty(), "successful lexer must include an end token");
    std::size_t previous_end = 0;
    for (const auto& token : *tokens) {
        require(token.offset >= previous_end && token.offset <= input.size() &&
                    token.text.size() <= input.size() - token.offset,
                "token interval is outside source or overlaps its predecessor");
        require(token.text == input.substr(token.offset, token.text.size()),
                "token text differs from its source interval");
        if (token.kind != glifistore::sql::TokenKind::end) {
            require(token.text.data() == input.data() + token.offset,
                    "lexer token must borrow its exact source interval");
        }
        previous_end = token.offset + token.text.size();
    }
    require(tokens->back().kind == glifistore::sql::TokenKind::end && tokens->back().offset == input.size() &&
                tokens->back().text.empty(),
            "end token must describe the exact input boundary");
}

/// Exercises mutated SQL and verifies parsed literals survive changes to the source buffer.
void frontend_properties(std::mt19937_64& random) {
    constexpr std::array<std::string_view, 8> corpus{
        "SELECT id, SUM(amount) FROM samples WHERE id >= ? GROUP BY id",
        "CREATE TABLE samples (id BIGINT PRIMARY KEY, amount BIGINT) STORAGE HYBRID",
        "INSERT INTO samples VALUES (1, NULL), (2, -17)",
        "UPDATE samples SET amount = amount + 1 WHERE id <> 2",
        "DELETE FROM samples WHERE id IS NOT NULL",
        "/* comment */ SELECT 'it''s', COUNT(*) FROM samples -- tail\n",
        "SELECT (1 + (2 * 3)) FROM samples WHERE NOT id < 4",
        "CREATE TABLE \"Odd Name\" (\"a\"\"b\" VARCHAR(17))"};
    for (const auto source : corpus) {
        require(glifistore::sql::parse(source).has_value(), "valid mutation seed no longer parses");
        inspect_frontend(source);
        for (std::size_t iteration = 0; iteration < 16; ++iteration) {
            auto mutated = std::string(source);
            const auto offset = static_cast<std::size_t>(random() % mutated.size());
            mutated[offset] = std::bit_cast<char>(static_cast<std::uint8_t>(random()));
            inspect_frontend(mutated);
        }
        for (std::size_t length = 0; length < source.size(); ++length) {
            inspect_frontend(source.substr(0, length));
        }
    }
    for (std::size_t iteration = 0; iteration < kArbitrarySqlCases; ++iteration) {
        std::string input(static_cast<std::size_t>(random() % 257), '\0');
        for (auto& byte : input) {
            byte = std::bit_cast<char>(static_cast<std::uint8_t>(random()));
        }
        inspect_frontend(input);
    }
    std::string borrowed = "INSERT INTO samples VALUES ('retained''s')";
    const auto owned = take(glifistore::sql::parse(borrowed));
    borrowed.assign(borrowed.size(), '!');
    require(std::get<std::string>(std::get<glifistore::sql::Insert>(owned).rows[0][0]->literal) ==
                "retained's",
            "AST literals must own source text after parsing");
}

struct ModelRow {
    std::int64_t id;
    std::optional<std::int64_t> amount;
};

/// Recomputes filtered counts and SUM, which returns NULL when no non-null value contributes.
template <typename Reader>
void verify_aggregates(Reader& reader, std::span<const ModelRow> model, std::int64_t threshold) {
    std::int64_t rows = 0;
    std::int64_t non_null = 0;
    std::int64_t sum = 0;
    for (const auto& row : model) {
        if (row.id >= threshold) {
            ++rows;
            if (row.amount) {
                ++non_null;
                sum += *row.amount;
            }
        }
    }
    const std::array<glifistore::Value, 1> parameters{threshold};
    const auto result = take(
        reader.query("SELECT COUNT(*), COUNT(amount), SUM(amount) FROM samples WHERE id >= ?", parameters));
    require(result.rows.size() == 1 && take(result.rows[0].template get<std::int64_t>(0)).get() == rows &&
                take(result.rows[0].template get<std::int64_t>(1)).get() == non_null,
            "SQL counts disagree with independent row model");
    if (non_null == 0) {
        require(std::holds_alternative<std::monostate>(result.rows[0].values[2]),
                "SUM with no non-NULL input must be NULL");
    } else {
        require(take(result.rows[0].template get<std::int64_t>(2)).get() == sum,
                "SQL SUM disagrees with independent integer model");
    }
}

/// Filters, sorts and slices the independent row model to check the SQL page exactly.
template <typename Reader>
void verify_ordered_page(Reader& reader, std::span<const ModelRow> model, std::int64_t threshold,
                         std::size_t offset, std::size_t count) {
    std::vector<ModelRow> matching;
    for (const auto& row : model) {
        if (row.id >= threshold) {
            matching.push_back(row);
        }
    }
    // The model generates small amounts. Negation gives an independent descending integer key.
    std::ranges::sort(matching, {}, [](const ModelRow& row) {
        return std::tuple{row.amount.has_value(), -row.amount.value_or(0), row.id};
    });
    const auto first = std::min(offset, matching.size());
    const auto size = std::min(count, matching.size() - first);
    const std::array<glifistore::Value, 3> parameters{threshold, static_cast<std::int64_t>(offset),
                                                      static_cast<std::int64_t>(count)};
    const auto result =
        take(reader.query("SELECT id, amount AS total FROM samples WHERE id >= ? "
                          "ORDER BY total DESC NULLS FIRST, id OFFSET ? ROWS FETCH NEXT ? ROWS ONLY",
                          parameters));
    require(result.columns == std::vector<std::string>{"id", "total"} && result.rows.size() == size,
            "ordered page shape disagrees with filtered reference window");
    for (std::size_t index = 0; index < size; ++index) {
        const auto& row = matching[first + index];
        const auto amount = row.amount ? glifistore::Value(*row.amount) : glifistore::Value{};
        require(take(result.rows[index].template get<std::int64_t>(0)).get() == row.id &&
                    result.rows[index].values[1] == amount,
                "ordered page differs from reference key ordering");
    }
}

/// Checks aggregates, ordered windows, snapshot visibility and atomic duplicate rejection across layouts.
void relational_properties(std::mt19937_64& random) {
    constexpr std::array<std::string_view, 3> storage_modes{"ROW", "COLUMN", "HYBRID"};
    constexpr std::array<std::size_t, 2> worker_counts{1, 4};
    constexpr std::array<std::int64_t, 7> thresholds{-1, 0, 80, 200, 320, 9999, 10000};
    for (const auto mode : storage_modes) {
        for (const auto workers : worker_counts) {
            auto database =
                take(glifistore::Database::open(":memory:", glifistore::DatabaseOptions{workers}));
            take(database.execute("CREATE TABLE samples (id BIGINT PRIMARY KEY, amount BIGINT) STORAGE " +
                                  std::string(mode)));
            std::vector<ModelRow> model;
            model.reserve(322);
            std::string insert = "INSERT INTO samples VALUES ";
            for (std::int64_t id = 0; id < 320; ++id) {
                if (id != 0) {
                    insert += ',';
                }
                const auto amount = static_cast<std::int64_t>(random() % 2001) - 1000;
                const bool null = random() % 7 == 0;
                model.push_back({id, null ? std::nullopt : std::optional(amount)});
                insert += '(' + std::to_string(id) + ',' + (null ? "NULL" : std::to_string(amount)) + ')';
            }
            take(database.execute(insert));
            const auto original = model;
            auto pinned = take(database.begin_transaction());
            for (const auto threshold : thresholds) {
                verify_aggregates(database, model, threshold);
            }
            verify_ordered_page(database, model, 42, 9, 37);
            success(database.consolidate());
            for (const auto threshold : thresholds) {
                verify_aggregates(database, model, threshold);
            }
            take(database.execute("INSERT INTO samples VALUES (320, NULL), (321, 42)"));
            model.push_back({320, std::nullopt});
            model.push_back({321, 42});
            verify_ordered_page(database, model, 42, 0, 80);
            take(database.execute("UPDATE samples SET amount = amount + 5 WHERE id < 80"));
            for (auto& row : model) {
                if (row.id < 80 && row.amount) {
                    *row.amount += 5;
                }
            }
            take(database.execute("DELETE FROM samples WHERE id >= 200 AND id < 240"));
            std::erase_if(model, [](const auto& row) { return row.id >= 200 && row.id < 240; });
            const auto rejected = database.execute("INSERT INTO samples VALUES (9999, 1), (0, 2)");
            require(!rejected && rejected.error().code == glifistore::ErrorCode::constraint,
                    "duplicate batch must fail atomically");
            success(database.consolidate());
            for (const auto threshold : thresholds) {
                verify_aggregates(database, model, threshold);
                verify_aggregates(pinned, original, threshold);
            }
            verify_ordered_page(database, model, 60, 20, 400);
            verify_ordered_page(database, model, 60, 400, 20);
            verify_ordered_page(pinned, original, 60, 20, 400);
        }
    }
}

/// Uses dynamic programming over subject positions as an independent ASCII LIKE oracle.
bool like_ascii_oracle(std::string_view subject, std::string_view pattern) {
    std::vector<std::uint8_t> previous(subject.size() + 1);
    std::vector<std::uint8_t> current(subject.size() + 1);
    previous.front() = 1;
    for (const char atom : pattern) {
        current.front() = atom == '%' && previous.front() != 0;
        for (std::size_t column = 1; column < current.size(); ++column) {
            current[column] = atom == '%'
                                  ? current[column - 1] != 0 || previous[column] != 0
                                  : previous[column - 1] != 0 && (atom == '_' || atom == subject[column - 1]);
        }
        previous.swap(current);
    }
    return previous.back() != 0;
}

/// Checks LIKE reports a malformed pattern before a malformed subject in either buffer mode.
void like_preparation_properties() {
    using glifistore::ErrorCode;
    using glifistore::Value;
    auto database = take(glifistore::Database::open(":memory:"));
    take(database.execute("CREATE TABLE fixture (id BIGINT)"));
    take(database.execute("INSERT INTO fixture VALUES (1)"));
    const auto evaluate = [&](std::string_view subject, std::string_view pattern) {
        const std::array parameters{Value{std::string(subject)}, Value{std::string(pattern)}};
        return database.query("SELECT ? LIKE ? FROM fixture", parameters);
    };
    constexpr std::array<std::size_t, 9> widths{0, 1, 30, 31, 32, 33, 34, 64, 65};
    for (const auto width : widths) {
        std::string literal(width, 'a');
        if (!literal.empty()) {
            literal.back() = 'b';
        }
        auto mixed = literal;
        if (!mixed.empty()) {
            mixed[width / 2] = '_';
        }
        const std::array patterns{literal, '%' + literal + '%', "%" + mixed + "%", std::string(width, '%')};
        const std::array subjects{std::string{}, literal, "z" + literal + "y",
                                  std::string(width * 2 + 3, 'a'), std::string(width, 'a') + literal};
        for (const auto& pattern : patterns) {
            for (const auto& subject : subjects) {
                const auto result = take(evaluate(subject, pattern));
                require(result.rows.size() == 1 &&
                            result.rows.front().values.front() == Value{like_ascii_oracle(subject, pattern)},
                        "LIKE preparation boundary differs from dynamic-programming oracle");
            }
        }
        const auto bad_subject = evaluate("nonmatching\xc0", literal);
        require(!bad_subject && bad_subject.error().code == ErrorCode::invalid_argument &&
                    bad_subject.error().message == "LIKE requires valid UTF-8",
                "LIKE validates the full subject before a mismatch can short circuit");
    }
    std::string utf8;
    for (std::size_t scalars = 1; scalars <= 17; ++scalars) {
        utf8 += "\xc3\xa9";
        if (scalars >= 15) {
            const auto result = take(evaluate(utf8, utf8));
            require(result.rows.front().values.front() == Value{true},
                    "LIKE admits multibyte patterns on both sides of the byte threshold");
        }
    }
    for (const std::size_t width : {32U, 33U}) {
        const auto pattern = std::string(width - 1, 'a') + '!';
        std::array parameters{Value{std::string("\xc0")}, Value{pattern}, Value{std::string("!")}};
        constexpr auto sql = "SELECT ? LIKE ? ESCAPE ? FROM fixture";
        const auto rejected = database.query(sql, parameters);
        require(!rejected && rejected.error().code == ErrorCode::invalid_argument &&
                    rejected.error().message == "LIKE pattern ends with its escape character",
                "LIKE reports a malformed pattern before a malformed subject in either buffer mode");
        parameters.front() = std::monostate{};
        require(take(database.query(sql, parameters)).rows.front().values.front() == Value{std::monostate{}},
                "a NULL subject skips validation of an unused pattern");
    }
}

/// Checks that LIKE subject validation preserves byte-level work and the first diagnostic.
void like_subject_validation_properties() {
    using glifistore::ErrorCode;
    using glifistore::Value;
    auto database = take(glifistore::Database::open(":memory:"));
    take(database.execute("CREATE TABLE fixture (id BIGINT)"));
    take(database.execute("INSERT INTO fixture VALUES (1), (2), (3), (4), (5), (6), "
                          "(7), (8), (9), (10), (11)"));
    constexpr auto sql = "SELECT ? LIKE ? FROM fixture FETCH FIRST ROW ONLY";
    constexpr std::array<std::size_t, 16> offsets{0, 1, 2, 3, 4, 5, 6, 7, 8, 15, 16, 31, 32, 63, 64, 65};
    constexpr std::array<std::string_view, 5> scalars{std::string_view{"\0", 1}, "\x7f", "\xc2\x80",
                                                      "\xe0\xa0\x80", "\xf4\x8f\xbf\xbf"};
    constexpr std::array<std::string_view, 7> malformed{
        "\x80", "\xc0\x80", "\xc2", "\xe2(\xa1", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xf0\x9f\x98"};
    constexpr auto suffix = "tail-after-the-first-word";
    for (const auto offset : offsets) {
        const std::string prefix(offset, '\x7f');
        const auto pattern = prefix + '_' + suffix;
        for (const auto scalar : scalars) {
            auto subject = prefix;
            subject.append(scalar).append(suffix);
            const std::array parameters{Value{std::move(subject)}, Value{pattern}};
            const auto result = take(database.query(sql, parameters));
            require(result.rows.size() == 1 && result.rows.front().values.front() == Value{true},
                    "LIKE treats a complete Unicode scalar or bounded ASCII byte as one character");
        }
        for (const auto tail : malformed) {
            auto subject = prefix;
            subject.append(tail);
            const std::array parameters{Value{std::move(subject)}, Value{std::string("unmatched")}};
            const auto result = database.query(sql, parameters);
            require(!result && result.error().code == ErrorCode::invalid_argument &&
                        result.error().message == "LIKE requires valid UTF-8",
                    "LIKE validates malformed subject tails across ASCII word boundaries before matching");
        }
    }

    const std::array<std::string_view, 4> unicode_suffixes{
        "\xc2\x80\xdf\xbf"
        "éøß",
        std::string_view{"é\x7f\0xøz", 8},
        "éabcdeéz",
        "é漢😀êéa",
    };
    for (const auto offset : offsets) {
        const std::string prefix(offset, 'a');
        for (const auto input : unicode_suffixes) {
            std::string subject = prefix;
            subject.append(input).append(input);
            const std::array args{Value{subject}, Value{"%" + std::string(input)}};
            const auto result = take(database.query(sql, args));
            require(result.rows.front().values.front() == Value{true},
                    "UTF-8 word validation preserves unaligned starts, mixed bytes and suffix scalar widths");
        }
    }

    for (std::size_t position = 0; position < 8; ++position) {
        for (const auto invalid : {0xc0, 0xc1, 0xf5}) {
            std::string subject = "éééééééééééé";
            subject[8 + position] = static_cast<char>(invalid);
            const std::array args{Value{std::move(subject)}, Value{std::string{"é%"}}};
            const auto result = database.query(sql, args);
            require(!result && result.error().code == ErrorCode::invalid_argument &&
                        result.error().message == "LIKE requires valid UTF-8",
                    "UTF-8 word validation rejects a malformed byte in every lane");
        }
    }

    struct BudgetCase {
        std::size_t prefix;
        std::string_view tail;
        std::optional<ErrorCode> error;
    };

    constexpr std::array cases{
        BudgetCase{33, "", std::nullopt},
        BudgetCase{34, "", ErrorCode::limit},
        BudgetCase{32, "\xc0", ErrorCode::invalid_argument},
        BudgetCase{33, "\xc0", ErrorCode::limit},
        BudgetCase{31, "\xc2\x80", std::nullopt},
        BudgetCase{32, "\xc2x", ErrorCode::limit},
        BudgetCase{31, "\xc2x", ErrorCode::invalid_argument},
    };
    // Each row visits seven expression nodes. The empty pattern and its matcher consume no work.
    // Ten prefixes and the final row's node visits leave 10,000,000 - 10 * 999,989 - 11 * 7 = 33.
    constexpr auto budget_sql = "SELECT CASE WHEN id = 11 THEN ? LIKE '' ELSE ? LIKE '' END FROM fixture";
    std::array parameters{Value{std::string{}}, Value{std::string(999'989, 'a')}};
    for (const auto& test : cases) {
        std::get<std::string>(parameters.front()).assign(test.prefix, 'a').append(test.tail);
        const auto result = database.query(budget_sql, parameters);
        if (test.error) {
            const auto message = *test.error == ErrorCode::limit
                                     ? "statement exceeds 10 million execution steps"
                                     : "LIKE requires valid UTF-8";
            require(!result && result.error().code == *test.error && result.error().message == message,
                    "LIKE subject validation preserves byte-level work and the first diagnostic");
        } else {
            require(result && result->rows.size() == 11 &&
                        std::ranges::all_of(result->rows,
                                            [](const auto& row) {
                                                return row.values.size() == 1 &&
                                                       row.values.front() == Value{false};
                                            }),
                    "LIKE admits a valid subject at the exact remaining work limit");
        }
    }

    std::string unicode_prefix;
    for (std::size_t pair = 0; pair < 16; ++pair) {
        unicode_prefix += "é";
    }
    for (const auto& [extra, expected] :
         std::array{std::pair{std::string_view{"z"}, std::optional<ErrorCode>{}},
                    std::pair{std::string_view{"zz"}, std::optional{ErrorCode::limit}},
                    std::pair{std::string_view{"\xc0"}, std::optional{ErrorCode::invalid_argument}},
                    std::pair{std::string_view{"z\xc0"}, std::optional{ErrorCode::limit}}}) {
        auto& last_subject = std::get<std::string>(parameters.front());
        last_subject = unicode_prefix;
        last_subject.append(extra);
        const auto result = database.query(budget_sql, parameters);
        if (expected) {
            require(!result && result.error().code == *expected,
                    "whole UTF-8 word charging preserves the first diagnostic at the work limit");
        } else {
            require(result && result->rows.size() == 11 && result->rows.back().values.front() == Value{false},
                    "whole UTF-8 word charging accepts exactly the available budget");
        }
    }
}

/// Checks that direct LIKE scan agrees with ordinary evaluation on case, rebinding and binary text.
void like_scan_properties() {
    using glifistore::ErrorCode;
    using glifistore::Value;
    auto database = take(glifistore::Database::open(":memory:"));
    take(database.execute("CREATE TABLE fixture (id BIGINT PRIMARY KEY, body TEXT)"));
    take(database.execute("INSERT INTO fixture VALUES (1, NULL), (2, 'abaaba'), "
                          "(3, 'éaba'), (4, 'zzzzzzzzzzzzzzzzzzzzzzzzaba')"));
    constexpr auto admitted = "SELECT id FROM fixture WHERE body LIKE ? ORDER BY id";
    constexpr auto ordinary = "SELECT id FROM fixture WHERE (body LIKE ?) IS TRUE ORDER BY id";
    const std::string zero_subject{"zzzzzzzzzzzzzzzzzzzzzz\0aba", 26};
    take(database.execute("INSERT INTO fixture VALUES (5, ?)", zero_subject));
    const std::array patterns{
        std::string{"%aba%"},      std::string{"%a_a%"}, std::string{"aba%"},  std::string{"%é%"},
        std::string{"%\0aba%", 6}, std::string(32, '%'), std::string(33, '%'), std::string{},
    };
    const auto verify = [&] {
        for (const auto& pattern : patterns) {
            const std::array parameters{Value{pattern}};
            const auto admitted_rows = take(database.query(admitted, parameters));
            const auto ordinary_rows = take(database.query(ordinary, parameters));
            require(std::ranges::equal(admitted_rows.rows, ordinary_rows.rows, {}, &glifistore::Row::values,
                                       &glifistore::Row::values),
                    "direct LIKE scan agrees with ordinary evaluation on case, rebinding and binary text");
        }
        require(take(database.query("SELECT COUNT(*) FROM fixture WHERE body NOT LIKE 'aba%'"))
                        .rows.front()
                        .values.front() == Value{std::int64_t{3}},
                "direct NOT LIKE complements only non-NULL results");
    };
    verify();
    success(database.consolidate());
    verify();
    const auto malformed = std::string{"\xc0"};
    const std::array malformed_parameters{Value{malformed}};
    const std::array zero_parameters{Value{zero_subject}};
    require(take(database.query("SELECT id FROM fixture WHERE body LIKE ? FETCH FIRST 0 ROWS ONLY",
                                malformed_parameters))
                .rows.empty(),
            "an unvisited LIKE scan never validates its pattern");
    const auto rejected = database.query(admitted, malformed_parameters);
    require(!rejected && rejected.error().code == ErrorCode::invalid_argument &&
                rejected.error().message == "LIKE requires valid UTF-8",
            "the first reached non-NULL row validates the bound pattern");
    take(database.execute("INSERT INTO fixture VALUES (6, ?)", malformed));
    require(take(database.query("SELECT COUNT(*) FROM fixture WHERE body = ?", zero_parameters))
                        .rows.front()
                        .values.front() == Value{std::int64_t{1}} &&
                take(database.query("SELECT COUNT(*) + 0 FROM fixture WHERE ? = body", malformed_parameters))
                        .rows.front()
                        .values.front() == Value{std::int64_t{1}} &&
                take(database.query("SELECT COUNT(*) FROM fixture WHERE body <> ?", malformed_parameters))
                        .rows.front()
                        .values.front() == Value{std::int64_t{4}},
            "direct TEXT equality, reversal and inequality preserve binary text and NULL behavior");

    take(database.execute("CREATE TABLE budget (id BIGINT PRIMARY KEY, body TEXT NOT NULL)"));
    const std::string common = std::string(303'010, 'z') + "needle";
    for (std::int64_t row = 1; row <= 10; ++row) {
        const std::array parameters{Value{row}, Value{common}};
        take(database.execute("INSERT INTO budget VALUES (?, ?)", parameters));
    }
    constexpr auto counted = "SELECT COUNT(*) FROM budget WHERE body LIKE '%needle%'";
    // Each admitted row costs 54 + 3*prefix bytes, including pattern replay and the literal island.
    // COUNT charges the row count plus one call node. These prefixes use 9,999,999 work units.
    const std::string last = std::string(303'031, 'z') + "needle";
    take(database.execute("INSERT INTO budget VALUES (11, ?)", last));
    require(take(database.query(counted)).rows.front().values.front() == Value{std::int64_t{11}},
            "ASCII rejection-run and prepared pattern charges fit the reference work bound");
    take(database.execute("UPDATE budget SET body = ? WHERE id = 11", 'z' + last));
    const auto exhausted = database.query(counted);
    require(!exhausted && exhausted.error().code == ErrorCode::limit &&
                exhausted.error().message == "statement exceeds 10 million execution steps",
            "ASCII rejection-run and prepared pattern charges reject just over the work bound");

    take(database.execute("CREATE TABLE equality (id BIGINT, body TEXT NOT NULL)"));
    std::array equality_parameters{Value{std::string(38, 'z')}, Value{std::string(999'950, 'z')},
                                   Value{std::string(2048, 'x')}};
    for (std::int64_t row = 1; row <= 11; ++row) {
        const std::array row_values{Value{row}, equality_parameters.back()};
        take(database.execute("INSERT INTO equality VALUES (?, ?)", row_values));
    }
    // The equality uses three node visits and 32 TEXT comparison units on every row.
    // The projection visits seven nodes per row and spends one unit per LIKE subject byte.
    constexpr auto equality = "SELECT CASE WHEN id = 11 THEN ? LIKE '' ELSE ? LIKE '' END "
                              "FROM equality WHERE body = ?";
    require(take(database.query(equality, equality_parameters)).rows.size() == 11,
            "direct TEXT comparison preserves the exact accepted work boundary");
    std::get<std::string>(equality_parameters.front()) += 'z';
    const auto rejected_equality = database.query(equality, equality_parameters);
    require(!rejected_equality && rejected_equality.error().code == ErrorCode::limit,
            "direct TEXT comparison charges the shorter text length before evaluating SELECT");
}

/// Exhausts small nullable bags against an independent pair and merged-key oracle.
void join_bag_properties() {
    using glifistore::Value;
    using Bag = std::vector<std::int64_t>;
    using Pair = std::pair<std::int64_t, std::int64_t>;
    constexpr std::int64_t absent = -1;
    std::vector<Bag> bags(1);
    for (const auto first : {absent, std::int64_t{0}, std::int64_t{1}}) {
        bags.push_back({first});
        for (const auto second : {absent, std::int64_t{0}, std::int64_t{1}}) {
            bags.push_back({first, second});
        }
    }

    auto db = take(glifistore::Database::open(":memory:"));
    take(db.execute("CREATE TABLE a(id BIGINT, k BIGINT)"));
    take(db.execute("CREATE TABLE b(rid BIGINT, k BIGINT)"));
    const auto replace = [&](std::string_view table, const Bag& bag) {
        take(db.execute("DELETE FROM " + std::string(table)));
        const auto insert = "INSERT INTO " + std::string(table) + " VALUES (?,?)";
        for (std::size_t row = 0; row < bag.size(); ++row) {
            const std::array values{Value{static_cast<std::int64_t>(row)},
                                    bag[row] == absent ? Value{} : Value{bag[row]}};
            take(db.execute(insert, values));
        }
    };
    const auto id = [](const Value& cell) {
        return std::holds_alternative<std::monostate>(cell) ? absent : std::get<std::int64_t>(cell);
    };
    for (const auto& left : bags) {
        replace("a", left);
        for (const auto& right : bags) {
            replace("b", right);
            for (const std::string_view kind : {"INNER", "LEFT", "RIGHT", "FULL"}) {
                std::vector<Pair> expected;
                std::array<bool, 2> matched{};
                for (std::size_t l = 0; l < left.size(); ++l) {
                    bool found = false;
                    for (std::size_t r = 0; r < right.size(); ++r) {
                        if (left[l] != absent && left[l] == right[r]) {
                            expected.emplace_back(static_cast<std::int64_t>(l), static_cast<std::int64_t>(r));
                            matched[r] = true;
                            found = true;
                        }
                    }
                    if (!found && (kind == "LEFT" || kind == "FULL")) {
                        expected.emplace_back(static_cast<std::int64_t>(l), absent);
                    }
                }
                for (std::size_t r = 0; r < right.size(); ++r) {
                    if (!matched[r] && (kind == "RIGHT" || kind == "FULL")) {
                        expected.emplace_back(absent, static_cast<std::int64_t>(r));
                    }
                }
                std::ranges::sort(expected);
                const std::string join_type{kind};
                const std::array queries{
                    std::pair{"SELECT a.id,b.rid FROM a " + join_type + " JOIN b ON a.k=b.k", false},
                    std::pair{"SELECT a.id,b.rid FROM a " + join_type + " JOIN b ON b.k=a.k AND TRUE", false},
                    std::pair{"SELECT a.id,b.rid,k FROM a " + join_type + " JOIN b USING(k)", true},
                    std::pair{"SELECT a.id,b.rid,k FROM a NATURAL " + join_type + " JOIN b", true}};
                for (const auto& [query, merged] : queries) {
                    const auto result = take(db.query(query));
                    std::vector<Pair> actual;
                    for (const auto& row : result.rows) {
                        require(row.values.size() == (merged ? 3U : 2U),
                                "join result degree differs from oracle");
                        const auto l = id(row.values[0]);
                        const auto r = id(row.values[1]);
                        actual.emplace_back(l, r);
                        if (merged) {
                            const auto key = l == absent ? right.at(static_cast<std::size_t>(r))
                                                         : left.at(static_cast<std::size_t>(l));
                            require(id(row.values[2]) == key,
                                    "merged join key differs from oracle: " + query);
                        }
                    }
                    std::ranges::sort(actual);
                    require(actual == expected, "nullable join bag differs from pair enumeration: " + query);
                }
            }
        }
    }
}

} // namespace

/// Runs deterministic property cases against independent SQL and storage oracles.
int main() {
    try {
        std::mt19937_64 random(kSeed);
        codec_properties<std::uint8_t>(random);
        codec_properties<std::uint16_t>(random);
        codec_properties<std::uint32_t>(random);
        codec_properties<std::uint64_t>(random);
        arithmetic_properties(random);
        decimal_properties(random);
        frontend_properties(random);
        relational_properties(random);
        join_bag_properties();
        like_preparation_properties();
        like_subject_validation_properties();
        like_scan_properties();
        std::cout << "Deterministic properties passed; seed=" << kSeed
                  << ", codec_cases=2048, arithmetic_pairs=4096, decimal_pairs=4096, arbitrary_sql=512, "
                     "relational_models=6, join_bags=169, join_queries=2704, ordered_windows=30, "
                     "like_oracle_pairs=180\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "property tests (seed=" << kSeed << "): " << error.what() << '\n';
        return 1;
    }
}
