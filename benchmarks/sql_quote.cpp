// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/sql/lexer.hpp"
#include "lexer/sql_quote_scan.hpp"
#include "lexer/tokenize.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>

namespace {

using glifistore::sql::TokenKind;
using Tokenize = decltype(&glifistore::sql::tokenize);
using Clock = std::chrono::steady_clock;
static_assert(Clock::is_steady);

struct Fixture {
    std::size_t bytes;
    std::size_t iterations;
    bool escaped = false;
    bool following_comment = false;
};

constexpr std::string_view kPrefix = "SELECT ";

/// Checks token kinds, borrowed text spans and byte offsets against the fixture.
bool verify(Tokenize tokenize, std::string_view input, std::size_t literal_bytes) {
    const auto tokens = tokenize(input);
    if (!tokens || tokens->size() != 3) {
        return false;
    }
    const auto& keyword = (*tokens)[0];
    const auto& literal = (*tokens)[1];
    const auto& end = (*tokens)[2];
    return keyword.kind == TokenKind::identifier && keyword.text == "SELECT" && keyword.offset == 0 &&
           literal.kind == TokenKind::string && literal.offset == kPrefix.size() &&
           literal.text == input.substr(kPrefix.size(), literal_bytes + 2) && end.kind == TokenKind::end &&
           end.text.empty() && end.offset == input.size();
}

/// Times repeated successful tokenization and emits the paired observation.
bool sample(Tokenize tokenize, std::string_view backend, Fixture fixture, std::string_view input,
            std::size_t pair) {
    const auto start = Clock::now();
    for (std::size_t iteration = 0; iteration < fixture.iterations; ++iteration) {
        const auto tokens = tokenize(input);
        if (!tokens || tokens->size() != 3) {
            return false;
        }
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    std::cout << "{\"backend\":\"" << backend << "\",\"literal_bytes\":" << fixture.bytes
              << ",\"escaped\":" << (fixture.escaped ? "true" : "false")
              << ",\"following_comment\":" << (fixture.following_comment ? "true" : "false")
              << ",\"pair\":" << pair << ",\"iterations\":" << fixture.iterations
              << ",\"elapsed_ns\":" << elapsed.count() << "}\n";
    return true;
}

/// Builds quote and comment fixtures and alternates scalar and selected scanner measurements.
bool run() {
    constexpr std::array fixtures{Fixture{8, 100'000},
                                  Fixture{32, 100'000},
                                  Fixture{256, 30'000},
                                  Fixture{4'096, 5'000},
                                  Fixture{65'536, 512},
                                  Fixture{4'096, 1'000, true},
                                  Fixture{8, 10'000, false, true}};
    constexpr auto reference = glifistore::sql::detail::tokenize_scalar_quotes;
    constexpr auto selected = glifistore::sql::tokenize;
    const auto backend = glifistore::platform::sql_quote_neon_compiled() ? "neon" : "selected_scalar";
    for (const auto fixture : fixtures) {
        std::string input{kPrefix};
        input += '\'';
        input.append(fixture.bytes, 'a');
        input += '\'';
        if (fixture.escaped) {
            for (std::size_t index = kPrefix.size() + 1; index + 1 < input.size() - 1; index += 4) {
                input[index] = '\'';
                input[index + 1] = '\'';
            }
        }
        if (fixture.following_comment) {
            input += " -- ";
            input.append(4'096, 'b');
        }
        if (!verify(reference, input, fixture.bytes) || !verify(selected, input, fixture.bytes)) {
            return false;
        }
        for (std::size_t pair = 0; pair < 9; ++pair) {
            const auto scalar_sample = [&] { return sample(reference, "scalar", fixture, input, pair); };
            const auto selected_sample = [&] { return sample(selected, backend, fixture, input, pair); };
            if (!(pair % 2 == 0 ? scalar_sample() && selected_sample()
                                : selected_sample() && scalar_sample())) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

/// Runs the quote scanner campaign and reports verification failure.
int main() {
    try {
        if (run()) {
            return 0;
        }
        std::cerr << "SQL quote fixture failed token verification\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
    }
    return 1;
}
