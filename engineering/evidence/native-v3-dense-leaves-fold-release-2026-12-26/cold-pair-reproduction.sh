#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail

iteration=$(cd "${1:?private scratch containing prior and candidate worktrees and Release builds}" && pwd -P)
evidence=$(cd "${2:?source manifests and retained pair probe scripts}" && pwd -P)
mode=${3:?prepare, run, verify, or verify-retained}
cd "$iteration"

# Compare the complete inventory, including admitted untracked sources, before and after the link and run.
check_identity() {
  python3 -B - "$iteration" "$evidence" "$1" <<'PY'
import hashlib
import json
from pathlib import Path
import runpy
import sys

iteration, evidence = map(Path, sys.argv[1:3])
prior = iteration / "prior"
candidate = iteration / "candidate"
recorded = prior / "engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23"
for name in ("pair_probe.cpp", "pair_campaign.py", "pair-build-probes.py"):
    if (evidence / name).read_bytes() != (recorded / name).read_bytes():
        raise ValueError(f"probe inventory changed: {name}")
sys.path.insert(0, str(prior / "engineering"))
import paired_reference_iteration as paired
import reference_campaign as campaign

oracle = runpy.run_path(str(campaign.ORACLE))

for arm, source in (("prior", prior), ("candidate", candidate)):
    manifest = evidence / f"{arm}-source-sha256.txt"
    if paired.manifest(source, oracle) != manifest.read_text():
        raise ValueError(f"native inventory differs: {arm}")
    if sys.argv[3] == "linked":
        identity = json.loads((iteration / "pair-build-identity.json").read_text())[arm]
        if identity["production_source_manifest"]["sha256"] != hashlib.sha256(manifest.read_bytes()).hexdigest():
            raise ValueError(f"measured inventory differs: {arm}")
        for path, digest in identity["included_header_sha256"].items():
            if hashlib.sha256((source / path).read_bytes()).hexdigest() != digest:
                raise ValueError(f"included header differs: {path}")
        for path, digest in identity["archive_sha256"].items():
            if hashlib.sha256(Path(path).read_bytes()).hexdigest() != digest:
                raise ValueError(f"linked archive differs: {path}")
        if hashlib.sha256((iteration / f"pair-{arm}").read_bytes()).hexdigest() != identity["binary_sha256"]:
            raise ValueError(f"linked binary differs: {arm}")
    print(f"{arm} source inventory sha256 {hashlib.sha256(manifest.read_bytes()).hexdigest()} verified")
PY
}

case "$mode" in
  prepare)
    check_identity source
    for artifact in pair_probe.cpp pair_campaign.py pair-build-probes.py; do
      cp "$evidence/$artifact" "$iteration/$artifact"
    done
    for arm in prior candidate; do
      python3 -B "$iteration/pair-build-probes.py" "$iteration" "$arm" "$evidence/$arm-source-sha256.txt"
    done
    check_identity linked
    ;;
  run|verify|verify-retained)
    if [[ "$mode" == run ]]; then
      check_identity linked
      for output in pair-results pair-canonical-results pair-retained-checkpoint-results; do
        if [[ -e "$iteration/$output" || -L "$iteration/$output" ]]; then
          printf 'Fresh output directory required: %s\n' "$iteration/$output" >&2
          exit 2
        fi
      done
    fi
    for boundary in reopen canonical retained-checkpoint; do
      output="$iteration/pair-results"
      if [[ "$boundary" != reopen ]]; then output="$iteration/pair-$boundary-results"; fi
      if [[ "$mode" == run ]]; then
        python3 -B "$iteration/pair_campaign.py" run --prior "$iteration/pair-prior" \
          --candidate "$iteration/pair-candidate" --scratch "$iteration" --output "$output" \
          --boundary "$boundary" --repeats 3
        cp "$evidence"/{prior,candidate}-source-sha256.txt "$output/"
      fi
      if [[ "$mode" == verify-retained ]]; then
        python3 -B "$evidence/pair_campaign.py" verify "$evidence" --boundary "$boundary"
      else
        python3 -B "$iteration/pair_campaign.py" verify "$output" --boundary "$boundary"
      fi
    done
    if [[ "$mode" == run ]]; then check_identity linked; fi
    ;;
  *) exit 2;;
esac
