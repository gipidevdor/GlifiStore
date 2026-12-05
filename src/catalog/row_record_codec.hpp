// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace glifistore::detail {

class DeltaRows;

/// Borrow the generic row or box one native row into scratch until the next scratch reuse.
[[nodiscard]] std::span<const Value> borrow_catalog_row(const DeltaRows& rows, std::size_t ordinal,
                                                        std::vector<Value>& scratch);

inline constexpr std::size_t kMaxEncodedRowRecordBytes = 32 * 1024;

/// Encode one positional row as the catalog's canonical delta cells, bounded by max_bytes.
[[nodiscard]] Result<std::vector<std::byte>>
encode_row_record(std::span<const Value> values, std::span<const Column> columns, std::size_t max_bytes);

/// Decode exactly one positional row. Returned cells own their data.
[[nodiscard]] Result<Row> decode_row_record(std::span<const std::byte> encoded,
                                            std::span<const Column> columns);

} // namespace glifistore::detail
