#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run admitted scale fixtures in independent processes with balanced backend order."""

import argparse
import csv
from itertools import permutations, product
import json
from pathlib import Path
from statistics import median
import subprocess
from tempfile import TemporaryDirectory
from time import perf_counter_ns

ENGINES = ("delta", "consolidated", "reference")
SHAPES = ((1_000, 3), (100_000, 3), (100_000, 30))
QUERIES = {"count", "filtered_sum", "grouped_count", "point", "wide_page", "equi_join"}
RETIREMENT = {"synchronous": 2, "fullfsync": 1, "checkpoint_fullfsync": 1, "wal_autocheckpoint": 0}


def observe(args, trial, mode, rows, columns, engine, repeat, order):
    command = [str(args.binary), engine, mode, "single", str(rows), str(columns), str(trial / engine)]
    started = perf_counter_ns()
    run = subprocess.run(command, capture_output=True, text=True, timeout=180, check=True)
    wall_ns = perf_counter_ns() - started
    assert not run.stderr, run.stderr
    result = json.loads(run.stdout)
    assert (result["engine"], result["mode"], result["layout"], result["rows"], result["columns"]) == (
        engine, mode, "single", rows, columns
    ), result
    assert result["status"] == "ok" and result["committed_rows"] == rows and result["shards"] == 1, result
    assert set(result["queries"]) == QUERIES and result["peak_rss_bytes"] > 0, result
    for query in result["queries"].values():
        assert query["digest"] and query["first_ns"] > 0 and len(query["warm_samples_ns"]) == 5, query
        assert all(value > 0 for value in query["warm_samples_ns"]), query
    file_mode = mode == "durable"
    phases = result["phases"]
    assert bool(result["main_bytes"]) == file_mode and result["wal_bytes"] == 0, result
    assert bool(phases["reopen"]) == file_mode and bool(phases["consolidate"]) == (engine == "consolidated"), result
    assert bool(phases["checkpoint"]) == (file_mode and engine == "reference"), result
    if engine == "reference":
        assert result["sql_version"] == args.reference_version and result["sql_source_id"], result
        settings = result["settings"]
        assert settings["journal_mode"] == ("wal" if file_mode else "memory"), settings
        if file_mode:
            assert all(settings[name] == value for name, value in RETIREMENT.items()), settings
    return dict(result, command=command, repeat=repeat, backend_order=order, process_wall_ns=wall_ns)


def metrics(row):
    phases = {name: phase["ns"] for name, phase in row["phases"].items() if phase is not None}
    result = {name: (value, "ns") for name, value in phases.items()}
    result["ready"] = (sum(phases.get(phase, 0) for phase in (
        "open", "load", "commit", "checkpoint", "consolidate"
    )), "ns")
    if row["mode"] == "durable":
        result["commit_checkpoint"] = (phases["commit"] + phases.get("checkpoint", 0), "ns")
        result["main"] = (row["main_bytes"], "bytes")
    result["peak_rss"] = (row["peak_rss_bytes"], "bytes")
    for case, query in row["queries"].items():
        result[f"{case}_first"] = (query["first_ns"], "ns")
        result[f"{case}_warm"] = (median(query["warm_samples_ns"]), "ns")
    return result


def summarize(writer, shape, completed):
    runs = {engine: [metrics(trial[engine]) for trial in completed] for engine in ENGINES}
    for engine, observations in runs.items():
        for name, (_, unit) in observations[0].items():
            values = [run[name][0] for run in observations]
            comparable = name != "commit" or shape[0] == "memory"
            ratios = [reference[name][0] / value for reference, value in zip(runs["reference"], values)
                      if comparable and name in reference and value > 0]
            writer.writerow((*shape, name, unit, engine, len(values), min(values), median(values), max(values),
                             median(ratios) if len(ratios) == len(values) else ""))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=lambda value: Path(value).resolve(strict=True))
    parser.add_argument("scratch", type=lambda value: Path(value).resolve(strict=True))
    parser.add_argument("output", type=Path)
    parser.add_argument("--reference-version", default="3.54.1")
    args = parser.parse_args()
    args.output.mkdir()
    assert args.scratch.is_dir() and not any(args.scratch.iterdir())
    orders = tuple(permutations(ENGINES))
    with (args.output / "raw.jsonl").open("x", encoding="utf-8") as raw, \
            (args.output / "summary.csv").open("x", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("mode", "rows", "columns", "metric", "unit", "engine", "samples", "min",
                         "median", "max", "paired_reference_over_engine_median"))
        for mode, (rows, columns) in product(("memory", "durable"), SHAPES):
            completed = []
            for repeat, order in enumerate(orders, 1):
                with TemporaryDirectory(prefix="scale-", dir=args.scratch) as name:
                    trial = {engine: observe(args, Path(name), mode, rows, columns, engine, repeat, order)
                             for engine in order}
                    for query in QUERIES:
                        signatures = {(entry["queries"][query]["digest"], entry["queries"][query]["rows"])
                                      for entry in trial.values()}
                        assert len(signatures) == 1, (mode, rows, columns, query, signatures)
                    for entry in trial.values():
                        print(json.dumps(entry), file=raw, flush=True)
                    completed.append(trial)
            summarize(writer, (mode, rows, columns), completed)
            stream.flush()
            print(f"scale-{mode}-{rows}x{columns}: {len(orders)} verified triples", flush=True)
    assert not any(args.scratch.iterdir())


if __name__ == "__main__":
    main()
