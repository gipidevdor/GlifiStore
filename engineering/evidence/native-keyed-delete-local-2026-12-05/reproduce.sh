#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
[ "$#" -eq 4 ] || {
    printf '%s\n' 'usage: reproduce.sh BASELINE_TREE CANDIDATE_TREE REFERENCE_PREFIX NEW_RESULTS_DIRECTORY' >&2
    exit 2
}
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
evidence=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
before=$(CDPATH= cd -- "$1" && pwd)
after=$(CDPATH= cd -- "$2" && pwd)
reference=$(CDPATH= cd -- "$3" && pwd)
[ "$before" != "$after" ]
mkdir "$4"
output=$(CDPATH= cd -- "$4" && pwd)
mkdir "$output/data" "$output/accepted"
cp "$evidence/keyed-delete.cpp" "$output/"
adapter="$after/engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py"

build_probe() {
    tree=$1
    manifest=$2
    label=$3
    cd "$tree"
    shasum -c "$evidence/$manifest" --status
    cmake --preset release -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
        -DSQLite3_ROOT="$reference" -DGLIFISTORE_SQLITE_REFERENCE=ON -DGLIFISTORE_SQLITE_COMPARISON=ON >&2
    cmake --build --preset release --target glifistore_sqlite_comparison >&2
    python3 "$adapter" "$tree/build" "$output/keyed-delete.cpp" "$output/keyed-delete-$label"
    mv "$output/keyed-delete.build-argv.json" "$output/$label.build-argv.json"
    git -C "$tree" rev-parse HEAD 2>/dev/null || printf '%s\n' unknown
}

before_revision=$(build_probe "$before" BASE_SOURCE_SHA256SUMS before)
after_revision=$(build_probe "$after" SOURCE_SHA256SUMS after)
python3 "$evidence/run.py" "$output/keyed-delete-before" "$output/keyed-delete-after" \
    "$output/data" "$output/accepted" --pairs 9 --indirect --warm \
    --before-configure-revision "$before_revision" --after-configure-revision "$after_revision"
[ -z "$(ls -A "$output/data")" ]
