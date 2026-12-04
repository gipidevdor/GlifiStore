// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t kMaximumInputBytes = 4096;

/// Throws when the catalog codec violates a checked fuzz invariant.
void require(bool condition) {
    if (!condition) {
        throw std::logic_error("catalog decoder fuzz invariant violated");
    }
}

/// Encodes a reusable seed with typed cells in both base and delta layouts.
const std::vector<std::byte>& valid_seed() {
    static const auto seed = [] {
        using namespace glifistore;
        detail::CatalogState state;
        state.generation = 7;
        detail::Table table;
        table.columns = {{"id", SqlType::bigint, true, false, 0},
                         {"text", SqlType::text, false, true, 32},
                         {"amount", SqlType::real, false, true, 0},
                         {"enabled", SqlType::boolean, false, true, 0}};
        auto base = std::make_shared<detail::ColumnSegment>();
        base->row_count = 1;
        base->columns = {{std::int64_t{1}}, {std::string{"base"}}, {1.25}, {true}};
        table.base = std::move(base);
        table.delta.push_back(Row{{std::int64_t{2}, std::monostate{}, -2.5, false}});
        state.tables.emplace("seed", std::move(table));
        auto encoded = detail::encode_catalog(state);
        require(encoded.has_value());
        return std::move(*encoded);
    }();
    return seed;
}

/// Checks decode determinism, canonical re-encoding and exact restored rows.
void inspect(std::span<const std::byte> input) {
    const auto first = glifistore::detail::decode_catalog(input);
    const auto second = glifistore::detail::decode_catalog(input);
    require(first.has_value() == second.has_value());
    if (!first) {
        require(first.error().code == second.error().code &&
                first.error().message == second.error().message &&
                first.error().offset == second.error().offset);
        return;
    }
    const auto canonical = glifistore::detail::encode_catalog(*first);
    require(canonical.has_value());
    const auto roundtrip = glifistore::detail::decode_catalog(*canonical);
    require(roundtrip && roundtrip->generation == first->generation &&
            roundtrip->tables.size() == first->tables.size());
    const auto repeated = glifistore::detail::encode_catalog(*roundtrip);
    require(repeated && *repeated == *canonical);
    // Re-encoding may sort originally unordered table names; require canonical
    // stability rather than incorrectly requiring equality to the untrusted input.
    auto right = roundtrip->tables.begin();
    for (const auto& [name, table] : first->tables) {
        require(right != roundtrip->tables.end() && right->first == name &&
                right->second.storage == table.storage &&
                right->second.columns.size() == table.columns.size());
        for (std::size_t index = 0; index < table.columns.size(); ++index) {
            const auto& before = table.columns[index];
            const auto& after = right->second.columns[index];
            require(before.name == after.name && before.type == after.type &&
                    before.primary_key == after.primary_key && before.nullable == after.nullable &&
                    before.max_length == after.max_length);
        }
        require(static_cast<bool>(table.base) == static_cast<bool>(right->second.base) &&
                table.delta.size() == right->second.delta.size());
        if (table.base) {
            require(table.base->row_count == right->second.base->row_count);
        }
        const auto original_rows = glifistore::detail::materialize(table);
        const auto restored_rows = glifistore::detail::materialize(right->second);
        require(original_rows.size() == restored_rows.size());
        for (std::size_t index = 0; index < original_rows.size(); ++index) {
            require(original_rows[index].values == restored_rows[index].values);
        }
        ++right;
    }
}

} // namespace

// Compiler-provided libFuzzer entry point. Raw payloads and byte patches of a
// small valid mixed base/delta catalog reach both header and value validation.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    if (size > kMaximumInputBytes) {
        return 0;
    }
    inspect(std::as_bytes(std::span(data, size)));
    auto patched = valid_seed();
    for (std::size_t index = 0; index + 1 < size; index += 2) {
        const auto offset = static_cast<std::size_t>(data[index]) % patched.size();
        patched[offset] = static_cast<std::byte>(data[index + 1]);
    }
    if (size != 0 && (data[0] & 1U) != 0) {
        patched.resize(static_cast<std::size_t>(data[0]) % patched.size());
    }
    inspect(patched);
    return 0;
}
