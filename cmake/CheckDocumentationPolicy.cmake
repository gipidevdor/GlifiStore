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
        ".current.MD"
        "..current.MD"
        ".hidden/current.MD"
        "site/index.html"
        "site/styles/layout.CSS"
        "site/llms.TXT"
        "docs/doxygen/modules.dox"
        "docs/doxygen/api.css"
        "docs/doxygen/diagrams/runtime.dot"
        "docs/assets/logo.svg"
        "docs/Doxyfile.in"
        "examples/quickstart/main.cpp"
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

# These paths have the reverse order in the recursive walk and in the final inventory.
file(WRITE "${fixture}/site/first.md" "${external_name}\n")
file(WRITE "${fixture}/site/first/nested.md" "${external_name}\n")
expect_result(first_policy_error 1 "generically: site/first[.]md" ${check})
file(REMOVE "${fixture}/site/first.md" "${fixture}/site/first/nested.md")

set(bad_name "${fixture}/site/${external_name}.html")
file(WRITE "${bad_name}" "<p>External reference engine</p>\n")
expect_result(reject_filename 1 "Documentation filename must describe the reference generically" ${check})
file(REMOVE "${bad_name}")

set(redirected "${fixture}/site/redirect.html")
file(CREATE_LINK "${fixture}/README.md" "${redirected}" SYMBOLIC)
expect_result(reject_symlink 1 "Unsafe documentation inventory entry" ${check})
file(REMOVE "${redirected}")

# A rejected public source must stop Pages before it can delete the prior output.
file(COPY "${policy}" "${ROOT}/scripts/build-pages.cmake" "${ROOT}/scripts/generate-pages.cmake"
    "${ROOT}/scripts/doxygen-navigation.cmake"
    DESTINATION "${fixture}/scripts")
file(WRITE "${fixture}/site/index.html" "<p>${external_name}</p>\n")
file(WRITE "${fixture}/site/site.css" ":root { color: black; }\n")
set(prior_output "${fixture}/build/pages/sentinel.html")
file(SHA256 "${prior_output}" before)
set(publish "${fixture}/scripts/build-pages.cmake")
expect_result(reject_publication 1 "Documentation must describe the reference generically"
    "${CMAKE_COMMAND}" "-DDOXYGEN=${CMAKE_COMMAND}" "-DDOT=${CMAKE_COMMAND}" -P "${publish}")
file(SHA256 "${prior_output}" after)
if(NOT before STREQUAL after)
    message(FATAL_ERROR "Rejected publication changed existing output")
endif()

# Clean sources can reach generation. A tool failure must also preserve the prior site.
file(WRITE "${fixture}/site/index.html" "<a href=\"@SOURCE_URL@\">@SOURCE_REF@</a>\n")
function(expect_prior_output)
    file(GLOB stages "${fixture}/build/pages-stage-*")
    file(SHA256 "${prior_output}" after)
    if(stages OR NOT before STREQUAL after)
        message(FATAL_ERROR "Failed publication left staging files or changed existing Pages output")
    endif()
endfunction()

# Require both entry points. A stale, missing or misdirected source index
# must fail before any generator runs or the prior site is replaced.
set(index "${fixture}/site/llms.txt")
set(home "${fixture}/docs/doxygen/index.md")
set(raw "https://raw.githubusercontent.com/gipidevdor/GlifiStore")
set(preview_index "# GlifiStore\n\n> Example.\n\n## Start\n\n- [Guide](${raw}/main/README.md): Read first.\n")
set(probe "${CMAKE_COMMAND}" "-DDOXYGEN=${CMAKE_COMMAND}" "-DDOT=${CMAKE_COMMAND}" -P "${publish}")
expect_result(missing_index 1 "Missing or invalid site source: site/llms[.]txt" ${probe})
expect_prior_output()
file(WRITE "${index}" "${preview_index}")
expect_result(missing_home 1 "Missing or invalid site source: docs/doxygen/index[.]md" ${probe})
expect_prior_output()
file(WRITE "${home}" [=[# Documentation
@ref performance · @ref architecture_book
[Roadmap](https://github.com/gipidevdor/GlifiStore/blob/main/docs/roadmap.md#gates) · [Local](#top)
]=])
file(WRITE "${fixture}/site/api-footer.html" "<footer>Fixture</footer>\n")
file(WRITE "${fixture}/docs/assets/glifistore-mark.svg" "<svg/>\n")
file(WRITE "${fixture}/docs/assets/glifistore-favicon.svg" "<svg/>\n")
expect_result(missing_hero 1 "Missing or invalid site source: docs/assets/one-gesture-hero.png" ${probe})
expect_prior_output()
file(WRITE "${fixture}/docs/assets/one-gesture-hero.png" "fixture image\n")
file(WRITE "${index}" "# GlifiStore\n")
expect_result(empty_index 1 "llms.txt requires" ${probe})
expect_prior_output()
file(WRITE "${index}" "# GlifiStore\n- Unlinked text\n")
expect_result(malformed_index 1 "Malformed llms.txt entry" ${probe})
expect_prior_output()
file(WRITE "${index}" "# GlifiStore\n- [External](https://example.org/README.md)\n")
expect_result(foreign_index 1 "Invalid llms.txt source URL" ${probe})
expect_prior_output()
foreach(target IN ITEMS missing.md docs/../README.md build/pages/sentinel.html docs)
    file(WRITE "${index}" "${preview_index}- [Broken](${raw}/main/${target})\n")
    expect_result("reject ${target}" 1 "Invalid llms.txt target" ${probe})
    expect_prior_output()
endforeach()
file(WRITE "${index}" "${preview_index}")
file(SHA256 "${index}" index_before)
file(SHA256 "${home}" home_before)

# Supply two accepted campaigns in registry order. Only the leading entry
# determines the generated performance page.
set(registry "${fixture}/engineering/benchmark-retention.json")
set(performance_directory "engineering/evidence/accepted-performance")
set(performance_report "${fixture}/${performance_directory}/results.md")
set(registry_content [=[{
  "version": 1,
  "maximum_retained_campaigns": 2,
  "campaigns": [
    {"directory": "engineering/evidence/accepted-performance"},
    {"directory": "engineering/evidence/previous-performance"}
  ]
}
]=])
set(report_content "# Accepted fixture performance\n\n[Measurements](raw.csv#checked) · [Local detail](#detail)\n\n## Detail\n\nAccepted measurement.\n")
file(WRITE "${registry}" "${registry_content}")
file(WRITE "${performance_report}" "${report_content}")
file(WRITE "${fixture}/${performance_directory}/raw.csv" "rows,elapsed\n1000,1234\n")
file(WRITE "${fixture}/engineering/evidence/previous-performance/results.md"
    "# Previous fixture performance\n\nPrevious measurement.\n")

expect_result(reject_empty_revision 1 "SOURCE_REVISION must be the full source commit SHA"
    "${CMAKE_COMMAND}" "-DSOURCE_REVISION=" "-DDOXYGEN=${CMAKE_COMMAND}" "-DDOT=${CMAKE_COMMAND}" -P "${publish}")
expect_prior_output()
file(WRITE "${registry}" "{\"campaigns\":[{\"directory\":\"engineering/evidence/../evidence/runs\"}]}\n")
expect_result(reject_performance_directory 1 "Invalid retained performance campaign directory"
    "${CMAKE_COMMAND}" "-DDOXYGEN=${CMAKE_COMMAND}" "-DDOT=${CMAKE_COMMAND}" -P "${publish}")
expect_prior_output()
file(WRITE "${registry}" "${registry_content}")
file(WRITE "${performance_report}" "Performance report without a title\n")
expect_result(reject_performance_title 1 "Retained performance report is missing its title"
    "${CMAKE_COMMAND}" "-DDOXYGEN=${CMAKE_COMMAND}" "-DDOT=${CMAKE_COMMAND}" -P "${publish}")
expect_prior_output()
file(REMOVE "${performance_report}")
expect_result(reject_missing_performance_report 1 "Accepted performance campaign has no retained report"
    "${CMAKE_COMMAND}" "-DDOXYGEN=${CMAKE_COMMAND}" "-DDOT=${CMAKE_COMMAND}" -P "${publish}")
expect_prior_output()
file(WRITE "${performance_report}" "${report_content}")
expect_result(generator_failure 1 "execute_process failed"
    "${CMAKE_COMMAND}" "-DDOXYGEN=${CMAKE_COMMAND}" -DDOT=/usr/bin/false -P "${publish}")
expect_prior_output()

# Stub only the generators to observe publication and cleanup without host tool dependencies.
set(dot "${fixture}/fixture-dot")
set(doxygen "${fixture}/fixture-doxygen")
file(WRITE "${dot}" [=[#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

if [ "$1" != -V ]; then
    printf '%s\n' '<svg xmlns="http://www.w3.org/2000/svg"/>'
fi
]=])
file(WRITE "${doxygen}" [=[#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
if [ "$1" = --version ]; then
    exit 0
fi
output=$(cat "$1")
cp "$(dirname "$1")/guides/index.md" "$output/fixture-mainpage.md"
cp "$(dirname "$1")/performance-results.md" "$output/fixture-performance.md"
cp "$(dirname "$1")/guides/book.md" "$output/fixture-book.md"
cp "$(dirname "$1")/guides/nested/module.dox" "$output/fixture-module.dox"
for page in index usage_guide runtime_architecture database_schema storage_format performance performance_results group__cpp__api architecture_book book_foundations book_client book_sql book_storage book_verification book_tooling; do
    if [ "${FIXTURE_MISSING_BOOK_CHAPTER:-0}" = 1 ] && [ "$page" = book_storage ]; then
        continue
    fi
    printf '%s\n' '<p>Fixture API page</p>' > "$output/$page.html"
done
for figure in "$(dirname "$1")"/diagrams/*.svg; do
    if [ "${FIXTURE_MISSING_BOOK_FIGURE:-0}" = 1 ] && [ "${figure##*/}" = book-storage-graph.svg ]; then
        continue
    fi
    cp "$figure" "$output/"
done
]=])
file(CHMOD "${dot}" "${doxygen}" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
file(WRITE "${fixture}/docs/Doxyfile.in" "@PAGES_API_OUTPUT@\n")
file(WRITE "${fixture}/docs/doxygen/book.md" [=[# Architecture book {#architecture_book}
[Source](https://github.com/gipidevdor/GlifiStore/blob/main/src/core/database.cpp#L1)
[Tree](https://github.com/gipidevdor/GlifiStore/tree/main/docs)
[Historical](https://github.com/gipidevdor/GlifiStore/blob/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/README.md)
]=])
file(WRITE "${fixture}/docs/doxygen/nested/module.dox" "/** @defgroup fixture_module Fixture module */\n")
file(SHA256 "${fixture}/docs/doxygen/book.md" book_before)
expect_result(missing_guide 1 "Doxygen did not generate index[.]html"
    "${CMAKE_COMMAND}" "-DDOXYGEN=/usr/bin/true" "-DDOT=${dot}" -P "${publish}")
expect_prior_output()
expect_result(missing_book_chapter 1 "Doxygen did not generate book_storage[.]html"
    "${CMAKE_COMMAND}" -E env FIXTURE_MISSING_BOOK_CHAPTER=1
    "${CMAKE_COMMAND}" "-DDOXYGEN=${doxygen}" "-DDOT=${dot}" -P "${publish}")
expect_prior_output()
expect_result(missing_book_figure 1 "Doxygen did not include book-storage-graph[.]svg"
    "${CMAKE_COMMAND}" -E env FIXTURE_MISSING_BOOK_FIGURE=1
    "${CMAKE_COMMAND}" "-DDOXYGEN=${doxygen}" "-DDOT=${dot}" -P "${publish}")
expect_prior_output()
expect_result(missing_asset 1 "GlifiStore-Icon-Composer[.]zip"
    "${CMAKE_COMMAND}" "-DDOXYGEN=${doxygen}" "-DDOT=${dot}" -P "${publish}")
expect_prior_output()
file(WRITE "${fixture}/design/icon-composer/GlifiStore-Icon-Composer.zip" "fixture asset\n")

file(RENAME "${fixture}/build/pages" "${fixture}/build/pages-peer")
file(CREATE_LINK "${fixture}/build/pages-peer" "${fixture}/build/pages" SYMBOLIC)
expect_result(reject_redirected_site 1 "Pages publication path must be a directory"
    "${CMAKE_COMMAND}" "-DDOXYGEN=${doxygen}" "-DDOT=${dot}" -P "${publish}")
expect_prior_output()
if(NOT IS_SYMLINK "${fixture}/build/pages")
    message(FATAL_ERROR "Rejected publication replaced the redirected output")
endif()
file(REMOVE "${fixture}/build/pages")
file(RENAME "${fixture}/build/pages-peer" "${fixture}/build/pages")

expect_result(publish_preview 0 "runtime guide and C\\+\\+ API generated"
    "${CMAKE_COMMAND}" "-DDOXYGEN=${doxygen}" "-DDOT=${dot}" -P "${publish}")
file(READ "${fixture}/build/pages/llms.txt" local_index)
file(READ "${fixture}/build/pages/api/fixture-mainpage.md" local_home)
if(NOT local_index STREQUAL preview_index OR NOT local_home MATCHES "Local preview")
    message(FATAL_ERROR "Preview lost its source index or preview note: ${fixture}")
endif()
set(revision "0123456789012345678901234567890123456789")
expect_result(publish_complete_site 0 "runtime guide and C\\+\\+ API generated"
    "${CMAKE_COMMAND}" "-DSOURCE_REVISION=${revision}" "-DDOXYGEN=${doxygen}" "-DDOT=${dot}" -P "${publish}")
file(GLOB final_stages "${fixture}/build/pages-stage-*")
file(READ "${fixture}/build/pages/index.html" published_main)
file(READ "${fixture}/build/pages/llms.txt" published_index)
string(REPLACE "/main/" "/${revision}/" expected_index "${preview_index}")
file(SHA256 "${index}" index_after)
file(SHA256 "${home}" home_after)
file(READ "${fixture}/build/pages/api/fixture-mainpage.md" generated_home)
file(READ "${fixture}/build/pages/api/fixture-performance.md" generated_performance)
file(READ "${fixture}/build/pages/api/fixture-book.md" generated_book)
file(READ "${fixture}/build/pages/api/fixture-module.dox" generated_module)
file(SHA256 "${fixture}/docs/doxygen/book.md" book_after)
string(FIND "${generated_home}" "/blob/${revision}/docs/roadmap.md#gates" roadmap_link)
string(FIND "${generated_home}" "[Local](#top)" local_anchor)
string(FIND "${generated_home}" "@ref performance" performance_link)
string(FIND "${generated_home}" "@ref architecture_book" book_link)
string(FIND "${generated_book}" "/blob/${revision}/src/core/database.cpp#L1" book_source_link)
string(FIND "${generated_book}" "/tree/${revision}/docs" book_tree_link)
string(FIND "${generated_book}" "/blob/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/README.md" book_historical_link)
string(FIND "${generated_performance}" "{#performance_results}" performance_anchor)
string(FIND "${generated_performance}" "/blob/${revision}/${performance_directory}/raw.csv#checked" evidence_link)
string(FIND "${generated_performance}" "[Local detail](#detail)" performance_local_anchor)
string(FIND "${generated_performance}" "Accepted measurement." accepted_measurement)
string(FIND "${generated_performance}" "Previous measurement." previous_measurement)
if(EXISTS "${prior_output}" OR final_stages OR roadmap_link EQUAL -1 OR local_anchor EQUAL -1 OR
        NOT index_before STREQUAL index_after OR NOT home_before STREQUAL home_after OR
        NOT published_index STREQUAL expected_index OR NOT generated_home MATCHES "source revision ${revision}" OR
        performance_link EQUAL -1 OR book_link EQUAL -1 OR book_source_link EQUAL -1 OR
        book_tree_link EQUAL -1 OR book_historical_link EQUAL -1 OR NOT book_before STREQUAL book_after OR
        NOT generated_module STREQUAL "/** @defgroup fixture_module Fixture module */\n" OR
        performance_anchor EQUAL -1 OR evidence_link EQUAL -1 OR
        performance_local_anchor EQUAL -1 OR accepted_measurement EQUAL -1 OR NOT previous_measurement EQUAL -1 OR
        NOT published_main STREQUAL "<a href=\"https://github.com/gipidevdor/GlifiStore/tree/${revision}\">${revision}</a>\n" OR
        NOT EXISTS "${fixture}/build/pages/api/usage_guide.html" OR
        NOT EXISTS "${fixture}/build/pages/api/group__cpp__api.html" OR
        NOT EXISTS "${fixture}/build/pages/api/performance.html" OR
        NOT EXISTS "${fixture}/build/pages/api/performance_results.html" OR
        NOT EXISTS "${fixture}/build/pages/api/architecture_book.html" OR
        NOT EXISTS "${fixture}/build/pages/api/book_storage.html" OR
        NOT EXISTS "${fixture}/build/pages/api/book-storage-graph.svg" OR
        NOT EXISTS "${fixture}/build/pages/assets/GlifiStore-Icon-Composer.zip")
    message(FATAL_ERROR "Complete Pages candidate was not installed cleanly; fixture retained at ${fixture}")
endif()

# The stubs above omit Doxygen's optional indexes. Reproduce both 1.18
# shapes privately, preserving header-owned anchors and unrelated links.
set(PAGES_API_OUTPUT "${fixture}/indexes")
set(crawler "${PAGES_API_OUTPUT}/doxygen_crawl.html")
set(error_tree "${PAGES_API_OUTPUT}/error_8hpp.js")
set(letters "${PAGES_API_OUTPUT}/functions_enum.html")
set(guide "${PAGES_API_OUTPUT}/index.html")
file(WRITE "${PAGES_API_OUTPUT}/api.css" "body {}\n")
file(SHA256 "${PAGES_API_OUTPUT}/api.css" css_digest)
string(SUBSTRING "${css_digest}" 0 16 expected_key)
file(WRITE "${guide}" [=[<link href="api.css" rel="stylesheet"/><a href="api.css">CSS</a>]=])
set(single [=[<div class="qindex"><a class="qindex" href="#index_k">K</a></div>]=])
file(WRITE "${letters}" "${single}")
file(WRITE "${PAGES_API_OUTPUT}/group__api__values.html" [=[<a id="gga1"></a><a id="gga2"></a>]=])
file(WRITE "${PAGES_API_OUTPUT}/error_8hpp.html" [=[<a id="gga2"></a>]=])
file(WRITE "${crawler}" [=[<a href="error_8hpp.html#gga1"/><a href="error_8hpp.html#gga2"/><a href="error_8hpp.html#gga3"/>]=])
file(WRITE "${error_tree}" [=[var error_8hpp = [
    [ "group", "error_8hpp.html#gga1", null ],
    [ "header", "error_8hpp.html#gga2", null ],
    [ "unknown", "error_8hpp.html#gga10", null ]
];]=])
set(expected_tree [=[var error_8hpp = [
    [ "group", "group__api__values.html#gga1", null ],
    [ "header", "error_8hpp.html#gga2", null ],
    [ "unknown", "error_8hpp.html#gga10", null ]
];]=])
foreach(pass IN ITEMS first repeat)
    include("${ROOT}/scripts/doxygen-navigation.cmake")
    file(READ "${crawler}" actual_links)
    file(READ "${error_tree}" actual_tree)
    file(READ "${letters}" actual_letters)
    file(READ "${guide}" actual_guide)
    if(NOT actual_guide STREQUAL "<link href=\"api.css?v=${expected_key}\" rel=\"stylesheet\"/><a href=\"api.css\">CSS</a>")
        message(FATAL_ERROR "Unexpected ${pass} Doxygen stylesheet link: ${fixture}")
    endif()
    if(NOT actual_links STREQUAL [=[<a href="group__api__values.html#gga1"/><a href="error_8hpp.html#gga2"/><a href="error_8hpp.html#gga3"/>]=] OR
            NOT actual_tree STREQUAL expected_tree OR
            NOT actual_letters STREQUAL [=[<div id="index_k" class="qindex"><a class="qindex" href="#index_k">K</a></div>]=])
        message(FATAL_ERROR "Unexpected ${pass} Doxygen navigation correction: ${fixture}")
    endif()
endforeach()

# The file tree can be generated without the crawler, or vice versa.
file(REMOVE "${crawler}" "${error_tree}")
file(WRITE "${PAGES_API_OUTPUT}/types_8hpp.html" [=[<a name="gga2"></a>]=])
file(WRITE "${PAGES_API_OUTPUT}/types_8hpp.js" [=[["types_8hpp.html#gga1","types_8hpp.html#gga2"]]=])
file(WRITE "${PAGES_API_OUTPUT}/group__api__sql.html" [=[<a id="gga4"></a>]=])
file(WRITE "${PAGES_API_OUTPUT}/lexer_8hpp.html" "")
file(WRITE "${PAGES_API_OUTPUT}/lexer_8hpp.js" [=[["lexer_8hpp.html#gga4","lexer_8hpp.html#gga1"]]=])
foreach(pass IN ITEMS first repeat)
    include("${ROOT}/scripts/doxygen-navigation.cmake")
    file(READ "${PAGES_API_OUTPUT}/types_8hpp.js" types)
    file(READ "${PAGES_API_OUTPUT}/lexer_8hpp.js" lexer)
    if(EXISTS "${crawler}" OR EXISTS "${error_tree}" OR
            NOT types STREQUAL [=[["group__api__values.html#gga1","types_8hpp.html#gga2"]]=] OR
            NOT lexer STREQUAL [=[["group__api__sql.html#gga4","lexer_8hpp.html#gga1"]]=])
        message(FATAL_ERROR "Unexpected ${pass} Doxygen file tree correction: ${fixture}")
    endif()
endforeach()

set(existing "${single}<h3 id=\"index_k\">K</h3>")
file(WRITE "${letters}" "${existing}")
file(WRITE "${crawler}" [=[<a href="error_8hpp.html#gga1"/>]=])
include("${ROOT}/scripts/doxygen-navigation.cmake")
file(READ "${letters}" actual_letters)
file(READ "${crawler}" actual_links)
if(EXISTS "${error_tree}" OR NOT actual_links STREQUAL [=[<a href="group__api__values.html#gga1"/>]=])
    message(FATAL_ERROR "Unexpected crawler-only correction: ${fixture}")
endif()
if(NOT actual_letters STREQUAL existing)
    message(FATAL_ERROR "Existing Doxygen index target changed: ${fixture}")
endif()

file(REMOVE_RECURSE "${fixture}")
message(STATUS "Documentation policy scope, source ownership and staged publication passed")
