#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
root=$(git rev-parse --show-toplevel)
cd "$root"
iteration=${1:?native scratch with freshly linked exact prior and candidate executables}
evidence="$root/engineering/evidence/native-v3-deferred-home-2026-12-23"
# Reconstruct prior 44b885394fc28fb303d2b00d9f654b9938e2e2eb and candidate-source.patch.gz.
# Retained per-probe compile commands bind the separate Release archives.
# Keep all compilation and verification workloads idle throughout the timing sequence.
python3 -B "$evidence/multi-table-campaign.py" run --probe "$evidence/multi-table-probe.cpp" --prior "$iteration/prior-multi-table-probe" --candidate "$iteration/candidate-multi-table-probe" --scratch "$iteration" --output "$iteration/multi-table-results"
python3 -B "$evidence/multi-table-campaign.py" verify --probe "$evidence/multi-table-probe.cpp" --output "$iteration/multi-table-results"
python3 -B "$evidence/mixed-campaign.py" run --prior "$iteration/mixed-probe/prior-probe" --candidate "$iteration/mixed-probe/candidate-probe" --scratch "$iteration" --output "$iteration/mixed-accepted" --repeats 3
python3 -B "$evidence/mixed-campaign.py" verify "$iteration/mixed-accepted"
python3 -B "$evidence/mixed-report.py" --directory "$iteration/mixed-accepted"
python3 -B "$evidence/pair_campaign.py" run --prior "$iteration/pair-prior" --candidate "$iteration/pair-candidate" --scratch "$iteration" --output "$iteration/pair-results" --repeats 3 --scales 1000 10000 100000
python3 -B "$evidence/pair_campaign.py" verify "$iteration/pair-results"
python3 -B engineering/paired_system_campaign.py run --prior-source "$iteration/prior" --prior-build "$iteration/prior-build" --candidate-build "$iteration/candidate-build" --scratch "$iteration" --output "$iteration/paired-results" --mode full --large-mib 1024
python3 -B engineering/paired_system_campaign.py verify "$iteration/paired-results" --prior-source "$iteration/prior"
python3 -B engineering/paired_system_report.py "$iteration/paired-results"
