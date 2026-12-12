#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record serial native predicate comparisons in matched process triples."""

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess

REPEATS = 5
QUERY_SAMPLES = 5
ORDERS = (
    ("prior", "candidate", "reference"),
    ("reference", "candidate", "prior"),
    ("candidate", "prior", "reference"),
    ("reference", "prior", "candidate"),
    ("prior", "reference", "candidate"),
)
NAMES = (
    "tuple-eq-packed",
    "tuple-eq-nullable",
    "tuple-lex-packed",
    "tuple-lex-nullable",
    "similar-prefix",
    "similar-repeat",
    "overlaps-nullable",
)


def fixture_count(name, rows):
    """Count qualifying rows independently of the probe's bound SQL."""
    if name == "similar-prefix":
        return sum(index % 13 != 0 and index % 16 < 8 for index in range(rows))
    if name == "similar-repeat":
        return sum(index % 13 != 0 and index % 7 != 0 and index % 11 != 0 for index in range(rows))
    hits = 0
    for index in range(rows):
        if name == "overlaps-nullable":
            low = index % 241 - 120
            high = low + index % 35
            ends = [high, low] if index % 3 == 0 else [low, high]
            known = [value for value, period in zip(ends, (17, 19)) if index % period]
            if len(known) == 1:
                hits += known[0] in range(1, 31)
            elif known:
                hits += low in range(31) if low == high else low < 31 and high > 0
            continue
        nullable = name.endswith("-nullable")
        if nullable and index % 19 == 0:
            continue
        first = index // 3 % 31 - 15
        last = index % 37 - 18
        last_known = not nullable or index % 23 != 0
        if name.startswith("tuple-eq"):
            hits += (first, last) == (3, 2) and last_known
        else:
            hits += first < 3 or (last_known and (first, last) < (3, 2))
    return hits


def run_probe(binary, engine, fixture, rows, expected):
    completed = subprocess.run(
        [str(binary.resolve()), engine, fixture, str(rows)],
        capture_output=True,
        check=True,
        text=True,
        timeout=120,
    )
    result = json.loads(completed.stdout)
    assert (result["rows"], result["fixture"], result["count"]) == (rows, fixture, expected), result
    assert type(result["peak_bytes"]) is int and result["peak_bytes"] > 0, result
    fields = ("fresh_samples_ns", "reused_samples_ns") if engine == "reference" else ("fresh_samples_ns",)
    for field in fields:
        assert len(result[field]) == QUERY_SAMPLES, result
        assert all(type(sample) is int and sample > 0 for sample in result[field]), result
    return result


def repeat_median(population, field):
    values = (row[field] for row in population)
    return statistics.median(statistics.median(value) if isinstance(value, list) else value for value in values)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--fixture", choices=NAMES, action="append", help="run only the named fixtures")
    parser.add_argument("--small-only", action="store_true", help="run the 1,000-row cohort")
    arguments = parser.parse_args()
    binaries = {"prior": arguments.prior, "candidate": arguments.candidate, "reference": arguments.candidate}
    arguments.output.mkdir()
    with (arguments.output / "raw.jsonl").open("w") as raw, (arguments.output / "summary.csv").open("w") as csv_file:
        summary = csv.writer(csv_file, lineterminator="\n")
        summary.writerow(
            (
                "fixture",
                "rows",
                "count",
                "triples",
                "prior_query_ns",
                "candidate_query_ns",
                "reference_fresh_ns",
                "reference_reused_ns",
                "prior_peak_bytes",
                "candidate_peak_bytes",
                "reference_peak_bytes",
            )
        )
        for name in arguments.fixture or NAMES:
            large = 4000 if name == "similar-repeat" else 100_000
            for rows in (1000,) if arguments.small_only else (1000, large):
                expected = fixture_count(name, rows)
                population = {variant: [] for variant in binaries}
                for repeat, order in enumerate(ORDERS):
                    for variant in order:
                        engine = "reference" if variant == "reference" else "native"
                        observed = run_probe(binaries[variant], engine, name, rows, expected)
                        raw.write(json.dumps({"repeat": repeat, "variant": variant, **observed}) + "\n")
                        raw.flush()
                        population[variant].append(observed)
                times = tuple(repeat_median(population[variant], "fresh_samples_ns") for variant in binaries)
                reused = repeat_median(population["reference"], "reused_samples_ns")
                peaks = tuple(repeat_median(population[variant], "peak_bytes") for variant in binaries)
                summary.writerow((name, rows, expected, REPEATS, *times, reused, *peaks))
                csv_file.flush()


if __name__ == "__main__":
    main()
