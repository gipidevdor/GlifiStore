#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo=${1:?candidate source directory}
prior_source=${2:?prior source directory}
prior_build=${3:?prior Release build directory}
candidate_build=${4:?candidate Release build directory}
scratch_parent=${5:?scratch parent directory}
work=$(mktemp -d "$scratch_parent/writer-equivalence.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
cd "$work"

read_settings() {
    awk '/^(CMAKE_CXX_COMPILER:FILEPATH|CMAKE_CXX_FLAGS_RELEASE:STRING|CMAKE_OSX_ARCHITECTURES:STRING|CMAKE_OSX_DEPLOYMENT_TARGET:STRING|CMAKE_OSX_SYSROOT:STRING|CMAKE_BUILD_TYPE:STRING)=/ { print }'         "$1/CMakeCache.txt" | sort
}

settings=$(read_settings "$prior_build")
test "$settings" = "$(read_settings "$candidate_build")"
printf '%s\n' "$settings"
test "$(printf '%s\n' "$settings" | awk -F= '/^CMAKE_BUILD_TYPE/ { print $2 }')" = Release
test "$(printf '%s\n' "$settings" | awk -F= '/^CMAKE_CXX_FLAGS_RELEASE/ { print $2 }')" = "-O3 -DNDEBUG"
compiler=$(printf '%s\n' "$settings" | awk -F= '/^CMAKE_CXX_COMPILER/ { print $2 }')
test -x "$compiler"
"$compiler" --version

compile() (
    source=$1
    build=$2
    fixture=$3
    target=$4
    "$compiler" -std=c++23 -arch arm64 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
        -Wconversion -Wshadow -Wold-style-cast -Wimplicit-fallthrough -Werror=unused-result \
        -I "$source/src" -I "$source/include" "$fixture" "$build/libglifistore_engine.a" \
        "$build/libglifistore_storage.a" "$build/libglifistore_grammar.a" \
        "$build/libglifistore_foundation.a" -framework CoreFoundation -o "$target"
)

index_fixture="$repo/engineering/evidence/native-v3-algorithm-review-local-2026-12-12/index-oracle/primary_index_oracle.cpp"
shasum -a 256 "$index_fixture" "$here/mixed_record_oracle.cpp"
for lib in engine storage grammar foundation; do
    shasum -a 256 "$prior_build/libglifistore_${lib}.a" "$candidate_build/libglifistore_${lib}.a"
done
for fixture in index mixed; do
    source="$index_fixture"
    if test "$fixture" = mixed; then
        source="$here/mixed_record_oracle.cpp"
    fi
    compile "$prior_source" "$prior_build" "$source" "$fixture-prior"
    compile "$repo" "$candidate_build" "$source" "$fixture-candidate"
    "./$fixture-prior" "$fixture-prior.gsdb" > "$fixture-prior.txt"
    "./$fixture-candidate" "$fixture-candidate.gsdb" > "$fixture-candidate.txt"
    cmp "$fixture-prior.txt" "$fixture-candidate.txt"
    cmp "$fixture-prior.gsdb" "$fixture-candidate.gsdb"
    cmp "$fixture-prior.gsdb.wal" "$fixture-candidate.gsdb.wal"
    test ! -s "$fixture-prior.gsdb.wal"
    cat "$fixture-prior.txt"
    shasum -a 256 "$fixture-prior.gsdb" "$fixture-candidate.gsdb" \
        "$fixture-prior.gsdb.wal" "$fixture-candidate.gsdb.wal"
done
