// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <algorithm>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace glifistore::detail {

/// One thread-confined authority, declared before the statement's row owners.
class ResidentOperatorBudget {
  public:
    static constexpr std::size_t kStatementBytes = 1024 * 1024;

    explicit ResidentOperatorBudget(std::size_t bytes = kStatementBytes) noexcept
        : capacity_(bytes), available_(bytes) {}

    ResidentOperatorBudget(const ResidentOperatorBudget&) = delete;
    ResidentOperatorBudget& operator=(const ResidentOperatorBudget&) = delete;

    ~ResidentOperatorBudget() {
        assert(available_ == capacity_);
    }

    [[nodiscard]] std::size_t available() const noexcept {
        return available_;
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return capacity_;
    }

    /// Own the credit until the last allocated byte covered by it retires.
    class Lease {
      public:
        explicit Lease(ResidentOperatorBudget* authority) noexcept : authority_(authority) {}

        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;

        Lease(Lease&& other) noexcept
            : authority_(std::exchange(other.authority_, nullptr)), bytes_(std::exchange(other.bytes_, 0)) {}

        ~Lease() {
            release(bytes_);
        }

        [[nodiscard]] std::size_t bytes() const noexcept {
            return bytes_;
        }

        [[nodiscard]] bool reserve(std::size_t bytes) noexcept {
            if (bytes > std::numeric_limits<std::size_t>::max() - bytes_ ||
                (authority_ && bytes > authority_->available_)) {
                return false;
            }
            if (authority_) {
                authority_->available_ -= bytes;
            }
            bytes_ += bytes;
            return true;
        }

        void release(std::size_t bytes) noexcept {
            assert(bytes <= bytes_);
            if (authority_) {
                assert(bytes <= authority_->capacity_ - authority_->available_);
                authority_->available_ += bytes;
            }
            bytes_ -= bytes;
        }

      private:
        ResidentOperatorBudget* authority_;
        std::size_t bytes_ = 0;
    };

  private:
    const std::size_t capacity_;
    std::size_t available_;
};

/// Own a complete fixed-width array under the same statement credit as resident rows.
/// The caller initializes every admitted coordinate before any read and retains the owner
/// through the matching operation. Allocation failure retires the optional reservation.
template <std::integral T>
    requires(!std::same_as<T, bool>)
class ResidentOperatorArray {
  public:
    ResidentOperatorArray(const ResidentOperatorArray&) = delete;
    ResidentOperatorArray& operator=(const ResidentOperatorArray&) = delete;
    ResidentOperatorArray(ResidentOperatorArray&&) noexcept = default;

    [[nodiscard]] static std::optional<ResidentOperatorArray> try_open(ResidentOperatorBudget& budget,
                                                                       std::size_t count) noexcept {
        if (count == 0 || count > budget.available() / sizeof(T)) {
            return std::nullopt;
        }
        ResidentOperatorBudget::Lease credit(&budget);
        if (!credit.reserve(count * sizeof(T))) {
            return std::nullopt;
        }
        try {
            auto values = std::make_unique_for_overwrite<T[]>(count);
            return ResidentOperatorArray(std::move(credit), std::move(values), count);
        } catch (const std::bad_alloc&) {
            return std::nullopt;
        }
    }

    [[nodiscard]] std::span<T> cells() & noexcept {
        return {values_.get(), count_};
    }

  private:
    ResidentOperatorArray(ResidentOperatorBudget::Lease credit, std::unique_ptr<T[]> values,
                          std::size_t count) noexcept
        : credit_(std::move(credit)), values_(std::move(values)), count_(count) {}

    // The array retires before its reservation by reverse member destruction.
    ResidentOperatorBudget::Lease credit_;
    std::unique_ptr<T[]> values_;
    const std::size_t count_;
};

/// One database-wide credit pool. Claims never wait for available credit.
class ResidentOperatorPool {
  public:
    static constexpr std::size_t kDatabaseBytes = 4 * ResidentOperatorBudget::kStatementBytes;

    explicit ResidentOperatorPool(std::size_t bytes = kDatabaseBytes) noexcept
        : capacity_(bytes), available_(bytes) {}

    ResidentOperatorPool(const ResidentOperatorPool&) = delete;
    ResidentOperatorPool& operator=(const ResidentOperatorPool&) = delete;

    ~ResidentOperatorPool() {
        assert(available_ == capacity_);
    }

    /// Strictly outlives the statement's local budget and every one of its row leases.
    class Claim {
      public:
        Claim(const Claim&) = delete;
        Claim& operator=(const Claim&) = delete;

        ~Claim() {
            if (bytes_ != 0) {
                owner_.release(bytes_);
            }
        }

        [[nodiscard]] std::size_t bytes() const noexcept {
            return bytes_;
        }

      private:
        friend class ResidentOperatorPool;

        Claim(ResidentOperatorPool& owner, std::size_t bytes) noexcept : owner_(owner), bytes_(bytes) {}

        ResidentOperatorPool& owner_;
        const std::size_t bytes_;
    };

    [[nodiscard]] Claim claim() {
        std::scoped_lock lock(mutex_);
        const auto bytes = std::min(available_, ResidentOperatorBudget::kStatementBytes);
        available_ -= bytes;
        return Claim{*this, bytes};
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return capacity_;
    }

    [[nodiscard]] std::size_t available() const {
        std::scoped_lock lock(mutex_);
        return available_;
    }

  private:
    // The initialized mutex cannot be recursively acquired by a claim or held across any row borrow.
    void release(std::size_t bytes) noexcept {
        std::scoped_lock lock(mutex_);
        assert(bytes <= capacity_ - available_);
        available_ += bytes;
    }

    const std::size_t capacity_;
    std::size_t available_;
    mutable std::mutex mutex_;
};

/// Adopt complete resident rows under both the stage and shared credit. Decline without consuming a row.
class ResidentOperatorRows {
  public:
    static constexpr std::size_t kMaxBytes = 128 * 1024;

    explicit ResidentOperatorRows(ResidentOperatorBudget* authority = nullptr) noexcept
        : credit_(authority) {}

    ResidentOperatorRows(const ResidentOperatorRows&) = delete;
    ResidentOperatorRows& operator=(const ResidentOperatorRows&) = delete;

    ResidentOperatorRows(ResidentOperatorRows&& other) noexcept
        : credit_(std::move(other.credit_)), rows_(std::move(other.rows_)),
          size_(std::exchange(other.size_, 0)), capacity_(std::exchange(other.capacity_, 0)) {}

    [[nodiscard]] std::size_t size() const noexcept {
        return size_;
    }

    [[nodiscard]] const Row& operator[](std::size_t ordinal) const noexcept {
        assert(ordinal < size_);
        return rows_[ordinal];
    }

    [[nodiscard]] std::span<const Row> span() const noexcept {
        return {rows_.get(), size_};
    }

    [[nodiscard]] bool try_append(Row& row) noexcept {
        static_assert(std::is_nothrow_default_constructible_v<Row>);
        static_assert(std::is_nothrow_move_assignable_v<Row>);
        const auto available = kMaxBytes - credit_.bytes();
        const auto bytes = payload_extent(row, available);
        if (!bytes) {
            return false;
        }
        if (size_ < capacity_) {
            if (!credit_.reserve(*bytes)) {
                return false;
            }
        } else {
            // Both the old and new exact descriptor arrays remain owned during the transfer.
            static_assert(kMaxBytes / sizeof(Row) <= std::numeric_limits<std::size_t>::max() / 2);
            const auto admitted = (available - *bytes) / sizeof(Row);
            const auto capacity = std::min(admitted, std::max(std::size_t{1}, 2 * capacity_));
            if (capacity <= capacity_ || !grow(capacity, *bytes)) {
                return false;
            }
        }
        rows_[size_++] = std::move(row);
        return true;
    }

    /// Release adopted payload and descriptor storage before releasing the corresponding credit.
    void clear() noexcept {
        rows_.reset();
        size_ = 0;
        capacity_ = 0;
        credit_.release(credit_.bytes());
    }

  private:
    [[nodiscard]] static std::optional<std::size_t> payload_extent(const Row& row,
                                                                   std::size_t available) noexcept {
        if (row.values.capacity() > available / sizeof(Value)) {
            return std::nullopt;
        }
        auto bytes = row.values.capacity() * sizeof(Value);
        for (const auto& cell : row.values) {
            if (const auto* string = std::get_if<std::string>(&cell)) {
                if (string->capacity() >= available - bytes) {
                    return std::nullopt;
                }
                bytes += string->capacity() + 1;
            }
        }
        return bytes;
    }

    [[nodiscard]] bool grow(std::size_t capacity, std::size_t payload) noexcept {
        const auto reservation = capacity * sizeof(Row) + payload;
        if (!credit_.reserve(reservation)) {
            return false;
        }
        std::unique_ptr<Row[]> replacement;
        try {
            replacement = std::make_unique<Row[]>(capacity);
        } catch (const std::bad_alloc&) {
            credit_.release(reservation);
            return false;
        }
        if (size_ != 0) {
            assert(size_ <= capacity);
            std::ranges::move(std::span{rows_.get(), size_}, std::span{replacement.get(), capacity}.begin());
        }
        rows_ = std::move(replacement);
        credit_.release(capacity_ * sizeof(Row));
        capacity_ = capacity;
        return true;
    }

    // The row array and its payload retire before the lease by reverse member destruction.
    ResidentOperatorBudget::Lease credit_;
    std::unique_ptr<Row[]> rows_;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;
};

/// Retain complete fixed-width signed rows under the same stage and statement credit.
/// A producer initializes every cell of its row before the next ordinal becomes visible.
class ResidentBigintRows {
  public:
    explicit ResidentBigintRows(std::size_t width, ResidentOperatorBudget* authority) noexcept
        : width_(width), credit_(authority) {}

    ResidentBigintRows(const ResidentBigintRows&) = delete;
    ResidentBigintRows& operator=(const ResidentBigintRows&) = delete;

    ResidentBigintRows(ResidentBigintRows&& other) noexcept
        : width_(other.width_), credit_(std::move(other.credit_)), cells_(std::move(other.cells_)),
          size_(std::exchange(other.size_, 0)), capacity_(std::exchange(other.capacity_, 0)) {}

    [[nodiscard]] std::size_t size() const noexcept {
        return size_;
    }

    [[nodiscard]] std::span<const std::int64_t> row(std::size_t ordinal) const& noexcept {
        assert(ordinal < size_);
        return {cells_.get() + ordinal * width_, width_};
    }

    std::span<const std::int64_t> row(std::size_t) const&& = delete;

    template <typename Fill>
        requires std::invocable<const Fill&, std::span<std::int64_t>>
    [[nodiscard]] bool try_append(const Fill& fill) {
        assert(width_ != 0);
        if (width_ > ResidentOperatorRows::kMaxBytes / sizeof(std::int64_t)) {
            return false;
        }
        if (size_ == capacity_ && !grow()) {
            return false;
        }
        fill(std::span{cells_.get() + size_ * width_, width_});
        ++size_;
        return true;
    }

    void clear() noexcept {
        cells_.reset();
        size_ = 0;
        capacity_ = 0;
        credit_.release(credit_.bytes());
    }

  private:
    [[nodiscard]] bool grow() noexcept {
        const auto row_bytes = width_ * sizeof(std::int64_t);
        const auto admitted = (ResidentOperatorRows::kMaxBytes - credit_.bytes()) / row_bytes;
        // The stage byte cap bounds the doubled row capacity and all cell extents.
        const auto capacity = std::min(admitted, std::max(std::size_t{1}, 2 * capacity_));
        if (capacity <= capacity_) {
            return false;
        }
        const auto bytes = capacity * row_bytes;
        if (!credit_.reserve(bytes)) {
            return false;
        }
        std::unique_ptr<std::int64_t[]> replacement;
        try {
            replacement = std::make_unique_for_overwrite<std::int64_t[]>(capacity * width_);
        } catch (const std::bad_alloc&) {
            credit_.release(bytes);
            return false;
        }
        if (size_ != 0) {
            std::ranges::copy(std::span{cells_.get(), size_ * width_}, replacement.get());
        }
        cells_ = std::move(replacement);
        credit_.release(capacity_ * row_bytes);
        capacity_ = capacity;
        return true;
    }

    const std::size_t width_;
    ResidentOperatorBudget::Lease credit_;
    std::unique_ptr<std::int64_t[]> cells_;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;
};

} // namespace glifistore::detail
