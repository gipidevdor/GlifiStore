// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "execution/paged_sql_cells.hpp"

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

namespace glifistore::detail {

/// A checked insertion-only red/black topology with one private link cell per accepted ordinal.
class PagedDistinctLinks {
    using Link = std::uint32_t;
    static constexpr unsigned kLinkBits = 20;
    static constexpr std::uint64_t kLinkMask = (std::uint64_t{1} << kLinkBits) - 1;

  public:
    static constexpr std::size_t kMaxNodes = kLinkMask;

    class Hint {
      public:
        [[nodiscard]] std::optional<std::size_t> successor() const noexcept {
            if (next_ == 0) {
                return std::nullopt;
            }
            return next_ - 1;
        }

      private:
        friend class PagedDistinctLinks;

        Hint(Link count, Link previous, Link next, bool equal) noexcept
            : count_(count), previous_(previous), next_(next), equal_(equal) {}

        Link count_;
        Link previous_;
        Link next_;
        bool equal_;
    };

    [[nodiscard]] static Result<PagedDistinctLinks> open(std::size_t capacity) {
        if (capacity > kMaxNodes) {
            return failure_with_optional_text(ErrorCode::limit, "private DISTINCT link extent exceeded");
        }
        return PagedSqlCells::open(capacity).transform([capacity](PagedSqlCells&& cells) {
            return PagedDistinctLinks{std::move(cells), static_cast<Link>(capacity)};
        });
    }

    /// Find a heterogeneous lower bound with one stored-key comparison per visited node.
    template <class Key, class Before>
        requires std::predicate<const Before&, std::size_t, const Key&>
    [[nodiscard]] Result<Hint> lower_bound(const Key& key, const Before& before) const {
        return seek<false>(key, before);
    }

    /// Run the ordinary successful hint checks on the already admitted representative.
    template <class Before>
        requires std::predicate<const Before&, std::size_t, std::size_t>
    [[nodiscard]] Result<void> insert(Hint hint, std::size_t ordinal, const Before& before) {
        if (hint.equal_ || hint.count_ != size_ || ordinal != size_ || size_ >= capacity_ ||
            !valid_link(hint.previous_) || !valid_link(hint.next_)) {
            return invalid();
        }
        if ((hint.next_ != 0 && !std::invoke(before, ordinal, static_cast<std::size_t>(hint.next_ - 1))) ||
            (hint.previous_ != 0 &&
             !std::invoke(before, static_cast<std::size_t>(hint.previous_ - 1), ordinal))) {
            return invalid();
        }
        return link_leaf(hint);
    }

    /// Reproduce the qualified map lookup and insert at its proved empty location when needed.
    template <class Key, class Before>
        requires std::predicate<const Before&, const Key&, std::size_t> &&
                 std::predicate<const Before&, std::size_t, const Key&>
    [[nodiscard]] Result<std::pair<std::size_t, bool>> find_or_insert(const Key& key, const Before& before) {
        const auto hint = seek<true>(key, before);
        if (!hint) {
            return std::unexpected(hint.error());
        }
        if (hint->equal_) {
            return std::pair{static_cast<std::size_t>(hint->next_ - 1), false};
        }
        if (size_ >= capacity_) {
            return failure_with_optional_text(ErrorCode::limit, "private tree link extent exceeded");
        }
        const auto ordinal = static_cast<std::size_t>(size_);
        if (auto added = link_leaf(*hint); !added) {
            return std::unexpected(std::move(added.error()));
        }
        return std::pair{ordinal, true};
    }

    /// Visit existing group representatives in key order. A successful false stops before the next.
    template <class Visit>
        requires std::same_as<std::invoke_result_t<const Visit&, std::size_t>, Result<bool>>
    [[nodiscard]] Result<void> in_order(const Visit& visit) const {
        std::array<Link, 2 * (kLinkBits + 1)> next;
        std::size_t depth = 0;
        std::size_t visited = 0;
        auto current = root_;
        while (current != 0 || depth != 0) {
            while (current != 0) {
                if (depth == next.size()) {
                    return invalid();
                }
                const auto node = read(current);
                if (!node) {
                    return std::unexpected(node.error());
                }
                next[depth++] = current;
                current = node->children[0];
            }
            if (visited++ >= size_) {
                return invalid();
            }
            const auto link = next[--depth];
            const auto keep_going = std::invoke(visit, static_cast<std::size_t>(link - 1));
            if (!keep_going) {
                return std::unexpected(keep_going.error());
            }
            if (!*keep_going) {
                return {};
            }
            const auto node = read(link);
            if (!node) {
                return std::unexpected(node.error());
            }
            current = node->children[1];
        }
        if (visited != size_) {
            return invalid();
        }
        return {};
    }

  private:
    template <bool MatchEqual, class Key, class Before>
    [[nodiscard]] Result<Hint> seek(const Key& key, const Before& before) const {
        Link previous = 0;
        Link successor = 0;
        Link current = root_;
        for (auto depth = max_depth(); current != 0; --depth) {
            if (depth == 0) {
                return invalid();
            }
            const auto node = read(current);
            if (!node) {
                return std::unexpected(node.error());
            }
            const auto ordinal = static_cast<std::size_t>(current - 1);
            const auto goes_left = [&] {
                if constexpr (MatchEqual) {
                    return std::invoke(before, key, ordinal);
                } else {
                    return !std::invoke(before, ordinal, key);
                }
            };
            if (goes_left()) {
                successor = current;
                current = node->children[0];
                continue;
            }
            if constexpr (MatchEqual) {
                if (!std::invoke(before, ordinal, key)) {
                    return Hint{size_, previous, current, true};
                }
            }
            previous = current;
            current = node->children[1];
        }
        return Hint{size_, previous, successor, false};
    }

    struct Node {
        std::array<Link, 2> children{};
        Link parent = 0;
        bool red = false;
    };

    PagedDistinctLinks(PagedSqlCells cells, Link capacity) noexcept
        : cells_(std::move(cells)), capacity_(capacity) {}

    [[nodiscard]] static std::unexpected<Error> invalid() noexcept {
        return failure_with_optional_text(ErrorCode::corruption, "invalid private DISTINCT tree link");
    }

    [[nodiscard]] bool valid_link(Link link) const noexcept {
        return link <= size_;
    }

    [[nodiscard]] int max_depth() const noexcept {
        return 2 * std::bit_width(size_ + 1U);
    }

    [[nodiscard]] Result<Node> read(Link link) const {
        if (link == 0 || !valid_link(link)) {
            return invalid();
        }
        const auto encoded = cells_.read(link - 1);
        if (!encoded) {
            return std::unexpected(encoded.error());
        }
        const auto bits = static_cast<std::uint64_t>(*encoded);
        const auto field = [bits](unsigned shift) { return static_cast<Link>((bits >> shift) & kLinkMask); };
        const Node node{.children = {field(0), field(kLinkBits)},
                        .parent = field(2 * kLinkBits),
                        .red = ((bits >> (3 * kLinkBits)) & 1U) != 0};
        if ((bits >> (3 * kLinkBits + 1)) != 0 || !valid_link(node.children[0]) ||
            !valid_link(node.children[1]) || !valid_link(node.parent) || node.children[0] == link ||
            node.children[1] == link || node.parent == link || (node.parent == 0) != (link == root_)) {
            return invalid();
        }
        return node;
    }

    [[nodiscard]] Result<void> write(Link link, Node node) {
        const auto bits = std::uint64_t{node.children[0]} | (std::uint64_t{node.children[1]} << kLinkBits) |
                          (std::uint64_t{node.parent} << (2 * kLinkBits)) |
                          (std::uint64_t{node.red} << (3 * kLinkBits));
        return cells_.write(link - 1, static_cast<std::int64_t>(bits));
    }

    [[nodiscard]] Result<void> link_leaf(Hint hint);
    [[nodiscard]] Result<void> rotate(Link top, Node node, std::size_t side);
    [[nodiscard]] Result<void> rebalance(Link inserted);

    PagedSqlCells cells_;
    Link capacity_;
    Link size_ = 0;
    Link root_ = 0;
};

inline Result<void> PagedDistinctLinks::link_leaf(Hint hint) {
    const auto fresh = size_ + 1U;
    if (root_ == 0) {
        root_ = fresh;
        size_ = fresh;
        return write(fresh, Node{});
    }
    Link parent_link = hint.next_;
    auto parent = parent_link != 0 ? read(parent_link) : Result<Node>{Node{}};
    if (!parent) {
        return std::unexpected(std::move(parent.error()));
    }
    const std::size_t side = parent_link != 0 && parent->children[0] == 0 ? 0 : 1;
    if (side == 1) {
        parent_link = hint.previous_;
        parent = read(parent_link);
        if (!parent) {
            return std::unexpected(std::move(parent.error()));
        }
    }
    if (parent->children[side] != 0) {
        return invalid();
    }
    parent->children[side] = fresh;
    size_ = fresh;
    if (auto linked = write(parent_link, *parent); !linked) {
        return linked;
    }
    if (auto created = write(fresh, Node{.parent = parent_link, .red = true}); !created) {
        return created;
    }
    return rebalance(fresh);
}

/// Promote the child on side and move its inner subtree under the demoted node.
inline Result<void> PagedDistinctLinks::rotate(Link top, Node node, std::size_t side) {
    const auto promoted = node.children[side];
    auto pivot = read(promoted);
    if (!pivot) {
        return std::unexpected(std::move(pivot.error()));
    }
    if (pivot->parent != top) {
        return invalid();
    }
    const auto middle = pivot->children[1 - side];
    if (middle != 0) {
        auto subtree = read(middle);
        if (!subtree) {
            return std::unexpected(std::move(subtree.error()));
        }
        if (subtree->parent != promoted) {
            return invalid();
        }
        subtree->parent = top;
        if (auto attached = write(middle, *subtree); !attached) {
            return attached;
        }
    }
    pivot->parent = node.parent;
    if (node.parent == 0) {
        root_ = promoted;
    } else {
        auto parent = read(node.parent);
        if (!parent) {
            return std::unexpected(std::move(parent.error()));
        }
        const auto place = parent->children[0] == top ? 0U : 1U;
        if (parent->children[place] != top) {
            return invalid();
        }
        parent->children[place] = promoted;
        if (auto attached = write(node.parent, *parent); !attached) {
            return attached;
        }
    }
    node.parent = promoted;
    node.children[side] = middle;
    pivot->children[1 - side] = top;
    if (auto demoted = write(top, node); !demoted) {
        return demoted;
    }
    return write(promoted, *pivot);
}

inline Result<void> PagedDistinctLinks::rebalance(Link inserted) {
    for (auto depth = max_depth(); depth > 0; --depth) {
        auto current = read(inserted);
        if (!current) {
            return std::unexpected(std::move(current.error()));
        }
        if (current->parent == 0) {
            return {};
        }
        auto parent_link = current->parent;
        auto parent = read(parent_link);
        if (!parent) {
            return std::unexpected(std::move(parent.error()));
        }
        if (!parent->red) {
            return {};
        }
        const auto ancestor_link = parent->parent;
        auto ancestor = read(ancestor_link);
        if (!ancestor) {
            return std::unexpected(std::move(ancestor.error()));
        }
        const auto side = ancestor->children[0] == parent_link ? 0U : 1U;
        const auto inner = 1U - side;
        if (ancestor->children[side] != parent_link ||
            (parent->children[0] != inserted && parent->children[1] != inserted)) {
            return invalid();
        }
        if (const auto other = ancestor->children[inner]; other != 0) {
            auto uncle = read(other);
            if (!uncle) {
                return std::unexpected(std::move(uncle.error()));
            }
            if (uncle->parent != ancestor_link) {
                return invalid();
            }
            if (uncle->red) {
                parent->red = false;
                uncle->red = false;
                ancestor->red = ancestor_link != root_;
                if (auto recolored = write(parent_link, *parent); !recolored) {
                    return recolored;
                }
                if (auto recolored = write(other, *uncle); !recolored) {
                    return recolored;
                }
                if (auto recolored = write(ancestor_link, *ancestor); !recolored) {
                    return recolored;
                }
                inserted = ancestor_link;
                continue;
            }
        }
        if (parent->children[inner] == inserted) {
            if (auto rotated = rotate(parent_link, *parent, inner); !rotated) {
                return rotated;
            }
            parent_link = inserted;
            parent = read(parent_link);
            if (!parent) {
                return std::unexpected(std::move(parent.error()));
            }
            ancestor = read(ancestor_link);
            if (!ancestor) {
                return std::unexpected(std::move(ancestor.error()));
            }
        }
        parent->red = false;
        ancestor->red = true;
        if (auto recolored = write(parent_link, *parent); !recolored) {
            return recolored;
        }
        return rotate(ancestor_link, *ancestor, side);
    }
    return invalid();
}

} // namespace glifistore::detail
