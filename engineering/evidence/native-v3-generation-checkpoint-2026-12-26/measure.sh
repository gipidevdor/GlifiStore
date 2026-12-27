#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail

iteration=$(cd "${1:?qualification worktree owner}" && pwd -P)
evidence=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)
action=${2:?prepare, run or verify}
cd "$iteration/candidate"
export PYTHONDONTWRITEBYTECODE=1
for side in prior candidate; do
  (cd "$iteration/$side" && shasum -c "$evidence/$side-source-sha256.txt" > "$iteration/$side-manifest-check.log")
done
case "$action" in
  prepare)
    for artifact in pair_probe.cpp pair_campaign.py pair-build-probes.py; do
      cp "$evidence/$artifact" "$iteration/$artifact"
    done
    for side in prior candidate; do
      python3 -B "$iteration/pair-build-probes.py" "$iteration" "$side" "$evidence/$side-source-sha256.txt"
    done
    exit 0
    ;;
  run)
    python3 -B engineering/paired_system_campaign.py run --prior-source "$iteration/prior" \
      --prior-build "$iteration/prior-build" --candidate-build "$iteration/measured-build" \
      --scratch "$iteration" --output "$iteration/accepted-system" --mode full --only mixed
    python3 -B "$iteration/pair_campaign.py" run --prior "$iteration/pair-prior" \
      --candidate "$iteration/pair-candidate" --scratch "$iteration" --output "$iteration/accepted-pair" --boundary reopen
    ;;
  verify) ;;
  *) exit 2 ;;
esac
python3 -B engineering/paired_system_campaign.py verify "$iteration/accepted-system" --prior-source "$iteration/prior"
python3 -B "$iteration/pair_campaign.py" verify "$iteration/accepted-pair" --boundary reopen
