// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace glifistore::detail {

struct CatalogState;

/// Holds exclusive source locks through the offline migration's publication decision.
/// The caller controls the source namespace and uses a trusted existing scratch parent.
class LegacyImportSource {
    struct Impl;

    class ConstructionToken {
        friend class LegacyImportSource;
        ConstructionToken() = default;
    };

  public:
    explicit LegacyImportSource(ConstructionToken, std::unique_ptr<Impl> impl) noexcept;
    ~LegacyImportSource();
    LegacyImportSource(const LegacyImportSource&) = delete;
    LegacyImportSource& operator=(const LegacyImportSource&) = delete;

    /// Capture and recover an admitted legacy catalog without changing the source pair.
    /// The budget covers scratch file extents, including possible private replay growth.
    [[nodiscard]] static Result<std::unique_ptr<LegacyImportSource>>
    open(const std::filesystem::path& source, const std::filesystem::path& scratch_parent,
         std::uint64_t scratch_budget);

    [[nodiscard]] const CatalogState& catalog() const noexcept;

  private:
    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::detail
