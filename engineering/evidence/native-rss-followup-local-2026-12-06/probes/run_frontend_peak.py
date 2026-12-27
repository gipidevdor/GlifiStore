#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

import argparse
import csv
import json
from pathlib import Path
from statistics import median
import subprocess


def main():
    parser = argparse.ArgumentParser(description="Pair native parser observations in fresh processes")
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, default=7)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    shapes = ("large", "late_invalid", "short")
    engines = (("prior", args.prior), ("candidate", args.candidate))
    observations = []
    for shape in shapes:
        for pair in range(args.pairs):
            ordered = engines if pair % 2 == 0 else engines[::-1]
            for version, binary in ordered:
                output = subprocess.check_output([binary.resolve(), shape], text=True)
                name, length, iterations, elapsed, peak = output.strip().split(",")
                if name != shape:
                    raise RuntimeError(f"Unexpected fixture {name}")
                observations.append(dict(case=name, version=version, pair=pair, input_bytes=int(length),
                                         iterations=int(iterations), elapsed_ns=int(elapsed), peak_bytes=int(peak)))
    with (args.output / "frontend-raw.jsonl").open("w") as raw:
        for row in observations:
            raw.write(json.dumps(row) + "\n")
    with (args.output / "frontend-summary.csv").open("w", newline="") as summary:
        output = csv.writer(summary, lineterminator="\n")
        output.writerow(("case", "metric", "prior", "candidate", "candidate_change_pct"))
        for shape in shapes:
            for metric in ("parse_ns", "peak_bytes"):
                values = []
                for version, _ in engines:
                    values.append(median(row["elapsed_ns"] / row["iterations"] if metric == "parse_ns"
                                         else row[metric] for row in observations
                                         if row["case"] == shape and row["version"] == version))
                prior, current = values
                output.writerow((shape, metric, f"{prior:.3f}", f"{current:.3f}",
                                 f"{100 * (current / prior - 1):.3f}"))


if __name__ == "__main__":
    main()
