// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#if !defined(__APPLE__) || defined(__linux__) || defined(_WIN32)
#error GlifiStore requires an unambiguous Apple macOS compiler target
#else
#include <TargetConditionals.h>
#if !defined(TARGET_OS_OSX) || !TARGET_OS_OSX
#error GlifiStore currently admits native macOS only among Apple operating-system targets
#endif
#if defined(TARGET_OS_MACCATALYST) && TARGET_OS_MACCATALYST
#error GlifiStore does not admit Mac Catalyst as native macOS
#endif
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
#error GlifiStore does not admit iOS-family targets as native macOS
#endif
#if defined(TARGET_OS_SIMULATOR) && TARGET_OS_SIMULATOR
#error GlifiStore does not admit Apple simulator targets as native macOS
#endif
#if defined(TARGET_OS_TV) && TARGET_OS_TV
#error GlifiStore does not admit tvOS as native macOS
#endif
#if defined(TARGET_OS_WATCH) && TARGET_OS_WATCH
#error GlifiStore does not admit watchOS as native macOS
#endif
#if defined(TARGET_OS_VISION) && TARGET_OS_VISION
#error GlifiStore does not admit visionOS as native macOS
#endif
#endif

#include <string_view>

namespace glifistore::platform {

enum class OperatingSystem { macos };
enum class BackendFamily { darwin };
enum class SyncPrimitive { full_fsync };
enum class DirectorySync { fsync };
enum class OffsetIo { positional };

inline constexpr OperatingSystem kOperatingSystem = OperatingSystem::macos;
inline constexpr std::string_view kOperatingSystemName = "macos";
inline constexpr BackendFamily kBackendFamily = BackendFamily::darwin;
inline constexpr std::string_view kBackendFamilyName = "darwin";
inline constexpr SyncPrimitive kFileSync = SyncPrimitive::full_fsync;
inline constexpr DirectorySync kDirectorySync = DirectorySync::fsync;
inline constexpr OffsetIo kOffsetIo = OffsetIo::positional;

// These constants describe compiled operations, not live filesystem capabilities
// or a qualified physical-durability guarantee. ISA is deliberately independent.

} // namespace glifistore::platform
