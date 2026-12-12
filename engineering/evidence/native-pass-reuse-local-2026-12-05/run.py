# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare five alternating native process pairs after fixture setup."""

import argparse
import csv
from pathlib import Path
from statistics import median
import subprocess


CASES = ("append_128_tables", "append_one_table", "consolidate_large", "consolidate_nullable", "consolidate_small")


def measure(executable, case):
    sample = subprocess.run([executable, case], check=True, text=True, capture_output=True, timeout=90)
    assert not sample.stderr
    elapsed, peak = map(int, sample.stdout.strip().split(","))
    assert elapsed > 0 and peak > 0
    return elapsed, peak


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior")
    parser.add_argument("candidate")
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    args.destination.mkdir()
    executables = {"prior": args.prior, "candidate": args.candidate}
    observations = {}
    with (args.destination / "core-raw.csv").open("w", newline="") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(["case", "pair", "version", "ns", "peak_bytes"])
        for case in CASES:
            observations[case] = {"prior": [], "candidate": []}
            for pair in range(5):
                order = ("prior", "candidate") if pair % 2 == 0 else ("candidate", "prior")
                for name in order:
                    sample = measure(executables[name], case)
                    observations[case][name].append(sample)
                    writer.writerow([case, pair + 1, name, *sample])
    with (args.destination / "core-summary.csv").open("w", newline="") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(["case", "prior_ns", "candidate_ns", "paired_speedup", "prior_peak", "candidate_peak"])
        for case, versions in observations.items():
            prior = versions["prior"]
            candidate = versions["candidate"]
            writer.writerow([
                case, median(p[0] for p in prior), median(p[0] for p in candidate),
                f"{median(p[0] / c[0] for p, c in zip(prior, candidate)):.6f}",
                median(p[1] for p in prior), median(p[1] for p in candidate),
            ])


if __name__ == "__main__":
    main()
