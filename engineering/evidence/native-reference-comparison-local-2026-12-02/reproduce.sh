#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -eu
[ "$#" -eq 3 ] || {
    printf '%s\n' 'usage: reproduce.sh MEASURED_WORKTREE REFERENCE_PREFIX NEW_SCRATCH_DIRECTORY' >&2
    exit 1
}
evidence=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
tree=$(CDPATH= cd -- "$1" && pwd)
reference=$(CDPATH= cd -- "$2" && pwd)
mkdir "$3"
work=$(CDPATH= cd -- "$3" && pwd)
revision=$(git -C "$tree" rev-parse HEAD)
[ "$revision" = '3ea263cd5a270a99961fd9dcd631a6d7fd4c44fd' ]
[ -z "$(git -C "$tree" status --porcelain)" ]
prior="$tree/engineering/evidence/native-reference-complete-local-2026-12-01"
earlier="$tree/engineering/evidence/native-reference-current-local-2026-11-30"
build="$tree/build"

cd "$tree"
cmake --preset release -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DSQLite3_ROOT="$reference" -DGLIFISTORE_SQLITE_COMPARISON=ON -DGLIFISTORE_SQLITE_REFERENCE=ON
cmake --build --preset release
ctest --preset release --output-log "$work/release-tests.log"

mkdir -p "$work"/stock "$work"/data "$work"/reads "$work"/accepted
cp "$prior/prepared/prepared-insert.cpp" "$evidence/reads/warm-reads.cpp" "$work/"
for probe in extended paged-comparison single-backend; do
    cp "$evidence/extended/$probe.cpp" "$work/"
done
cp "$evidence/extended/variable-width.cpp" "$work/"
for probe in prepared-insert warm-reads extended paged-comparison single-backend variable-width; do
    python3 "$prior/build-adapter.py" "$build" "$work/$probe.cpp" "$work/$probe"
done
sh "$evidence/predicates/build.sh" "$tree" "$reference" "$work/predicate-compare"

python3 "$evidence/stock/run-stock.py" "$build/glifistore_sqlite_comparison" "$work/stock" "$work/data" "$revision"
"$work/prepared-insert" > "$work/prepared-insert.jsonl"
python3 "$prior/prepared/summarize-insert.py" "$work/prepared-insert.jsonl" "$work/prepared-insert-summary.csv"
python3 "$evidence/reads/run.py" "$work/warm-reads" "$work/data" "$work/reads" --pairs 9 --auto
python3 "$evidence/predicates/run-pairs.py" "$work/predicate-compare" "$work/predicates"
python3 "$earlier/run-extended.py" "$work/extended" "$work/data" "$work/extended-raw"
python3 "$earlier/run-paired.py" "$build/glifistore_sqlite_comparison" "$work/data" "$work/point512-raw" \
    --paged "$work/paged-comparison" --only-paged
python3 "$prior/extended/summarize-extended.py" "$work/extended-raw" "$work/point512-raw" \
    "$work/accepted" --revision "$revision" --version 3.54.1
python3 "$evidence/extended/run-rss.py" "$work/single-backend" "$work/data" "$work/accepted" \
    --revision "$revision" --version 3.54.1
python3 "$evidence/extended/run-variable-width.py" "$work/variable-width" "$work/data" "$work/accepted" \
    --revision "$revision" --version 3.54.1
