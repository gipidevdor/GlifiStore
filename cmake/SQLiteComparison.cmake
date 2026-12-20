# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

option(GLIFISTORE_SQLITE_COMPARISON "Build the bounded opt-in SQL reference comparison" OFF)
if(NOT GLIFISTORE_SQLITE_COMPARISON)
    return()
endif()

# Link the reference library only into this development executable.
find_package(SQLite3 3.8.8.2 REQUIRED)
if(TARGET SQLite3::SQLite3)
    set(reference_comparison_library SQLite3::SQLite3)
else()
    # CMake 3.25 supplies the older imported-target spelling.
    set(reference_comparison_library SQLite::SQLite3)
endif()

set(reference_comparison_revision unknown)
set(reference_comparison_dirty unknown)
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${PROJECT_SOURCE_DIR}" rev-parse HEAD
        RESULT_VARIABLE revision_status OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${PROJECT_SOURCE_DIR}" status --porcelain
        RESULT_VARIABLE dirty_status OUTPUT_VARIABLE dirty OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET)
    if(revision_status EQUAL 0)
        set(reference_comparison_revision "${revision}")
    endif()
    if(dirty_status EQUAL 0)
        if(dirty STREQUAL "")
            set(reference_comparison_dirty false)
        else()
            set(reference_comparison_dirty true)
        endif()
    endif()
endif()

# Hex avoids injecting user-supplied flag quoting into a C++ string literal.
string(HEX "${CMAKE_CXX_FLAGS}" reference_comparison_global_flags)
add_executable(glifistore_sqlite_comparison benchmarks/sqlite_comparison.cpp)
target_include_directories(glifistore_sqlite_comparison PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(glifistore_sqlite_comparison PRIVATE glifistore_engine ${reference_comparison_library})
target_compile_definitions(glifistore_sqlite_comparison PRIVATE
    "GLIFISTORE_SQLCMP_COMPILER=\"${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}\""
    "GLIFISTORE_SQLCMP_CMAKE=\"${CMAKE_VERSION}\""
    "GLIFISTORE_SQLCMP_SYSTEM=\"${CMAKE_SYSTEM_NAME}\""
    "GLIFISTORE_SQLCMP_PROCESSOR=\"${CMAKE_SYSTEM_PROCESSOR}\""
    "GLIFISTORE_SQLCMP_CONFIG=\"$<CONFIG>\""
    "GLIFISTORE_SQLCMP_REVISION=\"${reference_comparison_revision}\""
    "GLIFISTORE_SQLCMP_DIRTY=\"${reference_comparison_dirty}\""
    "GLIFISTORE_SQLCMP_FLAGS_HEX=\"${reference_comparison_global_flags}\""
    "GLIFISTORE_SQLCMP_ASAN=$<BOOL:${GLIFISTORE_SANITIZERS}>"
    "GLIFISTORE_SQLCMP_TSAN=$<BOOL:${GLIFISTORE_THREAD_SANITIZER}>"
    "GLIFISTORE_SQLCMP_COVERAGE=$<BOOL:${GLIFISTORE_COVERAGE}>"
    "GLIFISTORE_SQLCMP_FUZZING=$<BOOL:${GLIFISTORE_FUZZING}>")
foreach(configuration IN ITEMS Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${configuration}" configuration_key)
    string(HEX "${CMAKE_CXX_FLAGS_${configuration_key}}" configuration_flags)
    target_compile_definitions(glifistore_sqlite_comparison PRIVATE
        "$<$<CONFIG:${configuration}>:GLIFISTORE_SQLCMP_CONFIG_FLAGS_HEX=\"${configuration_flags}\">")
endforeach()
glifistore_native(glifistore_sqlite_comparison)
add_executable(glifistore_reference_scale EXCLUDE_FROM_ALL benchmarks/reference_scale.cpp)
target_include_directories(glifistore_reference_scale PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(glifistore_reference_scale PRIVATE glifistore_engine ${reference_comparison_library})
glifistore_native(glifistore_reference_scale)
foreach(workload IN ITEMS workloads concurrency large)
    set(target "glifistore_reference_${workload}")
    add_executable(${target} benchmarks/reference_${workload}.cpp)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(${target} PRIVATE glifistore_engine ${reference_comparison_library})
    glifistore_native(${target})
endforeach()
if(BUILD_TESTING)
    add_test(NAME sqlite_comparison_smoke COMMAND glifistore_sqlite_comparison
        --rows 17 --samples 1 --mode memory)
    add_test(NAME sqlite_point_update_memory COMMAND glifistore_sqlite_comparison
        --rows 129 --samples 1 --mode memory --workload point-update)
    add_test(NAME sqlite_point_update_file COMMAND glifistore_sqlite_comparison
        --rows 129 --samples 1 --mode file --directory "${PROJECT_BINARY_DIR}" --workload point-update)
    set_tests_properties(sqlite_comparison_smoke sqlite_point_update_memory sqlite_point_update_file
        PROPERTIES LABELS "tooling;comparison" TIMEOUT 60)
    foreach(engine IN ITEMS delta consolidated reference)
        foreach(workload IN ITEMS crud analytic text read mixed recovery large)
            if(workload MATCHES "^(crud|analytic|text)$")
                set(probe glifistore_reference_workloads)
                set(arguments "${engine};${workload};64;2")
            elseif(workload STREQUAL "large")
                set(probe glifistore_reference_large)
                set(arguments "${engine};32")
            elseif(workload STREQUAL "recovery")
                set(probe glifistore_reference_concurrency)
                set(arguments "${engine};${workload};64;1;1")
            else()
                set(probe glifistore_reference_concurrency)
                set(arguments "${engine};${workload};64;2;2")
            endif()
            set(test_name "reference_${engine}_${workload}")
            add_test(NAME ${test_name} COMMAND "${CMAKE_COMMAND}"
                "-DPROBE=$<TARGET_FILE:${probe}>" "-DARGUMENTS=${arguments}"
                "-DSCRATCH=${PROJECT_BINARY_DIR}" -P "${PROJECT_SOURCE_DIR}/cmake/ReferenceCampaignSmoke.cmake")
            set_tests_properties(${test_name} PROPERTIES LABELS "tooling;comparison" TIMEOUT 120)
            if(workload MATCHES "^(read|mixed|recovery)$")
                set_property(TEST ${test_name} APPEND PROPERTY LABELS concurrency)
            endif()
            if(GLIFISTORE_COVERAGE)
                set_property(TEST ${test_name} APPEND PROPERTY ENVIRONMENT
                    "LLVM_PROFILE_FILE=${PROJECT_BINARY_DIR}/verification/coverage/raw/${probe}/%p-%m.profraw")
            endif()
        endforeach()
    endforeach()
    if(GLIFISTORE_COVERAGE)
        set_property(TEST sqlite_comparison_smoke sqlite_point_update_memory sqlite_point_update_file
            APPEND PROPERTY ENVIRONMENT
            "LLVM_PROFILE_FILE=${PROJECT_BINARY_DIR}/verification/coverage/raw/glifistore_sqlite_comparison/%p-%m.profraw")
    endif()
endif()
