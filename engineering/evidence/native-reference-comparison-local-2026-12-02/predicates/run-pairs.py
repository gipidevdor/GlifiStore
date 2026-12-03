#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
import argparse
import csv
import math
from pathlib import Path
import statistics
import subprocess


MODES = ("native", "prepare", "reuse")
SIZES = (1, 32768)
CASES = (
    "ascii-empty", "ascii-prefix", "ascii-island", "unicode-prefix", "unicode-scalar",
    "count-star", "count-column", "count-empty", "count-generic",
)


def observe(binary, mode, size):
    completed = subprocess.run([binary, mode, str(size)], check=True, capture_output=True, text=True)
    results = {}
    reprepare = {}
    peak = None
    version = None
    for line in completed.stdout.splitlines():
        fields = line.split(",")
        key = fields[0]
        if key == "peak":
            if peak is not None or len(fields) != 3 or int(fields[1]) != size:
                raise ValueError(f"invalid peak record: {line}")
            peak = int(fields[2])
        elif key == "reference_version":
            if len(fields) != 2 or version is not None:
                raise ValueError(f"invalid version record: {line}")
            version = fields[1]
        elif key == "reprepare":
            if len(fields) != 3 or fields[1] not in CASES or fields[1] in reprepare:
                raise ValueError(f"invalid reprepare record: {line}")
            value = int(fields[2])
            if value < 0:
                raise ValueError(f"negative reprepare count: {line}")
            reprepare[fields[1]] = value
        else:
            if len(fields) != 5 or key not in CASES or key in results or int(fields[1]) != size:
                raise ValueError(f"invalid timing record: {line}")
            iterations, count, ns = int(fields[2]), int(fields[3]), float(fields[4])
            if iterations != (16384 if size == 1 else 8) or not 0 <= count <= size:
                raise ValueError(f"invalid timing bounds: {line}")
            if not math.isfinite(ns) or ns <= 0:
                raise ValueError(f"invalid elapsed time: {line}")
            results[key] = (iterations, count, ns)
    if set(results) != set(CASES) or not peak or (mode != "native") != bool(version):
        raise ValueError(f"incomplete comparison output for {mode}, {size}")
    if set(reprepare) != (set(CASES) if mode == "reuse" else set()):
        raise ValueError(f"incomplete reprepare output for {mode}, {size}")
    return results, reprepare, peak, version


def write(path, fields, records):
    with path.open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(fields)
        writer.writerows(records)


def run(binary, output, pairs):
    raw = []
    peaks = []
    reprepares = []
    all_values = {}
    versions = set()
    for pair in range(1, pairs + 1):
        order = MODES if (pair - 1) // len(MODES) % 2 == 0 else MODES[::-1]
        shift = (pair - 1) % len(MODES)
        order = order[shift:] + order[:shift]
        for size in SIZES:
            expected = {}
            for index, mode in enumerate(order, start=1):
                values, reprepare, peak, version = observe(binary, mode, size)
                if version:
                    versions.add(version)
                peaks.append((pair, size, index, mode, peak))
                for case in CASES:
                    iterations, count, ns = values[case]
                    if expected.setdefault(case, count) != count:
                        raise ValueError(f"engines disagree on the count for {case}, {size}")
                    raw.append((pair, size, index, mode, case, iterations, count, ns))
                    all_values.setdefault((size, case, mode), []).append(ns)
                    if mode == "reuse":
                        reprepares.append((pair, size, case, reprepare[case]))
    if len(versions) != 1:
        raise ValueError(f"inconsistent reference versions {versions}")
    output.mkdir(parents=True, exist_ok=True)
    write(output / "paired.csv", ("pair", "rows", "order", "mode", "case", "iterations", "count", "ns_per_query"), raw)
    write(output / "peak.csv", ("pair", "rows", "order", "mode", "peak_rss_bytes"), peaks)
    write(output / "reprepare.csv", ("pair", "rows", "case", "reprepares_including_warmup"), reprepares)
    summary = []
    for size in SIZES:
        for case in CASES:
            native = all_values[size, case, "native"]
            for mode in MODES[1:]:
                reference = all_values[size, case, mode]
                ratios = [other / current for current, other in zip(native, reference)]
                summary.append((size, case, mode, pairs, statistics.median(native), statistics.median(reference),
                                statistics.median(ratios), min(ratios), max(ratios)))
    write(output / "summary.csv", ("rows", "case", "reference_mode", "pairs", "native_median_ns",
                                  "reference_median_ns", "paired_median_reference_over_native",
                                  "paired_min_reference_over_native", "paired_max_reference_over_native"), summary)
    (output / "reference-version.txt").write_text(versions.pop() + "\n")
    print(f"Verified {len(raw)} count timing records and {len(peaks)} isolated process peaks.")


def main():
    parser = argparse.ArgumentParser(description="Serial native comparison of bounded filter/count workloads")
    parser.add_argument("binary", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 10), default=9)
    options = parser.parse_args()
    run(options.binary.resolve(), options.output, options.pairs)


if __name__ == "__main__":
    main()
