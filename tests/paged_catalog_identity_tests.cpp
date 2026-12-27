// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_identity.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace {

using namespace glifistore;
using namespace glifistore::detail;
namespace paged = storage::paged;

constexpr paged::Identity kDatabase{91, 73};
constexpr paged::Anchor kAnchor{7, 101, kDatabase, {101, 7}};
constexpr paged::PageRef kCheckpoint{90, 7};
constexpr paged::PageRef kNames{80, 6};
constexpr paged::PageRef kTable{50, 5};
constexpr PagedCatalogIdentityRoot kCatalog{0x0102030405060708ULL, kNames};
constexpr paged::TableDescriptor kDescriptor{44, 2, 4, 0, StorageMode::hybrid, {22, 3}, {}, {}, {}};
constexpr TableIdentityWitness kObserved{kDescriptor.table_id, kDescriptor.schema_version,
                                         kDescriptor.revision};

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Requires the checked error code so a different failure does not satisfy the witness.
template <typename T> void rejects(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Writes a fixed-width field into the independent wire fixture.
template <typename T> void put(std::span<std::byte> bytes, std::size_t offset, T value) {
    static_assert(std::is_unsigned_v<T>);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        bytes[offset + i] = static_cast<std::byte>(value % 256U);
        value = static_cast<T>(value / 256U);
    }
}

/// Assembles the identity checkpoint fields at canonical wire offsets.
std::array<std::byte, 32> independent_body(PagedCatalogIdentityRoot root) {
    std::array<std::byte, 32> body{};
    constexpr std::string_view magic = "GVI3";
    std::ranges::copy(std::as_bytes(std::span(magic)), body.begin());
    put(body, 4, std::uint16_t{1});
    put(body, 8, root.table_id_high_water);
    put(body, 16, root.names.id);
    put(body, 24, root.names.birth);
    return body;
}

/// Checks that reader rejects invalid body inside an otherwise checked page.
void checkpoint_body() {
    const auto golden = take(
        paged::encode_page(paged::PageKind::catalog, kCheckpoint, kDatabase, independent_body(kCatalog)));
    const auto candidate = take(encode_catalog_identity_root(kCheckpoint, kDatabase, kCatalog));
    require(candidate == golden, "wire image matches independent counter and link bytes");
    require(take(decode_catalog_identity_root(golden, kCheckpoint, kAnchor)) == kCatalog,
            "decode exact fields from an authoritative envelope");
    rejects(decode_catalog_identity_root(std::span(golden).first(63), kCheckpoint, kAnchor),
            ErrorCode::corruption, "truncated envelope is rejected before checking the identity marker");

    for (const auto counter : {std::uint64_t{0}, kCatalog.table_id_high_water}) {
        const PagedCatalogIdentityRoot empty{counter, {}};
        const auto page = take(encode_catalog_identity_root(kCheckpoint, kDatabase, empty));
        require(take(decode_catalog_identity_root(page, kCheckpoint, kAnchor)) == empty,
                "empty root retains preexisting issuance counter");
    }

    const std::array rejected{PagedCatalogIdentityRoot{0, kNames},
                              PagedCatalogIdentityRoot{1, {0, 3}},
                              PagedCatalogIdentityRoot{1, {2, 0}},
                              PagedCatalogIdentityRoot{1, {kCheckpoint.id, 6}},
                              PagedCatalogIdentityRoot{1, {kNames.id, kCheckpoint.birth + 1}},
                              PagedCatalogIdentityRoot{1, {paged::kMaxPageId + 1, 5}}};
    for (const auto root : rejected) {
        rejects(encode_catalog_identity_root(kCheckpoint, kDatabase, root), ErrorCode::invalid_argument,
                "writer rejects invalid reference, issuance or incarnation");
        const auto admitted = take(
            paged::encode_page(paged::PageKind::catalog, kCheckpoint, kDatabase, independent_body(root)));
        rejects(decode_catalog_identity_root(admitted, kCheckpoint, kAnchor), ErrorCode::corruption,
                "reader rejects invalid body inside an otherwise checked page");
    }
    for (const auto id : {kAnchor.root.id, kAnchor.high_water + 1}) {
        const auto page = take(encode_catalog_identity_root(kCheckpoint, kDatabase, {4, {id, 6}}));
        rejects(decode_catalog_identity_root(page, kCheckpoint, kAnchor), ErrorCode::corruption,
                "anchored reader rejects alias or extent mismatch");
    }
    for (const auto index : {std::size_t{4}, std::size_t{6}}) {
        auto body = independent_body(kCatalog);
        body[index] = std::byte{11};
        const auto page = take(paged::encode_page(paged::PageKind::catalog, kCheckpoint, kDatabase, body));
        rejects(decode_catalog_identity_root(page, kCheckpoint, kAnchor), ErrorCode::corruption,
                "unsupported version and nonzero reserved bytes reject");
    }
    const auto wrong_kind =
        take(paged::encode_page(paged::PageKind::row, kCheckpoint, kDatabase, independent_body(kCatalog)));
    rejects(decode_catalog_identity_root(wrong_kind, kCheckpoint, kAnchor), ErrorCode::corruption,
            "subtype bytes alone do not authenticate the role");
    rejects(decode_catalog_identity_root(candidate, {kCheckpoint.id, kCheckpoint.birth - 1}, kAnchor),
            ErrorCode::corruption, "same physical ID with a different birth is foreign");
}

/// Checks that an issuance range cannot wrap around.
void issuance() {
    require(take(plan_table_ids({}, 3)) == TableIdRange{1, 3}, "first issued ID is one");
    require(take(plan_table_ids({49, {}}, 2)) == TableIdRange{50, 51},
            "empty populated history cannot reuse an ID");
    rejects(plan_table_ids(kCatalog, 0), ErrorCode::invalid_argument, "a reservation is positive");
    constexpr auto max_id = std::numeric_limits<std::uint64_t>::max();
    require(take(plan_table_ids({max_id - 1, kNames}, 1)) == TableIdRange{max_id, max_id},
            "the final representable ID is issued exactly once");
    rejects(plan_table_ids({max_id, kNames}, 1), ErrorCode::limit, "saturated IDs reject before overflow");
    rejects(plan_table_ids({max_id - 1, kNames}, 2), ErrorCode::limit,
            "an issuance range cannot wrap around");
    rejects(plan_table_ids({0, kNames}, 1), ErrorCode::invalid_argument,
            "a contradicted counter cannot issue new identities");
}

/// Checks that stored table cannot exceed its durable counter.
void observed_table() {
    const std::array slots{paged::CatalogNameEntry{"alpha", kDescriptor.table_id, kTable}};
    const auto names = take(paged::encode_catalog_name_leaf(kNames, kDatabase, slots));
    const auto descriptor = take(paged::encode_table_descriptor(kTable, kDatabase, kDescriptor));
    auto reads = 0;
    const auto reader = [&](paged::PageRef ref, paged::PageKind kind,
                            std::span<std::byte> bytes) -> Result<void> {
        ++reads;
        require(kind == paged::PageKind::catalog, "observations only read catalog roles");
        if (ref == kNames) {
            std::ranges::copy(names, bytes.begin());
        } else if (ref == kTable) {
            std::ranges::copy(descriptor, bytes.begin());
        } else {
            return std::unexpected(Error{ErrorCode::io, "unexpected catalog read"});
        }
        return {};
    };
    require(take(bind_paged_table(kAnchor, kCatalog, "alpha", kObserved, reader)) == kDescriptor &&
                reads == 2,
            "matching logical ID, schema and revision returns checked placement metadata");
    require(!take(bind_paged_table(kAnchor, kCatalog, "beta", std::nullopt, reader)) && reads == 3,
            "an absent binding consumes only its name path");
    require(!take(bind_paged_table(kAnchor, {3, {}}, "alpha", std::nullopt, reader)) && reads == 3,
            "empty live name tree can retain issuance history");
    rejects(bind_paged_table(kAnchor, kCatalog, "alpha", std::nullopt, reader), ErrorCode::conflict,
            "CREATE observation rejects a concurrently occupied name");
    rejects(bind_paged_table(kAnchor, kCatalog, "beta", kObserved, reader), ErrorCode::conflict,
            "an expected name was removed");
    const std::array replaced{
        TableIdentityWitness{kObserved.table_id - 1, kObserved.schema_version, kObserved.revision},
        TableIdentityWitness{kObserved.table_id, kObserved.schema_version - 1, kObserved.revision},
        TableIdentityWitness{kObserved.table_id, kObserved.schema_version, kObserved.revision - 1}};
    for (const auto witness : replaced) {
        rejects(bind_paged_table(kAnchor, kCatalog, "alpha", witness, reader), ErrorCode::conflict,
                "identity, schema and revision are independent observation guards");
    }
    rejects(bind_paged_table(kAnchor, {kObserved.table_id - 1, kNames}, "alpha", kObserved, reader),
            ErrorCode::corruption, "stored table cannot exceed its durable counter");
    rejects(bind_paged_table(kAnchor, kCatalog, "alpha", TableIdentityWitness{}, reader),
            ErrorCode::invalid_argument, "a partial observation has no matching live identity");
    const auto fail_read = [](paged::PageRef, paged::PageKind, std::span<std::byte>) -> Result<void> {
        return std::unexpected(Error{ErrorCode::io, "injected read outcome"});
    };
    rejects(bind_paged_table(kAnchor, kCatalog, "alpha", kObserved, fail_read), ErrorCode::io,
            "an unavailable catalog does not appear absent");
}

} // namespace

/// Runs canonical catalog-identity and high-water witnesses.
int main() try {
    checkpoint_body();
    issuance();
    observed_table();
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
