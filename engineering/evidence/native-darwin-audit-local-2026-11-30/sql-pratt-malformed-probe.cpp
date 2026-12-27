#include "glifistore/sql/parser.hpp"

#include <chrono>
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <string>

int main() {
    try {
        std::string input = "INSERT INTO records VALUES (";
        input.append(127, '+');
        input += "1 ";
        const auto offset = input.size();
        input += '"';
        input.append(256 * 1024, 'x');
        input += '"';
        const auto check = [&] {
            const auto outcome = glifistore::sql::parse(input);
            if (outcome || outcome.error().code != glifistore::ErrorCode::syntax ||
                outcome.error().offset != offset || outcome.error().message != "expected ')'") {
                throw std::runtime_error("unexpected Pratt diagnostic");
            }
        };
        check();
        constexpr std::size_t kIterations = 40;
        const auto start = std::chrono::steady_clock::now();
        for (std::size_t iteration = 0; iteration < kIterations; ++iteration) {
            check();
        }
        const auto elapsed = std::chrono::steady_clock::now() - start;
        std::cout << "nonoperator," << input.size() << ',' << kIterations << ','
                  << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << '\n';
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
