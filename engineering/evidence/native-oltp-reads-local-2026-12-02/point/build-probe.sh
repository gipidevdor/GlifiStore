#!/bin/sh
set -eu
work=$1
build=$2
probe=$3
target=$4
xcrun clang++ -std=c++23 -O3 -DNDEBUG -I"$work/include" \
    -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    "$probe" "$build/libglifistore_engine.a" "$build/libglifistore_grammar.a" \
    "$build/libglifistore_storage.a" "$build/libglifistore_foundation.a" -framework CoreFoundation -o "$target"
