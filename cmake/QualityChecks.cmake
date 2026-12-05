# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

# Public headers must compile without relying on an earlier include's declarations.
file(GLOB_RECURSE public_headers CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_SOURCE_DIR}/include/*.hpp" "${PROJECT_SOURCE_DIR}/include/*.h" "${PROJECT_SOURCE_DIR}/include/*.hxx")
set(header_units)
foreach(header IN LISTS public_headers)
    string(SHA256 identifier "${header}")
    set(unit "${PROJECT_BINARY_DIR}/header-checks/${identifier}.cpp")
    file(GENERATE OUTPUT "${unit}" CONTENT "#include <${header}>\n")
    list(APPEND header_units "${unit}")
endforeach()
add_library(glifistore_header_checks OBJECT EXCLUDE_FROM_ALL ${header_units})
target_include_directories(glifistore_header_checks PRIVATE "${PROJECT_SOURCE_DIR}/include")
glifistore_native(glifistore_header_checks)

# Keep the source check mandatory while avoiding repeated scans of unchanged inputs.
# The generated inventory also invalidates the stamp when a source is removed/renamed.
set(policy_patterns)
foreach(directory IN ITEMS include src tools cli examples benchmarks)
    foreach(extension IN ITEMS h hpp hxx cpp cc cxx mm)
        list(APPEND policy_patterns "${PROJECT_SOURCE_DIR}/${directory}/*.${extension}")
    endforeach()
endforeach()
file(GLOB_RECURSE policy_inputs CONFIGURE_DEPENDS ${policy_patterns})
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
add_custom_target(glifistore_static_checks
    DEPENDS glifistore glifistore_cpp23_policy_check)
if(TARGET glifistore_fault_engine)
    add_dependencies(glifistore_static_checks glifistore_fault_engine)
endif()

if(BUILD_TESTING)
    set_tests_properties(foundation scalar sql column_block PROPERTIES LABELS "quick;unit")
    set_tests_properties(catalog PROPERTIES LABELS "quick;unit;concurrency")
    set_tests_properties(storage page buffer_index index_branch index_insert row_record vfs PROPERTIES LABELS "quick;storage")
    if(TEST macos_sync)
        set_tests_properties(macos_sync PROPERTIES LABELS "quick;storage")
    endif()
    set_tests_properties(engine concurrency publication parallel PROPERTIES LABELS "quick;concurrency")
    set_tests_properties(relational_integration PROPERTIES LABELS "quick;concurrency;integration")
    set_tests_properties(property PROPERTIES LABELS "property")
    set_tests_properties(grammar_analysis grammar_check grammar_generation_reproducibility
        iso_grammar_auditor iso_grammar_provenance iso_grammar_reproducibility
        assurance_parser assurance_metadata cpp23_policy_self_test cpp23_policy_repository platform_configuration
        PROPERTIES LABELS "quick;tooling")
    get_property(native_tests DIRECTORY PROPERTY TESTS)
    set_tests_properties(${native_tests} PROPERTIES TIMEOUT 60)
    if(TEST fault)
        set_tests_properties(fault ${fault_campaign_tests} PROPERTIES TIMEOUT 180)
    endif()
    add_custom_target(glifistore_quick_checks DEPENDS glifistore_darwin_scheduling_benchmark glifistore_quality_checks
        glifistore_sql_standard_baseline glifistore_assurance)
    foreach(suite IN ITEMS foundation scalar sql storage page buffer_index index_branch index_insert row_record column_block engine relational_integration catalog concurrency publication parallel vfs)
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
        glifistore_paged_epoch_tests glifistore_cpp23_policy_check)
    if(TEST parallel_snapshot_pages)
        add_dependencies(glifistore_race_checks glifistore_fault_tests)
    endif()
    if(TEST paged_storage)
        add_dependencies(glifistore_race_checks glifistore_paged_storage_tests)
    endif()
    if(TEST consolidation_interleaving)
        add_dependencies(glifistore_race_checks glifistore_concurrent_writer_fault_tests)
    endif()
endif()

if(GLIFISTORE_FUZZING)
    add_custom_target(glifistore_fuzz_checks)
    foreach(harness IN ITEMS sql_frontend catalog_decoder snapshot_file)
        add_executable(glifistore_fuzz_${harness} "fuzzing/${harness}.cpp")
        if(harness STREQUAL "snapshot_file")
            target_link_libraries(glifistore_fuzz_${harness} PRIVATE glifistore_fault_engine)
            target_compile_definitions(glifistore_fuzz_${harness} PRIVATE GLIFISTORE_VFS_FAULT_TESTING=1)
        else()
            target_link_libraries(glifistore_fuzz_${harness} PRIVATE glifistore_engine)
        endif()
        target_include_directories(glifistore_fuzz_${harness} PRIVATE "${PROJECT_SOURCE_DIR}/src")
        glifistore_native(glifistore_fuzz_${harness})
        target_compile_options(glifistore_fuzz_${harness} PRIVATE -fsanitize=fuzzer)
        target_link_options(glifistore_fuzz_${harness} PRIVATE -fsanitize=fuzzer)
        file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/verification/fuzz-${harness}.txt"
            CONTENT "$<TARGET_FILE:glifistore_fuzz_${harness}>\n")
        add_dependencies(glifistore_fuzz_checks glifistore_fuzz_${harness})
    endforeach()
endif()

if(GLIFISTORE_COVERAGE)
    set(profile_root "${PROJECT_BINARY_DIR}/verification/coverage/raw")
    foreach(suite IN ITEMS foundation scalar sql storage page buffer_index index_branch index_insert row_record column_block engine relational_integration catalog concurrency publication parallel property vfs)
        set_property(TEST ${suite} APPEND PROPERTY ENVIRONMENT
            "LLVM_PROFILE_FILE=${profile_root}/glifistore_${suite}_tests/%p-%m.profraw")
    endforeach()
    set_property(TEST concurrent_writer APPEND PROPERTY ENVIRONMENT
        "LLVM_PROFILE_FILE=${profile_root}/glifistore_concurrent_writer_tests/%p-%m.profraw")
    if(TEST concurrent_writer_fault)
        set_property(TEST concurrent_writer_fault consolidation_interleaving APPEND PROPERTY ENVIRONMENT
            "LLVM_PROFILE_FILE=${profile_root}/glifistore_concurrent_writer_fault_tests/%p-%m.profraw")
    endif()
    get_property(sql_logic_coverage_tests DIRECTORY PROPERTY TESTS)
    foreach(test IN LISTS sql_logic_coverage_tests)
        if(test MATCHES "^sql_logic_" AND NOT test STREQUAL "sql_logic_provenance")
            set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT
                "LLVM_PROFILE_FILE=${profile_root}/glifistore_sqllogictest/%p-%m.profraw")
        endif()
    endforeach()
    if(TEST fault)
        set_property(TEST fault ${fault_campaign_tests} parallel_snapshot_pages APPEND PROPERTY ENVIRONMENT
            "LLVM_PROFILE_FILE=${profile_root}/glifistore_fault_tests/%p-%m.profraw")
    endif()
    foreach(suite IN ITEMS ${paged_test_suites} ${paged_catalog_test_suites} paged_fault offline_import)
        if(TEST ${suite})
            set_property(TEST ${suite} APPEND PROPERTY ENVIRONMENT
                "LLVM_PROFILE_FILE=${profile_root}/glifistore_${suite}_tests/%p-%m.profraw")
        endif()
    endforeach()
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
