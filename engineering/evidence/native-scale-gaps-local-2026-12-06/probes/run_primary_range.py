#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record alternating process pairs for owning queries on checked primary-key intervals."""

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess


SHAPES = {
    "dense_order": (32768, 30, 128),
    "gapped_order": (32768, 30, 128),
    "stream_full": (32768, 30, 128),
    "stream_fetch": (32768, 30, 16),
    "stream_exhausted": (32768, 30, 0),
    "descending": (32768, 30, 128),
    "short_order": (32, 3, 8),
}


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 21), default=7)
    args = parser.parse_args()
    args.output.mkdir()
    binaries = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    observations = {}
    with (args.output / "primary-range-raw.jsonl").open("w") as raw:
        for pair in range(args.pairs):
            order = tuple(binaries)
            if pair % 2:
                order = order[::-1]
            for shape, expected in SHAPES.items():
                for version in order:
                    response = subprocess.run([binaries[version], shape], check=True,
                                              capture_output=True, text=True, timeout=120)
                    sample = json.loads(response.stdout)
                    assert tuple(sample[key] for key in ("rows", "columns", "output")) == expected
                    assert len(sample["samples_ns"]) == 24 and min(sample["samples_ns"]) > 0
                    assert sample["peak_bytes"] > 0
                    sample["wall_ns"] = statistics.median(sample["samples_ns"])
                    observations[shape, pair, version] = sample
                    json.dump({"shape": shape, "pair": pair + 1, "version": version, **sample}, raw)
                    raw.write("\n")
    with (args.output / "primary-range-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("shape", "metric", "prior_median", "candidate_median", "median_paired_ratio"))
        for shape in SHAPES:
            for field in ("wall_ns", "peak_bytes"):
                before, after = [[observations[shape, pair, version][field] for pair in range(args.pairs)]
                                 for version in binaries]
                ratios = [second / first for first, second in zip(before, after)]
                writer.writerow((shape, field, statistics.median(before), statistics.median(after),
                                 f"{statistics.median(ratios):.6f}"))


if __name__ == "__main__":
    run()
