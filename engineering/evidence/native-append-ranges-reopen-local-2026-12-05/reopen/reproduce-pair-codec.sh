#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
prior=$(cd "$1" && pwd)
candidate=$(cd "$2" && pwd)
output=$(cd "$3" && pwd)
probe=$(cd "$(dirname "$0")" && pwd)
set -- -O3 -DNDEBUG -std=c++23 -arch arm64 -Wall -Wextra -Wpedantic -Werror \
    -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result
for version in before after; do
    project=$prior
    if [ "$version" = after ]; then
        project=$candidate
    fi
    # Match the source-specific flags used by the native Release CMake profile.
    /usr/bin/c++ "$@" -I "$project/src" -I "$project/include" \
        -c "$project/src/catalog/catalog_codec.cpp" -o "$output/$version.o"
    /usr/bin/c++ "$@" -I "$project/src" -I "$project/include" "$probe/codec-probe.cpp" \
        "$project/src/core/memory_primary_key.cpp" "$project/src/types/scalars.cpp" \
        "$output/$version.o" -o "$output/$version"
done
python3 "$probe/run-pair-codec.py" "$output"
