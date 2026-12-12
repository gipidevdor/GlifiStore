#!/bin/zsh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
source_dir=$1
prior_archives=$2
candidate_archives=$3
probe_dir=${0:A:h}
flags=(-std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result)
/usr/bin/clang++ "${flags[@]}" -dynamiclib "$probe_dir/trace.cpp" \
    -install_name @rpath/libtrace.dylib -o "$probe_dir/libtrace.dylib"
for variant in baseline candidate; do
    archives=$prior_archives
    if [[ $variant == candidate ]]; then
        archives=$candidate_archives
    fi
    for mode in trace timing; do
        probe_flags=()
        if [[ $mode == trace ]]; then
            probe_flags=(-DGLIFISTORE_NATIVE_OPEN_TRACE -L"$probe_dir" -ltrace -Wl,-rpath,@loader_path)
        fi
        /usr/bin/clang++ "${flags[@]}" -I"$source_dir/include" "$probe_dir/probe.cpp" \
            "$archives"/libglifistore_{engine,storage,grammar,foundation}.a \
            "${probe_flags[@]}" -framework CoreFoundation -o "$probe_dir/$mode-$variant"
    done
done
