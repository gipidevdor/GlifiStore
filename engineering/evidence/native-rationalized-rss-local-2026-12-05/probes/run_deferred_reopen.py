#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare native SQL reopen, point reads and cold/warm persisted point updates."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile


SHAPES = {"wide": (12, 25_001, 30), "single": (1, 25_001, 30), "small": (1, 1_025, 3)}
METRICS = (
    "open_ns", "read_ns", "first_commit_ns", "second_commit_ns",
    "open_rss", "open_peak", "open_heap", "read_rss", "read_peak",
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
    with (args.output / "deferred-reopen-executables.sha256").open("w") as manifest:
        for version, binary in binaries.items():
            digest = hashlib.sha256(binary.read_bytes()).hexdigest()
            print(digest, version, file=manifest)
    with tempfile.TemporaryDirectory(prefix="deferred-reopen-", dir=args.scratch) as root, (
        args.output / "deferred-reopen-raw.jsonl"
    ).open("w") as raw:
        root = Path(root)
        for case in cases:
            template = root / case
            template.mkdir()
            run_command([binaries["prior"], "prepare", case, template])
            for pair in range(args.pairs):
                observations = {}
                order = tuple(binaries) if pair % 2 == 0 else tuple(reversed(binaries))
                for version in order:
                    with tempfile.TemporaryDirectory(prefix="trial-", dir=root) as run:
                        run = Path(run)
                        for source in sorted(template.iterdir()):
                            run_command(["/bin/cp", "-c", source, run / source.name])
                        observation = json.loads(run_command([binaries[version], "observe", case, run]))
                        assert tuple(observation[key] for key in ("files", "rows_per_file", "columns")) == SHAPES[case]
                        assert all(observation[metric] > 0 for metric in METRICS)
                        raw.write(json.dumps({"case": case, "pair": pair + 1, "version": version,
                                              **observation}, sort_keys=True) + "\n")
                        raw.flush()
                        observations[version] = observation
                measurements[case, pair] = observations
    with (args.output / "deferred-reopen-summary.csv").open("w", newline="") as stream:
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
    parser.add_argument("--pairs", type=int, choices=range(1, 21), default=7)
    parser.add_argument("--case", action="append", choices=tuple(SHAPES))
    compare(parser.parse_args())
