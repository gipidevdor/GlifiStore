cmake_minimum_required(VERSION 3.25)

# Verify an already-built tree without installing into the user's system prefix.
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(NOT DEFINED BUILD_DIR)
    set(BUILD_DIR "${ROOT}/build")
endif()
get_filename_component(BUILD_DIR "${BUILD_DIR}" ABSOLUTE BASE_DIR "${ROOT}")
if(NOT EXISTS "${BUILD_DIR}/CMakeCache.txt")
    message(FATAL_ERROR "Configure and build GlifiStore first: ${BUILD_DIR}")
endif()
load_cache("${BUILD_DIR}" READ_WITH_PREFIX SOURCE_
    CMAKE_HOME_DIRECTORY CMAKE_CXX_COMPILER CMAKE_BUILD_TYPE CMAKE_GENERATOR
    CMAKE_GENERATOR_PLATFORM CMAKE_GENERATOR_TOOLSET CMAKE_MAKE_PROGRAM
    CMAKE_OSX_ARCHITECTURES CMAKE_OSX_DEPLOYMENT_TARGET CMAKE_OSX_SYSROOT
    CMAKE_TOOLCHAIN_FILE)
file(REAL_PATH "${ROOT}" ROOT_REAL)
file(REAL_PATH "${SOURCE_CMAKE_HOME_DIRECTORY}" SOURCE_REAL)
if(NOT ROOT_REAL STREQUAL SOURCE_REAL)
    message(FATAL_ERROR "BUILD_DIR must belong to this GlifiStore checkout")
endif()
if(NOT DEFINED CONFIG OR CONFIG STREQUAL "")
    if(SOURCE_CMAKE_BUILD_TYPE)
        set(CONFIG "${SOURCE_CMAKE_BUILD_TYPE}")
    else()
        set(CONFIG Debug)
    endif()
endif()

# Each invocation owns a new subtree. Failed outputs remain available for diagnosis.
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef RUN_ID)
set(WORK_DIR "${BUILD_DIR}/install-smoke-${RUN_ID}")
if(EXISTS "${WORK_DIR}")
    message(FATAL_ERROR "Smoke workspace already exists; run again: ${WORK_DIR}")
endif()
file(MAKE_DIRECTORY "${WORK_DIR}")

function(run_step NAME)
    message(STATUS "${NAME}")
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE STATUS)
    if(NOT STATUS STREQUAL "0")
        message(FATAL_ERROR "${NAME} failed (${STATUS}). Retained workspace: ${WORK_DIR}")
    endif()
endfunction()

run_step("Install into smoke workspace" "${CMAKE_COMMAND}" --install "${BUILD_DIR}"
    --config "${CONFIG}" --prefix "${WORK_DIR}/prefix")

file(GLOB_RECURSE INSTALLED_CONFIGS LIST_DIRECTORIES false
    "${WORK_DIR}/prefix/*GlifiStoreConfig.cmake")
list(LENGTH INSTALLED_CONFIGS CONFIG_COUNT)
if(NOT CONFIG_COUNT EQUAL 1)
    message(FATAL_ERROR "Expected one installed GlifiStoreConfig.cmake; retained workspace: ${WORK_DIR}")
endif()
list(GET INSTALLED_CONFIGS 0 INSTALLED_CONFIG)
get_filename_component(INSTALLED_PACKAGE_DIR "${INSTALLED_CONFIG}" DIRECTORY)

set(CONSUMER_OPTIONS
    -G "${SOURCE_CMAKE_GENERATOR}"
    "-DCMAKE_CXX_COMPILER=${SOURCE_CMAKE_CXX_COMPILER}"
    "-DCMAKE_BUILD_TYPE=${CONFIG}"
    "-DCMAKE_PREFIX_PATH=${WORK_DIR}/prefix"
    "-DGlifiStore_DIR=${INSTALLED_PACKAGE_DIR}"
    -DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF
    -DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF)
foreach(VARIABLE IN ITEMS CMAKE_MAKE_PROGRAM CMAKE_OSX_ARCHITECTURES
        CMAKE_OSX_DEPLOYMENT_TARGET CMAKE_OSX_SYSROOT CMAKE_TOOLCHAIN_FILE)
    if(SOURCE_${VARIABLE})
        list(APPEND CONSUMER_OPTIONS "-D${VARIABLE}=${SOURCE_${VARIABLE}}")
    endif()
endforeach()
if(SOURCE_CMAKE_GENERATOR_PLATFORM)
    list(APPEND CONSUMER_OPTIONS -A "${SOURCE_CMAKE_GENERATOR_PLATFORM}")
endif()
if(SOURCE_CMAKE_GENERATOR_TOOLSET)
    list(APPEND CONSUMER_OPTIONS -T "${SOURCE_CMAKE_GENERATOR_TOOLSET}")
endif()
run_step("Configure standalone installed-package consumer" "${CMAKE_COMMAND}"
    -S "${ROOT}/examples/quickstart" -B "${WORK_DIR}/consumer" ${CONSUMER_OPTIONS})
run_step("Build standalone consumer" "${CMAKE_COMMAND}" --build "${WORK_DIR}/consumer"
    --config "${CONFIG}" --parallel 3)
run_step("Run standalone consumer" "${CMAKE_CTEST_COMMAND}" --test-dir "${WORK_DIR}/consumer"
    -C "${CONFIG}" --output-on-failure --no-tests=error --timeout 30)

file(REMOVE_RECURSE "${WORK_DIR}")
message(STATUS "Installed-package smoke test passed; temporary workspace removed")
