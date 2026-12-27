#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

import argparse
from collections import defaultdict
import csv
import json
import os
from pathlib import Path
from statistics import median
import subprocess
from tempfile import TemporaryDirectory

BLOCKS = 6
SAMPLES = 3
PAGES = (4096, 16384)
ROWS = (1000, 100000)
METRICS = {
    "bulk": ("bulk_insert_ns", "aggregate_ns", "main_bytes_after_close"),
    "point-update": (
        "point_prepare_ns",
        "point_commit_ns",
        "point_checkpoint_ns",
        "point_commit_and_checkpoint_ns",
        "total_update_ns",
        "wal_bytes_after_commit",
        "main_bytes_after_close",
    ),
}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def observe(args, scratch, page_bytes, row_count, workload):
    command = [
        str(args.binary),
        "--mode",
        "file",
        "--rows",
        str(row_count),
        "--samples",
        str(SAMPLES),
        "--directory",
        str(scratch),
    ]
    if workload == "point-update":
        command.extend(("--workload", workload))
    result = subprocess.run(
        command,
        env=dict(os.environ, GLIFISTORE_AUDIT_REFERENCE_PAGE_BYTES=str(page_bytes)),
        capture_output=True,
        text=True,
        timeout=120,
    )
    require(result.returncode == 0 and not result.stderr, result.stderr)
    config, *records = map(json.loads, result.stdout.splitlines())
    require(
        (config["record"], config["format_version"], config["mode"], config["rows"], config["samples"])
        == ("configuration", 1, "file", row_count, SAMPLES),
        f"unexpected comparator fixture: {config}",
    )
    require(
        config["configure_revision"] == args.revision
        and config["configure_dirty_state"] == "false"
        and config["build_configuration"] == "Release"
        and config["performance_configuration_eligible"]
        and not config["instrumented"]
        and config["sqlite_version"] == config["sqlite_header_version"] == args.reference_version,
        f"unexpected comparator build: {config}",
    )
    pragmas = config["sqlite_pragmas"]
    require(
        config["sqlite_journal_mode"] == "wal"
        and config["glifistore_workers"] == 1
        and config["batch_rows"] == 128
        and (pragmas["synchronous"], pragmas["fullfsync"], pragmas["checkpoint_fullfsync"],
             pragmas["wal_autocheckpoint"], pragmas["page_size"]) == (2, 1, 1, 0, page_bytes)
        and pragmas["cache_size"] < 0,
        f"unexpected durable settings: {config}",
    )
    if workload == "point-update":
        require(
            config["workload"] == "point_update"
            and config["point_key"] == 1
            and config["point_value"] == -496
            and config["point_prepare_includes_begin"]
            and config["file_glifistore_point_commit_includes_retirement"]
            and config["file_sqlite_point_checkpoint_timed_separately"],
            f"unexpected point-update timing boundaries: {config}",
        )
    else:
        require(config["file_insert_includes_sqlite_truncate_checkpoint"], "checkpoint missing from bulk")

    samples = [item for item in records if item["record"] == "sample"]
    require(
        [(item["sample"], item["backend"]) for item in samples]
        == [(slot, name) for slot in range(1, SAMPLES + 1) for name in ("glifistore", "sqlite")],
        "unexpected sample groups",
    )
    values = defaultdict(list)
    for sample in samples:
        require(
            sample["verified"] and sample["wal_bytes_after_close"] == 0 and sample["main_bytes_after_close"] > 0,
            f"unverified or unretired trial: {sample}",
        )
        name = sample["backend"]
        if workload == "point-update":
            is_reference = name == "sqlite"
            require(
                (sample["point_checkpoint_ns"] is not None) == is_reference
                and (sample["wal_bytes_after_commit"] > 0) == is_reference,
                f"unexpected checkpoint scope: {sample}",
            )
            require(
                sample["point_commit_and_checkpoint_ns"]
                == sample["point_commit_ns"] + (sample["point_checkpoint_ns"] or 0),
                f"incorrect retirement-inclusive latency: {sample}",
            )
            sample["total_update_ns"] = sample["point_prepare_ns"] + sample["point_commit_and_checkpoint_ns"]
        for metric in METRICS[workload]:
            value = sample[metric]
            if value is not None:
                require(type(value) is int and value >= 0, f"invalid {metric}: {sample}")
                values[name, metric].append(value)
    require(not any(scratch.iterdir()), "owned trial files remain")
    comparable = dict(config)
    comparable["sqlite_pragmas"] = {key: value for key, value in pragmas.items() if key != "page_size"}
    return comparable, values, {
        "command": command,
        "reference_page_bytes": page_bytes,
        "configuration": config,
        "records": records,
    }


def main():
    parser = argparse.ArgumentParser(description="Run serial, matched reference page-size trials.")
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--scratch", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--revision", required=True)
    parser.add_argument("--reference-version", default="3.54.1")
    args = parser.parse_args()
    args.binary = args.binary.resolve(strict=True)
    args.scratch = args.scratch.resolve(strict=True)
    args.output = args.output.resolve()
    require(args.binary.is_file() and args.scratch.is_dir() and args.scratch != args.output,
            "expected one binary and separate trial and results directories")
    args.output.mkdir()

    with (
        TemporaryDirectory(prefix="reference-pages-", dir=args.scratch) as root,
        (args.output / "page-size-raw.jsonl").open("x", encoding="utf-8") as raw,
        (args.output / "page-size-summary.csv").open("x", encoding="utf-8", newline="") as output,
    ):
        scratch = Path(root)
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("rows", "workload", "backend", "metric", "page_bytes", "samples", "min",
                         "median", "max", "paired_4k_over_16k_median"))
        for row_count in ROWS:
            for workload in METRICS:
                cohort = defaultdict(list)
                expected_config = None
                for block in range(BLOCKS):
                    page_order = PAGES if block % 2 == 0 else PAGES[::-1]
                    for page_bytes in page_order:
                        config, values, observation = observe(args, scratch, page_bytes, row_count, workload)
                        if expected_config is None:
                            expected_config = config
                        require(config == expected_config, f"non-page configuration differs: {config}")
                        for key, samples in values.items():
                            cohort[(page_bytes, *key)].extend(samples)
                        observation.update(rows=row_count, workload=workload, block=block + 1, page_order=page_order)
                        raw.write(json.dumps(observation) + "\n")
                for (page_bytes, backend, metric), samples in sorted(cohort.items()):
                    baseline = cohort[4096, backend, metric]
                    wider = cohort[16384, backend, metric]
                    require(len(baseline) == len(wider) == BLOCKS * SAMPLES, "incomplete page-size pairing")
                    ratios = [small / large for small, large in zip(baseline, wider) if large > 0]
                    writer.writerow((row_count, workload, backend, metric, page_bytes, len(samples),
                                     min(samples), median(samples), max(samples), median(ratios) if ratios else ""))
                print(f"{row_count} rows, {workload}: {BLOCKS * SAMPLES} verified pairs per page size", flush=True)


if __name__ == "__main__":
    main()
