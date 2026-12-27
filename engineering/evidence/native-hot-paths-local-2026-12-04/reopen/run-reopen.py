# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record native decoder and warm file-open comparisons in alternating pairs."""

import argparse
import csv
import io
import json
from pathlib import Path
import re
from statistics import median
import subprocess


def observe(binary, mode, database, shape):
    command = ["/usr/bin/time", "-l", str(binary), mode, str(database), shape]
    observed = subprocess.run(command, capture_output=True, check=True, text=True, timeout=60)
    records = list(csv.DictReader(io.StringIO(observed.stdout)))
    count = 81 if shape == "small" and mode == "codec" else 21
    if len(records) != count:
        raise ValueError(f"{command}: expected {count} measurements")
    timings = []
    for index, row in enumerate(records, 1):
        if int(row["iteration"]) != index or int(row["reopen_ns"]) <= 0:
            raise ValueError(f"{command}: invalid timing {row}")
        timings.append(int(row["reopen_ns"]))
    peaks = re.findall(r"^\s*(\d+)\s+maximum resident set size\s*$", observed.stderr, re.MULTILINE)
    if len(peaks) != 1 or int(peaks[0]) <= 0:
        raise ValueError(f"{command}: invalid Darwin process peak")
    return {"iterations_ns": timings, "median_ns": median(timings), "peak_bytes": int(peaks[0])}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    arguments = parser.parse_args()
    work = arguments.work.resolve()
    backends = ("before", "after")
    fixtures = work / "fixtures"
    fixtures.mkdir(exist_ok=True)
    stats = []
    with (work / "paired-reopen.jsonl").open("x") as raw:
        for shape in ("small", "native", "keyed"):
            database = fixtures / f"{shape}.gsdb"
            for backend in backends:
                subprocess.run([work / backend, "verify", database, shape], check=True, timeout=60)
            for mode in ("codec", "file"):
                pairs = []
                for index in range(1, 10):
                    order = backends if index % 2 else tuple(reversed(backends))
                    pair = {backend: observe(work / backend, mode, database, shape) for backend in order}
                    entry = {"mode": mode, "shape": shape, "pair": index, "order": order,
                             "verified": True, **pair}
                    raw.write(json.dumps(entry) + "\n")
                    pairs.append(pair)
                times = [median(p[backend]["median_ns"] for p in pairs) for backend in backends]
                peaks = [median(p[backend]["peak_bytes"] for p in pairs) for backend in backends]
                ratios = [p["after"]["median_ns"] / p["before"]["median_ns"] for p in pairs]
                stats.append((shape, mode, *times, median(ratios), *peaks))
    with (work / "reopen-summary.csv").open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("shape", "mode", "before_median_ns", "after_median_ns", "paired_ratio",
                         "before_peak_bytes", "after_peak_bytes"))
        writer.writerows(stats)


if __name__ == "__main__":
    main()
