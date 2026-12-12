#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure same-process dense owner release, reconstruction and exact controls."""

import argparse
import csv
import pathlib
import statistics
import subprocess

SHAPES = {"wide": (24, 32768, 30), "pinned": (8, 32768, 30),
          "narrow": (24, 32768, 2), "small": (8, 512, 30)}
METRICS = ("rebuild_ns", "loaded_bytes", "closed_bytes", "reopened_bytes", "peak_bytes")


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
    with (args.output / "dense-reclaim-raw.csv").open("w", newline="") as raw:
        writer = csv.writer(raw, lineterminator="\n")
        writer.writerow(("shape", "pair", "arm", "files", "rows", "columns", *METRICS))
        for pair in range(args.pairs):
            order = tuple(binaries) if pair % 2 == 0 else tuple(reversed(binaries))
            for shape, expected in SHAPES.items():
                for arm in order:
                    response = subprocess.run([binaries[arm], shape], check=True, capture_output=True,
                                              text=True, timeout=120)
                    files, rows, columns, *data = map(int, response.stdout.strip().split(","))
                    if (files, rows, columns) != expected or len(data) != len(METRICS) or min(data) <= 0:
                        raise RuntimeError("invalid dense reclamation observation")
                    writer.writerow((shape, pair + 1, arm, files, rows, columns, *data))
                    observations[shape, pair, arm] = data
    with (args.output / "dense-reclaim-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("shape", "metric", "prior_median", "candidate_median", "median_paired_ratio"))
        for shape in SHAPES:
            for index, field in enumerate(METRICS):
                prior, current = [[observations[shape, pair, arm][index] for pair in range(args.pairs)]
                                  for arm in binaries]
                ratios = [after / before for before, after in zip(prior, current)]
                writer.writerow((shape, field, statistics.median(prior), statistics.median(current),
                                 f"{statistics.median(ratios):.6f}"))


if __name__ == "__main__":
    run()
