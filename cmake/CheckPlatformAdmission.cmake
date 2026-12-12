# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)
if(NOT DEFINED ROOT OR NOT EXISTS "${ROOT}/cmake/Platform.cmake")
    message(FATAL_ERROR "ROOT must identify the GlifiStore source checkout")
endif()
if(NOT DEFINED CXX_COMPILER OR NOT EXISTS "${CXX_COMPILER}")
    message(FATAL_ERROR "CXX_COMPILER must identify the configured native C++ compiler")
endif()

# These rejected configurations stop before any compiler probe. Requiring the
# intended diagnostic prevents unrelated script/SDK failures from counting.
function(expect_platform_rejection name diagnostic)
    execute_process(COMMAND "${CMAKE_COMMAND}" ${ARGN} -P "${ROOT}/cmake/Platform.cmake"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 10)
    if(status STREQUAL "0" OR NOT "${output}${error}" MATCHES "${diagnostic}")
        message(FATAL_ERROR "${name} did not reject at its platform guard: ${status}\n${output}${error}")
    endif()
endfunction()

foreach(target IN ITEMS Linux Windows Haiku iOS tvOS watchOS visionOS)
    expect_platform_rejection("target_${target}" "Apple-only and currently requires native macOS"
        -DCMAKE_CROSSCOMPILING=FALSE "-DCMAKE_SYSTEM_NAME=${target}")
endforeach()
expect_platform_rejection(cross_compilation "requires a native build"
    -DCMAKE_CROSSCOMPILING=TRUE -DCMAKE_SYSTEM_NAME=Darwin)

set(compiler_sdk)
if(DEFINED OSX_SYSROOT AND NOT OSX_SYSROOT STREQUAL "")
    if(IS_DIRECTORY "${OSX_SYSROOT}")
        set(selected_sdk "${OSX_SYSROOT}")
    else()
        find_program(XCRUN NAMES xcrun REQUIRED)
        execute_process(COMMAND "${XCRUN}" --sdk "${OSX_SYSROOT}" --show-sdk-path
            RESULT_VARIABLE sdk_status OUTPUT_VARIABLE selected_sdk
            ERROR_VARIABLE sdk_error OUTPUT_STRIP_TRAILING_WHITESPACE TIMEOUT 10)
        if(NOT sdk_status STREQUAL "0" OR NOT IS_DIRECTORY "${selected_sdk}")
            message(FATAL_ERROR
                "Cannot resolve selected macOS SDK '${OSX_SYSROOT}': ${sdk_status}\n${sdk_error}")
        endif()
    endif()
    list(APPEND compiler_sdk -isysroot "${selected_sdk}")
endif()

# Exercise the actual target header on the configured native compiler, then
# substitute only TargetConditionals to prove each independent family guard.
# Synthetic macros check rejection logic; they do not qualify another Apple SDK.
string(RANDOM LENGTH 16 ALPHABET 0123456789abcdef fixture_id)
set(work "${CMAKE_CURRENT_BINARY_DIR}/platform-admission-${fixture_id}")
file(MAKE_DIRECTORY "${work}")
file(WRITE "${work}/target.cpp" "#include <platform/target.hpp>\nstatic_assert(glifistore::platform::kOperatingSystem == glifistore::platform::OperatingSystem::macos);\nstatic_assert(glifistore::platform::kBackendFamily == glifistore::platform::BackendFamily::darwin);\n")

# Compiles the target-header fixture and checks admission or the expected rejection.
function(check_compiler name expected diagnostic)
    execute_process(COMMAND "${CXX_COMPILER}" ${compiler_sdk} -std=c++23 -fsyntax-only -x c++
            "-I${ROOT}/src" ${ARGN} "${work}/target.cpp"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
    set(failure "")
    if(expected STREQUAL "accept")
        if(NOT status STREQUAL "0")
            set(failure "${name} did not accept native macOS: ${status}\n${output}${error}")
        endif()
    elseif(status STREQUAL "0" OR NOT "${output}${error}" MATCHES "${diagnostic}")
        set(failure "${name} did not reject at its target-header guard: ${status}\n${output}${error}")
    endif()
    if(NOT failure STREQUAL "")
        file(REMOVE_RECURSE "${work}")
        message(FATAL_ERROR "${failure}")
    endif()
endfunction()

check_compiler(native_macos accept "")
check_compiler(non_apple reject "requires an unambiguous Apple macOS compiler target" -U__APPLE__)
check_compiler(ambiguous_linux reject "requires an unambiguous Apple macOS compiler target" -D__linux__=1)
check_compiler(ambiguous_windows reject "requires an unambiguous Apple macOS compiler target" -D_WIN32=1)

foreach(family IN ITEMS non_macos catalyst iphone simulator tv watch vision)
    set(header "${work}/${family}")
    file(MAKE_DIRECTORY "${header}")
    set(osx 1)
    set(catalyst 0)
    set(iphone 0)
    set(simulator 0)
    set(tv 0)
    set(watch 0)
    set(vision 0)
    if(family STREQUAL "non_macos")
        set(osx 0)
        set(diagnostic "currently admits native macOS only")
    else()
        set(${family} 1)
        if(family STREQUAL "catalyst")
            set(diagnostic "does not admit Mac Catalyst")
        elseif(family STREQUAL "iphone")
            set(diagnostic "does not admit iOS-family")
        elseif(family STREQUAL "simulator")
            set(diagnostic "does not admit Apple simulator")
        elseif(family STREQUAL "tv")
            set(diagnostic "does not admit tvOS")
        elseif(family STREQUAL "watch")
            set(diagnostic "does not admit watchOS")
        elseif(family STREQUAL "vision")
            set(diagnostic "does not admit visionOS")
        endif()
    endif()
    file(WRITE "${header}/TargetConditionals.h"
        "#pragma once\n#define TARGET_OS_MAC 1\n#define TARGET_OS_OSX ${osx}\n#define TARGET_OS_MACCATALYST ${catalyst}\n#define TARGET_OS_IPHONE ${iphone}\n#define TARGET_OS_SIMULATOR ${simulator}\n#define TARGET_OS_TV ${tv}\n#define TARGET_OS_WATCH ${watch}\n#define TARGET_OS_VISION ${vision}\n")
    check_compiler("apple_${family}" reject "${diagnostic}" "-I${header}")
endforeach()
file(REMOVE_RECURSE "${work}")
message(STATUS "Apple-only configuration and compiler target-header admission checks passed")
