#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare native consolidation and fresh reopen in paired, isolated processes."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile


SHAPES = {"narrow": (1_000_000, 1), "wide": (100_000, 16), "gaps": (32_768, 2), "small": (32, 1)}
METRICS = ("time_ns", "before_rss", "after_rss", "before_peak",
           "after_peak", "before_heap", "after_heap")


def execute(binary, mode, workload, fixture):
    return subprocess.run([binary, mode, workload, fixture], check=True,
                          capture_output=True, text=True, timeout=180).stdout


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--pairs", type=int, choices=range(1, 21), default=5)
    parser.add_argument("--case", dest="cases", action="append", choices=SHAPES)
    args = parser.parse_args()
    args.output.mkdir()
    binaries = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    cases = args.cases or list(SHAPES)
    observed = {}
    with (args.output / "base-key-executables.sha256").open("w") as manifest:
        for version, binary in binaries.items():
            print(hashlib.sha256(binary.read_bytes()).hexdigest(), version, file=manifest)
    with tempfile.TemporaryDirectory(prefix="base-key-rss-", dir=args.scratch) as root, (
        args.output / "base-key-raw.jsonl"
    ).open("w") as raw:
        for case in cases:
            fixture = Path(root) / f"{case}.gsdb"
            execute(binaries["prior"], "prepare", case, fixture)
            initial_bytes = fixture.stat().st_size
            for phase in ("consolidate", "open"):
                for pair in range(args.pairs):
                    order = tuple(binaries) if pair % 2 == 0 else tuple(reversed(binaries))
                    samples = {}
                    for version in order:
                        target = fixture if phase == "open" else ":memory:"
                        report = json.loads(execute(binaries[version], phase, case, target))
                        assert (report["rows"], report["columns"]) == SHAPES[case]
                        assert report["time_ns"] > 0 and report["after_peak"] > 0
                        raw.write(json.dumps({"case": case, "phase": phase, "pair": pair + 1,
                                              "version": version, "fixture_bytes": initial_bytes,
                                              **report}, sort_keys=True) + "\n")
                        raw.flush()
                        samples[version] = report
                    observed[case, phase, pair] = samples
            assert initial_bytes == fixture.stat().st_size
            fixture.unlink()
            Path(f"{fixture}.wal").unlink()
    with (args.output / "base-key-summary.csv").open("w", newline="") as out:
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(["case", "phase", "metric", "prior_median", "candidate_median",
                         "median_paired_ratio"])
        for case in cases:
            for phase in ("consolidate", "open"):
                for metric in METRICS:
                    before, after = [[observed[case, phase, pair][version][metric]
                                      for pair in range(args.pairs)] for version in binaries]
                    ratios = [second / first for first, second in zip(before, after) if first > 0]
                    ratio = f"{statistics.median(ratios):.6f}" if len(ratios) == len(before) else ""
                    writer.writerow([case, phase, metric, statistics.median(before),
                                     statistics.median(after), ratio])


if __name__ == "__main__":
    run()
