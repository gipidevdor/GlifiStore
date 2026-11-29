#include "glifistore/database.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <type_traits>
#include <variant>

namespace {

void print(const glifistore::Value& value) {
    std::visit(
        [](const auto& item) {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::is_same_v<T, std::monostate>) {
                std::cout << "NULL";
            } else if constexpr (std::is_same_v<T, bool>) {
                std::cout << (item ? "TRUE" : "FALSE");
            } else {
                std::cout << item;
            }
        },
        value);
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 2) {
        std::cerr
            << "usage: glifistore [database.gsdb]\nOne SQL statement per input line; .consolidate, .quit\n";
        return 2;
    }
    auto database = glifistore::Database::open(argc == 2 ? argv[1] : ":memory:");
    if (!database) {
        std::cerr << database.error().message << '\n';
        return 1;
    }
    bool failed = false;
    for (std::string line; std::getline(std::cin, line);) {
        if (line == ".quit") {
            break;
        }
        if (line.empty()) {
            continue;
        }
        if (line == ".consolidate") {
            auto result = database->consolidate();
            if (!result) {
                std::cerr << result.error().message << '\n';
                failed = true;
            }
            continue;
        }
        auto result = database->execute(line);
        if (!result) {
            std::cerr << result.error().message << " at " << result.error().offset << '\n';
            failed = true;
            continue;
        }
        for (const auto& row : *result) {
            for (std::size_t index = 0; index < row.values.size(); ++index) {
                if (index != 0) {
                    std::cout << '\t';
                }
                print(row.values[index]);
            }
            std::cout << '\n';
        }
    }
    return failed ? 1 : 0;
}
