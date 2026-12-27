#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run separate-process, paired observations of the checked root OVERLAPS kernel."""

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess

PAIR_COUNT = 7
QUERY_SAMPLES = 7
FIXTURES = tuple((rows, mode) for rows in (1_000, 100_000) for mode in ("nonnull", "nullable"))


def independent_count(rows, mode):
    hits = 0
    for ordinal in range(rows):
        low = ordinal % 241 - 120
        high = low + ordinal % 35
        endpoints = (high, low) if ordinal % 3 == 0 else (low, high)
        if mode == "nullable":
            endpoints = tuple(
                endpoint for endpoint, period in zip(endpoints, (17, 19)) if ordinal % period
            )
        if len(endpoints) == 1:
            hits += endpoints[0] in range(1, 31)
        elif endpoints:
            hits += low in range(31) if low == high else low < 31 and high > 0
    return hits


def observe(binary, rows, mode, expected):
    completed = subprocess.run(
        [str(binary.resolve()), str(rows), mode], capture_output=True, check=True, text=True, timeout=30
    )
    result = json.loads(completed.stdout)
    assert (result["rows"], result["mode"], result["count"]) == (rows, mode, expected), result
    assert len(result["samples_ns"]) == QUERY_SAMPLES, result
    assert all(type(sample) is int and sample > 0 for sample in result["samples_ns"]), result
    assert type(result["peak_bytes"]) is int and result["peak_bytes"] > 0, result
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("control", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    arguments = parser.parse_args()
    binaries = {"control": arguments.control, "candidate": arguments.candidate}
    arguments.output.mkdir()
    fields = ("rows", "mode", "count", "pairs", "metric", "control_median", "candidate_median")
    with (arguments.output / "raw.jsonl").open("w") as raw, (arguments.output / "summary.csv").open("w") as csv_file:
        summary = csv.writer(csv_file, lineterminator="\n")
        summary.writerow(fields)
        for rows, mode in FIXTURES:
            expected = independent_count(rows, mode)
            population = {variant: [] for variant in binaries}
            for repeat in range(PAIR_COUNT):
                order = tuple(binaries) if repeat % 2 == 0 else tuple(reversed(binaries))
                for variant in order:
                    observed = observe(binaries[variant], rows, mode, expected)
                    raw.write(json.dumps({"repeat": repeat, "variant": variant, **observed}) + "\n")
                    population[variant].append(observed)
            for metric in ("samples_ns", "peak_bytes"):
                def value(observed):
                    data = observed[metric]
                    return statistics.median(data) if metric == "samples_ns" else data

                medians = tuple(statistics.median(map(value, population[variant])) for variant in binaries)
                summary.writerow((rows, mode, expected, PAIR_COUNT, metric, *medians))


if __name__ == "__main__":
    main()
