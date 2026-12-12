#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
[ "$#" -eq 3 ] || {
    printf '%s\n' 'usage: run-campaign.sh SOURCE BUILD WORK' >&2
    exit 2
}
source_dir=$(CDPATH= cd -- "$1" && pwd)
build_dir=$(CDPATH= cd -- "$2" && pwd)
work=$(CDPATH= cd -- "$3" && pwd)
drivers="$source_dir/engineering/evidence/native-reference-comparison-local-2026-12-05"
revision=$(git -C "$source_dir" rev-parse HEAD)
data="$work/data"
results="$work/results"
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
unset PYTHONOPTIMIZE
[ -z "$(ls -A "$data")" ]
mkdir "$results/reads" "$results/writes"
date -u '+%Y-%m-%dT%H:%M:%SZ stock'
python3 "$drivers/stock/run-stock.py" "$build_dir/glifistore_sqlite_comparison" \
    "$results/stock" "$data" "$revision"
date -u '+%Y-%m-%dT%H:%M:%SZ read queries'
python3 "$drivers/reads/run.py" "$work/tools/warm-reads" "$data" "$results/reads" \
    --pairs 7 --population memory-1000 --population memory-100000 --population file-100000 \
    --reference-version 3.54.1
date -u '+%Y-%m-%dT%H:%M:%SZ scale'
python3 "$work/run-scale.py" "$build_dir/glifistore_reference_scale" "$data" \
    "$results/scale" --reference-version 3.54.1
date -u '+%Y-%m-%dT%H:%M:%SZ transaction lifecycle'
python3 "$drivers/lifecycle/run-lifecycle.py" "$work/tools/lifecycle" "$data" "$results/lifecycle"
for workload in keyed-delete variable-width extended; do
    date -u "+%Y-%m-%dT%H:%M:%SZ $workload"
    python3 "$work/tools/run-writes.py" "$data" "$results/writes/$workload" \
        --configure-revision "$revision" --reference-version 3.54.1 --pairs 7 --only "$workload"
done
[ -z "$(ls -A "$data")" ]
date -u '+%Y-%m-%dT%H:%M:%SZ complete'
