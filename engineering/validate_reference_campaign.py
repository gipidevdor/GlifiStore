#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Independently verify retained comparison observations and their published summary."""

import argparse
import csv
import gzip
import json
import math
import re
import runpy
import statistics
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

# Offline validation must not leave generated Python files in an evidence tree.
sys.dont_write_bytecode = True
import reference_campaign as campaign
from reference_serial_oracle import validate_serial


MAX_LINE = 2 * 1024 * 1024
HEX_DIGEST = re.compile(r"[0-9a-f]{64}\Z")
EXPECTED_SUMMARY_HEADER = ("profile", "engine", "runs", "metric", "median", "min", "max")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def integer(value, name, minimum=0, maximum=2 ** 64 - 1):
    require(type(value) is int and minimum <= value <= maximum, f"invalid {name}")
    return value


def duration(value, name):
    return integer(value, name, 1, 2 ** 63 - 1)


def checked_json(source):
    def mapping(pairs):
        result = {}
        for name, value in pairs:
            require(name not in result, f"duplicate JSON key {name}")
            result[name] = value
        return result

    def no_constant(name):
        raise ValueError(f"nonfinite JSON constant {name}")

    def finite_float(value):
        require(len(value) <= 128, "oversized JSON floating-point representation")
        result = float(value)
        require(math.isfinite(result), "nonfinite JSON number")
        return result

    def bounded_integer(value):
        require(len(value.lstrip("-")) <= 20, "oversized JSON integer representation")
        return int(value)

    return json.loads(source, object_pairs_hook=mapping, parse_constant=no_constant,
                      parse_float=finite_float, parse_int=bounded_integer)


def regular(path):
    require(path.is_file() and not path.is_symlink(), f"missing or unsafe evidence file {path.name}")
    return path


def read_json(path):
    path = regular(path)
    require(path.stat().st_size <= MAX_LINE, f"oversized evidence metadata {path.name}")
    return checked_json(path.read_text(encoding="utf-8"))


def bounded_line(stream, name):
    line = stream.readline(MAX_LINE + 1)
    require(len(line) <= MAX_LINE, f"oversized {name} record")
    return line


def parse_invocation(environment):
    argv = environment["argv"]
    require(isinstance(argv, list) and argv and all(isinstance(item, str) and item for item in argv),
            "missing recorded campaign invocation")
    parser = argparse.ArgumentParser(add_help=False, exit_on_error=False)
    for key in ("build", "scratch", "output"):
        parser.add_argument("--" + key, required=True)
    parser.add_argument("--mode", choices=("smoke", "full"), default="full")
    parser.add_argument("--only", choices=("scale", "crud", "analytic", "text", "read", "mixed", "recovery", "large"))
    parser.add_argument("--large-mib", type=int, default=32)
    parser.add_argument("--timeout", type=int, default=300)
    parser.add_argument("--large-timeout", type=int, default=3600)
    try:
        settings = parser.parse_args(argv[1:])
    except (argparse.ArgumentError, SystemExit) as error:
        raise ValueError("invalid recorded campaign invocation") from error
    require(32 <= settings.large_mib <= 32768 and settings.large_mib % 32 == 0 and
            1 <= settings.timeout <= 3600 and 1 <= settings.large_timeout <= 7200,
            "recorded invocation exceeds campaign bounds")
    # Reconstruct the admitted plan from the measured driver and recorded
    # arguments. No result file gets to select its own observation coordinates.
    plan = [entry for entry in campaign.profiles(settings.mode, settings.large_mib)
            if not settings.only or entry[0] == settings.only]
    require(plan and environment["plan"] == [[name, list(coords), repeats] for name, coords, repeats in plan],
            "environment plan differs from the admitted campaign invocation")
    return settings, plan


def profile_name(workload, coords):
    return workload + "-" + "-".join(coords)


def validate_identity(output, environment, settings, plan, oracle, build):
    source = regular(output / "candidate-source-sha256.txt")
    require(source.stat().st_size <= MAX_LINE, "oversized source manifest")
    digest = environment["source_manifest_sha256"]
    require(isinstance(digest, str) and HEX_DIGEST.fullmatch(digest) and oracle["sha"](source) == digest,
            "retained source manifest digest differs")
    # Construct an inventory from the actual checked-in/current source tree,
    # rather than opening arbitrary paths listed in untrusted retained JSON.
    actual = campaign.manifest(oracle["command"], oracle["sha"])
    require(source.read_text(encoding="utf-8") == actual, "repository measured source inventory differs")
    require(environment.get("native_checkpoint_contract", campaign.NATIVE_IMMEDIATE_CHECKPOINT) ==
            campaign.native_checkpoint_contract(campaign.ROOT),
            "native checkpoint contract differs from the measured source")
    source_files = len(actual.splitlines())
    require(source_files > 0, "empty source identity")
    revision = environment["git_head"]
    require(isinstance(revision, str) and re.fullmatch(r"[0-9a-f]{40}", revision),
            "recorded revision is invalid")
    config = environment["build"]
    require(isinstance(config, dict) and config.get("CMAKE_BUILD_TYPE") == "Release" and
            config.get("CMAKE_CXX_FLAGS") == "" and config.get("CMAKE_CXX_FLAGS_RELEASE") == "-O3 -DNDEBUG",
            "recorded configuration is not the stock Release build")
    require(isinstance(environment["compiler"], str) and "arm64-apple" in environment["compiler"] and
            isinstance(environment["macos"], str) and "macOS" in environment["macos"] and
            isinstance(environment["host"], str) and environment["host"], "invalid native environment metadata")
    integer(environment["ram_bytes"], "host RAM bytes", 1)
    integer(environment["processors"], "host processors", 1)
    names = {campaign.binary_for(workload) for workload, _, _ in plan}
    identities = environment["binaries"]
    require(isinstance(identities, dict) and set(identities) == names, "binary inventory differs from plan")
    # The binary identity remains available in the evidence after pruning. If
    # the binaries still exist in the current repository build, verify their
    # bytes. An explicit build path may locate the same retained binaries.
    checked = 0
    missing = 0
    for name in sorted(names):
        identity = identities[name]
        require(isinstance(identity, dict) and set(identity) == {"path", "sha256", "linkage"} and
                isinstance(identity["path"], str) and isinstance(identity["sha256"], str) and
                HEX_DIGEST.fullmatch(identity["sha256"]) and isinstance(identity["linkage"], str) and
                identity["linkage"], f"invalid executable identity {name}")
        path = Path(identity["path"])
        require(path.is_absolute() and path.name == name and path.parent.is_absolute(),
                f"invalid recorded executable path for {name}")
        if Path(settings.build).is_absolute():
            require(path.parent == Path(settings.build), f"executable outside recorded build for {name}")
        else:
            # The original invocation can use a relative build path. In the
            # recorded source root, the currently measured path is absolute.
            require(path.parent.name == Path(settings.build).name,
                    f"executable outside recorded build for {name}")
        if build is not None:
            candidate = build / name
        elif path.is_relative_to(campaign.ROOT / "build"):
            candidate = path
        else:
            candidate = None
        require(candidate is None or not candidate.is_symlink(), f"unsafe executable path for {name}")
        if candidate is None or not candidate.exists():
            require(build is None, f"explicit build is missing executable {name}")
            missing += 1
            continue
        candidate = regular(candidate)
        require(oracle["sha"](candidate) == identity["sha256"], f"executable digest mismatch for {name}")
        checked += 1
    return source_files, checked, missing


def validate_command(argv, environment, settings, workload, coords, engine, prefixes):
    require(isinstance(argv, list) and argv and all(isinstance(argument, str) and argument for argument in argv),
            "invalid native command observation")
    binary = environment["binaries"][campaign.binary_for(workload)]["path"]
    prefix = Path(argv[-1])
    require(prefix.is_absolute() and prefix.name == "trial" and
            prefix.parent.name.startswith("reference-campaign-") and
            prefix.parent.name != "reference-campaign-" and prefix not in prefixes,
            "native trial did not own a distinct private scratch prefix")
    scratch = Path(settings.scratch)
    if scratch.is_absolute():
        require(prefix.parent.parent == scratch or prefix.parent.parent == scratch.resolve(),
                "native trial scratch parent differs from recorded invocation")
    require(argv == campaign.argument_vector(binary, engine, workload, coords, prefix),
            "native command differs from profile or binary identity")
    prefixes.add(prefix)


def validate_scale(oracle, record, engine, rows, columns):
    scenario = {"engine": engine, "mode": "durable", "layout": "single", "rows": rows,
                "columns": columns, "shards": 1, "committed_rows": rows}
    require(all(type(record.get(key)) is type(value) and record[key] == value for key, value in scenario.items()),
            "scale record coordinates or committed rows differ")
    require(not record.get("capacity_witness", False), "unexpected capacity witness in scale observation")
    require(integer(record["wal_bytes"], "scale WAL bytes") == 0, "scale WAL was not retired")
    integer(record["main_bytes"], "scale main file length", 1)
    expected = oracle["exact_oracle"](rows, columns)
    queries = record["queries"]
    require(isinstance(queries, dict) and set(queries) == set(expected), "scale query inventory differs")
    for name, result in queries.items():
        require((integer(result["rows"], name + " rows"), result["digest"]) == expected[name],
                f"{name} differs from independent result oracle")
        duration(result["first_ns"], name + " first sample")
        warm = result["warm_samples_ns"]
        require(isinstance(warm, list) and len(warm) == 5, f"{name} warm sample count differs")
        for sample in warm:
            duration(sample, name + " warm sample")
    active = {"open", "load", "commit", "rollback", "reopen"}
    if engine == "consolidated":
        active.add("consolidate")
    if engine == "reference":
        active.add("checkpoint")
        oracle["reference_settings"](record, "durable")
    phases = record["phases"]
    require(isinstance(phases, dict) and set(phases) == oracle["PHASES"], "scale phase inventory differs")
    peak = integer(record["peak_rss_bytes"], "scale peak RSS", 1)
    require(integer(record["rss_bytes"], "scale live RSS", 1) <= peak and
            peak == record["process_metrics"]["peak_rss_bytes"], "scale process memory differs")
    phase_time = 0
    for name, phase in phases.items():
        if name not in active:
            require(phase is None, f"unexpected measured {name} phase")
            continue
        require(isinstance(phase, dict), f"missing measured {name} phase")
        phase_time += duration(phase["ns"], name + " duration")
        rss = integer(phase["rss_bytes"], name + " RSS", 1)
        phase_peak = integer(phase["peak_rss_bytes"], name + " peak RSS", 1)
        require(rss <= phase_peak <= peak, f"invalid memory extent for {name}")
    query_time = sum(result["first_ns"] + sum(result["warm_samples_ns"]) for result in queries.values())
    require(phase_time + query_time <= record["process_metrics"]["wall_ns"],
            "scale phase and query times exceed enclosing observation")


def validate_concurrency(record, engine, workload, coords,
                         native_contract=campaign.NATIVE_IMMEDIATE_CHECKPOINT):
    rows, operations, participants = map(int, coords)
    require(record.get("oracle") == "verified" and record.get("workload") == workload and
            integer(record["rows"], "concurrent rows", 64) == rows and
            integer(record["operations_per_client"], "operations per client", 1) == operations and
            integer(record["participants"], "participants", 1) == participants,
            "concurrent observation differs from its admitted shape or oracle")
    setup = duration(record["setup_ns"], "concurrent setup time")
    wall = duration(record["wall_ns"], "concurrent wall time")
    require(wall == record["process_metrics"]["wall_ns"], "concurrent enclosing process interval differs")
    require(integer(record["peak_rss_bytes"], "concurrent peak RSS", 1) ==
            record["process_metrics"]["peak_rss_bytes"], "concurrent process peak differs")
    integer(record["main_bytes"], "concurrent main file length", 1)
    require(integer(record["wal_bytes"], "concurrent WAL extent") == 0, "concurrent WAL was not retired")
    checkpoint = integer(record["checkpoint_ns"], "checkpoint duration", 0, 2 ** 63 - 1)
    require(native_contract in (campaign.NATIVE_IMMEDIATE_CHECKPOINT, campaign.NATIVE_EXPLICIT_CHECKPOINT),
            "unknown native checkpoint contract")
    explicit = engine != "reference" and native_contract == campaign.NATIVE_EXPLICIT_CHECKPOINT
    require(record.get("native_checkpoint_contract") == native_contract if explicit else
            "native_checkpoint_contract" not in record, "native checkpoint observation version differs")
    require((engine == "reference" or (explicit and workload != "recovery")) == (checkpoint > 0),
            "checkpoint boundary differs from the measured arm")
    if workload == "recovery":
        require(operations == participants == 1, "recovery is not a one-child observation")
        require(duration(record["child_ns"], "recovery child time") == setup,
                "recovery setup differs from child interval")
        reopen = duration(record["reopen_ns"], "recovery reopen time")
        verify = duration(record["verify_ns"], "recovery verify time")
        require(reopen + verify + checkpoint <= wall, "recovery subintervals exceed the observation")
        integer(record["main_before_reopen_bytes"], "main file before recovery", 1)
        wal_before = integer(record["wal_before_reopen_bytes"], "WAL before recovery")
        require((engine == "reference" or explicit) == (wal_before > 0),
                "process-exit fixture WAL condition differs from the modeled profile")
        if explicit:
            require(wal_before <= campaign.MIB and wal_before % (16 * 1024) == 0,
                    "native recovery prefix is not within its aligned logical admission bound")
        return
    require(type(record["acknowledgment_lock_free"]) is bool, "missing native acknowledgment capability observation")
    writers = int(workload == "mixed")
    readers = participants - writers
    counts = {}
    for role, clients in (("read", readers), ("write", writers)):
        attempts = 0
        total_time = 0
        for name, counter in ((role + "_samples_ns", "completed_" + role + "s"),
                              (role + "_busy_samples_ns", role + "_busy")):
            values = record[name]
            count = integer(record[counter], counter)
            require(isinstance(values, list) and len(values) == count, f"missing {role} sample population")
            for sample in values:
                require(duration(sample, name) <= wall, f"{role} sample exceeds its enclosing interval")
                total_time += sample
            attempts += count
            counts[counter] = count
        require(attempts == clients * operations and total_time <= clients * wall,
                f"{role} role attempt count or time bound differs")
    sequence = integer(record["last_sequence"], "last acknowledged write sequence", 0, operations)
    completed = counts["completed_writes"]
    require((completed == 0 and sequence == 0) or (0 < completed <= sequence <= operations),
            "last acknowledged sequence differs from successful writer count")


def validate_large(record, engine, coords):
    logical_mib = int(coords[0])
    require(record.get("workload") == "large_partitioned_text" and record.get("oracle") == "verified" and
            integer(record["logical_mib"], "large logical MiB", 32, 32768) == logical_mib and logical_mib % 32 == 0,
            "large dataset observation differs from admitted logical extent")
    parts = integer(record["partitions"], "large partition count", 1, 1024)
    require(parts * 32 == logical_mib and integer(record["rows"], "large result rows", 1) == parts * 256 and
            integer(record["logical_payload_bytes"], "large verified payload bytes", 1) == logical_mib * 1024 ** 2,
            "large verified logical bytes or rows differ from partition oracle")
    integer(record["main_bytes"], "large main file lengths", 1)
    load_wall = duration(record["load_wall_ns"], "large load wall time")
    scan_wall = duration(record["scan_wall_ns"], "large scan wall time")
    wall = duration(record["wall_ns"], "large enclosing wall time")
    consolidation = integer(record["consolidate_ns"], "large consolidation duration", 0, 2 ** 63 - 1)
    require((engine == "consolidated") == (consolidation > 0), "large consolidation boundary differs")
    load_phases = sum(duration(record[name], name) for name in ("setup_ns", "load_ns", "commit_checkpoint_ns"))
    scan_phases = sum(duration(record[name], name) for name in ("scan_open_ns", "scan_ns", "verify_ns"))
    require(load_phases + consolidation <= load_wall and scan_phases <= scan_wall and
            load_wall + scan_wall <= wall and record["process_metrics"]["wall_ns"] == wall,
            "large phase containment differs")


def validate_samples(metrics, name, values):
    if not values:
        suffixes = ("samples", "median_ns", "min_ns", "max_ns", "p95_ns", "p99_ns",
                    "service_operations_per_second")
        require(all(name + "_" + suffix not in metrics for suffix in suffixes),
                f"metrics emitted for empty {name} sample population")
        return
    ordered = sorted(values)
    count = len(ordered)
    middle = count // 2
    median = ordered[middle] if count % 2 else (ordered[middle - 1] + ordered[middle]) / 2
    expected = {"samples": count, "median_ns": median, "min_ns": ordered[0], "max_ns": ordered[-1],
                "service_operations_per_second": 1e9 * count / sum(values)}
    for percentile, minimum in ((95, 20), (99, 100)):
        key = f"p{percentile}_ns"
        if count >= minimum:
            rank = (percentile * count + 99) // 100
            expected[key] = ordered[rank - 1]
        else:
            require(f"{name}_{key}" not in metrics, f"unadmitted percentile for {name}")
    for key, value in expected.items():
        require(metrics[name + "_" + key] == value, f"independent sample statistic differs for {name}_{key}")


def validate_derived(record, workload, metrics):
    # Reuse the versioned report metric inventory and check the independent
    # sample, row/byte and throughput formulas before accepting its summary.
    if workload == "scale":
        phases = record["phases"]
        checkpoint = phases["checkpoint"]["ns"] if phases["checkpoint"] else 0
        consolidation = phases["consolidate"]["ns"] if phases["consolidate"] else 0
        commit = phases["commit"]["ns"] + checkpoint
        load = phases["load"]["ns"]
        durable = load + commit
        complete = durable + consolidation
        require(metrics["commit_checkpoint_ns"] == commit and metrics["durable_load_ns"] == durable and
                metrics["complete_load_ns"] == complete, "derived durable scale intervals differ")
        for name, wall in (("load", load), ("durable_load", durable), ("complete_load", complete)):
            require(metrics[name + "_rows_per_second"] == record["rows"] * 1e9 / wall,
                    f"derived {name} throughput differs")
        require(metrics["main_bytes_per_row"] == record["main_bytes"] / record["rows"],
                "derived scale storage per row differs")
        for name, query in record["queries"].items():
            require(metrics[name + "_first_ns"] == query["first_ns"], f"first sample differs for {name}")
            validate_samples(metrics, name + "_warm", query["warm_samples_ns"])
    elif workload in ("crud", "analytic", "text"):
        for name, values in record["samples"].items():
            validate_samples(metrics, name, values)
    elif workload in ("read", "mixed"):
        wall = record["wall_ns"]
        for role in ("read", "write"):
            validate_samples(metrics, role, record[role + "_samples_ns"])
            validate_samples(metrics, role + "_busy", record[role + "_busy_samples_ns"])
            require(metrics[role + "_operations_per_second"] == record["completed_" + role + "s"] * 1e9 / wall,
                    f"derived {role} throughput differs")
        require(metrics["completed_operations_per_second"] ==
                (record["completed_reads"] + record["completed_writes"]) * 1e9 / wall,
                "derived concurrent throughput differs")
    elif workload == "large":
        payload = record["logical_payload_bytes"]
        require(metrics["logical_read_bytes_per_second"] == payload * 1e9 / record["scan_ns"] and
                metrics["logical_read_with_open_bytes_per_second"] == payload * 1e9 / record["scan_wall_ns"],
                "derived large logical byte throughput differs")
    require(all(type(value) in (int, float) and math.isfinite(value) and value >= 0
                for value in metrics.values()), "negative or nonfinite derived measurement")


def validate_record(oracle, record, workload, coords, engine,
                    native_contract=campaign.NATIVE_IMMEDIATE_CHECKPOINT):
    campaign.validate_process(record, require)
    integer(record["allocated_bytes"], "allocated fixture bytes", 1)
    if workload == "scale":
        validate_scale(oracle, record, engine, *map(int, coords))
    elif workload in ("crud", "analytic", "text"):
        validate_serial(oracle, record, int(coords[0]), int(coords[1]), workload)
    elif workload in ("read", "mixed", "recovery"):
        validate_concurrency(record, engine, workload, coords, native_contract)
    else:
        validate_large(record, engine, coords)
    metrics = campaign.measurements(record, workload)
    validate_derived(record, workload, metrics)
    return metrics


def validate_failure(output, record, ordinal):
    name = f"failure-{ordinal:04d}.txt"
    require(record.get("diagnostic") == name and set(record) ==
            {"profile", "pair", "position", "engine", "status", "diagnostic"},
            "failed trial exposes a successful measurement or incorrect diagnostic reference")
    diagnostic = regular(output / name)
    require(diagnostic.stat().st_size > 0, "failed trial diagnostic is empty")
    return name


def expected_summary(groups, expected_runs):
    yield EXPECTED_SUMMARY_HEADER
    for profile in sorted(expected_runs):
        if any(len(groups[(profile, engine)]) != expected_runs[profile] for engine in campaign.ENGINES):
            continue
        for engine in campaign.ENGINES:
            runs = groups[(profile, engine)]
            common = set.intersection(*(set(run) for run in runs))
            for name in sorted(common):
                values = [run[name] for run in runs]
                yield tuple(map(str, (profile, engine, len(runs), name, statistics.median(values),
                                      min(values), max(values))))


def validate_summary(output, groups, expected_runs):
    checked = 0
    with regular(output / "summary.csv").open("r", newline="", encoding="utf-8") as file:
        for expected in expected_summary(groups, expected_runs):
            line = bounded_line(file, "summary")
            row = next(csv.reader([line], strict=True), None) if line else None
            require(row is not None and tuple(row) == expected,
                    f"summary differs from retained observations at row {checked + 1}")
            checked += 1
        require(not bounded_line(file, "summary"), "summary includes extra or unmatched profile measurements")
    return checked - 1


def validate_campaign(output, build=None):
    require(output.is_dir() and not output.is_symlink(), "a retained evidence directory is required")
    oracle = runpy.run_path(str(campaign.ORACLE))
    environment = read_json(output / "environment.json")
    native_contract = environment.get("native_checkpoint_contract", campaign.NATIVE_IMMEDIATE_CHECKPOINT)
    settings, plan = parse_invocation(environment)
    source_files, checked_binaries, missing_binaries = validate_identity(output, environment, settings, plan,
                                                                         oracle, build)
    expected_runs = {}
    groups = defaultdict(list)
    prefixes = set()
    diagnostics = set()
    reference_identity = {}
    observations = accepted = failed = 0
    with (regular(output / "commands.jsonl").open("r", encoding="utf-8") as commands,
          gzip.open(regular(output / "raw.jsonl.gz"), "rt", encoding="utf-8") as raw):
        for workload, coords, repeats in plan:
            profile = profile_name(workload, coords)
            require(profile not in expected_runs, "duplicate profile in admitted plan")
            expected_runs[profile] = repeats
            for repeat in range(repeats):
                for position in range(len(campaign.ENGINES)):
                    engine = campaign.ENGINES[(repeat + position) % len(campaign.ENGINES)]
                    observations += 1
                    command_line = bounded_line(commands, "command")
                    record_line = bounded_line(raw, "observation")
                    require(command_line and record_line, f"missing retained trial {observations}")
                    argv = checked_json(command_line)
                    record = checked_json(record_line)
                    validate_command(argv, environment, settings, workload, coords, engine, prefixes)
                    require(isinstance(record, dict) and record.get("profile") == profile and
                            record.get("engine") == engine and integer(record["pair"], "pair", 1) == repeat + 1 and
                            integer(record["position"], "position") == position,
                            f"observation order or coordinates differ at trial {observations}")
                    if record.get("status") == "failed":
                        diagnostics.add(validate_failure(output, record, observations))
                        failed += 1
                    else:
                        require(record.get("status") == "ok", f"unadmitted result at trial {observations}")
                        metrics = validate_record(oracle, record, workload, coords, engine, native_contract)
                        if engine == "reference":
                            provenance = {}
                            if workload == "scale":
                                provenance = {"version": record["sql_version"], "source_id": record["sql_source_id"],
                                              "settings": record["settings"],
                                              "compile_options": record["compile_options"]}
                            elif workload in ("crud", "analytic", "text"):
                                provenance = {"version": record["reference_version"],
                                              "settings": record["reference_settings"]}
                            for name, value in provenance.items():
                                require(reference_identity.setdefault(name, value) == value,
                                        f"reference provenance changed between observations: {name}")
                        groups[(profile, engine)].append(metrics)
                        accepted += 1
        require(not bounded_line(commands, "command") and not bounded_line(raw, "observation"),
                "additional commands or observations outside the admitted plan")
    require({path.name for path in output.glob("failure-*.txt")} == diagnostics,
            "failure diagnostic inventory differs from raw records")
    matched = sum(all(len(groups[(profile, engine)]) == expected_runs[profile] for engine in campaign.ENGINES)
                  for profile in expected_runs)
    outcome = {"accepted": accepted, "failed": failed, "observations": observations,
               "matched_profiles": matched, "profiles": len(expected_runs)}
    published = read_json(output / "outcome.json")
    require(isinstance(published, dict) and set(published) == set(outcome) and
            all(type(published[name]) is int and published[name] == value for name, value in outcome.items()),
            "published campaign outcome differs from retained observations")
    summary_rows = validate_summary(output, groups, expected_runs)
    return {**outcome, "summary_rows_verified": summary_rows, "source_files_verified": source_files,
            "binary_digests_verified": checked_binaries, "binary_digests_unavailable": missing_binaries,
            "offline_validation": "verified"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="retained comparison output directory")
    parser.add_argument("--build", type=Path, help="explicit directory of retained measured binaries")
    args = parser.parse_args()
    try:
        result = validate_campaign(args.output, args.build)
    except (ValueError, KeyError, TypeError, OSError, EOFError, OverflowError, csv.Error, RecursionError,
            subprocess.SubprocessError) as error:
        print(f"Offline campaign validation failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps(result, sort_keys=True, allow_nan=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
