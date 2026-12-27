// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/sql/ast.hpp"
#include "glifistore/types.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace glifistore::detail {

struct Table;

struct MemoryPointCell {
    std::size_t column{};
    Value value{};
};

struct MemoryPointUpdate {
    std::optional<std::size_t> row;
    std::variant<MemoryPointCell, std::vector<MemoryPointCell>> replacements;
    std::size_t replaced_bytes{};
    std::size_t replacement_bytes{};

    /// Borrow the row's replacements through one view over inline or vector storage.
    [[nodiscard]] std::span<MemoryPointCell> edits() noexcept {
        if (!row) {
            return {};
        }
        if (auto* cell = std::get_if<MemoryPointCell>(&replacements)) {
            return {cell, 1};
        }
        return std::get<std::vector<MemoryPointCell>>(replacements);
    }
};

/// A disengaged result requests ordinary execution. An engaged plan without a row is an exact miss.
/// The caller retains the validated table and installs an edit only while its returned ordinal is current.
[[nodiscard]] Result<std::optional<MemoryPointUpdate>>
prepare_memory_point(const Table& table, const sql::Update& statement, std::span<const Value> parameters);

} // namespace glifistore::detail
