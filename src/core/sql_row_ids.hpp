// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <utility>
#include <vector>

namespace glifistore::detail {

/// Increasing stable file row identities in SQL encounter order.
class SqlRowIds {
    struct Run {
        std::size_t ordinal;
        std::uint64_t id;
    };

  public:
    [[nodiscard]] bool active() const noexcept {
        return active_;
    }

    [[nodiscard]] std::uint64_t high_water() const noexcept {
        return high_water_;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return size_;
    }

    /// The caller has checked the logical row ordinal against this table.
    [[nodiscard]] std::uint64_t id_at(std::size_t ordinal) const noexcept {
        assert(ordinal < size_);
        if (runs_) {
            const auto upper = std::ranges::upper_bound(*runs_, ordinal, {}, &Run::ordinal);
            if (upper != runs_->begin()) {
                const auto& start = *(upper - 1);
                return start.id + (ordinal - start.ordinal);
            }
        }
        return first_ + ordinal;
    }

    /// Begin with next_run == 0 and advance through increasing ordinals of this unchanged owner.
    [[nodiscard]] std::uint64_t id_at_increasing(std::size_t ordinal, std::size_t& next_run) const noexcept {
        assert(ordinal < size_);
        if (runs_) {
            while (next_run < runs_->size() && (*runs_)[next_run].ordinal <= ordinal) {
                ++next_run;
            }
            if (next_run != 0) {
                const auto& start = (*runs_)[next_run - 1];
                assert(start.ordinal <= ordinal);
                return start.id + (ordinal - start.ordinal);
            }
        }
        return first_ + ordinal;
    }

    /// Resolve a live identity and reject a gap without inspecting any row values.
    [[nodiscard]] std::optional<std::size_t> ordinal_of(std::uint64_t id) const noexcept {
        if (size_ == 0 || id < first_ || id > last_) {
            return std::nullopt;
        }
        Run start{0, first_};
        auto end = size_;
        if (runs_) {
            const auto upper = std::ranges::upper_bound(*runs_, id, {}, &Run::id);
            if (upper != runs_->begin()) {
                start = *(upper - 1);
            }
            if (upper != runs_->end()) {
                end = upper->ordinal;
            }
        }
        const auto offset = id - start.id;
        if (offset >= end - start.ordinal) {
            return std::nullopt;
        }
        return start.ordinal + static_cast<std::size_t>(offset);
    }

    /// Add new rows beyond all identities issued by this table.
    [[nodiscard]] Result<void> append(std::size_t count) {
        if (!active_ || count == 0) {
            return {};
        }
        if (count > std::numeric_limits<std::uint64_t>::max() - high_water_ ||
            count > std::numeric_limits<std::size_t>::max() - size_) {
            return failure_with_optional_text(ErrorCode::limit, "SQL row identity exhausted");
        }
        return add_run(high_water_ + 1, count);
    }

    /// Admit the next checked live identity while a recovery or survivor plan is private.
    [[nodiscard]] Result<void> append_recovered(std::uint64_t id) {
        if (id <= high_water_ || size_ == std::numeric_limits<std::size_t>::max()) {
            return failure_with_optional_text(ErrorCode::corruption, "SQL row identities are out of order");
        }
        return add_run(id, 1);
    }

    /// Install the persisted high water, including identities that are no longer live.
    [[nodiscard]] Result<void> finish_recovery(std::uint64_t high_water) {
        if (high_water < high_water_) {
            return failure_with_optional_text(ErrorCode::corruption, "SQL row identity exceeds its table");
        }
        active_ = true;
        high_water_ = high_water;
        return {};
    }

    /// Stage a new map of the surviving run slices before the caller edits the row owner.
    [[nodiscard]] Result<void> erase_one(std::size_t ordinal) {
        if (!active_) {
            return {};
        }
        if (ordinal >= size_) {
            return failure_with_optional_text(ErrorCode::execution, "missing SQL row identity");
        }
        SqlRowIds next;
        const auto append_run = [&](std::size_t start, std::size_t end, std::uint64_t id) -> Result<void> {
            if (ordinal < start || ordinal >= end) {
                return next.add_run(id, end - start);
            }
            if (ordinal > start) {
                if (auto added = next.add_run(id, ordinal - start); !added) {
                    return added;
                }
            }
            if (ordinal + 1 < end) {
                return next.add_run(id + (ordinal + 1 - start), end - ordinal - 1);
            }
            return {};
        };
        std::size_t start = 0;
        auto id = first_;
        if (runs_) {
            for (const auto& run : *runs_) {
                if (auto added = append_run(start, run.ordinal, id); !added) {
                    return added;
                }
                start = run.ordinal;
                id = run.id;
            }
        }
        if (auto added = append_run(start, size_, id); !added) {
            return added;
        }
        next.active_ = true;
        next.high_water_ = high_water_;
        *this = std::move(next);
        return {};
    }

  private:
    /// Both the incoming length and the last identity have already been admitted.
    [[nodiscard]] Result<void> add_run(std::uint64_t id, std::size_t count) try {
        if (size_ == 0) {
            first_ = id;
        } else if (id - 1 != last_) {
            if (runs_ && runs_.use_count() == 1) {
                runs_->push_back({size_, id});
            } else {
                auto next =
                    runs_ ? std::make_shared<std::vector<Run>>(*runs_) : std::make_shared<std::vector<Run>>();
                next->push_back({size_, id});
                runs_ = std::move(next);
            }
        }
        size_ += count;
        last_ = id + (count - 1);
        high_water_ = last_;
        active_ = true;
        return {};
    } catch (const std::bad_alloc&) {

        return failure_with_optional_text(ErrorCode::limit, "cannot allocate SQL row identity runs");
    }

    std::shared_ptr<std::vector<Run>> runs_;
    std::size_t size_ = 0;
    std::uint64_t first_ = 0;
    std::uint64_t last_ = 0;
    std::uint64_t high_water_ = 0;
    bool active_ = false;
};

} // namespace glifistore::detail
