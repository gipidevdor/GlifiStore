// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "platform/darwin_file.hpp"
#include "platform/private_scratch.hpp"
#include "platform/target.hpp"

namespace glifistore::platform {

using NativeFileBackend = detail::DarwinFile;

/// Synchronize the directory that owns the native path entry.
[[nodiscard]] inline Result<void> backend_sync_parent(const std::filesystem::path& path) {
    return detail::darwin_sync_parent(path);
}

/// Publish a staged inode through the backend's exclusive install operation.
[[nodiscard]] inline Result<void> backend_install_new(const std::filesystem::path& staged,
                                                      const std::filesystem::path& target) {
    return detail::darwin_install_new(staged, target);
}

} // namespace glifistore::platform
