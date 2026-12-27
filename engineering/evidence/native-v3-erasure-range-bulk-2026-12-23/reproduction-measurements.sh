#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
root=$(git rev-parse --show-toplevel)
cd "$root"
iteration=${1:?scratch containing exact prior and candidate Release builds}
evidence="$root/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23"
# Reconstruct prior 88e0d233f87a8a6aced32d72fda8927cdc5b089a and candidate-source.patch.gz.
# Retained link commands bind each freshly linked executable to its corresponding native archive.
# Keep all compilation, verification and other measurement workloads idle while running.
python3 -B "$evidence/bulk-consumption-campaign.py" run --prior "$iteration/prior-bulk-consumption-probe" --candidate "$iteration/candidate-bulk-consumption-probe" --scratch "$iteration" --output "$iteration/bulk-consumption-results"
python3 -B "$evidence/bulk-consumption-campaign.py" verify "$iteration/bulk-consumption-results"
python3 -B "$evidence/erasure-campaign.py" run --probe "$evidence/bounded-erasure-probe.cpp" --prior "$iteration/prior-erasure-probe" --candidate "$iteration/candidate-erasure-probe" --scratch "$iteration" --output "$iteration/erasure-results"
python3 -B "$evidence/erasure-campaign.py" verify --probe "$evidence/bounded-erasure-probe.cpp" --output "$iteration/erasure-results"
for boundary in reopen canonical; do
    output="$iteration/pair-results"
    if [[ "$boundary" == canonical ]]; then output="$iteration/pair-canonical-results"; fi
    python3 -B "$evidence/pair_campaign.py" run --prior "$iteration/pair-prior" --candidate "$iteration/pair-candidate" --scratch "$iteration" --output "$output" --boundary "$boundary" --repeats 3
    python3 -B "$evidence/pair_campaign.py" verify "$output" --boundary "$boundary"
done
# JOIN runner expects the exact probe source and identity records under iteration.
python3 -B "$evidence/join-pipeline-campaign.py" run "$iteration" "$iteration/join-pipeline-results"
python3 -B "$evidence/join-pipeline-campaign.py" verify "$iteration" "$iteration/join-pipeline-results"
python3 -B engineering/paired_system_campaign.py run --prior-source "$iteration/prior" --prior-build "$iteration/prior-build" --candidate-build "$iteration/candidate-build" --scratch "$iteration" --output "$iteration/paired-results" --mode full --large-mib 1024
python3 -B engineering/paired_system_campaign.py verify "$iteration/paired-results" --prior-source "$iteration/prior"
python3 -B engineering/paired_system_report.py "$iteration/paired-results"
python3 -B "$evidence/large-diagnostic.py" run --scratch "$iteration" --output "$iteration/large-diagnostic-results"
python3 -B "$evidence/large-diagnostic.py" verify --scratch "$iteration" --output "$iteration/large-diagnostic-results"
