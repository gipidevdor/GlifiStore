// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"
#include "storage/paged/row_values.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace glifistore::vfs::detail {
class NativeFile;
}

namespace glifistore::detail {

/// A checked row or its borrowed, complete canonical BIGINT cell stream.
/// The byte span expires on the next operation on its spool owner.
struct PagedPrivateRow {
    std::uint64_t id;
    std::variant<Row, storage::paged::CheckedInlineBigintStream> cells;

    [[nodiscard]] std::size_t width() const noexcept {
        if (const auto* row = std::get_if<Row>(&cells)) {
            return row->values.size();
        }
        return std::get<storage::paged::CheckedInlineBigintStream>(cells).size();
    }
};

/// Synchronous, unpublished row storage with offsets valid only on its owning descriptor.
class PagedRowSpool {
  public:
    static constexpr std::size_t kRecordOverhead = 3 * sizeof(std::uint32_t);
    static constexpr std::size_t kIdentityBytes = sizeof(std::uint64_t);

    enum class IdentityMode { values_only, row_id };
    enum class TransferMode { direct, windowed };

    [[nodiscard]] static Result<PagedRowSpool> open(std::uint64_t byte_limit,
                                                    IdentityMode identity = IdentityMode::values_only,
                                                    TransferMode transfer = TransferMode::direct);

    ~PagedRowSpool();
    PagedRowSpool(PagedRowSpool&& other) noexcept;
    PagedRowSpool& operator=(PagedRowSpool&&) = delete;
    PagedRowSpool(const PagedRowSpool&) = delete;
    PagedRowSpool& operator=(const PagedRowSpool&) = delete;

    [[nodiscard]] Result<std::uint64_t> append(const Row& row, std::uint64_t row_id = 0);
    /// Encode complete checked signed lanes or copy a checked canonical cell stream.
    [[nodiscard]] Result<std::uint64_t> append_bigints(std::span<const std::int64_t> values,
                                                       std::uint64_t row_id);
    [[nodiscard]] Result<std::uint64_t> append_bigints(storage::paged::CheckedInlineBigintStream values,
                                                       std::uint64_t row_id);
    /// Decode one whole frame and advance an optional sequential reader only on success.
    [[nodiscard]] Result<Row> read(std::uint64_t offset, std::uint64_t* successor = nullptr,
                                   std::uint64_t* row_id = nullptr);
    /// Lend a fully checked signed cell stream until the next spool operation, or decode the row.
    [[nodiscard]] Result<PagedPrivateRow> read_bigint_stream(std::uint64_t offset, std::size_t width);

  private:
    friend class PagedTableBuffer;
    struct Windows;

    struct CheckedFrame {
        std::uint32_t degree;
        std::uint32_t body_size;
        std::span<const std::byte> body;
    };

    [[nodiscard]] std::uint64_t extent() const noexcept {
        return extent_;
    }

    /// Keep physical suffix bytes private for overwrite by a later append.
    void restore_extent(std::uint64_t extent) noexcept;

    PagedRowSpool(std::unique_ptr<vfs::detail::NativeFile> file, std::uint64_t byte_limit,
                  IdentityMode identity, std::unique_ptr<Windows> windows) noexcept;

    [[nodiscard]] Result<std::uint64_t> append_body_limit(std::size_t degree, std::uint64_t row_id) const;
    [[nodiscard]] std::span<std::byte> prepare_frame(std::size_t degree, std::size_t body_size,
                                                     std::uint64_t row_id);
    [[nodiscard]] Result<std::uint64_t> finish_frame();
    template <typename Cells>
        requires(std::same_as<Cells, std::span<const std::int64_t>> ||
                 std::same_as<Cells, storage::paged::CheckedInlineBigintStream>)
    [[nodiscard]] Result<std::uint64_t> append_bigint_cells(Cells values, std::uint64_t row_id);

    [[nodiscard]] Result<void> write_frame(std::span<const std::byte> bytes);
    [[nodiscard]] Result<void> read_bytes(std::uint64_t offset, std::span<std::byte> destination);
    [[nodiscard]] Result<CheckedFrame> read_frame(std::uint64_t offset);
    [[nodiscard]] std::optional<std::uint64_t>
    decode_identity(std::span<const std::byte>& bytes) const noexcept;
    [[nodiscard]] Result<Row> decode_frame(CheckedFrame frame, std::uint64_t& id) const;

    std::unique_ptr<vfs::detail::NativeFile> file_;
    std::unique_ptr<Windows> windows_;
    const std::uint64_t byte_limit_;
    const IdentityMode identity_;
    std::uint64_t extent_ = 0;
    std::vector<std::byte> bytes_;
};

} // namespace glifistore::detail
