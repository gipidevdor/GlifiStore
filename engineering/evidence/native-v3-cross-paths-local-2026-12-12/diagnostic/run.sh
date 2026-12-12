#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
prior=$1
baseline=$2
executor=$3
stage=$4
probe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
probe="$probe_dir/filtered_sum.cpp"
mkdir -p "$stage"
link() {
    /usr/bin/c++ -I"$prior/src" -I"$prior/include" -O3 -DNDEBUG -std=c++23 -arch arm64 \
        -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Wimplicit-fallthrough \
        -Werror=unused-result "$@" "$baseline/libglifistore_engine.a" "$baseline/libglifistore_storage.a" \
        "$baseline/libglifistore_grammar.a" "$baseline/libglifistore_foundation.a" -framework CoreFoundation
}
link "$probe" -o "$stage/prior-executable"
link "$probe" "$executor" -o "$stage/revised-executable"
{
    printf '%s' 'arm,pair,layout,rows,worker_limit,first_ns,process_peak_rss_bytes'
    i=1
    while test "$i" -le 40; do
        printf ',warm_%s_ns' "$i"
        i=$((i + 1))
    done
    printf '\n'
    for pair in 1 2 3; do
        if test "$((pair % 2))" -eq 1; then
            arms='prior revised'
        else
            arms='revised prior'
        fi
        for plan in '100000 0' '1000000 0' '1000000 1'; do
            for arm in $arms; do
                "$stage/$arm-executable" $plan > "$stage/one.csv"
                sed "s/^/$arm,$pair,/" "$stage/one.csv"
            done
        done
    done
} > "$stage/filtered-sum.csv"
shasum -a 256 "$probe" "$executor" "$stage/prior-executable" \
    "$stage/revised-executable" "$stage/filtered-sum.csv" > "$stage/run.sha256"
