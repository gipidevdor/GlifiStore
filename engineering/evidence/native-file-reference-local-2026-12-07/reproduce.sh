#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
test "$#" -eq 3 || {
    printf '%s\n' 'usage: reproduce.sh CLEAN_SOURCE EMPTY_WORK REFERENCE_PREFIX' >&2
    exit 2
}
source_dir=$(CDPATH= cd -- "$1" && pwd)
work=$(CDPATH= cd -- "$2" && pwd)
prefix=$(CDPATH= cd -- "$3" && pwd)
record=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
expected=73f89538cdf30abf457e2d88c93a2208eb7804c9
test "$(git -C "$source_dir" rev-parse HEAD)" = "$expected"
test -z "$(git -C "$source_dir" status --porcelain)"
test -z "$(ls -A "$work")"
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
unset PYTHONOPTIMIZE
(cd "$source_dir" && shasum -a 256 -c "$record/SOURCE_SHA256SUMS")
printf '%s\n' "$expected" > "$work/revision"
tools="$work/tools"
release="$work/release"
mkdir "$tools" "$work/data" "$work/results"
cmake -S "$source_dir" -B "$release" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DGLIFISTORE_SQLITE_REFERENCE=ON \
    -DGLIFISTORE_SQLITE_COMPARISON=ON "-DCMAKE_PREFIX_PATH=$prefix"
cmake --build "$release" --parallel 5 --target glifistore_sqlite_comparison glifistore_reference_scale
GLIFISTORE_TEST_DIRECTORY="$work/data" ctest --test-dir "$release" \
    -L comparison --output-on-failure --no-tests=error

evidence="$source_dir/engineering/evidence"
common="$evidence/native-reference-comparison-local-2026-12-05"
extended="$evidence/native-reference-comparison-local-2026-12-02/extended"
text_keys="$evidence/native-text-primary-local-2026-12-06"
builder="$evidence/native-reference-complete-local-2026-12-01/build-adapter.py"
cp "$common/reads/warm-reads.cpp" "$common/writes/keyed-delete.cpp" \
    "$extended/extended.cpp" "$extended/variable-width.cpp" "$tools/"
cp "$common/lifecycle/lifecycle.cpp" "$tools/lifecycle.cpp"
for input in warm-reads keyed-delete extended variable-width; do
    python3 "$builder" "$release" "$tools/$input.cpp" "$tools/$input"
done
python3 "$builder" "$release" "$tools/lifecycle.cpp" "$tools/lifecycle-check"

mkdir "$tools/common" "$tools/reads" "$tools/writes" "$tools/lifecycle" \
    "$tools/page-size" "$tools/page-size/benchmarks" "$tools/scale-limit" "$tools/scale-limit/benchmarks"
cp "$text_keys/common/text_keys.hpp" "$tools/common/"
for input in reads/text-reads writes/text-key-writes lifecycle/lifecycle; do
    cp "$text_keys/$input.cpp" "$tools/$input.cpp"
    python3 "$builder" "$release" "$tools/$input.cpp" "$tools/$input"
done
set -- "$source_dir"/benchmarks/*_comparison.cpp
test "$#" -eq 1 && test -f "$1"
cp "$1" "$tools/page-size/benchmarks/"
(cd "$tools/page-size" && gzip -dc "$evidence/native-matched-reference-local-2026-12-06/page-size/page-size.patch.gz" | git apply)
python3 "$builder" "$release" "$tools/page-size/benchmarks/${1##*/}" "$tools/page-size-comparison"
cp "$source_dir/benchmarks/reference_scale.cpp" "$tools/scale-limit/benchmarks/"
(cd "$tools/scale-limit" && gzip -dc "$record/scale-limit.patch.gz" | git apply)
python3 "$builder" "$release" "$tools/scale-limit/benchmarks/reference_scale.cpp" "$tools/scale-limit/reference-scale"
python3 "$record/run-file.py" "$source_dir" "$work"
