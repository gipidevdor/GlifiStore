// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace glifistore::detail {

inline constexpr std::size_t kMaxColumns = 10000;

class TableColumns {
  public:
    TableColumns& operator=(std::vector<Column> columns) {
        if (columns.empty()) {
            owner_.reset();
        } else {
            owner_ = std::make_shared<const Schema>(std::move(columns));
        }
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return view().size();
    }

    [[nodiscard]] bool empty() const noexcept {
        return view().empty();
    }

    [[nodiscard]] const Column& operator[](std::size_t index) const noexcept {
        return view()[index];
    }

    [[nodiscard]] auto begin() const noexcept {
        return view().begin();
    }

    [[nodiscard]] auto end() const noexcept {
        return view().end();
    }

    [[nodiscard]] std::optional<std::size_t> find_ordinal(std::string_view name) const noexcept {
        const auto columns = view();
        if (owner_ && owner_->ordered_names) {
            const auto ordered = std::span<const NameOrdinal>{owner_->ordered_names.get(), columns.size()};
            const auto name_at = [columns](NameOrdinal ordinal) -> std::string_view {
                return columns[ordinal].name;
            };
            const auto found = std::ranges::lower_bound(ordered, name, {}, name_at);
            if (found != ordered.end() && name_at(*found) == name) {
                return *found;
            }
        } else if (const auto found = std::ranges::find(columns, name, &Column::name);
                   found != columns.end()) {
            return static_cast<std::size_t>(found - columns.begin());
        }
        return std::nullopt;
    }

  private:
    using NameOrdinal = std::uint16_t;
    static_assert(kMaxColumns - 1 <= std::numeric_limits<NameOrdinal>::max());

    struct Schema {
        explicit Schema(std::vector<Column> definitions) : columns(std::move(definitions)) {
            constexpr std::size_t kMinimumIndexedWidth = 257;
            if (columns.size() < kMinimumIndexedWidth || !std::in_range<NameOrdinal>(columns.size() - 1)) {
                return;
            }
            ordered_names = std::make_unique_for_overwrite<NameOrdinal[]>(columns.size());
            const auto ordered = std::span{ordered_names.get(), columns.size()};
            std::iota(ordered.begin(), ordered.end(), NameOrdinal{0});
            std::ranges::sort(ordered, {}, [this](NameOrdinal ordinal) {
                return std::pair{std::string_view{columns[ordinal].name}, ordinal};
            });
        }

        std::vector<Column> columns;
        std::unique_ptr<NameOrdinal[]> ordered_names;
    };

    [[nodiscard]] std::span<const Column> view() const noexcept {
        return owner_ ? std::span<const Column>{owner_->columns} : std::span<const Column>{};
    }

    std::shared_ptr<const Schema> owner_;
};

} // namespace glifistore::detail
