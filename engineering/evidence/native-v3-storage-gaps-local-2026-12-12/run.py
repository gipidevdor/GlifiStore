#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect matched Release observations and check all returned SQL digests."""

import argparse
import csv
from datetime import datetime, timezone
import gzip
import json
from pathlib import Path
from statistics import median
import subprocess
import sys
import tempfile
from time import perf_counter_ns

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "native-v3-reference-local-2026-12-12"))
from report import exact_oracle, validate_reference
from run import manifest, write_jsonl

SHAPES = (10_000, 100_000, 1_000_000)
LAYOUTS = ("delta", "consolidated")
SAMPLES = 5


def launch(args):
    trial = subprocess.run(args, text=True, capture_output=True, timeout=150)
    if trial.returncode:
        raise RuntimeError(f"{args[:-1]} exited {trial.returncode}: {trial.stderr.strip()}")
    return trial.stdout


def require(condition, label):
    if not condition:
        raise RuntimeError(label)


def scale(binary, variant, layout, rows, pair, scratch):
    print(f"{rows} × 30  {layout}  {variant}  {pair}", flush=True)
    with tempfile.TemporaryDirectory(prefix="scale-", dir=scratch) as sample:
        prefix = Path(sample) / "trial"
        started = perf_counter_ns()
        result = json.loads(launch([str(binary), layout, "durable", "single", str(rows), "30", str(prefix)]))
        result["process_wall_ns"] = perf_counter_ns() - started
        if layout != "reference":
            with (Path(sample) / "trial-0.db").open("rb") as database:
                require(database.read(8) == b"GLIFR003", "unexpected native format")
        else:
            validate_reference(result)
        result["scratch_allocated_bytes"] = sum(path.stat().st_blocks * 512 for path in Path(sample).iterdir())
    required = dict(engine=layout, mode="durable", layout="single", rows=rows, columns=30,
                    shards=1, committed_rows=rows, wal_bytes=0, status="ok")
    require(all(result[name] == value for name, value in required.items()), "invalid durable state")
    expected = exact_oracle(rows, 30)
    if rows == 1_000_000 and variant in ("baseline", "candidate"):
        del expected["equi_join"]
    observed = {name: (query["rows"], query["digest"]) for name, query in result["queries"].items()}
    require(observed == expected, "different SQL result or workload")
    return result | dict(variant=variant, pair=pair, record="scale")


def point(binary, variant, rows, scratch):
    print(f"{rows} × 2  point update  {variant}", flush=True)
    with tempfile.TemporaryDirectory(prefix="point-", dir=scratch) as sample:
        response = launch([str(binary), "--mode", "file", "--workload", "point-update",
                           "--rows", str(rows), "--samples", "7", "--directory", sample])
    records = [json.loads(line) for line in response.splitlines()]
    samples = [row for row in records if row["record"] == "sample"]
    require(len(samples) == 14 and all(row["verified"] and row["wal_bytes_after_close"] == 0
                                      for row in samples), "invalid point update results")
    return [result | dict(variant=variant, rows=rows, columns=2) for result in records]


def summarize(path, observations):
    def time(row, phase):
        return row["phases"][phase]["ns"]

    def commit(row):
        return time(row, "commit") + (
            time(row, "checkpoint") if row["phases"]["checkpoint"] else 0)

    metrics = {
        "commit_and_checkpoint_ns": commit,
        "reopen_ns": lambda row: time(row, "reopen"),
        "rollback_ns": lambda row: time(row, "rollback"),
        "load_ns": lambda row: time(row, "load"),
        "peak_rss_bytes": lambda row: row["peak_rss_bytes"],
        "commit_rss_bytes": lambda row: row["phases"]["commit"]["rss_bytes"],
        "main_bytes": lambda row: row["main_bytes"],
    }
    groups = {}
    for row in observations:
        if row["record"] == "scale":
            for metric, value in metrics.items():
                sample = value(row)
                if sample is not None:
                    key = (row["rows"], row["columns"], row["engine"], row["variant"], metric)
                    groups.setdefault(key, []).append(sample)
            for name, query in row["queries"].items():
                for phase, sample in (("first", query["first_ns"]), ("warm", median(query["warm_samples_ns"]))):
                    key = (row["rows"], row["columns"], row["engine"], row["variant"], f"{name}_{phase}_ns")
                    groups.setdefault(key, []).append(sample)
        elif row["record"] == "sample":
            for metric in ("point_prepare_ns", "point_commit_ns", "point_commit_and_checkpoint_ns",
                           "main_bytes_after_close"):
                key = (row["rows"], 2, row["backend"], row["variant"], metric)
                groups.setdefault(key, []).append(row[metric])
    with path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("rows", "columns", "layout_or_engine", "variant", "metric",
                         "samples", "median", "minimum", "maximum"))
        for key, values in sorted(groups.items()):
            writer.writerow((*key, len(values), median(values), min(values), max(values)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    roles = ("baseline", "candidate", "baseline_limited", "candidate_limited", "baseline_point", "candidate_point")
    for name in (*roles, "scratch", "output"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    binaries = {role: getattr(args, role) for role in roles}
    identities = {role: manifest(binary) for role, binary in binaries.items()}
    observations = []
    for rows in SHAPES:
        for pair in range(1, SAMPLES + 1):
            order = ("baseline", "candidate") if pair % 2 else ("candidate", "baseline")
            for layout in LAYOUTS if pair % 2 else LAYOUTS[::-1]:
                images = []
                for variant in order:
                    binary = binaries[variant + ("_limited" if rows == 1_000_000 else "")]
                    trial = scale(binary, variant, layout, rows, pair, args.scratch)
                    images.append(trial["main_bytes"])
                    observations.append(trial)
                require(len(set(images)) == 1, "changed extent in matched scale fixture")
            observations.append(scale(args.candidate, "reference", "reference", rows, pair, args.scratch))
    for pair in range(1, 4):
        for layout in LAYOUTS if pair % 2 else LAYOUTS[::-1]:
            observations.append(scale(args.candidate, "candidate_full", layout, 1_000_000, pair, args.scratch))
    for rows, order in ((10_000, ("baseline", "candidate")), (100_000, ("candidate", "baseline"))):
        for variant in order:
            observations.extend(point(binaries[variant + "_point"], variant, rows, args.scratch))
    require(all(manifest(binary) == identities[role] for role, binary in binaries.items()), "changed binary")
    metadata = dict(
        recorded_at_utc=datetime.now(timezone.utc).isoformat(timespec="seconds"),
        host=launch(["sw_vers"]).strip(), architecture=launch(["uname", "-m"]).strip(),
        cpu=launch(["sysctl", "-n", "machdep.cpu.brand_string"]).strip(),
        memory_bytes=int(launch(["sysctl", "-n", "hw.memsize"])),
        compiler=launch(["xcrun", "clang++", "--version"]).strip(),
        git_head=launch(["git", "rev-parse", "HEAD"]).strip(), samples=SAMPLES,
        binaries=identities)
    (args.output / "environment.json").write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")
    write_jsonl(args.output / "raw.jsonl.gz", observations)
    summarize(args.output / "summary.csv", observations)


if __name__ == "__main__":
    main()
