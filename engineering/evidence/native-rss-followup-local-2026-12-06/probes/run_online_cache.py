#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare native SQL online load RSS and deferred whole-write preparation."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile


SHAPES = {"wide": (8, 20_001, 30), "single": (1, 25_001, 30), "small": (1, 1_025, 3)}
METRICS = (
    "load_work_ns", "load_commit_ns", "whole_sparse_ns", "growth_ns", "shrink_ns",
    "whole_dense_ns", "dense_restore_ns", "first_point_ns", "second_point_ns",
    "load_rss", "load_peak", "load_heap", "sparse_peak",
)


def run_command(args):
    return subprocess.run(
        args, check=True, capture_output=True, text=True, timeout=180,
    ).stdout


def compare(args):
    args.output.mkdir()
    binaries = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    cases = args.case or tuple(SHAPES)
    measurements = {}
    with (args.output / "online-cache-executables.sha256").open("w") as manifest:
        for version, binary in binaries.items():
            digest = hashlib.sha256(binary.read_bytes()).hexdigest()
            print(digest, version, file=manifest)
    with tempfile.TemporaryDirectory(prefix="online-cache-", dir=args.scratch) as root, (
        args.output / "online-cache-raw.jsonl"
    ).open("w") as raw:
        root = Path(root)
        for case in cases:
            for pair in range(args.pairs):
                observations = {}
                order = tuple(binaries) if pair % 2 == 0 else tuple(reversed(binaries))
                for version in order:
                    with tempfile.TemporaryDirectory(prefix="trial-", dir=root) as run:
                        observation = json.loads(run_command([binaries[version], case, run]))
                        assert tuple(observation[key] for key in ("files", "rows_per_file", "columns")) == SHAPES[case]
                        assert all(observation[metric] > 0 for metric in METRICS)
                        raw.write(json.dumps({"case": case, "pair": pair + 1, "version": version,
                                              **observation}, sort_keys=True) + "\n")
                        raw.flush()
                        observations[version] = observation
                measurements[case, pair] = observations
    with (args.output / "online-cache-summary.csv").open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["case", "metric", "prior_median", "candidate_median", "median_paired_ratio"])
        for case in cases:
            for metric in METRICS:
                before, after = [[measurements[case, pair][version][metric] for pair in range(args.pairs)]
                                 for version in binaries]
                ratios = [second / first for first, second in zip(before, after)]
                writer.writerow([case, metric, statistics.median(before), statistics.median(after),
                                 f"{statistics.median(ratios):.6f}"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--pairs", type=int, choices=range(1, 21), default=5)
    parser.add_argument("--case", action="append", choices=tuple(SHAPES))
    compare(parser.parse_args())
