// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/core/codec.hpp"
#include "storage/paged/wire.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace glifistore::storage::paged::wire_fields {

/// Read a little-endian integer from a field whose offset and width were admitted by its role.
template <core::UnsignedInteger T>
[[nodiscard]] T get(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return core::read_le<T>(bytes.subspan(offset).first<sizeof(T)>());
}

/// Write the exact little-endian width into an admitted field of the private wire body.
template <core::UnsignedInteger T>
void put(std::span<std::byte> bytes, std::size_t offset, T value) noexcept {
    core::write_le<T>(bytes.subspan(offset).first<sizeof(T)>(), value);
}

/// Write a field at the beginning of its admitted subspan.
template <core::UnsignedInteger T> void put(std::span<std::byte> field, T value) noexcept {
    put(field, 0, value);
}

/// Decode the two adjacent coordinates of an admitted page reference.
[[nodiscard]] inline PageRef get_ref(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return {get<std::uint64_t>(bytes, offset), get<std::uint64_t>(bytes, offset + sizeof(std::uint64_t))};
}

/// Encode both coordinates of a qualified reference into its admitted span.
inline void put_ref(std::span<std::byte> bytes, std::size_t offset, PageRef ref) noexcept {
    put(bytes, offset, ref.id);
    put(bytes, offset + sizeof(ref.id), ref.birth);
}

/// Require a nonzero page, database identity and table ID before admitting a table-owned body.
[[nodiscard]] inline bool valid_table_owner(PageRef page, Identity identity, std::uint64_t table) noexcept {
    return page.id > 0 && page.id <= kMaxPageId && page.birth > 0 && identity != Identity{} && table > 0;
}

} // namespace glifistore::storage::paged::wire_fields
