# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

if(BUILD_TESTING)
    add_test(NAME native_format COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${PROJECT_SOURCE_DIR}" -DMODE=check
        -P "${PROJECT_SOURCE_DIR}/scripts/format.cmake")
    set_tests_properties(native_format PROPERTIES
        LABELS "quick;tooling" TIMEOUT 120 FIXTURES_SETUP native_formatting)
    add_test(NAME native_format_gate COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DBINARY_DIR=${PROJECT_BINARY_DIR}/formatting-regression"
        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}" "-DGENERATOR=${CMAKE_GENERATOR}"
        "-DBUILD_CONFIG=$<CONFIG>" -P "${PROJECT_SOURCE_DIR}/cmake/CheckFormattingGate.cmake")
    set_tests_properties(native_format_gate PROPERTIES LABELS "quick;tooling" TIMEOUT 180)

    # Register last so even a filtered CTest request acquires the read-only check.
    get_property(format_gated_tests DIRECTORY PROPERTY TESTS)
    foreach(test IN LISTS format_gated_tests)
        if(NOT test STREQUAL "native_format")
            set_property(TEST ${test} APPEND PROPERTY FIXTURES_REQUIRED native_formatting)
        endif()
    endforeach()
endif()
