// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/table_descriptor.hpp"

#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace glifistore::storage::paged {

inline constexpr std::uint8_t kMaxCatalogNameHeight = 32;
inline constexpr std::size_t kMaxCatalogNameBytes = 1024 * 1024;
inline constexpr std::size_t kCatalogNameHeaderBytes = 8;
inline constexpr std::size_t kMaxInlineCatalogNameBytes = kPagePayloadBytes - 8 - 28;
inline constexpr std::size_t kCatalogNamePrefixBytes = 32;

struct CatalogNameOverflow {
    PageRef schema_ref;
    std::uint64_t table_id;
    std::uint64_t schema_version;
    bool operator==(const CatalogNameOverflow&) const = default;
};

/// A checked inline key or a schema-backed prefix and its immutable witness.
struct CatalogNameKey {
    std::string_view prefix;
    std::size_t byte_length{};
    std::optional<CatalogNameOverflow> overflow{};
};

struct CatalogNameEntry {
    std::string_view name;
    std::uint64_t table_id;
    PageRef descriptor;
    std::optional<CatalogNameOverflow> overflow{};
};

struct CatalogNameBinding {
    std::uint64_t table_id;
    PageRef descriptor;
};

struct CatalogNameChild {
    std::string_view minimum;
    PageRef page;
    std::optional<CatalogNameOverflow> overflow{};
};

struct CatalogNameRoute {
    CatalogNameChild child;
    std::string_view upper;
};

struct CatalogNameSlot {
    CatalogNameKey key;
    std::uint64_t table_id;
    PageRef descriptor;
};

struct CatalogNameEdge {
    CatalogNameKey key;
    PageRef page;
};

/// A checked catalog node borrowing immutable page bytes, including returned key views.
class CatalogNameView {
  public:
    [[nodiscard]] static Result<CatalogNameView> open(std::span<const std::byte> page, PageRef ref,
                                                      const Anchor& owner);

    [[nodiscard]] std::uint8_t height() const noexcept {
        return height_;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return count_;
    }

    [[nodiscard]] bool has_overflow() const noexcept {
        return has_overflow_;
    }

    [[nodiscard]] std::optional<CatalogNameKey> key_at(std::size_t position) const noexcept;
    [[nodiscard]] std::optional<CatalogNameSlot> entry(std::size_t position) const noexcept;
    [[nodiscard]] std::optional<CatalogNameEdge> child(std::size_t position) const noexcept;

    /// Inline-only convenience methods. Mixed nodes use key_at and the checked reader.
    [[nodiscard]] std::string_view minimum() const noexcept;
    [[nodiscard]] std::string_view maximum_fence() const noexcept;
    [[nodiscard]] std::optional<CatalogNameBinding> find(std::string_view name) const noexcept;
    /// An empty upper fence means the selected child is last in this node.
    [[nodiscard]] std::optional<CatalogNameRoute> route(std::string_view name) const noexcept;

  private:
    CatalogNameView(std::span<const std::byte> body, std::size_t count, std::uint8_t height,
                    bool has_overflow) noexcept
        : body_(body), count_(count), height_(height), has_overflow_(has_overflow) {}

    [[nodiscard]] std::span<const std::byte> cell(std::size_t position) const noexcept;
    [[nodiscard]] CatalogNameKey key(std::size_t position) const noexcept;

    std::span<const std::byte> body_;
    std::size_t count_;
    std::uint8_t height_;
    bool has_overflow_;
};

/// Exact bytes used in the node, including the slot and the encoded key payload.
[[nodiscard]] std::size_t catalog_name_leaf_entry_bytes(const CatalogNameEntry& entry) noexcept;
[[nodiscard]] std::size_t catalog_name_branch_entry_bytes(const CatalogNameChild& child) noexcept;

[[nodiscard]] Result<PageImage> encode_catalog_name_leaf(PageRef ref, Identity identity,
                                                         std::span<const CatalogNameEntry> entries);
[[nodiscard]] Result<PageImage> encode_catalog_name_branch(PageRef ref, Identity identity,
                                                           std::uint8_t height,
                                                           std::span<const CatalogNameChild> children);

/// A reader fills exactly one scratch image from the authorized immutable checkpoint or candidate.
template <typename Reader>
concept CatalogPageReader =
    requires(Reader& reader, PageRef ref, PageKind kind, std::span<std::byte> output) {
        { reader(ref, kind, output) } -> std::same_as<Result<void>>;
    };

namespace catalog_tree_detail {

struct PageReader {
    void* context;
    Result<void> (*read)(void*, PageRef, PageKind, std::span<std::byte>);

    [[nodiscard]] Result<void> operator()(PageRef ref, PageKind kind, std::span<std::byte> scratch) const {
        return read(context, ref, kind, scratch);
    }
};

template <CatalogPageReader Reader> PageReader borrow_reader(Reader& reader) noexcept {
    return {std::addressof(reader),
            [](void* context, PageRef ref, PageKind kind, std::span<std::byte> scratch) -> Result<void> {
                return (*static_cast<Reader*>(context))(ref, kind, scratch);
            }};
}

[[nodiscard]] Result<std::optional<TableDescriptor>>
lookup(const Anchor& owner, PageRef root, std::string_view canonical_name, PageReader reader);
[[nodiscard]] Result<std::strong_ordering> compare(const Anchor& owner, CatalogNameKey left,
                                                   CatalogNameKey right, PageReader reader);
[[nodiscard]] Result<std::string> read_name(const Anchor& owner, CatalogNameKey key, std::size_t byte_budget,
                                            PageReader reader);

} // namespace catalog_tree_detail

template <CatalogPageReader Reader>
[[nodiscard]] Result<std::optional<TableDescriptor>>
lookup_catalog_table(const Anchor& owner, PageRef root, std::string_view canonical_name, Reader&& read_page) {
    auto callback = [&read_page](PageRef ref, PageKind kind, std::span<std::byte> scratch) {
        return read_page(ref, kind, scratch);
    };
    return catalog_tree_detail::lookup(owner, root, canonical_name,
                                       catalog_tree_detail::borrow_reader(callback));
}

template <CatalogPageReader Reader>
[[nodiscard]] Result<std::strong_ordering> compare_catalog_names(const Anchor& owner, CatalogNameKey left,
                                                                 CatalogNameKey right, Reader&& read_page) {
    auto callback = [&read_page](PageRef ref, PageKind kind, std::span<std::byte> scratch) {
        return read_page(ref, kind, scratch);
    };
    return catalog_tree_detail::compare(owner, left, right, catalog_tree_detail::borrow_reader(callback));
}

template <CatalogPageReader Reader>
[[nodiscard]] Result<std::string> read_catalog_name(const Anchor& owner, CatalogNameKey key,
                                                    std::size_t byte_budget, Reader&& read_page) {
    auto callback = [&read_page](PageRef ref, PageKind kind, std::span<std::byte> scratch) {
        return read_page(ref, kind, scratch);
    };
    return catalog_tree_detail::read_name(owner, key, byte_budget,
                                          catalog_tree_detail::borrow_reader(callback));
}

} // namespace glifistore::storage::paged
