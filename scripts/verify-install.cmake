# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)

# Verify an already-built tree without installing into the user's system prefix.
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(NOT DEFINED BUILD_DIR)
    set(BUILD_DIR "${ROOT}/build")
endif()
get_filename_component(BUILD_DIR "${BUILD_DIR}" ABSOLUTE BASE_DIR "${ROOT}")
if(NOT EXISTS "${BUILD_DIR}/CMakeCache.txt")
    message(FATAL_ERROR "Configure and build GlifiStore first: ${BUILD_DIR}")
endif()
load_cache("${BUILD_DIR}" READ_WITH_PREFIX SOURCE_
    CMAKE_HOME_DIRECTORY CMAKE_CXX_COMPILER CMAKE_BUILD_TYPE CMAKE_CONFIGURATION_TYPES CMAKE_GENERATOR
    CMAKE_GENERATOR_PLATFORM CMAKE_GENERATOR_TOOLSET CMAKE_MAKE_PROGRAM
    CMAKE_OSX_ARCHITECTURES CMAKE_OSX_DEPLOYMENT_TARGET CMAKE_OSX_SYSROOT
    CMAKE_TOOLCHAIN_FILE)
file(REAL_PATH "${ROOT}" ROOT_REAL)
file(REAL_PATH "${SOURCE_CMAKE_HOME_DIRECTORY}" SOURCE_REAL)
if(NOT ROOT_REAL STREQUAL SOURCE_REAL)
    message(FATAL_ERROR "BUILD_DIR must belong to this GlifiStore checkout")
endif()
if(NOT DEFINED CONFIG OR CONFIG STREQUAL "")
    if(SOURCE_CMAKE_BUILD_TYPE)
        set(CONFIG "${SOURCE_CMAKE_BUILD_TYPE}")
    else()
        set(CONFIG Debug)
    endif()
endif()

# Check the generated destinations before running an installer with write access.
set(LAYOUT_CONFIG "${CONFIG}")
if(NOT SOURCE_CMAKE_BUILD_TYPE AND NOT SOURCE_CMAKE_CONFIGURATION_TYPES)
    set(LAYOUT_CONFIG "")
endif()
if(LAYOUT_CONFIG MATCHES "[/;\r\n]")
    message(FATAL_ERROR "Invalid installed-package smoke configuration: ${LAYOUT_CONFIG}")
endif()
set(LAYOUT_FILE "${BUILD_DIR}/glifistore-install-layout-${LAYOUT_CONFIG}.txt")
if(NOT EXISTS "${LAYOUT_FILE}" OR IS_SYMLINK "${LAYOUT_FILE}" OR IS_DIRECTORY "${LAYOUT_FILE}")
    message(FATAL_ERROR "Reconfigure this build to obtain its install layout: ${LAYOUT_FILE}")
endif()
file(SIZE "${LAYOUT_FILE}" LAYOUT_BYTES)
if(LAYOUT_BYTES LESS 1 OR LAYOUT_BYTES GREATER 16384)
    message(FATAL_ERROR "Invalid generated install layout size: ${LAYOUT_FILE}")
endif()
file(READ "${LAYOUT_FILE}" LAYOUT LIMIT ${LAYOUT_BYTES})
if(NOT LAYOUT MATCHES "^bin=([^;\r\n]+)\nlib=([^;\r\n]+)\ninclude=([^;\r\n]+)\n$")
    message(FATAL_ERROR "Invalid generated install layout: ${LAYOUT_FILE}")
endif()
set(BIN_DIR "${CMAKE_MATCH_1}")
set(LIB_DIR "${CMAKE_MATCH_2}")
set(INCLUDE_DIR "${CMAKE_MATCH_3}")
foreach(DIR_VARIABLE IN ITEMS BIN_DIR LIB_DIR INCLUDE_DIR)
    cmake_path(IS_ABSOLUTE ${DIR_VARIABLE} ABSOLUTE_DESTINATION)
    cmake_path(NORMAL_PATH ${DIR_VARIABLE})
    if(ABSOLUTE_DESTINATION OR ${DIR_VARIABLE} MATCHES "^\\.\\.(/|$)")
        message(FATAL_ERROR "Installed-package smoke requires prefix-relative destinations: ${${DIR_VARIABLE}}")
    endif()
endforeach()

# Each invocation owns a new subtree. Failed outputs remain available for diagnosis.
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef RUN_ID)
set(WORK_DIR "${BUILD_DIR}/install-smoke-${RUN_ID}")
if(EXISTS "${WORK_DIR}" OR IS_SYMLINK "${WORK_DIR}")
    message(FATAL_ERROR "Smoke workspace already exists; run again: ${WORK_DIR}")
endif()
file(MAKE_DIRECTORY "${WORK_DIR}")

# Runs an install smoke step and retains its workspace if the command fails.
function(run_step NAME)
    message(STATUS "${NAME}")
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE STATUS)
    if(NOT STATUS STREQUAL "0")
        message(FATAL_ERROR "${NAME} failed (${STATUS}). Retained workspace: ${WORK_DIR}")
    endif()
endfunction()

run_step("Install into smoke workspace" "${CMAKE_COMMAND}" -E env --unset=DESTDIR --unset=CMAKE_INSTALL_MODE
    "${CMAKE_COMMAND}" --install "${BUILD_DIR}"
    --config "${CONFIG}" --prefix "${WORK_DIR}/prefix")

set(INSTALLED_CLI "${WORK_DIR}/prefix/${BIN_DIR}/glifistore")
if(NOT EXISTS "${INSTALLED_CLI}" OR IS_DIRECTORY "${INSTALLED_CLI}")
    message(FATAL_ERROR "Missing installed glifistore executable: ${INSTALLED_CLI}")
endif()
run_step("Start installed CLI" "${INSTALLED_CLI}" --help)

set(INSTALLED_PACKAGE_DIR "${WORK_DIR}/prefix/${LIB_DIR}/cmake/GlifiStore")
if(NOT EXISTS "${INSTALLED_PACKAGE_DIR}/GlifiStoreConfig.cmake")
    message(FATAL_ERROR "Missing installed GlifiStore configuration: ${INSTALLED_PACKAGE_DIR}")
endif()

# Reject unsupported consumers before imported targets or dependencies are used.
# Script-mode package lookup isolates the product guard from unrelated toolchains.
set(REJECT_PROBE "${WORK_DIR}/reject-platform.cmake")
file(WRITE "${REJECT_PROBE}" "find_package(GlifiStore CONFIG REQUIRED)\n")
foreach(REJECTED_TARGET IN ITEMS Linux Windows iOS tvOS watchOS visionOS)
    execute_process(COMMAND "${CMAKE_COMMAND}"
        "-DGlifiStore_DIR=${INSTALLED_PACKAGE_DIR}"
        "-DCMAKE_SYSTEM_NAME=${REJECTED_TARGET}" -DCMAKE_CROSSCOMPILING=FALSE
        -P "${REJECT_PROBE}"
        RESULT_VARIABLE REJECT_STATUS OUTPUT_VARIABLE REJECT_OUTPUT ERROR_VARIABLE REJECT_ERROR
        TIMEOUT 10)
    if(REJECT_STATUS STREQUAL "0" OR
            NOT "${REJECT_OUTPUT}${REJECT_ERROR}" MATCHES "GlifiStore is Apple-only")
        message(FATAL_ERROR "Installed package did not reject ${REJECTED_TARGET} at its platform guard: ${REJECT_STATUS}\n${REJECT_OUTPUT}${REJECT_ERROR}")
    endif()
endforeach()
execute_process(COMMAND "${CMAKE_COMMAND}"
    "-DGlifiStore_DIR=${INSTALLED_PACKAGE_DIR}"
    -DCMAKE_SYSTEM_NAME=Darwin -DCMAKE_CROSSCOMPILING=TRUE -P "${REJECT_PROBE}"
    RESULT_VARIABLE REJECT_STATUS OUTPUT_VARIABLE REJECT_OUTPUT ERROR_VARIABLE REJECT_ERROR
    TIMEOUT 10)
if(REJECT_STATUS STREQUAL "0" OR
        NOT "${REJECT_OUTPUT}${REJECT_ERROR}" MATCHES "GlifiStore is Apple-only")
    message(FATAL_ERROR "Installed package did not reject a cross-build at its platform guard: ${REJECT_STATUS}\n${REJECT_OUTPUT}${REJECT_ERROR}")
endif()
message(STATUS "Installed package rejected six unsupported OS targets and a cross-build")

set(CONSUMER_OPTIONS
    -G "${SOURCE_CMAKE_GENERATOR}"
    "-DCMAKE_CXX_COMPILER=${SOURCE_CMAKE_CXX_COMPILER}"
    "-DCMAKE_BUILD_TYPE=${CONFIG}"
    "-DCMAKE_PREFIX_PATH=${WORK_DIR}/prefix"
    "-DGlifiStore_DIR=${INSTALLED_PACKAGE_DIR}"
    -DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF
    -DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF)
foreach(VARIABLE IN ITEMS CMAKE_MAKE_PROGRAM CMAKE_OSX_ARCHITECTURES
        CMAKE_OSX_DEPLOYMENT_TARGET CMAKE_OSX_SYSROOT CMAKE_TOOLCHAIN_FILE)
    if(SOURCE_${VARIABLE})
        list(APPEND CONSUMER_OPTIONS "-D${VARIABLE}=${SOURCE_${VARIABLE}}")
    endif()
endforeach()
if(SOURCE_CMAKE_GENERATOR_PLATFORM)
    list(APPEND CONSUMER_OPTIONS -A "${SOURCE_CMAKE_GENERATOR_PLATFORM}")
endif()
if(SOURCE_CMAKE_GENERATOR_TOOLSET)
    list(APPEND CONSUMER_OPTIONS -T "${SOURCE_CMAKE_GENERATOR_TOOLSET}")
endif()
# Prove a wrong Apple SDK family cannot pass package discovery with a Darwin label.
set(SDK_PROBE "${WORK_DIR}/sdk-probe")
file(MAKE_DIRECTORY "${SDK_PROBE}")
file(WRITE "${SDK_PROBE}/TargetConditionals.h"
    "#define TARGET_OS_OSX 0\n#define TARGET_OS_IPHONE 1\n#define TARGET_OS_MACCATALYST 0\n#define TARGET_OS_SIMULATOR 0\n")
file(WRITE "${SDK_PROBE}/CMakeLists.txt"
    "cmake_minimum_required(VERSION 3.25)\nproject(RejectedSdk LANGUAGES CXX)\nfind_package(GlifiStore CONFIG REQUIRED)\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -S "${SDK_PROBE}" -B "${SDK_PROBE}/build"
    ${CONSUMER_OPTIONS} "-DCMAKE_REQUIRED_INCLUDES=${SDK_PROBE}"
    RESULT_VARIABLE SDK_STATUS OUTPUT_VARIABLE SDK_OUTPUT ERROR_VARIABLE SDK_ERROR TIMEOUT 60)
if(SDK_STATUS STREQUAL "0" OR
        NOT "${SDK_OUTPUT}${SDK_ERROR}" MATCHES "compiler/SDK must target native macOS")
    message(FATAL_ERROR "Installed package did not reject a mismatched Apple SDK at its compiler guard: ${SDK_STATUS}\n${SDK_OUTPUT}${SDK_ERROR}")
endif()
message(STATUS "Installed package rejected a synthetic non-macOS Apple SDK family")

run_step("Configure standalone installed-package consumer" "${CMAKE_COMMAND}"
    -S "${ROOT}/examples/quickstart" -B "${WORK_DIR}/consumer" ${CONSUMER_OPTIONS})
run_step("Build standalone consumer" "${CMAKE_COMMAND}" --build "${WORK_DIR}/consumer"
    --config "${CONFIG}" --parallel 3)
run_step("Run standalone consumer" "${CMAKE_CTEST_COMMAND}" --test-dir "${WORK_DIR}/consumer"
    -C "${CONFIG}" --output-on-failure --no-tests=error --timeout 30)

file(REMOVE_RECURSE "${WORK_DIR}")
message(STATUS "Installed-package smoke test passed; temporary workspace removed")
