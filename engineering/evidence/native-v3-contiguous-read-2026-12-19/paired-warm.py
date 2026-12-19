#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Isolate first and repeated COUNT and point reads on a canonical live owner."""

import argparse
import csv
from datetime import datetime
import gzip
import json
from pathlib import Path
import runpy
from statistics import median
import subprocess
from tempfile import TemporaryDirectory


ARMS = ("prior", "candidate")
LAYOUTS = ("delta", "consolidated")
ROWS = 10_000
STOCK_CALLS, STEADY_CALLS = 6, 31
PRIOR_RUNNER = "engineering/evidence/native-v3-first-read-staging-2026-12-19/paired-join.py"


def metrics(record):
    result = {name: record[name] for name in ("rss_bytes", "peak_rss_bytes", "main_bytes")}
    for query in ("count", "point"):
        first, *warm = (sample["ns"] for sample in record["stock"][query])
        steady = [sample["ns"] for sample in record["steady"][query]]
        result[f"{query}_first_ns"] = first
        result[f"{query}_stock_warm_ns"] = median(warm)
        for index, value in enumerate(warm, 1):
            result[f"{query}_stock_warm_{index}_ns"] = value
        result[f"{query}_steady_median_ns"] = median(steady)
        result[f"{query}_steady_p90_ns"] = sorted(steady)[(9 * len(steady) + 9) // 10 - 1]
        result[f"{query}_steady_min_ns"] = min(steady)
        result[f"{query}_steady_max_ns"] = max(steady)
    return result


def observe(binary, layout, mode, columns, database, commands, oracle):
    argv = (str(binary), str(database), layout, mode, str(columns))
    print(json.dumps(argv), file=commands, flush=True)
    process = subprocess.run(argv, capture_output=True, text=True, timeout=180)
    require, number = (oracle[name] for name in ("require", "number"))
    require(process.returncode == 0 and not process.stderr.strip(),
            f"probe status {process.returncode}\n{process.stdout}\n{process.stderr}")
    record = oracle["checked_json"](process.stdout)
    require(record["oracle"] == "all_warm_cells_order_and_file_bytes_exact" and record["engine"] == layout and
            record["mode"] == mode and (record["rows"], record["columns"]) == (ROWS, columns),
            "warm control oracle or shape differs")
    answers = oracle["exact_oracle"](ROWS, columns)
    expected_stock = {"count", "point", "filtered_sum", "grouped_count"} if mode == "stock" else {"count", "point"}
    require(set(record["stock"]) == expected_stock and set(record["steady"]) == {"count", "point"},
            "wrong query preparation")
    for boundary, length in (("stock", STOCK_CALLS), ("steady", STEADY_CALLS)):
        for query, samples in record[boundary].items():
            require(len(samples) == length, "wrong invocation count")
            for sample in samples:
                require((number(sample["rows"], "result rows"), sample["digest"]) == answers[query],
                        "warm invocation differs from independent result oracle")
                number(sample["ns"], "invocation duration", 1)
    for name in ("rss_bytes", "peak_rss_bytes", "main_bytes"):
        number(record[name], name, 1)
    require(record["peak_rss_bytes"] >= record["rss_bytes"], "invalid RSS peak")
    wal = Path(str(database) + ".wal")
    require(database.stat().st_size == record["main_bytes"] and wal.stat().st_size == 0 and
            oracle["sha"](database) == record["main_sha256"] and oracle["sha"](wal) == record["wal_sha256"],
            "probe fingerprints differ from independent file oracle")
    return record


def collect(args, binaries, directory, oracle, profiles):
    with (
        (args.output / "warm-commands.jsonl").open("x", encoding="utf-8") as commands,
        gzip.open(args.output / "warm-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "warm-summary.csv").open("x", encoding="utf-8") as summary,
    ):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("rows", "columns", "layout", "mode", "pairs", "metric", "prior_median", "candidate_median",
                         "paired_ratio_median", "min_ratio", "max_ratio"))
        for columns in args.columns:
            for layout in LAYOUTS:
                records = {profile: [] for profile in profiles}
                for pair in range(1, args.pairs + 1):
                    order = profiles if pair % 2 else profiles[::-1]
                    for position, (arm, mode) in enumerate(order):
                        print(f"{columns} columns {layout}: {arm}/{mode}, pair {pair}/{args.pairs}", flush=True)
                        with TemporaryDirectory(prefix=f"{columns}-{layout}-{pair}-{arm}-{mode}-", dir=directory) as trial:
                            record = observe(binaries[arm], layout, mode, columns, Path(trial) / "trial.db", commands, oracle)
                        records[arm, mode].append(metrics(record))
                        print(json.dumps(record | {"layout": layout, "arm": arm, "pair": pair, "position": position},
                                         sort_keys=True, allow_nan=False), file=raw, flush=True)
                for mode in dict.fromkeys(mode for _, mode in profiles):
                    prior, candidate = (records[arm, mode] for arm in ARMS)
                    for name in prior[0]:
                        before, after = ([record[name] for record in series] for series in (prior, candidate))
                        ratios = [b / a for a, b in zip(before, after)]
                        writer.writerow((ROWS, columns, layout, mode, args.pairs, name, median(before), median(after),
                                         median(ratios), min(ratios), max(ratios)))
                summary.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_source", "candidate_source", "prior_build", "candidate_build", "scratch", "output", "probe"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    parser.add_argument("--pairs", type=int, choices=(3, 5), default=5)
    parser.add_argument("--columns", type=int, choices=(3, 30), nargs="+", default=(3, 30))
    parser.add_argument("--point-first", action="store_true", help="also run an isolated fresh-live POINT-first profile")
    args = parser.parse_args()
    profiles = (("prior", "stock"), ("candidate", "stock"))
    if args.point_first:
        profiles += (("candidate", "point_first"), ("prior", "point_first"))
    shared = runpy.run_path(str(args.repo / PRIOR_RUNNER))
    support = runpy.run_path(str(args.repo / shared["SUPPORT"]))
    helper = args.repo / support["HELPER"]
    oracle = runpy.run_path(str(helper))
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    require(len(args.columns) == len(set(args.columns)), "duplicate warm control width")
    require(command(("uname", "-m")) == "arm64" and command(("uname", "-s")) == "Darwin", "non-native host")
    require(args.prior_source != args.candidate_source and args.prior_build != args.candidate_build and args.scratch.is_dir(),
            "need distinct source and Release trees, and an existing scratch parent")
    require(not command(("git", "status", "--porcelain"), args.prior_source), "baseline source differs from HEAD")
    source, fixture = shared["stock_fixture"](args, oracle)
    inputs = {"runner": Path(__file__), "probe": args.probe, "stock_fixture": source,
              "scale_oracle": helper, "adapter": args.repo / support["ADAPTER"],
              "support": args.repo / shared["SUPPORT"], "prior_runner": args.repo / PRIOR_RUNNER}
    input_sha = {name: digest(path) for name, path in inputs.items()}
    args.output.mkdir()
    fixture_path = args.output / "stock-fixture.inc"
    fixture_path.write_text(fixture, encoding="utf-8")
    with TemporaryDirectory(prefix="warm-control-", dir=args.scratch) as fresh:
        directory = Path(fresh)
        binaries, arms = {}, {}
        for arm in ARMS:
            binaries[arm], arms[arm] = shared["link"](args, arm, directory, fixture, support, oracle)
        old, new = (arms[arm] for arm in ARMS)
        require(old["revision"] == new["revision"] and old["release"] == new["release"],
                "Release configurations or base revisions differ")
        require(old["binary"]["linkage"].splitlines()[1:] == new["binary"]["linkage"].splitlines()[1:],
                "probe linkage differs")
        environment = {
            "started": datetime.now().astimezone().isoformat(), "host": command(("sw_vers",)),
            "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")), "rows": ROWS, "columns": args.columns,
            "pairs": args.pairs, "layouts": LAYOUTS, "profiles": profiles, "arms": arms, "input_sha256": input_sha,
            "stock_calls": STOCK_CALLS, "steady_calls": STEADY_CALLS,
            "generated_fixture_sha256": digest(fixture_path),
            "boundary": "canonical live fixture; stock mode runs the first six COUNT, SUM, GROUP, POINT calls in stock order, then 31 POINT and 31 COUNT calls; optional point_first mode runs 6+31 POINT calls as first SQL, then 6+31 COUNT calls; every duration ends before exact per-call result equality and fingerprint",
            "file_cache": "no cache flush; pre-read SHA-256 warms physical file pages without SQL or cursor state",
            "p90": "nearest rank ceiling(0.9*31), one order statistic per process",
        }
        provenance = args.output / "warm-environment.json"
        support["write_json"](provenance, environment)
        collect(args, binaries, directory, oracle, profiles)
        for arm in ARMS:
            build = getattr(args, arm + "_build")
            info = arms[arm]
            require(info["binary"] == oracle["binary_manifest"](binaries[arm]), "probe changed during measurement")
            require(info["archives"] == {name: digest(build / name) for name in support["ARCHIVES"]}, "archives changed")
            require(info["compile_commands_sha256"] == digest(build / "compile_commands.json"), "compiler commands changed")
            require(info["source_manifest_sha256"] == digest(args.output / f"{arm}-source-sha256.txt"), "manifest changed")
            require(support["source_manifest"](Path(info["source"]), command, digest) ==
                    (args.output / f"{arm}-source-sha256.txt").read_text(encoding="utf-8"), "source changed")
        require(input_sha == {name: digest(path) for name, path in inputs.items()}, "collection inputs changed")
        environment["finished"] = datetime.now().astimezone().isoformat()
        support["write_json"](provenance, environment)


if __name__ == "__main__":
    main()
