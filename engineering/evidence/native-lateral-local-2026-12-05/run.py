# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

import csv
import json
from pathlib import Path
import re
from statistics import median
from subprocess import run

workloads = [
    "packed_simd_sparse",
    "packed_simd_missing",
    "packed_sparse",
    "packed_dense",
    "packed_missing",
    "packed_tail",
    "packed_below_threshold",
    "packed_at_threshold",
    "packed_short",
    "empty_left",
    "empty_right",
    "wide_fallback",
    "nullable_fallback",
    "fragmented_fallback",
    "primary_key_control",
]
simd_shapes = {"packed_simd_sparse", "packed_simd_missing", "packed_tail", "packed_at_threshold"}
observations = []
for pair in range(5):
    versions = ("prior", "candidate") if pair % 2 == 0 else ("candidate", "prior")
    offset = pair % len(workloads)
    for workload in workloads[offset:] + workloads[:offset]:
        order = versions if workload not in simd_shapes else (
            ("prior", "candidate", "packed-scalar") if pair % 2 == 0
            else ("packed-scalar", "candidate", "prior")
        )
        for version in order:
            completed = run(
                ["/usr/bin/time", "-l", f"./probe-{version}", workload],
                check=True,
                capture_output=True,
                text=True,
            )
            peak = re.search(r"^\s*(\d+)\s+maximum resident set size$", completed.stderr, re.MULTILINE)
            assert peak
            returned_workload, rows, setup, cold, *samples = completed.stdout.strip().split("\t")
            assert returned_workload == workload and samples
            observations.append(
                {
                    "pair": pair,
                    "version": version,
                    "workload": workload,
                    "rows": int(rows),
                    "setup_ns": int(setup),
                    "cold_ns": int(cold),
                    "warm_samples_ns": [int(sample) for sample in samples],
                    "process_peak_rss_bytes": int(peak.group(1)),
                }
            )

with Path("raw.jsonl").open("w") as stream:
    for observation in observations:
        stream.write(json.dumps(observation) + "\n")
with Path("summary.csv").open("w", newline="") as stream:
    fields = [
        "workload",
        "rows",
        "prior_setup_us",
        "candidate_setup_us",
        "prior_cold_us",
        "candidate_cold_us",
        "prior_warm_us",
        "candidate_warm_us",
        "paired_warm_speedup",
        "packed_scalar_warm_us",
        "paired_neon_speedup",
        "prior_rss_mib",
        "candidate_rss_mib",
    ]
    writer = csv.DictWriter(stream, fieldnames=fields)
    writer.writeheader()
    for workload in workloads:
        by_version = {
            version: [
                row for row in observations if row["workload"] == workload and row["version"] == version
            ]
            for version in ("prior", "candidate")
        }
        records = [row for record in by_version.values() for row in record]
        assert len({row["rows"] for row in records}) == 1
        summary = {"workload": workload, "rows": records[0]["rows"]}
        warm = {}
        for version, record in by_version.items():
            assert len(record) == 5
            summary[f"{version}_setup_us"] = f'{median(row["setup_ns"] for row in record) / 1000:.3f}'
            summary[f"{version}_cold_us"] = f'{median(row["cold_ns"] for row in record) / 1000:.3f}'
            summary[f"{version}_rss_mib"] = f'{median(row["process_peak_rss_bytes"] for row in record) / 1024**2:.3f}'
            warm[version] = [median(row["warm_samples_ns"]) for row in record]
            summary[f"{version}_warm_us"] = f"{median(warm[version]) / 1000:.3f}"
        summary["paired_warm_speedup"] = f'{median(a / b for a, b in zip(warm["prior"], warm["candidate"])):.3f}'
        if workload in simd_shapes:
            scalar = [
                median(row["warm_samples_ns"])
                for row in observations
                if row["workload"] == workload and row["version"] == "packed-scalar"
            ]
            assert len(scalar) == 5
            summary["packed_scalar_warm_us"] = f"{median(scalar) / 1000:.3f}"
            summary["paired_neon_speedup"] = f'{median(a / b for a, b in zip(scalar, warm["candidate"])):.3f}'
        writer.writerow(summary)
