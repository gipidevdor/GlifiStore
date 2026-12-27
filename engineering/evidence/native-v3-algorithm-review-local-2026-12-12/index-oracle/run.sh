#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
oracle_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
prior_source=${1:?supply the path to the exact prior source}
prior_build=${2:?supply the path to the exact prior Release build}
cd "$oracle_dir"

compile() {
    xcrun clang++ -std=c++23 -arch arm64 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
        -Wconversion -Wshadow -Wold-style-cast -Wimplicit-fallthrough -Werror=unused-result \
        -I "$prior_source/src" -I "$prior_source/include" -I "$prior_source/tests" "$@"
}
link() {
    compile "$@" "$prior_build/libglifistore_engine.a" "$prior_build/libglifistore_storage.a" \
        "$prior_build/libglifistore_grammar.a" "$prior_build/libglifistore_foundation.a" -framework CoreFoundation
}

cp "$prior_source/src/catalog/paged_catalog_writer.cpp" candidate_writer.cpp
cp "$prior_source/tests/paged_catalog_writer_tests.cpp" paged_catalog_writer_tests.cpp
patch -s candidate_writer.cpp <candidate_writer.patch
patch -s paged_catalog_writer_tests.cpp <writer_tests.patch
compile -c candidate_writer.cpp -o candidate_writer.o
link primary_index_oracle.cpp -o prior
link primary_index_oracle.cpp candidate_writer.o -o candidate
link paged_catalog_writer_tests.cpp candidate_writer.o -o checks
./prior prior.gsdb
./candidate candidate.gsdb
cmp prior.gsdb candidate.gsdb
cmp prior.gsdb.wal candidate.gsdb.wal
shasum -a 256 primary_index_oracle.cpp candidate_writer.cpp paged_catalog_writer_tests.cpp \
    prior.gsdb candidate.gsdb prior.gsdb.wal candidate.gsdb.wal
./checks
