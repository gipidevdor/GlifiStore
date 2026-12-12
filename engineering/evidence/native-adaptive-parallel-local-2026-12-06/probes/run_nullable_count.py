#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record native filtered nullable COUNT measurements from alternating fresh-process pairs."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess

CASES = {
    "serial": (131_072, 2, 1),
    "parallel": (131_072, 2, 4),
    "mixed": (131_072, 2, 4),
    "same_column": (131_072, 2, 4),
    "small": (64, 2, 4),
    "expression": (131_072, 2, 4),
}
IDENTITY = ("rows", "columns", "workers", "count")
METRICS = (
    "first_ns", "warm_median_ns", "rss_before", "rss_first", "rss_after",
    "peak_before", "peak_first", "peak_after",
)


def expected_count(case):
    rows, _, _ = CASES[case]
    return sum(
        row % 13 != 0
        and (row % 257 - 128) >= -100
        and (case == "same_column" or row % 5 != 0)
        for row in range(rows)
    )


def observe(binary, case, expected):
    run = subprocess.run(
        [str(binary), case], capture_output=True, text=True, timeout=120
    )
    if run.returncode:
        raise RuntimeError(f"{binary} {case} exited {run.returncode}: {run.stderr}")
    observation = json.loads(run.stdout)
    assert tuple(observation[key] for key in IDENTITY[:3]) == CASES[case], observation
    assert observation["count"] == expected, observation
    samples = observation["samples_ns"]
    assert len(samples) == 11 and min(samples) > 0
    observation["warm_median_ns"] = statistics.median(samples)
    return observation


def write_summary(records, destination):
    with destination.open("w", newline="", encoding="utf-8") as file:
        writer = csv.writer(file, lineterminator="\n")
        writer.writerow(
            [
                "workload",
                "metric",
                "prior_median",
                "candidate_median",
                "median_paired_candidate_over_prior",
            ]
        )
        for (case, metric), measurements in records.items():
            assert all(len(pair) == 2 for pair in measurements)
            prior, candidate = zip(*measurements)
            ratio = statistics.median(after / before for before, after in measurements)
            writer.writerow(
                [case, metric, statistics.median(prior), statistics.median(candidate), f"{ratio:.6f}"]
            )


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("results", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 10), default=5)
    parser.add_argument("--workload", action="append", choices=CASES)
    arguments = parser.parse_args()
    binaries = {"prior": arguments.prior.resolve(), "candidate": arguments.candidate.resolve()}
    cases = arguments.workload or list(CASES)
    assert len(cases) == len(set(cases)), "each selected workload must be unique"
    destination = arguments.results
    destination.mkdir()
    with (destination / "executables.sha256").open("w", encoding="utf-8") as manifest:
        for version, binary in binaries.items():
            digest = hashlib.sha256(binary.read_bytes()).hexdigest()
            print(digest, version, file=manifest)
    records = {(case, metric): [] for case in cases for metric in METRICS}
    oracles = {case: expected_count(case) for case in cases}
    identity = {}
    with (destination / "raw.jsonl").open("w", encoding="utf-8") as raw:
        for pair in range(arguments.pairs):
            order = tuple(binaries)
            if pair % 2:
                order = order[::-1]
            start = pair % len(cases)
            for case in cases[start:] + cases[:start]:
                observations = {}
                for version in order:
                    observed = observe(binaries[version], case, oracles[case])
                    observed_identity = tuple(observed[key] for key in IDENTITY)
                    assert identity.setdefault(case, observed_identity) == observed_identity
                    record = {"workload": case, "version": version, "pair": pair + 1, **observed}
                    print(json.dumps(record, sort_keys=True), file=raw, flush=True)
                    observations[version] = observed
                for metric in METRICS:
                    records[case, metric].append(
                        (observations["prior"][metric], observations["candidate"][metric])
                    )
    write_summary(records, destination / "summary.csv")


if __name__ == "__main__":
    run()
