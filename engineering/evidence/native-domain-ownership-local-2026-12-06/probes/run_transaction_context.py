#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure transaction lifecycle and handle retention in paired native processes."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess

# Workload, iterations, retained handles, and the final exact committed score.
CASES = {
    "commit": ("commit", 120_000, 0, 0),
    "read-commit": ("read-commit", 30_000, 0, 0),
    "rollback": ("rollback", 120_000, 0, 0),
    "write-commit": ("write-commit", 12_000, 0, 12_000),
    "write-rollback": ("write-rollback", 12_000, 0, 0),
    "retain-commit": ("retain-commit", 120_000, 120_000, 0),
    "retain-rollback": ("retain-rollback", 120_000, 120_000, 0),
    "retain-write": ("retain-write", 24_000, 24_000, 24_000),
    "retain-active": ("retain-active", 120_000, 120_000, 0),
    "retain-small": ("retain-commit", 512, 512, 0),
}
METRICS = ("elapsed_ns", "ns_per_iteration", "rss_before", "rss_after", "rss_growth", "peak_before", "peak_after")


def observe(binary, case):
    mode, iterations, retained, score = CASES[case]
    result = subprocess.run([str(binary), mode, str(iterations)], capture_output=True, text=True, timeout=120)
    if result.returncode:
        raise RuntimeError(f"{binary} {case} exited {result.returncode}: {result.stderr}")
    sample = json.loads(result.stdout)
    assert (sample["iterations"], sample["retained"], sample["score"]) == (iterations, retained, score), sample
    assert sample["elapsed_ns"] > 0 and 0 < sample["peak_before"] <= sample["peak_after"], sample
    sample["ns_per_iteration"] = sample["elapsed_ns"] / iterations
    sample["rss_growth"] = sample["rss_after"] - sample["rss_before"]
    return sample


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("results", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 16), default=5)
    parser.add_argument("--workload", action="append", choices=CASES)
    args = parser.parse_args()
    binaries = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    chosen = args.workload or list(CASES)
    assert len(chosen) == len(set(chosen)), "each selected workload must be unique"
    args.results.mkdir()
    with (args.results / "transaction-executables.sha256").open("w", encoding="utf-8") as digest:
        for version, binary in binaries.items():
            print(hashlib.sha256(binary.read_bytes()).hexdigest(), version, file=digest)
    records = {(case, metric): [] for case in chosen for metric in METRICS}
    with (args.results / "transaction-raw.jsonl").open("w", encoding="utf-8") as raw:
        for pair in range(args.pairs):
            order = tuple(binaries) if pair % 2 == 0 else tuple(reversed(binaries))
            start = pair % len(chosen)
            for case in chosen[start:] + chosen[:start]:
                observed = {}
                for version in order:
                    sample = observe(binaries[version], case)
                    observed[version] = sample
                    record = {"workload": case, "version": version, "pair": pair + 1, **sample}
                    print(json.dumps(record, sort_keys=True), file=raw, flush=True)
                for metric in METRICS:
                    records[case, metric].append((observed["prior"][metric], observed["candidate"][metric]))
    with (args.results / "transaction-summary.csv").open("w", newline="", encoding="utf-8") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(["workload", "metric", "prior_median", "candidate_median",
                         "median_paired_candidate_over_prior"])
        for (case, metric), pairs in records.items():
            prior, candidate = zip(*pairs)
            ratio = statistics.median(after / before for before, after in pairs) if min(prior) > 0 else ""
            writer.writerow([case, metric, statistics.median(prior), statistics.median(candidate), ratio])


if __name__ == "__main__":
    run()
