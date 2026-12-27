# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

import csv
import json
from pathlib import Path
from statistics import median
from subprocess import run

workloads = ["aligned_sparse", "aligned_dense", "unaligned_tail", "unaligned_short"]
observations = []
for pair in range(5):
    modes = ("scalar", "neon") if pair % 2 == 0 else ("neon", "scalar")
    for workload in workloads:
        for mode in modes:
            output = run(["./kernel", mode, workload], check=True, capture_output=True, text=True).stdout
            returned_mode, returned_workload, calls, *samples = output.strip().split("\t")
            assert mode == returned_mode and workload == returned_workload and samples
            observations.append(
                {
                    "pair": pair,
                    "mode": mode,
                    "workload": workload,
                    "calls_per_sample": int(calls),
                    "samples_ns": [int(sample) for sample in samples],
                }
            )

with Path("kernel-raw.jsonl").open("w") as stream:
    for observation in observations:
        stream.write(json.dumps(observation) + "\n")
with Path("kernel-summary.csv").open("w", newline="") as stream:
    writer = csv.writer(stream)
    writer.writerow(["workload", "scalar_ns_per_mask", "neon_ns_per_mask", "paired_speedup"])
    for workload in workloads:
        warm = {
            mode: [
                median(row["samples_ns"]) / row["calls_per_sample"]
                for row in observations
                if row["workload"] == workload and row["mode"] == mode
            ]
            for mode in ("scalar", "neon")
        }
        assert len(warm["scalar"]) == len(warm["neon"]) == 5
        writer.writerow(
            [
                workload,
                f'{median(warm["scalar"]):.3f}',
                f'{median(warm["neon"]):.3f}',
                f'{median(a / b for a, b in zip(warm["scalar"], warm["neon"])):.3f}',
            ]
        )
