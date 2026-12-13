// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cassert>
#include <compare>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <type_traits>
#include <utility>

namespace glifistore::detail {

/// Mutable sort values with synchronous checked transfer at each position.
/// Callbacks own admission and I/O errors. The caller retains their borrowed dependencies during sort.
template <typename Read, typename Write, bool DirectValue = true,
          typename Item = std::invoke_result_t<const Read&, std::size_t>>
    requires std::copyable<Item> && std::same_as<std::invoke_result_t<const Read&, std::size_t>, Item> &&
             std::same_as<std::invoke_result_t<const Write&, std::size_t, const Item&>, void> &&
             (DirectValue || std::same_as<Item, std::size_t>)
class PagedOrdinalRange {
    /// libc++ heap construction follows the sort's value category even with the same comparator.
    struct RecordOrdinal {
        std::size_t ordinal;

        // The native comparator accepts an ordinal without changing the heap's non-arithmetic value type.
        // NOLINTNEXTLINE(google-explicit-constructor)
        [[nodiscard]] operator std::size_t() const noexcept {
            return ordinal;
        }
    };

    class Reference {
      public:
        Reference(PagedOrdinalRange& range, std::size_t position) noexcept
            : range_(&range), position_(position) {}

        Reference(const Reference&) noexcept = default;

        // The ranges iterator and typed comparator consume an owning copy of this checked value.
        // NOLINTNEXTLINE(google-explicit-constructor)
        [[nodiscard]] operator Item() const {
            return range_->read_(position_);
        }

        // A boxed ordinal range requires an implicit common reference with its owning value.
        // NOLINTNEXTLINE(google-explicit-constructor)
        [[nodiscard]] operator RecordOrdinal() const
            requires(!DirectValue)
        {
            return RecordOrdinal{static_cast<Item>(*this)};
        }

        const Reference& operator=(const Item& value) const {
            range_->write_(position_, value);
            return *this;
        }

        const Reference& operator=(const Reference& source) const {
            return *this = static_cast<Item>(source);
        }

        friend void swap(const Reference& left, const Reference& right) {
            const auto first = static_cast<Item>(left);
            left = static_cast<Item>(right);
            right = first;
        }

      private:
        PagedOrdinalRange* range_;
        std::size_t position_;
    };

  public:
    class Iterator {
      public:
        using value_type = std::conditional_t<DirectValue, Item, RecordOrdinal>;
        using difference_type = std::ptrdiff_t;
        using reference = Reference;
        using pointer = void;
        using iterator_category = std::random_access_iterator_tag;
        using iterator_concept = std::random_access_iterator_tag;

        Iterator() = default;

        Iterator(PagedOrdinalRange& range, difference_type position) noexcept
            : range_(&range), position_(position) {}

        [[nodiscard]] reference operator*() const {
            return {*range_, static_cast<std::size_t>(position_)};
        }

        [[nodiscard]] reference operator[](difference_type offset) const {
            return *(*this + offset);
        }

        Iterator& operator++() noexcept {
            return *this += 1;
        }

        Iterator operator++(int) noexcept {
            auto previous = *this;
            ++*this;
            return previous;
        }

        Iterator& operator--() noexcept {
            return *this -= 1;
        }

        Iterator operator--(int) noexcept {
            auto previous = *this;
            --*this;
            return previous;
        }

        Iterator& operator+=(difference_type offset) noexcept {
            position_ += offset;
            return *this;
        }

        Iterator& operator-=(difference_type offset) noexcept {
            position_ -= offset;
            return *this;
        }

        friend Iterator operator+(Iterator iterator, difference_type offset) noexcept {
            return iterator += offset;
        }

        friend Iterator operator+(difference_type offset, Iterator iterator) noexcept {
            return iterator += offset;
        }

        friend Iterator operator-(Iterator iterator, difference_type offset) noexcept {
            return iterator -= offset;
        }

        friend difference_type operator-(const Iterator& left, const Iterator& right) noexcept {
            assert(left.range_ == right.range_);
            return left.position_ - right.position_;
        }

        auto operator<=>(const Iterator&) const noexcept = default;

        friend value_type iter_move(const Iterator& source) {
            return *source;
        }

        friend void iter_swap(const Iterator& left, const Iterator& right) {
            swap(*left, *right);
        }

      private:
        PagedOrdinalRange* range_ = nullptr;
        difference_type position_ = 0;
    };

    explicit PagedOrdinalRange(std::size_t count, Read read, Write write)
        : read_(std::move(read)), write_(std::move(write)), count_(static_cast<std::ptrdiff_t>(count)) {
        assert(std::in_range<std::ptrdiff_t>(count));
    }

    [[nodiscard]] Iterator begin() noexcept {
        return {*this, 0};
    }

    [[nodiscard]] Iterator end() noexcept {
        return {*this, count_};
    }

  private:
    const Read read_;
    const Write write_;
    std::ptrdiff_t count_;
};

/// Match the ordinary non-arithmetic Row carrier in the native depth fallback.
template <typename Read, typename Write>
[[nodiscard]] auto paged_row_ordinal_range(std::size_t count, Read read, Write write)
    -> PagedOrdinalRange<Read, Write, false> {
    return PagedOrdinalRange<Read, Write, false>{count, std::move(read), std::move(write)};
}

/// Move and compare owning record values under the same sort policy as native records.
template <typename Read, typename Write>
    requires std::is_class_v<std::invoke_result_t<const Read&, std::size_t>>
[[nodiscard]] auto paged_record_range(std::size_t count, Read read, Write write)
    -> PagedOrdinalRange<Read, Write> {
    return PagedOrdinalRange<Read, Write>{count, std::move(read), std::move(write)};
}

} // namespace glifistore::detail
