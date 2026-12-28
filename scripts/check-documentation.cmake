# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)

if(NOT DEFINED ROOT)
    get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()
if("${ROOT}" STREQUAL "" OR NOT IS_DIRECTORY "${ROOT}" OR ROOT MATCHES "[\r\n;]")
    message(FATAL_ERROR "Documentation check requires a safe existing repository directory")
endif()
file(REAL_PATH "${ROOT}" DOC_POLICY_ROOT)
set(DOC_POLICY_EXCLUDED_NAME "sqlite")

# Enumerate current files directly, including untracked and hidden sources.
# Traverse one directory at a time so excluded generated/dependency trees are
# never inventoried. Exact raw source and provenance remain technical evidence.
function(doc_policy_collect directory output)
    # CMake globs include dot-prefixed entries and return sorted, unique paths.
    file(GLOB entries LIST_DIRECTORIES true "${directory}/*")
    set(documents)
    foreach(entry IN LISTS entries)
        file(RELATIVE_PATH relative "${DOC_POLICY_ROOT}" "${entry}")
        if(relative MATCHES "^(\\.git|build|\\.tools)(/|$)" OR
                relative MATCHES "^tests/sql_logic/upstream(/|$)")
            continue()
        endif()
        if(IS_SYMLINK "${entry}" OR NOT EXISTS "${entry}" OR
                relative MATCHES "^\\.\\./" OR relative MATCHES "[\r\n;]")
            message(FATAL_ERROR "Unsafe documentation inventory entry: ${relative}")
        endif()
        if(IS_DIRECTORY "${entry}")
            doc_policy_collect("${entry}" nested_documents)
            list(APPEND documents ${nested_documents})
        else()
            string(TOLOWER "${relative}" lower_relative)
            # Include the textual sources served or rendered by Pages and Doxygen.
            if(lower_relative MATCHES "\\.md$" OR
                    lower_relative MATCHES "^site/.+\\.(html|css|txt)$" OR
                    lower_relative MATCHES "^docs/doxygen/.+\\.(css|dox|dot)$" OR
                    lower_relative MATCHES "^docs/assets/.+\\.svg$" OR
                    lower_relative STREQUAL "docs/doxyfile.in" OR
                    lower_relative STREQUAL "examples/quickstart/main.cpp" OR
                    lower_relative MATCHES "^include/.+\\.hpp$")
                list(APPEND documents "${entry}")
            endif()
        endif()
    endforeach()
    set(${output} "${documents}" PARENT_SCOPE)
endfunction()

doc_policy_collect("${DOC_POLICY_ROOT}" DOC_POLICY_DOCUMENTS)
list(REMOVE_DUPLICATES DOC_POLICY_DOCUMENTS)
list(SORT DOC_POLICY_DOCUMENTS)
list(LENGTH DOC_POLICY_DOCUMENTS DOC_POLICY_COUNT)
if(DOC_POLICY_COUNT EQUAL 0)
    message(FATAL_ERROR "Documentation inventory is empty")
endif()
foreach(document IN LISTS DOC_POLICY_DOCUMENTS)
    file(RELATIVE_PATH relative "${DOC_POLICY_ROOT}" "${document}")
    string(TOLOWER "${relative}" lower_relative)
    string(FIND "${lower_relative}" "${DOC_POLICY_EXCLUDED_NAME}" name_match)
    if(NOT name_match EQUAL -1)
        message(FATAL_ERROR "Documentation filename must describe the reference generically: ${relative}")
    endif()
    file(READ "${document}" contents)
    string(TOLOWER "${contents}" lower_contents)
    string(FIND "${lower_contents}" "${DOC_POLICY_EXCLUDED_NAME}" content_match)
    if(NOT content_match EQUAL -1)
        message(FATAL_ERROR "Documentation must describe the reference generically: ${relative}")
    endif()
endforeach()
message(STATUS "Documentation policy passed: ${DOC_POLICY_COUNT} source files checked")
