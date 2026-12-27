#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -eu
[ "$#" -eq 3 ] || { printf '%s\n' 'usage: build.sh WORKTREE REFERENCE_PREFIX OUTPUT' >&2; exit 1; }
checkout=$1
reference=$2
artifact=$3
source=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
/usr/bin/clang++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
    -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    -I "$checkout/include" -I "$reference/include" "$source/predicate-compare.cpp" \
    "$checkout/build/libglifistore_engine.a" "$checkout/build/libglifistore_storage.a" \
    "$checkout/build/libglifistore_grammar.a" "$checkout/build/libglifistore_foundation.a" \
    "$reference/lib/libsqlite3.dylib" -framework CoreFoundation -o "$artifact"
