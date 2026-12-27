#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail

iteration=$(cd "${1:?scratch containing prior and candidate trees and native Release builds}" && pwd -P)
evidence=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)
action=${2:?prepare, run or verify}
cd "$iteration/candidate"
# Both detached sources use the same local baseline. The candidate carries the native patch.
check_source() {
  test -z "$(git -C "$iteration/prior" status --porcelain)"
  test "$(git -C "$iteration/prior" rev-parse HEAD)" = "$(git rev-parse HEAD)"
  for arm in prior candidate; do
    (cd "$iteration/$arm" && shasum -c "$evidence/$arm-source-sha256.txt" &&
       shasum -c "$evidence/$arm-verification-source-sha256.txt" &&
       shasum -c "$evidence/prior-campaign-support-source-sha256.txt")
  done
}
check_source
case "$action" in
  prepare)
    for output in bulk-consumption-results grouped-join-results sparse-release-results paired-results; do
      test ! -e "$iteration/$output" && test ! -L "$iteration/$output" || exit 2
    done
    cp "$evidence"/bulk-consumption-{probe.cpp,campaign.py,build-probes.py} \
       "$evidence"/sparse-release-{probe.cpp,build-probes.py,campaign.py} \
       "$evidence"/grouped-join-{campaign,report}.py "$iteration/"
    for probe in bulk-consumption sparse-release; do
      for arm in prior candidate; do
        python3 -B "$iteration/$probe-build-probes.py" "$iteration" "$arm" "$evidence/$arm-source-sha256.txt"
      done
    done
    bash "$evidence/cold-pair-reproduction.sh" "$iteration" "$evidence" prepare
    ;;
  run|verify)
    if [[ "$action" == run ]]; then
      python3 -B "$iteration/bulk-consumption-campaign.py" run --prior "$iteration/bulk-consumption-prior" \
        --candidate "$iteration/bulk-consumption-candidate" --scratch "$iteration" --output "$iteration/bulk-consumption-results"
    fi
    python3 -B "$iteration/bulk-consumption-campaign.py" verify "$iteration/bulk-consumption-results"
    if [[ "$action" == run ]]; then
      python3 -B "$iteration/grouped-join-campaign.py" run --scratch "$iteration" --output "$iteration/grouped-join-results"
    fi
    python3 -B "$iteration/grouped-join-campaign.py" verify --prior-source "$iteration/prior" --output "$iteration/grouped-join-results"
    python3 -B "$iteration/grouped-join-report.py" "$iteration/grouped-join-results"
    bash "$evidence/cold-pair-reproduction.sh" "$iteration" "$evidence" "$action"
    if [[ "$action" == run ]]; then
      python3 -B "$iteration/sparse-release-campaign.py" run --prior "$iteration/sparse-release-prior" \
        --candidate "$iteration/sparse-release-candidate" --scratch "$iteration" --output "$iteration/sparse-release-results"
    fi
    python3 -B "$iteration/sparse-release-campaign.py" verify "$iteration/sparse-release-results"
    python3 -B "$evidence/sparse-release-report.py" "$iteration/sparse-release-results"
    if [[ "$action" == run ]]; then
      python3 -B engineering/paired_system_campaign.py run --prior-source "$iteration/prior" \
        --prior-build "$iteration/prior-build" --candidate-build "$iteration/candidate-build" \
        --scratch "$iteration" --output "$iteration/paired-results" --mode full --large-mib 1024
    fi
    python3 -B engineering/paired_system_campaign.py verify "$iteration/paired-results" --prior-source "$iteration/prior"
    python3 -B engineering/paired_system_report.py "$iteration/paired-results"
    ;;
  *) exit 2;;
esac
check_source
