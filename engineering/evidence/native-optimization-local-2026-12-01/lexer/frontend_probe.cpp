#include "glifistore/sql/lexer.hpp"
#include "glifistore/sql/parser.hpp"

#include <charconv>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace sql = glifistore::sql;
using Clock = std::chrono::steady_clock;

namespace {

std::string fixture(std::string_view workload) {
    if (workload == "update") {
        return "UPDATE samples SET value = ? WHERE id = ?";
    }
    if (workload == "predicates") {
        return "SELECT id, (score * ? + ?) FROM samples WHERE id <= ? "
               "AND (score >= ? OR value <> ?) AND amount != 2";
    }
    if (workload == "comments") {
        return "-- checked point\n UPDATE /* table */ samples SET value = ? -- bind value\n"
               " WHERE id = ? /* finish */";
    }
    if (workload == "batch") {
        std::string insert = "INSERT INTO samples VALUES (?, ?)";
        for (std::size_t index = 1; index < 128; ++index) {
            insert += ", (?, ?)";
        }
        return insert;
    }
    throw std::runtime_error("invalid frontend workload");
}

std::size_t operation(std::string_view phase, std::string_view text) {
    if (phase == "tokens") {
        const auto result = sql::tokenize(text);
        if (!result) {
            throw std::runtime_error(result.error().message);
        }
        return result->size();
    }
    if (phase == "parse") {
        const auto result = sql::parse(text);
        if (!result) {
            throw std::runtime_error(result.error().message);
        }
        return result->index() + 1;
    }
    throw std::runtime_error("invalid frontend phase");
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 4) {
        return 2;
    }
    const std::string_view phase = argv[1];
    const std::string_view workload = argv[2];
    const std::string_view count = argv[3];
    std::size_t iterations = 0;
    const auto parsed = std::from_chars(count.data(), count.data() + count.size(), iterations);
    if (parsed.ec != std::errc{} || parsed.ptr != count.end() || iterations == 0) {
        return 2;
    }

    const auto text = fixture(workload);
    std::size_t checksum = 0;
    for (std::size_t index = 0; index < iterations / 16; ++index) {
        checksum += operation(phase, text);
    }
    const auto start = Clock::now();
    for (std::size_t index = 0; index < iterations; ++index) {
        checksum += operation(phase, text);
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    std::cout << phase << ',' << workload << ',' << iterations << ',' << elapsed.count() << ',' << checksum
              << '\n';
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
