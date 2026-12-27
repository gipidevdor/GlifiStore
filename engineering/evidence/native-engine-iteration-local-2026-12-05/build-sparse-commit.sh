#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
probe_root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
source_tree=$1
release_archive_dir=$2
output_probe=$3
/usr/bin/c++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
    -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    -I"$source_tree/include" "$probe_root/sparse_commit.cpp" \
    "$release_archive_dir/libglifistore_storage.a" "$release_archive_dir/libglifistore_foundation.a" \
    -framework CoreFoundation -o "$output_probe"
