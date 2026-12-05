// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>

namespace glifistore::storage {

/// Maximum logical image admitted by the v2 snapshot container and its catalog codec.
inline constexpr std::size_t kMaxSnapshotImageBytes = 320 * 1024 * 1024;

} // namespace glifistore::storage
