#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
cd /Users/gpicchiarelli/Documents/GlifiStore
iteration=/private/var/tmp/glifistore-next-arch.uDrzs7
evidence="$PWD/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23"
contract="$PWD/engineering/evidence/native-v3-group-cow-2026-12-22/group_cow_campaign.py"
python3 -B engineering/paired_system_campaign.py run --prior-source "$iteration/prior" --prior-build "$iteration/prior-build" --candidate-build "$iteration/candidate-build" --scratch "$iteration" --output "$iteration/paired-results" --mode full --large-mib 1024 > "$iteration/paired-run.log" 2>&1
python3 -B engineering/paired_system_campaign.py verify "$iteration/paired-results" --prior-source "$iteration/prior" > "$iteration/paired-validator.log" 2>&1
python3 -B engineering/paired_system_report.py "$iteration/paired-results" > "$iteration/paired-report.log" 2>&1
manifest_sha=$(shasum -a 256 "$iteration/paired-results/candidate-source-sha256.txt" | awk '{print $1}')
python3 -B "$iteration/cold-writer-campaign.py" run --contract "$contract" --prior "$iteration/prior-cold-writer-probe" --candidate "$iteration/candidate-cold-writer-probe" --scratch "$iteration" --output "$iteration/cold-writer-results" > "$iteration/cold-writer-run.log" 2>&1
python3 -B "$iteration/cold-writer-campaign.py" verify --contract "$contract" --output "$iteration/cold-writer-results" > "$iteration/cold-writer-validator.log" 2>&1
python3 -B "$evidence/incremental_reclamation_campaign.py" run --prior "$iteration/prior-reclamation-probe" --candidate "$iteration/candidate-reclamation-probe" --scratch "$iteration" --output "$iteration/reclamation-results" > "$iteration/reclamation-run.log" 2>&1
python3 -B "$evidence/incremental_reclamation_campaign.py" verify "$iteration/reclamation-results" > "$iteration/reclamation-validator.log" 2>&1
python3 -B "$iteration/packed_join_campaign.py" run --prior "$iteration/prior-packed-join-probe" --candidate "$iteration/candidate-packed-join-probe" --scratch "$iteration" --output "$iteration/packed-join-results" --prior-source "$(git rev-parse HEAD)" --candidate-source "$manifest_sha" --probe-source "$iteration/packed_join_probe.cpp" > "$iteration/packed-join-run.log" 2>&1
python3 -B "$iteration/packed_join_campaign.py" verify "$iteration/packed-join-results" > "$iteration/packed-join-validator.log" 2>&1
python3 -B "$iteration/rank_campaign.py" run --prior "$iteration/rank-prior-probe" --candidate "$iteration/rank-candidate-probe" --scratch "$iteration" --output "$iteration/rank-results" --repeats 5 > "$iteration/rank-run.log" 2>&1
python3 -B "$iteration/rank_campaign.py" verify "$iteration/rank-results" > "$iteration/rank-validator.log" 2>&1
