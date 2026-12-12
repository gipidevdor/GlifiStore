#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
d=$1
root=$2
mode=$3
export CLANG_FORMAT="$root/.tools/venv/bin/clang-format"
export GLIFISTORE_TEST_DIRECTORY="$d/test-$mode"
mkdir -p "$GLIFISTORE_TEST_DIRECTORY"
prefix=/opt/homebrew/opt/sqlite
run() {
  local name=$1
  shift
  "$@" > "$d/$mode-$name.log" 2>&1
}
build() {
  cmake -S "$d/candidate-source" -B "$d/$mode" -G Ninja "$@"
}
test_profile() {
  ctest --test-dir "$d/$mode" --output-on-failure --timeout 120 --no-tests=error "$@"
}
case "$mode" in
  release)
    run configure build -DCMAKE_BUILD_TYPE=Release -DGLIFISTORE_SQLITE_REFERENCE=ON -DGLIFISTORE_SQLITE_COMPARISON=ON "-DCMAKE_PREFIX_PATH=$prefix"
    run build cmake --build "$d/release" --parallel 4
    run tests test_profile --parallel 3
    run install cmake -DBUILD_DIR="$d/release" -P "$d/candidate-source/scripts/verify-install.cmake"
    ;;
  asan)
    run configure build -DCMAKE_BUILD_TYPE=Debug -DGLIFISTORE_SANITIZERS=ON -DGLIFISTORE_SQLITE_REFERENCE=ON -DGLIFISTORE_SQLITE_COMPARISON=ON "-DCMAKE_PREFIX_PATH=$prefix"
    run build cmake --build "$d/asan" --parallel 3
    export ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
    run tests test_profile --parallel 3
    ;;
  races)
    run configure build -DCMAKE_BUILD_TYPE=Debug -DGLIFISTORE_THREAD_SANITIZER=ON
    run build cmake --build "$d/races" --parallel 2 --target glifistore_race_checks glifistore_concurrent_writer_fault_tests
    export TSAN_OPTIONS=halt_on_error=1
    run tests test_profile --parallel 1 -L '^concurrency$'
    run writer test_profile --parallel 1 -R '^concurrent_writer_fault$'
    ;;
  analyze)
    cd "$d/candidate-source"
    export PATH="/opt/homebrew/opt/llvm/bin:$PATH"
    export CXX=/usr/bin/clang++
    run configure cmake --preset analyze -G Ninja
    run build cmake --build --preset analyze --parallel 3
    run profile scripts/dev.sh analyze
    ;;
esac
touch "$d/$mode.passed"
