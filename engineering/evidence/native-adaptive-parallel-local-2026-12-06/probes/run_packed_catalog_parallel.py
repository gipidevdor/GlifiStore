#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare tagged BIGINT decoding and public file reopen with matched worker controls."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

SHAPES = {
    "short": (2_051, 30),
    "narrow": (131_075, 2),
    "boundary": (16_385, 8),
    "medium": (32_771, 16),
    "wide": (65_539, 30),
    "large": (131_075, 48),
}
PHASES = ("codec", "file")
ARMS = ("prior", "serial", "parallel")
METRICS = (
    "first_ns",
    "warm_median_ns",
    "rss_before_bytes",
    "first_peak_bytes",
    "peak_bytes",
)


def run_command(binary, shape, operation, fixture):
    result = subprocess.run(
        [binary, shape, operation, fixture], capture_output=True, text=True, timeout=180
    )
    if result.returncode:
        raise RuntimeError(f"{shape} {operation} failed in {binary}: {result.stderr.strip()}")
    return result.stdout.strip()


def observe(line, shape, extent):
    rows, columns, codec_bytes, resident, first_peak, peak, first, *warm = [
        int(value) for value in line.split(",")
    ]
    if (
        (rows, columns) != SHAPES[shape]
        or codec_bytes != extent
        or len(warm) != 5
        or min(resident, first_peak, peak, first, *warm) <= 0
        or first_peak > peak
    ):
        raise RuntimeError(f"mismatched fixture or observation: {line}")
    return {
        "rows": rows,
        "columns": columns,
        "codec_bytes": codec_bytes,
        "rss_before_bytes": resident,
        "first_peak_bytes": first_peak,
        "peak_bytes": peak,
        "first_ns": first,
        "warm_samples_ns": warm,
        "warm_median_ns": statistics.median(warm),
    }


def write_summary(destination, observations):
    with destination.open("w", newline="", encoding="utf-8") as file:
        writer = csv.writer(file, lineterminator="\n")
        writer.writerow(
            [
                "shape",
                "phase",
                "metric",
                "prior_median",
                "serial_median",
                "parallel_median",
                "median_paired_parallel_over_prior",
                "median_paired_parallel_over_serial",
            ]
        )
        for (shape, phase, metric), samples in observations.items():
            prior, serial, parallel = zip(*samples)
            versus_prior = statistics.median(fast / baseline for baseline, _, fast in samples)
            versus_serial = statistics.median(fast / control for _, control, fast in samples)
            writer.writerow(
                [
                    shape,
                    phase,
                    metric,
                    statistics.median(prior),
                    statistics.median(serial),
                    statistics.median(parallel),
                    f"{versus_prior:.6f}",
                    f"{versus_serial:.6f}",
                ]
            )


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--scratch", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 21), default=5)
    parser.add_argument("--shape", action="append", choices=SHAPES)
    parser.add_argument("--phase", action="append", choices=PHASES)
    args = parser.parse_args()
    prior, candidate = args.prior.resolve(), args.candidate.resolve()
    shapes, phases = args.shape or tuple(SHAPES), args.phase or PHASES
    if len(set(shapes)) != len(shapes) or len(set(phases)) != len(phases):
        parser.error("select each shape and phase at most once")
    workloads = [(shape, phase) for shape in shapes for phase in phases]
    args.output.mkdir()
    observations = {(shape, phase, metric): [] for shape, phase in workloads for metric in METRICS}
    with (args.output / "packed-executables.sha256").open("w", encoding="utf-8") as file:
        for version, binary in (("prior", prior), ("candidate", candidate)):
            print(hashlib.sha256(binary.read_bytes()).hexdigest(), version, file=file)
    with tempfile.TemporaryDirectory(prefix="packed-catalog-", dir=args.scratch) as temporary, (
        args.output / "packed-raw.jsonl"
    ).open("w", encoding="utf-8") as raw:
        fixtures = {}
        for shape in shapes:
            path = Path(temporary) / f"{shape}.catalog"
            run_command(prior, shape, "fixture", path)
            fixtures[shape] = (
                path,
                path.stat().st_size,
                hashlib.sha256(path.read_bytes()).hexdigest(),
            )
        for pair in range(args.pairs):
            arm_start = pair % len(ARMS)
            order = ARMS[arm_start:] + ARMS[:arm_start]
            start = pair % len(workloads)
            for shape, phase in workloads[start:] + workloads[:start]:
                path, extent, fixture_sha256 = fixtures[shape]
                paired = {}
                for arm in order:
                    binary = prior if arm == "prior" else candidate
                    operation = f"{phase}-{'parallel' if arm == 'parallel' else 'serial'}"
                    measured = observe(run_command(binary, shape, operation, path), shape, extent)
                    paired[arm] = measured
                    record = {
                        "arm": arm,
                        "shape": shape,
                        "phase": phase,
                        "pair": pair + 1,
                        "fixture_sha256": fixture_sha256,
                        **measured,
                    }
                    print(json.dumps(record, sort_keys=True), file=raw, flush=True)
                for metric in METRICS:
                    observations[shape, phase, metric].append(tuple(paired[arm][metric] for arm in ARMS))
    write_summary(args.output / "packed-summary.csv", observations)


if __name__ == "__main__":
    run()
