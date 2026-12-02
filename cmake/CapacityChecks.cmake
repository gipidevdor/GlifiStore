# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

if(BUILD_TESTING)
    add_executable(glifistore_capacity_tests tests/capacity_tests.cpp)
    target_link_libraries(glifistore_capacity_tests PRIVATE glifistore_engine)
    target_include_directories(glifistore_capacity_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
    glifistore_native(glifistore_capacity_tests)
    add_test(NAME capacity COMMAND glifistore_capacity_tests)
    set_tests_properties(capacity PROPERTIES LABELS "quick;capacity" TIMEOUT 120)
    if(GLIFISTORE_COVERAGE)
        set_property(TEST capacity APPEND PROPERTY ENVIRONMENT
            "LLVM_PROFILE_FILE=${PROJECT_BINARY_DIR}/verification/coverage/raw/glifistore_capacity_tests/%p-%m.profraw")
    endif()
    add_custom_target(glifistore_capacity_checks DEPENDS glifistore_capacity_tests)
endif()
