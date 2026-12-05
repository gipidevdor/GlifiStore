#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record paired fresh-process native SQL timings and memory observations."""

import argparse
from collections import defaultdict
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess


CASES = {
    "aggregate": {name: (name,) for name in ("wide", "prefix", "all", "empty", "small", "boxed", "gaps")},
    "delete": {
        "permuted_large": ("permuted", "90000"),
        "ordered_large": ("ordered", "90000"),
        "permuted_small": ("permuted", "128"),
        "permuted_medium": ("permuted", "1024"),
    },
}
IDENTITIES = {"aggregate": ("rows", "columns", "filtered_count", "sum"),
              "delete": ("rows", "deletes", "permuted")}
METRICS = ("warm_ns", "rss_before", "rss_after", "rss_delta", "peak_before", "peak_after")


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("suite", choices=CASES)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir()
    variants = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    cases = CASES[args.suite]
    with (args.output / f"{args.suite}-executables.sha256").open("w") as manifest:
        for version, binary in variants.items():
            print(hashlib.sha256(binary.read_bytes()).hexdigest(), version, file=manifest)
    metrics = METRICS + (("point_ns",) if args.suite == "delete" else ())
    measurements, identities = defaultdict(dict), {}
    with (args.output / f"{args.suite}-raw.jsonl").open("w") as raw:
        for pair in range(7):
            order = tuple(variants) if pair % 2 == 0 else tuple(reversed(variants))
            for case, command in cases.items():
                for version in order:
                    process = subprocess.run([variants[version], *command], check=True,
                                             capture_output=True, text=True, timeout=120)
                    result = json.loads(process.stdout)
                    expected = tuple(result[key] for key in IDENTITIES[args.suite])
                    assert identities.setdefault(case, expected) == expected
                    samples = result["samples_ns"]
                    assert len(samples) >= 11 and min(samples) > 0
                    result["warm_ns"] = statistics.median(samples)
                    if args.suite == "delete":
                        points = result.pop("point_ns")
                        assert len(points) == len(samples) and min(points) > 0
                        result["point_samples_ns"] = points
                        result["point_ns"] = statistics.median(points)
                    result["rss_delta"] = result["rss_after"] - result["rss_before"]
                    measurements[case, pair][version] = result
                    record = {"case": case, "pair": pair + 1, "version": version, **result}
                    print(json.dumps(record, sort_keys=True), file=raw, flush=True)
    with (args.output / f"{args.suite}-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(["case", "metric", "prior_median", "candidate_median", "median_paired_ratio"])
        for case in cases:
            for metric in metrics:
                before, after = [[measurements[case, pair][version][metric] for pair in range(7)]
                                 for version in variants]
                ratios = [second / first for first, second in zip(before, after) if first > 0]
                ratio = f"{statistics.median(ratios):.6f}" if len(ratios) == len(before) else ""
                writer.writerow([case, metric, statistics.median(before), statistics.median(after), ratio])


if __name__ == "__main__":
    run()
