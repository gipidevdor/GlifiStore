#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare native composite catalog codecs using the same canonical fixture in both arms."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

SHAPES = (
    "ordered-native",
    "runs-native",
    "random-native",
    "ordered-boxed",
    "runs-boxed",
    "random-boxed",
)
OPERATIONS = ("encode", "decode")
METRICS = (
    "first_ns",
    "warm_median_ns",
    "rss_before_bytes",
    "first_peak_bytes",
    "peak_bytes",
)


def run_command(binary, shape, operation, fixture):
    result = subprocess.run(
        [binary, shape, operation, fixture], capture_output=True, text=True, timeout=120
    )
    if result.returncode:
        raise RuntimeError(f"{binary} {shape} {operation} failed: {result.stderr.strip()}")
    return result.stdout.strip()


def fingerprint(payload):
    checksum = 0xCBF29CE484222325
    unsigned_mask = (1 << 64) - 1
    for byte in payload:
        checksum = ((checksum ^ byte) * 0x100000001B3) & unsigned_mask
    return checksum


def read_observation(line, fixture_bytes, identity):
    rows, extent, encoded_digest, start, first_peak, peak, first, *warm = line.split(",")
    rows, extent = int(rows), int(extent)
    start, first_peak, peak, first = (int(value) for value in (start, first_peak, peak, first))
    warm = [int(value) for value in warm]
    if (
        rows != 32_768
        or extent != fixture_bytes
        or int(encoded_digest, 16) != identity
        or min(start, first_peak, peak, first, *warm) <= 0
        or len(warm) != 7
        or first_peak > peak
    ):
        raise RuntimeError(f"mismatched fixture or observation: {line}")
    return {
        "rows": rows,
        "fixture_bytes": extent,
        "fixture_digest": f"{identity:016x}",
        "rss_before_bytes": start,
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
                "operation",
                "metric",
                "prior_median",
                "candidate_median",
                "median_paired_candidate_over_prior",
            ]
        )
        for (shape, operation, metric), pairs in observations.items():
            prior, candidate = zip(*pairs)
            ratio = statistics.median(after / before for before, after in pairs)
            writer.writerow(
                [
                    shape,
                    operation,
                    metric,
                    statistics.median(prior),
                    statistics.median(candidate),
                    f"{ratio:.6f}",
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
    parser.add_argument("--operation", action="append", choices=OPERATIONS)
    args = parser.parse_args()
    binaries = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    shapes, operations = args.shape or SHAPES, args.operation or OPERATIONS
    if len(set(shapes)) != len(shapes) or len(set(operations)) != len(operations):
        parser.error("select each shape or operation at most once")
    workloads = [(shape, operation) for shape in shapes for operation in operations]
    args.output.mkdir()
    observations = {(shape, operation, metric): [] for shape, operation in workloads for metric in METRICS}
    with (args.output / "codec-executables.sha256").open("w", encoding="utf-8") as file:
        for version, binary in binaries.items():
            print(hashlib.sha256(binary.read_bytes()).hexdigest(), version, file=file)
    with tempfile.TemporaryDirectory(prefix="composite-codec-", dir=args.scratch) as temporary, (
        args.output / "codec-raw.jsonl"
    ).open("w", encoding="utf-8") as raw:
        fixtures = {}
        for shape in shapes:
            path = Path(temporary) / f"{shape}.catalog"
            run_command(binaries["prior"], shape, "fixture", path)
            payload = path.read_bytes()
            fixtures[shape] = (path, len(payload), fingerprint(payload), hashlib.sha256(payload).hexdigest())
        for pair in range(args.pairs):
            arm_order = ("prior", "candidate") if pair % 2 == 0 else ("candidate", "prior")
            start = pair % len(workloads)
            for shape, operation in workloads[start:] + workloads[:start]:
                path, fixture_bytes, identity, fixture_sha256 = fixtures[shape]
                paired = {}
                for version in arm_order:
                    line = run_command(binaries[version], shape, operation, path)
                    measured = read_observation(line, fixture_bytes, identity)
                    paired[version] = measured
                    record = {
                        "shape": shape,
                        "operation": operation,
                        "version": version,
                        "pair": pair + 1,
                        "fixture_sha256": fixture_sha256,
                        **measured,
                    }
                    print(json.dumps(record, sort_keys=True), file=raw, flush=True)
                for metric in METRICS:
                    observations[shape, operation, metric].append(
                        (paired["prior"][metric], paired["candidate"][metric])
                    )
    write_summary(args.output / "codec-summary.csv", observations)


if __name__ == "__main__":
    run()
