#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
build=$1
output=$2
repository=$3
probe=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
xcrun clang++ -std=c++23 -O3 -DNDEBUG -arch arm64 -Wall -Wextra -Wpedantic -Werror \
    -Wconversion -Wshadow -Wold-style-cast -Wimplicit-fallthrough -Werror=unused-result \
    -I"$repository/include" -I"$repository/src" "$probe/split-probe.cpp" \
    "$build/libglifistore_storage.a" "$build/libglifistore_foundation.a" -o "$output"
