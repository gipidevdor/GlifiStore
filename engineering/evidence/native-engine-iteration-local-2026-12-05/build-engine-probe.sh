#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
source_tree=$1
release_archive_dir=$2
probe_source=$3
output_probe=$4
/usr/bin/c++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
    -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    -I"$source_tree/include" -I"$source_tree/src" "$probe_source" \
    "$release_archive_dir/libglifistore_engine.a" "$release_archive_dir/libglifistore_storage.a" \
    "$release_archive_dir/libglifistore_grammar.a" "$release_archive_dir/libglifistore_foundation.a" \
    -framework CoreFoundation -o "$output_probe"
