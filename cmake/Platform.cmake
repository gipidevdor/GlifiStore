# Native target admission; compiler headers remain private to src/platform/.
# This reports implementation selection, never platform/durability qualification.
if(CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR
        "GlifiStore currently requires a native build: grammar/audit generators must run on the build host. Cross-compilation needs a verified host-tool or target-runner contract.")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(GLIFISTORE_TARGET_OS macos)
    set(GLIFISTORE_TARGET_BACKEND posix)
    set(platform_priority "current optimization and verification priority")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(GLIFISTORE_TARGET_OS linux)
    set(GLIFISTORE_TARGET_BACKEND posix)
    set(platform_priority "experimental source path; native qualification deferred")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    set(GLIFISTORE_TARGET_OS windows)
    set(GLIFISTORE_TARGET_BACKEND windows)
    set(platform_priority "experimental source path; native qualification deferred")
else()
    message(FATAL_ERROR
        "No admitted GlifiStore native backend for target '${CMAKE_SYSTEM_NAME}'. Add a platform adapter and its contract before enabling this target.")
endif()

set(platform_architectures "${CMAKE_SYSTEM_PROCESSOR}")
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
    set(platform_architectures "${CMAKE_OSX_ARCHITECTURES}")
endif()
message(STATUS
    "GlifiStore target: ${GLIFISTORE_TARGET_OS}; architecture(s): ${platform_architectures}; VFS: ${GLIFISTORE_TARGET_BACKEND}; ${platform_priority}")

include(CheckCXXSourceCompiles)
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
