#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

import json
from pathlib import Path
import statistics
import subprocess
import sys
import time

ENGINES = ("delta", "reference", "consolidated")
SIZES = (10_000, 100_000)
REPETITIONS = 3
COLUMNS = 30


def probe(executable, action, engine, fixture, rows):
    start = time.monotonic_ns()
    run = subprocess.run(
        [str(executable), action, engine, str(fixture), str(rows)],
        text=True,
        capture_output=True,
        timeout=1_800,
        check=False,
    )
    if run.returncode != 0:
        raise RuntimeError(f"{engine} {action} {rows}: {run.stderr}")
    result = json.loads(run.stdout)
    result["process_elapsed_ns"] = time.monotonic_ns() - start
    return result


def emit(file, value):
    file.write(json.dumps(value, separators=(",", ":"), sort_keys=True) + "\n")
    file.flush()


def summarize(rows, engine, measurements):
    first = [sample["observations"][0]["query_ns"] for sample in measurements]
    warm = [query["query_ns"] for sample in measurements for query in sample["observations"][1:]]
    first_peak = [sample["observations"][0]["peak_rss_bytes"] for sample in measurements]
    peak = [sample["observations"][-1]["peak_rss_bytes"] for sample in measurements]
    return {
        "rows": rows,
        "columns": COLUMNS,
        "engine": engine,
        "processes": len(measurements),
        "first_query_median_ns": statistics.median(first),
        "warm_query_median_ns": statistics.median(warm),
        "first_peak_rss_median_bytes": statistics.median(first_peak),
        "process_peak_rss_median_bytes": statistics.median(peak),
        "process_elapsed_median_ns": statistics.median(
            sample["process_elapsed_ns"] for sample in measurements
        ),
    }


def main():
    scratch = Path(sys.argv[1]).resolve(strict=True)
    executable = scratch / "order_probe"
    measurements = {}
    with (scratch / "order_raw.jsonl").open("x") as raw:
        for rows in SIZES:
            fixtures = {engine: scratch / f"{engine}-{rows}.database" for engine in ENGINES}
            for engine, fixture in fixtures.items():
                result = probe(executable, "seed", engine, fixture, rows)
                result["file_bytes"] = fixture.stat().st_size
                wal_suffix = "-wal" if engine == "reference" else ".wal"
                wal = fixture.with_name(fixture.name + wal_suffix)
                result["wal_bytes"] = wal.stat().st_size if wal.exists() else 0
                emit(raw, {"phase": "seed", "rows": rows, "columns": COLUMNS, "engine": engine, **result})
                measurements[rows, engine] = []
            for rotation in range(REPETITIONS):
                order = ENGINES[rotation:] + ENGINES[:rotation]
                for position, engine in enumerate(order):
                    result = probe(executable, "measure", engine, fixtures[engine], rows)
                    if len(result["observations"]) != 3 or any(
                        query["exact_rows"] != 16 for query in result["observations"]
                    ):
                        raise RuntimeError("an accepted sample did not return 16 exact rows three times")
                    measurements[rows, engine].append(result)
                    emit(
                        raw,
                        {
                            "phase": "measure", "rows": rows, "columns": COLUMNS, "engine": engine,
                            "rotation": rotation, "position": position, **result,
                        },
                    )
            print(f"{rows} x {COLUMNS} completed", flush=True)
    summary = [summarize(rows, engine, samples) for (rows, engine), samples in measurements.items()]
    with (scratch / "order_summary.json").open("x") as file:
        json.dump(summary, file, indent=2)
        file.write("\n")


if __name__ == "__main__":
    main()
