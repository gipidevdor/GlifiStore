#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
[ "$#" -eq 6 ] || {
    printf '%s\n' 'usage: build-analytical-scale.sh SOURCE RELEASE_BUILD CPP COLUMNAR_C_SDK ROW_REFERENCE_PREFIX OUTPUT' >&2
    exit 2
}
source_dir=$1
build=$2
probe=$3
columnar_sdk=$4
row_reference=$5
output=$6
revision=$(git -C "$source_dir" rev-parse HEAD)
clang++ -std=c++23 -O3 -DNDEBUG -arch arm64 -Wall -Wextra -Wpedantic \
    -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    "-DGLIFISTORE_SQLCMP_REVISION=\"$revision\"" \
    -I"$source_dir/include" -I"$source_dir/src" -I"$source_dir/benchmarks" \
    -isystem "$row_reference/include" -isystem "$columnar_sdk" \
    "$probe" "$build/libglifistore_engine.a" "$build/libglifistore_storage.a" \
    "$build/libglifistore_grammar.a" "$build/libglifistore_foundation.a" "$row_reference/lib/libsqlite3.dylib" \
    "$columnar_sdk/libduckdb.dylib" "-Wl,-rpath,$columnar_sdk" -framework CoreFoundation -o "$output"
otool -L "$output"
