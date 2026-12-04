// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace glifistore::platform {

/// Whether non-branchless Row and compact record sorts share the reviewed comparison sequence.
[[nodiscard]] bool has_qualified_row_sort() noexcept;

/// Exact work for an increasing Row range with a single BIGINT comparator.
/// An unavailable count leaves the ordinary sort in charge.
[[nodiscard]] std::optional<std::size_t> ascending_row_sort_work(std::uint32_t count) noexcept;

} // namespace glifistore::platform
