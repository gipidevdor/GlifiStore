#pragma once

#include "platform/darwin_file.hpp"
#include "platform/target.hpp"

namespace glifistore::platform {

using NativeFileBackend = detail::DarwinFile;
inline constexpr bool kDurableNewFileNames = true;

[[nodiscard]] inline Result<void> backend_sync_parent(const std::filesystem::path& path) {
    return detail::darwin_sync_parent(path);
}

[[nodiscard]] inline Result<void> backend_install_new(const std::filesystem::path& staged,
                                                      const std::filesystem::path& target) {
    return detail::darwin_install_new(staged, target);
}

} // namespace glifistore::platform
