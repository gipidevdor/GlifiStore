#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect serial matched warm codec samples after checked fixture admission."""

import csv
import json
from pathlib import Path
from statistics import median
import subprocess
import sys


def main():
    directory = Path(sys.argv[1])
    scenarios = ((1, "keyed", 0), (256, "keyed", 0), (1000, "keyed", 64),
                 (100000, "keyed", 0), (100000, "unkeyed", 0),
                 (100000, "nullable", 0), (99000, "keyed", 1000))
    with ((directory / "base-column-results.jsonl").open("x") as raw,
          (directory / "base-column-summary.csv").open("x") as report):
        summary = csv.writer(report, lineterminator="\n")
        summary.writerow(("base_rows", "schema", "delta_rows", "prior_median_ns", "candidate_median_ns",
                          "candidate_speedup", "observations_per_version"))
        for base_rows, schema, delta_rows in scenarios:
            samples = {"prior": [], "candidate": []}
            for repeat in range(9):
                order = ("prior", "candidate") if repeat % 2 == 0 else ("candidate", "prior")
                for version in order:
                    arguments = [str(directory / version), str(base_rows), schema, str(delta_rows)]
                    values = list(map(int, subprocess.check_output(arguments, text=True).splitlines()))
                    if len(values) != 20 or min(values) <= 0:
                        raise ValueError(f"invalid samples: {arguments}")
                    raw.write(json.dumps({"base_rows": base_rows, "schema": schema, "delta_rows": delta_rows,
                                          "repeat": repeat, "version": version, "samples_ns": values}) + "\n")
                    samples[version].extend(values)
            prior, candidate = [median(samples[key]) for key in ("prior", "candidate")]
            summary.writerow((base_rows, schema, delta_rows, prior, candidate, prior / candidate,
                              len(samples["prior"])))


if __name__ == "__main__":
    main()
