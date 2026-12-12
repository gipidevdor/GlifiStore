// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/column/bigint_column_block.hpp"
#include "storage/paged/wire.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace glifistore::storage::paged {

struct BigintColumnPageBinding {
    std::uint64_t table;
    std::uint64_t schema_version;
    std::uint64_t segment;
    std::uint64_t first_ordinal;
    std::uint32_t column;
    std::uint16_t rows;
    bool nullable;
};

/// Stage only this column block. The caller validates coverage and publication.
[[nodiscard]] Result<PageImage> encode_bigint_column_page(PageRef ref, Identity identity,
                                                          const BigintColumnPageBinding& binding,
                                                          ColumnVector<const std::int64_t> input);

/// Bind the V3 page before opening its canonical BIGINT block. The view borrows the page.
[[nodiscard]] Result<detail::BigintColumnBlockView>
open_bigint_column_page(std::span<const std::byte> page, const Anchor& anchor, PageRef ref,
                        const BigintColumnPageBinding& binding);

} // namespace glifistore::storage::paged
