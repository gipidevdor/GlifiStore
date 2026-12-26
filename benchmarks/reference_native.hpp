// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/database.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

namespace glifistore::bench {

/// Present the same checked operations to the fixture through the public GlifiStore API.
class Native {
  public:
    [[nodiscard]] static Result<Native> open(std::string_view path, bool paged_consolidation,
                                             bool one_worker) {
        auto database = Database::open(
            path, {.max_workers = one_worker ? 1U : 0U, .enable_paged_consolidation = paged_consolidation});
        if (!database) {
            return std::unexpected(std::move(database.error()));
        }
        return Native{std::move(*database)};
    }

    [[nodiscard]] Result<void> begin() {
        auto transaction = database_.begin_transaction();
        if (!transaction) {
            return std::unexpected(std::move(transaction.error()));
        }
        transaction_.emplace(std::move(*transaction));
        return {};
    }

    [[nodiscard]] Result<void> commit() {
        auto result = transaction_->commit();
        transaction_.reset();
        return result;
    }

    [[nodiscard]] Result<void> rollback() {
        transaction_->rollback();
        transaction_.reset();
        return {};
    }

    [[nodiscard]] Result<void> consolidate() {
        return database_.consolidate();
    }

    [[nodiscard]] Result<void> checkpoint() {
        return database_.checkpoint();
    }

    [[nodiscard]] Result<void> execute(std::string_view sql, std::span<const Value> args = {}) {
        auto result = transaction_ ? transaction_->execute(sql, args) : database_.execute(sql, args);
        if (!result) {
            return std::unexpected(std::move(result.error()));
        }
        changed_rows_ = result->affected_rows;
        return {};
    }

    std::uint64_t changes() const noexcept {
        return changed_rows_;
    }

    [[nodiscard]] Result<QueryResult> query(std::string_view sql, std::span<const Value> args = {}) {
        return transaction_ ? transaction_->query(sql, args) : database_.query(sql, args);
    }

  private:
    explicit Native(Database database) : database_(std::move(database)) {}

    Database database_;
    std::optional<Transaction> transaction_;
    std::uint64_t changed_rows_ = 0;
};

template <class Engine> [[nodiscard]] Result<void> begin(Engine& owner) {
    if constexpr (std::is_same_v<Engine, Native>) {
        return owner.begin();
    } else {
        return owner.execute("BEGIN");
    }
}

template <class Engine> [[nodiscard]] Result<void> commit(Engine& owner) {
    if constexpr (std::is_same_v<Engine, Native>) {
        return owner.commit();
    } else {
        return owner.execute("COMMIT");
    }
}

template <class Engine> [[nodiscard]] Result<void> rollback(Engine& owner) {
    if constexpr (std::is_same_v<Engine, Native>) {
        return owner.rollback();
    } else {
        return owner.execute("ROLLBACK");
    }
}

} // namespace glifistore::bench
