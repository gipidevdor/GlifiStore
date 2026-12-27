# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run the retained write and reopen fixtures followed by keyed deletion."""

import argparse
import json
from pathlib import Path
import re
from statistics import median
import subprocess
import sys


HERE = Path(__file__).resolve().parent
BACKENDS = ("glifistore", "sqlite")
PEAK_RSS = re.compile(r"^\s*(\d+)\s+maximum resident set size\s*$", re.MULTILINE)
VARIABLE = "variable_width_point_update"
BATCH = "batch8_warm_reopen"
DELETE = "keyed_delete"
MATRIX = {
    "variable-width": (VARIABLE, ("file",), (1_000, 100_000)),
    "extended": (BATCH, ("memory", "file"), (50_000, 100_000)),
    "keyed-delete": (DELETE, ("file",), (1_000, 100_000)),
}
RETIREMENT_SETTINGS = {
    "synchronous": 2, "fullfsync": 1, "checkpoint_fullfsync": 1, "wal_autocheckpoint": 0,
}


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def execute(argv):
    result = subprocess.run(argv, capture_output=True, text=True)
    require(result.returncode == 0, f"{argv!r}: {result.stderr}\n{result.stdout}")
    return result


def setup_matches(configuration, backend, mode, args):
    require(configuration.get("record") == "configuration"
            and configuration.get("configure_revision") == args.configure_revision
            and configuration.get("build_configuration") == "Release",
            f"unexpected build identity: {configuration!r}")
    if backend == "glifistore":
        require(configuration.get("glifistore_workers") == 1
                and not configuration.get("glifistore_paged_rows"),
                f"unexpected GlifiStore options: {configuration!r}")
        return
    require(configuration.get("sqlite_version") == args.reference_version,
            f"unexpected reference version: {configuration!r}")
    if mode == "file":
        pragmas = configuration["sqlite_pragmas"]
        require(configuration.get("sqlite_journal_mode") == "wal"
                and all(pragmas.get(key) == value for key, value in RETIREMENT_SETTINGS.items()),
                f"unexpected reference durability options: {configuration!r}")


def expected_fixture(workload, mode, rows):
    fixture = {"record": "fixture", "workload": workload, "mode": mode, "rows": rows}
    if workload == VARIABLE:
        fixture.update(point_key=1, initial_value="seed",
                       point_value="a longer bound text value for the first key")
    elif workload == DELETE:
        fixture.update(point_key=1, affected_rows=1, surviving_rows=rows - 1)
    else:
        fixture.update(updates=8)
    return fixture


def observation(args, adapter, workload, mode, rows, pair, order, backend):
    argv = ["/usr/bin/time", "-l", str(HERE / adapter), backend]
    if workload == BATCH:
        argv.extend((mode, str(rows), "1"))
        if mode == "file":
            argv.append(str(args.scratch))
    else:
        argv.extend((str(rows), str(args.scratch)))
    observed = execute(argv)
    configuration, *fixtures, sample = map(json.loads, observed.stdout.splitlines())
    setup_matches(configuration, backend, mode, args)
    fixture = expected_fixture(workload, mode, rows)
    require(sample.get("record") == "sample" and sample.get("backend") == backend
            and sample.get("sample") == 1 and sample.get("verified") is True,
            f"unverified sample: {sample!r}")
    if workload == BATCH:
        require(not fixtures and all(configuration.get(key) == sample.get(key) == fixture[key]
                                     for key in ("workload", "mode", "rows", "updates"))
                and configuration.get("samples") == 1 and configuration.get("backend") == backend,
                f"mismatched batch cohort: {configuration!r}, {sample!r}")
    else:
        require(fixtures == [fixture], f"mismatched point cohort: {fixtures!r}")
        if backend == "sqlite":
            require(configuration.get("performance_configuration_eligible") is True,
                    f"ineligible reference build: {configuration!r}")

    peak_rss = PEAK_RSS.findall(observed.stderr)
    require(len(peak_rss) == 1 and int(peak_rss[0]) > 0, f"invalid Darwin RSS: {observed.stderr!r}")
    prefix = "batch_" if workload == BATCH else "point_"
    measured = {key: sample[f"{prefix}{key}"] for key in
                ("prepare_ns", "commit_ns", "checkpoint_ns", "commit_and_checkpoint_ns")}
    for key in ("main_bytes_after_close", "wal_bytes_after_close", "wal_bytes_after_commit"):
        measured[key] = sample[key]
    measured["total_ns"] = measured["prepare_ns"] + measured["commit_and_checkpoint_ns"]
    measured["peak_rss_bytes"] = int(peak_rss[0])
    require(all(type(measured[key]) is int and measured[key] > 0 for key in
                ("prepare_ns", "commit_ns", "commit_and_checkpoint_ns")),
            f"invalid mutation time: {sample!r}")
    require(type(measured["main_bytes_after_close"]) is int and measured["main_bytes_after_close"] >= 0
            and bool(measured["main_bytes_after_close"]) == (mode == "file")
            and measured["wal_bytes_after_close"] == 0, f"invalid final extents: {sample!r}")
    checkpoint_ns = measured["checkpoint_ns"]
    wal = measured["wal_bytes_after_commit"]
    if mode == "file" and backend == "sqlite":
        require(type(checkpoint_ns) is int and checkpoint_ns > 0 and type(wal) is int and wal > 0,
                f"missing reference commit and retirement phases: {sample!r}")
    else:
        require(checkpoint_ns is None and (wal == 0 if mode == "file" else wal is None),
                f"unexpected WAL interval or extent: {sample!r}")
    require(measured["commit_and_checkpoint_ns"] == measured["commit_ns"] + (checkpoint_ns or 0),
            f"invalid retirement-inclusive time: {sample!r}")

    if workload == BATCH:
        open_fields = ("reopen_ns", "first_select_ns", "open_and_first_select_ns")
        measured.update({key: sample[key] for key in open_fields})
        if mode == "file":
            require(all(type(sample[key]) is int and sample[key] > 0 for key in open_fields)
                    and sample["reopen_ns"] + sample["first_select_ns"] == sample["open_and_first_select_ns"],
                    f"invalid warm reopen timings: {sample!r}")
        else:
            require(all(sample[key] is None for key in open_fields), f"unexpected memory reopen: {sample!r}")

    require(not any(args.scratch.iterdir()), f"benchmark left entries in {args.scratch}")
    return {
        "pair": pair, "order": order, "fixture": fixture, "argv": argv, "measurements": measured,
        "sample": sample, "configuration": configuration, "time_l": observed.stderr,
    }


def describe(values):
    return {"n": len(values), "min": min(values), "median": median(values), "max": max(values)}


def summarize(pairs):
    metrics = list(pairs[0]["glifistore"]["measurements"])
    stats = {}
    for backend in BACKENDS:
        stats[backend] = {}
        for field in metrics:
            values = [pair[backend]["measurements"][field] for pair in pairs]
            stats[backend][field] = describe(values) if all(value is not None for value in values) else None
    stats["paired_reference_over_glifistore"] = {}
    for field in metrics:
        if stats["glifistore"][field] and stats["sqlite"][field] and stats["glifistore"][field]["min"] > 0:
            ratios = [pair["sqlite"]["measurements"][field] / pair["glifistore"]["measurements"][field]
                      for pair in pairs]
            stats["paired_reference_over_glifistore"][field] = describe(ratios)
    return stats


def run_prepared(args):
    observed = execute([str(HERE / "prepared-insert")])
    configuration = json.loads(observed.stdout.splitlines()[0])
    require(configuration.get("revision") == args.configure_revision
            and configuration.get("sqlite_version") == args.reference_version,
            f"unexpected prepared INSERT identity: {configuration!r}")
    raw = args.output / "prepared-insert.jsonl"
    raw.write_text(observed.stdout)
    execute([sys.executable, str(HERE / "summarize-insert.py"), str(raw),
             str(args.output / "prepared-insert-summary.csv")])
    print("prepared INSERT: 24 exact triples verified", flush=True)


def run_pairs(args, adapters):
    summary = {}
    with (args.output / "point-and-batch-paired.jsonl").open("x") as raw:
        for adapter in adapters:
            workload, modes, sizes = MATRIX[adapter]
            summary[workload] = {}
            for rows in sizes:
                for mode in modes:
                    pairs = []
                    for pair in range(1, args.pairs + 1):
                        observations = {}
                        order = BACKENDS if pair % 2 else tuple(reversed(BACKENDS))
                        for ordinal, backend in enumerate(order, 1):
                            result = observation(args, adapter, workload, mode, rows, pair, ordinal, backend)
                            observations[backend] = result
                            print(json.dumps(result), file=raw, flush=True)
                        pairs.append(observations)
                    summary[workload][f"{mode}-{rows}"] = summarize(pairs)
                    print(f"{workload}/{mode}/{rows}: {args.pairs} exact pairs verified", flush=True)
    (args.output / "point-and-batch-summary.json").write_text(json.dumps(summary, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--configure-revision", required=True)
    parser.add_argument("--reference-version", required=True)
    parser.add_argument("--pairs", type=int, default=9)
    parser.add_argument("--only", choices=("all", "prepared-insert", *MATRIX), default="all")
    args = parser.parse_args()
    args.scratch = args.scratch.resolve(strict=True)
    if not args.scratch.is_dir() or any(args.scratch.iterdir()) or not 1 <= args.pairs <= 21:
        parser.error("use an empty scratch directory and 1 through 21 matched pairs")
    args.output = args.output.resolve()
    args.output.mkdir()
    if args.only in ("all", "prepared-insert"):
        run_prepared(args)
    if args.only != "prepared-insert":
        run_pairs(args, MATRIX if args.only == "all" else (args.only,))


if __name__ == "__main__":
    main()
