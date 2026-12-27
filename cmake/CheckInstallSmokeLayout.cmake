# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)

set(smoke "${ROOT}/scripts/verify-install.cmake")
if(NOT EXISTS "${smoke}" OR NOT IS_DIRECTORY "${BINARY_DIR}")
    message(FATAL_ERROR "Set ROOT to the source checkout and BINARY_DIR to a scratch directory")
endif()
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef fixture_id)
set(fixture "${BINARY_DIR}/install-layout-${fixture_id}")
if(EXISTS "${fixture}" OR IS_SYMLINK "${fixture}")
    message(FATAL_ERROR "Install fixture already exists: ${fixture}")
endif()
file(MAKE_DIRECTORY "${fixture}/build")
set(fixture_build "${fixture}/build")
set(cache "${fixture_build}/CMakeCache.txt")
set(layout "${fixture_build}/glifistore-install-layout-Debug.txt")
set(marker "${fixture_build}/installer-ran")

# Use the real CMake install launcher with a private install script and no compiled targets.
file(WRITE "${fixture_build}/cmake_install.cmake" [=[
file(WRITE "${CMAKE_CURRENT_LIST_DIR}/installer-ran" "${CMAKE_INSTALL_PREFIX}\n")
if(DEFINED ENV{DESTDIR} OR DEFINED ENV{CMAKE_INSTALL_MODE})
    message(FATAL_ERROR "Install fixture inherited package installation overrides")
endif()
set(cli "${CMAKE_INSTALL_PREFIX}/tools/bin folder/glifistore")
file(WRITE "${cli}" "#!/bin/sh\ntest \"$1\" = --help && echo 'fixture CLI received --help'\n")
file(CHMOD "${cli}" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
]=])

function(expect_rejection name diagnostic)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DBUILD_DIR=${fixture_build}" -P "${smoke}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 5)
    file(GLOB stages "${fixture_build}/install-smoke-*")
    if(NOT status STREQUAL "1" OR NOT "${output}${error}" MATCHES "${diagnostic}"
            OR EXISTS "${marker}" OR stages)
        message(FATAL_ERROR "${name} crossed install admission (${status}); fixture retained at ${fixture}\n${output}${error}")
    endif()
endfunction()

file(WRITE "${cache}" "CMAKE_HOME_DIRECTORY:INTERNAL=${ROOT}\nCMAKE_BUILD_TYPE:STRING=Debug\n")
expect_rejection(missing_layout "Reconfigure this build")
file(WRITE "${layout}" "bin=tools/bin folder\nlib=\ninclude=include\n")
expect_rejection(empty_destination "Invalid generated install layout")
file(WRITE "${layout}" "bin=tools/bin folder\nlib=${fixture}/outside smoke\ninclude=include\n")
expect_rejection(absolute_destination "requires prefix-relative destinations")
file(WRITE "${layout}" "bin=tools/bin folder\nlib=lib folder\ninclude=nested/../../outside\n")
expect_rejection(parent_traversal "requires prefix-relative destinations")

# The fake installation has a CLI and deliberately omits the package configuration.
# The verifier must launch the CLI and report the absent package at the selected path.
file(REMOVE "${layout}")
file(WRITE "${fixture_build}/glifistore-install-layout-.txt"
    "bin=tools/bin folder\nlib=lib folder\ninclude=include\n")
file(WRITE "${cache}" "CMAKE_HOME_DIRECTORY:INTERNAL=${ROOT}\nCMAKE_BUILD_TYPE:STRING=\n")
set(foreign_stage "${fixture}/foreign stage")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "DESTDIR=${foreign_stage}" CMAKE_INSTALL_MODE=ABS_SYMLINK
    "${CMAKE_COMMAND}" "-DBUILD_DIR=${fixture_build}" -P "${smoke}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 5)
if(NOT status STREQUAL "1"
        OR NOT output MATCHES "fixture CLI received --help"
        OR NOT error MATCHES "Missing installed GlifiStore configuration:"
        OR NOT error MATCHES "lib[ \t\r\n]+folder/cmake/GlifiStore"
        OR NOT EXISTS "${marker}" OR EXISTS "${foreign_stage}")
    message(FATAL_ERROR "Isolated staging failed (${status}); fixture retained at ${fixture}\n${output}${error}")
endif()
file(GLOB stages "${fixture_build}/install-smoke-*/prefix")
list(LENGTH stages stage_count)
file(READ "${marker}" marker_prefix)
string(STRIP "${marker_prefix}" marker_prefix)
if(NOT stage_count EQUAL 1 OR NOT marker_prefix STREQUAL stages)
    message(FATAL_ERROR "Install prefix escaped the smoke workspace; fixture retained at ${fixture}")
endif()

file(REMOVE_RECURSE "${fixture}")
message(STATUS "Install smoke rejected escaping layouts and isolated the native install child")
