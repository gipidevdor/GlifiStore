#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
[ "$#" -eq 3 ] || {
    printf '%s\n' 'usage: reproduce.sh MATCHING_SOURCE_TREE REFERENCE_PREFIX NEW_RESULTS_DIRECTORY' >&2
    exit 2
}
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
record=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
project=$(CDPATH= cd -- "$1" && pwd)
reference=$(CDPATH= cd -- "$2" && pwd)
mkdir "$3"
output=$(CDPATH= cd -- "$3" && pwd)
mkdir "$output/data" "$output/tools" "$output/stock" "$output/stock/rss" "$output/reads" "$output/write-tools"

cd "$project"
shasum -c "$record/SOURCE_SHA256SUMS" --status
cmake --preset release -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DSQLite3_ROOT="$reference" -DGLIFISTORE_SQLITE_REFERENCE=ON -DGLIFISTORE_SQLITE_COMPARISON=ON
cmake --build --preset release --target glifistore_sqlite_comparison
build="$project/build"
binary="$build/glifistore_sqlite_comparison"
setup="$output/data"
adapter="$project/engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py"
prior=engineering/evidence/native-reference-comparison-local-2026-12-02
historical=beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4

cp "$record/lifecycle/lifecycle.cpp" "$record/reads/warm-reads.cpp" "$output/tools/"
for probe in single-backend paged-comparison; do
    git -C "$project" show "$historical:$prior/extended/$probe.cpp" > "$output/tools/$probe.cpp"
done
for probe in single-backend paged-comparison lifecycle warm-reads; do
    python3 "$adapter" "$build" "$output/tools/$probe.cpp" "$output/tools/$probe"
done
metadata=$(
    "$binary" --mode memory --rows 17 --samples 1 | python3 -c \
        'import json, sys; record = json.loads(sys.stdin.readline()); print(record["configure_revision"], record["configure_dirty_state"], record["sqlite_version"])'
)
IFS=' ' read -r revision dirty version <<EOF
$metadata
EOF
[ -n "$revision" ] && [ -n "$dirty" ] && [ -n "$version" ]

python3 "$record/stock/run-stock.py" "$binary" "$output/stock" "$setup" "$revision" --configure-dirty "$dirty"
python3 "$record/stock/run-paged.py" "$binary" "$output/tools/paged-comparison" "$setup" "$output/stock/paged"
python3 "$record/stock/run-rss.py" "$output/tools/single-backend" "$setup" "$output/stock/rss" \
    --revision "$revision" --version "$version"
python3 "$record/lifecycle/run-lifecycle.py" "$output/tools/lifecycle" "$setup" "$output/lifecycle"
python3 "$record/reads/run.py" "$output/tools/warm-reads" "$setup" "$output/reads" \
    --pairs 9 --auto --reference-version "$version"

cp "$record/writes/keyed-delete.cpp" "$record/writes/run-writes.py" \
    "$record/writes/SOURCE_SHA256SUMS" "$output/write-tools/"
cp "$adapter" "$output/write-tools/build-adapter.py"
prepared=engineering/evidence/native-reference-complete-local-2026-12-01/prepared
for file in prepared-insert.cpp summarize-insert.py; do
    git -C "$project" show "$historical:$prepared/$file" > "$output/write-tools/$file"
done
for file in extended.cpp variable-width.cpp; do
    git -C "$project" show "$historical:$prior/extended/$file" > "$output/write-tools/$file"
done
cd "$output/write-tools"
shasum -c SOURCE_SHA256SUMS --status
for probe in prepared-insert variable-width extended keyed-delete; do
    python3 build-adapter.py "$build" "$probe.cpp" "$probe"
done
python3 run-writes.py "$setup" "$output/writes" --configure-revision "$revision" --reference-version "$version"
[ -z "$(ls -A "$setup")" ]
python3 "$record/summarize.py" "$output"
