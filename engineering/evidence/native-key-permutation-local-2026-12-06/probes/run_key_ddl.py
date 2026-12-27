#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure parser time and Darwin peak RSS in alternating fresh processes."""

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess


CASES = (
    "wide_shuffled", "wide_dense", "wide_sparse", "wide_duplicate", "wide_early_duplicate",
    "small", "unary", "legacy",
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, default=7)
    args = parser.parse_args()
    args.output.mkdir()
    arms = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    samples = {}
    with (args.output / "key-ddl-raw.jsonl").open("w") as raw:
        for index in range(args.pairs):
            arm_order = tuple(arms) if index % 2 == 0 else tuple(reversed(arms))
            case_order = CASES if index % 2 == 0 else tuple(reversed(CASES))
            for case in case_order:
                for arm in arm_order:
                    run = subprocess.run([arms[arm], case], check=True, text=True, capture_output=True)
                    label, ns, peak = run.stdout.strip().split(",")
                    if label != case or int(ns) <= 0 or int(peak) <= 0:
                        raise ValueError(f"invalid native observation: {run.stdout}")
                    samples[case, index, arm] = (int(ns), int(peak))
                    raw.write(json.dumps({"case": case, "pair": index, "arm": arm,
                                          "parse_ns": int(ns), "peak_bytes": int(peak)}) + "\n")
    with (args.output / "key-ddl-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("case", "metric", "prior_median", "candidate_median", "paired_ratio"))
        for case in CASES:
            for column, metric in enumerate(("parse_ns", "peak_bytes")):
                paired = [[samples[case, index, arm][column] for index in range(args.pairs)] for arm in arms]
                ratio = statistics.median(second / first for first, second in zip(*paired))
                medians = (statistics.median(values) for values in paired)
                writer.writerow((case, metric, *medians, f"{ratio:.6f}"))


if __name__ == "__main__":
    main()
