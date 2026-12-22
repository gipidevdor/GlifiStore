#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run and independently summarize the matched bounded durable-write probe."""

import argparse
import csv
import hashlib
import io
import json
import math
from pathlib import Path
import statistics
import subprocess
import tempfile

PROFILES = ((128, 8), (10_000, 64), (100_000, 64))
ARMS = ("prior", "ordinary", "retained", "reference")
REPEATS = 5
PREFIX_BYTES = 1 << 20
PREPARED_PROFILES = ((10_000, 64), (100_000, 64))
PREPARED_ARMS = ("prior", "ordinary")
BULK_PROFILES = ((128, 3), (100_000, 30), (1_000_000, 30))
BULK_ARMS = ("prior", "ordinary", "intent", "reference")


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def digest(path):
    result = hashlib.sha256()
    with Path(path).open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def validate_checkpoint(record, wal):
    # The preceding native API has no work to perform after an already retired ordinary WAL.
    # A clock may report zero for that no-op; an actual retained WAL still requires a positive interval.
    checkpoint = record["checkpoint_ns"]
    require(type(checkpoint) is int and checkpoint >= 0 and
            (checkpoint > 0 or wal == 0), "invalid checkpoint measurement")
    return checkpoint


def validate(record, arm, rows, operations):
    mode = "ordinary" if arm == "prior" else arm
    require(record["mode"] == mode and record["oracle"] == "verified", "probe identity/oracle differs")
    require((record["rows"], record["operations"]) == (rows, operations), "probe coordinates differ")
    for field in ("ack_samples_ns", "prepare_samples_ns"):
        require(len(record[field]) == operations and
                all(type(value) is int and value > 0 for value in record[field]), "sample population differs")
    for field in ("total_ns", "reopen_ns", "main_bytes"):
        require(type(record[field]) is int and record[field] > 0, "missing measured boundary")
    wal = record["wal_before_checkpoint_bytes"]
    require(type(wal) is int and wal >= 0, "invalid WAL extent")
    checkpoint = validate_checkpoint(record, wal)
    require(sum(record["ack_samples_ns"]) + sum(record["prepare_samples_ns"]) + checkpoint
            <= record["total_ns"], "phase times exceed enclosing interval")
    if arm in ("prior", "ordinary"):
        require(wal == 0, "ordinary profile left WAL")
    if arm == "retained":
        require(0 < wal <= PREFIX_BYTES, "retained prefix absent or exceeded cap")
    if arm == "reference":
        require(wal > 0, "reference profile failed to retain WAL until checkpoint")
    metrics = record["process_metrics"]
    require(metrics["scope"] == "self_process" and metrics["wall_ns"] == record["total_ns"],
            "process measurement boundary differs")
    require(0 < metrics["current_rss_bytes"] <= metrics["peak_rss_bytes"], "invalid resident measurement")
    require(metrics["disk_write_bytes"] >= 0 and metrics["disk_read_bytes"] >= 0,
            "invalid process I/O accounting")
    return record


def percentile(samples, fraction):
    return sorted(samples)[math.ceil(len(samples) * fraction) - 1]


def values(record):
    process = record["process_metrics"]
    return {
        "ack_p50_ns": percentile(record["ack_samples_ns"], 0.5),
        "ack_p95_ns": percentile(record["ack_samples_ns"], 0.95),
        "ack_p99_ns": percentile(record["ack_samples_ns"], 0.99),
        "prepare_p50_ns": percentile(record["prepare_samples_ns"], 0.5),
        "total_ns": record["total_ns"],
        "operations_per_second": record["operations"] * 1e9 / record["total_ns"],
        "checkpoint_ns": record["checkpoint_ns"],
        "reopen_ns": record["reopen_ns"],
        "write_bytes": process["disk_write_bytes"],
        "read_bytes": process["disk_read_bytes"],
        "peak_rss_bytes": process["peak_rss_bytes"],
        "main_bytes": record["main_bytes"],
        "wal_before_checkpoint_bytes": record["wal_before_checkpoint_bytes"],
    }


def render(records):
    output = io.StringIO(newline="")
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(("rows", "operations", "metric", *ARMS, "retained_over_prior_paired",
                     "retained_over_ordinary_paired"))
    for rows, operations in PROFILES:
        observation = {arm: [] for arm in ARMS}
        for repeat in range(REPEATS):
            for arm in ARMS:
                key = (rows, operations, repeat, arm)
                require(key in records, f"missing observation {key}")
                observation[arm].append(values(validate(records[key], arm, rows, operations)))
            require(observation["ordinary"][-1]["main_bytes"] == observation["retained"][-1]["main_bytes"],
                    "retention changed the installed main extent")
        require(any(record["wal_before_checkpoint_bytes"] != 0 for record in observation["retained"]),
                "retained profile did not exercise retained redo")
        for metric in observation["prior"][0]:
            medians = [statistics.median(record[metric] for record in observation[arm]) for arm in ARMS]
            ratios = []
            for preceding in ("prior", "ordinary"):
                pairs = [(after[metric], before[metric])
                         for after, before in zip(observation["retained"], observation[preceding])]
                ratios.append(statistics.median(after / before for after, before in pairs)
                              if all(before != 0 for _, before in pairs) else "")
            writer.writerow((rows, operations, metric, *medians, *ratios))
    require(len(records) == len(PROFILES) * REPEATS * len(ARMS), "extra observations")
    return output.getvalue()


def read_records(directory):
    records = {}
    with (directory / "durable-raw.jsonl").open(encoding="utf-8") as source:
        for line in source:
            row = json.loads(line)
            key = (row["rows"], row["operations"], row["repeat"], row["arm"])
            require(key not in records, "duplicate paired observation")
            records[key] = row["record"]
    return records


def prepared_summary(records):
    output = io.StringIO(newline="")
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(("rows", "operations", "metric", *PREPARED_ARMS, "candidate_over_prior_paired"))
    for rows, operations in PREPARED_PROFILES:
        normalized = {arm: [] for arm in PREPARED_ARMS}
        for repeat in range(REPEATS):
            for arm in PREPARED_ARMS:
                record = records[(rows, operations, repeat, arm)]
                require(record["mode"] == "prepared" and record["oracle"] == "verified" and
                        (record["rows"], record["operations"], record["participants"]) ==
                        (rows, operations, 4), "prepared observation identity differs")
                require(type(record["conflicts"]) is int and
                        record["conflicts"] == (operations * 3 // 4 if arm == "prior" else 0),
                        "same-root fixture did not exercise expected conflict/rebase outcomes")
                require(record["prepare_ns"] > 0 and record["first_commit_ns"] > 0 and
                        record["retry_ns"] >= 0 and record["total_ns"] > 0 and
                        record["prepare_ns"] + record["first_commit_ns"] + record["retry_ns"]
                        <= record["total_ns"], "prepared phase times differ")
                process = record["process_metrics"]
                require(process["scope"] == "self_process" and process["wall_ns"] == record["total_ns"] and
                        0 < process["current_rss_bytes"] <= process["peak_rss_bytes"] and
                        process["disk_write_bytes"] >= 0 and process["disk_read_bytes"] >= 0 and
                        record["main_bytes"] > 0 and record["reopen_ns"] > 0,
                        "prepared process boundary differs")
                normalized[arm].append({
                    "conflicts": record["conflicts"],
                    "first_attempt_successes": operations - record["conflicts"],
                    "prepare_ns": record["prepare_ns"],
                    "first_commit_ns": record["first_commit_ns"],
                    "retry_ns": record["retry_ns"],
                    "total_ns": record["total_ns"],
                    "operations_per_second": operations * 1e9 / record["total_ns"],
                    "write_bytes": process["disk_write_bytes"],
                    "peak_rss_bytes": process["peak_rss_bytes"],
                    "main_bytes": record["main_bytes"],
                    "reopen_ns": record["reopen_ns"],
                })
        for metric in normalized["prior"][0]:
            medians = [statistics.median(record[metric] for record in normalized[arm])
                       for arm in PREPARED_ARMS]
            pairs = [(after[metric], before[metric])
                     for after, before in zip(normalized["ordinary"], normalized["prior"])]
            ratio = statistics.median(after / before for after, before in pairs) \
                if all(before != 0 for _, before in pairs) else ""
            writer.writerow((rows, operations, metric, *medians, ratio))
    require(len(records) == len(PREPARED_PROFILES) * REPEATS * len(PREPARED_ARMS),
            "extra prepared observations")
    return output.getvalue()


def read_prepared(directory):
    records = {}
    with (directory / "prepared-raw.jsonl").open(encoding="utf-8") as source:
        for line in source:
            row = json.loads(line)
            key = (row["rows"], row["operations"], row["repeat"], row["arm"])
            require(key not in records, "duplicate prepared observation")
            records[key] = row["record"]
    return records


def bulk_summary(records):
    output = io.StringIO(newline="")
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(("rows", "columns", "metric", *BULK_ARMS, "intent_over_prior_paired",
                     "intent_over_ordinary_paired"))
    for rows, columns in BULK_PROFILES:
        normalized = {arm: [] for arm in BULK_ARMS}
        for repeat in range(REPEATS):
            for arm in BULK_ARMS:
                record = records[(rows, columns, repeat, arm)]
                mode = "bulk-ordinary" if arm == "prior" else "bulk-" + arm
                require(record["mode"] == mode and record["oracle"] == "all-cells-verified" and
                        (record["rows"], record["columns"]) == (rows, columns),
                        "bulk observation identity differs")
                for field in ("load_ns", "commit_ns", "durable_ns", "total_ns",
                              "main_bytes", "reopen_ns"):
                    require(type(record[field]) is int and record[field] > 0, "bulk boundary missing")
                wal = record["wal_before_checkpoint_bytes"]
                require(type(wal) is int and wal >= 0 and ((arm == "reference") == (wal > 0)),
                        "bulk checkpoint boundary differs")
                checkpoint = validate_checkpoint(record, wal)
                require(record["commit_ns"] + checkpoint <= record["durable_ns"] and
                        record["load_ns"] + record["durable_ns"] <= record["total_ns"],
                        "bulk phase times exceed enclosing interval")
                process, commit = record["process_metrics"], record["commit_metrics"]
                for metrics, wall in ((process, record["total_ns"]), (commit, record["durable_ns"])):
                    require(metrics["scope"] == "self_process" and metrics["wall_ns"] == wall and
                            0 < metrics["current_rss_bytes"] <= metrics["peak_rss_bytes"] and
                            metrics["disk_write_bytes"] >= 0 and metrics["disk_read_bytes"] >= 0,
                            "bulk process boundary differs")
                normalized[arm].append({
                    "load_ns": record["load_ns"],
                    "commit_ns": record["commit_ns"],
                    "checkpoint_ns": record["checkpoint_ns"],
                    "durable_ns": record["durable_ns"],
                    "total_ns": record["total_ns"],
                    "durable_rows_per_second": rows * 1e9 / record["total_ns"],
                    "commit_write_bytes": commit["disk_write_bytes"],
                    "commit_read_bytes": commit["disk_read_bytes"],
                    "commit_cpu_ns": commit["cpu_total_ns"],
                    "peak_rss_bytes": process["peak_rss_bytes"],
                    "main_bytes": record["main_bytes"],
                    "wal_before_checkpoint_bytes": wal,
                    "reopen_ns": record["reopen_ns"],
                })
            extent_difference = normalized["intent"][-1]["main_bytes"] - normalized["ordinary"][-1]["main_bytes"]
            require(0 <= extent_difference <= 16_384, "bulk intent changed more than one final RootSet page")
        for metric in normalized["prior"][0]:
            medians = [statistics.median(record[metric] for record in normalized[arm]) for arm in BULK_ARMS]
            ratios = []
            for preceding in ("prior", "ordinary"):
                pairs = [(after[metric], before[metric])
                         for after, before in zip(normalized["intent"], normalized[preceding])]
                ratios.append(statistics.median(after / before for after, before in pairs)
                              if all(before != 0 for _, before in pairs) else "")
            writer.writerow((rows, columns, metric, *medians, *ratios))
    require(len(records) == len(BULK_PROFILES) * REPEATS * len(BULK_ARMS), "extra bulk observations")
    return output.getvalue()


def read_bulk(directory):
    records = {}
    with (directory / "bulk-raw.jsonl").open(encoding="utf-8") as source:
        for line in source:
            row = json.loads(line)
            key = (row["rows"], row["columns"], row["repeat"], row["arm"])
            require(key not in records, "duplicate bulk observation")
            records[key] = row["record"]
    return records


def verify(directory):
    records = read_records(directory)
    expected = render(records)
    require(expected == (directory / "durable-summary.csv").read_text(encoding="utf-8"),
            "summary differs from independent recomputation")
    print(f"{len(records)} durable probe observations independently validated")
    prepared = read_prepared(directory)
    require(prepared_summary(prepared) == (directory / "prepared-summary.csv").read_text(encoding="utf-8"),
            "prepared summary differs from independent recomputation")
    print(f"{len(prepared)} same-root prepared-writer observations independently validated")
    bulk = read_bulk(directory)
    require(bulk_summary(bulk) == (directory / "bulk-summary.csv").read_text(encoding="utf-8"),
            "bulk summary differs from independent recomputation")
    print(f"{len(bulk)} all-cell checked bulk observations independently validated")


def run(args):
    args.output.mkdir()
    arms = {"prior": args.prior, "ordinary": args.candidate,
            "retained": args.candidate, "intent": args.candidate, "reference": args.candidate}
    def command(*arguments):
        return subprocess.check_output(arguments, text=True).strip()

    identity = {}
    for arm, binary in arms.items():
        require(command("lipo", "-archs", str(binary)) == "arm64", "non-native probe binary")
        identity[arm] = {"path": str(binary), "sha256": digest(binary),
                         "linkage": command("otool", "-L", str(binary))}
    source = Path(__file__).with_name("durable_probe.cpp")
    probe_hash = digest(source)
    runner_hash = digest(Path(__file__))
    (args.output / "durable-environment.json").write_text(json.dumps({
        "binaries": identity, "profiles": PROFILES, "prepared_profiles": PREPARED_PROFILES,
        "bulk_profiles": BULK_PROFILES,
        "repeats": REPEATS,
        "probe_sha256": probe_hash, "runner_sha256": runner_hash,
        "macos": command("sw_vers"), "host": command("sysctl", "-n", "hw.model"),
        "memory_bytes": int(command("sysctl", "-n", "hw.memsize")),
        "logical_processors": int(command("sysctl", "-n", "hw.ncpu")),
        "compiler": command("xcrun", "clang++", "--version"),
    }, indent=2) + "\n", encoding="utf-8")
    records = {}
    with (args.output / "durable-raw.jsonl").open("w", encoding="utf-8") as raw, \
            (args.output / "durable-commands.jsonl").open("w", encoding="utf-8") as commands:
        for rows, operations in PROFILES:
            for repeat in range(REPEATS):
                rotation = repeat % len(ARMS)
                for arm in ARMS[rotation:] + ARMS[:rotation]:
                    mode = "ordinary" if arm == "prior" else arm
                    with tempfile.TemporaryDirectory(prefix="durable-prefix-probe-", dir=args.scratch) as root:
                        command = [str(arms[arm]), mode, str(rows), str(operations), str(Path(root) / "db")]
                        print(json.dumps(command), file=commands, flush=True)
                        result = subprocess.run(command, capture_output=True, text=True, timeout=300, check=True)
                        require(not result.stderr.strip(), "unexpected native probe diagnostic")
                        record = validate(json.loads(result.stdout), arm, rows, operations)
                        key = (rows, operations, repeat, arm)
                        records[key] = record
                        print(json.dumps({"rows": rows, "operations": operations, "repeat": repeat,
                                          "arm": arm, "record": record}), file=raw, flush=True)
                        print(f"{rows} rows, pair {repeat + 1}, {arm}", flush=True)
    (args.output / "durable-summary.csv").write_text(render(records), encoding="utf-8")
    prepared = {}
    with (args.output / "prepared-raw.jsonl").open("w", encoding="utf-8") as raw, \
            (args.output / "durable-commands.jsonl").open("a", encoding="utf-8") as commands:
        for rows, operations in PREPARED_PROFILES:
            for repeat in range(REPEATS):
                order = PREPARED_ARMS if repeat % 2 == 0 else PREPARED_ARMS[::-1]
                for arm in order:
                    with tempfile.TemporaryDirectory(prefix="prepared-writer-probe-", dir=args.scratch) as root:
                        command = [str(arms[arm]), "prepared", str(rows), str(operations),
                                   str(Path(root) / "db")]
                        print(json.dumps(command), file=commands, flush=True)
                        result = subprocess.run(command, capture_output=True, text=True, timeout=300, check=True)
                        require(not result.stderr.strip(), "unexpected prepared diagnostic")
                        record = json.loads(result.stdout)
                        prepared[(rows, operations, repeat, arm)] = record
                        print(json.dumps({"rows": rows, "operations": operations, "repeat": repeat,
                                          "arm": arm, "record": record}), file=raw, flush=True)
                        print(f"{rows} rows, prepared pair {repeat + 1}, {arm}", flush=True)
    (args.output / "prepared-summary.csv").write_text(prepared_summary(prepared), encoding="utf-8")
    bulk = {}
    with (args.output / "bulk-raw.jsonl").open("w", encoding="utf-8") as raw, \
            (args.output / "durable-commands.jsonl").open("a", encoding="utf-8") as commands:
        for rows, columns in BULK_PROFILES:
            for repeat in range(REPEATS):
                rotation = repeat % len(BULK_ARMS)
                for arm in BULK_ARMS[rotation:] + BULK_ARMS[:rotation]:
                    mode = "bulk-ordinary" if arm == "prior" else "bulk-" + arm
                    with tempfile.TemporaryDirectory(prefix="bulk-intent-probe-", dir=args.scratch) as root:
                        command = [str(arms[arm]), mode, str(rows), str(columns), str(Path(root) / "db")]
                        print(json.dumps(command), file=commands, flush=True)
                        result = subprocess.run(command, capture_output=True, text=True, timeout=300, check=True)
                        require(not result.stderr.strip(), "unexpected bulk diagnostic")
                        record = json.loads(result.stdout)
                        bulk[(rows, columns, repeat, arm)] = record
                        print(json.dumps({"rows": rows, "columns": columns, "repeat": repeat,
                                          "arm": arm, "record": record}), file=raw, flush=True)
                        print(f"{rows} x {columns}, bulk pair {repeat + 1}, {arm}", flush=True)
    (args.output / "bulk-summary.csv").write_text(bulk_summary(bulk), encoding="utf-8")
    for arm, binary in arms.items():
        require(digest(binary) == identity[arm]["sha256"], "binary changed during measurement")
    require(digest(source) == probe_hash and digest(Path(__file__)) == runner_hash,
            "probe or runner source changed during measurement")
    verify(args.output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    measure = commands.add_parser("run")
    for name in ("prior", "candidate", "scratch", "output"):
        measure.add_argument("--" + name, type=Path, required=True)
    check = commands.add_parser("verify")
    check.add_argument("directory", type=Path)
    args = parser.parse_args()
    if args.action == "run":
        run(args)
    else:
        verify(args.directory)


if __name__ == "__main__":
    main()
