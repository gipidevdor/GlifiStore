#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Independently replay the retained ranking owner observations and summaries."""

import argparse
import csv
import hashlib
import io
import json
import statistics
from pathlib import Path


SIZES = (1000, 10000, 100000)
ARMS = (("prior", "delta"), ("candidate", "delta"),
        ("prior", "consolidated"), ("candidate", "consolidated"))
STAGES = ("initial_live", "reopened_first", "reopened_repeat")
METRICS = ("ns", "current_before_bytes", "current_after_bytes", "peak_after_bytes")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read(path):
    require(path.is_file() and not path.is_symlink() and path.stat().st_size <= 1024 * 1024,
            f"invalid retained input: {path.name}")
    return path.read_bytes()


def sha(path):
    return hashlib.sha256(read(path)).hexdigest()


def check_record(record, rows, pair, position, arm, engine):
    keys = ("rows", "pair", "position", "arm", "engine", "status", "oracle", "operations")
    require(tuple(record[key] for key in keys) == (rows, pair, position, arm, engine, "ok", "verified", 3),
            "rank observation identity differs")
    require(type(record["main_bytes"]) is int and record["main_bytes"] > 0 and record["wal_bytes"] == 0,
            "rank fixture was not durable")
    entries = record["observations"]
    require([entry["stage"] for entry in entries] == list(STAGES[:2]) + [STAGES[2]] * 3,
            "rank observations missing or reordered")
    peak = 0
    for entry in entries:
        require(entry["checked_rows"] == 128 and all(type(entry[key]) is int and entry[key] > 0
                for key in (*METRICS, "peak_before_bytes")), "invalid rank observation or oracle count")
        require(peak <= entry["peak_before_bytes"] <= entry["peak_after_bytes"] and
                entry["current_before_bytes"] <= entry["peak_before_bytes"] and
                entry["current_after_bytes"] <= entry["peak_after_bytes"], "invalid process RSS")
        peak = entry["peak_after_bytes"]
    return {(stage, metric): statistics.median(entry[metric] for entry in entries if entry["stage"] == stage)
            for stage in STAGES for metric in METRICS}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    root = args.directory
    env = json.loads(read(root / "environment.json"))
    require(env["rows"] == list(SIZES) and env["pairs"] == 3 and env["reopened_repeats"] == 3,
            "rank owner profile differs")
    require(env["paired_campaign_environment_sha256"] == sha(root.parent / "environment.json"),
            "paired environment digest differs")
    for key, name in (("source", "rank_owner_probe.cpp"), ("runner", "paired_rank_owner.py")):
        require(env["probe_hashes"][key] == sha(root / name), "rank probe input digest differs")
    raw = [json.loads(line) for line in read(root / "rank-owner-raw.jsonl").splitlines()]
    require(len(raw) == 36, "rank observation count differs")
    output = io.StringIO()
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(("rows", "engine", "stage", "metric", "pairs", "prior_median", "candidate_median",
                     "min_candidate_over_prior", "median_candidate_over_prior", "max_candidate_over_prior"))
    positions = iter(raw)
    queries = 0
    checked_rows = 0
    for rows in SIZES:
        samples = {arm: [] for arm in ARMS}
        for shift in range(3):
            for position, (arm, engine) in enumerate(ARMS[shift:] + ARMS[:shift]):
                record = next(positions)
                samples[arm, engine].append(check_record(record, rows, shift + 1, position, arm, engine))
                queries += len(record["observations"])
                checked_rows += sum(entry["checked_rows"] for entry in record["observations"])
        for engine in ("delta", "consolidated"):
            for stage in STAGES:
                for metric in METRICS:
                    before = [sample[stage, metric] for sample in samples["prior", engine]]
                    after = [sample[stage, metric] for sample in samples["candidate", engine]]
                    ratios = [new / old for old, new in zip(before, after)]
                    writer.writerow((rows, engine, stage, metric, 3, statistics.median(before),
                                     statistics.median(after), min(ratios), statistics.median(ratios), max(ratios)))
    require(next(positions, None) is None and output.getvalue().encode() == read(root / "rank-owner-summary.csv"),
            "rank owner summaries differ")
    require(json.loads(read(root / "outcome.json")) == {"accepted": len(raw), "verified_rank_queries": queries},
            "rank owner outcome differs")
    commands = [json.loads(line) for line in read(root / "commands.jsonl").splitlines()]
    calls = [command for command in commands if command["phase"] == "observe"]
    require(len(calls) == len(raw), "rank command count differs")
    prefixes = set()
    for command, record in zip(calls, raw):
        argv = command["argv"]
        require(len(argv) == 6 and Path(argv[0]).name == f'rank-{record["arm"]}' and
                argv[1:5] == [record["engine"], "analytic", str(record["rows"]), "3"] and
                Path(argv[5]).name == "trial" and argv[5] not in prefixes, "rank command coordinates differ")
        prefixes.add(argv[5])
    print(json.dumps({"offline_validation": "verified", "observations": len(raw),
                      "verified_rank_queries": queries, "verified_rank_rows": checked_rows,
                      "summary_rows_verified": len(output.getvalue().splitlines()) - 1,
                      "command_vectors_verified": len(calls)}))


if __name__ == "__main__":
    main()
