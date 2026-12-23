#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
cd /Users/gpicchiarelli/Documents/GlifiStore
iteration=/private/var/tmp/glifistore-next-arch.uDrzs7
export CLANG_FORMAT="$PWD/.tools/venv/bin/clang-format"
args=(-DGLIFISTORE_SQLITE_REFERENCE=ON -DGLIFISTORE_SQLITE_COMPARISON=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DSQLite3_INCLUDE_DIR:PATH=/opt/homebrew/opt/sqlite/include -DSQLite3_LIBRARY:FILEPATH=/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib)
case "$1" in
  analyze)
    /opt/homebrew/opt/llvm/bin/clang-tidy --version > "$iteration/analyze-tool-version.log"
    cmake --preset analyze -G Ninja -B "$iteration/analysis" "${args[@]}" > "$iteration/analyze-configure.log" 2>&1
    cmake --build "$iteration/analysis" --parallel 3 --target glifistore_static_checks > "$iteration/analyze-build.log" 2>&1
    ;;
  asan)
    cmake --preset sanitizers -B "$iteration/candidate-build" "${args[@]}" > "$iteration/asan-configure.log" 2>&1
    cmake --build "$iteration/candidate-build" --parallel 4 --target all glifistore_reference_scale > "$iteration/asan-build.log" 2>&1
    ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ctest --test-dir "$iteration/candidate-build" --output-on-failure --no-tests=error -j 2 > "$iteration/asan-tests.log" 2>&1
    ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 cmake -DBUILD_DIR="$iteration/candidate-build" -P scripts/verify-install.cmake > "$iteration/asan-install.log" 2>&1
    ;;
  tsan)
    cmake --preset tsan -B "$iteration/candidate-build" "${args[@]}" > "$iteration/tsan-configure.log" 2>&1
    cmake --build "$iteration/candidate-build" --parallel 4 --target glifistore_race_checks > "$iteration/tsan-build.log" 2>&1
    ctest --test-dir "$iteration/candidate-build" -N -L concurrency > "$iteration/tsan-inventory.log"
    TSAN_OPTIONS=halt_on_error=1 ctest --test-dir "$iteration/candidate-build" -L concurrency --output-on-failure --no-tests=error -j 1 > "$iteration/tsan-tests.log" 2>&1
    ;;
  *) exit 1;;
esac
