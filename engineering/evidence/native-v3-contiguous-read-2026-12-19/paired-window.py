#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare live and reopened windows, a disjoint second interval, and isolated counts."""

import argparse
import csv
from datetime import datetime
import gzip
import json
from pathlib import Path
import runpy
from statistics import median
import subprocess
import sys
from tempfile import TemporaryDirectory


ARMS = ("prior", "candidate")
LAYOUTS = ("delta", "consolidated")
ROWS, COLUMNS = 100_000, 30
SECOND_START, SECOND_END = ROWS // 4 + 1, ROWS // 4 + 129
PRIOR_RUNNER = "engineering/evidence/native-v3-first-read-staging-2026-12-19/paired-join.py"
METRICS = ("live_ns", "reopen_window_ns", "reopen_ns", "commit_ns", "live_rss_bytes",
           "live_peak_rss_bytes", "reopen_rss_bytes", "reopen_peak_rss_bytes", "main_bytes",
           "reopen_second_window_ns", "reopen_second_rss_bytes", "reopen_second_peak_rss_bytes",
           "live_count_ns", "live_count_rss_bytes", "live_count_peak_rss_bytes",
           "cold_count_open_ns", "cold_count_ns", "cold_count_rss_bytes", "cold_count_peak_rss_bytes")


def observe(binary, layout, database, commands, oracle):
    argv = (str(binary), str(database), layout)
    print(json.dumps(argv), file=commands, flush=True)
    process = subprocess.run(argv, capture_output=True, text=True, timeout=360)
    require, number = (oracle[name] for name in ("require", "number"))
    require(process.returncode == 0 and not process.stderr.strip(),
            f"probe status {process.returncode}\n{process.stdout}\n{process.stderr}")
    record = oracle["checked_json"](process.stdout)
    expected = oracle["exact_oracle"](ROWS, COLUMNS)
    require(record["oracle"] == "stock_two_intervals_count_order_error_file_bytes_exact" and record["engine"] == layout,
            "window oracle or layout differs")
    require((number(record["rows"], "window rows"), record["digest"]) == expected["wide_page"],
            "window differs from independent result oracle")
    require((record["second_start"], record["second_end"]) == (SECOND_START, SECOND_END),
            "second interval bounds differ")
    second_digest = oracle["digest"](value for row in range(SECOND_START, SECOND_END)
                                      for value in oracle["cells"](row, COLUMNS))
    require((number(record["second_rows"], "second interval rows"), record["second_digest"]) ==
            (SECOND_END - SECOND_START, second_digest), "second interval differs from independent result oracle")
    for boundary in ("live_count", "cold_count"):
        require((number(record[boundary + "_rows"], boundary + " rows"), record[boundary + "_digest"]) ==
                expected["count"], "count differs from independent result oracle")
    for name in METRICS:
        number(record[name], name, 1)
    number(record["consolidation_ns"], "consolidation_ns", int(layout == "consolidated"))
    for boundary in ("live", "reopen", "reopen_second", "live_count", "cold_count"):
        require(record[boundary + "_peak_rss_bytes"] >= record[boundary + "_rss_bytes"], "invalid RSS peak")
    wal = Path(str(database) + ".wal")
    require(database.stat().st_size == record["main_bytes"] and wal.stat().st_size == 0 and
            oracle["sha"](database) == record["main_sha256"] and oracle["sha"](wal) == record["wal_sha256"],
            "probe's initial and final fingerprints differ from independent file oracle")
    return record


def collect(args, binaries, directory, oracle):
    with (
        (args.output / "window-commands.jsonl").open("x", encoding="utf-8") as commands,
        gzip.open(args.output / "window-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "window-summary.csv").open("x", encoding="utf-8") as summary,
    ):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("layout", "comparison", "denominator", "numerator", "pairs", "metric",
                         "denominator_median", "numerator_median", "paired_ratio_median", "min_ratio", "max_ratio"))
        for layout in LAYOUTS:
            records = {arm: [] for arm in ARMS}
            for pair in range(1, args.pairs + 1):
                order = ARMS if pair % 2 else ARMS[::-1]
                for position, arm in enumerate(order):
                    print(f"{layout}: {arm}, pair {pair}/{args.pairs}", flush=True)
                    with TemporaryDirectory(prefix=f"{layout}-{pair}-{arm}-", dir=directory) as trial:
                        record = observe(binaries[arm], layout, Path(trial) / "trial.db", commands, oracle)
                    records[arm].append(record)
                    print(json.dumps(record | {"layout": layout, "arm": arm, "pair": pair, "position": position},
                                     sort_keys=True, allow_nan=False), file=raw, flush=True)
            metrics = METRICS + (("consolidation_ns",) if layout == "consolidated" else ())
            for name in metrics:
                before, after = ([record[name] for record in records[arm]] for arm in ARMS)
                ratios = [b / a for a, b in zip(before, after)]
                writer.writerow((layout, "arm", "prior", "candidate", args.pairs, name,
                                 median(before), median(after), median(ratios), min(ratios), max(ratios)))
            for arm in ARMS:
                comparisons = (("owner", "live", "reopened", "first_window_ns", "live_ns", "reopen_window_ns"),
                               ("interval", "reopened_first", "reopened_second", "window_ns",
                                "reopen_window_ns", "reopen_second_window_ns"),
                               ("owner", "live_after_window", "reopened_first", "count_ns",
                                "live_count_ns", "cold_count_ns"))
                for comparison, denominator, numerator, metric, before_key, after_key in comparisons:
                    before = [record[before_key] for record in records[arm]]
                    after = [record[after_key] for record in records[arm]]
                    ratios = [b / a for a, b in zip(before, after)]
                    writer.writerow((layout, comparison, arm + "/" + denominator, arm + "/" + numerator,
                                     args.pairs, metric, median(before), median(after), median(ratios),
                                     min(ratios), max(ratios)))
            summary.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_source", "candidate_source", "prior_build", "candidate_build", "scratch", "output", "probe"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    parser.add_argument("--pairs", type=int, choices=(3, 5), default=5)
    args = parser.parse_args()
    shared = runpy.run_path(str(args.repo / PRIOR_RUNNER))
    support = runpy.run_path(str(args.repo / shared["SUPPORT"]))
    helper = args.repo / support["HELPER"]
    oracle = runpy.run_path(str(helper))
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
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
    with TemporaryDirectory(prefix="window-control-", dir=args.scratch) as fresh:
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
            "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")), "rows": ROWS, "columns": COLUMNS,
            "pairs": args.pairs, "layouts": LAYOUTS, "arms": arms, "input_sha256": input_sha,
            "generated_fixture_sha256": digest(fixture_path),
            "window_schema": 2, "second_interval": [SECOND_START, SECOND_END],
            "boundary": "stock first wide_page on the live owner after canonical commit/consolidation; first COUNT on that owner after the window; close/reopen, stock first wide_page with no preceding SQL on the new owner, then a disjoint 128-key interval on that same owner; close/reopen again for COUNT as its first SQL; open time, query time, missing-parameter error oracle and SHA-256 comparisons kept separate",
            "file_cache": "no cache flush; pre-read SHA-256 warms physical file pages without SQL or cursor state; later reopens reuse physical caches while starting fresh database owners",
        }
        provenance = args.output / "window-environment.json"
        support["write_json"](provenance, environment)
        collect(args, binaries, directory, oracle)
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
