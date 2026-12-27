# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)
set(REPOSITORY "https://github.com/gipidevdor/GlifiStore")

if(NOT SOURCE_REVISION STREQUAL "")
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
    "@ref architecture_book \"Architecture book\" · "
    "@ref usage_guide \"First session\" · "
    "@ref runtime_architecture \"Runtime architecture\" · "
    "@ref database_schema \"Database schema\" · "
    "@ref storage_format \"File format and recovery\" · "
    "@ref performance \"Performance\" · "
    "@ref cpp_api \"C++ API\"")
string(REGEX REPLACE "^[ \t\r\n]*#[ \t]+[^\r\n]*" "# GlifiStore\n\n${GUIDE_LINKS}" MAINPAGE "${MAINPAGE}")
string(REGEX REPLACE "\\]\\(([A-Za-z0-9_.-][A-Za-z0-9_./-]*(#[A-Za-z0-9_.%-]+)?)\\)"
    "](${REPOSITORY}/blob/${SOURCE_REF}/\\1)" MAINPAGE "${MAINPAGE}")
string(REPLACE "src=\"docs/assets/" "src=\"../assets/" MAINPAGE "${MAINPAGE}")
string(APPEND MAINPAGE "\n\n---\n\n${SOURCE_NOTE}\n")

set(PAGES_OUTPUT "${PAGES_STAGE}/site")
set(PAGES_WORK "${PAGES_STAGE}/work")
set(PAGES_API_OUTPUT "${PAGES_OUTPUT}/api")
set(PAGES_MAINPAGE "${PAGES_WORK}/README.md")
set(PAGES_PERFORMANCE_REPORT "${PAGES_WORK}/performance-results.md")
set(PAGES_DIAGRAMS "${PAGES_WORK}/diagrams")
set(PAGES_GUIDES "${PAGES_WORK}/guides")
file(MAKE_DIRECTORY "${PAGES_DIAGRAMS}" "${PAGES_GUIDES}" "${PAGES_API_OUTPUT}")

# The source policy has admitted the guides. Stage each once so repository
# links to the current source follow the selected revision, while historical
# observations already linked to an immutable commit keep their identity.
file(GLOB_RECURSE GUIDE_SOURCES LIST_DIRECTORIES false
    "${ROOT}/docs/doxygen/*.md" "${ROOT}/docs/doxygen/*.dox")
foreach(GUIDE IN LISTS GUIDE_SOURCES)
    file(RELATIVE_PATH GUIDE_NAME "${ROOT}/docs/doxygen" "${GUIDE}")
    get_filename_component(GUIDE_DIRECTORY "${PAGES_GUIDES}/${GUIDE_NAME}" DIRECTORY)
    file(MAKE_DIRECTORY "${GUIDE_DIRECTORY}")
    file(READ "${GUIDE}" GUIDE_TEXT)
    string(REPLACE "${REPOSITORY}/blob/main/" "${REPOSITORY}/blob/${SOURCE_REF}/"
        GUIDE_TEXT "${GUIDE_TEXT}")
    string(REPLACE "${REPOSITORY}/tree/main/" "${REPOSITORY}/tree/${SOURCE_REF}/"
        GUIDE_TEXT "${GUIDE_TEXT}")
    file(WRITE "${PAGES_GUIDES}/${GUIDE_NAME}" "${GUIDE_TEXT}")
endforeach()

# The accepted registry defines the report to publish; do not infer recency from
# filenames or modification times. Retained raw evidence stays in GitHub.
file(READ "${ROOT}/engineering/benchmark-retention.json" PERFORMANCE_REGISTRY)
string(JSON PERFORMANCE_DIRECTORY GET "${PERFORMANCE_REGISTRY}" campaigns 0 directory)
if(NOT PERFORMANCE_DIRECTORY MATCHES "^engineering/evidence/[A-Za-z0-9][A-Za-z0-9_.-]*$" OR
        NOT IS_DIRECTORY "${ROOT}/${PERFORMANCE_DIRECTORY}" OR
        IS_SYMLINK "${ROOT}/${PERFORMANCE_DIRECTORY}")
    message(FATAL_ERROR "Invalid retained performance campaign directory")
endif()
set(PERFORMANCE_SOURCE "${ROOT}/${PERFORMANCE_DIRECTORY}/results.md")
set(PERFORMANCE_URL "${REPOSITORY}/blob/${SOURCE_REF}/${PERFORMANCE_DIRECTORY}")
if(IS_DIRECTORY "${PERFORMANCE_SOURCE}" OR IS_SYMLINK "${PERFORMANCE_SOURCE}")
    message(FATAL_ERROR "Invalid retained performance report")
elseif(EXISTS "${PERFORMANCE_SOURCE}")
    file(READ "${PERFORMANCE_SOURCE}" PERFORMANCE_REPORT)
    if(NOT PERFORMANCE_REPORT MATCHES "^[ \t\r\n]*#[ \t]+[^\r\n]+")
        message(FATAL_ERROR "Retained performance report is missing its title")
    endif()
    string(REGEX REPLACE "^[ \t\r\n]*#[ \t]+[^\r\n]*"
        "# Complete performance results {#performance_results}\n\n@ref performance \"Performance overview\"\n\n@tableofcontents"
        PERFORMANCE_REPORT "${PERFORMANCE_REPORT}")
    string(REGEX REPLACE "\\]\\(([A-Za-z0-9_][A-Za-z0-9_./-]*(#[A-Za-z0-9_.%-]+)?)\\)"
        "](${PERFORMANCE_URL}/\\1)" PERFORMANCE_REPORT "${PERFORMANCE_REPORT}")
else()
    if(NOT EXISTS "${ROOT}/${PERFORMANCE_DIRECTORY}/README.md" OR
            IS_DIRECTORY "${ROOT}/${PERFORMANCE_DIRECTORY}/README.md" OR
            IS_SYMLINK "${ROOT}/${PERFORMANCE_DIRECTORY}/README.md")
        message(FATAL_ERROR "Accepted performance campaign has no retained report")
    endif()
    set(PERFORMANCE_REPORT "# Complete performance results {#performance_results}\n\n@ref performance \"Performance overview\" · [Accepted campaign report](${PERFORMANCE_URL}/README.md)\n")
endif()
string(APPEND PERFORMANCE_REPORT "\n\n---\n\n${SOURCE_NOTE}\n")
file(WRITE "${PAGES_PERFORMANCE_REPORT}" "${PERFORMANCE_REPORT}")

set(PAGES_REQUIRED_DIAGRAMS runtime commit catalog snapshot-layout
        book-system book-layout book-transitions book-client-ownership book-build
        book-sql-pipeline book-sql-join
        book-storage-graph book-storage-geometry book-storage-commit book-storage-overlap
        book-verification-concurrency book-verification-parallel book-verification-empirical)
foreach(DIAGRAM IN LISTS PAGES_REQUIRED_DIAGRAMS)
    execute_process(COMMAND "${DOT}" -Tsvg "${ROOT}/docs/doxygen/diagrams/${DIAGRAM}.dot"
        OUTPUT_FILE "${PAGES_DIAGRAMS}/${DIAGRAM}.svg" COMMAND_ERROR_IS_FATAL ANY)
endforeach()
file(WRITE "${PAGES_MAINPAGE}" "${MAINPAGE}")
configure_file("${ROOT}/docs/Doxyfile.in" "${PAGES_WORK}/Doxyfile" @ONLY)
execute_process(COMMAND "${DOXYGEN}" --version COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${DOT}" -V COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${DOXYGEN}" "${PAGES_WORK}/Doxyfile"
    WORKING_DIRECTORY "${ROOT}" COMMAND_ERROR_IS_FATAL ANY)
foreach(PAGE IN ITEMS index usage_guide runtime_architecture database_schema storage_format performance
        performance_results group__cpp__api architecture_book book_foundations book_client
        book_sql book_storage book_verification book_tooling)
    if(NOT EXISTS "${PAGES_API_OUTPUT}/${PAGE}.html" OR IS_DIRECTORY "${PAGES_API_OUTPUT}/${PAGE}.html")
        message(FATAL_ERROR "Doxygen did not generate ${PAGE}.html")
    endif()
endforeach()
foreach(DIAGRAM IN LISTS PAGES_REQUIRED_DIAGRAMS)
    if(NOT EXISTS "${PAGES_API_OUTPUT}/${DIAGRAM}.svg" OR IS_DIRECTORY "${PAGES_API_OUTPUT}/${DIAGRAM}.svg")
        message(FATAL_ERROR "Doxygen did not include ${DIAGRAM}.svg")
    endif()
endforeach()
configure_file("${ROOT}/site/index.html" "${PAGES_OUTPUT}/index.html" @ONLY)
configure_file("${ROOT}/site/site.css" "${PAGES_OUTPUT}/site.css" COPYONLY)
file(COPY "${ROOT}/docs/assets/" DESTINATION "${PAGES_OUTPUT}/assets")
file(COPY "${ROOT}/design/icon-composer/GlifiStore-Icon-Composer.zip"
    DESTINATION "${PAGES_OUTPUT}/assets")
file(WRITE "${PAGES_OUTPUT}/.nojekyll" "")
