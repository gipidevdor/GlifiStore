// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace glifistore::storage::detail {

/// Ordered Castagnoli checksum with the selected storage backend. Calls borrow bytes only for update.
class StorageCrc32c {
  public:
    void update(std::span<const std::byte> bytes) noexcept;

    /// Return the complement of the accumulated reflected remainder.
    [[nodiscard]] std::uint32_t checksum() const noexcept {
        return ~state_;
    }

  private:
    std::uint32_t state_ = ~std::uint32_t{0};
};

[[nodiscard]] std::uint32_t storage_crc32c(std::span<const std::byte> bytes) noexcept;
[[nodiscard]] Result<std::uint32_t> storage_crc32c_zeroed(std::span<const std::byte> bytes,
                                                          std::size_t offset, std::size_t count);
/// Raw CRC of the bytewise difference. Both borrowed spans must have equal size.
[[nodiscard]] std::uint32_t storage_crc32c_difference(std::span<const std::byte> before,
                                                      std::span<const std::byte> after) noexcept;
/// Advance an uncomplemented reflected remainder through count logical zero bytes.
[[nodiscard]] std::uint32_t storage_crc32c_advance_zeroes(std::uint32_t state, std::size_t count) noexcept;
[[nodiscard]] bool padding_is_zero(std::span<const std::byte> bytes) noexcept;

} // namespace glifistore::storage::detail
