// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <map>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
using Cell = std::int64_t;
using Trace = std::vector<std::pair<Cell, Cell>>;

/// Record the exact charged comparator operands for both nontransparent map insertion routes.
[[nodiscard]] std::size_t verify(std::span<const Cell> cells) {
    Trace ordinal_trace;
    Trace signed_trace;
    const auto ordinal_less = [&](std::size_t left, std::size_t right) {
        ordinal_trace.emplace_back(cells[left], cells[right]);
        return cells[left] < cells[right];
    };
    const auto signed_less = [&](Cell left, Cell right) {
        signed_trace.emplace_back(left, right);
        return left < right;
    };
    std::map<std::size_t, std::vector<std::size_t>, decltype(ordinal_less)> ordinals(ordinal_less);
    std::map<Cell, std::vector<std::size_t>, decltype(signed_less)> signed_keys(signed_less);
    std::size_t comparisons = 0;
    for (std::size_t row = 0; row < cells.size(); ++row) {
        const auto key = cells[row];
        ordinals[row].push_back(row);
        signed_keys[key].push_back(row);
        if (ordinal_trace != signed_trace) {
            throw std::runtime_error("charged operand order differs");
        }
        comparisons += ordinal_trace.size();
        ordinal_trace.clear();
        signed_trace.clear();
    }
    if (ordinals.size() != signed_keys.size()) {
        throw std::runtime_error("group cardinality differs");
    }
    auto signed_group = signed_keys.begin();
    for (const auto& [ordinal, members] : ordinals) {
        if (cells[ordinal] != signed_group->first || members != signed_group->second) {
            throw std::runtime_error("ordered group membership differs");
        }
        ++signed_group;
    }
    return comparisons;
}
} // namespace

int main() try {
    constexpr auto minimum = std::numeric_limits<Cell>::min();
    constexpr auto maximum = std::numeric_limits<Cell>::max();
    std::array<Cell, 8> permutation{minimum, -3, -1, 0, 1, 7, 45, maximum};
    std::size_t cases = 0;
    std::size_t comparisons = 0;
    do {
        comparisons += verify(permutation);
        ++cases;
    } while (std::ranges::next_permutation(permutation).found);
    std::array<Cell, 8> repeated{minimum, minimum, -1, 0, 0, 0, maximum, maximum};
    do {
        comparisons += verify(repeated);
        ++cases;
    } while (std::ranges::next_permutation(repeated).found);

    std::vector<Cell> many(32'768);
    for (std::size_t row = 0; row < many.size(); ++row) {
        many[row] = static_cast<Cell>(row) - 16'384;
    }
    comparisons += verify(many);
    std::ranges::reverse(many);
    comparisons += verify(many);
    for (std::size_t row = 0; row < many.size(); ++row) {
        many[row] = (static_cast<Cell>(row) * 131) % 257 - 128;
    }
    comparisons += verify(many);
    std::ranges::fill(many, maximum);
    comparisons += verify(many);
    std::cout << cases + 4 << " cases; " << comparisons << " identical charged comparisons\n";
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
