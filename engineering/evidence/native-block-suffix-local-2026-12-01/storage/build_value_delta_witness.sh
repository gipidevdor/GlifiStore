#!/bin/sh
set -eu
scratch=$1
variant=$2
if [ "$variant" = baseline ]; then
    set -- "-I$scratch/control/src"
    codec="$scratch/control/src/catalog/catalog_codec.cpp"
else
    set --
    codec=src/catalog/catalog_codec.cpp
fi
xcrun clang++ -std=c++23 -O0 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
    "$@" -Iinclude -Isrc -Wl,-dead_strip "$scratch/evidence/value_delta_witness.cpp" \
    "$codec" src/core/memory_primary_key.cpp src/catalog/paged_catalog.cpp \
    src/storage/record/row_record_page.cpp src/storage/index/leaf_page.cpp \
    src/platform/snapshot_checksum.cpp src/platform/crc32c_shift.cpp src/types/scalars.cpp \
    -o "$scratch/$variant-witness"
