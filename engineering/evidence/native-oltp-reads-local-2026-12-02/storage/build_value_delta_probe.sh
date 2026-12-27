#!/bin/sh
set -eu
scratch=$1
variant=$2
case "$variant" in
    baseline) codec="$scratch/control/src/catalog/catalog_codec.cpp" ;;
    candidate) codec=src/catalog/catalog_codec.cpp ;;
    *) exit 2 ;;
esac
xcrun clang++ -std=c++23 -O3 -DNDEBUG -I"$scratch/control/include" -I"$scratch/control/src" -Wl,-dead_strip \
    "$scratch/evidence/value_delta_probe.cpp" "$codec" "$scratch/control/src/core/memory_primary_key.cpp" \
    "$scratch/control/src/catalog/paged_catalog.cpp" "$scratch/control/src/storage/record/row_record_page.cpp" \
    "$scratch/control/src/storage/index/leaf_page.cpp" "$scratch/control/src/platform/snapshot_checksum.cpp" \
    "$scratch/control/src/platform/crc32c_shift.cpp" "$scratch/control/src/types/scalars.cpp" -o "$scratch/$variant"
