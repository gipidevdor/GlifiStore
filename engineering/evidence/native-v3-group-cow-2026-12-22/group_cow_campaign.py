#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Matched native grouped point publication and COW bulk controls; offline replay on accepted raw records."""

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

POINT_PROFILES = tuple((rows, 64, clients) for rows in (10_000, 100_000) for clients in (1, 2, 4, 8))
POINT_ARMS = ("prior", "ordinary", "cow", "group", "group-cow", "reference")
BULK_PROFILES = ((128, 3), (100_000, 30), (1_000_000, 30))
BULK_ARMS = ("prior", "ordinary", "cow", "intent", "reference")
REPEATS = 5


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def digest(path):
    result = hashlib.sha256()
    with Path(path).open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def command(*args):
    return subprocess.check_output(args, text=True).strip()


def valid_integer(value, minimum=0):
    return type(value) is int and value >= minimum


def validate_metrics(metrics, duration):
    require(metrics["scope"] == "self_process" and metrics["wall_ns"] == duration and
            valid_integer(duration, 1), "process measurement boundary differs")
    require(valid_integer(metrics["current_rss_bytes"], 1) and
            valid_integer(metrics["peak_rss_bytes"], metrics["current_rss_bytes"]), "invalid RSS observation")
    for key in ("disk_write_bytes", "disk_read_bytes", "cpu_total_ns", "block_input_ops", "block_output_ops"):
        require(valid_integer(metrics[key]), f"invalid process counter {key}")


def validate_checkpoint(record):
    checkpoint = record["checkpoint_ns"]
    wal = record["wal_before_checkpoint_bytes"]
    require(valid_integer(wal) and valid_integer(checkpoint) and (checkpoint > 0 or wal == 0),
            "checkpoint observation without equivalent retirement boundary")
    require(valid_integer(record["main_bytes"], 1) and valid_integer(record["reopen_ns"], 1),
            "missing checked file extent or reopen boundary")
    return checkpoint


def validate_point(record, profile, arm):
    rows, operations, participants = profile
    expected_mode = "ordinary" if arm == "prior" else arm
    require(record["mode"] == expected_mode and record["oracle"] == "verified", "point profile identity or oracle differs")
    require((record["rows"], record["operations"], record["participants"]) == profile,
            "point workload coordinates differ")
    checkpoint = validate_checkpoint(record)
    validate_metrics(record["process_metrics"], record["total_ns"])
    require(checkpoint <= record["total_ns"], "point checkpoint exceeds complete workload interval")
    fields = ("prepare_samples_ns", "commit_samples_ns", "submission_samples_ns", "operation_samples_ns")
    for key in fields:
        samples = record[key]
        require(len(samples) == operations and all(valid_integer(value, 1) and value <= record["total_ns"]
                                                  for value in samples), f"invalid point samples {key}")
    for prepare, commit, submission, operation in zip(*(record[key] for key in fields)):
        require(prepare <= operation and commit <= submission <= operation and
                operation + checkpoint <= record["total_ns"], "point sample exceeds enclosing call interval")
    require(valid_integer(record["conflicts"]) and record["conflicts"] <= operations,
            "invalid bounded retry count")
    before, after = record["generation_before"], record["generation_after"]
    wal = record["wal_before_checkpoint_bytes"]
    if arm == "reference":
        require(before is None and after is None and wal > 0 and record["conflicts"] == 0,
                "reference observation has a native publication or lacks WAL retirement")
    else:
        require(valid_integer(before, 1) and valid_integer(after, before + 1), "invalid native generations")
        generations = after - before
        require(operations // participants <= generations <= operations,
                "physical generation extent differs from admitted writer rounds")
        if arm in ("prior", "ordinary", "cow") or participants == 1:
            require(generations == operations, "singleton commits skipped a generation")
        if arm in ("prior", "ordinary"):
            require(wal == 0, "ordinary native mode left an unretired WAL")
    return record


def validate_bulk(record, profile, arm):
    rows, width = profile
    mode = "bulk-ordinary" if arm == "prior" else "bulk-" + arm
    require(record["mode"] == mode and record["oracle"] == "all-cells-verified", "bulk identity or all-cell oracle differs")
    require((record["rows"], record["columns"]) == profile, "bulk fixture dimensions differ")
    checkpoint = validate_checkpoint(record)
    for key in ("load_ns", "commit_ns", "durable_ns", "total_ns"):
        require(valid_integer(record[key], 1), f"invalid bulk interval {key}")
    require(record["commit_ns"] + checkpoint <= record["durable_ns"] and
            record["load_ns"] + record["durable_ns"] <= record["total_ns"], "bulk phase boundaries differ")
    validate_metrics(record["process_metrics"], record["total_ns"])
    validate_metrics(record["commit_metrics"], record["durable_ns"])
    wal = record["wal_before_checkpoint_bytes"]
    if arm == "reference":
        require(wal > 0, "bulk reference failed to expose a durable WAL before checkpoint")
    if arm in ("prior", "ordinary", "intent"):
        require(wal == 0, "ordinary or sealed-intent bulk mode left an unretired WAL")
    return record


def percentile(samples, fraction):
    return sorted(samples)[math.ceil(len(samples) * fraction) - 1]


def point_values(record):
    metrics = record["process_metrics"]
    result = {}
    for kind in ("prepare", "commit", "submission", "operation"):
        for stat, fraction in (("p50", 0.5), ("p95", 0.95), ("p99", 0.99)):
            result[f"{kind}_{stat}_ns"] = percentile(record[f"{kind}_samples_ns"], fraction)
    generations = (record["generation_after"] - record["generation_before"]
                   if record["generation_before"] is not None else None)
    result.update({
        "total_ns": record["total_ns"],
        "operations_per_second": record["operations"] * 1e9 / record["total_ns"],
        "conflicts": record["conflicts"],
        "physical_generations": generations,
        "logical_updates_per_generation": record["operations"] / generations if generations else None,
        "checkpoint_ns": record["checkpoint_ns"],
        "main_bytes": record["main_bytes"],
        "wal_before_checkpoint_bytes": record["wal_before_checkpoint_bytes"],
        "reopen_ns": record["reopen_ns"],
        "peak_rss_bytes": metrics["peak_rss_bytes"],
        "current_rss_bytes": metrics["current_rss_bytes"],
        "write_bytes": metrics["disk_write_bytes"],
        "read_bytes": metrics["disk_read_bytes"],
        "cpu_total_ns": metrics["cpu_total_ns"],
        "energy_nj": metrics["energy_nj"],
    })
    return result


def bulk_values(record):
    metrics = record["process_metrics"]
    commit = record["commit_metrics"]
    return {
        "load_ns": record["load_ns"],
        "commit_ns": record["commit_ns"],
        "durable_ns": record["durable_ns"],
        "total_ns": record["total_ns"],
        "durable_rows_per_second": record["rows"] * 1e9 / record["total_ns"],
        "checkpoint_ns": record["checkpoint_ns"],
        "main_bytes": record["main_bytes"],
        "wal_before_checkpoint_bytes": record["wal_before_checkpoint_bytes"],
        "reopen_ns": record["reopen_ns"],
        "peak_rss_bytes": metrics["peak_rss_bytes"],
        "current_rss_bytes": metrics["current_rss_bytes"],
        "commit_write_bytes": commit["disk_write_bytes"],
        "commit_read_bytes": commit["disk_read_bytes"],
        "commit_cpu_ns": commit["cpu_total_ns"],
        "write_bytes": metrics["disk_write_bytes"],
        "read_bytes": metrics["disk_read_bytes"],
        "cpu_total_ns": metrics["cpu_total_ns"],
        "energy_nj": metrics["energy_nj"],
    }


POINT_RATIOS = (("ordinary", "prior"), ("cow", "ordinary"), ("group", "ordinary"),
                ("group-cow", "ordinary"), ("group-cow", "prior"), ("group-cow", "reference"))
BULK_RATIOS = (("ordinary", "prior"), ("cow", "ordinary"), ("cow", "prior"),
               ("cow", "intent"), ("cow", "reference"))


def maybe_median(values):
    return statistics.median(values) if all(value is not None for value in values) else ""


def paired_ratio(values, metric, after, before):
    pairs = [(value_after[metric], value_before[metric])
             for value_after, value_before in zip(values[after], values[before])]
    return statistics.median(numerator / denominator for numerator, denominator in pairs) \
        if all(numerator is not None and denominator is not None and denominator != 0
               for numerator, denominator in pairs) else ""


def render(records, profiles, arms, coordinates, validator, normalize, ratios):
    result = io.StringIO(newline="")
    writer = csv.writer(result, lineterminator="\n")
    writer.writerow((*coordinates, "metric", *arms,
                     *(after.replace("-", "_") + "_over_" + before.replace("-", "_") + "_paired"
                       for after, before in ratios)))
    expected = {(profile, repeat, arm) for profile in profiles for repeat in range(REPEATS) for arm in arms}
    require(set(records) == expected, "missing, duplicate or unadmitted profile observations")
    for profile in profiles:
        values = {arm: [normalize(validator(records[(profile, repeat, arm)], profile, arm))
                        for repeat in range(REPEATS)] for arm in arms}
        for metric in values[arms[0]][0]:
            writer.writerow((*profile, metric,
                             *(maybe_median([record[metric] for record in values[arm]]) for arm in arms),
                             *(paired_ratio(values, metric, after, before) for after, before in ratios)))
    if profiles == POINT_PROFILES:
        for arm in ("group", "group-cow"):
            require(any(record["generation_after"] - record["generation_before"] < profile[1]
                        for (profile, _, selected_arm), record in records.items()
                        if selected_arm == arm and profile[2] > 1),
                    f"the {arm} candidate never exercised grouped publication")
    return result.getvalue()


def point_summary(records):
    return render(records, POINT_PROFILES, POINT_ARMS, ("rows", "operations", "participants"),
                  validate_point, point_values, POINT_RATIOS)


def bulk_summary(records):
    return render(records, BULK_PROFILES, BULK_ARMS, ("rows", "columns"),
                  validate_bulk, bulk_values, BULK_RATIOS)


def read_records(directory, raw_name):
    records = {}
    with (directory / raw_name).open(encoding="utf-8") as source:
        for line in source:
            observation = json.loads(line)
            profile = tuple(observation["profile"])
            key = (profile, observation["repeat"], observation["arm"])
            require(key not in records, "duplicate matched observation")
            records[key] = observation["record"]
    return records


def verify(directory):
    accepted = {}
    for prefix, summarize in (("group", point_summary), ("cow-bulk", bulk_summary)):
        records = read_records(directory, f"{prefix}-raw.jsonl")
        summary = summarize(records)
        require(summary == (directory / f"{prefix}-summary.csv").read_text(encoding="utf-8"),
                f"{prefix} statistical replay differs")
        accepted[prefix] = len(records)
    print(json.dumps({"offline_validation": "verified", "accepted": accepted}, sort_keys=True))


def measure(args, prefix, profiles, arms, validator, summary, bulking, binaries, commands):
    records = {}
    with (args.output / f"{prefix}-raw.jsonl").open("w", encoding="utf-8") as raw:
        for profile in profiles:
            for repeat in range(REPEATS):
                rotation = repeat % len(arms)
                for arm in arms[rotation:] + arms[:rotation]:
                    binary = binaries["prior" if arm == "prior" else "candidate"]
                    mode = "ordinary" if arm == "prior" else arm
                    if bulking:
                        mode = "bulk-" + mode
                    with tempfile.TemporaryDirectory(prefix="group-cow-probe-", dir=args.scratch) as root:
                        argv = [str(binary), mode, *(str(value) for value in profile), str(Path(root) / "fixture")]
                        print(json.dumps(argv), file=commands, flush=True)
                        run = subprocess.run(argv, capture_output=True, text=True, timeout=360, check=True)
                        require(not run.stderr.strip(), "unexpected native probe diagnostic")
                        record = validator(json.loads(run.stdout), profile, arm)
                        records[(profile, repeat, arm)] = record
                        print(json.dumps({"profile": profile, "repeat": repeat, "arm": arm, "record": record}),
                              file=raw, flush=True)
                    print(f"{prefix} {profile}, pair {repeat + 1}, {arm}", flush=True)
    (args.output / f"{prefix}-summary.csv").write_text(summary(records), encoding="utf-8")


def run(args):
    binaries = {name: getattr(args, name).resolve(strict=True) for name in ("prior", "candidate")}
    require(binaries["prior"] != binaries["candidate"], "distinct exact source executables are required")
    source = Path(__file__).with_name("group_cow_probe.cpp").resolve(strict=True)
    runner = Path(__file__).resolve(strict=True)
    identities = {name: {"path": str(binary), "sha256": digest(binary), "linked": command("otool", "-L", str(binary))}
                  for name, binary in binaries.items()}
    probe_hash = digest(source)
    runner_hash = digest(runner)
    environment = {
        "binary_identities": identities,
        "probe": {"path": str(source), "sha256": probe_hash},
        "runner": {"path": str(runner), "sha256": runner_hash},
        "native_architecture": command("uname", "-m"),
        "os": command("sw_vers"),
        "hardware_model": command("sysctl", "-n", "hw.model"),
        "processor": command("sysctl", "-n", "machdep.cpu.brand_string"),
        "memory_bytes": int(command("sysctl", "-n", "hw.memsize")),
        "logical_cpus": int(command("sysctl", "-n", "hw.logicalcpu")),
        "compiler": command("xcrun", "clang++", "--version"),
        "point_profiles": POINT_PROFILES,
        "bulk_profiles": BULK_PROFILES,
        "repeats": REPEATS,
        "point_arms": POINT_ARMS,
        "bulk_arms": BULK_ARMS,
    }
    args.output.mkdir()
    (args.output / "group-cow-environment.json").write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")
    with (args.output / "group-cow-commands.jsonl").open("w", encoding="utf-8") as commands:
        measure(args, "group", POINT_PROFILES, POINT_ARMS, validate_point, point_summary, False, binaries, commands)
        measure(args, "cow-bulk", BULK_PROFILES, BULK_ARMS, validate_bulk, bulk_summary, True, binaries, commands)
    require(all(digest(binary) == identities[name]["sha256"] for name, binary in binaries.items()) and
            digest(source) == probe_hash and digest(runner) == runner_hash, "measured identity changed")
    verify(args.output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="action", required=True)
    measurement = actions.add_parser("run")
    for name in ("prior", "candidate", "scratch", "output"):
        measurement.add_argument("--" + name, type=Path, required=True)
    replay = actions.add_parser("verify")
    replay.add_argument("directory", type=Path)
    args = parser.parse_args()
    if args.action == "run":
        run(args)
    else:
        verify(args.directory)


if __name__ == "__main__":
    main()
