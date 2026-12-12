# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record fresh-process pairs for the extent-changing file update control."""

import argparse
import json
from pathlib import Path
from statistics import median
import subprocess


BACKENDS = ("glifistore", "sqlite")
SHAPES = (1_000, 100_000)
PAIRS = 9


def observe(adapter, scratch, backend, rows, pair, revision, version):
    command = [str(adapter), backend, str(rows), str(scratch)]
    observed = subprocess.run(command, capture_output=True, check=True, text=True)
    configuration, fixture, sample = map(json.loads, observed.stdout.splitlines())
    if (configuration.get("record") != "configuration" or
            configuration.get("configure_revision") != revision or
            configuration.get("build_configuration") != "Release" or
            configuration.get("glifistore_workers") != 1):
        raise RuntimeError(f"unexpected source or runtime configuration: {configuration!r}")
    if fixture != {
            "record": "fixture",
            "mode": "file",
            "rows": rows,
            "workload": "variable_width_point_update",
            "point_key": 1,
            "initial_value": "seed",
            "point_value": "a longer bound text value for the first key",
    }:
        raise RuntimeError(f"unmatched fixture: {fixture!r}")
    if (sample.get("record") != "sample" or sample.get("backend") != backend or
            sample.get("verified") is not True):
        raise RuntimeError(f"invalid sample: {sample!r}")
    for field in ("point_prepare_ns", "point_commit_ns", "point_commit_and_checkpoint_ns",
                  "main_bytes_after_close", "wal_bytes_after_close", "wal_bytes_after_commit"):
        value = sample.get(field)
        if type(value) is not int or value < 0:
            raise RuntimeError(f"invalid {field}: {sample!r}")
    if sample["main_bytes_after_close"] == 0 or sample["wal_bytes_after_close"] != 0:
        raise RuntimeError(f"unexpected final file extents: {sample!r}")

    checkpoint = sample.get("point_checkpoint_ns")
    if backend == "sqlite":
        pragmas = configuration["sqlite_pragmas"]
        if (configuration.get("sqlite_version") != version or
                not configuration.get("performance_configuration_eligible") or
                configuration.get("sqlite_journal_mode") != "wal" or
                (pragmas["synchronous"], pragmas["fullfsync"], pragmas["checkpoint_fullfsync"],
                 pragmas["wal_autocheckpoint"]) != (2, 1, 1, 0)):
            raise RuntimeError(f"ineligible reference settings: {configuration!r}")
        if type(checkpoint) is not int or checkpoint <= 0 or sample["wal_bytes_after_commit"] == 0:
            raise RuntimeError(f"missing reference retirement measurement: {sample!r}")
    elif checkpoint is not None or sample["wal_bytes_after_commit"] != 0:
        raise RuntimeError(f"unexpected GlifiStore retirement interval or extent: {sample!r}")
    if sample["point_commit_and_checkpoint_ns"] != sample["point_commit_ns"] + (checkpoint or 0):
        raise RuntimeError(f"inconsistent retirement timing: {sample!r}")
    if any(scratch.iterdir()):
        raise RuntimeError(f"benchmark left entries in {scratch}")

    # The stock printer reports all effective settings. Replace the three
    # workload fields it supplies for the stock fixed-width fixture.
    configuration.update(
        workload=fixture["workload"],
        point_value=fixture["point_value"],
        data_generator="consecutive keys; identical seed TEXT in all rows",
    )
    sample["point_total_ns"] = sample["point_prepare_ns"] + sample["point_commit_and_checkpoint_ns"]
    return {
        "pair": pair, "fixture": fixture, "argv": command,
        "sample": sample, "configuration": configuration,
    }


def summarize(records):
    fields = ("point_prepare_ns", "point_commit_ns", "point_checkpoint_ns",
              "point_commit_and_checkpoint_ns", "point_total_ns",
              "main_bytes_after_close", "wal_bytes_after_commit")
    summary = {}
    for rows in SHAPES:
        suite = {}
        for backend in BACKENDS:
            group = [record["sample"] for record in records
                     if record["fixture"]["rows"] == rows and record["sample"]["backend"] == backend]
            if len(group) != PAIRS:
                raise RuntimeError(f"incomplete population for {backend}, {rows}")
            metrics = {}
            for field in fields:
                observations = [sample[field] for sample in group if sample[field] is not None]
                metrics[field] = (
                    {"min": min(observations), "median": median(observations), "max": max(observations)}
                    if observations else None
                )
            suite[backend] = {"n": len(group), **metrics}
        summary[f"file-{rows}"] = suite
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("adapter", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--revision", required=True)
    parser.add_argument("--version", required=True)
    args = parser.parse_args()
    adapter = args.adapter.resolve(strict=True)
    scratch = args.scratch.resolve(strict=True)
    evidence = args.evidence.resolve(strict=True)
    if not adapter.is_file() or not evidence.is_dir() or not scratch.is_dir() or any(scratch.iterdir()):
        parser.error("expected a built adapter, an empty scratch directory and an evidence directory")
    output = evidence / "raw" / "variable-width-paired.jsonl"
    summary_path = evidence / "variable-width-summary.json"
    if output.exists() or summary_path.exists():
        parser.error("variable-width evidence already exists")

    records = []
    for rows in SHAPES:
        for pair in range(1, PAIRS + 1):
            order = BACKENDS if pair % 2 else tuple(reversed(BACKENDS))
            for backend in order:
                records.append(observe(adapter, scratch, backend, rows, pair, args.revision, args.version))
        print(f"variable-width-file-{rows}: {PAIRS} pairs verified", flush=True)

    summary = summarize(records)
    output.parent.mkdir(exist_ok=True)
    with output.open("x", encoding="utf-8") as stream:
        for record in records:
            print(json.dumps(record), file=stream)
    with summary_path.open("x", encoding="utf-8") as stream:
        print(json.dumps(summary, indent=2), file=stream)


if __name__ == "__main__":
    main()
