#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -eu
iteration=$(cd "$1" && pwd -P)
export CLANG_FORMAT="$PWD/.tools/venv/bin/clang-format"
args=(-DGLIFISTORE_SQLITE_REFERENCE=ON -DSQLite3_INCLUDE_DIR=/opt/homebrew/opt/sqlite/include -DSQLite3_LIBRARY=/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib -DCMAKE_EXPORT_COMPILE_COMMANDS=ON)
for build in prior-build measured-build candidate-build; do
    if [[ "$build" == prior-build ]]; then
        cd "$iteration/prior"
    else
        cd "$iteration/candidate"
    fi
    cmake --preset release -G Ninja -B "$iteration/$build" -DCMAKE_CXX_COMPILER=/usr/bin/c++ "${args[@]}" -DGLIFISTORE_BENCHMARKS=ON -DGLIFISTORE_SQLITE_COMPARISON=ON
    cmake --build "$iteration/$build" --parallel 3 --target glifistore_reference_concurrency glifistore_engine
done
