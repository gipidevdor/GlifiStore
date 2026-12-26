#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Explicit APFS space release and same-image predecessor checkpoint controls."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import platform
import shutil
import statistics
import subprocess
import tempfile


SIZES = (128, 10_000, 100_000, 999_999)
PAIRS = 3
ARMS = ("prior", "candidate")
METRICS = ("wall_ns", "cpu_total_ns", "disk_read_bytes", "disk_write_bytes", "peak_rss_bytes")
HEADER = ("rows", "pairs", "metric", "prior_median", "candidate_median", "paired_median_difference",
          "paired_min_difference", "paired_max_difference")
SOURCE = Path(__file__).resolve().with_name("sparse-release-probe.cpp")
IDENTITY = SOURCE.with_name("sparse-release-build-identity.json")
PAGE = 16_384
BLOCK = 512


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    state = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            state.update(chunk)
    return state.hexdigest()


def read_identity():
    identity = json.loads(IDENTITY.read_text())
    require(identity["probe_source_sha256"] == digest(SOURCE), "linked probe source differs")
    return identity


def verify_binaries(identity, binaries):
    for arm, binary in binaries.items():
        build = identity[arm]
        require(str(binary) == build["command"][-1] and digest(binary) == build["binary_sha256"],
                f"{arm} linked probe differs")
        require(len(build["archive_sha256"]) == 4, "linked native archive inventory differs")
        for name, expected in build["archive_sha256"].items():
            require(digest(Path(name)) == expected, f"linked native archive differs: {name}")


def run(command, commands):
    print(json.dumps([str(part) for part in command]), file=commands, flush=True)
    completed = subprocess.run(command, check=True, capture_output=True, text=True, timeout=300)
    require(not completed.stderr.strip(), "unexpected native probe diagnostic")
    return json.loads(completed.stdout)


def require_seed_mutations(seed, trial, requested):
    require(seed.stat().st_size == trial.stat().st_size, "logical extent changed during release")
    changed = 0
    with seed.open("rb") as before, trial.open("rb") as after:
        for ordinal in range(seed.stat().st_size // PAGE):
            left = before.read(PAGE)
            right = after.read(PAGE)
            require(len(left) == len(right) == PAGE, "short proof image")
            if left != right:
                require(ordinal >= 2 and right == bytes(PAGE), "mutated live or nonzero checked image")
                changed += 1
    require(changed == requested, "fresh seed punched-address count differs from the exact zero images")
    return changed


def verify_records(records):
    require(len(records) == len(SIZES) * PAIRS * len(ARMS), "incorrect raw population")
    indexed = {}
    for record in records:
        rows = record["rows"]
        key = (rows, record["pair"], record["arm"])
        require(key not in indexed and rows in SIZES and record["columns"] == 30, "invalid geometry")
        require(record["before_cells"] == rows * 30 == record["after_cells"] and
                record["before_marker"] and record["after_marker"] and record["older_snapshot_busy"],
                "logical or retention oracle differs")
        require(0 < record["row_extent"] < record["consolidated_extent"] <= record["main_bytes"] and
                record["main_bytes"] % PAGE == 0 and record["wal_bytes"] == 0, "invalid checkpoint extent")
        require(all(type(record["metrics"][metric]) is int and record["metrics"][metric] >= 0
                    for metric in METRICS) and record["metrics"]["scope"] == "self_process" and
                record["metrics"]["wall_ns"] > 0 and record["metrics"]["peak_rss_bytes"] > 0,
                "invalid maintenance counters")
        require(all(type(record[name]) is int and record[name] > 0 for name in ("blocks_before", "blocks_after")),
                "invalid allocated block counter")
        for name in ("seed_sha256", "main_sha256"):
            require(len(record[name]) == 64 and int(record[name], 16) > 0, "invalid file digest")
        require(record["changed_pages"] == record["submitted_pages"] <= record["main_bytes"] // PAGE - 2,
                "invalid sparse image population")
        if record["arm"] == "prior":
            require(record["changed_pages"] == 0 and record["main_sha256"] == record["seed_sha256"] and
                    record["blocks_before"] == record["blocks_after"], "prior checkpoint altered stable image")
        else:
            require(record["changed_pages"] > 0 and record["main_sha256"] != record["seed_sha256"] and
                    record["blocks_before"] >= record["blocks_after"], "candidate release control differs")
        indexed[key] = record
    require(set(indexed) == {(rows, pair, arm) for rows in SIZES for pair in range(1, PAIRS + 1)
                             for arm in ARMS}, "incomplete paired population")
    for rows in SIZES:
        for name in ("seed_sha256", "main_bytes", "row_extent", "consolidated_extent"):
            require(len({record[name] for record in records if record["rows"] == rows}) == 1,
                    "physical trial boundary differs")
        for arm in ARMS:
            for name in ("main_sha256", "submitted_pages"):
                require(len({indexed[rows, pair, arm][name] for pair in range(1, PAIRS + 1)}) == 1,
                        "successor bytes or sparse population varied")
    return indexed


def metrics(record):
    return record["metrics"] | {"allocated_before_bytes": record["blocks_before"] * BLOCK,
                                "allocated_after_bytes": record["blocks_after"] * BLOCK,
                                "saved_bytes": (record["blocks_before"] - record["blocks_after"]) * BLOCK,
                                "logical_extent_bytes": record["main_bytes"],
                                "submitted_pages": record["submitted_pages"]}


def summarize(indexed):
    result = []
    for rows in SIZES:
        for metric in METRICS + ("allocated_before_bytes", "allocated_after_bytes", "saved_bytes",
                                  "logical_extent_bytes", "submitted_pages"):
            prior = [metrics(indexed[rows, pair, "prior"])[metric] for pair in range(1, PAIRS + 1)]
            candidate = [metrics(indexed[rows, pair, "candidate"])[metric] for pair in range(1, PAIRS + 1)]
            difference = [value - base for base, value in zip(prior, candidate)]
            result.append((rows, PAIRS, metric, statistics.median(prior), statistics.median(candidate),
                           statistics.median(difference), min(difference), max(difference)))
    return result


def sequence():
    for rows in SIZES:
        yield "prior", "setup", rows, f"seed-{rows}.gsdb"
        yield "candidate", "busy", rows, f"busy-{rows}.gsdb"
        for pair in range(1, PAIRS + 1):
            for arm in ARMS if pair % 2 else tuple(reversed(ARMS)):
                for action in ("verify", "measure", "verify"):
                    yield arm, action, rows, f"trial-{rows}-{pair}-{arm}.gsdb"


def verify(directory):
    environment = json.loads((directory / "sparse-release-environment.json").read_text())
    identity = read_identity()
    require(environment["sizes"] == list(SIZES) and environment["pairs_per_size"] == PAIRS and
            environment["columns"] == 30 and environment["runner_sha256"] == digest(Path(__file__)) and
            environment["build_identity_sha256"] == digest(IDENTITY), "retained source or plan differs")
    for arm in ARMS:
        build = identity[arm]
        require(environment["probe_sha256"][arm] == build["binary_sha256"], "retained native binary differs")
        manifest = build["production_source_manifest"]
        path = directory / manifest["name"]
        if path.exists() or directory.resolve() == SOURCE.parent:
            require(path.is_file() and not path.is_symlink() and digest(path) == manifest["sha256"],
                    "retained source manifest differs")
    records = [json.loads(line) for line in (directory / "sparse-release-raw.jsonl").read_text().splitlines()]
    result = summarize(verify_records(records))
    with (directory / "sparse-release-summary.csv").open(newline="") as source:
        actual = list(csv.reader(source))
    require(actual == [list(HEADER)] + [[str(cell) for cell in row] for row in result],
            "summary does not independently replay")
    commands = [json.loads(line) for line in (directory / "sparse-release-commands.jsonl").read_text().splitlines()]
    expected = list(sequence())
    require(len(expected) == len(commands), "command inventory differs")
    for command, (arm, action, rows, fixture) in zip(commands, expected):
        require(len(command) == 4 and command[0] == identity[arm]["command"][-1] and command[1] == action and
                command[3] == str(rows) and Path(command[2]).name == fixture,
                "native command differs from its measured arm")
    print(json.dumps({"accepted": len(records), "summary_rows_verified": len(result),
                      "all_cells_twice": True, "pinned_rejected": True, "offline_validation": "verified"}))


def copy_seed(seed, trial):
    shutil.copyfile(seed, trial)
    shutil.copyfile(Path(str(seed) + ".wal"), Path(str(trial) + ".wal"))
    require(digest(seed) == digest(trial), "private trial differs from original seed")


def campaign(args):
    binaries = {arm: getattr(args, arm).resolve() for arm in ARMS}
    require(binaries["prior"] != binaries["candidate"], "native probes must be distinct")
    identity = read_identity()
    verify_binaries(identity, binaries)
    args.output.mkdir()
    records = []
    with (tempfile.TemporaryDirectory(prefix="sparse-release-", dir=args.scratch) as fresh,
          (args.output / "sparse-release-commands.jsonl").open("x") as commands,
          (args.output / "sparse-release-raw.jsonl").open("x") as raw):
        root = Path(fresh)
        for rows in SIZES:
            seed = root / f"seed-{rows}.gsdb"
            seed_wal = Path(str(seed) + ".wal")
            setup = run([binaries["prior"], "setup", seed, str(rows)], commands)
            require(setup["rows"] == rows and setup["columns"] == 30 and seed_wal.stat().st_size == 0,
                    "unmatched fixture geometry")
            seed_hash = digest(seed)
            busy = root / f"busy-{rows}.gsdb"
            copy_seed(seed, busy)
            snapshot = run([binaries["candidate"], "busy", busy, str(rows)], commands)
            require(snapshot == {"older_snapshot_busy": True, "old_value": 1, "current_value": 2},
                    "older snapshot control differs")
            busy.unlink()
            Path(str(busy) + ".wal").unlink()
            for pair in range(1, PAIRS + 1):
                order = ARMS if pair % 2 else tuple(reversed(ARMS))
                for arm in order:
                    trial = root / f"trial-{rows}-{pair}-{arm}.gsdb"
                    trial_wal = Path(str(trial) + ".wal")
                    copy_seed(seed, trial)
                    before = run([binaries[arm], "verify", trial, str(rows)], commands)
                    blocks_before = trial.stat().st_blocks
                    require(digest(trial) == seed_hash, "read-only exact oracle changed the seed bytes")
                    record = run([binaries[arm], "measure", trial, str(rows)], commands)
                    blocks_after = trial.stat().st_blocks
                    after = run([binaries[arm], "verify", trial, str(rows)], commands)
                    require(before == after == {"verified_cells": rows * 30, "marker": True},
                            "before or after logical admission differs")
                    require(record["main_bytes"] == setup["main_bytes"] and trial_wal.stat().st_size == 0,
                            "unmatched seed extent or pending WAL")
                    changed = require_seed_mutations(seed, trial, record["submitted_pages"])
                    record |= {"arm": arm, "pair": pair, "main_sha256": digest(trial), "seed_sha256": seed_hash,
                               "blocks_before": blocks_before, "blocks_after": blocks_after,
                               "before_cells": before["verified_cells"], "after_cells": after["verified_cells"],
                               "before_marker": before["marker"], "after_marker": after["marker"],
                               "older_snapshot_busy": snapshot["older_snapshot_busy"], "changed_pages": changed,
                               "row_extent": setup["row_extent"], "consolidated_extent": setup["consolidated_extent"],
                               "wal_bytes": trial_wal.stat().st_size}
                    records.append(record)
                    print(json.dumps(record), file=raw, flush=True)
                    print(f"accepted {rows} rows pair {pair}/{PAIRS} {arm}", flush=True)
                    trial.unlink()
                    trial_wal.unlink()
            seed.unlink()
            seed_wal.unlink()
    verify_binaries(identity, binaries)
    stats = summarize(verify_records(records))
    with (args.output / "sparse-release-summary.csv").open("x", newline="") as target:
        writer = csv.writer(target, lineterminator="\n")
        writer.writerow(HEADER)
        writer.writerows(stats)
    (args.output / "sparse-release-environment.json").write_text(json.dumps({
        "probe_sha256": {arm: digest(binary) for arm, binary in binaries.items()},
        "runner_sha256": digest(Path(__file__)), "build_identity_sha256": digest(IDENTITY),
        "sizes": SIZES, "pairs_per_size": PAIRS, "columns": 30, "block_bytes": BLOCK,
        "host": platform.uname()._asdict()}, indent=2) + "\n")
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
