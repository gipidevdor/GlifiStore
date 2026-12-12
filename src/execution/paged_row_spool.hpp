// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace glifistore::vfs::detail {
class NativeFile;
}

namespace glifistore::detail {

/// Synchronous, unpublished row storage with offsets valid only on its owning descriptor.
class PagedRowSpool {
  public:
    static constexpr std::size_t kRecordOverhead = 3 * sizeof(std::uint32_t);

    [[nodiscard]] static Result<PagedRowSpool> open(std::uint64_t byte_limit);

    ~PagedRowSpool();
    PagedRowSpool(PagedRowSpool&& other) noexcept;
    PagedRowSpool& operator=(PagedRowSpool&&) = delete;
    PagedRowSpool(const PagedRowSpool&) = delete;
    PagedRowSpool& operator=(const PagedRowSpool&) = delete;

    [[nodiscard]] Result<std::uint64_t> append(const Row& row);
    /// Decode one whole frame and advance an optional sequential reader only on success.
    [[nodiscard]] Result<Row> read(std::uint64_t offset, std::uint64_t* successor = nullptr);

  private:
    PagedRowSpool(std::unique_ptr<vfs::detail::NativeFile> file, std::uint64_t byte_limit) noexcept;

    std::unique_ptr<vfs::detail::NativeFile> file_;
    const std::uint64_t byte_limit_;
    std::uint64_t extent_ = 0;
    std::vector<std::byte> bytes_;
};

} // namespace glifistore::detail
