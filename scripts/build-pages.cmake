# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
include("${ROOT}/scripts/check-documentation.cmake")
find_program(DOXYGEN NAMES doxygen REQUIRED)
find_program(DOT NAMES dot REQUIRED)
set(PAGES_BUILD "${ROOT}/build")
set(PAGES_PUBLISHED "${PAGES_BUILD}/pages")
set(REPOSITORY "https://github.com/gipidevdor/GlifiStore")

if(DEFINED SOURCE_REVISION)
    string(LENGTH "${SOURCE_REVISION}" REVISION_LENGTH)
    if(NOT REVISION_LENGTH EQUAL 40 OR NOT SOURCE_REVISION MATCHES "^[0-9a-f]+$")
        message(FATAL_ERROR "SOURCE_REVISION must be the full source commit SHA")
    endif()
    set(SOURCE_REF "${SOURCE_REVISION}")
    set(SOURCE_NOTE "Published from [source revision ${SOURCE_REF}](${REPOSITORY}/tree/${SOURCE_REF}).")
else()
    set(SOURCE_REF main)
    set(SOURCE_NOTE "Local documentation preview. Repository links point to main; this preview may include uncommitted changes.")
endif()

set(SOURCE_URL "${REPOSITORY}/tree/${SOURCE_REF}")
if(NOT EXISTS "${ROOT}/site/index.html" OR NOT EXISTS "${ROOT}/site/site.css")
    message(FATAL_ERROR "The branded site sources are missing")
endif()

# Resolve repository-relative README links against the exact published revision.
# Design documents and evidence stay in GitHub, preserving their relative links.
file(READ "${ROOT}/README.md" MAINPAGE)
# Doxygen reuses the first H1 in navigation labels; an image here overlaps the tree.
string(CONCAT GUIDE_LINKS
    "@ref runtime_architecture \"Runtime architecture\" · "
    "@ref database_schema \"Database schema\" · "
    "@ref storage_format \"File format and recovery\" · "
    "@ref cpp_api \"C++ API\"")
string(REGEX REPLACE "^[ \t\r\n]*#[ \t]+[^\r\n]*" "# GlifiStore\n\n${GUIDE_LINKS}" MAINPAGE "${MAINPAGE}")
string(REGEX REPLACE "\\]\\(([A-Za-z0-9_.-][A-Za-z0-9_./-]*)\\)"
    "](${REPOSITORY}/blob/${SOURCE_REF}/\\1)" MAINPAGE "${MAINPAGE}")
string(REPLACE "src=\"docs/assets/" "src=\"../assets/" MAINPAGE "${MAINPAGE}")
string(APPEND MAINPAGE "\n\n---\n\n${SOURCE_NOTE}\n")

# Generate and validate a complete site before moving the last accepted output.
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef stage_id)
set(PAGES_STAGE "${PAGES_BUILD}/pages-stage-${stage_id}")
if(EXISTS "${PAGES_STAGE}" OR IS_SYMLINK "${PAGES_STAGE}")
    message(FATAL_ERROR "Pages workspace already exists: ${PAGES_STAGE}")
endif()
set(PAGES_WORK "${PAGES_STAGE}/work")
set(PAGES_OUTPUT "${PAGES_STAGE}/site")
set(PAGES_API_OUTPUT "${PAGES_OUTPUT}/api")
set(PAGES_MAINPAGE "${PAGES_WORK}/README.md")
set(PAGES_DIAGRAMS "${PAGES_WORK}/diagrams")
message(STATUS "Preparing Pages output in ${PAGES_STAGE}")
file(MAKE_DIRECTORY "${PAGES_DIAGRAMS}" "${PAGES_API_OUTPUT}")
foreach(DIAGRAM IN ITEMS runtime commit catalog snapshot-layout)
    execute_process(COMMAND "${DOT}" -Tsvg "${ROOT}/docs/doxygen/diagrams/${DIAGRAM}.dot"
        OUTPUT_FILE "${PAGES_DIAGRAMS}/${DIAGRAM}.svg" COMMAND_ERROR_IS_FATAL ANY)
endforeach()
file(WRITE "${PAGES_MAINPAGE}" "${MAINPAGE}")
configure_file("${ROOT}/docs/Doxyfile.in" "${PAGES_WORK}/Doxyfile" @ONLY)
execute_process(COMMAND "${DOXYGEN}" --version COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${DOT}" -V COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${DOXYGEN}" "${PAGES_WORK}/Doxyfile"
    WORKING_DIRECTORY "${ROOT}" COMMAND_ERROR_IS_FATAL ANY)
foreach(PAGE IN ITEMS index runtime_architecture database_schema storage_format group__cpp__api)
    if(NOT EXISTS "${PAGES_API_OUTPUT}/${PAGE}.html" OR IS_DIRECTORY "${PAGES_API_OUTPUT}/${PAGE}.html")
        message(FATAL_ERROR "Doxygen did not generate ${PAGE}.html")
    endif()
endforeach()
configure_file("${ROOT}/site/index.html" "${PAGES_OUTPUT}/index.html" @ONLY)
configure_file("${ROOT}/site/site.css" "${PAGES_OUTPUT}/site.css" COPYONLY)
file(COPY "${ROOT}/docs/assets/" DESTINATION "${PAGES_OUTPUT}/assets")
file(COPY "${ROOT}/design/icon-composer/GlifiStore-Icon-Composer.zip"
    DESTINATION "${PAGES_OUTPUT}/assets")
file(WRITE "${PAGES_OUTPUT}/.nojekyll" "")

# Concurrent generation is private. Serialize only replacement of the public directory.
set(PAGES_LOCK "${PAGES_BUILD}/.pages-install.lock")
if(IS_SYMLINK "${PAGES_LOCK}" OR IS_DIRECTORY "${PAGES_LOCK}")
    message(FATAL_ERROR "Invalid Pages installation lock: ${PAGES_LOCK}")
endif()
file(LOCK "${PAGES_LOCK}" GUARD PROCESS TIMEOUT 20 RESULT_VARIABLE LOCK_STATUS)
if(NOT LOCK_STATUS STREQUAL "0")
    message(FATAL_ERROR "Unable to lock Pages installation: ${LOCK_STATUS}")
endif()
if(IS_SYMLINK "${PAGES_PUBLISHED}" OR
        (EXISTS "${PAGES_PUBLISHED}" AND NOT IS_DIRECTORY "${PAGES_PUBLISHED}"))
    message(FATAL_ERROR "Pages publication path must be a directory: ${PAGES_PUBLISHED}")
endif()

set(PAGES_PREVIOUS "${PAGES_STAGE}/previous")
if(EXISTS "${PAGES_PUBLISHED}")
    file(RENAME "${PAGES_PUBLISHED}" "${PAGES_PREVIOUS}" RESULT MOVE_STATUS)
    if(NOT MOVE_STATUS STREQUAL "0")
        message(FATAL_ERROR "Could not move the previous Pages output: ${MOVE_STATUS}")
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
    message(FATAL_ERROR "Pages installation failed: ${INSTALL_STATUS}")
endif()
file(LOCK "${PAGES_LOCK}" RELEASE)
file(REMOVE_RECURSE "${PAGES_STAGE}")
message(STATUS "Apple product site, runtime guide and C++ API generated in ${PAGES_PUBLISHED}")
