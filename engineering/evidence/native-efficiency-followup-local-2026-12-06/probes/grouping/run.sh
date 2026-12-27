#!/bin/zsh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
probe_dir=${0:A:h}
root_dir=${probe_dir:h}
source_dir=${1:-"$root_dir/source"}

/usr/bin/c++ -std=c++23 -O3 -DNDEBUG -I"$source_dir/include" -c "$probe_dir/probe.cpp" \
    -o "$probe_dir/probe.o"
/usr/bin/c++ "$probe_dir/probe.o" "$root_dir/baseline"/libglifistore_{engine,storage,grammar,foundation}.a \
    -framework CoreFoundation -o "$probe_dir/baseline"
/usr/bin/c++ "$probe_dir/probe.o" "$root_dir/release"/libglifistore_{engine,storage,grammar,foundation}.a \
    -framework CoreFoundation -o "$probe_dir/candidate"

benchmark_pair() {
    local first=$1 second=$2 observation
    shift 2
    observation=$("$probe_dir/$first" "$@")
    printf '%s,%s\n' "$first" "$observation"
    observation=$("$probe_dir/$second" "$@")
    printf '%s,%s\n' "$second" "$observation"
}

for repeat in 1 2 3 4; do
    if (( repeat % 2 == 1 )); then
        order=(baseline candidate)
    else
        order=(candidate baseline)
    fi
    benchmark_pair "${order[@]}" 128 complete consolidated 9
    benchmark_pair "${order[@]}" 100000 complete consolidated 9
    benchmark_pair "${order[@]}" 1000000 complete consolidated 9
    benchmark_pair "${order[@]}" 1000000 singleton consolidated 9
    benchmark_pair "${order[@]}" 1000000 gapped consolidated 9
    benchmark_pair "${order[@]}" 1000000 wide consolidated 9
    benchmark_pair "${order[@]}" 1000000 complete delta 9
done
benchmark_pair baseline candidate 1000000 budget-tail consolidated 9
benchmark_pair baseline candidate 1000000 budget-rejection consolidated 1
