#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Pair native cardinality probes with exactly matched shapes and inputs."""

import argparse
import csv
import json
from pathlib import Path
from statistics import median
import subprocess


CASES = {
    "balanced": (65_536, 65_536, 65_536, 4),
    "left-heavy": (262_144, 2_048, 2_048, 4),
    "skewed": (65_536, 32_768, 65_536, 4),
    "serial": (65_536, 65_536, 65_536, 1),
    "small": (32, 32, 32, 4),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 21), default=7)
    args = parser.parse_args()
    args.output.mkdir()
    arms = ("prior", "candidate")
    binaries = (args.prior.resolve(), args.candidate.resolve())
    metrics = ("wall_ns", "peak_after")
    observed = {}
    with (args.output / "parallel-join-raw.jsonl").open("w") as raw:
        for pair in range(args.pairs):
            order = (0, 1) if pair % 2 == 0 else (1, 0)
            for case, expected in CASES.items():
                for arm in order:
                    result = json.loads(subprocess.run(
                        [binaries[arm], case], capture_output=True, check=True, text=True, timeout=120
                    ).stdout)
                    assert tuple(result[key] for key in ("left", "right", "count", "workers")) == expected
                    assert len(result["samples_ns"]) == 9 and min(result["samples_ns"]) > 0
                    assert result["peak_after"] >= result["peak_before"] > 0
                    result["wall_ns"] = median(result["samples_ns"])
                    observed[case, pair, arm] = result
                    print(json.dumps({"case": case, "pair": pair + 1, "version": arms[arm], **result},
                                     sort_keys=True), file=raw, flush=True)
    with (args.output / "parallel-join-summary.csv").open("w", newline="") as summary:
        output = csv.writer(summary, lineterminator="\n")
        output.writerow(("case", "metric", "prior_median", "candidate_median", "median_paired_ratio"))
        for case in CASES:
            for metric in metrics:
                before, after = ([observed[case, row, arm][metric] for row in range(args.pairs)] for arm in (0, 1))
                ratios = [b / a for a, b in zip(before, after)]
                output.writerow((case, metric, median(before), median(after), f"{median(ratios):.6f}"))


if __name__ == "__main__":
    main()
