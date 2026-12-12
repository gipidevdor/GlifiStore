# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record serial paired observations of the earlier and candidate engines."""

import argparse
import csv
import json
import math
from pathlib import Path
import statistics
import subprocess


CASES = (
    "ascii-empty", "ascii-prefix", "ascii-island", "unicode-prefix", "unicode-scalar",
    "wide-cjk", "wide-emoji", "wide-mixed", "wide-tail",
    "mixed-island", "long-island", "explicit-escape",
    "count-star", "count-column", "count-empty", "count-generic",
)
SIZES = (1, 32768)


def observe(binary, rows, pair, order, backend):
    process = subprocess.run(
        [str(binary.resolve()), "native", str(rows)], capture_output=True,
        text=True, timeout=120, check=True,
    )
    if process.stderr:
        raise ValueError(f"{backend}: unexpected stderr: {process.stderr}")
    records = list(csv.reader(process.stdout.splitlines()))
    *workloads, peak = records
    if tuple(fields[0] for fields in workloads) != CASES:
        raise ValueError(f"{backend}: unexpected workload order")
    if len(peak) != 3 or peak[0] != "peak" or int(peak[1]) != rows or int(peak[2]) <= 0:
        raise ValueError(f"{backend}: invalid process peak: {peak}")
    for name, reported, iterations, result, ns in workloads:
        cost = float(ns)
        if int(reported) != rows or int(iterations) != (16384 if rows == 1 else 8):
            raise ValueError(f"{backend}: unexpected fixture or timed iterations for {name}")
        if not math.isfinite(cost) or cost <= 0 or not 0 <= int(result) <= rows:
            raise ValueError(f"{backend}: invalid timing or count for {name}")
    return {"rows": rows, "pair": pair, "order": order, "backend": backend,
            "argv": [str(binary.resolve()), "native", str(rows)], "stdout": process.stdout,
            "peak_rss_bytes": int(peak[2]),
            "cases": {name: {"count": int(result), "ns": float(ns)}
                      for name, _, _, result, ns in workloads}}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(3, 10, 2), default=9)
    args = parser.parse_args()
    args.output.mkdir()
    observations = []
    backends = {"prior": args.prior, "candidate": args.candidate}
    for rows in SIZES:
        for index in range(args.pairs):
            order = tuple(backends) if index % 2 == 0 else tuple(reversed(backends))
            pair = {}
            for backend in order:
                observation = observe(backends[backend], rows, index + 1, order, backend)
                observations.append(observation)
                pair[backend] = observation["cases"]
            if any(pair["prior"][case]["count"] != pair["candidate"][case]["count"] for case in CASES):
                raise ValueError(f"paired result mismatch at {rows} rows in pair {index + 1}")

    with (args.output / "paired.jsonl").open("x") as stream:
        for observation in observations:
            stream.write(json.dumps(observation) + "\n")

    with (args.output / "summary.csv").open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("rows", "case", "pairs", "prior_median_ns", "candidate_median_ns",
                         "median_paired_prior_over_candidate", "min_paired_prior_over_candidate",
                         "max_paired_prior_over_candidate"))
        for rows in SIZES:
            for case in CASES:
                durations = [[item["cases"][case]["ns"] for item in observations
                              if item["backend"] == backend and item["rows"] == rows]
                             for backend in backends]
                ratios = [before / after for before, after in zip(*durations)]
                writer.writerow((rows, case, args.pairs, *map(statistics.median, durations),
                                 statistics.median(ratios), min(ratios), max(ratios)))
    with (args.output / "peak.csv").open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("rows", "backend", "pairs", "median_bytes"))
        for rows in SIZES:
            for backend in backends:
                peaks = [item["peak_rss_bytes"] for item in observations
                         if item["backend"] == backend and item["rows"] == rows]
                writer.writerow((rows, backend, len(peaks), statistics.median(peaks)))


if __name__ == "__main__":
    main()
