// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/sql/ast.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Row;
using glifistore::Value;
namespace sql = glifistore::sql;

[[noreturn]] void fail(const char* message, ErrorCode code) {
    throw Error{code, message};
}

#include "comparators.inc"

struct Outcome {
    bool ordered;
    bool limit;
    std::size_t budget;

    bool operator==(const Outcome&) const = default;
};

Outcome compare_with_budget(bool (*test)(const Row&, const Row&, std::span<const BoundSortKey>, std::size_t&),
                            const Row& left, const Row& right, const std::array<BoundSortKey, 2>& keys,
                            std::size_t budget) {
    try {
        const auto ordered = test(left, right, keys, budget);
        return {ordered, false, budget};
    } catch (const Error& error) {
        if (error.code != ErrorCode::limit ||
            error.message != "statement exceeds 10 million execution steps") {
            throw std::runtime_error("unexpected diagnostic");
        }
        return {false, true, budget};
    }
}

int main() {
    const auto early = glifistore::Date::parse("1900-01-01");
    const auto late = glifistore::Date::parse("2024-12-31");
    if (!early || !late) {
        throw std::runtime_error("date fixture does not parse");
    }
    const std::vector<Value> values{Value{},
                                    std::int64_t{0},
                                    std::numeric_limits<std::int64_t>::min(),
                                    std::numeric_limits<std::int64_t>::max(),
                                    -0.0,
                                    0.1,
                                    0x1p63,
                                    std::int64_t{9007199254740993},
                                    0x1p53,
                                    false,
                                    true,
                                    std::string{},
                                    std::string(65, 'a'),
                                    std::string(127, 'b'),
                                    std::string("abc\0term", 8),
                                    *early,
                                    *late};
    constexpr std::array<std::size_t, 6> budgets{0, 1, 2, 3, 5, 50};
    std::size_t cases = 0;
    for (std::size_t left = 0; left != values.size(); ++left) {
        for (std::size_t right = 0; right != values.size(); ++right) {
            const Row lhs{{values[left], values[(left + 11) % values.size()]}};
            const Row rhs{{values[right], values[(right + 12) % values.size()]}};
            for (std::uint8_t flags = 0; flags < 16; ++flags) {
                const std::array keys{BoundSortKey{0, (flags & 1U) != 0, (flags & 2U) != 0},
                                      BoundSortKey{1, (flags & 4U) != 0, (flags & 8U) != 0}};
                for (const auto budget : budgets) {
                    const auto prior = compare_with_budget(before_prior, lhs, rhs, keys, budget);
                    const auto current = compare_with_budget(before_candidate, lhs, rhs, keys, budget);
                    if (prior != current) {
                        throw std::runtime_error("comparison changed order, diagnostic, or remaining work");
                    }
                    ++cases;
                }
            }
        }
    }
    std::cout
        << cases
        << " pairs and option/budget combinations preserve order, limit diagnostics and remaining work\n";
}
