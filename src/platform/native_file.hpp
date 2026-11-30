#pragma once

#include "platform/target.hpp"

#if defined(_WIN32)
#include "platform/windows_file.hpp"
#else
#include "platform/posix_file.hpp"
#endif

namespace glifistore::platform {

#if defined(_WIN32)
using NativeFileBackend = detail::WindowsFile;
inline constexpr bool kDurableNewFileNames = false;

[[nodiscard]] inline Result<void> backend_sync_parent(const std::filesystem::path& path) {
    return detail::windows_sync_parent(path);
}

[[nodiscard]] inline Result<void> backend_install_new(const std::filesystem::path&,
                                                      const std::filesystem::path&) {
    return std::unexpected(Error{ErrorCode::unsupported, "durable file installation is unavailable"});
}
#else
using NativeFileBackend = detail::PosixFile;
inline constexpr bool kDurableNewFileNames = true;

[[nodiscard]] inline Result<void> backend_sync_parent(const std::filesystem::path& path) {
    return detail::posix_sync_parent(path);
}

[[nodiscard]] inline Result<void> backend_install_new(const std::filesystem::path& staged,
                                                      const std::filesystem::path& target) {
    return detail::posix_install_new(staged, target);
}
#endif

} // namespace glifistore::platform
