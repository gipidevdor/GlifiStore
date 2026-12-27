#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
root=$(git rev-parse --show-toplevel)
cd "$root"
iteration=${1:?scratch containing exact prior and candidate Release builds}
evidence="$root/engineering/evidence/native-v3-bounded-predicate-2026-12-23"
# Reconstruct prior e4eaa61778a197b414dfc7f7d25bacf2b0c3286d and candidate-source.patch.gz.
# Retained link commands bind each freshly linked executable to its corresponding native archive.
# Keep all compilation, verification and other measurement workloads idle while running.
python3 -B "$evidence/bulk-retirement-campaign.py" run --prior "$iteration/prior-bulk-retirement-probe" --candidate "$iteration/candidate-bulk-retirement-probe" --scratch "$iteration" --output "$iteration/bulk-retirement-results"
python3 -B "$evidence/bulk-retirement-campaign.py" verify "$iteration/bulk-retirement-results"
python3 -B "$evidence/predicate-campaign.py" run --probe "$evidence/bounded-predicate-probe.cpp" --prior "$iteration/prior-predicate-probe" --candidate "$iteration/candidate-predicate-probe" --scratch "$iteration" --output "$iteration/predicate-results"
python3 -B "$evidence/predicate-campaign.py" verify --probe "$evidence/bounded-predicate-probe.cpp" --output "$iteration/predicate-results"
python3 -B "$evidence/pair_campaign.py" run --prior "$iteration/pair-prior" --candidate "$iteration/pair-candidate" --scratch "$iteration" --output "$iteration/pair-results" --repeats 3
python3 -B "$evidence/pair_campaign.py" verify "$iteration/pair-results"
# Join runner expects the exact probe source and identity records under iteration.
python3 -B "$evidence/join-pipeline-campaign.py" run "$iteration" "$iteration/join-pipeline-results"
python3 -B "$evidence/join-pipeline-campaign.py" verify "$iteration" "$iteration/join-pipeline-results"
python3 -B engineering/paired_system_campaign.py run --prior-source "$iteration/prior" --prior-build "$iteration/prior-build" --candidate-build "$iteration/candidate-build" --scratch "$iteration" --output "$iteration/paired-results" --mode full --large-mib 1024
python3 -B engineering/paired_system_campaign.py verify "$iteration/paired-results" --prior-source "$iteration/prior"
python3 -B engineering/paired_system_report.py "$iteration/paired-results"
python3 -B "$evidence/large-diagnostic.py" run --scratch "$iteration" --output "$iteration/large-diagnostic-results"
python3 -B "$evidence/large-diagnostic.py" verify --scratch "$iteration" --output "$iteration/large-diagnostic-results"
