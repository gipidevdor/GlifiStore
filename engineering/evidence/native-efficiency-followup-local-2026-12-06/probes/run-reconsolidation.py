#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect alternating fresh-process reconsolidation pairs."""

import argparse
import csv
import subprocess
import sys
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    binaries = {"baseline": args.baseline.resolve(), "candidate": args.candidate.resolve()}
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(("base_rows", "workers", "pair", "variant", "consolidation_ns"))
    for rows in (1024, 512000):
        for workers in (1, 4):
            for pair in range(1, 10):
                order = ("baseline", "candidate")
                if pair % 2 == 0:
                    order = tuple(reversed(order))
                for variant in order:
                    output = subprocess.check_output(
                        (binaries[variant], str(rows), str(workers)), text=True, timeout=30
                    )
                    duration = int(output)
                    if duration <= 0:
                        raise ValueError("invalid measured duration")
                    writer.writerow((rows, workers, pair, variant, duration))


if __name__ == "__main__":
    main()
