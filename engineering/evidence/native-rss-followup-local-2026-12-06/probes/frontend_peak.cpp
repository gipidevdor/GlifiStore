// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/sql/parser.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <chrono>
#include <cstddef>
#include <iostream>
#include <string>
#include <string_view>
#include <variant>

namespace {
using Clock = std::chrono::steady_clock;
using glifistore::sql::Expression;
constexpr std::size_t kLargeRows = 8'000;

/// Construct 64,003 tokens with one parameter node per row, staying inside both
/// caps.
std::string insert_fixture() {
    std::string input = "INSERT INTO records VALUES (((?)))";
    for (std::size_t index = 1; index < kLargeRows; ++index) {
        input += ",(((?)))";
    }
    return input;
}

/// Match the complete positional-marker sequence or the SELECT control's
/// expression shape.
bool matches(const glifistore::sql::Statement& statement, bool large) {
    if (!large) {
        const auto* select = std::get_if<glifistore::sql::Select>(&statement);
        return select && select->table == "records" && select->projections.size() == 1 &&
               select->projections.front()->name == "id" && select->where && select->where->name == "=" &&
               select->where->children.size() == 2 && select->where->children[0]->name == "id" &&
               select->where->children[1]->kind == Expression::Kind::parameter &&
               select->where->children[1]->parameter_index == 0;
    }
    const auto* insert = std::get_if<glifistore::sql::Insert>(&statement);
    if (!insert || insert->table != "records" || insert->rows.size() != kLargeRows) {
        return false;
    }
    for (std::size_t index = 0; index < kLargeRows; ++index) {
        const auto& row = insert->rows[index];
        if (row.size() != 1 || row.front()->kind != Expression::Kind::parameter ||
            row.front()->parameter_index != index) {
            return false;
        }
    }
    return true;
}
} // namespace

/// Check a fresh parse, report its peak RSS and time repetitions with identical
/// ownership.
int main(int argc, const char* const* argv) {
    if (argc != 2) {
        return 2;
    }
    const std::string_view mode = argv[1];
    if (mode != "short" && mode != "large" && mode != "late_invalid") {
        return 2;
    }
    const bool large = mode != "short";
    const bool rejects = mode == "late_invalid";
    auto input = large ? insert_fixture() : std::string("SELECT id FROM records WHERE id = ?");
    const auto diagnostic_offset = input.size() + 1;
    if (rejects) {
        input += " unexpected";
    }
    const auto accepts = [&](const auto& result) {
        return rejects ? !result && result.error().code == glifistore::ErrorCode::syntax &&
                             result.error().offset == diagnostic_offset &&
                             result.error().message == "only one SQL statement is accepted; unexpected "
                                                       "trailing token"
                       : result.has_value();
    };
    {
        const auto verified = glifistore::sql::parse(input);
        if (!accepts(verified) || (verified && !matches(*verified, large))) {
            if (!verified) {
                std::cerr << verified.error().message << '\n';
            }
            return 1;
        }
    }
    const auto memory = glifistore::platform::benchmark_resident_memory();
    if (!memory) {
        return 1;
    }
    const std::size_t iterations = large ? 24 : 12'000;
    const auto start = Clock::now();
    for (std::size_t iteration = 0; iteration < iterations; ++iteration) {
        if (!accepts(glifistore::sql::parse(input))) {
            return 1;
        }
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    std::cout << mode << ',' << input.size() << ',' << iterations << ',' << elapsed.count() << ','
              << memory->peak_bytes << '\n';
    return 0;
}
