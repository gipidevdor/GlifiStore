# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
include("${ROOT}/scripts/check-documentation.cmake")
find_program(DOXYGEN NAMES doxygen REQUIRED)
find_program(DOT NAMES dot REQUIRED)
set(PAGES_BUILD "${ROOT}/build")
set(PAGES_PUBLISHED "${PAGES_BUILD}/pages")
if(DEFINED SOURCE_REVISION)
    string(LENGTH "${SOURCE_REVISION}" REVISION_LENGTH)
    if(NOT REVISION_LENGTH EQUAL 40 OR NOT SOURCE_REVISION MATCHES "^[0-9a-f]+$")
        message(FATAL_ERROR "SOURCE_REVISION must be the full source commit SHA")
    endif()
endif()

# Generate and validate a complete site before moving the last accepted output.
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef stage_id)
set(PAGES_STAGE "${PAGES_BUILD}/pages-stage-${stage_id}")
if(EXISTS "${PAGES_STAGE}" OR IS_SYMLINK "${PAGES_STAGE}")
    message(FATAL_ERROR "Pages workspace already exists: ${PAGES_STAGE}")
endif()
set(PAGES_OUTPUT "${PAGES_STAGE}/site")

function(pages_fail diagnostic)
    file(REMOVE_RECURSE "${PAGES_STAGE}")
    message(FATAL_ERROR "${diagnostic}")
endfunction()

message(STATUS "Preparing Pages output in ${PAGES_STAGE}")
execute_process(COMMAND "${CMAKE_COMMAND}"
    "-DROOT=${ROOT}" "-DPAGES_STAGE=${PAGES_STAGE}"
    "-DDOXYGEN=${DOXYGEN}" "-DDOT=${DOT}" "-DSOURCE_REVISION=${SOURCE_REVISION}"
    -P "${CMAKE_CURRENT_LIST_DIR}/generate-pages.cmake" RESULT_VARIABLE GENERATION_STATUS)
if(NOT GENERATION_STATUS STREQUAL "0")
    pages_fail("Pages generation failed: ${GENERATION_STATUS}")
endif()

# Concurrent generation is private. Serialize only replacement of the public directory.
set(PAGES_LOCK "${PAGES_BUILD}/.pages-install.lock")
if(IS_SYMLINK "${PAGES_LOCK}" OR IS_DIRECTORY "${PAGES_LOCK}")
    pages_fail("Invalid Pages installation lock: ${PAGES_LOCK}")
endif()
file(LOCK "${PAGES_LOCK}" GUARD PROCESS TIMEOUT 20 RESULT_VARIABLE LOCK_STATUS)
if(NOT LOCK_STATUS STREQUAL "0")
    pages_fail("Unable to lock Pages installation: ${LOCK_STATUS}")
endif()
if(IS_SYMLINK "${PAGES_PUBLISHED}" OR
        (EXISTS "${PAGES_PUBLISHED}" AND NOT IS_DIRECTORY "${PAGES_PUBLISHED}"))
    pages_fail("Pages publication path must be a directory: ${PAGES_PUBLISHED}")
endif()

set(PAGES_PREVIOUS "${PAGES_STAGE}/previous")
if(EXISTS "${PAGES_PUBLISHED}")
    file(RENAME "${PAGES_PUBLISHED}" "${PAGES_PREVIOUS}" RESULT MOVE_STATUS)
    if(NOT MOVE_STATUS STREQUAL "0")
        pages_fail("Could not move the previous Pages output: ${MOVE_STATUS}")
    endif()
endif()
file(RENAME "${PAGES_OUTPUT}" "${PAGES_PUBLISHED}" RESULT INSTALL_STATUS)
if(NOT INSTALL_STATUS STREQUAL "0")
    if(EXISTS "${PAGES_PREVIOUS}")
        file(RENAME "${PAGES_PREVIOUS}" "${PAGES_PUBLISHED}" RESULT RESTORE_STATUS)
        if(NOT RESTORE_STATUS STREQUAL "0")
            message(FATAL_ERROR "Pages installation failed (${INSTALL_STATUS}). Previous site retained at ${PAGES_PREVIOUS} (${RESTORE_STATUS})")
        endif()
    endif()
    pages_fail("Pages installation failed: ${INSTALL_STATUS}")
endif()
file(LOCK "${PAGES_LOCK}" RELEASE)
file(REMOVE_RECURSE "${PAGES_STAGE}")
message(STATUS "GlifiStore site, llms.txt, runtime guide and C++ API generated in ${PAGES_PUBLISHED}")
