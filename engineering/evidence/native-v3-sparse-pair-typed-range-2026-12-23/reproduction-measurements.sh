#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
root=$(git rev-parse --show-toplevel)
cd "$root"
iteration=${1:?scratch containing exact prior and candidate Release builds}
evidence="$root/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23"
# Reconstruct prior 189874f1e7c71f7783b82c4f9c540b000d3f7851 and apply the retained
# native and campaign-support patches before building. Retained link invocations
# identify the appropriate source and archive owners; adapt scratch paths on replay.
# Run measurements with the native compiler, tests and other campaigns idle.
python3 -B "$evidence/small-checkpoint-campaign.py" run --prior "$iteration/prior-small-checkpoint-probe" --candidate "$iteration/candidate-small-checkpoint-probe" --scratch "$iteration" --output "$iteration/small-checkpoint-results"
python3 -B "$evidence/small-checkpoint-campaign.py" verify "$iteration/small-checkpoint-results"
for boundary in reopen retained-checkpoint; do
    output="$iteration/pair-results"
    if [[ "$boundary" == retained-checkpoint ]]; then output="$iteration/pair-retained-checkpoint-results"; fi
    python3 -B "$evidence/pair_campaign.py" run --prior "$iteration/pair-prior" --candidate "$iteration/pair-candidate" --scratch "$iteration" --output "$output" --boundary "$boundary" --repeats 3
    python3 -B "$evidence/pair_campaign.py" verify "$output" --boundary "$boundary"
done
# The JOIN runner expects the exact probe source and identity records under iteration.
python3 -B "$evidence/join-pipeline-campaign.py" run "$iteration" "$iteration/join-pipeline-results"
python3 -B "$evidence/join-pipeline-campaign.py" verify "$iteration" "$iteration/join-pipeline-results"
python3 -B engineering/paired_system_campaign.py run --prior-source "$iteration/prior" --prior-build "$iteration/prior-build" --candidate-build "$iteration/candidate-build" --scratch "$iteration" --output "$iteration/paired-results" --mode full --large-mib 1024
python3 -B engineering/paired_system_campaign.py verify "$iteration/paired-results" --prior-source "$iteration/prior"
python3 -B engineering/paired_system_report.py "$iteration/paired-results"
python3 -B "$evidence/large-diagnostic.py" run --scratch "$iteration" --output "$iteration/large-diagnostic-results"
python3 -B "$evidence/large-diagnostic.py" verify --scratch "$iteration" --output "$iteration/large-diagnostic-results"
