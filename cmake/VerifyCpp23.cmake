# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

include(CheckCXXSourceCompiles)

# Compile-only probes avoid executable/linker availability masking API diagnostics.
# Reuses a passing result only when the compiler, public headers and probes match.
function(glifistore_verify_cpp23)
    file(GLOB_RECURSE api_headers CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/include/*.hpp"
        "${PROJECT_SOURCE_DIR}/include/*.h" "${PROJECT_SOURCE_DIR}/include/*.hxx")
    set(contract "${CMAKE_CXX_COMPILER};${CMAKE_CXX_COMPILER_ID};${CMAKE_CXX_COMPILER_VERSION};${CMAKE_CXX_STANDARD};${CMAKE_CXX_FLAGS};${CMAKE_CXX_FLAGS_DEBUG};${CMAKE_CXX_FLAGS_RELEASE};${CMAKE_OSX_SYSROOT};${CMAKE_OSX_ARCHITECTURES};${CMAKE_OSX_DEPLOYMENT_TARGET}")
    execute_process(COMMAND "${CMAKE_CXX_COMPILER}" --version OUTPUT_VARIABLE compiler_version
        ERROR_VARIABLE compiler_diagnostic RESULT_VARIABLE compiler_status TIMEOUT 5)
    if(NOT compiler_status STREQUAL "0")
        message(FATAL_ERROR "Cannot identify compiler for API probes: ${compiler_diagnostic}")
    endif()
    string(APPEND contract "${compiler_version}")
    foreach(header IN LISTS api_headers)
        file(SHA256 "${header}" header_hash)
        string(APPEND contract "${header};${header_hash};")
    endforeach()
    file(SHA256 "${CMAKE_CURRENT_FUNCTION_LIST_FILE}" probe_hash)
    string(SHA256 contract_hash "${contract};${probe_hash}")
    if("${GLIFISTORE_CPP23_CONTRACT_FINGERPRINT}" STREQUAL "${contract_hash}")
        return()
    endif()
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    set(CMAKE_REQUIRED_INCLUDES "${PROJECT_SOURCE_DIR}/include")
    set(CMAKE_REQUIRED_FLAGS "-Werror=unused-result")
    unset(GLIFISTORE_CPP23_CONTRACT_COMPILES CACHE)
    check_cxx_source_compiles([=[
#include <glifistore/database.hpp>
#include <atomic>
#include <thread>
#include <version>
#if !defined(__cpp_lib_expected) || __cpp_lib_expected < 202202L
#error C++23 expected is required
#endif
#if !defined(__cpp_lib_jthread) || __cpp_lib_jthread < 201911L
#error jthread is required
#endif
#if !defined(__cpp_lib_atomic_wait) || __cpp_lib_atomic_wait < 201907L
#error atomic wait is required
#endif
static_assert(std::same_as<glifistore::Result<int>, std::expected<int, glifistore::Error>>);
void consume() {
    auto result = glifistore::Database::open(":memory:");
    static_cast<void>(result.has_value());
}
]=] GLIFISTORE_CPP23_CONTRACT_COMPILES)
    if(NOT GLIFISTORE_CPP23_CONTRACT_COMPILES)
        message(FATAL_ERROR "Compiler/library must satisfy the GlifiStore C++23 API contract")
    endif()
    unset(GLIFISTORE_IGNORED_RESULT_COMPILES CACHE)
    check_cxx_source_compiles([=[
#include <glifistore/database.hpp>
void ignore_error() { glifistore::Database::open(":memory:"); }
]=] GLIFISTORE_IGNORED_RESULT_COMPILES)
    if(GLIFISTORE_IGNORED_RESULT_COMPILES)
        message(FATAL_ERROR "Compiler must reject an unchecked nodiscard database result")
    endif()
    set(GLIFISTORE_CPP23_CONTRACT_FINGERPRINT "${contract_hash}" CACHE INTERNAL
        "Compiler and public-header inputs of the last successful API checks" FORCE)
endfunction()

glifistore_verify_cpp23()
