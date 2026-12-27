#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record native filtered BIGINT SUM measurements from alternating fresh-process pairs."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

CASES = {
    "wide_file": (32_992, 30, 0),
    "wide_sparse": (32_992, 30, 450),
    "dense_file": (32_992, 30, 0),
    "dense_full": (32_992, 30, -500),
    "wide_memory": (32_992, 30, 0),
    "small": (32, 2, -490),
    "expression": (32_992, 30, 0),
}
IDENTITY = ("rows", "columns", "lower", "sum")
METRICS = (
    "first_ns", "warm_median_ns", "rss_before", "rss_first", "rss_after",
    "peak_before", "peak_first", "peak_after",
)


def expected_sum(case):
    rows, _, lower = CASES[case]
    return sum(value for row in range(rows) if (value := row % 997 - 498) >= lower)


def observe(binary, case, expected):
    with tempfile.TemporaryDirectory(prefix="native-filtered-sum-") as scratch:
        path = str(Path(scratch) / "sample.gsdb")
        run = subprocess.run(
            [str(binary), case, path], capture_output=True, text=True, timeout=120
        )
    if run.returncode:
        raise RuntimeError(f"{binary} {case} exited {run.returncode}: {run.stderr}")
    observation = json.loads(run.stdout)
    assert tuple(observation[key] for key in IDENTITY[:3]) == CASES[case], observation
    assert observation["sum"] == expected, observation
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
    oracles = {case: expected_sum(case) for case in cases}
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
