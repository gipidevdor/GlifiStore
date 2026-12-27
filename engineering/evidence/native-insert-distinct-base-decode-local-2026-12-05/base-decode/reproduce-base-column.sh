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
for version in prior candidate; do
    project=$prior
    if [ "$version" = candidate ]; then
        project=$candidate
    fi
    # Hold the support translation units and headers at the prior source.
    /usr/bin/c++ "$@" -I "$prior/src" -I "$prior/include" "$probe/base-column-probe.cpp" \
        "$project/src/catalog/catalog_codec.cpp" "$prior/src/core/memory_primary_key.cpp" \
        "$prior/src/types/scalars.cpp" -o "$output/$version"
done
python3 "$probe/run-base-column.py" "$output"
