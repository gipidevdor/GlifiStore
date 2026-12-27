#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
root=$(git rev-parse --show-toplevel)
cd "$root"
iteration=${1:?native scratch directory}
profile=${2:?release, analyze, asan, tsan, coverage or fuzz}
export CLANG_FORMAT="$root/.tools/venv/bin/clang-format"
args=(-DGLIFISTORE_SQLITE_REFERENCE=ON -DSQLite3_INCLUDE_DIR=/opt/homebrew/opt/sqlite/include -DSQLite3_LIBRARY=/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib -DCMAKE_EXPORT_COMPILE_COMMANDS=ON)
case "$profile" in
  release)
    cmake --preset release -G Ninja -B "$iteration/candidate-build" "${args[@]}" -DGLIFISTORE_BENCHMARKS=ON -DGLIFISTORE_SQLITE_COMPARISON=ON
    cmake --build "$iteration/candidate-build" --parallel 3 --target all glifistore_reference_scale
    ctest --test-dir "$iteration/candidate-build" --output-on-failure --no-tests=error -j 2
    cmake -DBUILD_DIR="$iteration/candidate-build" -P scripts/verify-install.cmake
    ;;
  analyze)
    cmake --preset analyze -G Ninja -B "$iteration/analysis" "${args[@]}"
    cmake --build "$iteration/analysis" --parallel 4 --target glifistore_static_checks
    ;;
  asan)
    cmake --preset sanitizers -G Ninja -B "$iteration/verify-build" "${args[@]}" -DGLIFISTORE_BENCHMARKS=ON -DGLIFISTORE_SQLITE_COMPARISON=ON
    cmake --build "$iteration/verify-build" --parallel 4
    ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ctest --test-dir "$iteration/verify-build" --output-on-failure --no-tests=error -j 2
    ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 cmake -DBUILD_DIR="$iteration/verify-build" -P scripts/verify-install.cmake
    ;;
  tsan)
    cmake --preset tsan -B "$iteration/verify-build" "${args[@]}"
    cmake --build "$iteration/verify-build" --parallel 4 --target glifistore_race_checks
    ctest --test-dir "$iteration/verify-build" -N -L concurrency
    TSAN_OPTIONS=halt_on_error=1 ctest --test-dir "$iteration/verify-build" -L concurrency --output-on-failure --no-tests=error -j 1
    ;;
  coverage)
    cmake --preset coverage -B "$iteration/verify-build" "${args[@]}" -DGLIFISTORE_BENCHMARKS=ON -DGLIFISTORE_SQLITE_COMPARISON=ON
    cmake --build "$iteration/verify-build" --parallel 4
    cmake -DBUILD_DIR="$iteration/verify-build" -P scripts/coverage.cmake
    ;;
  fuzz)
    cmake --preset fuzz -G Ninja -B "$iteration/fuzz-build" "${args[@]}" -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++
    cmake --build "$iteration/fuzz-build" --parallel 4 --target glifistore_fuzz_checks
    ;;
  *) exit 2;;
esac
