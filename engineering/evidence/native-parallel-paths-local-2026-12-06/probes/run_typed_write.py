#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure typed SQL write staging in alternating fresh-process pairs."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess

SHAPES = {
    "null": ("null", 65_539, 4, "row"),
    "numeric": ("numeric", 65_539, 4, "row"),
    "short": ("short", 65_539, 4, "row"),
    "long": ("long", 65_539, 4, "row"),
    "mixed-long": ("long", 65_539, 4, "mixed"),
    "threshold": ("short", 16_384, 4, "row"),
    "small": ("short", 257, 4, "row"),
    "serial": ("long", 65_539, 1, "row"),
    "bigint": ("bigint", 65_539, 4, "row"),
}
CASES = {f"{operation}-{case}": (operation, *shape)
         for operation in ("update", "delete") for case, shape in SHAPES.items()}
METRICS = ("stage_ns", "rss_before", "rss_after", "peak_before", "peak_after", "peak_growth")


def observe(binary, case):
    operation, datum, rows, workers, layout = CASES[case]
    result = subprocess.run(
        [str(binary), operation, datum, str(rows), str(workers), layout],
        capture_output=True, text=True, timeout=120,
    )
    if result.returncode:
        raise RuntimeError(f"{binary} {case} exited {result.returncode}: {result.stderr}")
    sample = json.loads(result.stdout)
    assert (sample["rows"], sample["workers"], sample["mixed"]) == (rows, workers, layout == "mixed"), sample
    assert sample["affected"] == 1 + (rows - 1) // 17 and sample["stage_ns"] > 0, sample
    assert 0 < sample["peak_before"] <= sample["peak_after"], sample
    sample["peak_growth"] = sample["peak_after"] - sample["peak_before"]
    return sample


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("results", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 16), default=5)
    parser.add_argument("--workload", action="append", choices=CASES)
    arguments = parser.parse_args()
    binaries = {"prior": arguments.prior.resolve(), "candidate": arguments.candidate.resolve()}
    cases = arguments.workload or list(CASES)
    assert len(cases) == len(set(cases)), "each selected workload must be unique"
    destination = arguments.results
    destination.mkdir()
    with (destination / "typed-write-executables.sha256").open("w", encoding="utf-8") as manifest:
        for version, binary in binaries.items():
            with binary.open("rb") as executable:
                print(hashlib.sha256(executable.read()).hexdigest(), version, file=manifest)
    records = {(case, metric): [] for case in cases for metric in METRICS}
    with (destination / "typed-write-raw.jsonl").open("w", encoding="utf-8") as raw:
        for pair in range(arguments.pairs):
            order = tuple(binaries) if pair % 2 == 0 else tuple(reversed(binaries))
            start = pair % len(cases)
            for case in cases[start:] + cases[:start]:
                observations = {}
                for version in order:
                    sample = observe(binaries[version], case)
                    observations[version] = sample
                    record = {"workload": case, "version": version, "pair": pair + 1, **sample}
                    print(json.dumps(record, sort_keys=True), file=raw, flush=True)
                for metric in METRICS:
                    records[case, metric].append(
                        (observations["prior"][metric], observations["candidate"][metric])
                    )
    with (destination / "typed-write-summary.csv").open("w", newline="", encoding="utf-8") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(["workload", "metric", "prior_median", "candidate_median",
                         "median_paired_candidate_over_prior"])
        for (case, metric), pairs in records.items():
            prior, candidate = zip(*pairs)
            ratio = statistics.median(after / before for before, after in pairs) if all(prior) else ""
            writer.writerow([case, metric, statistics.median(prior), statistics.median(candidate), ratio])


if __name__ == "__main__":
    run()
