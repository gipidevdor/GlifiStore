#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect paired JOIN stage observations in fresh native processes."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess


CASES = {
    "wide": (99_840, 99_840, 99_840),
    "cross": (288, 320, 92_160),
    "base": (32_768, 32_768, 32_768),
    "small": (32, 32, 32),
    "nullable": (99_840, 99_840, 99_840),
    "outer": (99_840, 99_712, 99_840),
    "empty": (99_840, 0, 0),
    "condition": (288, 288, sum((row * 17 + 7) % 197 - 98 >= -9 for row in range(288))),
    "expression": (32_768, 32_768, 32_768),
}
KEYS = ("left_rows", "right_rows", "joined_rows", "slots")
METRICS = ("wall_ns", "rss_before", "rss_after", "peak_before", "peak_after", "peak_growth")


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 21), default=7)
    parser.add_argument("--case", action="append", choices=CASES)
    args = parser.parse_args()
    args.output.mkdir()
    binaries = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    cases = args.case or tuple(CASES)
    assert len(set(cases)) == len(cases)
    with (args.output / "count-join-executables.sha256").open("w") as manifest:
        for version, binary in binaries.items():
            print(hashlib.sha256(binary.read_bytes()).hexdigest(), version, file=manifest)

    observations, observed_identity = {}, {}
    with (args.output / "count-join-raw.jsonl").open("w") as raw:
        for pair in range(args.pairs):
            order = tuple(binaries)
            if pair % 2:
                order = order[::-1]
            for case in cases:
                for version in order:
                    process = subprocess.run([binaries[version], case], check=True,
                                             capture_output=True, text=True, timeout=180)
                    result = json.loads(process.stdout)
                    identity = tuple(result[key] for key in KEYS)
                    assert identity[:3] == CASES[case] and identity[3] == 10
                    assert observed_identity.setdefault(case, identity) == identity
                    assert len(result["samples_ns"]) == 9 and min(result["samples_ns"]) > 0
                    assert result["peak_after"] >= result["peak_before"] > 0
                    result["wall_ns"] = statistics.median(result["samples_ns"])
                    result["peak_growth"] = result["peak_after"] - result["peak_before"]
                    observations[case, pair, version] = result
                    record = {"case": case, "pair": pair + 1, "version": version, **result}
                    print(json.dumps(record, sort_keys=True), file=raw, flush=True)

    with (args.output / "count-join-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(["case", "metric", "prior_median", "candidate_median", "median_paired_ratio"])
        for case in cases:
            for metric in METRICS:
                before, after = [[observations[case, pair, version][metric] for pair in range(args.pairs)]
                                 for version in binaries]
                ratios = [second / first for first, second in zip(before, after) if first > 0]
                ratio = f"{statistics.median(ratios):.6f}" if len(ratios) == len(before) else ""
                writer.writerow([case, metric, statistics.median(before), statistics.median(after), ratio])


if __name__ == "__main__":
    run()
