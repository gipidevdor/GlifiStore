#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record native catalog decoding observations from fresh paired processes."""

from collections import defaultdict
import csv
import hashlib
from pathlib import Path
import statistics
import subprocess
import sys


def main():
    before, after, output = (Path(arg).resolve() for arg in sys.argv[1:])
    variants = {"prior": before, "candidate": after}
    cases = ("wide", "narrow", "small", "late_malformed")
    output.mkdir()
    with (output / "decode-executables.sha256").open("w") as manifest:
        for version, binary in variants.items():
            print(hashlib.sha256(binary.read_bytes()).hexdigest(), version, file=manifest)
    samples = defaultdict(dict)
    extents = {}
    with (output / "decode-raw.csv").open("w", newline="") as raw:
        writer = csv.writer(raw, lineterminator="\n")
        writer.writerow(["case", "pair", "version", "payload_bytes", "peak_bytes",
                         *(f"decode_ns_{i + 1}" for i in range(13))])
        for pair in range(7):
            order = tuple(variants) if pair % 2 == 0 else tuple(reversed(variants))
            for case in cases:
                for name in order:
                    binary = variants[name]
                    result = subprocess.run([binary, case], check=True, capture_output=True,
                                            text=True, timeout=90)
                    size, peak, *times = map(int, result.stdout.strip().split(","))
                    assert size > 0 and peak > 0 and len(times) == 13 and min(times) > 0
                    assert extents.setdefault(case, size) == size
                    writer.writerow([case, pair + 1, name, size, peak, *times])
                    samples[case, pair][name] = (statistics.median(times), peak)
    with (output / "decode-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(["case", "metric", "prior_median", "candidate_median", "median_paired_ratio"])
        for case in cases:
            for column, metric in enumerate(("decode_ns", "peak_bytes")):
                prior, candidate = [list(samples[case, pair][name][column] for pair in range(7))
                                    for name in variants]
                ratio = statistics.median(second / first for first, second in zip(prior, candidate))
                writer.writerow([case, metric, statistics.median(prior),
                                 statistics.median(candidate), f"{ratio:.6f}"])


if __name__ == "__main__":
    main()
