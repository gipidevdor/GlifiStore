# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure checked bulk and aggregate samples in isolated native processes."""

import argparse
import json
from pathlib import Path
import re
import subprocess
from statistics import median


PEAK_RSS = re.compile(r"^\s*(\d+)\s+maximum resident set size\s*$", re.MULTILINE)


def observe(adapter, scratch, backend, mode, rows, pair, revision, version):
    command = [
        "/usr/bin/time", "-l", str(adapter), backend,
        "--mode", mode, "--rows", str(rows), "--samples", "1",
    ]
    if mode == "file":
        command.extend(("--directory", str(scratch)))
    observed = subprocess.run(command, capture_output=True, check=True, text=True)
    matches = PEAK_RSS.findall(observed.stderr)
    if len(matches) != 1 or int(matches[0]) <= 0:
        raise RuntimeError(f"invalid Darwin peak RSS for {backend}, {mode}, {rows}, pair {pair}")
    configuration, sample = map(json.loads, observed.stdout.splitlines())
    if configuration.get("record") != "configuration" or configuration.get("configure_revision") != revision:
        raise RuntimeError(f"incorrect source identity for {backend}, {mode}, {rows}, pair {pair}")
    if configuration.get("build_configuration") != "Release" or configuration.get("glifistore_workers") != 1:
        raise RuntimeError(f"unexpected runtime configuration for {backend}, {mode}, {rows}, pair {pair}")
    if backend == "sqlite":
        if configuration.get("sqlite_version") != version or not configuration.get("performance_configuration_eligible"):
            raise RuntimeError(f"ineligible reference runtime for {mode}, {rows}, pair {pair}")
        if mode == "file":
            flags = configuration["sqlite_pragmas"]
            if configuration.get("sqlite_journal_mode") != "wal" or (
                    flags["synchronous"], flags["fullfsync"], flags["checkpoint_fullfsync"],
                    flags["wal_autocheckpoint"]) != (2, 1, 1, 0):
                raise RuntimeError(f"unexpected file synchronization settings: {flags!r}")
    if (sample.get("record") != "sample" or sample.get("backend") != backend
            or sample.get("verified") is not True):
        raise RuntimeError(f"unverified {backend} process for {mode}, {rows}, pair {pair}: {sample!r}")
    for field in ("bulk_insert_ns", "aggregate_ns", "main_bytes_after_close", "wal_bytes_after_close"):
        value = sample.get(field)
        if type(value) is not int or value < 0:
            raise RuntimeError(f"invalid {field} in verified bulk sample: {sample!r}")
    if sample["wal_bytes_after_close"] != 0 or bool(sample["main_bytes_after_close"]) != (mode == "file"):
        raise RuntimeError(f"unexpected final storage extent: {sample!r}")
    if any(scratch.iterdir()):
        raise RuntimeError(f"benchmark left entries in {scratch}")
    return {
        "workload": "bulk_aggregate",
        "rows": rows,
        "mode": mode,
        "pair": pair,
        "peak_rss_bytes": int(matches[0]),
        "sample": sample,
        "configuration": configuration,
        "time_l": observed.stderr,
        "argv": command,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("adapter", type=Path, help="built single-backend adapter")
    parser.add_argument("scratch", type=Path, help="existing empty benchmark scratch directory")
    parser.add_argument("evidence", type=Path, help="existing campaign evidence directory")
    parser.add_argument("--revision", required=True)
    parser.add_argument("--version", required=True)
    args = parser.parse_args()
    adapter = args.adapter.resolve(strict=True)
    scratch = args.scratch.resolve(strict=True)
    evidence = args.evidence.resolve(strict=True)
    if not adapter.is_file() or not evidence.is_dir() or not scratch.is_dir() or any(scratch.iterdir()):
        parser.error("expected a built adapter, an empty scratch directory and an evidence directory")
    output = evidence / "raw" / "isolated-rss.jsonl"
    if output.exists():
        parser.error(f"output already exists: {output}")

    records = []
    backends = ("glifistore", "sqlite")
    for rows in (50_000, 100_000):
        for mode in ("file", "memory"):
            for pair in range(1, 10):
                order = backends if pair % 2 else tuple(reversed(backends))
                for backend in order:
                    records.append(observe(adapter, scratch, backend, mode, rows, pair, args.revision, args.version))
            print(f"rss-{mode}-{rows}: nine pairs verified", flush=True)

    output.parent.mkdir(exist_ok=True)
    with output.open("x", encoding="utf-8") as stream:
        for record in records:
            print(json.dumps(record), file=stream)

    summary = {}
    for rows in (50_000, 100_000):
        for mode in ("file", "memory"):
            suite = {}
            for backend in backends:
                observed = [record["peak_rss_bytes"] for record in records
                            if record["rows"] == rows and record["mode"] == mode
                            and record["sample"]["backend"] == backend]
                if len(observed) != 9:
                    raise RuntimeError(f"incomplete RSS population for {backend}, {mode}, {rows}")
                suite[backend] = {
                    "n": len(observed), "min_bytes": min(observed),
                    "median_bytes": median(observed), "max_bytes": max(observed),
                }
            summary[f"{mode}-{rows}"] = suite
    with (evidence / "rss-summary.json").open("x", encoding="utf-8") as stream:
        print(json.dumps(summary, indent=2), file=stream)


if __name__ == "__main__":
    main()
