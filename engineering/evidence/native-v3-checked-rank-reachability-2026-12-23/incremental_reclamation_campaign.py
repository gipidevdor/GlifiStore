#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Paired same-image first and disjoint-publication reclamation controls."""

import argparse
import csv
import filecmp
import hashlib
import json
from pathlib import Path
import shutil
import statistics
import subprocess
import tempfile


SIZES = (128, 10_000, 100_000, 999_999)
PAIRS = 5
ARMS = ("prior", "candidate")
PHASES = ("first_metrics", "second_metrics")
METRICS = ("wall_ns", "cpu_total_ns", "disk_read_bytes", "disk_write_bytes", "peak_rss_bytes")
HEADER = ("rows", "phase", "pairs", "metric", "prior_median", "candidate_median",
          "median_candidate_over_prior", "min_candidate_over_prior", "max_candidate_over_prior")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            sha.update(chunk)
    return sha.hexdigest()


def run(command, commands):
    print(json.dumps([str(part) for part in command]), file=commands, flush=True)
    completed = subprocess.run(command, check=True, capture_output=True, text=True, timeout=300)
    require(not completed.stderr.strip(), "unexpected native probe diagnostic")
    return json.loads(completed.stdout)


def verify_records(records):
    require(len(records) == len(SIZES) * PAIRS * len(ARMS), "incorrect raw population")
    indexed = {}
    for record in records:
        key = (record["rows"], record["pair"], record["arm"])
        require(key not in indexed, "duplicate paired record")
        require(record["columns"] == 30 and record["reclaimed"] == 255 and
                0 < record["second_reclaimed"] <= 256, "malformed reclamation result")
        require(record["main_before_bytes"] > 0 and record["main_after_bytes"] >= record["main_before_bytes"],
                "invalid file extent")
        for field in ("main_sha256", "seed_sha256"):
            require(len(record[field]) == 64 and int(record[field], 16) > 0, "invalid file SHA-256")
        for phase in PHASES:
            require(all(type(record[phase][metric]) is int and record[phase][metric] >= 0
                        for metric in METRICS), "invalid native counters")
            require(record[phase]["wall_ns"] > 0 and record[phase]["peak_rss_bytes"] > 0,
                    "invalid elapsed time or residency")
        indexed[key] = record
    require(set(indexed) == {(rows, pair, arm) for rows in SIZES for pair in range(1, PAIRS + 1)
                             for arm in ARMS}, "incomplete paired population")
    for rows in SIZES:
        seeds = {indexed[rows, pair, arm]["seed_sha256"] for pair in range(1, PAIRS + 1) for arm in ARMS}
        require(len(seeds) == 1, "unmatched admitted seed")
        for pair in range(1, PAIRS + 1):
            prior, candidate = [indexed[rows, pair, arm] for arm in ARMS]
            for field in ("main_sha256", "main_before_bytes", "main_after_bytes", "second_reclaimed"):
                require(prior[field] == candidate[field], "different exact publication geometry")
    return indexed


def summarize(indexed):
    result = []
    for rows in SIZES:
        for phase in PHASES:
            for metric in METRICS:
                before = [indexed[rows, pair, "prior"][phase][metric] for pair in range(1, PAIRS + 1)]
                after = [indexed[rows, pair, "candidate"][phase][metric] for pair in range(1, PAIRS + 1)]
                ratios = [new / old for old, new in zip(before, after)] if all(before) else []
                result.append((rows, phase, PAIRS, metric, statistics.median(before), statistics.median(after),
                               statistics.median(ratios) if ratios else "", min(ratios) if ratios else "",
                               max(ratios) if ratios else ""))
    return result


def verify(output):
    records = [json.loads(line) for line in (output / "reclamation-raw.jsonl").read_text().splitlines()]
    result = summarize(verify_records(records))
    with (output / "reclamation-summary.csv").open(newline="") as source:
        actual = list(csv.reader(source))
    require(actual == [list(HEADER)] + [[str(cell) for cell in row] for row in result],
            "summary does not independently replay")
    print(json.dumps({"accepted": len(records), "summary_rows_verified": len(result),
                      "exact_main_bytes": True, "offline_validation": "verified"}))


def campaign(args):
    binaries = {arm: getattr(args, arm).resolve() for arm in ARMS}
    require(binaries["prior"] != binaries["candidate"], "native probes must be distinct")
    args.output.mkdir()
    records = []
    with (tempfile.TemporaryDirectory(prefix="incremental-reclamation-", dir=args.scratch) as fresh,
          (args.output / "reclamation-commands.jsonl").open("x") as commands,
          (args.output / "reclamation-raw.jsonl").open("x") as raw):
        root = Path(fresh)
        for rows in SIZES:
            seed = root / f"seed-{rows}.gsdb"
            seed_wal = Path(str(seed) + ".wal")
            setup = run([binaries["prior"], "setup", seed, str(rows)], commands)
            require(setup["rows"] == rows and setup["columns"] == 30 and seed_wal.stat().st_size == 0,
                    "unmatched fixture geometry")
            seed_hash = digest(seed)
            for pair in range(1, PAIRS + 1):
                order = ARMS if pair % 2 else tuple(reversed(ARMS))
                files = {}
                runs = {}
                for arm in order:
                    trial = root / f"trial-{rows}-{pair}-{arm}.gsdb"
                    trial_wal = Path(str(trial) + ".wal")
                    shutil.copyfile(seed, trial)
                    shutil.copyfile(seed_wal, trial_wal)
                    record = run([binaries[arm], "run", trial, str(rows), "255"], commands)
                    require(record["main_before_bytes"] == setup["main_bytes"] and trial_wal.stat().st_size == 0,
                            "unmatched seed extent or pending WAL")
                    files[arm] = trial
                    runs[arm] = record
                require(filecmp.cmp(files["prior"], files["candidate"], shallow=False),
                        "main bytes differ after both reclamation transitions")
                require(runs["prior"]["second_reclaimed"] == runs["candidate"]["second_reclaimed"],
                        "second reclamation selected different number of credits")
                exact_sha = digest(files["prior"])
                for arm in order:
                    record = runs[arm] | {"arm": arm, "pair": pair, "main_sha256": exact_sha,
                                          "seed_sha256": seed_hash}
                    records.append(record)
                    print(json.dumps(record), file=raw, flush=True)
                    files[arm].unlink()
                    Path(str(files[arm]) + ".wal").unlink()
            seed.unlink()
            seed_wal.unlink()
    rows = summarize(verify_records(records))
    with (args.output / "reclamation-summary.csv").open("x", newline="") as target:
        writer = csv.writer(target, lineterminator="\n")
        writer.writerow(HEADER)
        writer.writerows(rows)
    (args.output / "reclamation-probe-identity.json").write_text(json.dumps({
        "probe_sha256": {arm: digest(binary) for arm, binary in binaries.items()},
        "sizes": SIZES, "pairs_per_size": PAIRS, "columns": 30}, indent=2) + "\n")
    verify(args.output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    run_parser = sub.add_parser("run")
    for option in ("prior", "candidate", "scratch", "output"):
        run_parser.add_argument("--" + option, required=True, type=Path)
    verify_parser = sub.add_parser("verify")
    verify_parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.action == "run":
        campaign(args)
    else:
        verify(args.output)


if __name__ == "__main__":
    main()
