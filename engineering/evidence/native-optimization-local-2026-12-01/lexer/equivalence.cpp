#include "lexer/tokenize.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>

namespace glifistore::sql {
[[nodiscard]] Result<std::vector<Token>> tokenize_reference(std::string_view input);

namespace detail {
[[nodiscard]] Result<std::vector<Token>> tokenize_scalar_quotes_reference(std::string_view input);
}
} // namespace glifistore::sql

namespace {

using glifistore::Result;
using glifistore::sql::Token;

void compare(const Result<std::vector<Token>>& before, const Result<std::vector<Token>>& after) {
    if (bool(before) != bool(after)) {
        throw std::runtime_error("token admission differs");
    }
    if (!before) {
        if (before.error().code != after.error().code || before.error().offset != after.error().offset ||
            before.error().message != after.error().message) {
            throw std::runtime_error("token diagnostic differs");
        }
        return;
    }
    if (before->size() != after->size() || before->capacity() != after->capacity()) {
        throw std::runtime_error("token count or storage capacity differs");
    }
    for (std::size_t index = 0; index < before->size(); ++index) {
        const auto& original = (*before)[index];
        const auto& changed = (*after)[index];
        if (original.kind != changed.kind || original.text != changed.text ||
            original.offset != changed.offset || original.text.data() != changed.text.data()) {
            throw std::runtime_error("checked token differs");
        }
    }
}

} // namespace

int main() try {
    namespace sql = glifistore::sql;
    std::size_t cases = 0;
    auto check = [&](std::string_view input) {
        compare(sql::tokenize_reference(input), sql::tokenize(input));
        compare(sql::detail::tokenize_scalar_quotes_reference(input),
                sql::detail::tokenize_scalar_quotes(input));
        ++cases;
    };

    for (unsigned first = 0; first <= 255; ++first) {
        for (unsigned second = 0; second <= 255; ++second) {
            const std::array bytes{static_cast<char>(static_cast<unsigned char>(first)),
                                   static_cast<char>(static_cast<unsigned char>(second))};
            const std::string_view pair(bytes.data(), bytes.size());
            check(pair);
            check("SELECT " + std::string(pair) + ";-- suffix");
        }
    }
    std::mt19937 source(47'013);
    constexpr std::string_view alphabet = "id012ABC_() ;,.?+-*/=<>!\\\n\r\t\"'";
    for (std::size_t trial = 0; trial < 20'000; ++trial) {
        std::string input(trial % 257, '\0');
        for (auto& ch : input) {
            ch = alphabet[source() % alphabet.size()];
        }
        check(input);
    }
    for (const auto length :
         std::array<std::size_t, 11>{0, 1, 15, 16, 17, 127, 128, 129, 65'535, 65'536, 65'537}) {
        check(std::string(length, '?'));
        check(std::string(length, '?') + " --tail\n");
        check(std::string(length, ' ') + "<>");
    }
    check(std::string(1024 * 1024, ' '));
    check(std::string(1024 * 1024 + 1, ' '));
    std::cout << cases << " equivalent inputs, both lexer modes\n";
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
