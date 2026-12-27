// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/sql/ast.hpp"
#include "glifistore/types.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <span>

namespace glifistore::storage::paged {
struct SchemaDefinition;
}

namespace glifistore::detail {

/// Own the checked incoming rows and their exact canonical byte charge.
class PagedInsertRows {
  public:
    PagedInsertRows(PagedInsertRows&&) noexcept;
    PagedInsertRows& operator=(PagedInsertRows&&) noexcept;
    PagedInsertRows(const PagedInsertRows&) = delete;
    PagedInsertRows& operator=(const PagedInsertRows&) = delete;
    ~PagedInsertRows();

    [[nodiscard]] std::size_t encoded_bytes() const noexcept {
        return encoded_bytes_;
    }

    /// Release the first private transfer failure after logical admission has settled.
    [[nodiscard]] std::optional<Error> take_staging_error() noexcept;

    /// Consume one privately staged row after the complete statement has been admitted.
    [[nodiscard]] Result<Row> next();

  private:
    struct State;
    PagedInsertRows(std::unique_ptr<State>, std::size_t, std::optional<Error>) noexcept;

    friend Result<PagedInsertRows> prepare_paged_insert(const storage::paged::SchemaDefinition&, std::size_t,
                                                        const sql::Insert&, std::span<const Value>);

    std::unique_ptr<State> state_;
    std::size_t encoded_bytes_;
    std::optional<Error> staging_error_;
};

/// Evaluate an already parameter-checked keyless append against its checked visible row count.
[[nodiscard]] Result<PagedInsertRows> prepare_paged_insert(const storage::paged::SchemaDefinition& schema,
                                                           std::size_t previous_rows,
                                                           const sql::Insert& statement,
                                                           std::span<const Value> parameters);

} // namespace glifistore::detail
