#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace glifistore::storage::detail {

[[nodiscard]] std::uint32_t snapshot_crc32c(std::span<const std::byte> bytes) noexcept;
[[nodiscard]] Result<std::uint32_t> snapshot_crc32c_zeroed(std::span<const std::byte> bytes,
                                                           std::size_t offset, std::size_t count);

} // namespace glifistore::storage::detail
