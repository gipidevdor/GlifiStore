// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace glifistore;
using namespace glifistore::detail;

/// Compare every removal with an independently rebuilt survivor lookup.
void verify(const std::vector<Value>& keys, SqlType type) {
    Table before;
    before.columns = std::vector{Column{.name = "id", .type = type, .primary_key = true, .nullable = false}};
    for (const auto& key : keys) {
        before.delta.push_back(Row{{key}});
    }
    before.memory_primary_key = build_memory_primary_key(before, 0, std::ranges::is_sorted(keys)).value();
    const auto original_order = before.memory_primary_key->order;
    for (std::size_t removed = 0; removed < keys.size(); ++removed) {
        const auto prepared = prepare_primary_key_after_delete(before, removed).value();
        Table after;
        after.columns = before.columns;
        for (std::size_t ordinal = 0; ordinal < keys.size(); ++ordinal) {
            if (ordinal != removed) {
                after.delta.push_back(Row{{keys[ordinal]}});
            }
        }
        after.memory_primary_key = prepared;
        for (std::size_t ordinal = 0; ordinal < keys.size(); ++ordinal) {
            auto probe = probe_memory_primary_key(after, keys[ordinal]);
            if (!probe.admitted ||
                (ordinal == removed ? probe.row.has_value() : probe.row != ordinal - (ordinal > removed))) {
                throw std::runtime_error("successor ordinal differs from physical survivor");
            }
            probe = probe_memory_primary_key(before, keys[ordinal]);
            if (!probe.admitted || probe.row != ordinal ||
                before.memory_primary_key->order != original_order) {
                throw std::runtime_error("original lookup changed during preparation");
            }
        }
    }
    const auto bad_row = prepare_primary_key_after_delete(before, keys.size());
    if (bad_row || bad_row.error().code != ErrorCode::invalid_argument) {
        throw std::runtime_error("out-of-range deletion accepted");
    }
}

} // namespace

/// Exercise dense and sparse boundaries together with indirect BIGINT and TEXT owner order.
int main() {
    verify({INT64_MIN, INT64_MIN + 1, INT64_MAX - 1, INT64_MAX}, SqlType::bigint);
    std::mt19937 generator(11734);
    for (std::size_t size = 0; size <= 65; ++size) {
        std::vector<Value> integers;
        std::vector<Value> text;
        for (auto index = std::int64_t{}; index < static_cast<std::int64_t>(size); ++index) {
            integers.emplace_back(index - 30);
            text.emplace_back("key " + std::to_string(index));
        }
        verify(integers, SqlType::bigint);
        std::ranges::shuffle(integers, generator);
        verify(integers, SqlType::bigint);
        std::ranges::shuffle(text, generator);
        verify(text, SqlType::text);
    }
}
