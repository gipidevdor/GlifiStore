// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace glifistore::detail {

/// A bound member name owns Unicode scalars. An index counts array elements from zero.
using JsonPathStep = std::variant<std::u32string, std::size_t>;
using JsonPath = std::vector<JsonPathStep>;

/// Compile a literal strict path once during statement binding.
[[nodiscard]] Result<JsonPath> bind_json_path(std::string_view path);

enum class JsonShape { invalid, scalar, array, object };

struct JsonInspection {
    JsonShape shape = JsonShape::invalid;
    bool exists = false;
};

/// Inspect one complete UTF-8 document with an already admitted byte extent.
[[nodiscard]] Result<JsonInspection> inspect_json(std::string_view document,
                                                  std::span<const JsonPathStep> path);

} // namespace glifistore::detail
