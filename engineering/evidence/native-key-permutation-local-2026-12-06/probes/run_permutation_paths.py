#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare public SQL primary-key paths from matched native Release processes."""

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess

TYPES = (
    "bigint", "real", "text", "boolean", "date", "timestamp", "decimal",
    "time", "time_with_zone", "timestamp_with_zone", "year_month_interval", "day_time_interval",
)
METRICS = ("append_ns", "select_ns", "update_ns", "delete_ns", "peak_bytes")


def observe(binary, domain, layout):
    process = subprocess.run(
        [binary, domain, layout], check=True, capture_output=True, text=True, timeout=90
    )
    fields = tuple(map(int, process.stdout.strip().split(",")))
    if len(fields) != len(METRICS) + 1 or min(fields) <= 0:
        raise ValueError(f"Invalid observation for {layout} {domain}: {fields}")
    return fields[0], dict(zip(METRICS, fields[1:]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(3, 10), default=5)
    options = parser.parse_args()
    binaries = {"prior": options.prior.resolve(), "candidate": options.candidate.resolve()}
    options.output.mkdir()
    samples = {}
    fixtures = [("composite_unordered", domain) for domain in TYPES]
    fixtures.extend((layout, domain) for layout in ("unary", "composite")
                    for domain in ("bigint", "text", "decimal", "boolean"))
    with (options.output / "key-permutation-raw.jsonl").open("w") as raw:
        for pair in range(options.pairs):
            begin = pair % len(fixtures)
            order = tuple(binaries) if pair % 2 == 0 else tuple(reversed(binaries))
            for layout, domain in fixtures[begin:] + fixtures[:begin]:
                observations = {}
                for label in order:
                    rows, measurements = observe(binaries[label], domain, layout)
                    fields = {"pair": pair + 1, "type": domain, "layout": layout,
                              "arm": label, "rows": rows, **measurements}
                    print(json.dumps(fields, sort_keys=True), file=raw, flush=True)
                    observations[label] = (rows, measurements)
                before, after = observations["prior"], observations["candidate"]
                if before[0] != after[0]:
                    raise ValueError(f"Unmatched rows for {layout} {domain}")
                for metric in METRICS:
                    key = (layout, domain, before[0], metric)
                    samples.setdefault(key, []).append((before[1][metric], after[1][metric]))
    with (options.output / "key-permutation-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(["layout", "type", "rows", "metric", "prior_median",
                         "candidate_median", "median_paired_ratio"])
        for identity, values in sorted(samples.items()):
            before, after = zip(*values)
            ratio = statistics.median(second / first for first, second in values)
            writer.writerow([*identity, statistics.median(before), statistics.median(after),
                             f"{ratio:.6f}"])


if __name__ == "__main__":
    main()
