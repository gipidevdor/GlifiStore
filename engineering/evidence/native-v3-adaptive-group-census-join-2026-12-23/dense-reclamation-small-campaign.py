#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Four alternating diagnostic pairs for the 128-row reclamation control."""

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


SIZES = (128,)
PAIRS = 4
ARMS = ("prior", "candidate")
PHASES = ("first_metrics", "same_metrics", "disjoint_metrics")
METRICS = ("wall_ns", "cpu_total_ns", "disk_read_bytes", "disk_write_bytes", "peak_rss_bytes")
HEADER = ("rows", "phase", "pairs", "metric", "prior_median", "candidate_median",
          "median_candidate_over_prior", "min_candidate_over_prior", "max_candidate_over_prior")
GEOMETRY = ("first_reclaimed", "same_reclaimed", "disjoint_reclaimed", "main_before_bytes",
            "same_before_bytes", "same_after_bytes", "main_after_bytes", "main_sha256", "seed_sha256")
SOURCE = Path(__file__).resolve().with_name("dense-reclamation-probe.cpp")
IDENTITY = SOURCE.with_name("dense-reclamation-build-identity.json")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            sha.update(chunk)
    return sha.hexdigest()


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


def verify_records(records):
    require(len(records) == len(SIZES) * PAIRS * len(ARMS), "incorrect raw population")
    indexed = {}
    for record in records:
        key = (record["rows"], record["pair"], record["arm"])
        require(key not in indexed, "duplicate paired record")
        require(record["columns"] == 30 and record["pinned_rejected"] is True and
                type(record["pinned_reject_ns"]) is int and record["pinned_reject_ns"] > 0,
                "invalid pinned control or fixture width")
        for name in ("first_reclaimed", "same_reclaimed", "disjoint_reclaimed"):
            require(type(record[name]) is int and 0 < record[name] <= 256, "malformed reclamation result")
        extents = [record[name] for name in ("main_before_bytes", "same_before_bytes", "same_after_bytes",
                                            "main_after_bytes")]
        require(all(type(extent) is int and extent > 0 and extent % (16 * 1024) == 0 for extent in extents)
                and extents == sorted(extents), "invalid main-file extent")
        for field in ("main_sha256", "seed_sha256"):
            require(len(record[field]) == 64 and int(record[field], 16) > 0, "invalid file SHA-256")
        for phase in PHASES:
            require(all(type(record[phase][metric]) is int and record[phase][metric] >= 0
                        for metric in METRICS), "invalid native counters")
            require(record[phase]["scope"] == "self_process" and record[phase]["wall_ns"] > 0 and
                    record[phase]["peak_rss_bytes"] > 0, "invalid elapsed time or residency")
        indexed[key] = record
    require(set(indexed) == {(rows, pair, arm) for rows in SIZES for pair in range(1, PAIRS + 1)
                             for arm in ARMS}, "incomplete paired population")
    for rows in SIZES:
        seeds = {indexed[rows, pair, arm]["seed_sha256"] for pair in range(1, PAIRS + 1) for arm in ARMS}
        require(len(seeds) == 1, "unmatched admitted seed")
        for pair in range(1, PAIRS + 1):
            prior, candidate = [indexed[rows, pair, arm] for arm in ARMS]
            for field in GEOMETRY:
                require(prior[field] == candidate[field], "different exact publication geometry")
    return indexed


def summarize(indexed):
    result = []
    for rows in SIZES:
        for phase, metrics in [(name, METRICS) for name in PHASES] + [("pinned_control", ("pinned_reject_ns",))]:
            for metric in metrics:
                before = []
                after = []
                for pair in range(1, PAIRS + 1):
                    for arm, values in (("prior", before), ("candidate", after)):
                        record = indexed[rows, pair, arm]
                        values.append(record[metric] if phase == "pinned_control" else record[phase][metric])
                ratios = [new / old for old, new in zip(before, after)] if all(before) else []
                result.append((rows, phase, PAIRS, metric, statistics.median(before), statistics.median(after),
                               statistics.median(ratios) if ratios else "", min(ratios) if ratios else "",
                               max(ratios) if ratios else ""))
    return result


def verify(directory):
    identity = read_identity()
    environment = json.loads((directory / "dense-reclamation-small-environment.json").read_text())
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
    records = [json.loads(line) for line in (directory / "dense-reclamation-small-raw.jsonl").read_text().splitlines()]
    result = summarize(verify_records(records))
    with (directory / "dense-reclamation-small-summary.csv").open(newline="") as source:
        actual = list(csv.reader(source))
    require(actual == [list(HEADER)] + [[str(cell) for cell in row] for row in result],
            "summary does not independently replay")
    commands = [json.loads(line) for line in (directory / "dense-reclamation-small-commands.jsonl").read_text().splitlines()]
    expected = []
    for rows in SIZES:
        expected.append(("prior", "setup", rows, f"seed-{rows}.gsdb"))
        for pair in range(1, PAIRS + 1):
            order = ARMS if pair % 2 else tuple(reversed(ARMS))
            expected.extend((arm, "run", rows, f"trial-{rows}-{pair}-{arm}.gsdb") for arm in order)
    require(len(expected) == len(commands), "command inventory differs")
    for command, (arm, action, rows, fixture) in zip(commands, expected):
        require(len(command) == 4 and command[0] == identity[arm]["command"][-1] and command[1] == action and
                command[3] == str(rows) and Path(command[2]).name == fixture,
                "native command differs from its measured arm")
    print(json.dumps({"accepted": len(records), "summary_rows_verified": len(result),
                      "exact_main_bytes": True, "pinned_rejected": True, "offline_validation": "verified"}))


def campaign(args):
    binaries = {arm: getattr(args, arm).resolve() for arm in ARMS}
    require(binaries["prior"] != binaries["candidate"], "native probes must be distinct")
    identity = read_identity()
    verify_binaries(identity, binaries)
    args.output.mkdir()
    records = []
    with (tempfile.TemporaryDirectory(prefix="dense-reclamation-", dir=args.scratch) as fresh,
          (args.output / "dense-reclamation-small-commands.jsonl").open("x") as commands,
          (args.output / "dense-reclamation-small-raw.jsonl").open("x") as raw):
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
                    record = run([binaries[arm], "run", trial, str(rows)], commands)
                    require(record["main_before_bytes"] == setup["main_bytes"] and trial_wal.stat().st_size == 0,
                            "unmatched seed extent or pending WAL")
                    files[arm] = trial
                    runs[arm] = record
                    print(f"accepted {rows} rows pair {pair}/{PAIRS} {arm}", flush=True)
                require(filecmp.cmp(files["prior"], files["candidate"], shallow=False),
                        "main bytes differ after all reclamation transitions")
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
    verify_binaries(identity, binaries)
    rows = summarize(verify_records(records))
    with (args.output / "dense-reclamation-small-summary.csv").open("x", newline="") as target:
        writer = csv.writer(target, lineterminator="\n")
        writer.writerow(HEADER)
        writer.writerows(rows)
    (args.output / "dense-reclamation-small-environment.json").write_text(json.dumps({
        "probe_sha256": {arm: digest(binary) for arm, binary in binaries.items()},
        "runner_sha256": digest(Path(__file__)), "build_identity_sha256": digest(IDENTITY),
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
