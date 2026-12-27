#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu

prior_source=$1
candidate_root=$2
scratch=$3
mode=${4:-release}
probe_root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ "$mode" = sanitize ]; then
    set -- -O1 -g -fsanitize=address,undefined
else
    set -- -O3 -DNDEBUG
fi
compiler=${CXX:-/usr/bin/clang++}
flags='-std=c++23 -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result'
# Fixed flag words from this script and the selected local build mode.
# shellcheck disable=SC2086
"$compiler" $flags "$@" -I"$candidate_root/include" -I"$candidate_root/src" \
    -Ddecode_tagged_bigint_prefix=decode_prior -Dencode_tagged_bigints=encode_prior \
    -c "$prior_source" -o "$scratch/prior.o"
# shellcheck disable=SC2086
"$compiler" $flags "$@" -I"$candidate_root/include" -I"$candidate_root/src" \
    -c "$candidate_root/src/platform/native_bigint_block.cpp" -o "$scratch/candidate.o"
# shellcheck disable=SC2086
"$compiler" $flags "$@" -I"$candidate_root/include" -I"$candidate_root/src" \
    "$probe_root/verify.cpp" "$scratch/prior.o" "$scratch/candidate.o" -o "$scratch/verify"
"$scratch/verify"
