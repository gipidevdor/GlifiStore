#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare native primary key operations in independent matched processes."""

import argparse
import csv
import hashlib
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
        [binary, domain, layout], check=True, capture_output=True, text=True, timeout=60
    )
    fields = tuple(map(int, process.stdout.strip().split(",")))
    if len(fields) != len(METRICS) + 1 or min(fields) <= 0:
        raise ValueError(f"Invalid observation for {layout} {domain}: {fields}")
    return fields[0], dict(zip(METRICS, fields[1:]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("ordinary_control", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(3, 10), default=5)
    options = parser.parse_args()
    binaries = {
        label: getattr(options, label).resolve()
        for label in ("prior", "candidate", "ordinary_control")
    }
    options.output.mkdir()
    with (options.output / "executables.sha256").open("w") as digests:
        for label, path in binaries.items():
            print(hashlib.sha256(path.read_bytes()).hexdigest(), label, file=digests)
    samples = {}
    fixtures = [(layout, domain) for layout in ("unary", "composite") for domain in TYPES]
    fixtures.extend(("composite_unordered", domain) for domain in ("bigint", "text"))
    with (options.output / "primary-key-raw.jsonl").open("w") as raw:
        for pair in range(options.pairs):
            begin = pair % len(fixtures)
            for layout, domain in fixtures[begin:] + fixtures[:begin]:
                baseline = "prior" if layout == "unary" else "ordinary_control"
                order = (baseline, "candidate") if pair % 2 == 0 else ("candidate", baseline)
                observations = {}
                for label in order:
                    rows, measurements = observe(binaries[label], domain, layout)
                    fields = {"pair": pair + 1, "type": domain, "layout": layout,
                              "arm": label, "rows": rows, **measurements}
                    print(json.dumps(fields, sort_keys=True), file=raw, flush=True)
                    observations[label] = (rows, measurements)
                before, after = observations[baseline], observations["candidate"]
                if before[0] != after[0]:
                    raise ValueError(f"Unmatched rows for {layout} {domain}")
                for metric in METRICS:
                    key = (layout, domain, baseline, before[0], metric)
                    samples.setdefault(key, []).append((before[1][metric], after[1][metric]))
    with (options.output / "primary-key-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(["layout", "type", "baseline", "rows", "metric", "baseline_median",
                         "candidate_median", "median_paired_ratio"])
        for identity, values in sorted(samples.items()):
            before, after = zip(*values)
            ratio = statistics.median(second / first for first, second in values)
            writer.writerow([*identity, statistics.median(before), statistics.median(after),
                             f"{ratio:.6f}"])


if __name__ == "__main__":
    main()
