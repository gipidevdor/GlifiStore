"""Measure checked bulk and aggregate samples in isolated native processes."""

import argparse
import json
from pathlib import Path
import re
import subprocess


PEAK_RSS = re.compile(r"^\s*(\d+)\s+maximum resident set size\s*$", re.MULTILINE)


def observe(adapter, scratch, backend, mode, rows, pair):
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
    sample = json.loads(observed.stdout)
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
        "time_l": observed.stderr,
        "argv": command,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("adapter", type=Path, help="built single-backend adapter")
    parser.add_argument("scratch", type=Path, help="existing empty benchmark scratch directory")
    parser.add_argument("evidence", type=Path, help="existing campaign evidence directory")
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
                    records.append(observe(adapter, scratch, backend, mode, rows, pair))
            print(f"rss-{mode}-{rows}: nine pairs verified", flush=True)

    output.parent.mkdir(exist_ok=True)
    with output.open("x", encoding="utf-8") as stream:
        for record in records:
            print(json.dumps(record), file=stream)


if __name__ == "__main__":
    main()
