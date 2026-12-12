#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect balanced, isolated observations for the in-memory analytical control."""

import argparse
import csv
import json
from pathlib import Path
from statistics import median
import subprocess

ENGINES = ("delta", "reference", "columnar", "consolidated")
QUERIES = {"count", "filtered_count", "filtered_sum", "grouped_count"}


def observe(binary, engine, tables, rows, pair, order):
    command = [str(binary), engine, str(tables), str(rows)]
    result = subprocess.run(command, capture_output=True, text=True, timeout=300, check=True)
    assert not result.stderr, result.stderr
    record = json.loads(result.stdout)
    assert (record["engine"], record["tables"], record["rows_per_table"],
            record["rows"], record["workers"]) == (engine, tables, rows, tables * rows, 1), record
    assert record["version"] and record["load_ns"] > 0 and record["peak_rss_bytes"] > 0, record
    assert (record["consolidation_ns"] > 0) == (engine == "consolidated"), record
    assert set(record["queries"]) == QUERIES, record
    for query in record["queries"].values():
        assert query["digest"] and query["first_ns"] > 0 and len(query["warm_samples_ns"]) == 7, query
        assert all(value > 0 for value in query["warm_samples_ns"]), query
    return dict(record, command=command, repeat=pair, backend_order=order)


def measures(record):
    values = {"setup": (record["load_ns"], "ns"),
              "peak_rss": (record["peak_rss_bytes"], "bytes")}
    if record["consolidation_ns"]:
        values["consolidation"] = (record["consolidation_ns"], "ns")
    for case, query in record["queries"].items():
        values[f"{case}_first"] = (query["first_ns"], "ns")
        values[f"{case}_warm"] = (median(query["warm_samples_ns"]), "ns")
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=lambda arg: Path(arg).resolve(strict=True))
    parser.add_argument("output", type=Path)
    parser.add_argument("--large-tables", type=int, choices=(10, 20), default=10)
    parser.add_argument("--shape", nargs=2, type=int, action="append", metavar=("TABLES", "ROWS_PER_TABLE"))
    args = parser.parse_args()
    args.output.mkdir()
    with (args.output/"raw.jsonl").open("x", encoding="utf-8") as raw, \
            (args.output/"summary.csv").open("x", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("tables", "rows_per_table", "total_rows", "engine", "metric",
                         "unit", "observations", "min", "median", "max"))
        shapes = args.shape or ((1, 100_000), (1, 1_000_000),
                                (args.large_tables, 10_000_000 // args.large_tables))
        for tables, rows in shapes:
            observations = {engine: [] for engine in ENGINES}
            print(f"{tables}x{rows}: collecting four rotations", flush=True)
            for pair in range(len(ENGINES)):
                order = ENGINES[pair:] + ENGINES[:pair]
                records = [observe(args.binary, engine, tables, rows, pair + 1, order) for engine in order]
                for query in QUERIES:
                    signatures = {record["queries"][query]["digest"] for record in records}
                    assert len(signatures) == 1, (tables, rows, query, signatures)
                for record in records:
                    print(json.dumps(record), file=raw, flush=True)
                    observations[record["engine"]].append(measures(record))
                print(f"{tables}x{rows}: verified rotation {pair + 1}", flush=True)

            for engine, samples in observations.items():
                for metric, (_, unit) in sorted(samples[0].items()):
                    values = [sample[metric][0] for sample in samples]
                    writer.writerow((tables, rows, tables * rows, engine, metric, unit,
                                     len(values), min(values), median(values), max(values)))
            stream.flush()


if __name__ == "__main__":
    main()
