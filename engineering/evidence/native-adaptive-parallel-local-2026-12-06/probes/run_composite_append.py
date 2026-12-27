#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record bounded native composite append timings with exact ordinal oracles."""

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess

SHAPES = ("small", "boundary", "ordered", "interleaved", "inverted", "text")
METRICS = ("first_ns", "warm_ns", "peak_bytes")


def observe(binary, shape, workers):
    run = subprocess.run([binary, shape, str(workers)], check=True,
                         capture_output=True, text=True, timeout=90)
    rows, participants, *values = map(int, run.stdout.split(","))
    if participants != workers or rows <= 0 or len(values) != len(METRICS) or min(values) <= 0:
        raise ValueError(f"Bad observation for {shape}: {run.stdout}")
    return rows, dict(zip(METRICS, values))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, default=5)
    options = parser.parse_args()
    arms = {"prior": (options.prior.resolve(), 1), "serial": (options.candidate.resolve(), 1),
            "parallel": (options.candidate.resolve(), 4)}
    order = tuple(arms)
    options.output.mkdir()
    observations = {}
    with (options.output / "composite-append-raw.jsonl").open("w") as raw:
        for index in range(options.pairs):
            rotation = index % len(order)
            for shape in SHAPES:
                seen = {}
                for arm in order[rotation:] + order[:rotation]:
                    rows, values = observe(arms[arm][0], shape, arms[arm][1])
                    seen[arm] = rows
                    print(json.dumps({"pair": index + 1, "arm": arm, "shape": shape, "rows": rows,
                                      **values}, sort_keys=True), file=raw, flush=True)
                    for metric, value in values.items():
                        observations.setdefault((shape, rows, metric), {}).setdefault(arm, []).append(value)
                if len(set(seen.values())) != 1:
                    raise ValueError(f"Unmatched rows for {shape}")
    with (options.output / "composite-append-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("shape", "rows", "metric", "prior_median", "serial_median", "parallel_median",
                         "paired_parallel_over_serial"))
        for identity, sample in observations.items():
            ratio = statistics.median(p / s for s, p in zip(sample["serial"], sample["parallel"]))
            writer.writerow((*identity, *(statistics.median(sample[x]) for x in arms), f"{ratio:.6f}"))


if __name__ == "__main__":
    main()
