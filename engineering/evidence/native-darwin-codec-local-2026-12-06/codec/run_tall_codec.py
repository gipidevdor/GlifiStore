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
    "base-tall-short": (65_537, 1),
    "base-tall-min": (131_075, 1),
    "base-tall": (524_291, 1),
    "base-short": (2_051, 30),
    "base-wide": (32_771, 30),
    "base-mixed": (32_771, 30),
}
PHASES = ("codec", "file", "storage", "file-modes")
ARMS = ("prior", "prior-parallel", "serial", "parallel")
FILE_MODES = ARMS + ("codec-only", "checksum-only")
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
                "prior_parallel_median",
                "serial_median",
                "parallel_median",
                "median_paired_parallel_over_prior",
                "median_paired_parallel_over_prior_parallel",
                "median_paired_parallel_over_serial",
                "codec_only_median",
                "checksum_only_median",
            ]
        )
        for (shape, phase, metric), samples in observations.items():
            prior, prior_parallel, serial, parallel, *isolated = zip(*samples)
            versus_prior = statistics.median(sample[3] / sample[0] for sample in samples)
            versus_prior_parallel = statistics.median(sample[3] / sample[1] for sample in samples)
            versus_serial = statistics.median(sample[3] / sample[2] for sample in samples)
            isolated_medians = [statistics.median(arm) for arm in isolated] or ["", ""]
            writer.writerow(
                [
                    shape,
                    phase,
                    metric,
                    statistics.median(prior),
                    statistics.median(prior_parallel),
                    statistics.median(serial),
                    statistics.median(parallel),
                    f"{versus_prior:.6f}",
                    f"{versus_prior_parallel:.6f}",
                    f"{versus_serial:.6f}",
                    *isolated_medians,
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
    shapes, phases = args.shape or tuple(SHAPES), args.phase or ("codec", "file")
    if len(set(shapes)) != len(shapes) or len(set(phases)) != len(phases):
        parser.error("select each shape and phase at most once")
    if "file-modes" in phases and "large" not in shapes:
        parser.error("file-modes applies to the large packed fixture")
    workloads = [(shape, phase) for shape in shapes for phase in phases
                 if phase != "file-modes" or shape == "large"]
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
            start = pair % len(workloads)
            for shape, phase in workloads[start:] + workloads[:start]:
                path, extent, fixture_sha256 = fixtures[shape]
                arms = FILE_MODES if phase == "file-modes" else ARMS
                arm_start = pair % len(arms)
                order = arms[arm_start:] + arms[:arm_start]
                operation_phase = "file" if phase == "file-modes" else phase
                paired = {}
                for arm in order:
                    binary = prior if arm in ("prior", "prior-parallel") else candidate
                    if arm == "prior":
                        mode = "serial"
                    elif arm == "prior-parallel":
                        mode = "parallel"
                    else:
                        mode = arm
                    operation = f"{operation_phase}-{mode}"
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
                    observations[shape, phase, metric].append(tuple(paired[arm][metric] for arm in arms))
    write_summary(args.output / "packed-summary.csv", observations)


if __name__ == "__main__":
    run()
