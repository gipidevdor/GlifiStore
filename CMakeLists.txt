# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)
project(GlifiStore VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(cmake/Platform.cmake)
option(GLIFISTORE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(GLIFISTORE_THREAD_SANITIZER "Enable ThreadSanitizer separately from ASan/UBSan" OFF)
option(GLIFISTORE_BENCHMARKS "Expose bounded opt-in native experiments" OFF)
option(GLIFISTORE_EXPERIMENTAL_METAL "Build the private macOS Metal experiments" OFF)
if(GLIFISTORE_SANITIZERS AND GLIFISTORE_THREAD_SANITIZER)
    message(FATAL_ERROR "ThreadSanitizer requires its own configuration, separate from ASan/UBSan")
endif()
if(GLIFISTORE_SANITIZERS AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    message(FATAL_ERROR "ASan/UBSan configuration requires a compatible Clang or GCC toolchain")
endif()
if(GLIFISTORE_THREAD_SANITIZER AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    message(FATAL_ERROR "ThreadSanitizer configuration requires a compatible Clang or GCC toolchain")
endif()
include(CTest)
include(cmake/QualityOptions.cmake)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
find_package(Threads REQUIRED)
include(cmake/VerifyCpp23.cmake)
include(cmake/VerifySqlGrammar.cmake)
include(cmake/Formatting.cmake)

# Requires formatting and applies the native C++23, warning and instrumentation policies.
function(glifistore_native target)
    add_dependencies(${target} glifistore_format_check)
    # These two targets bootstrap the checker. The scan covers their own source too.
    if(NOT target STREQUAL "glifistore_foundation" AND NOT target STREQUAL "glifistore_cpp23_policy")
        add_dependencies(${target} glifistore_cpp23_policy_check)
    endif()
    target_compile_features(${target} PUBLIC cxx_std_23)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror
        -Wconversion -Wshadow -Wold-style-cast -Wimplicit-fallthrough -Werror=unused-result)
    if(GLIFISTORE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PUBLIC -fsanitize=address,undefined)
    elseif(GLIFISTORE_THREAD_SANITIZER)
        target_compile_options(${target} PRIVATE -fsanitize=thread -fno-omit-frame-pointer)
        target_link_options(${target} PUBLIC -fsanitize=thread)
    endif()
    glifistore_quality_options(${target})
endfunction()

if(GLIFISTORE_EXPERIMENTAL_METAL)
    enable_language(OBJCXX)
    find_library(GLIFISTORE_METAL_FRAMEWORK Metal REQUIRED)
    find_library(GLIFISTORE_FOUNDATION_FRAMEWORK Foundation REQUIRED)
    add_library(glifistore_metal_experiments STATIC src/platform/metal_bigint_filter.mm
        src/platform/metal_bigint_order.mm src/platform/metal_bigint_count.mm)
    set_target_properties(glifistore_metal_experiments PROPERTIES
        OBJCXX_STANDARD 23 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)
    target_compile_options(glifistore_metal_experiments PRIVATE -fobjc-arc)
    target_include_directories(glifistore_metal_experiments PRIVATE
        "${PROJECT_SOURCE_DIR}/include" "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(glifistore_metal_experiments PRIVATE
        "${GLIFISTORE_METAL_FRAMEWORK}" "${GLIFISTORE_FOUNDATION_FRAMEWORK}")
    glifistore_native(glifistore_metal_experiments)
endif()

add_library(glifistore_foundation src/memory/arena.cpp src/types/scalars.cpp src/concurrency/parallel_executor.cpp)
add_library(GlifiStore::Foundation ALIAS glifistore_foundation)
target_include_directories(glifistore_foundation PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(glifistore_foundation PUBLIC Threads::Threads)
set_target_properties(glifistore_foundation PROPERTIES EXPORT_NAME Foundation)
glifistore_native(glifistore_foundation)

add_executable(glifistore_grammar_compiler tools/grammar_compiler/main.cpp)
glifistore_native(glifistore_grammar_compiler)
add_executable(glifistore_sql_grammar_audit tools/sql_grammar_audit/main.cpp)
glifistore_native(glifistore_sql_grammar_audit)
set(GENERATED_INCLUDE "${PROJECT_BINARY_DIR}/generated")
set(ISO_GRAMMAR_REPORT "${GENERATED_INCLUDE}/sql-standard-audit.json")
set(ISO_GRAMMAR_IR "${GENERATED_INCLUDE}/sql-standard-ir.jsonl")
add_custom_command(OUTPUT "${ISO_GRAMMAR_REPORT}" "${ISO_GRAMMAR_IR}"
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DAUDITOR=$<TARGET_FILE:glifistore_sql_grammar_audit>" "-DREPORT=${ISO_GRAMMAR_REPORT}"
        "-DIR=${ISO_GRAMMAR_IR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/AuditSqlGrammar.cmake"
    DEPENDS glifistore_sql_grammar_audit grammar/iso/sql-foundation-2023.bnf.xml grammar/iso/manifest.json
        cmake/AuditSqlGrammar.cmake cmake/VerifySqlGrammar.cmake
    VERBATIM)
add_custom_target(glifistore_sql_standard_baseline ALL DEPENDS "${ISO_GRAMMAR_REPORT}" "${ISO_GRAMMAR_IR}")
set(GENERATED_GRAMMAR "${GENERATED_INCLUDE}/glifistore/sql/generated_grammar.hpp")
add_custom_command(OUTPUT "${GENERATED_GRAMMAR}"
    COMMAND glifistore_grammar_compiler "${PROJECT_SOURCE_DIR}/grammar/sql.ebnf" "${GENERATED_GRAMMAR}"
    DEPENDS glifistore_grammar_compiler grammar/sql.ebnf
    VERBATIM)
add_library(glifistore_grammar src/lexer/lexer.cpp src/platform/sql_quote_scan.cpp
    src/platform/sql_space_scan.cpp src/parser/parser.cpp
    "${GENERATED_GRAMMAR}")
add_library(GlifiStore::Grammar ALIAS glifistore_grammar)
target_link_libraries(glifistore_grammar PUBLIC glifistore_foundation)
target_include_directories(glifistore_grammar PRIVATE "${GENERATED_INCLUDE}" "${PROJECT_SOURCE_DIR}/src")
set_target_properties(glifistore_grammar PROPERTIES EXPORT_NAME Grammar)
glifistore_native(glifistore_grammar)

set(paged_storage_sources src/storage/paged/wire.cpp src/storage/paged/replay.cpp src/storage/paged/file.cpp
    src/platform/paged_file_open.cpp src/platform/inline_bigint_tags.cpp src/platform/relative_row_slots.cpp
    src/platform/primary_bigint_slots.cpp
    src/storage/paged/allocation.cpp src/storage/paged/epochs.cpp src/storage/paged/rows.cpp
    src/storage/paged/row_cursor.cpp
    src/storage/paged/overflow.cpp src/storage/paged/table_descriptor.cpp
    src/storage/paged/catalog_tree.cpp src/storage/paged/row_values.cpp src/storage/paged/schema.cpp
    src/storage/paged/reachability.cpp src/storage/paged/reclamation_census.cpp src/catalog/paged_catalog_identity.cpp
    src/storage/paged/primary_index.cpp src/storage/paged/primary_insert.cpp
    src/storage/paged/row_append.cpp src/storage/paged/row_update.cpp)
set(storage_checksum_sources src/platform/storage_crc32c.cpp)
set(paged_column_storage_sources src/platform/byte_delta_selection.cpp
    src/storage/column/bigint_column_block.cpp src/storage/paged/bigint_column_page.cpp
    src/storage/paged/column_segment.cpp)
add_library(glifistore_storage ${storage_checksum_sources}
    ${paged_storage_sources} ${paged_column_storage_sources})
add_library(GlifiStore::Storage ALIAS glifistore_storage)
target_link_libraries(glifistore_storage PUBLIC glifistore_foundation Threads::Threads)
target_include_directories(glifistore_storage PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_target_properties(glifistore_storage PROPERTIES EXPORT_NAME Storage)
glifistore_native(glifistore_storage)

set(engine_catalog_sources src/core/database.cpp src/core/memory_primary_key.cpp src/catalog/catalog_validation.cpp
    src/catalog/paged_catalog_reader.cpp src/catalog/paged_primary_read.cpp
    src/catalog/paged_catalog_writer.cpp src/execution/executor.cpp src/execution/json_predicate.cpp
    src/execution/paged_row_spool.cpp src/execution/paged_table.cpp src/core/paged_transaction.cpp
    src/platform/named_zone.cpp
    src/platform/ordered_sort_work.cpp src/platform/fulltext_word.cpp src/platform/packed_bigint_match.cpp
    src/platform/packed_bigint_storage.cpp)
add_library(glifistore_engine ${engine_catalog_sources})
add_library(GlifiStore::Engine ALIAS glifistore_engine)
target_link_libraries(glifistore_engine PUBLIC glifistore_storage glifistore_grammar
    PRIVATE "$<LINK_LIBRARY:FRAMEWORK,CoreFoundation>")
target_include_directories(glifistore_engine PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_target_properties(glifistore_engine PROPERTIES EXPORT_NAME Engine)
glifistore_native(glifistore_engine)

add_executable(glifistore cli/main.cpp)
target_link_libraries(glifistore PRIVATE glifistore_engine)
target_include_directories(glifistore PRIVATE "${PROJECT_SOURCE_DIR}/src")
glifistore_native(glifistore)
add_executable(glifistore_assurance tools/assurance/main.cpp)
glifistore_native(glifistore_assurance)
add_executable(glifistore_cpp23_policy tools/cpp23_policy/main.cpp)
target_link_libraries(glifistore_cpp23_policy PRIVATE glifistore_foundation)
glifistore_native(glifistore_cpp23_policy)

if(GLIFISTORE_STATIC_ANALYSIS)
    add_executable(glifistore_quickstart_analysis EXCLUDE_FROM_ALL examples/quickstart/main.cpp)
    target_link_libraries(glifistore_quickstart_analysis PRIVATE glifistore_engine)
    glifistore_native(glifistore_quickstart_analysis)
endif()

# Native scheduler experiment; ordinary test builds run only its bounded self-test.
if(BUILD_TESTING OR GLIFISTORE_BENCHMARKS)
    add_executable(glifistore_darwin_scheduling_benchmark
        benchmarks/darwin_scheduling.cpp src/platform/dispatch_batch.cpp)
    target_include_directories(glifistore_darwin_scheduling_benchmark PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(glifistore_darwin_scheduling_benchmark PRIVATE glifistore_foundation)
    glifistore_native(glifistore_darwin_scheduling_benchmark)
    if(BUILD_TESTING)
        add_test(NAME darwin_scheduling COMMAND glifistore_darwin_scheduling_benchmark --self-test)
        set_tests_properties(darwin_scheduling PROPERTIES LABELS "quick;tooling;concurrency" TIMEOUT 30)
    endif()
endif()

if(GLIFISTORE_BENCHMARKS)
    add_executable(glifistore_column_delta_selection_benchmark EXCLUDE_FROM_ALL benchmarks/column_delta_selection.cpp)
    target_include_directories(glifistore_column_delta_selection_benchmark PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(glifistore_column_delta_selection_benchmark PRIVATE glifistore_storage)
    glifistore_native(glifistore_column_delta_selection_benchmark)
    add_executable(glifistore_commit_benchmark EXCLUDE_FROM_ALL benchmarks/commit_cost.cpp)
    target_link_libraries(glifistore_commit_benchmark PRIVATE glifistore_engine)
    target_include_directories(glifistore_commit_benchmark PRIVATE "${PROJECT_SOURCE_DIR}/src")
    glifistore_native(glifistore_commit_benchmark)
    add_executable(glifistore_writer_probe EXCLUDE_FROM_ALL benchmarks/writer_probe.cpp)
    target_link_libraries(glifistore_writer_probe PRIVATE glifistore_engine)
    glifistore_native(glifistore_writer_probe)
    add_executable(glifistore_parallel_benchmark EXCLUDE_FROM_ALL benchmarks/parallel_engine.cpp)
    target_link_libraries(glifistore_parallel_benchmark PRIVATE glifistore_engine)
    glifistore_native(glifistore_parallel_benchmark)
    add_executable(glifistore_select_rss_benchmark EXCLUDE_FROM_ALL benchmarks/select_rss.cpp)
    target_include_directories(glifistore_select_rss_benchmark PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(glifistore_select_rss_benchmark PRIVATE glifistore_engine)
    glifistore_native(glifistore_select_rss_benchmark)
    add_executable(glifistore_sql_quote_benchmark EXCLUDE_FROM_ALL benchmarks/sql_quote.cpp)
    target_include_directories(glifistore_sql_quote_benchmark PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(glifistore_sql_quote_benchmark PRIVATE glifistore_grammar)
    glifistore_native(glifistore_sql_quote_benchmark)
    add_executable(glifistore_sql_parse_benchmark EXCLUDE_FROM_ALL benchmarks/sql_parse.cpp)
    target_link_libraries(glifistore_sql_parse_benchmark PRIVATE glifistore_grammar)
    glifistore_native(glifistore_sql_parse_benchmark)
    add_executable(glifistore_storage_byte_checks_benchmark EXCLUDE_FROM_ALL benchmarks/storage_byte_checks.cpp)
    target_link_libraries(glifistore_storage_byte_checks_benchmark PRIVATE glifistore_storage)
    target_include_directories(glifistore_storage_byte_checks_benchmark PRIVATE "${PROJECT_SOURCE_DIR}/src")
    glifistore_native(glifistore_storage_byte_checks_benchmark)
    if(GLIFISTORE_EXPERIMENTAL_METAL)
        add_executable(glifistore_metal_bigint_benchmark EXCLUDE_FROM_ALL benchmarks/metal_bigint_filter.cpp)
        target_include_directories(glifistore_metal_bigint_benchmark PRIVATE
            "${PROJECT_SOURCE_DIR}/include" "${PROJECT_SOURCE_DIR}/src")
        target_link_libraries(glifistore_metal_bigint_benchmark PRIVATE glifistore_metal_experiments)
        glifistore_native(glifistore_metal_bigint_benchmark)
        add_executable(glifistore_metal_bigint_order_benchmark EXCLUDE_FROM_ALL benchmarks/metal_bigint_order.cpp)
        target_include_directories(glifistore_metal_bigint_order_benchmark PRIVATE
            "${PROJECT_SOURCE_DIR}/include" "${PROJECT_SOURCE_DIR}/src")
        target_link_libraries(glifistore_metal_bigint_order_benchmark PRIVATE glifistore_metal_experiments)
        glifistore_native(glifistore_metal_bigint_order_benchmark)
        add_executable(glifistore_metal_bigint_count_benchmark EXCLUDE_FROM_ALL
            benchmarks/metal_bigint_count_batch.cpp benchmarks/bigint_count_cpu.cpp)
        target_include_directories(glifistore_metal_bigint_count_benchmark PRIVATE
            "${PROJECT_SOURCE_DIR}/include" "${PROJECT_SOURCE_DIR}/src")
        target_link_libraries(glifistore_metal_bigint_count_benchmark PRIVATE glifistore_metal_experiments)
        glifistore_native(glifistore_metal_bigint_count_benchmark)
    endif()
endif()

if(BUILD_TESTING)
    add_executable(glifistore_benchmark_process_metrics_tests tests/benchmark_process_metrics_tests.cpp)
    target_include_directories(glifistore_benchmark_process_metrics_tests PRIVATE
        "${PROJECT_SOURCE_DIR}/src" "${PROJECT_SOURCE_DIR}/benchmarks")
    target_link_libraries(glifistore_benchmark_process_metrics_tests PRIVATE glifistore_foundation)
    glifistore_native(glifistore_benchmark_process_metrics_tests)
    add_test(NAME benchmark_process_metrics COMMAND glifistore_benchmark_process_metrics_tests)
    set_tests_properties(benchmark_process_metrics PROPERTIES LABELS "quick;tooling" TIMEOUT 30)
    if(GLIFISTORE_EXPERIMENTAL_METAL)
        foreach(kernel IN ITEMS metal_bigint_filter metal_bigint_order metal_bigint_count)
            add_executable(glifistore_${kernel}_tests tests/${kernel}_tests.cpp)
            target_include_directories(glifistore_${kernel}_tests PRIVATE
                "${PROJECT_SOURCE_DIR}/include" "${PROJECT_SOURCE_DIR}/src")
            target_link_libraries(glifistore_${kernel}_tests PRIVATE glifistore_metal_experiments)
            glifistore_native(glifistore_${kernel}_tests)
            add_test(NAME ${kernel} COMMAND glifistore_${kernel}_tests)
            set_tests_properties(${kernel} PROPERTIES LABELS "experimental;metal" SKIP_RETURN_CODE 77)
        endforeach()
    endif()
    foreach(suite IN ITEMS foundation scalar sql column_block engine relational_integration catalog concurrency publication parallel property sql_metamorphic vfs)
        add_executable(glifistore_${suite}_tests tests/${suite}_tests.cpp)
        target_link_libraries(glifistore_${suite}_tests PRIVATE glifistore_engine)
        glifistore_native(glifistore_${suite}_tests)
        add_test(NAME ${suite} COMMAND glifistore_${suite}_tests)
    endforeach()
    foreach(backend IN ITEMS memory durable)
        add_test(NAME join_windows_${backend} COMMAND glifistore_relational_integration_tests --join-windows ${backend})
    endforeach()
    add_test(NAME adaptive_execution COMMAND glifistore_engine_tests --adaptive-execution)
    add_test(NAME paged_execution COMMAND glifistore_engine_tests --paged-execution)
    add_test(NAME paged_filtered_sum COMMAND glifistore_engine_tests --paged-filtered-sum)
    add_test(NAME paged_join_parity COMMAND glifistore_engine_tests --paged-join-parity)
    add_test(NAME paged_compound_keys COMMAND glifistore_engine_tests --paged-compound-keys)
    foreach(phase IN ITEMS spill partial resident spill_work resident_work)
        add_test(NAME paged_resident_join_${phase} COMMAND glifistore_engine_tests --paged-resident-join-arrays ${phase})
    endforeach()
    add_test(NAME paged_compound_on COMMAND glifistore_engine_tests --paged-compound-on durable)
    add_test(NAME paged_compound_on_memory COMMAND glifistore_engine_tests --paged-compound-on memory)
    foreach(operator IN ITEMS join ranking group membership)
        add_test(NAME paged_${operator}_coordinates COMMAND glifistore_engine_tests --paged-${operator})
    endforeach()
    add_executable(glifistore_v3_public_database_tests tests/v3_public_database_tests.cpp)
    target_include_directories(glifistore_v3_public_database_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(glifistore_v3_public_database_tests PRIVATE glifistore_engine)
    glifistore_native(glifistore_v3_public_database_tests)
    add_test(NAME v3_public_database COMMAND glifistore_v3_public_database_tests)
    set_tests_properties(v3_public_database PROPERTIES LABELS "quick;concurrency;storage;integration")
    add_test(NAME v3_metadata_only_erasure
        COMMAND glifistore_v3_public_database_tests --metadata-only-erasure)
    set_tests_properties(v3_metadata_only_erasure PROPERTIES LABELS "quick;concurrency;storage;integration")
    target_include_directories(glifistore_foundation_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_include_directories(glifistore_sql_tests PRIVATE "${GENERATED_INCLUDE}" "${PROJECT_SOURCE_DIR}/src")
    target_include_directories(glifistore_catalog_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_include_directories(glifistore_vfs_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_include_directories(glifistore_sql_metamorphic_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
    set_tests_properties(sql_metamorphic PROPERTIES LABELS "quick;integration;sql_logic" TIMEOUT 90)
    foreach(suite IN ITEMS scalar column_block engine relational_integration parallel)
        target_include_directories(glifistore_${suite}_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
    endforeach()
    set(paged_test_suites paged_wire paged_allocation paged_epoch paged_rows paged_row_cursor paged_overflow paged_table_descriptor paged_protocol_model
        paged_catalog_tree paged_row_values paged_schema paged_primary_index paged_row_update)
    if(UNIX)
        list(APPEND paged_test_suites paged_storage)
    endif()
    foreach(suite IN LISTS paged_test_suites)
        add_executable(glifistore_${suite}_tests tests/${suite}_tests.cpp)
        target_include_directories(glifistore_${suite}_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
        target_link_libraries(glifistore_${suite}_tests PRIVATE glifistore_storage)
        glifistore_native(glifistore_${suite}_tests)
        add_test(NAME ${suite} COMMAND glifistore_${suite}_tests)
        set_tests_properties(${suite} PROPERTIES LABELS "quick;storage")
    endforeach()
    set(paged_catalog_test_suites paged_catalog_reader paged_catalog_identity paged_catalog_writer
        paged_catalog_writer_values)
    foreach(suite IN LISTS paged_catalog_test_suites)
        add_executable(glifistore_${suite}_tests tests/${suite}_tests.cpp)
        target_include_directories(glifistore_${suite}_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
        target_link_libraries(glifistore_${suite}_tests PRIVATE glifistore_engine)
        glifistore_native(glifistore_${suite}_tests)
        add_test(NAME ${suite} COMMAND glifistore_${suite}_tests)
        set_tests_properties(${suite} PROPERTIES LABELS "quick;storage")
    endforeach()
    add_test(NAME paged_incremental_column_groups
        COMMAND glifistore_paged_catalog_writer_tests --incremental-column-groups)
    set_tests_properties(paged_incremental_column_groups PROPERTIES LABELS "quick;storage;concurrency")
    add_test(NAME paged_incremental_mixed_groups
        COMMAND glifistore_paged_catalog_writer_tests --incremental-mixed-groups)
    add_test(NAME paged_incremental_geometry_fallback
        COMMAND glifistore_paged_catalog_writer_tests --incremental-geometry-fallback)
    add_test(NAME paged_incremental_nullable_groups
        COMMAND glifistore_paged_catalog_writer_tests --incremental-nullable-groups)
    set_tests_properties(paged_incremental_mixed_groups paged_incremental_geometry_fallback
        paged_incremental_nullable_groups PROPERTIES LABELS "quick;storage;concurrency")
    add_test(NAME paged_counted_directory_rank
        COMMAND glifistore_paged_catalog_writer_tests --counted-directory-rank)
    set_tests_properties(paged_counted_directory_rank PROPERTIES LABELS "quick;storage;concurrency")
    add_test(NAME paged_pair_publication
        COMMAND glifistore_paged_catalog_writer_tests --pair-publication)
    set_tests_properties(paged_pair_publication PROPERTIES LABELS "quick;storage;concurrency")
    set_property(TEST paged_epoch paged_rows paged_row_cursor paged_primary_index
        paged_catalog_reader paged_catalog_writer APPEND PROPERTY LABELS concurrency)
    if(TEST paged_storage)
        set_property(TEST paged_storage APPEND PROPERTY LABELS concurrency)
    endif()
    add_test(NAME grammar_analysis COMMAND glifistore_grammar_compiler --self-test)
    add_test(NAME grammar_check COMMAND glifistore_grammar_compiler --check "${PROJECT_SOURCE_DIR}/grammar/sql.ebnf")
    add_test(NAME grammar_generation_reproducibility COMMAND "${CMAKE_COMMAND}"
        "-DCOMPILER=$<TARGET_FILE:glifistore_grammar_compiler>" "-DINPUT=${PROJECT_SOURCE_DIR}/grammar/sql.ebnf"
        "-DBUILD_DIRECTORY=${PROJECT_BINARY_DIR}" -P "${PROJECT_SOURCE_DIR}/cmake/CheckGrammarGeneration.cmake")
    add_test(NAME iso_grammar_auditor COMMAND glifistore_sql_grammar_audit --self-test)
    add_test(NAME iso_grammar_provenance COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/VerifySqlGrammar.cmake")
    add_test(NAME iso_grammar_reproducibility COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DAUDITOR=$<TARGET_FILE:glifistore_sql_grammar_audit>" "-DREPORT=${ISO_GRAMMAR_REPORT}"
        "-DIR=${ISO_GRAMMAR_IR}" "-DVERIFY_ONLY=ON"
        -P "${PROJECT_SOURCE_DIR}/cmake/AuditSqlGrammar.cmake")
    add_test(NAME assurance_parser COMMAND glifistore_assurance --self-test)
    add_test(NAME assurance_metadata COMMAND glifistore_assurance "${PROJECT_SOURCE_DIR}")
    add_test(NAME cpp23_policy_self_test COMMAND glifistore_cpp23_policy --self-test)
    add_test(NAME cpp23_policy_repository COMMAND glifistore_cpp23_policy "${PROJECT_SOURCE_DIR}")
    add_test(NAME platform_configuration COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}" "-DOSX_SYSROOT=${CMAKE_OSX_SYSROOT}"
        -P "${PROJECT_SOURCE_DIR}/cmake/CheckPlatformAdmission.cmake")

    # Never link this executable to the ordinary Storage/Engine libraries: NativeFile
    # has a different private test definition, so mixing variants would violate ODR.
    if(UNIX OR GLIFISTORE_FUZZING)
        add_library(glifistore_fault_engine STATIC EXCLUDE_FROM_ALL
            ${storage_checksum_sources}
            ${paged_storage_sources} ${paged_column_storage_sources}
            ${engine_catalog_sources})
        target_compile_definitions(glifistore_fault_engine PRIVATE GLIFISTORE_VFS_FAULT_TESTING=1)
        target_include_directories(glifistore_fault_engine PRIVATE "${PROJECT_SOURCE_DIR}/src")
        target_link_libraries(glifistore_fault_engine PUBLIC glifistore_grammar Threads::Threads
            PRIVATE "$<LINK_LIBRARY:FRAMEWORK,CoreFoundation>")
        glifistore_native(glifistore_fault_engine)
    endif()
    if(UNIX)
        add_executable(glifistore_paged_fault_tests tests/paged_storage_tests.cpp)
        target_compile_definitions(glifistore_paged_fault_tests PRIVATE GLIFISTORE_VFS_FAULT_TESTING=1)
        target_include_directories(glifistore_paged_fault_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
        target_link_libraries(glifistore_paged_fault_tests PRIVATE glifistore_fault_engine)
        glifistore_native(glifistore_paged_fault_tests)
        add_test(NAME paged_fault COMMAND glifistore_paged_fault_tests)
        set_tests_properties(paged_fault PROPERTIES LABELS "fault;storage")
    endif()
    add_executable(glifistore_macos_sync_tests tests/macos_sync_tests.cpp)
    target_include_directories(glifistore_macos_sync_tests PRIVATE
        "${PROJECT_SOURCE_DIR}/include" "${PROJECT_SOURCE_DIR}/src")
    glifistore_native(glifistore_macos_sync_tests)
    add_test(NAME macos_sync COMMAND glifistore_macos_sync_tests)
endif()

include(cmake/CapacityChecks.cmake)
include(cmake/SqlLogicTests.cmake)
include(cmake/SQLiteComparison.cmake)
include(cmake/QualityChecks.cmake)
if(TARGET glifistore_quick_checks)
    add_dependencies(glifistore_quick_checks glifistore_capacity_tests glifistore_sql_logic_checks)
    add_dependencies(glifistore_race_checks glifistore_concurrent_writer_tests)
    set_tests_properties(capacity PROPERTIES TIMEOUT 120)
endif()

if(BUILD_TESTING)
    add_test(NAME documentation_policy COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${PROJECT_SOURCE_DIR}" "-DBINARY_DIR=${PROJECT_BINARY_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/CheckDocumentationPolicy.cmake")
    set_tests_properties(documentation_policy PROPERTIES LABELS "quick;tooling" TIMEOUT 30)

    add_test(NAME install_smoke_layout COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${PROJECT_SOURCE_DIR}" "-DBINARY_DIR=${PROJECT_BINARY_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/CheckInstallSmokeLayout.cmake")
    set_tests_properties(install_smoke_layout PROPERTIES LABELS "quick;tooling" TIMEOUT 30)

    add_test(NAME verification_command_record COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${PROJECT_SOURCE_DIR}" "-DBINARY_DIR=${PROJECT_BINARY_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/CheckVerificationCommandRecord.cmake")
    set_tests_properties(verification_command_record PROPERTIES LABELS "quick;tooling" TIMEOUT 30)

    add_test(NAME development_test_entrypoint COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${PROJECT_SOURCE_DIR}" "-DBINARY_DIR=${PROJECT_BINARY_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/CheckDevelopmentTestEntrypoint.cmake")
    set_tests_properties(development_test_entrypoint PROPERTIES LABELS "quick;tooling" TIMEOUT 30)

    add_test(NAME cli_session COMMAND "${CMAKE_COMMAND}"
        "-DCLI=$<TARGET_FILE:glifistore>" "-DWORK_DIRECTORY=${PROJECT_BINARY_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/CheckCliSession.cmake")
    set_tests_properties(cli_session PROPERTIES LABELS "integration" TIMEOUT 60)
    if(GLIFISTORE_COVERAGE)
        set_property(TEST cli_session APPEND PROPERTY ENVIRONMENT
            "LLVM_PROFILE_FILE=${PROJECT_BINARY_DIR}/verification/coverage/raw/glifistore/%p-%m.profraw")
    endif()
endif()

set(installed_libraries glifistore_foundation glifistore_grammar glifistore_storage glifistore_engine)
# Record the effective destinations used by this install configuration for the isolated smoke check.
file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/glifistore-install-layout-$<CONFIG>.txt"
    CONTENT "bin=${CMAKE_INSTALL_BINDIR}\nlib=${CMAKE_INSTALL_LIBDIR}\ninclude=${CMAKE_INSTALL_INCLUDEDIR}\n")
if(BUILD_SHARED_LIBS)
    set(cli_install_rpath "${CMAKE_INSTALL_FULL_LIBDIR}")
    if(NOT IS_ABSOLUTE "${CMAKE_INSTALL_BINDIR}" AND NOT IS_ABSOLUTE "${CMAKE_INSTALL_LIBDIR}")
        cmake_path(RELATIVE_PATH CMAKE_INSTALL_FULL_LIBDIR
            BASE_DIRECTORY "${CMAKE_INSTALL_FULL_BINDIR}" OUTPUT_VARIABLE cli_relative_libdir)
        set(cli_install_rpath "@loader_path/${cli_relative_libdir}")
    endif()
    set_property(TARGET glifistore APPEND PROPERTY INSTALL_RPATH "${cli_install_rpath}")
    set_property(TARGET ${installed_libraries} APPEND PROPERTY INSTALL_RPATH "@loader_path")
endif()

install(TARGETS ${installed_libraries}
    EXPORT GlifiStoreTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS glifistore RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT GlifiStoreTargets NAMESPACE GlifiStore:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/GlifiStore)
configure_package_config_file(cmake/GlifiStoreConfig.cmake.in "${PROJECT_BINARY_DIR}/GlifiStoreConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/GlifiStore)
write_basic_package_version_file("${PROJECT_BINARY_DIR}/GlifiStoreConfigVersion.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMinorVersion)
install(FILES "${PROJECT_BINARY_DIR}/GlifiStoreConfig.cmake" "${PROJECT_BINARY_DIR}/GlifiStoreConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/GlifiStore)

include(cmake/FormattingTests.cmake)
