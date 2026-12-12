# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run the native ordinary indexed codec probe in alternating pairs."""

import argparse
import csv
import io
import json
from pathlib import Path
import re
from statistics import median
import subprocess


def observe(binary, shape):
    command = ["/usr/bin/time", "-l", str(binary), shape]
    result = subprocess.run(command, capture_output=True, check=True, text=True, timeout=60)
    records = list(csv.DictReader(io.StringIO(result.stdout)))
    if len(records) != 13:
        raise ValueError(f"{command}: expected thirteen measurements")
    timings = []
    digests = set()
    for iteration, record in enumerate(records, 1):
        if int(record["iteration"]) != iteration or int(record["encode_ns"]) <= 0:
            raise ValueError(f"{command}: invalid output {record}")
        timings.append(int(record["encode_ns"]))
        digests.add((int(record["bytes"]), int(record["crc"])))
    if len(digests) != 1:
        raise ValueError(f"{command}: inconsistent payload")
    peaks = re.findall(r"^\s*(\d+)\s+maximum resident set size\s*$", result.stderr, re.MULTILINE)
    if len(peaks) != 1 or int(peaks[0]) <= 0:
        raise ValueError(f"{command}: invalid Darwin process peak")
    return {"iterations_ns": timings, "median_ns": median(timings),
            "digest": digests.pop(), "peak_bytes": int(peaks[0])}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    work = parser.parse_args().work.resolve()
    variants = ("before", "after")
    summary = []
    with (work / "paired-encode.jsonl").open("x") as raw:
        for shape in ("small", "text", "native"):
            pairs = []
            for index in range(1, 10):
                order = variants if index % 2 else tuple(reversed(variants))
                pair = {backend: observe(work / backend, shape) for backend in order}
                if pair["before"]["digest"] != pair["after"]["digest"]:
                    raise ValueError(f"{shape}: payload disagreement in pair {index}")
                raw.write(json.dumps({"shape": shape, "pair": index, "order": order,
                                      "verified": True, **pair}) + "\n")
                pairs.append(pair)
            fields = [median(p[backend][metric] for p in pairs)
                      for metric in ("median_ns", "peak_bytes") for backend in variants]
            ratios = [p["after"]["median_ns"] / p["before"]["median_ns"] for p in pairs]
            summary.append((shape, *fields, median(ratios)))
    with (work / "encode-summary.csv").open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("shape", "before_median_ns", "after_median_ns",
                         "before_peak_bytes", "after_peak_bytes", "paired_ratio"))
        writer.writerows(summary)


if __name__ == "__main__":
    main()
