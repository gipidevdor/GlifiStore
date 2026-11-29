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

[[nodiscard]] inline Result<void> backend_sync_parent(const std::filesystem::path& path) {
    return detail::windows_sync_parent(path);
}
#else
using NativeFileBackend = detail::PosixFile;

[[nodiscard]] inline Result<void> backend_sync_parent(const std::filesystem::path& path) {
    return detail::posix_sync_parent(path);
}
#endif

} // namespace glifistore::platform
