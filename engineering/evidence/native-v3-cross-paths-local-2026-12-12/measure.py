#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure matched native V3 builds and verify the SQL scale oracle."""

import argparse
import csv
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import runpy
from statistics import median
import sys

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
SCALE = runpy.run_path(str(HERE.parent / "native-v3-storage-gaps-local-2026-12-12" / "run.py"))
LAYOUTS = ("delta", "consolidated")
SAMPLES = 5


def measure_pair(binaries, layout, rows, pair, scratch, roles=("prior", "revised")):
    order = roles if pair % 2 else roles[::-1]
    results = [SCALE["scale"](binaries[variant], variant, layout, rows, pair, scratch)
               for variant in order]
    SCALE["require"](results[0]["main_bytes"] == results[1]["main_bytes"],
                     "the matched fixture changed its final main extent")
    return results


def write_consolidation(path, observations):
    groups = {}
    for row in observations:
        if row["record"] == "scale" and row["engine"] == "consolidated":
            key = row["rows"], row["columns"], row["engine"], row["variant"]
            groups.setdefault(key, []).append(row["phases"]["consolidate"]["ns"])
    with path.open("a", newline="", encoding="utf-8") as output:
        writer = csv.writer(output, lineterminator="\n")
        for key, values in sorted(groups.items()):
            writer.writerow((*key, "consolidation_ns", len(values), median(values), min(values), max(values)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    roles = ("prior", "revised", "prior_point", "revised_point", "prior_serial", "revised_serial")
    for name in (*roles, "scratch", "output"):
        parser.add_argument("--" + name.replace("_", "-"), required=True,
                            type=lambda value: Path(value).resolve())
    parser.add_argument("--prior-revision", required=True)
    args = parser.parse_args()
    SCALE["require"](re.fullmatch(r"[a-f0-9]{40}", args.prior_revision), "expected an exact prior revision")
    binaries = {role: getattr(args, role) for role in roles}
    fingerprints = {role: SCALE["manifest"](binary) for role, binary in binaries.items()}
    source_manifests = {
        role: hashlib.sha256((HERE / name).read_bytes()).hexdigest()
        for role, name in (("prior", "PRIOR_SOURCE_SHA256SUMS"), ("revised", "SOURCE_SHA256SUMS"))
    }

    observations = []
    for rows in (4_095, 4_096):
        for pair in range(1, SAMPLES + 1):
            observations.extend(measure_pair(binaries, "consolidated", rows, pair, args.scratch))
    for rows in (4_096, 100_000, 1_000_000):
        for pair in range(1, 4):
            observations.extend(measure_pair(binaries, "consolidated", rows, pair, args.scratch,
                                             ("prior_serial", "revised_serial")))
    for rows in (10_000, 100_000, 1_000_000):
        for pair in range(1, SAMPLES + 1):
            for layout in LAYOUTS if pair % 2 else LAYOUTS[::-1]:
                observations.extend(measure_pair(binaries, layout, rows, pair, args.scratch))
            observations.append(SCALE["scale"](args.revised, "reference", "reference",
                                                rows, pair, args.scratch))
    for variant in ("revised", "prior"):
        observations.extend(SCALE["point"](binaries[variant + "_point"], variant, 100_000, args.scratch))

    SCALE["require"](all(SCALE["manifest"](binary) == fingerprints[role]
                         for role, binary in binaries.items()), "a timed binary changed")
    launch = SCALE["launch"]
    environment = dict(
        recorded_at_utc=datetime.now(timezone.utc).isoformat(timespec="seconds"),
        host=launch(["sw_vers"]).strip(), cpu=launch(["sysctl", "-n", "machdep.cpu.brand_string"]).strip(),
        memory_bytes=int(launch(["sysctl", "-n", "hw.memsize"])),
        architecture=launch(["uname", "-m"]).strip(),
        compiler=launch(["xcrun", "clang++", "--version"]).strip(),
        prior_revision=args.prior_revision, candidate_git_head=launch(["git", "rev-parse", "HEAD"]).strip(),
        samples=SAMPLES, serial_samples=3, binaries=fingerprints,
        source_manifests_sha256=source_manifests)
    (args.output / "environment.json").write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")
    SCALE["write_jsonl"](args.output / "raw.jsonl.gz", observations)
    summary = args.output / "summary.csv"
    SCALE["summarize"](summary, observations)
    write_consolidation(summary, observations)


if __name__ == "__main__":
    main()
