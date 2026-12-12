// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/scalars.hpp"

#include <cstddef>
#include <memory>
#include <string_view>

namespace glifistore::detail {

/// One bound statement owns these immutable native rules until evaluation completes.
class NamedZone {
  public:
    [[nodiscard]] static Result<NamedZone> load(std::string_view name);
    NamedZone(NamedZone&&) noexcept;
    NamedZone& operator=(NamedZone&&) noexcept;
    ~NamedZone();

    [[nodiscard]] std::size_t offset_candidate_count() const noexcept;
    [[nodiscard]] Result<TimestampWithZone> to_instant(const Timestamp& civil) const;
    [[nodiscard]] Result<Timestamp> to_civil(const TimestampWithZone& instant) const;

  private:
    struct State;
    explicit NamedZone(std::unique_ptr<const State> state) noexcept;
    std::unique_ptr<const State> state_;
};

} // namespace glifistore::detail
