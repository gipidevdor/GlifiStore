#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Pair fresh Release runs of the packed-byte split benchmark."""

import argparse
import csv
from fractions import Fraction
from pathlib import Path
from statistics import median
import subprocess


CASES = {(kind, size) for kind in ("branch", "leaf") for size in (4096, 16384)}
FIELDS = ("kind", "page_bytes", "entries", "calls", "batch_ns", "boundary", "left_digest", "right_digest")
STABLE = ("entries", "calls", "boundary", "left_digest", "right_digest")


def observe(binary):
    run = subprocess.run([str(binary)], capture_output=True, text=True, check=True, timeout=30)
    reader = csv.DictReader(run.stdout.splitlines())
    if tuple(reader.fieldnames or ()) != FIELDS:
        raise ValueError(f"{binary.name} returned unexpected measurement columns")
    results = {}
    for row in reader:
        key = (row["kind"], int(row["page_bytes"]))
        if key in results or key not in CASES or int(row["batch_ns"]) <= 0:
            raise ValueError(f"{binary.name} returned invalid observation {key}")
        results[key] = row
    if set(results) != CASES:
        raise ValueError(f"{binary.name} did not verify every workload")
    return results


def write_csv(path, fields, records):
    with path.open("x", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=fields, lineterminator="\n")
        writer.writeheader()
        writer.writerows(records)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("raw", type=Path)
    parser.add_argument("summary", type=Path)
    args = parser.parse_args()
    binaries = {"prior": args.prior.resolve(), "current": args.current.resolve()}
    raw = []
    ratios = {key: [] for key in CASES}
    samples = {key: {"prior": [], "current": []} for key in CASES}
    for pair in range(1, 8):
        arms = ("prior", "current") if pair % 2 else ("current", "prior")
        results = {arm: observe(binaries[arm]) for arm in arms}
        for key in sorted(CASES):
            prior, current = (results[arm][key] for arm in ("prior", "current"))
            if any(prior[field] != current[field] for field in STABLE):
                raise ValueError(f"prior and current disagree on the split oracle for {key}")
            for arm in arms:
                row = results[arm][key]
                samples[key][arm].append(Fraction(int(row["batch_ns"]), int(row["calls"])))
                raw.append(dict(pair=pair, first=arms[0], arm=arm, **row))
            ratios[key].append(samples[key]["current"][-1] / samples[key]["prior"][-1])
    summary = []
    for key in sorted(CASES):
        summary.append(dict(
            kind=key[0], page_bytes=key[1],
            prior_ns=f"{float(median(samples[key]['prior'])):.3f}",
            current_ns=f"{float(median(samples[key]['current'])):.3f}",
            paired_ratio=f"{float(median(ratios[key])):.6f}",
        ))
    write_csv(args.raw, ("pair", "first", "arm", *FIELDS), raw)
    write_csv(args.summary, ("kind", "page_bytes", "prior_ns", "current_ns", "paired_ratio"), summary)


if __name__ == "__main__":
    main()
