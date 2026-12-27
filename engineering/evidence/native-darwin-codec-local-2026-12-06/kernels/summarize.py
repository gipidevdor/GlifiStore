#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Write medians of ordered prior/candidate kernel pairs."""

import argparse
import csv
from collections import defaultdict
from pathlib import Path
from statistics import median


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("summary", type=Path)
    args = parser.parse_args()
    pairs = defaultdict(dict)
    samples = defaultdict(list)
    with args.raw.open(encoding="utf-8") as source:
        reader = csv.DictReader(source)
        first, second = reader.fieldnames[:2]
        sequence = "repeat" if first == "size" else "pair"
        for row in reader:
            key = row[first], row[second], row[sequence]
            arm = int(row["variant"])
            assert arm not in pairs[key]
            pairs[key][arm] = float(row["ns"])
    for (first_value, second_value, _), pair in pairs.items():
        assert set(pair) == {0, 1}
        prior, candidate = pair[0], pair[1]
        samples[first_value, second_value].append((prior, candidate, candidate / prior))
    with args.summary.open("w", encoding="utf-8", newline="") as destination:
        writer = csv.writer(destination, lineterminator="\n")
        writer.writerow((first, second, "pairs", "prior_ns", "candidate_ns", "paired_ratio"))
        for shape, observations in samples.items():
            values = [f"{median(column):.6f}" for column in zip(*observations)]
            writer.writerow((*shape, len(observations), *values))


if __name__ == "__main__":
    main()
