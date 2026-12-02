// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <cstddef>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace glifistore::detail {

class TableColumns {
  public:
    TableColumns& operator=(std::vector<Column> columns) {
        if (columns.empty()) {
            owner_.reset();
        } else {
            owner_ = std::make_shared<const std::vector<Column>>(std::move(columns));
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

  private:
    [[nodiscard]] std::span<const Column> view() const noexcept {
        return owner_ ? std::span<const Column>{*owner_} : std::span<const Column>{};
    }

    std::shared_ptr<const std::vector<Column>> owner_;
};

} // namespace glifistore::detail
