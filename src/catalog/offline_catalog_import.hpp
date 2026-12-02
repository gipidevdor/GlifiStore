// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/file.hpp"

#include <cstdint>
#include <filesystem>

namespace glifistore::detail {

struct OfflineImportLimits {
    std::uint64_t source_scratch_bytes = std::uint64_t{2} << 30;
    storage::paged::Limits stage;
};

/// Converts and verifies a legacy source under exclusive admission. The caller
/// reserves the destination namespace for the duration of this synchronous call.
/// A successful result identifies the installed Paged file. After an indeterminate
/// result, inspect the destination before retrying.
[[nodiscard]] Result<storage::paged::Anchor> import_legacy_catalog(const std::filesystem::path& source,
                                                                   const std::filesystem::path& destination,
                                                                   storage::paged::Identity identity,
                                                                   OfflineImportLimits limits = {});

} // namespace glifistore::detail
