// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "storage/paged/overflow.hpp"
#include "storage/paged/rows.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace glifistore::storage::paged {

inline constexpr std::size_t kInlineTextBytes = 1024;
inline constexpr std::size_t kMaxRowValueTextBytes = 1024 * 1024;
inline constexpr std::size_t kMaxRowValueColumns = 10000;
inline constexpr std::size_t kMaxRowValueStreamBytes = kMaxRowValueColumns * (5 + kInlineTextBytes);
inline constexpr std::size_t kMaxInlineRowValueStreamBytes = kMaxInlineRowBytes - 8;
inline constexpr auto kRowValueStreamOwnerColumn = std::uint32_t{0xFFFFFFFF};
static_assert(kMaxRowValueStreamBytes <= kMaxOverflowBytes);

struct RowValueOverflow {
    std::uint32_t column;
    PageRef index;
};

struct EncodedRowValues {
    std::vector<std::byte> record;
    // Empty when the entire typed stream is inline.
    std::vector<std::byte> external_stream;
};

/// Exact encoded stream bytes, used for planning overflow addresses.
[[nodiscard]] Result<std::size_t> measure_row_value_stream(std::span<const Value> values,
                                                           std::span<const Column> schema,
                                                           std::size_t byte_budget);

/// The plan supplies one index per large TEXT and an index for the whole stream when needed.
/// TEXT refs are in column order. All refs belong to the same admitted commit plan.
[[nodiscard]] Result<EncodedRowValues> encode_row_values(std::span<const Value> values,
                                                         std::span<const Column> schema, PageRef row_page,
                                                         std::span<const RowValueOverflow> overflow,
                                                         std::optional<PageRef> stream_index,
                                                         std::size_t byte_budget);

/// Fills the exact output from the same checked snapshot. The buffer is private on any failure.
using RowValueOverflowReader = std::function<Result<void>(PageRef, OverflowOwner, std::span<std::byte>)>;

/// The caller binds the containing row witness before invoking this decoder.
/// The byte budget charges encoded stream bytes and all decoded TEXT bytes.
[[nodiscard]] Result<Row> decode_row_values(std::span<const std::byte> record, std::span<const Column> schema,
                                            PageRef row_page, std::uint64_t table, std::uint64_t row,
                                            std::size_t byte_budget, const RowValueOverflowReader& reader);

} // namespace glifistore::storage::paged
