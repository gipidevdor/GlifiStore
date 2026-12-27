# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run exact DISTINCT fixture pairs serially, alternating process order."""

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior")
    parser.add_argument("candidate")
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir()
    fixtures = [(16, "repeated"), (1000, "repeated"), (100000, "repeated"),
                (100000, "unique"), (100000, "packed")]
    variants = [("prior", args.prior), ("candidate", args.candidate)]
    with (args.out / "raw.jsonl").open("w") as raw, (args.out / "summary.csv").open("w") as report:
        summary = csv.writer(report, lineterminator="\n")
        summary.writerow(["rows", "mode", "pairs", "metric", "prior_median", "candidate_median"])
        for rows, mode in fixtures:
            samples = {name: [] for name, _ in variants}
            for repeat in range(7):
                sequence = variants if repeat % 2 == 0 else list(reversed(variants))
                for name, binary in sequence:
                    observed = json.loads(subprocess.check_output([binary, str(rows), mode], text=True))
                    assert observed["rows"] == rows and observed["mode"] == mode
                    assert len(observed["samples_ns"]) == 7 and all(x > 0 for x in observed["samples_ns"])
                    raw.write(json.dumps({"repeat": repeat, "variant": name, **observed}) + "\n")
                    samples[name].append(observed)
            for metric in ("samples_ns", "seed_peak_bytes", "peak_bytes"):
                medians = [statistics.median(statistics.median(sample[metric]) if metric == "samples_ns"
                                             else sample[metric] for sample in samples[name])
                           for name, _ in variants]
                summary.writerow([rows, mode, 7, metric, *medians])


if __name__ == "__main__":
    main()
