#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
probe_root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
source_tree=$1
release_archive_dir=$2
output_probe=$3
: "${REFERENCE_PREFIX:?Set REFERENCE_PREFIX to the native dependency prefix}"
/usr/bin/c++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
    -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    -I"$source_tree/include" -I"$source_tree/src" -I"$source_tree/benchmarks" \
    -isystem "$REFERENCE_PREFIX/include" "$probe_root/scale_probe.cpp" \
    "$release_archive_dir/libglifistore_engine.a" "$release_archive_dir/libglifistore_storage.a" \
    "$release_archive_dir/libglifistore_grammar.a" "$release_archive_dir/libglifistore_foundation.a" \
    -framework CoreFoundation -L"$REFERENCE_PREFIX/lib" -lsqlite3 -o "$output_probe"
