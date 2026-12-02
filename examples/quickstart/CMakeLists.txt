# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.25)
project(GlifiStoreQuickstart LANGUAGES CXX)

find_package(GlifiStore CONFIG REQUIRED)

add_executable(glifistore_quickstart main.cpp)
target_link_libraries(glifistore_quickstart PRIVATE GlifiStore::Engine)
target_compile_features(glifistore_quickstart PRIVATE cxx_std_23)
set_target_properties(glifistore_quickstart PROPERTIES CXX_EXTENSIONS OFF)

enable_testing()
add_test(NAME quickstart COMMAND glifistore_quickstart)
set_tests_properties(quickstart PROPERTIES TIMEOUT 30)
