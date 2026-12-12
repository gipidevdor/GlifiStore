#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Summarize paired grouping and reconsolidation process medians."""

import argparse
import csv
from collections import defaultdict
from pathlib import Path
from statistics import median


def summarize(grouping, reconsolidation, output):
    groups = defaultdict(lambda: defaultdict(list))
    with grouping.open(encoding="utf-8") as file:
        for variant, rows, shape, layout, *samples in csv.reader(file):
            if samples == ["limit"]:
                continue
            groups["grouping", rows, shape, layout][variant].append(median(map(int, samples)))
    with reconsolidation.open(encoding="utf-8") as file:
        for entry in csv.DictReader(file):
            key = "reconsolidation", entry["base_rows"], entry["workers"], "dense"
            groups[key][entry["variant"]].append(int(entry["consolidation_ns"]))
    with output.open("w", encoding="utf-8", newline="") as file:
        writer = csv.writer(file, lineterminator="\n")
        writer.writerow(
            ("probe", "rows", "configuration", "layout", "pairs", "baseline_ns",
             "candidate_ns", "median_paired_candidate_over_baseline")
        )
        for (probe, rows, configuration, layout), observations in groups.items():
            baseline = observations["baseline"]
            candidate = observations["candidate"]
            if len(baseline) != len(candidate):
                raise ValueError(f"incomplete pairs for {(probe, rows, configuration, layout)}")
            ratios = [after / before for before, after in zip(baseline, candidate)]
            writer.writerow(
                (probe, rows, configuration, layout, len(ratios), median(baseline),
                 median(candidate), f"{median(ratios):.6f}")
            )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("grouping", type=Path)
    parser.add_argument("reconsolidation", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    summarize(args.grouping, args.reconsolidation, args.output)


if __name__ == "__main__":
    main()
