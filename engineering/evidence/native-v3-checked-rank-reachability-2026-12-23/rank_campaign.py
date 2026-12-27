#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Controlled paired native counted-directory workload and independent offline result validator."""

import argparse
import csv
import functools
import hashlib
import itertools
import json
from pathlib import Path
import platform
import statistics
import subprocess
import tempfile

ARMS = ("prior", "candidate", "reference")
PROFILES = ("point", "range")
SCALES = (10_000, 100_000, 1_000_000)
ATTEMPTS = 4
SUMMARY_FIELDS = ["rows", "profile", "indicator", "unit", "prior_median", "candidate_median",
                  "reference_median", "candidate_prior_ratio", "candidate_reference_ratio",
                  "candidate_prior_min", "candidate_prior_max"]


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def json_lines(path):
    return [json.loads(line) for line in path.read_text().splitlines() if line.strip()]


@functools.lru_cache(maxsize=3)
def expected_checksum(rows):
    holes = {17, rows // 8, rows // 5, rows // 3, rows // 2}
    changed = {}
    for attempt in range(ATTEMPTS):
        changed[rows * 3 // 4 + 13 * attempt] = 3
        first = rows * 7 // 8 + 13 * attempt
        for offset in range(4):
            changed[first + offset] = 7 if offset < 2 else -2
    checksum = 0
    for key in range(rows):
        if key not in holes:
            checksum = (checksum * 1099511628211 + key * 3 + changed.get(key, 0)) % (1 << 64)
    return checksum


def verify_record(record, rows, arm):
    expected_arm = "reference" if arm == "reference" else "native"
    require(record["arm"] == expected_arm and record["source_rows"] == rows and record["width"] == 3
            and record["holes"] == 5 and record["attempts"] == ATTEMPTS
            and record["oracle_window"] == 100_000, "workload shape differs")
    require(record["verified_rows"] == rows - 5 and record["checksum"] == expected_checksum(rows),
            "independent logical oracle differs")
    require(record["setup_ns"] > 0, "invalid setup timing")
    for profile, affected in (("point", 4), ("range", 16)):
        value = record[profile]
        prep, durable = value["preparation_ns"], value["durable_ns"]
        require(len(prep) == len(durable) == ATTEMPTS and all(x > 0 for x in prep + durable),
                "invalid sampled operation timing")
        require(value["affected"] == affected and value["total_ns"] >= sum(prep + durable),
                "mutation cardinality or timer boundary differs")
        require(value["main_extent_before"] > 0 and value["main_extent_after"] > 0, "invalid main extent")
        metrics = value["process_metrics"]
        require(metrics["scope"] == "self_process" and metrics["wall_ns"] == value["total_ns"] and
                metrics["peak_rss_bytes"] >= metrics["current_rss_bytes"] > 0 and
                metrics["cpu_total_ns"] == metrics["cpu_user_ns"] + metrics["cpu_system_ns"] and
                metrics["disk_read_bytes"] >= 0 and metrics["disk_write_bytes"] >= 0,
                "invalid native telemetry")


def summary(records, scales, repeats):
    observed = {}
    for record in records:
        key = (record["rows"], record["repeat"], record["comparison_arm"])
        require(key not in observed, "duplicate observation")
        require(record["accepted"] is True, "nonaccepted record")
        verify_record(record["result"], key[0], key[2])
        observed[key] = record["result"]
    expected = set(itertools.product(scales, range(repeats), ARMS))
    require(observed.keys() == expected, "paired profile inventory incomplete")
    metrics = {
        "preparation": ("ms", lambda x: statistics.median(x["preparation_ns"]) / 1e6),
        "durable_commit_checkpoint": ("ms", lambda x: statistics.median(x["durable_ns"]) / 1e6),
        "total": ("ms", lambda x: x["total_ns"] / 1e6),
        "main_growth": ("bytes", lambda x: x["main_extent_after"] - x["main_extent_before"]),
        "peak_rss": ("MiB", lambda x: x["process_metrics"]["peak_rss_bytes"] / (1024 ** 2)),
        "process_disk_writes": ("bytes", lambda x: x["process_metrics"]["disk_write_bytes"]),
        "process_disk_reads": ("bytes", lambda x: x["process_metrics"]["disk_read_bytes"]),
    }
    result = []
    for rows, profile in itertools.product(scales, PROFILES):
        for indicator, (unit, measure) in metrics.items():
            vals = {arm: [measure(observed[(rows, repeat, arm)][profile]) for repeat in range(repeats)]
                    for arm in ARMS}
            ratios = {}
            for previous in ("prior", "reference"):
                ratios[previous] = [candidate / control for candidate, control in zip(vals["candidate"], vals[previous])
                                    if control > 0]
            def ratio_stats(values, stat):
                return stat(values) if len(values) == repeats else ""
            result.append(dict(zip(SUMMARY_FIELDS, [rows, profile, indicator, unit,
                *(statistics.median(vals[arm]) for arm in ARMS),
                ratio_stats(ratios["prior"], statistics.median),
                ratio_stats(ratios["reference"], statistics.median),
                ratio_stats(ratios["prior"], min), ratio_stats(ratios["prior"], max)])))
    return result


def format_value(value):
    return f"{value:,.3f}" if isinstance(value, float) else f"{value:,}" if isinstance(value, int) else "—"


def write_report(directory, result, scales, repeats):
    lines = ["# Counted row-directory native UPDATE comparison", "",
             f"{len(scales) * repeats * len(ARMS)} exact independently verified observations, "
             f"{repeats} matched triplets per admitted row extent. Three nonnullable BIGINT columns. "
             "Five tombstones are established before timing. Each observation measures four point and four "
             "short-range variable-work UPDATEs on one warm owner. Each operation begins a transaction, "
             "executes its SQL, commits durably and performs an explicit checkpoint. The whole reopened "
             "relation is checked against an independent cell oracle in key windows of at most 100,000 rows outside the measured intervals. "
             "Process RSS includes the seed and timed phases; write and read bytes are attributed counters, "
             "and the main extent is a file size, not physical allocation.", "",
             "Preparation and durable times are medians of the four operations in each observation. The table "
             "uses medians across the paired observations, with independent matched ratios and observed spread. "
             "The raw records retain each operation's exact timing, setup cost and process counters.", ""]
    for rows in scales:
        for profile in PROFILES:
            lines += [f"## {rows:,} input rows, {profile}", "",
                      "| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |",
                      "| --- | --- | ---: | ---: | ---: | ---: | ---: |"]
            for row in result:
                if row["rows"] == rows and row["profile"] == profile:
                    lines.append("| " + " | ".join([row["indicator"], row["unit"],
                        *(format_value(row[k]) for k in SUMMARY_FIELDS[4:9])]) + " |")
            lines.append("")
    lines += ["[Raw accepted records](rank-raw.jsonl) · [Complete paired statistics](rank-summary.csv) · "
              "[Commands](rank-commands.jsonl) · [Environment and binary digests](rank-environment.json).", ""]
    (directory / "rank-results.md").write_text("\n".join(lines))


def run(args):
    require(1 <= args.repeats <= 10, "repeat count outside admission")
    scales = tuple(args.scales)
    require(scales and all(scale in SCALES for scale in scales) and len(scales) == len(set(scales)),
            "invalid scale selection")
    directory = args.output.resolve()
    directory.mkdir()
    prior, candidate = args.prior.resolve(), args.candidate.resolve()
    environment = {"scales": scales, "repeats": args.repeats, "platform": platform.platform(),
                   "host": subprocess.check_output(["sw_vers"], text=True),
                   "prior_binary_sha256": digest(prior), "candidate_binary_sha256": digest(candidate),
                   "probe_source_sha256": digest(Path(__file__).with_name("rank_probe.cpp")),
                   "binary_identity_scope": "exact supplied native executables"}
    records, commands = [], []
    orders = tuple(itertools.permutations(ARMS))
    for rows in scales:
        expected_checksum(rows)
        for repeat in range(args.repeats):
            for position, arm in enumerate(orders[repeat % len(orders)]):
                mode = "reference" if arm == "reference" else "native"
                binary = prior if arm == "prior" else candidate
                with tempfile.TemporaryDirectory(prefix="rank-campaign-", dir=args.scratch) as temporary:
                    path = Path(temporary) / ("sample.db" if arm == "reference" else "sample.gsdb")
                    command = [str(binary), mode, str(path), str(rows)]
                    output = subprocess.run(command, capture_output=True, text=True, timeout=180)
                    require(output.returncode == 0, f"probe process rejected {arm} {rows}: {output.stderr.strip()}")
                    require(not output.stderr, "unexpected native probe diagnostic")
                    record = json.loads(output.stdout)
                    verify_record(record, rows, arm)
                    records.append({"rows": rows, "repeat": repeat, "comparison_arm": arm,
                                    "accepted": True, "result": record})
                    commands.append({"rows": rows, "repeat": repeat, "comparison_arm": arm,
                                     "position": position, "argv": command})
                print(f"accepted {rows} {repeat + 1}/{args.repeats} {arm}", flush=True)
    result = summary(records, scales, args.repeats)
    (directory / "rank-environment.json").write_text(json.dumps(environment, indent=2) + "\n")
    for name, items in (("rank-raw.jsonl", records), ("rank-commands.jsonl", commands)):
        (directory / name).write_text("".join(json.dumps(item, sort_keys=True) + "\n" for item in items))
    with (directory / "rank-summary.csv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=SUMMARY_FIELDS, lineterminator="\n")
        writer.writeheader()
        writer.writerows(result)
    write_report(directory, result, scales, args.repeats)
    verify(directory)


def verify(directory):
    environment = json.loads((directory / "rank-environment.json").read_text())
    records = json_lines(directory / "rank-raw.jsonl")
    expected = summary(records, environment["scales"], environment["repeats"])
    with (directory / "rank-summary.csv").open(newline="") as stream:
        actual = list(csv.DictReader(stream))
    require(len(actual) == len(expected), "wrong summary length")
    for result, row in zip(expected, actual):
        require(all(row[key] == str(result[key]) for key in SUMMARY_FIELDS), "summary recomputation differs")
    commands = json_lines(directory / "rank-commands.jsonl")
    require(len(commands) == len(records), "command inventory differs")
    for command, record in zip(commands, records):
        require(all(command[key] == record[key] for key in ("rows", "repeat", "comparison_arm")),
                "command and observation coordinates differ")
    print(f"{len(records)} independently verified observations, {len(expected)} summary entries")


def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="action", required=True)
    measure = sub.add_parser("run")
    measure.add_argument("--prior", type=Path, required=True)
    measure.add_argument("--candidate", type=Path, required=True)
    measure.add_argument("--scratch", type=Path, required=True)
    measure.add_argument("--output", type=Path, required=True)
    measure.add_argument("--repeats", type=int, default=5)
    measure.add_argument("--scales", type=int, nargs="+", default=SCALES)
    check = sub.add_parser("verify")
    check.add_argument("directory", type=Path)
    args = parser.parse_args()
    if args.action == "run":
        run(args)
    else:
        verify(args.directory)


if __name__ == "__main__":
    main()
