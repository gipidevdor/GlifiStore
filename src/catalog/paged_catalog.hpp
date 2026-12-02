// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/state.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace glifistore::detail {

inline constexpr std::size_t kMaxPagedCatalogRecordPages = 8;

struct EncodedPagedCatalog {
    std::vector<std::byte> payload;
    std::uint64_t root;
};

/// Distinguishes the paged catalog magic even if the rest of the payload is truncated.
[[nodiscard]] bool is_paged_catalog(std::span<const std::byte> payload) noexcept;

/// An empty result requests the ordinary catalog writer for a shape or extent outside this mode.
[[nodiscard]] Result<std::optional<EncodedPagedCatalog>> encode_paged_catalog(const CatalogState& state);

/// Validates all bindings, then returns the owning catalog for this payload's generation.
[[nodiscard]] Result<CatalogState> decode_paged_catalog(std::span<const std::byte> payload);

/// Advances both generation fields in one private metadata page image after checking its descriptor.
[[nodiscard]] Result<void> advance_paged_catalog_generation(std::span<std::byte> header,
                                                            std::uint64_t expected, std::uint64_t next,
                                                            std::uint64_t root);

} // namespace glifistore::detail
