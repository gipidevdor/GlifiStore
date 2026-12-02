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

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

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

} // namespace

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
        std::cout << "Deterministic properties passed; seed=" << kSeed
                  << ", codec_cases=2048, arithmetic_pairs=4096, decimal_pairs=4096, arbitrary_sql=512, "
                     "relational_models=6, ordered_windows=30\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "property tests (seed=" << kSeed << "): " << error.what() << '\n';
        return 1;
    }
}
