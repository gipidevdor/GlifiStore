#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
iteration=$(cd "${1:?scratch containing exact prior and candidate sources and Release builds}" && pwd -P)
evidence=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)
cd "$iteration/candidate"
# Reconstruct both exact source trees and build their native Release archives
# before invoking this script. If the retained local baseline is unavailable,
# apply the preceding native and campaign-support patches to the published
# parent and commit the reconstructed inventory locally. Create both detached
# worktrees at that same clean baseline and leave the new candidate native
# patch uncommitted in the candidate worktree. A reconstructed baseline may
# have a different commit hash; the new environment records that revision.
# Keep other builds, tests and measurement workloads idle while running.
test -z "$(git -C "$iteration/prior" status --porcelain)"
test "$(git -C "$iteration/prior" rev-parse HEAD)" = "$(git rev-parse HEAD)"
for output in adaptive-group-results join-pipeline-results pair-results pair-retained-checkpoint-results dense-reclamation-results dense-reclamation-small-results paired-results large-diagnostic-results; do
  if [[ -e "$iteration/$output" || -L "$iteration/$output" ]]; then
    printf 'Fresh output directory required: %s\n' "$iteration/$output" >&2
    exit 2
  fi
done

check_sources() {
  for arm in prior candidate; do
    (cd "$iteration/$arm" &&
      shasum -c "$evidence/$arm-source-sha256.txt" &&
      shasum -c "$evidence/$arm-verification-source-sha256.txt" &&
      shasum -c "$evidence/prior-campaign-support-source-sha256.txt")
  done
}
check_sources

# Give each fresh probe its own local source, link identity and runner. The
# retained identity files continue to describe the original accepted run.
cp "$evidence"/adaptive-group-{probe.cpp,campaign.py} \
  "$evidence"/join-pipeline-{probe.cpp,campaign.py} \
  "$evidence"/pair_{probe.cpp,campaign.py} "$evidence/pair-build-probes.py" \
  "$evidence"/dense-reclamation-{probe.cpp,build-probes.py,campaign.py,small-campaign.py,report.py} "$iteration/"
for arm in prior candidate; do
  python3 -B "$iteration/join-pipeline-campaign.py" build "$iteration" "$arm"
  python3 -B "$iteration/pair-build-probes.py" "$iteration" "$arm" "$evidence/$arm-source-sha256.txt"
  python3 -B "$iteration/dense-reclamation-build-probes.py" "$iteration" "$arm" "$evidence/$arm-source-sha256.txt"
done

# Replay the exact adaptive group link argv with its scratch prefix relocated,
# bind fresh archive and executable hashes, and enrich the JOIN link records
# with the verified source inventories and included benchmark headers.
python3 -B - "$iteration" "$evidence" <<'PY'
import hashlib
import json
from pathlib import Path
import subprocess
import sys

scratch, evidence = map(Path, sys.argv[1:])


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


group = json.loads((evidence / "adaptive-group-build-identity.json").read_text())
for arm, identity in group.items():
    original = str(Path(identity["command"][-1]).parent)

    def relocate(argument):
        return argument.replace(original, str(scratch))

    command = [relocate(argument) for argument in identity["command"]]
    archives = {relocate(name): digest(Path(relocate(name))) for name in identity["archive_sha256"]}
    probe = scratch / "adaptive-group-probe.cpp"
    manifest = evidence / f"{arm}-source-sha256.txt"
    if digest(probe) != identity["probe_sha256"] or digest(manifest) != identity["source_manifest_sha256"]:
        raise ValueError(f"{arm} adaptive-group source identity differs")
    subprocess.run(command, check=True, timeout=180)
    if any(digest(Path(name)) != checksum for name, checksum in archives.items()):
        raise ValueError(f"{arm} archive changed during link")
    identity.update(command=command, archive_sha256=archives, binary_sha256=digest(Path(command[-1])))

    join_path = scratch / f"join-pipeline-{arm}-identity.json"
    join = json.loads(join_path.read_text())
    join["source_manifests_sha256"] = {
        name: digest(evidence / name)
        for name in (f"{arm}-source-sha256.txt", f"{arm}-verification-source-sha256.txt")
    }
    join["included_benchmark_headers_sha256"] = {
        name: digest(scratch / arm / name)
        for name in ("benchmarks/reference_measurement.hpp", "benchmarks/reference_scale_sql.hpp")
    }
    join_path.write_text(json.dumps(join, indent=2) + "\n")
(scratch / "adaptive-group-build-identity.json").write_text(json.dumps(group, indent=2) + "\n")
PY
check_sources

python3 -B "$iteration/adaptive-group-campaign.py" run --probe "$iteration/adaptive-group-probe.cpp" --prior "$iteration/adaptive-group-prior" --candidate "$iteration/adaptive-group-candidate" --scratch "$iteration" --output "$iteration/adaptive-group-results"
python3 -B "$iteration/adaptive-group-campaign.py" verify --probe "$iteration/adaptive-group-probe.cpp" --output "$iteration/adaptive-group-results"
python3 -B "$iteration/join-pipeline-campaign.py" run "$iteration" "$iteration/join-pipeline-results"
python3 -B "$iteration/join-pipeline-campaign.py" verify "$iteration" "$iteration/join-pipeline-results"
for boundary in reopen retained-checkpoint; do
  output="$iteration/pair-results"
  if [[ "$boundary" == retained-checkpoint ]]; then output="$iteration/pair-retained-checkpoint-results"; fi
  python3 -B "$iteration/pair_campaign.py" run --prior "$iteration/pair-prior" --candidate "$iteration/pair-candidate" --scratch "$iteration" --output "$output" --boundary "$boundary" --repeats 3
  cp "$evidence"/{prior,candidate}-source-sha256.txt "$output/"
  python3 -B "$iteration/pair_campaign.py" verify "$output" --boundary "$boundary"
done
python3 -B "$iteration/dense-reclamation-campaign.py" run --prior "$iteration/dense-reclamation-prior" --candidate "$iteration/dense-reclamation-candidate" --scratch "$iteration" --output "$iteration/dense-reclamation-results"
cp "$evidence"/{prior,candidate}-source-sha256.txt "$iteration/dense-reclamation-results/"
python3 -B "$iteration/dense-reclamation-campaign.py" verify "$iteration/dense-reclamation-results"
python3 -B "$iteration/dense-reclamation-report.py" "$iteration/dense-reclamation-results"
python3 -B "$iteration/dense-reclamation-small-campaign.py" run --prior "$iteration/dense-reclamation-prior" --candidate "$iteration/dense-reclamation-candidate" --scratch "$iteration" --output "$iteration/dense-reclamation-small-results"
cp "$evidence"/{prior,candidate}-source-sha256.txt "$iteration/dense-reclamation-small-results/"
python3 -B "$iteration/dense-reclamation-small-campaign.py" verify "$iteration/dense-reclamation-small-results"
python3 -B engineering/paired_system_campaign.py run --prior-source "$iteration/prior" --prior-build "$iteration/prior-build" --candidate-build "$iteration/candidate-build" --scratch "$iteration" --output "$iteration/paired-results" --mode full --large-mib 1024
python3 -B engineering/paired_system_campaign.py verify "$iteration/paired-results" --prior-source "$iteration/prior"
python3 -B engineering/paired_system_report.py "$iteration/paired-results"
cp "$evidence/large-diagnostic.py" "$iteration/large-diagnostic.py"
python3 -B "$iteration/large-diagnostic.py" run --scratch "$iteration" --output "$iteration/large-diagnostic-results"
python3 -B "$iteration/large-diagnostic.py" verify --scratch "$iteration" --output "$iteration/large-diagnostic-results"
check_sources
