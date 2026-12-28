# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

# Public headers must compile without relying on an earlier include's declarations.
file(GLOB_RECURSE public_headers CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_SOURCE_DIR}/include/*.hpp" "${PROJECT_SOURCE_DIR}/include/*.h" "${PROJECT_SOURCE_DIR}/include/*.hxx")
set(header_units)
foreach(header IN LISTS public_headers)
    string(SHA256 identifier "${header}")
    set(unit "${PROJECT_BINARY_DIR}/header-checks/${identifier}.cpp")
    file(GENERATE OUTPUT "${unit}" CONTENT
        "// SPDX-FileCopyrightText: 2026 GlifiStore contributors\n// SPDX-License-Identifier: BSD-3-Clause\n\n#include <${header}>\n")
    list(APPEND header_units "${unit}")
endforeach()
add_library(glifistore_header_checks OBJECT EXCLUDE_FROM_ALL ${header_units})
target_include_directories(glifistore_header_checks PRIVATE "${PROJECT_SOURCE_DIR}/include")
glifistore_native(glifistore_header_checks)

# Keep the source check mandatory while avoiding repeated scans of unchanged inputs.
# The generated inventory also invalidates the stamp when a source is removed/renamed.
set(policy_patterns)
foreach(directory IN ITEMS include src tests tools cli examples benchmarks fuzzing)
    foreach(extension IN ITEMS c cc cpp cxx h hh hpp hxx inl ipp ixx cppm mm)
        list(APPEND policy_patterns "${PROJECT_SOURCE_DIR}/${directory}/*.${extension}")
    endforeach()
endforeach()
file(GLOB_RECURSE policy_inputs CONFIGURE_DEPENDS ${policy_patterns})
list(FILTER policy_inputs EXCLUDE REGEX "/tests/sql_logic/upstream/")
set(policy_inventory "${PROJECT_BINARY_DIR}/verification/policy-inputs.txt")
file(GENERATE OUTPUT "${policy_inventory}" CONTENT "${policy_inputs}\n")
set(policy_stamp "${PROJECT_BINARY_DIR}/verification/cpp23-policy.stamp")
add_custom_command(OUTPUT "${policy_stamp}"
    COMMAND glifistore_cpp23_policy "${PROJECT_SOURCE_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E touch "${policy_stamp}"
    DEPENDS glifistore_cpp23_policy ${policy_inputs} "${policy_inventory}"
    VERBATIM)
add_custom_target(glifistore_cpp23_policy_check DEPENDS "${policy_stamp}")
add_custom_target(glifistore_quality_checks ALL
    DEPENDS glifistore_header_checks glifistore_cpp23_policy_check)

if(BUILD_TESTING)
    set_tests_properties(foundation scalar sql column_block PROPERTIES LABELS "quick;unit")
    set_tests_properties(catalog PROPERTIES LABELS "quick;unit;concurrency")
    set_tests_properties(vfs PROPERTIES LABELS "quick;storage")
    if(TEST macos_sync)
        set_tests_properties(macos_sync PROPERTIES LABELS "quick;storage")
    endif()
    set_tests_properties(engine adaptive_execution concurrency publication parallel PROPERTIES LABELS "quick;concurrency")
    set_tests_properties(paged_execution paged_filtered_sum paged_join_coordinates paged_ranking_coordinates
        paged_group_coordinates paged_membership_coordinates paged_join_parity paged_compound_keys paged_compound_on paged_compound_on_memory
        paged_resident_join_spill paged_resident_join_partial paged_resident_join_resident
        paged_resident_join_spill_work paged_resident_join_resident_work
        PROPERTIES LABELS "quick;concurrency;storage")
    set_tests_properties(relational_integration join_windows_memory join_windows_durable
        PROPERTIES LABELS "quick;concurrency;integration")
    set_tests_properties(property PROPERTIES LABELS "property")
    set_tests_properties(grammar_analysis grammar_check grammar_generation_reproducibility
        iso_grammar_auditor iso_grammar_provenance iso_grammar_reproducibility
        assurance_parser assurance_metadata cpp23_policy_self_test cpp23_policy_repository platform_configuration
        PROPERTIES LABELS "quick;tooling")
    get_property(native_tests DIRECTORY PROPERTY TESTS)
    set_tests_properties(${native_tests} PROPERTIES TIMEOUT 60)
    if(GLIFISTORE_THREAD_SANITIZER)
        # Bound the combined suite while it exercises the qualified native paths under TSan.
        set_tests_properties(engine PROPERTIES TIMEOUT 120)
    endif()
    add_custom_target(glifistore_quick_checks DEPENDS glifistore_darwin_scheduling_benchmark glifistore_quality_checks
        glifistore_sql_standard_baseline glifistore_assurance glifistore_v3_public_database_tests
        glifistore_benchmark_process_metrics_tests)
    foreach(suite IN ITEMS foundation scalar sql column_block engine relational_integration catalog concurrency publication parallel sql_metamorphic vfs)
        add_dependencies(glifistore_quick_checks glifistore_${suite}_tests)
    endforeach()
    foreach(suite IN LISTS paged_test_suites paged_catalog_test_suites)
        add_dependencies(glifistore_quick_checks glifistore_${suite}_tests)
    endforeach()
    if(TARGET glifistore_macos_sync_tests)
        add_dependencies(glifistore_quick_checks glifistore_macos_sync_tests)
    endif()
    add_custom_target(glifistore_race_checks DEPENDS glifistore_relational_integration_tests glifistore_darwin_scheduling_benchmark glifistore_engine_tests glifistore_catalog_tests
        glifistore_concurrency_tests glifistore_publication_tests glifistore_parallel_tests
        glifistore_paged_epoch_tests glifistore_paged_rows_tests glifistore_paged_row_cursor_tests
        glifistore_paged_primary_index_tests glifistore_paged_catalog_reader_tests
        glifistore_paged_catalog_writer_tests glifistore_v3_public_database_tests glifistore_cpp23_policy_check)
    if(TEST paged_storage)
        add_dependencies(glifistore_race_checks glifistore_paged_storage_tests)
    endif()
    if(TEST consolidation_interleaving)
        add_dependencies(glifistore_race_checks glifistore_concurrent_writer_fault_tests)
    endif()
    if(TARGET glifistore_reference_concurrency)
        add_dependencies(glifistore_race_checks glifistore_reference_concurrency)
    endif()
endif()

if(GLIFISTORE_FUZZING OR (GLIFISTORE_STATIC_ANALYSIS AND BUILD_TESTING))
    foreach(harness IN ITEMS sql_frontend paged_file)
        if(GLIFISTORE_FUZZING)
            add_executable(glifistore_fuzz_${harness} "fuzzing/${harness}.cpp")
        else()
            # Analyze the real entry points without linking a fuzzer runtime.
            add_library(glifistore_fuzz_${harness} OBJECT EXCLUDE_FROM_ALL "fuzzing/${harness}.cpp")
        endif()
        if(harness STREQUAL "paged_file")
            target_link_libraries(glifistore_fuzz_${harness} PRIVATE glifistore_fault_engine)
            target_compile_definitions(glifistore_fuzz_${harness} PRIVATE GLIFISTORE_VFS_FAULT_TESTING=1)
            target_include_directories(glifistore_fuzz_${harness} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
        else()
            target_link_libraries(glifistore_fuzz_${harness} PRIVATE glifistore_engine)
        endif()
        target_include_directories(glifistore_fuzz_${harness} PRIVATE "${PROJECT_SOURCE_DIR}/src")
        glifistore_native(glifistore_fuzz_${harness})
        if(GLIFISTORE_FUZZING)
            target_compile_options(glifistore_fuzz_${harness} PRIVATE -fsanitize=fuzzer)
            target_link_options(glifistore_fuzz_${harness} PRIVATE -fsanitize=fuzzer)
            file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/verification/fuzz-${harness}.txt"
                CONTENT "$<TARGET_FILE:glifistore_fuzz_${harness}>\n")
        endif()
    endforeach()
endif()
if(GLIFISTORE_FUZZING)
    add_custom_target(glifistore_fuzz_checks
        DEPENDS glifistore_fuzz_sql_frontend glifistore_fuzz_paged_file)
endif()
if(GLIFISTORE_STATIC_ANALYSIS)
    get_property(analysis_targets GLOBAL PROPERTY GLIFISTORE_ANALYSIS_TARGETS)
    add_custom_target(glifistore_static_checks DEPENDS glifistore_cpp23_policy_check ${analysis_targets})
endif()

if(GLIFISTORE_COVERAGE)
    set(profile_root "${PROJECT_BINARY_DIR}/verification/coverage/raw")
    foreach(suite IN ITEMS foundation scalar sql column_block engine relational_integration catalog concurrency publication parallel property sql_metamorphic vfs v3_public_database)
        set_property(TEST ${suite} APPEND PROPERTY ENVIRONMENT
            "LLVM_PROFILE_FILE=${profile_root}/glifistore_${suite}_tests/%p-%m.profraw")
    endforeach()
    set_property(TEST join_windows_memory join_windows_durable APPEND PROPERTY ENVIRONMENT
        "LLVM_PROFILE_FILE=${profile_root}/glifistore_relational_integration_tests/%p-%m.profraw")
    set_property(TEST v3_metadata_only_erasure APPEND PROPERTY ENVIRONMENT
        "LLVM_PROFILE_FILE=${profile_root}/glifistore_v3_public_database_tests/%p-%m.profraw")
    set_property(TEST adaptive_execution paged_execution paged_filtered_sum paged_join_coordinates
        paged_ranking_coordinates paged_group_coordinates paged_membership_coordinates paged_join_parity
        paged_compound_keys paged_compound_on paged_compound_on_memory paged_resident_join_spill paged_resident_join_partial
        paged_resident_join_resident paged_resident_join_spill_work paged_resident_join_resident_work
        APPEND PROPERTY ENVIRONMENT
        "LLVM_PROFILE_FILE=${profile_root}/glifistore_engine_tests/%p-%m.profraw")
    set_property(TEST concurrent_writer APPEND PROPERTY ENVIRONMENT
        "LLVM_PROFILE_FILE=${profile_root}/glifistore_concurrent_writer_tests/%p-%m.profraw")
    if(TEST concurrent_writer_fault)
        set_property(TEST concurrent_writer_fault consolidation_interleaving durable_read_overlap group_commit APPEND PROPERTY ENVIRONMENT
            "LLVM_PROFILE_FILE=${profile_root}/glifistore_concurrent_writer_fault_tests/%p-%m.profraw")
    endif()
    get_property(sql_logic_coverage_tests DIRECTORY PROPERTY TESTS)
    foreach(test IN LISTS sql_logic_coverage_tests)
        if(test MATCHES "^sql_logic_" AND NOT test STREQUAL "sql_logic_provenance")
            set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT
                "LLVM_PROFILE_FILE=${profile_root}/glifistore_sqllogictest/%p-%m.profraw")
        endif()
    endforeach()
    foreach(suite IN ITEMS ${paged_test_suites} ${paged_catalog_test_suites} paged_fault)
        if(TEST ${suite})
            set_property(TEST ${suite} APPEND PROPERTY ENVIRONMENT
                "LLVM_PROFILE_FILE=${profile_root}/glifistore_${suite}_tests/%p-%m.profraw")
        endif()
    endforeach()
    set_property(TEST paged_incremental_column_groups paged_incremental_mixed_groups
        paged_incremental_geometry_fallback paged_incremental_nullable_groups paged_counted_directory_rank
        paged_pair_publication
        APPEND PROPERTY ENVIRONMENT
        "LLVM_PROFILE_FILE=${profile_root}/glifistore_paged_catalog_writer_tests/%p-%m.profraw")
    if(TEST macos_sync)
        set_property(TEST macos_sync APPEND PROPERTY ENVIRONMENT
            "LLVM_PROFILE_FILE=${profile_root}/glifistore_macos_sync_tests/%p-%m.profraw")
    endif()
    foreach(kernel IN ITEMS metal_bigint_filter metal_bigint_order metal_bigint_count)
        if(TEST ${kernel})
            set_property(TEST ${kernel} APPEND PROPERTY ENVIRONMENT
                "LLVM_PROFILE_FILE=${profile_root}/glifistore_${kernel}_tests/%p-%m.profraw")
        endif()
    endforeach()
    set_property(TEST grammar_analysis grammar_check grammar_generation_reproducibility
        APPEND PROPERTY ENVIRONMENT "LLVM_PROFILE_FILE=${profile_root}/glifistore_grammar_compiler/%p-%m.profraw")
    set_property(TEST iso_grammar_auditor iso_grammar_reproducibility
        APPEND PROPERTY ENVIRONMENT "LLVM_PROFILE_FILE=${profile_root}/glifistore_sql_grammar_audit/%p-%m.profraw")
    set_property(TEST darwin_scheduling APPEND PROPERTY ENVIRONMENT
        "LLVM_PROFILE_FILE=${profile_root}/glifistore_darwin_scheduling_benchmark/%p-%m.profraw")
    set_property(TEST benchmark_process_metrics APPEND PROPERTY ENVIRONMENT
        "LLVM_PROFILE_FILE=${profile_root}/glifistore_benchmark_process_metrics_tests/%p-%m.profraw")
    set_property(TEST assurance_parser assurance_metadata APPEND PROPERTY ENVIRONMENT
        "LLVM_PROFILE_FILE=${profile_root}/glifistore_assurance/%p-%m.profraw")
    set_property(TEST cpp23_policy_self_test cpp23_policy_repository APPEND PROPERTY ENVIRONMENT
        "LLVM_PROFILE_FILE=${profile_root}/glifistore_cpp23_policy/%p-%m.profraw")
    get_property(coverage_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    set(coverage_objects)
    foreach(target IN LISTS coverage_targets)
        get_target_property(kind ${target} TYPE)
        get_target_property(excluded ${target} EXCLUDE_FROM_ALL)
        if(kind STREQUAL "EXECUTABLE" AND NOT excluded)
            string(APPEND coverage_objects "$<TARGET_FILE:${target}>\n")
        endif()
    endforeach()
    file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/verification/coverage-objects.txt"
        CONTENT "${coverage_objects}")
endif()
