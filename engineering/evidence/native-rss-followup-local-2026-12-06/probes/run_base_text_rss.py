#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure base-backed replacement staging from the same fixture in paired fresh processes."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile


SHAPES = {"wide": (64, 768 * 1024), "retained-control": (64, 768 * 1024), "small": (8, 12)}
METRICS = ("stage_ns", "rss_before", "rss_after", "peak_before", "peak_after", "peak_growth")


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--pairs", type=int, choices=range(1, 21), default=5)
    parser.add_argument("--case", dest="cases", action="append", choices=SHAPES)
    args = parser.parse_args()
    args.output.mkdir()
    binaries = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    cases = args.cases or list(SHAPES)
    reports = {}
    with (args.output / "base-text-executables.sha256").open("w") as manifest:
        for version, binary in binaries.items():
            print(hashlib.sha256(binary.read_bytes()).hexdigest(), version, file=manifest)
    with tempfile.TemporaryDirectory(prefix="base-text-", dir=args.scratch) as root, (
        args.output / "base-text-raw.jsonl"
    ).open("w") as raw:
        for case in cases:
            fixture = Path(root) / f"{case}.gsdb"
            subprocess.run([binaries["prior"], "prepare", case, fixture], check=True, timeout=180)
            initial_bytes = fixture.stat().st_size
            for pair in range(args.pairs):
                versions = tuple(binaries) if pair % 2 == 0 else tuple(reversed(binaries))
                report = {}
                for version in versions:
                    sample = json.loads(subprocess.run(
                        [binaries[version], "stage", case, fixture], check=True, capture_output=True,
                        text=True, timeout=120
                    ).stdout)
                    assert (sample["columns"], sample["payload_bytes"]) == SHAPES[case]
                    assert sample["stage_ns"] > 0 and 0 < sample["peak_before"] <= sample["peak_after"]
                    sample["peak_growth"] = sample["peak_after"] - sample["peak_before"]
                    raw.write(json.dumps({"case": case, "pair": pair + 1, "version": version,
                                          "fixture_bytes": initial_bytes, **sample}, sort_keys=True) + "\n")
                    raw.flush()
                    report[version] = sample
                reports[case, pair] = report
            assert fixture.stat().st_size == initial_bytes
            fixture.unlink()
            Path(f"{fixture}.wal").unlink()
    with (args.output / "base-text-summary.csv").open("w", newline="") as out:
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(["case", "metric", "prior_median", "candidate_median", "median_paired_ratio"])
        for case in cases:
            for metric in METRICS:
                before, after = [[reports[case, pair][version][metric] for pair in range(args.pairs)]
                                 for version in binaries]
                ratios = [second / first for first, second in zip(before, after) if first > 0]
                ratio = f"{statistics.median(ratios):.6f}" if len(ratios) == len(before) else ""
                writer.writerow([case, metric, statistics.median(before), statistics.median(after), ratio])


if __name__ == "__main__":
    run()
