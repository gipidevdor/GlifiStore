#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
oracle_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo=$(CDPATH= cd -- "${1:?supply the current source path}" && pwd)
prior=$(CDPATH= cd -- "${2:?supply the prior source path with its Release build}" && pwd)
candidate_archives=$(CDPATH= cd -- "${3:?supply the current Release build path}" && pwd)
scratch=$(mktemp -d "${TMPDIR:-/tmp}/glifistore-directory-oracle.XXXXXXXX")
trap 'rm -rf "$scratch"' EXIT

build_probe() {
    probe_source=$1
    probe_archives=$2
    probe_output=$3
    xcrun clang++ -std=c++23 -arch arm64 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
        -Wconversion -Wshadow -Wold-style-cast -Wimplicit-fallthrough -Werror=unused-result \
        -I "$probe_source/src" -I "$probe_source/include" "$oracle_dir/directory_oracle.cpp" \
        "$probe_archives/libglifistore_engine.a" "$probe_archives/libglifistore_storage.a" \
        "$probe_archives/libglifistore_grammar.a" "$probe_archives/libglifistore_foundation.a" \
        -framework CoreFoundation -o "$probe_output"
}

build_probe "$prior" "$prior/build" "$scratch/prior"
build_probe "$repo" "$candidate_archives" "$scratch/current"

cd "$scratch"
./prior prior.gsdb
./current current.gsdb
cmp prior.gsdb current.gsdb
cmp prior.gsdb.wal current.gsdb.wal
shasum -a 256 "$oracle_dir/directory_oracle.cpp" prior.gsdb current.gsdb prior.gsdb.wal current.gsdb.wal
