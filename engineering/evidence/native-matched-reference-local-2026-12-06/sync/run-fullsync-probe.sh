#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
[ "$#" -eq 3 ] || {
    printf '%s\n' 'usage: run-fullsync-probe.sh SOURCE RELEASE_BUILD EMPTY_SCRATCH' >&2
    exit 2
}
source_root=$(CDPATH= cd -- "$1" && pwd)
release_root=$(CDPATH= cd -- "$2" && pwd)
scratch_root=$(CDPATH= cd -- "$3" && pwd)
probe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
[ -z "$(ls -A "$scratch_root")" ]
run=$(mktemp -d "$scratch_root/fullsync.XXXXXXXX")
trap 'rm -rf -- "$run"' 0
trap 'exit 1' 1 2 3 15
mkdir "$run/data"
clang++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
    -I"$source_root/include" "$probe_dir/fullsync_probe.cpp" \
    "$release_root/libglifistore_engine.a" "$release_root/libglifistore_storage.a" \
    "$release_root/libglifistore_grammar.a" "$release_root/libglifistore_foundation.a" \
    -framework CoreFoundation -o "$run/fullsync-probe"
"$run/fullsync-probe" "$run/data"
