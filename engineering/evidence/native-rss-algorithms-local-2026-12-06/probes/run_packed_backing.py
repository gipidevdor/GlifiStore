#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare packed ownership reclamation and guarded controls in fresh native processes."""

import argparse
import csv
import pathlib
import statistics
import subprocess

SHAPES = {"wide": (24, 32768, 30), "pinned": (4, 32768, 30),
          "narrow": (24, 32768, 2), "short": (4, 512, 30)}
METRICS = ("append_ns", "loaded_bytes", "transformed_bytes", "peak_bytes")


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=pathlib.Path)
    parser.add_argument("candidate", type=pathlib.Path)
    parser.add_argument("output", type=pathlib.Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 21), default=7)
    args = parser.parse_args()
    args.output.mkdir()
    binaries = {arm: getattr(args, arm).resolve() for arm in ("prior", "candidate")}
    observations = {}
    with (args.output / "packed-backing-raw.csv").open("w", newline="") as raw:
        writer = csv.writer(raw, lineterminator="\n")
        writer.writerow(("shape", "pair", "arm", "shards", "rows", "columns", *METRICS))
        for pair in range(args.pairs):
            order = tuple(binaries) if pair % 2 == 0 else tuple(reversed(binaries))
            for shape, expected in SHAPES.items():
                for arm in order:
                    result = subprocess.run([binaries[arm], shape], check=True, capture_output=True,
                                            text=True, timeout=120)
                    shards, rows, columns, *data = map(int, result.stdout.strip().split(","))
                    if (shards, rows, columns) != expected or len(data) != len(METRICS) or min(data) <= 0:
                        raise RuntimeError("invalid packed backing observation")
                    writer.writerow((shape, pair + 1, arm, shards, rows, columns, *data))
                    observations[shape, pair, arm] = data
    with (args.output / "packed-backing-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("shape", "metric", "prior_median", "candidate_median", "median_paired_ratio"))
        for shape in SHAPES:
            for index, name in enumerate(METRICS):
                prior, candidate = [[observations[shape, pair, arm][index] for pair in range(args.pairs)]
                                    for arm in binaries]
                ratios = [after / before for before, after in zip(prior, candidate)]
                writer.writerow((shape, name, statistics.median(prior), statistics.median(candidate),
                                 f"{statistics.median(ratios):.6f}"))


if __name__ == "__main__":
    run()
