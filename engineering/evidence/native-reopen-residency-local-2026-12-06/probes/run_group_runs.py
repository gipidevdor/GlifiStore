#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record native grouping measurements from alternating fresh-process pairs."""

import argparse
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

CASES = {
    "low_file": (32_992, 30, 8),
    "low_dense": (32_992, 30, 8),
    "collisions": (32_768, 30, 8),
    "gaps": (32_768, 30, 8),
    "wide": (32_768, 30, 257),
    "unique_page": (100_000, 2, 64),
    "small": (32, 2, 32),
    "fallback": (32_768, 30, 8),
}
IDENTITY = ("rows", "columns", "output_rows", "digest")
METRICS = (
    "first_ns", "warm_median_ns", "rss_before", "rss_first", "rss_after",
    "peak_before", "peak_first", "peak_after",
)


def expected_digest(case):
    rows, _, output_rows = CASES[case]
    holes = {15, 16, 63, 64, 127, 128, 1_023, 1_024, 32_760} if case == "gaps" else set()
    factor, modulus = (8_191, 131_071) if case == "unique_page" else (131, 8 if output_rows == 8 else 257)
    separation = 16 if case == "collisions" else 1
    expected = Counter(
        ((row * factor) % modulus - modulus // 2) * separation
        for row in range(rows) if row not in holes
    )
    assert sum(expected.values()) == rows - len(holes)
    if case == "unique_page":
        assert len(expected) == rows
    else:
        assert len(expected) == output_rows
    digest = 0xCBF29CE484222325
    unsigned_mask = (1 << 64) - 1
    for key, count in sorted(expected.items())[:output_rows]:
        for value in (key, count):
            digest = ((digest ^ (value & unsigned_mask)) * 0x100000001B3) & unsigned_mask
    return digest


def observe(binary, case, digest):
    with tempfile.TemporaryDirectory(prefix="native-group-runs-") as scratch:
        path = str(Path(scratch) / "sample.gsdb")
        run = subprocess.run(
            [str(binary), case, path], capture_output=True, text=True, timeout=120
        )
    if run.returncode:
        raise RuntimeError(f"{binary} {case} exited {run.returncode}: {run.stderr}")
    observation = json.loads(run.stdout)
    assert tuple(observation[key] for key in IDENTITY[:3]) == CASES[case], observation
    assert observation["digest"] == digest, observation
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
    oracles = {case: expected_digest(case) for case in cases}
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
