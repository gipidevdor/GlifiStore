# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)

if(NOT EXISTS "${CLI}" OR NOT IS_DIRECTORY "${WORK_DIRECTORY}")
    message(FATAL_ERROR "Set CLI to the GlifiStore executable and WORK_DIRECTORY to the build directory")
endif()
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef RUN_ID)
set(scratch "${WORK_DIRECTORY}/cli-session-${RUN_ID}")
if(EXISTS "${scratch}")
    message(FATAL_ERROR "CLI test directory already exists")
endif()
file(MAKE_DIRECTORY "${scratch}")
set(database "${scratch}/session.gsdb")

# Runs a bounded CLI session and checks its status, stdout and diagnostic.
function(check_session name input expected_status expected_output expected_error)
    set(input_file "${scratch}/${name}.sql")
    file(WRITE "${input_file}" "${input}")
    execute_process(COMMAND "${CLI}" "${database}" INPUT_FILE "${input_file}"
        OUTPUT_VARIABLE actual_output ERROR_VARIABLE actual_error RESULT_VARIABLE actual_status TIMEOUT 15)
    if(NOT actual_status STREQUAL expected_status OR NOT actual_output STREQUAL expected_output OR
            NOT actual_error MATCHES "${expected_error}")
        message(FATAL_ERROR "${name} failed (${actual_status}). Retained fixtures at ${scratch}\n"
            "stdout=[${actual_output}]\nstderr=[${actual_error}]")
    endif()
endfunction()

check_session(commit_and_rollback [=[CREATE TABLE ledger (id BIGINT PRIMARY KEY, amount BIGINT) STORAGE HYBRID;
INSERT INTO ledger VALUES (1, 10);
.begin
INSERT INTO ledger VALUES (2, 20);
SELECT COUNT(*), SUM(amount) FROM ledger;
.commit
.begin
DELETE FROM ledger WHERE id = 1;
SELECT COUNT(*), SUM(amount) FROM ledger;
.rollback
.consolidate
SELECT COUNT(*), SUM(amount) FROM ledger;
.quit
INSERT INTO ledger VALUES (9, 90);
]=] 0 "2\t30\n1\t20\n2\t30\n" "^$")

check_session(sticky_errors [=[.commit
.rollback
.begin
.begin
.consolidate
INSERT INTO ledger VALUES (3, 30);
INSERT INTO ledger VALUES (1, 100);
.commit
SELECT COUNT(*), SUM(amount) FROM ledger;
]=] 1 "3\t60\n"
    "^no active transaction to commit\nno active transaction to roll back\na transaction is already active\ncannot consolidate during a transaction\n[^\n]+ at [0-9]+\n$")

check_session(eof_rollback ".begin\r\nINSERT INTO ledger VALUES (4, 40);" 1 ""
    "^active transaction rolled back when the session ended\n$")
check_session(quit_rollback ".begin\nINSERT INTO ledger VALUES (5, 50);\n.quit\r\n.commit\n" 1 ""
    "^active transaction rolled back when the session ended\n$")

set(query "SELECT COUNT(*), SUM(amount) FROM ledger;")
check_session(exact_dot_command ".quit \n${query}\n.quit\n${query}\n" 1 "3\t60\n" "^[^\n]+ at 0\n$")
string(LENGTH "${query}" query_size)
math(EXPR short_padding_size "4095 - ${query_size}")
string(REPEAT " " ${short_padding_size} short_padding)
check_session(short_buffer_boundary "${query}${short_padding}\n${query}${short_padding}\r\n${query}\n"
    0 "3\t60\n3\t60\n3\t60\n" "^$")
check_session(short_buffer_exact_eof "${query}${short_padding}" 0 "3\t60\n" "^$")
check_session(short_buffer_spill_eof "${query}${short_padding} " 0 "3\t60\n" "^$")
math(EXPR padding_size "1048576 - ${query_size}")
string(REPEAT " " ${padding_size} exact_padding)
check_session(exact_line "${query}${exact_padding}\r\n${query}${exact_padding}" 0 "3\t60\n3\t60\n" "^$")

set(insert "INSERT INTO ledger VALUES (6, 60);")
string(LENGTH "${insert}" insert_size)
math(EXPR padding_size "1048577 - ${insert_size}")
string(REPEAT " " ${padding_size} over_padding)
check_session(oversized_line "${insert}${over_padding}\n${insert}${over_padding} \n${query}\n${insert}${over_padding} "
    1 "3\t60\n" "^input line exceeds 1 MiB limit\ninput line exceeds 1 MiB limit\ninput line exceeds 1 MiB limit\n$")
check_session(reopen "\r\n${query}" 0 "3\t60\n" "^$")

string(REPEAT "v" 262144 pipe_value)
set(pipe_input "${scratch}/broken-output.sql")
file(WRITE "${pipe_input}" ".begin\nINSERT INTO ledger VALUES (6, 60);\n"
    "SELECT '${pipe_value}' FROM ledger;\n.commit\n")
# The consumer exits without reading. The producer emits more than a Darwin pipe
# can buffer, so it must observe the closed endpoint even if it runs first.
execute_process(COMMAND "${CLI}" "${database}" COMMAND "${CMAKE_COMMAND}" -E true
    INPUT_FILE "${pipe_input}" RESULTS_VARIABLE pipe_status OUTPUT_VARIABLE pipe_output
    ERROR_VARIABLE pipe_diagnostics TIMEOUT 15)
if(NOT pipe_status STREQUAL "1;0" OR NOT pipe_output STREQUAL "" OR NOT pipe_diagnostics STREQUAL
        "active transaction rolled back when the session ended\ncould not write standard output\n")
    message(FATAL_ERROR "CLI closed-output rollback failed (${pipe_status}) with diagnostics [${pipe_diagnostics}]")
endif()
check_session(pipe_reopen "${query}" 0 "3\t60\n" "^$")

check_session(roundtrip_double [=[CREATE TABLE real_output (id BIGINT PRIMARY KEY, value DOUBLE);
INSERT INTO real_output VALUES (1, 1.0000000000000002), (2, 1.0000000000000004), (3, -0.0), (4, 0.1);
SELECT id, value FROM real_output ORDER BY id;
]=] 0 "1\t1.0000000000000002\n2\t1.0000000000000004\n3\t-0\n4\t0.1\n" "^$")

set(text_query "SELECT 'caffè\tfiltro', 'valore' FROM ledger WHERE id = 1;")
check_session(redirected_text "${text_query}\n" 0 "caffè\tfiltro\tvalore\n" "^$")
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin" AND EXISTS "/usr/bin/script")
    set(terminal_input "${scratch}/terminal-text.sql")
    string(REPEAT "q\t" 300 alternating)
    string(REPEAT "s" 1100 long_run)
    string(ASCII 194 155 c1)
    set(batch_query "SELECT '${alternating}${long_run}${c1}fine' FROM ledger WHERE id = 1;")
    file(WRITE "${terminal_input}" "${text_query}\n${batch_query}\nSELECT \"campo\tassente\" FROM ledger;\n.quit\n")
    # Give SQL to the child directly. script sends an EOF character to the terminal on input EOF.
    execute_process(COMMAND /usr/bin/script -q /dev/null /bin/sh -c "exec \"$1\" \"$2\" < \"$3\""
        cli-terminal "${CLI}" "${database}" "${terminal_input}"
        INPUT_FILE /dev/null OUTPUT_VARIABLE terminal_output
        RESULT_VARIABLE terminal_status TIMEOUT 15)
    string(REPLACE "\r\n" "\n" terminal_output "${terminal_output}")
    string(FIND "${terminal_output}" "caffè\\x09filtro\tvalore" safe_cell)
    string(FIND "${terminal_output}" "unknown column: campo\\x09assente" safe_diagnostic)
    string(REPEAT "q\\x09" 300 escaped_alternating)
    string(FIND "${terminal_output}" "${escaped_alternating}${long_run}\\xC2\\x9Bfine\n" safe_batch)
    if(NOT terminal_status STREQUAL "1" OR safe_cell EQUAL -1 OR safe_diagnostic EQUAL -1 OR safe_batch EQUAL -1)
        message(FATAL_ERROR "CLI terminal text rendering failed (${terminal_status}). Retained fixtures at ${scratch}")
    endif()
endif()

string(CONCAT usage "usage: glifistore [database.gsdb]\n" "One SQL statement per input line.\n"
    ".begin, .commit, .rollback, .consolidate, .help, .quit\n")
execute_process(COMMAND "${CLI}" --help RESULT_VARIABLE status OUTPUT_VARIABLE output
    ERROR_VARIABLE diagnostics TIMEOUT 15)
if(NOT status STREQUAL "0" OR NOT output STREQUAL usage OR NOT diagnostics STREQUAL "")
    message(FATAL_ERROR "CLI help failed (${status})")
endif()
check_session(session_help ".begin\n.help\n.commit\n" 0 "${usage}" "^$")

execute_process(COMMAND "${CLI}" "${database}" extra RESULT_VARIABLE status OUTPUT_VARIABLE output
    ERROR_VARIABLE diagnostics TIMEOUT 15)
if(NOT status STREQUAL "2" OR NOT output STREQUAL "" OR NOT diagnostics STREQUAL usage)
    message(FATAL_ERROR "CLI argument rejection failed (${status})")
endif()

if(UNIX)
    # A directory can be opened read-only but fails when the CLI reads from it.
    execute_process(COMMAND "${CLI}" INPUT_FILE "${scratch}" RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE diagnostics TIMEOUT 15)
    if(NOT status STREQUAL "1" OR NOT output STREQUAL "" OR
            NOT diagnostics STREQUAL "could not read standard input\n")
        message(FATAL_ERROR "CLI input error detection failed (${status}) with diagnostics [${diagnostics}]")
    endif()
    execute_process(COMMAND /bin/sh -c "exec 1>&-; exec \"$1\" --help" cli-closed-stdout "${CLI}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE diagnostics TIMEOUT 15)
    if(NOT status STREQUAL "1" OR NOT output STREQUAL "" OR
            NOT diagnostics STREQUAL "could not write standard output\n")
        message(FATAL_ERROR "CLI help output error failed (${status}) with diagnostics [${diagnostics}]")
    endif()
endif()

file(REMOVE_RECURSE "${scratch}")
message(STATUS "CLI transaction session checks passed")
