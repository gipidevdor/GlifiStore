# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)
if(NOT IS_DIRECTORY "${SCRATCH}" OR NOT EXISTS "${PROBE}" OR NOT DEFINED ARGUMENTS)
    message(FATAL_ERROR "Reference smoke prerequisite missing")
endif()
string(RANDOM LENGTH 24 ALPHABET "0123456789abcdef" nonce)
set(directory "${SCRATCH}/reference-smoke-${nonce}")
if(EXISTS "${directory}" OR IS_SYMLINK "${directory}")
    message(FATAL_ERROR "Reference smoke directory collision")
endif()
file(MAKE_DIRECTORY "${directory}")
execute_process(COMMAND "${PROBE}" ${ARGUMENTS} "${directory}/trial"
    RESULT_VARIABLE status OUTPUT_VARIABLE result ERROR_VARIABLE diagnostic TIMEOUT 110)
file(REMOVE_RECURSE "${directory}")
if(NOT status STREQUAL "0" OR NOT diagnostic STREQUAL "")
    message(FATAL_ERROR "Reference smoke failed (${status}): ${diagnostic}\n${result}")
endif()
string(JSON outcome ERROR_VARIABLE error GET "${result}" status)
if(error OR NOT outcome STREQUAL "ok")
    message(FATAL_ERROR "Reference smoke record rejected: ${result}")
endif()
