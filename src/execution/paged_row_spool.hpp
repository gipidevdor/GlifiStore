// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace glifistore::vfs::detail {
class NativeFile;
}

namespace glifistore::detail {

/// Synchronous, unpublished row storage with offsets valid only on its owning descriptor.
class PagedRowSpool {
  public:
    static constexpr std::size_t kRecordOverhead = 3 * sizeof(std::uint32_t);
    static constexpr std::size_t kIdentityBytes = sizeof(std::uint64_t);

    enum class IdentityMode { values_only, row_id };

    [[nodiscard]] static Result<PagedRowSpool> open(std::uint64_t byte_limit,
                                                    IdentityMode identity = IdentityMode::values_only);

    ~PagedRowSpool();
    PagedRowSpool(PagedRowSpool&& other) noexcept;
    PagedRowSpool& operator=(PagedRowSpool&&) = delete;
    PagedRowSpool(const PagedRowSpool&) = delete;
    PagedRowSpool& operator=(const PagedRowSpool&) = delete;

    [[nodiscard]] Result<std::uint64_t> append(const Row& row, std::uint64_t row_id = 0);
    /// Decode one whole frame and advance an optional sequential reader only on success.
    [[nodiscard]] Result<Row> read(std::uint64_t offset, std::uint64_t* successor = nullptr,
                                   std::uint64_t* row_id = nullptr);

  private:
    friend class PagedTableBuffer;
    struct Windows;

    [[nodiscard]] std::uint64_t extent() const noexcept {
        return extent_;
    }

    /// Keep physical suffix bytes private for overwrite by a later append.
    void restore_extent(std::uint64_t extent) noexcept;

    PagedRowSpool(std::unique_ptr<vfs::detail::NativeFile> file, std::uint64_t byte_limit,
                  IdentityMode identity, std::unique_ptr<Windows> windows) noexcept;

    [[nodiscard]] Result<void> write_frame(std::span<const std::byte> bytes);
    [[nodiscard]] Result<void> read_bytes(std::uint64_t offset, std::span<std::byte> destination);

    std::unique_ptr<vfs::detail::NativeFile> file_;
    std::unique_ptr<Windows> windows_;
    const std::uint64_t byte_limit_;
    const IdentityMode identity_;
    std::uint64_t extent_ = 0;
    std::vector<std::byte> bytes_;
};

} // namespace glifistore::detail
