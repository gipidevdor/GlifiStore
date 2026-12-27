#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Matched native consolidation of dirty BIGINT groups with checked physical reuse."""

import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

PROFILES = tuple((rows, groups) for rows in (10_000, 100_000, 1_000_000) for groups in (1, 4))
ARMS = ("prior", "candidate")
STRIDE = 1792
APPEND = 32
PAGE_BYTES = 16384


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def sha(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def validate(record, arm, rows, groups):
    require(record["oracle"] == "all-cells-verified" and
            (record["rows"], record["columns"], record["updated_groups"], record["appended_rows"]) ==
            (rows, 8, groups, APPEND), "incremental fixture identity differs")
    for field in ("main_before_bytes", "main_after_bytes", "new_main_pages", "setup_peak_rss_bytes", "consolidate_ns"):
        require(type(record[field]) is int and record[field] > 0, "missing measured consolidation boundary")
    require(record["main_after_bytes"] - record["main_before_bytes"] == record["new_main_pages"] * PAGE_BYTES,
            "incremental extent and page count differ")
    initial = rows - APPEND
    old_groups = (initial - 1) // STRIDE + 1
    dirty = set(range(groups)) | set(range(initial // STRIDE, (rows - 1) // STRIDE + 1))
    clean = old_groups - sum(group < old_groups for group in dirty)
    require((record["old_groups"], record["dirty_groups"], record["clean_groups"]) ==
            (old_groups, len(dirty), clean), "physical group witness population differs")
    require(record["clean_groups_reused"] == (clean if arm == "candidate" else 0) and
            record["retained_versions"] == (rows if arm == "candidate" else 0) and
            record["retained_segment"] is (arm == "candidate") and record["dirty_groups_reused"] == 0 and
            record["retained_index"] is True and record["retained_logical_revision"] is True,
            "physical reuse, logical revision or row version proof differs")
    metrics = record["process_metrics"]
    require(metrics["scope"] == "self_process" and metrics["wall_ns"] == record["consolidate_ns"] and
            0 < metrics["current_rss_bytes"] <= metrics["peak_rss_bytes"] and
            record["setup_peak_rss_bytes"] <= metrics["peak_rss_bytes"] and
            metrics["disk_write_bytes"] >= 0 and metrics["disk_read_bytes"] >= 0 and
            metrics["cpu_total_ns"] == metrics["cpu_user_ns"] + metrics["cpu_system_ns"],
            "native process measurement boundary differs")
    return {
        "consolidate_ns": record["consolidate_ns"],
        "main_before_bytes": record["main_before_bytes"],
        "main_after_bytes": record["main_after_bytes"],
        "new_main_pages": record["new_main_pages"],
        "retained_versions": record["retained_versions"],
        "dirty_groups": record["dirty_groups"],
        "clean_groups": record["clean_groups"],
        "clean_groups_reused": record["clean_groups_reused"],
        "write_bytes": metrics["disk_write_bytes"],
        "read_bytes": metrics["disk_read_bytes"],
        "cpu_total_ns": metrics["cpu_total_ns"],
        "current_rss_bytes": metrics["current_rss_bytes"],
        "peak_rss_bytes": metrics["peak_rss_bytes"],
        "setup_peak_rss_bytes": record["setup_peak_rss_bytes"],
        "peak_rss_growth_bytes": metrics["peak_rss_bytes"] - record["setup_peak_rss_bytes"],
    }


def render(records, repeats):
    output = io.StringIO(newline="")
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(("rows", "columns", "updated_groups", "metric", *ARMS, "candidate_over_prior_paired"))
    for rows, groups in PROFILES:
        values = {arm: [] for arm in ARMS}
        for repeat in range(repeats):
            for arm in ARMS:
                key = (rows, groups, repeat, arm)
                require(key in records, f"missing incremental observation {key}")
                values[arm].append(validate(records[key], arm, rows, groups))
        for metric in values["prior"][0]:
            medians = [statistics.median(record[metric] for record in values[arm]) for arm in ARMS]
            pairs = [(after[metric], before[metric])
                     for after, before in zip(values["candidate"], values["prior"])]
            ratio = statistics.median(after / before for after, before in pairs) \
                if all(before != 0 for _, before in pairs) else ""
            writer.writerow((rows, 8, groups, metric, *medians, ratio))
    require(len(records) == len(PROFILES) * repeats * len(ARMS), "extra incremental observations")
    return output.getvalue()


def read_records(directory):
    records = {}
    with (directory / "incremental-raw.jsonl").open(encoding="utf-8") as source:
        for line in source:
            row = json.loads(line)
            key = row["rows"], row["groups"], row["repeat"], row["arm"]
            require(key not in records, "duplicate incremental observation")
            records[key] = row["record"]
    return records


def verify(directory):
    environment = json.loads((directory / "incremental-environment.json").read_text(encoding="utf-8"))
    repeats = environment["repeats"]
    require(repeats >= 3 and repeats <= 5, "invalid paired observation count")
    records = read_records(directory)
    require(render(records, repeats) == (directory / "incremental-summary.csv").read_text(encoding="utf-8"),
            "incremental summary differs from independent recomputation")
    print(f"{len(records)} incremental column-group observations independently validated")


def run(args):
    require(3 <= args.repeats <= 5, "invalid paired observation count")
    args.output.mkdir()
    binaries = {"prior": args.prior, "candidate": args.candidate}
    identity = {name: {"path": str(binary), "sha256": sha(binary),
                       "arch": subprocess.check_output(["lipo", "-archs", str(binary)], text=True).strip()}
                for name, binary in binaries.items()}
    require(all(item["arch"] == "arm64" for item in identity.values()), "non-native probe")
    source = Path(__file__).with_name("incremental-probe.cpp")
    source_hash = sha(source)
    runner_hash = sha(Path(__file__))
    (args.output / "incremental-environment.json").write_text(json.dumps({
        "binaries": identity, "profiles": PROFILES, "repeats": args.repeats,
        "width": 8, "appended_rows": APPEND, "workers": 4, "probe_sha256": source_hash,
        "runner_sha256": runner_hash,
    }, indent=2) + "\n", encoding="utf-8")
    records = {}
    with (args.output / "incremental-raw.jsonl").open("w", encoding="utf-8") as raw, \
            (args.output / "incremental-commands.jsonl").open("w", encoding="utf-8") as commands:
        for rows, groups in PROFILES:
            for repeat in range(args.repeats):
                rotation = repeat % len(ARMS)
                for arm in ARMS[rotation:] + ARMS[:rotation]:
                    with tempfile.TemporaryDirectory(prefix="incremental-probe-", dir=args.scratch) as root:
                        command = [str(binaries[arm]), str(rows), str(groups), str(Path(root) / "db")]
                        print(json.dumps(command), file=commands, flush=True)
                        observation = subprocess.run(command, capture_output=True, text=True, timeout=300, check=True)
                        require(not observation.stderr.strip(), "unexpected incremental probe diagnostic")
                        record = json.loads(observation.stdout)
                        validate(record, arm, rows, groups)
                        records[(rows, groups, repeat, arm)] = record
                        print(json.dumps({"rows": rows, "groups": groups, "repeat": repeat, "arm": arm,
                                          "record": record}), file=raw, flush=True)
                        print(f"{rows} rows, {groups} overlay groups, pair {repeat + 1}, {arm}", flush=True)
    require(all(sha(binary) == identity[name]["sha256"] for name, binary in binaries.items()) and
            sha(source) == source_hash and sha(Path(__file__)) == runner_hash, "measured identity changed")
    (args.output / "incremental-summary.csv").write_text(render(records, args.repeats), encoding="utf-8")
    verify(args.output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    measure = commands.add_parser("run")
    for name in ("prior", "candidate", "scratch", "output"):
        measure.add_argument("--" + name, type=Path, required=True)
    measure.add_argument("--repeats", type=int, default=5)
    check = commands.add_parser("verify")
    check.add_argument("directory", type=Path)
    args = parser.parse_args()
    if args.action == "run":
        run(args)
    else:
        verify(args.directory)


if __name__ == "__main__":
    main()
