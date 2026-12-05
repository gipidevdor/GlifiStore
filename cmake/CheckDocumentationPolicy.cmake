# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)

set(policy "${ROOT}/scripts/check-documentation.cmake")
if(NOT EXISTS "${policy}" OR NOT IS_DIRECTORY "${BINARY_DIR}")
    message(FATAL_ERROR "Set ROOT to the source checkout and BINARY_DIR to a scratch directory")
endif()
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef fixture_id)
set(fixture "${BINARY_DIR}/documentation-policy-${fixture_id}")
if(EXISTS "${fixture}" OR IS_SYMLINK "${fixture}")
    message(FATAL_ERROR "Documentation policy fixture already exists: ${fixture}")
endif()
file(MAKE_DIRECTORY "${fixture}")

function(expect_result name expected diagnostic)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 5)
    if(NOT status STREQUAL expected OR NOT "${output}${error}" MATCHES "${diagnostic}")
        message(FATAL_ERROR "${name} failed (${status}); fixture retained at ${fixture}\n${output}${error}")
    endif()
endfunction()

set(check "${CMAKE_COMMAND}" "-DROOT=${fixture}" -P "${policy}")
expect_result(empty_inventory 1 "Documentation inventory is empty" ${check})
file(WRITE "${fixture}/README.md" "# GlifiStore\n")

# Materialize the mixed-case negative input only inside the scratch checkout.
string(CONCAT external_name "SqL" "iTe")
file(WRITE "${fixture}/engineering/evidence/runs/raw.log" "${external_name}\n")
file(WRITE "${fixture}/src/reference_adapter.cpp" "${external_name}\n")
file(WRITE "${fixture}/tests/sql_logic/upstream/README.md" "${external_name}\n")
file(WRITE "${fixture}/build/pages/sentinel.html" "${external_name}\n")
file(WRITE "${fixture}/.tools/vendor.md" "${external_name}\n")
expect_result(excluded_technical_inputs 0 "1 source files checked" ${check})

foreach(relative IN ITEMS
        ".hidden/current.MD"
        "site/index.html"
        "site/styles/layout.CSS"
        "docs/doxygen/modules.dox"
        "docs/doxygen/api.css"
        "docs/doxygen/diagrams/runtime.dot"
        "docs/assets/logo.svg"
        "docs/Doxyfile.in"
        "include/glifistore/published.hpp")
    set(input "${fixture}/${relative}")
    file(WRITE "${input}" "External reference engine\n")
    expect_result("admit ${relative}" 0 "2 source files checked" ${check})
    file(WRITE "${input}" "${external_name}\n")
    file(SHA256 "${input}" before)
    expect_result("reject ${relative}" 1 "Documentation must describe the reference generically" ${check})
    file(SHA256 "${input}" after)
    if(NOT before STREQUAL after)
        message(FATAL_ERROR "Documentation check changed ${relative}")
    endif()
    file(REMOVE "${input}")
endforeach()

set(bad_name "${fixture}/site/${external_name}.html")
file(WRITE "${bad_name}" "<p>External reference engine</p>\n")
expect_result(reject_filename 1 "Documentation filename must describe the reference generically" ${check})
file(REMOVE "${bad_name}")

set(redirected "${fixture}/site/redirect.html")
file(CREATE_LINK "${fixture}/README.md" "${redirected}" SYMBOLIC)
expect_result(reject_symlink 1 "Unsafe documentation inventory entry" ${check})
file(REMOVE "${redirected}")

# A rejected public source must stop Pages before it can delete the prior output.
file(COPY "${policy}" "${ROOT}/scripts/build-pages.cmake" DESTINATION "${fixture}/scripts")
file(WRITE "${fixture}/site/index.html" "<p>${external_name}</p>\n")
file(WRITE "${fixture}/site/site.css" ":root { color: black; }\n")
set(prior_output "${fixture}/build/pages/sentinel.html")
file(SHA256 "${prior_output}" before)
expect_result(reject_publication 1 "Documentation must describe the reference generically"
    "${CMAKE_COMMAND}" "-DDOXYGEN=${CMAKE_COMMAND}" "-DDOT=${CMAKE_COMMAND}"
    -P "${fixture}/scripts/build-pages.cmake")
file(SHA256 "${prior_output}" after)
if(NOT before STREQUAL after)
    message(FATAL_ERROR "Rejected publication changed existing output")
endif()

file(REMOVE_RECURSE "${fixture}")
message(STATUS "Documentation policy scope, source ownership and publication rejection passed")
