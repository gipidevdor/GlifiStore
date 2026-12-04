# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

# Native target admission; compiler headers remain private to src/platform/.
# This reports implementation selection, never platform/durability qualification.
if(CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR
        "GlifiStore currently requires a native build: grammar/audit generators must run on the build host. Cross-compilation needs a verified host-tool or target-runner contract.")
endif()

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    message(FATAL_ERROR
        "GlifiStore is Apple-only and currently requires native macOS; target '${CMAKE_SYSTEM_NAME}' is not admitted. Other Apple OS families require their own SDK and runtime contracts.")
endif()
set(GLIFISTORE_TARGET_OS macos)
set(GLIFISTORE_TARGET_BACKEND darwin)
set(platform_priority "Apple-only product; native macOS admission")

set(platform_architectures "${CMAKE_SYSTEM_PROCESSOR}")
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
    set(platform_architectures "${CMAKE_OSX_ARCHITECTURES}")
endif()
message(STATUS
    "GlifiStore target: ${GLIFISTORE_TARGET_OS}; architecture(s): ${platform_architectures}; VFS: ${GLIFISTORE_TARGET_BACKEND}; ${platform_priority}")

include(CheckCXXSourceCompiles)
# Checks that the configured platform matches the real compiler and SDK target.
function(glifistore_verify_platform)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    set(CMAKE_REQUIRED_INCLUDES "${PROJECT_SOURCE_DIR}/src")
    # Check the real compiler/SDK target, including Apple OS-family distinctions.
    # Always refresh this small compile-only probe when reconfiguring.
    unset(GLIFISTORE_COMPILER_TARGET_MATCHES CACHE)
    check_cxx_source_compiles("
#include <platform/target.hpp>
static_assert(glifistore::platform::kOperatingSystem ==
              glifistore::platform::OperatingSystem::${GLIFISTORE_TARGET_OS});
int main() { return 0; }
" GLIFISTORE_COMPILER_TARGET_MATCHES)
    if(NOT GLIFISTORE_COMPILER_TARGET_MATCHES)
        message(FATAL_ERROR
            "Configured GlifiStore OS '${GLIFISTORE_TARGET_OS}' disagrees with the compiler/SDK target, or the target is not an admitted native platform. See the platform probe diagnostics.")
    endif()
endfunction()

glifistore_verify_platform()
