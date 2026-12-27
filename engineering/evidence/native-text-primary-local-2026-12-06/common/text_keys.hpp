// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace glifistore::bench::text_keys {

inline constexpr std::size_t kCodesPerTenant = 128;

/// Generate fixed-width ASCII whose byte order matches the input ordinal.
[[nodiscard]] inline std::string numbered(std::string_view prefix, std::size_t ordinal, std::size_t width) {
    const auto digits = std::to_string(ordinal);
    assert(digits.size() <= width);
    std::string result(prefix);
    result.append(width - digits.size(), '0');
    result.append(digits);
    return result;
}

/// Codes repeat across tenants in the composite fixture.
[[nodiscard]] inline std::string code(std::size_t row, bool composite) {
    return numbered("key-", composite ? row % kCodesPerTenant : row, 8);
}

[[nodiscard]] inline std::string tenant(std::size_t row) {
    return numbered("tenant-", row / kCodesPerTenant, 6);
}

[[nodiscard]] inline constexpr std::int64_t payload(std::size_t row) noexcept {
    return static_cast<std::int64_t>(row) * 17 - 11;
}

/// Choose the identical logical schema and the corresponding reference layout.
[[nodiscard]] inline std::string create(bool composite, bool reference) {
    std::string sql = composite ? "CREATE TABLE entries(tenant TEXT NOT NULL, code TEXT NOT NULL, "
                                  "payload BIGINT NOT NULL, PRIMARY KEY (tenant,code))"
                                : "CREATE TABLE entries(code TEXT NOT NULL PRIMARY KEY, payload "
                                  "BIGINT NOT NULL)";
    if (reference) {
        sql += " WITHOUT ROWID";
    }
    return sql;
}

} // namespace glifistore::bench::text_keys
