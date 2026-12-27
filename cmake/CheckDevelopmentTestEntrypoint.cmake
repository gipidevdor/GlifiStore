# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)

set(wrapper "${ROOT}/scripts/dev.sh")
if(NOT EXISTS "${wrapper}" OR NOT IS_DIRECTORY "${BINARY_DIR}")
    message(FATAL_ERROR "Set ROOT to the source checkout and BINARY_DIR to a scratch directory")
endif()
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef fixture_id)
set(fixture "${BINARY_DIR}/development-tests-${fixture_id}")
if(EXISTS "${fixture}" OR IS_SYMLINK "${fixture}")
    message(FATAL_ERROR "Development test fixture already exists: ${fixture}")
endif()
file(MAKE_DIRECTORY "${fixture}/build")
file(COPY "${wrapper}" DESTINATION "${fixture}/scripts")

# Run the ordinary wrapper with real CTest and no project compilation.
function(check_entrypoint name expected diagnostic)
    execute_process(COMMAND /bin/sh "${fixture}/scripts/dev.sh" ${ARGN}
        WORKING_DIRECTORY "${BINARY_DIR}" RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 5)
    if((expected STREQUAL "pass" AND NOT status STREQUAL "0") OR
            (expected STREQUAL "fail" AND status STREQUAL "0") OR
            NOT "${output}${error}" MATCHES "${diagnostic}")
        message(FATAL_ERROR "${name} returned ${status}; fixture retained at ${fixture}\n${output}${error}")
    endif()
endfunction()

check_entrypoint(empty_suite fail "No tests were found" test)
check_entrypoint(empty_default fail "No tests were found")
set(test_file "${fixture}/build/CTestTestfile.cmake")
file(WRITE "${test_file}" "add_test(passing_fixture \"${CMAKE_COMMAND}\" -E true)\n")
check_entrypoint(populated_suite pass "passing_fixture.*Passed" test)
file(WRITE "${test_file}" "add_test(failing_fixture \"${CMAKE_COMMAND}\" -E false)\n")
check_entrypoint(failed_suite fail "failing_fixture.*Failed" test)

file(REMOVE_RECURSE "${fixture}")
message(STATUS "Development test entry point rejects empty suites and reports actual CTest results")
