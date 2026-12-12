#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run paired native observations of the retained analytical shape."""

import argparse
import json
from pathlib import Path
from statistics import median
import subprocess


def observe(directory, mode, label, repetition, order):
    command = [str(directory / label), mode, "10", "1000000"]
    result = subprocess.run(command, capture_output=True, text=True, timeout=300, check=True)
    assert not result.stderr, result.stderr
    record = json.loads(result.stdout)
    assert (record["engine"], record["tables"], record["rows_per_table"],
            record["rows"], record["workers"]) == (mode, 10, 1_000_000, 10_000_000, 1), record
    assert record["version"] and record["load_ns"] > 0 and record["peak_rss_bytes"] > 0, record
    grouping = record["queries"]["grouped_count"]
    assert grouping["values"] == [1_250_000] * 8, grouping
    assert grouping["first_ns"] > 0 and len(grouping["warm_samples_ns"]) == 7, grouping
    assert all(sample > 0 for sample in grouping["warm_samples_ns"]), grouping
    return dict(record, label=label, repeat=repetition, order=order, command=command)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("modes", nargs="*", default=("consolidated", "delta"))
    parser.add_argument("--pairs", type=int, default=4)
    args = parser.parse_args()
    if args.pairs <= 0:
        parser.error("--pairs must be positive")
    directory = Path(__file__).resolve().parent
    with args.raw.open("x", encoding="utf-8") as raw:
        for mode in args.modes:
            assert mode in ("consolidated", "delta"), mode
            samples = {"baseline": [], "release": []}
            for repeat in range(args.pairs):
                order = ("baseline", "release") if repeat % 2 == 0 else ("release", "baseline")
                pair = [observe(directory, mode, label, repeat + 1, order) for label in order]
                for workload, before in pair[0]["queries"].items():
                    after = pair[1]["queries"][workload]
                    assert (before["digest"], before["values"]) == (after["digest"], after["values"])
                for record in pair:
                    print(json.dumps(record), file=raw, flush=True)
                    samples[record["label"]].append(record)
            for label, records in samples.items():
                group = [record["queries"]["grouped_count"] for record in records]
                print(json.dumps(
                    dict(mode=mode, label=label, observations=len(records),
                         first_ns=median(sample["first_ns"] for sample in group),
                         warm_ns=median(median(sample["warm_samples_ns"]) for sample in group),
                         peak_rss_bytes=median(record["peak_rss_bytes"] for record in records),
                         load_ns=median(record["load_ns"] for record in records),
                         consolidation_ns=median(record["consolidation_ns"] for record in records))))


if __name__ == "__main__":
    main()
