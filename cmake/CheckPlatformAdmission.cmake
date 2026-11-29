cmake_minimum_required(VERSION 3.25)
if(NOT DEFINED ROOT OR NOT EXISTS "${ROOT}/cmake/Platform.cmake")
    message(FATAL_ERROR "ROOT must identify the GlifiStore source checkout")
endif()

# These rejected configurations stop before any compiler probe. Requiring the
# intended diagnostic prevents unrelated script/SDK failures from counting.
function(expect_platform_rejection name diagnostic)
    execute_process(COMMAND "${CMAKE_COMMAND}" ${ARGN} -P "${ROOT}/cmake/Platform.cmake"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 10)
    if(status STREQUAL "0" OR NOT "${output}${error}" MATCHES "${diagnostic}")
        message(FATAL_ERROR "${name} did not reject at its platform guard: ${status}\n${output}${error}")
    endif()
endfunction()

expect_platform_rejection(unsupported "No admitted GlifiStore native backend"
    -DCMAKE_CROSSCOMPILING=FALSE -DCMAKE_SYSTEM_NAME=Haiku)
expect_platform_rejection(cross_compilation "requires a native build"
    -DCMAKE_CROSSCOMPILING=TRUE -DCMAKE_SYSTEM_NAME=Darwin)
message(STATUS "Unsupported target and cross-build admission guards passed")
