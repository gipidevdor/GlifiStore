#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect warm catalog-decode timings with alternating process order."""

import csv
import json
from pathlib import Path
from statistics import median
from subprocess import check_output
import sys


def main():
    directory = Path(sys.argv[1])
    cohorts = ((1, "ordered"), (63, "ordered"), (64, "ordered"),
               (1_000, "ordered"), (100_000, "ordered"), (100_000, "inverted"))
    with ((directory / "samples.jsonl").open("x") as samples_file,
          (directory / "summary.csv").open("x") as summary_file):
        summary = csv.writer(summary_file)
        summary.writerow(("rows", "key_ordinal", "order", "before_median_ns", "after_median_ns",
                          "after_speedup", "observations_per_version"))
        for size, order in cohorts:
            for primary in (0, 1):
                trials = {"before": [], "after": []}
                for repeat in range(10):
                    orderings = ("before", "after") if repeat % 2 == 0 else ("after", "before")
                    for version in orderings:
                        argv = [str(directory / version), str(size), str(primary), order]
                        sample = [int(value) for value in check_output(argv).splitlines()]
                        if len(sample) != 20 or min(sample) <= 0:
                            raise ValueError(f"invalid samples: {argv}")
                        samples_file.write(json.dumps({
                            "codec": version, "rows": size, "key_ordinal": primary,
                            "order": order, "repeat": repeat, "sample_ns": sample,
                        }) + "\n")
                        trials[version].extend(sample)
                before, after = (median(trials[version]) for version in ("before", "after"))
                summary.writerow((size, primary, order, before, after, before / after,
                                  len(trials["before"])))


if __name__ == "__main__":
    main()
