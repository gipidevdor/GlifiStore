#pragma once

#if (defined(__APPLE__) + defined(__linux__) + defined(_WIN32)) != 1
#error Unsupported or ambiguous GlifiStore operating-system target
#endif

#if defined(__APPLE__)
#include <TargetConditionals.h>
#if !defined(TARGET_OS_OSX) || !TARGET_OS_OSX
#error GlifiStore currently admits macOS only among Apple operating-system targets
#endif
#if defined(TARGET_OS_MACCATALYST) && TARGET_OS_MACCATALYST
#error GlifiStore does not admit Mac Catalyst as macOS
#endif
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
#error GlifiStore does not admit iOS-family targets as macOS
#endif
#if defined(TARGET_OS_TV) && TARGET_OS_TV
#error GlifiStore does not admit tvOS as macOS
#endif
#if defined(TARGET_OS_WATCH) && TARGET_OS_WATCH
#error GlifiStore does not admit watchOS as macOS
#endif
#if defined(TARGET_OS_VISION) && TARGET_OS_VISION
#error GlifiStore does not admit visionOS as macOS
#endif
#endif

#include <string_view>

namespace glifistore::platform {

enum class OperatingSystem { macos, linux, windows };
enum class BackendFamily { posix, windows };
enum class SyncPrimitive { fsync, full_fsync, flush_file_buffers };
enum class DirectorySync { fsync, unqualified_noop };
enum class OffsetIo { positional, shared_seek };

#if defined(_WIN32)
inline constexpr OperatingSystem kOperatingSystem = OperatingSystem::windows;
inline constexpr std::string_view kOperatingSystemName = "windows";
inline constexpr BackendFamily kBackendFamily = BackendFamily::windows;
inline constexpr std::string_view kBackendFamilyName = "windows";
inline constexpr SyncPrimitive kFileSync = SyncPrimitive::flush_file_buffers;
inline constexpr DirectorySync kDirectorySync = DirectorySync::unqualified_noop;
inline constexpr OffsetIo kOffsetIo = OffsetIo::shared_seek;
#else
#if defined(__APPLE__)
inline constexpr OperatingSystem kOperatingSystem = OperatingSystem::macos;
inline constexpr std::string_view kOperatingSystemName = "macos";
inline constexpr SyncPrimitive kFileSync = SyncPrimitive::full_fsync;
#else
inline constexpr OperatingSystem kOperatingSystem = OperatingSystem::linux;
inline constexpr std::string_view kOperatingSystemName = "linux";
inline constexpr SyncPrimitive kFileSync = SyncPrimitive::fsync;
#endif
inline constexpr BackendFamily kBackendFamily = BackendFamily::posix;
inline constexpr std::string_view kBackendFamilyName = "posix";
inline constexpr DirectorySync kDirectorySync = DirectorySync::fsync;
inline constexpr OffsetIo kOffsetIo = OffsetIo::positional;
#endif

// These constants describe compiled operations, not live filesystem capabilities
// or a qualified physical-durability guarantee. ISA is deliberately independent.

} // namespace glifistore::platform
