#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu

source_root=$1
scratch=$2
mode=${3:-release}
probe_root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ "$mode" = portable ]; then
    set -- -U__ARM_FEATURE_CRC32 -DGLIFISTORE_ROOT_PROBE_REPETITIONS=1
else
    set --
fi
"${CXX:-/usr/bin/clang++}" -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic \
    -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    "$@" -I"$source_root/include" -I"$source_root/src" "$probe_root/root_checksum.cpp" \
    "$source_root/src/platform/snapshot_checksum.cpp" "$source_root/src/platform/crc32c_shift.cpp" \
    -o "$scratch/root-checksum"
"$scratch/root-checksum"
