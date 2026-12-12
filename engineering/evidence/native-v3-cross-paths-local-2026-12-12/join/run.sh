#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
root=$1
prior=$2
baseline=$3
stage=$4
probe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
probe="$probe_dir/signed_join.cpp"
mkdir -p "$stage"
compile() {
    /usr/bin/c++ -I"$prior/src" -I"$prior/include" -O3 -DNDEBUG -std=c++23 -arch arm64 \
        -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Wimplicit-fallthrough \
        -Werror=unused-result "$@"
}
link() {
    compile "$@" "$baseline/libglifistore_engine.a" "$baseline/libglifistore_storage.a" \
        "$baseline/libglifistore_grammar.a" "$baseline/libglifistore_foundation.a" -framework CoreFoundation
}

compile -c "$root/src/execution/executor.cpp" -o "$stage/candidate-executor.o"
link "$probe" -o "$stage/prior-executable"
link "$probe" "$stage/candidate-executor.o" -o "$stage/revised-executable"
{
    printf '%s\n' 'arm,pair,operation,rows,first_ns,process_peak_rss_bytes,warm_1_ns,warm_2_ns,warm_3_ns,warm_4_ns,warm_5_ns,warm_6_ns,warm_7_ns'
    for pair in 1 2 3 4 5; do
        if test "$((pair % 2))" -eq 1; then
            arms='prior revised'
        else
            arms='revised prior'
        fi
        for rows in 32 64 65 10000 100000; do
            for arm in $arms; do
                "$stage/$arm-executable" "$rows" > "$stage/one.csv"
                sed "s/^/$arm,$pair,/" "$stage/one.csv"
            done
        done
    done
} > "$stage/signed-join.csv"
shasum -a 256 "$probe" "$root/src/execution/executor.cpp" "$stage/prior-executable" \
    "$stage/revised-executable" "$stage/signed-join.csv" > "$stage/run.sha256"
