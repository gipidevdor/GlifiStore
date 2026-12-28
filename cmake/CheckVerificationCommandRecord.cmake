# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)

set(runner "${ROOT}/scripts/verify.cmake")
if(NOT EXISTS "${runner}" OR NOT IS_DIRECTORY "${BINARY_DIR}")
    message(FATAL_ERROR "Set ROOT to the source checkout and BINARY_DIR to a scratch directory")
endif()
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef fixture_id)
set(fixture "${BINARY_DIR}/command-record-${fixture_id}")
if(EXISTS "${fixture}" OR IS_SYMLINK "${fixture}")
    message(FATAL_ERROR "Command record fixture already exists: ${fixture}")
endif()
set(literal_bytes [=[space 'quote' "double quote" $literal * $(printf changed)]=])
set(checkout "${fixture}/checkout with ${literal_bytes}")
set(tool "${fixture}/tool with ${literal_bytes}")
set(compiler "${fixture}/compiler with ${literal_bytes}")
file(MAKE_DIRECTORY "${checkout}/scripts")
file(COPY "${runner}" DESTINATION "${checkout}/scripts")

# Observe arguments in the child process rather than deriving them from replay text.
file(WRITE "${tool}" [=[#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

printf 'directory=%s\n' "$(pwd -P)"
printf 'argument count=%s\n' "$#"
for argument do
    printf 'argument=%s\n' "$argument"
done
if [ "${GLIFISTORE_COMMAND_FIXTURE_FAIL:-}" = "$1" ]; then
    exit 42
fi
]=])
file(COPY_FILE "${tool}" "${compiler}")
file(CHMOD "${tool}" "${compiler}" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)

function(run_fixture fail_step expected)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "CXX=${compiler}"
        "CMAKE_GENERATOR=fixture generator" "GLIFISTORE_COMMAND_FIXTURE_FAIL=${fail_step}"
        "${CMAKE_COMMAND}" "-DCMAKE_COMMAND=${tool}" "-DCMAKE_CTEST_COMMAND=${tool}"
        -DPROFILE=verify -P "${checkout}/scripts/verify.cmake"
        WORKING_DIRECTORY "${fixture}" RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 10)
    if(NOT status STREQUAL expected)
        message(FATAL_ERROR "Verification fixture failed (${status}); retained at ${fixture}\n${output}${error}")
    endif()
endfunction()

set(logs "${checkout}/build/verification")
function(check_replay step fail_step expected)
    file(READ "${logs}/verify-${step}.log" direct_output)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "GLIFISTORE_COMMAND_FIXTURE_FAIL=${fail_step}"
        /bin/sh "${logs}/verify-${step}.log.command"
        WORKING_DIRECTORY "${fixture}" RESULT_VARIABLE status
        OUTPUT_VARIABLE replay_output ERROR_VARIABLE error TIMEOUT 5)
    if(NOT status STREQUAL expected OR NOT direct_output STREQUAL replay_output OR NOT error STREQUAL "")
        message(FATAL_ERROR "Replay of ${step} differed (${status}); fixture retained at ${fixture}\n${error}")
    endif()
endfunction()

# Neither output may be opened until both entries pass the symbolic link guard.
file(MAKE_DIRECTORY "${logs}")
set(sentinel "${fixture}/sentinel")
foreach(suffix IN ITEMS log log.command)
    set(entry "${logs}/verify-format.${suffix}")
    foreach(state IN ITEMS present missing)
        if(state STREQUAL "present")
            file(WRITE "${sentinel}" "original")
        endif()
        file(CREATE_LINK "${sentinel}" "${entry}" SYMBOLIC)
        run_fixture("" 1)
        if(NOT IS_SYMLINK "${entry}")
            message(FATAL_ERROR "Verification replaced a link: ${entry}")
        endif()
        if(state STREQUAL "present")
            file(READ "${sentinel}" contents)
            if(NOT contents STREQUAL "original")
                message(FATAL_ERROR "Verification overwrote the linked target: ${entry}")
            endif()
        elseif(EXISTS "${sentinel}")
            message(FATAL_ERROR "Verification created the missing target: ${entry}")
        endif()
        file(REMOVE "${entry}" "${sentinel}")
        file(GLOB remaining "${logs}/*")
        if(remaining)
            message(FATAL_ERROR "Verification wrote another entry before rejection: ${remaining}")
        endif()
    endforeach()
endforeach()

run_fixture("" 0)
file(READ "${logs}/verify-configure.log" configure_output)
file(REAL_PATH "${checkout}" checkout_real)
string(FIND "${configure_output}" "directory=${checkout_real}\n" working_directory)
string(FIND "${configure_output}" "argument=-DCMAKE_CXX_COMPILER=${compiler}\n" compiler_argument)
if(working_directory EQUAL -1 OR compiler_argument EQUAL -1)
    message(FATAL_ERROR "Verification fixture did not pass its expected directory and compiler path; retained at ${fixture}")
endif()
foreach(step IN ITEMS format workflows configure build tests consumer)
    check_replay("${step}" "" 0)
endforeach()

# The failed subprocess must also leave a record of the complete command.
run_fixture(--build 1)
check_replay(build --build 42)

# Retain one record while moving its checkout. Replay must stop before calling the tool.
set(moved_record "${fixture}/moved-checkout.command")
file(COPY_FILE "${logs}/verify-build.log.command" "${moved_record}")
file(RENAME "${checkout}" "${fixture}/original-checkout")
execute_process(COMMAND /bin/sh "${moved_record}" WORKING_DIRECTORY "${fixture}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 5)
if(status STREQUAL "0" OR NOT output STREQUAL "" OR error STREQUAL "")
    message(FATAL_ERROR "Replay launched after losing its working directory; fixture retained at ${fixture}")
endif()

file(REMOVE_RECURSE "${fixture}")
message(STATUS "Passed exact verification command replay for completed and failed steps")
