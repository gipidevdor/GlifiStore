#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Summarize process medians and paired ratios for native TEXT-key measurements."""

import argparse
from collections import defaultdict
import csv
import gzip
import json
from pathlib import Path
from statistics import median


def metrics(record):
    phase, result = record["phase"], record["observation"]
    if phase == "reads":
        for sample in result:
            if sample["record"] == "sample":
                yield sample["case"], "median_ns", "ns", sample["median_ns"]
                yield sample["case"], "p95_ns", "ns", sample["p95_ns"]
    elif phase == "writes":
        fields = (
            ("prepare_ns", "ns"), ("commit_ns", "ns"), ("checkpoint_ns", "ns"),
            ("commit_and_checkpoint_ns", "ns"), ("total_ns", "ns"),
            ("wal_bytes_after_commit", "bytes"),
        )
        for operation in ("insert", "update", "delete"):
            for name, unit in fields:
                if result[operation][name] is not None:
                    yield operation, name, unit, result[operation][name]
        for name in ("peak_before_oracle_bytes", "main_bytes", "wal_bytes"):
            if result[name] is not None:
                yield "process", name, "bytes", result[name]
    elif phase == "lifecycle":
        for name in ("open_ns", "first_key_ns", "open_plus_first_key_ns"):
            yield "reopen", name, "ns", result[name]
        for name in (
            "rss_before_bytes", "rss_after_bytes", "peak_rss_bytes",
            "db_bytes", "wal_bytes", "shm_bytes",
        ):
            yield "reopen", name, "bytes", result[name]
        yield "reopen", "rss_growth_bytes", "bytes", (
            result["rss_after_bytes"] - result["rss_before_bytes"]
        )


def observations(sources):
    groups = defaultdict(lambda: defaultdict(dict))
    for source in sources:
        opener = gzip.open if source.suffix == ".gz" else open
        with opener(source, "rt", encoding="utf-8") as file:
            for line in file:
                record = json.loads(line)
                for case, metric, unit, value in metrics(record):
                    key = (record["phase"], record["mode"], record["shape"], record["rows"],
                           case, metric, unit)
                    pairs = groups[key][record["arm"]]
                    assert record["pair"] not in pairs, (key, record["arm"], record["pair"])
                    pairs[record["pair"]] = value
    return groups


def statistics(samples):
    if not samples:
        return ("", "", "")
    values = tuple(samples.values())
    return median(values), min(values), max(values)


def summarize(groups, destination):
    with destination.open("w", newline="", encoding="utf-8") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow((
            "phase", "mode", "shape", "rows", "operation", "metric", "unit", "paired_count",
            "native_median", "native_min", "native_max",
            "reference_median", "reference_min", "reference_max",
            "reference_fresh_median", "reference_fresh_min", "reference_fresh_max",
            "median_paired_reference_over_native",
        ))
        for key, arms in sorted(groups.items()):
            native = arms.get("native", {})
            reference = arms.get("reference", {})
            fresh = arms.get("reference-fresh", {})
            common = sorted(native.keys() & reference.keys())
            ratios = [reference[pair] / native[pair] for pair in common if native[pair] > 0]
            ratio = "" if len(ratios) != len(common) or not ratios else f"{median(ratios):.8f}"
            writer.writerow(
                (*key, len(common), *statistics(native), *statistics(reference),
                 *statistics(fresh), ratio)
            )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("inputs", type=Path, nargs="+")
    args = parser.parse_args()
    summarize(observations(args.inputs), args.output)


if __name__ == "__main__":
    main()
