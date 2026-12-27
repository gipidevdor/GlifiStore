#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
iteration=${1:?scratch directory}
arm=${2:?prior or candidate}
source=${3:?absolute probe source}
case "$arm" in
 prior) tree="$iteration/prior" ;;
 candidate) tree=$(git rev-parse --show-toplevel) ;;
 *) exit 2 ;;
esac
set -x
/usr/bin/c++ -O3 -DNDEBUG -std=c++23 -arch arm64 -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Wimplicit-fallthrough -Werror=unused-result -I"$tree/include" -I"$tree/src" -I"$tree/benchmarks" -isystem /opt/homebrew/opt/sqlite/include "$source" "$iteration/$arm-build/libglifistore_engine.a" /opt/homebrew/opt/sqlite/lib/libsqlite3.dylib "$iteration/$arm-build/libglifistore_storage.a" "$iteration/$arm-build/libglifistore_grammar.a" "$iteration/$arm-build/libglifistore_foundation.a" -framework CoreFoundation -o "$iteration/$arm-predicate-probe"
