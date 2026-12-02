// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

#include <filesystem>

namespace glifistore::storage::paged {

/// Publish an independently verified staged main from a reserved private namespace.
/// The stage is in a private subdirectory of the destination's parent. The caller
/// retains the source admission and owns staging cleanup, including on indeterminate.
[[nodiscard]] Result<void> publish_verified_import_stage(const std::filesystem::path& staged_main,
                                                         const std::filesystem::path& destination,
                                                         const Anchor& verified_anchor);

} // namespace glifistore::storage::paged
