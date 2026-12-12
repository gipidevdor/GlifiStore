#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare identical SQL queries in fresh serial AB/BA process pairs."""

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess


def observe(binary, rows, mode):
    raw = json.loads(subprocess.check_output([binary, str(rows), mode], text=True))
    assert raw["rows"] == rows and raw["mode"] == mode
    assert raw["count"] == sum(index % 8 >= 3 for index in range(rows))
    assert len(raw["samples_ns"]) == 7 and min(raw["samples_ns"]) > 0
    return raw


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior")
    parser.add_argument("candidate")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir()
    variants = [("prior", args.prior), ("candidate", args.candidate)]
    fixtures = [(64, "wide"), (64, "chain"), (4096, "wide"), (4096, "chain"),
                (4096, "unicode"), (4096, "ranges")]
    with (args.output / "raw.jsonl").open("w") as raw_file, (args.output / "summary.csv").open("w") as csv_file:
        report = csv.writer(csv_file, lineterminator="\n")
        report.writerow(["rows", "mode", "pairs", "metric", "prior_median", "candidate_median"])
        for rows, mode in fixtures:
            samples = {name: [] for name, _ in variants}
            for repeat in range(7):
                order = variants if repeat % 2 == 0 else list(reversed(variants))
                for name, binary in order:
                    observed = observe(binary, rows, mode)
                    raw_file.write(json.dumps({"repeat": repeat, "variant": name, **observed}) + "\n")
                    samples[name].append(observed)
            for metric in ("samples_ns", "peak_bytes"):
                medians = []
                for name, _ in variants:
                    population = [item[metric] for item in samples[name]]
                    if metric == "samples_ns":
                        population = [statistics.median(query_times) for query_times in population]
                    medians.append(statistics.median(population))
                report.writerow([rows, mode, 7, metric, *medians])


if __name__ == "__main__":
    main()
