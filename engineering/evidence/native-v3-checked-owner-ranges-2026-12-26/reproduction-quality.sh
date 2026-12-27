#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
root=$(git rev-parse --show-toplevel)
iteration=$(cd "${1:?scratch containing the exact detached candidate source}" && pwd -P)
profile=${2:?release, analyze, asan, tsan, coverage or fuzz}
export CLANG_FORMAT="$root/.tools/venv/bin/clang-format"
source_dir="$iteration/candidate"
# Apply candidate-source.patch.gz to the exact preceding native inventory before verification.
cd "$source_dir"
args=(-DGLIFISTORE_SQLITE_REFERENCE=ON -DSQLite3_INCLUDE_DIR=/opt/homebrew/opt/sqlite/include -DSQLite3_LIBRARY=/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib -DCMAKE_EXPORT_COMPILE_COMMANDS=ON)
case "$profile" in
  release)
    cmake --preset release -G Ninja -B "$iteration/candidate-build" -DCMAKE_CXX_COMPILER=/usr/bin/c++ "${args[@]}" -DGLIFISTORE_BENCHMARKS=ON -DGLIFISTORE_SQLITE_COMPARISON=ON
    cmake --build "$iteration/candidate-build" --parallel 5 --target all glifistore_reference_scale
    ctest --test-dir "$iteration/candidate-build" --output-on-failure --no-tests=error -j 1
    cmake -DBUILD_DIR="$iteration/candidate-build" -P scripts/verify-install.cmake
    ;;
  analyze)
    cmake --preset analyze -G Ninja -B "$iteration/analysis" "${args[@]}"
    cmake --build "$iteration/analysis" --parallel 2 --target glifistore_static_checks
    ;;
  asan)
    cmake --preset sanitizers -G Ninja -B "$iteration/verify-build" -DCMAKE_CXX_COMPILER=/usr/bin/c++ "${args[@]}" -DGLIFISTORE_BENCHMARKS=ON -DGLIFISTORE_SQLITE_COMPARISON=ON
    cmake --build "$iteration/verify-build" --parallel 2 --target all glifistore_reference_scale
    ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ctest --test-dir "$iteration/verify-build" --output-on-failure --no-tests=error -j 3
    ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 cmake -DBUILD_DIR="$iteration/verify-build" -P scripts/verify-install.cmake
    ;;
  tsan)
    cmake --preset tsan -G Ninja -B "$iteration/race-build" -DCMAKE_CXX_COMPILER=/usr/bin/c++ "${args[@]}" -DGLIFISTORE_SQLITE_COMPARISON=ON
    cmake --build "$iteration/race-build" --parallel 2 --target glifistore_race_checks
    ctest --test-dir "$iteration/race-build" -N -L concurrency
    TSAN_OPTIONS=halt_on_error=1 ctest --test-dir "$iteration/race-build" -L concurrency --output-on-failure --no-tests=error -j 1
    ;;
  coverage)
    cmake --preset coverage -G Ninja -B "$iteration/coverage-build" "${args[@]}" -DGLIFISTORE_BENCHMARKS=ON -DGLIFISTORE_SQLITE_COMPARISON=ON
    cmake --build "$iteration/coverage-build" --parallel 2 --target all glifistore_reference_scale
    cmake -DBUILD_DIR="$iteration/coverage-build" -P scripts/coverage.cmake
    ;;
  fuzz)
    cmake --preset fuzz -G Ninja -B "$iteration/fuzz-build" "${args[@]}" -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++
    cmake --build "$iteration/fuzz-build" --parallel 2 --target glifistore_fuzz_checks
    seed_dir="$source_dir/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-fuzz-seed"
    mkdir -p "$iteration/pair-fuzz-seeds"
    for seed in deferred-first deferred-second installed-index-degree installed-index-tag installed-index-version installed-pair-reseal; do
      cp "$seed_dir/$seed" "$iteration/pair-fuzz-seeds/$seed"
    done
    python3 -B "$root/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/run-checked-fuzz.py" "$iteration"
    ;;
  *) exit 2;;
esac
