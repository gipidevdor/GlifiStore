#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run independent, bounded native SQL comparison profiles and retain their observations."""

import argparse
import csv
import gzip
import json
import math
import os
import runpy
import signal
import statistics
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

from reference_serial_oracle import validate_serial


ROOT = Path(__file__).resolve().parents[1]
ORACLE = ROOT / "engineering/evidence/native-v3-paged-reference-2026-12-13/run.py"
ENGINES = ("delta", "consolidated", "reference")
MIB = 1024 * 1024
NATIVE_IMMEDIATE_CHECKPOINT = "immediate-v0"
NATIVE_EXPLICIT_CHECKPOINT = "explicit-checkpoint-v1"
SOURCE_PATHS = ("CMakeLists.txt", "CMakePresets.json", "cmake", "grammar", "include", "src",
                "benchmarks", "engineering/reference_campaign.py",
                "engineering/reference_serial_oracle.py",
                str(ORACLE.relative_to(ROOT)))


def native_checkpoint_contract(source):
    # The exact source manifest covers this declaration. The native executable
    # also emits the same version, so a mismatched arm cannot select its own policy.
    path = source / "benchmarks/reference_concurrency.cpp"
    if not path.is_file() or path.is_symlink() or path.stat().st_size > MIB:
        raise ValueError("unsafe native checkpoint contract source")
    prefix = "constexpr std::string_view kNativeCheckpointContract ="
    declarations = [line.strip() for line in path.read_text(encoding="utf-8").splitlines()
                    if line.strip().startswith(prefix)]
    if not declarations:
        return NATIVE_IMMEDIATE_CHECKPOINT
    if declarations != [f'{prefix} "{NATIVE_EXPLICIT_CHECKPOINT}";']:
        raise ValueError("unrecognized native checkpoint contract declaration")
    return NATIVE_EXPLICIT_CHECKPOINT


def validate_concurrent_checkpoint(record, engine, workload, contract, require):
    require(contract in (NATIVE_IMMEDIATE_CHECKPOINT, NATIVE_EXPLICIT_CHECKPOINT),
            "unrecognized native checkpoint contract")
    explicit = engine != "reference" and contract == NATIVE_EXPLICIT_CHECKPOINT
    if explicit:
        require(record.get("native_checkpoint_contract") == contract,
                "native checkpoint observation differs from its measured source")
    else:
        require("native_checkpoint_contract" not in record, "unexpected native checkpoint observation version")
    checkpoint = record["checkpoint_ns"]
    require(type(checkpoint) is int and 0 <= checkpoint <= 2 ** 63 - 1 and
            (checkpoint > 0) == (engine == "reference" or (explicit and workload != "recovery")),
            "checkpoint boundary differs from the measured arm")
    require(type(record["wal_bytes"]) is int and record["wal_bytes"] == 0,
            "concurrent observation did not retire its final WAL")
    if workload == "recovery":
        wal = record["wal_before_reopen_bytes"]
        require(type(wal) is int and 0 <= wal <= 2 ** 64 - 1 and
                (wal > 0) == (engine == "reference" or explicit),
                "process-exit fixture WAL differs from the measured arm")
        if explicit:
            require(wal <= MIB and wal % (16 * 1024) == 0,
                    "native recovery did not retain the bounded aligned redo prefix")


def profiles(mode, large_mib):
    if mode == "smoke":
        return [("scale", ("1000", "3"), 1),
                *((workload, ("64", "2"), 1) for workload in ("crud", "analytic", "text")),
                ("read", ("64", "8", "2"), 1), ("mixed", ("64", "2", "2"), 1),
                ("recovery", ("64", "1", "1"), 1), ("large", ("32",), 1)]
    return [*(("scale", tuple(map(str, shape)), 3)
              for shape in ((1000, 3), (10000, 3), (10000, 30), (100000, 30), (1000000, 30))),
            *(("crud", (str(rows), str(ops)), 3) for rows, ops in ((1000, 100), (10000, 20), (100000, 3))),
            *(("analytic", (str(rows), str(ops)), 3) for rows, ops in ((1000, 20), (10000, 8), (100000, 3))),
            *(("text", (str(rows), str(ops)), 3) for rows, ops in ((1000, 100), (10000, 20))),
            *(("read", ("10000", "256", str(clients)), 3) for clients in (1, 2, 4, 8)),
            *(("mixed", ("10000", "32", str(clients)), 3) for clients in (2, 4, 8)),
            ("mixed", ("1000", "128", "2"), 3),
            *(("recovery", (str(rows), "1", "1"), 3) for rows in (1000, 10000)),
            ("large", ("32",), 1), *(([("large", (str(large_mib),), 1)] if large_mib > 32 else []))]


def binary_for(workload):
    if workload == "scale":
        return "glifistore_reference_scale"
    if workload in ("crud", "analytic", "text"):
        return "glifistore_reference_workloads"
    if workload == "large":
        return "glifistore_reference_large"
    return "glifistore_reference_concurrency"


def argument_vector(binary, engine, workload, coordinates, prefix):
    if workload == "scale":
        return [str(binary), engine, "durable", "single", *coordinates, str(prefix)]
    if workload == "large":
        return [str(binary), engine, *coordinates, str(prefix)]
    return [str(binary), engine, workload, *coordinates, str(prefix)]


def manifest(command, sha):
    names = command(("git", "ls-files", "-z", "--cached", "--others", "--exclude-standard",
                     "--", *SOURCE_PATHS), ROOT).split("\0")
    paths = sorted(set(name for name in names if name))
    for path in paths:
        if not (ROOT / path).is_file() or (ROOT / path).is_symlink():
            raise ValueError(f"unsafe source manifest member {path}")
    return "".join(f"{sha(ROOT / path)}  {path}\n" for path in paths)


def validate_process(record, require):
    metrics = record["process_metrics"]
    require(isinstance(metrics, dict) and metrics.get("scope") == "self_process" and
            type(metrics.get("wall_ns")) is int and 0 < metrics["wall_ns"] < 2 ** 63,
            "missing measured process boundary")
    integers = ("cpu_user_ns", "cpu_system_ns", "cpu_total_ns", "disk_read_bytes", "disk_write_bytes",
                "block_input_ops", "block_output_ops", "pageins", "context_switches",
                "current_rss_bytes", "peak_rss_bytes")
    for name in integers:
        require(type(metrics.get(name)) is int and 0 <= metrics[name] < 2 ** 64, f"invalid process counter {name}")
    for name in ("page_faults", "energy_nj"):
        require(name in metrics and (metrics[name] is None or
                (type(metrics[name]) is int and 0 <= metrics[name] < 2 ** 64)), f"invalid optional counter {name}")
    require(metrics["cpu_total_ns"] == metrics["cpu_user_ns"] + metrics["cpu_system_ns"], "invalid CPU sum")
    wall = metrics["wall_ns"]
    rates = {"cpu_utilization_percent": metrics["cpu_total_ns"] / wall * 100,
             "disk_read_bytes_per_second": metrics["disk_read_bytes"] / wall * 1e9,
             "disk_write_bytes_per_second": metrics["disk_write_bytes"] / wall * 1e9,
             "block_ops_per_second": (metrics["block_input_ops"] + metrics["block_output_ops"]) / wall * 1e9}
    if metrics["energy_nj"] is None:
        require("average_power_watts" in metrics and metrics["average_power_watts"] is None, "energy unavailable")
    else:
        rates["average_power_watts"] = metrics["energy_nj"] / wall
    for name, expected in rates.items():
        value = metrics.get(name)
        require(type(value) in (int, float) and math.isfinite(value) and value >= 0 and
                math.isclose(value, expected, rel_tol=1e-12, abs_tol=1e-15), f"invalid process rate {name}")
    require(metrics["current_rss_bytes"] <= metrics["peak_rss_bytes"], "invalid process RSS extent")


def validate_record(oracle, record, engine, workload, coordinates, scratch,
                    native_contract=NATIVE_IMMEDIATE_CHECKPOINT):
    require, number = oracle["require"], oracle["number"]
    require(record.get("engine") == engine and record.get("status") == "ok", "trial did not succeed")
    validate_process(record, require)
    if workload == "scale":
        rows, columns = map(int, coordinates)
        oracle["validate_scale"](record, engine, "durable", rows, columns, False, scratch)
        return
    require(record.get("workload") == ("large_partitioned_text" if workload == "large" else workload),
            "workload identity mismatch")
    if workload == "large":
        logical_mib = int(coordinates[0])
        require(record.get("oracle") == "verified" and record["logical_mib"] == logical_mib and
                record["logical_payload_bytes"] == logical_mib * MIB and record["partitions"] * 32 == logical_mib and
                record["rows"] == record["partitions"] * 256, "large dataset oracle mismatch")
        return
    require(record["rows"] == int(coordinates[0]), "workload row count mismatch")
    if workload in ("crud", "analytic", "text"):
        validate_serial(oracle, record, int(coordinates[0]), int(coordinates[1]), workload)
    else:
        require(record.get("oracle") == "verified" and record["operations_per_client"] == int(coordinates[1]) and
                record["participants"] == int(coordinates[2]), "concurrent outcome mismatch")
        validate_concurrent_checkpoint(record, engine, workload, native_contract, require)
        if workload != "recovery":
            attempts = 0
            for kind in ("read", "write"):
                for sample, counter in ((f"{kind}_samples_ns", f"completed_{kind}s"),
                                        (f"{kind}_busy_samples_ns", f"{kind}_busy")):
                    values = record[sample]
                    require(isinstance(values, list) and len(values) == number(record[counter], counter),
                            "missing concurrent sample population")
                    for value in values:
                        number(value, kind, 1)
                    attempts += len(values)
            require(attempts == record["participants"] * record["operations_per_client"], "attempt count mismatch")


def allocation(directory):
    return sum(path.stat().st_blocks * 512 for path in directory.rglob("*") if path.is_file())


def native_process(argv, timeout):
    # Recovery owns a child that may be stopped awaiting its parent. Terminate
    # only the newly created process group on timeout/cancellation.
    with subprocess.Popen(argv, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          text=True, start_new_session=True) as process:
        try:
            stdout, stderr = process.communicate(timeout=timeout)
        except BaseException:
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            process.communicate()
            raise
        if process.returncode != 0:
            raise subprocess.CalledProcessError(process.returncode, argv, stdout, stderr)
        return subprocess.CompletedProcess(argv, process.returncode, stdout, stderr)


def sample_metrics(metrics, name, samples):
    if not samples:
        return
    ordered = sorted(samples)
    count = len(ordered)
    metrics[f"{name}_samples"] = count
    metrics[f"{name}_median_ns"] = statistics.median(ordered)
    metrics[f"{name}_min_ns"] = ordered[0]
    metrics[f"{name}_max_ns"] = ordered[-1]
    metrics[f"{name}_service_operations_per_second"] = count * 1e9 / sum(ordered)
    # Empirical nearest-rank distributions. Keep small populations descriptive.
    for percentile, minimum in ((95, 20), (99, 100)):
        if count >= minimum:
            rank = (percentile * count + 99) // 100
            metrics[f"{name}_p{percentile}_ns"] = ordered[rank - 1]


def measurements(record, workload):
    metrics = {}
    for key, value in record.items():
        if (key.endswith(("_ns", "_bytes")) or key.startswith("completed_") or key.endswith("_busy")) and \
                type(value) in (int, float):
            metrics[key] = value
    metrics.update({f"process_{name}": value for name, value in record["process_metrics"].items()
                    if type(value) in (int, float)})
    metrics["process_energy_available"] = int(record["process_metrics"]["energy_nj"] is not None)
    metrics["process_faults_available"] = int(record["process_metrics"]["page_faults"] is not None)
    if record.get("main_bytes", 0) > 0:
        metrics["attributed_write_bytes_per_final_main_byte"] = (
            record["process_metrics"]["disk_write_bytes"] / record["main_bytes"])
    if workload == "scale":
        phases = record["phases"]
        for name, phase in phases.items():
            if phase:
                metrics[f"{name}_ns"] = phase["ns"]
                metrics[f"{name}_peak_rss_bytes"] = phase["peak_rss_bytes"]
        metrics["commit_checkpoint_ns"] = metrics["commit_ns"] + metrics.get("checkpoint_ns", 0)
        metrics["durable_load_ns"] = metrics["load_ns"] + metrics["commit_checkpoint_ns"]
        metrics["complete_load_ns"] = metrics["durable_load_ns"] + metrics.get("consolidate_ns", 0)
        for boundary in ("load", "durable_load", "complete_load"):
            metrics[f"{boundary}_rows_per_second"] = record["rows"] * 1e9 / metrics[f"{boundary}_ns"]
        metrics["main_bytes_per_row"] = record["main_bytes"] / record["rows"]
        for name, query in record["queries"].items():
            metrics[f"{name}_first_ns"] = query["first_ns"]
            sample_metrics(metrics, f"{name}_warm", query["warm_samples_ns"])
    elif workload in ("crud", "analytic", "text"):
        for name, values in record["samples"].items():
            sample_metrics(metrics, name, values)
    elif workload in ("read", "mixed"):
        for kind in ("read", "write"):
            sample_metrics(metrics, kind, record[f"{kind}_samples_ns"])
            sample_metrics(metrics, f"{kind}_busy", record[f"{kind}_busy_samples_ns"])
            metrics[f"{kind}_operations_per_second"] = record[f"completed_{kind}s"] * 1e9 / record["wall_ns"]
        metrics["completed_operations_per_second"] = (record["completed_reads"] + record["completed_writes"]) * \
            1e9 / record["wall_ns"]
    elif workload == "large":
        metrics["logical_read_bytes_per_second"] = record["logical_payload_bytes"] * 1e9 / record["scan_ns"]
        metrics["logical_read_with_open_bytes_per_second"] = record["logical_payload_bytes"] * 1e9 / record["scan_wall_ns"]
    return metrics


def run_trial(args, oracle, workload, coords, engine, output, commands, ordinal,
              native_contract=NATIVE_IMMEDIATE_CHECKPOINT):
    with tempfile.TemporaryDirectory(prefix="reference-campaign-", dir=args.scratch) as fresh:
        fixture = Path(fresh)
        argv = argument_vector(args.build / binary_for(workload), engine, workload, coords, fixture / "trial")
        print(json.dumps(argv), file=commands, flush=True)
        timeout = args.large_timeout if workload == "large" else args.timeout
        try:
            process = native_process(argv, timeout)
            if process.stderr.strip():
                raise ValueError(f"unexpected stderr: {process.stderr.strip()}")
            record = oracle["checked_json"](process.stdout)
            validate_record(oracle, record, engine, workload, coords, fixture, native_contract)
            record["allocated_bytes"] = allocation(fixture)
            return record, None
        except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError) as error:
            if isinstance(error, (subprocess.CalledProcessError, subprocess.TimeoutExpired)):
                detail = (error.stderr or error.stdout or "")
                if isinstance(detail, bytes):
                    detail = detail.decode("utf-8", errors="replace")
            else:
                detail = process.stdout if "process" in locals() else ""
            diagnostic = f"{error}\n{detail}"
            target = output / f"failure-{ordinal:04d}.txt"
            target.write_text(diagnostic, encoding="utf-8")
            return None, target.name


def summarize(output, groups, expected_runs):
    with (output / "summary.csv").open("x", newline="", encoding="utf-8") as file:
        writer = csv.writer(file, lineterminator="\n")
        writer.writerow(("profile", "engine", "runs", "metric", "median", "min", "max"))
        for profile in sorted(expected_runs):
            # Compare only fully observed matched profiles. Keep failure records in raw JSON.
            if any(len(groups[(profile, engine)]) != expected_runs[profile] for engine in ENGINES):
                continue
            for engine in ENGINES:
                runs = groups[(profile, engine)]
                names = set.intersection(*(set(run) for run in runs))
                for name in sorted(names):
                    values = [run[name] for run in runs]
                    writer.writerow((profile, engine, len(runs), name, statistics.median(values), min(values), max(values)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("build", "scratch", "output"):
        parser.add_argument("--" + name, required=True, type=lambda s: Path(s).resolve())
    parser.add_argument("--mode", choices=("smoke", "full"), default="full")
    parser.add_argument("--only", choices=("scale", "crud", "analytic", "text", "read", "mixed", "recovery", "large"))
    parser.add_argument("--large-mib", type=int, default=32, help="explicit logical large dataset, multiple of 32 MiB")
    parser.add_argument("--timeout", type=int, default=300)
    parser.add_argument("--large-timeout", type=int, default=3600)
    args = parser.parse_args()
    oracle = runpy.run_path(str(ORACLE))
    require, command, sha = (oracle[name] for name in ("require", "command", "sha"))
    require(command(("uname", "-s")) == "Darwin" and command(("uname", "-m")) == "arm64", "native Apple arm64 required")
    require(args.scratch.is_dir() and not args.output.exists(), "existing scratch and new output required")
    require(32 <= args.large_mib <= 32768 and args.large_mib % 32 == 0 and
            1 <= args.timeout <= 3600 and 1 <= args.large_timeout <= 7200, "unadmitted campaign bounds")
    plan = [entry for entry in profiles(args.mode, args.large_mib) if not args.only or entry[0] == args.only]
    selected_binaries = sorted({binary_for(workload) for workload, _, _ in plan})
    build = oracle["check_release"](ROOT, args.build / selected_binaries[0])
    binaries = {}
    for name in selected_binaries:
        binary = args.build / name
        require(command(("lipo", "-archs", str(binary))) == "arm64", "non-native benchmark")
        binaries[name] = oracle["binary_manifest"](binary)
    source = manifest(command, sha)
    native_contract = native_checkpoint_contract(ROOT)
    args.output.mkdir()
    source_path = args.output / "candidate-source-sha256.txt"
    source_path.write_text(source, encoding="utf-8")
    environment = {"git_head": command(("git", "rev-parse", "HEAD"), ROOT), "source_manifest_sha256": sha(source_path),
                   "build": build, "binaries": binaries, "compiler": command(("xcrun", "clang++", "--version")),
                   "host": command(("sysctl", "-n", "hw.model")), "ram_bytes": int(command(("sysctl", "-n", "hw.memsize"))),
                   "processors": int(command(("sysctl", "-n", "hw.ncpu"))), "macos": command(("sw_vers",)),
                   "volume": command(("df", "-P", str(args.scratch))).splitlines()[-1],
                   "plan": plan, "argv": list(sys.argv), "native_checkpoint_contract": native_contract}
    (args.output / "environment.json").write_text(json.dumps(environment, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    groups, expected_runs = defaultdict(list), {}
    ordinal = failures = accepted = 0
    with ((args.output / "commands.jsonl").open("x", encoding="utf-8") as commands,
          gzip.open(args.output / "raw.jsonl.gz", "xt", encoding="utf-8") as raw):
        for workload, coords, repeats in plan:
            profile = workload + "-" + "-".join(coords)
            expected_runs[profile] = repeats
            for repeat in range(repeats):
                for position, engine in enumerate(ENGINES[repeat % len(ENGINES):] + ENGINES[:repeat % len(ENGINES)]):
                    ordinal += 1
                    print(f"{profile} {repeat + 1}/{repeats} {engine}", flush=True)
                    record, diagnostic = run_trial(args, oracle, workload, coords, engine, args.output,
                                                   commands, ordinal, native_contract)
                    metadata = {"profile": profile, "pair": repeat + 1, "position": position, "engine": engine}
                    if record is None:
                        failures += 1
                        entry = metadata | {"status": "failed", "diagnostic": diagnostic}
                    else:
                        accepted += 1
                        groups[(profile, engine)].append(measurements(record, workload))
                        entry = metadata | record
                    print(json.dumps(entry, allow_nan=False, sort_keys=True), file=raw, flush=True)
    require(manifest(command, sha) == source, "measured sources changed during campaign")
    for name, identity in binaries.items():
        require(sha(args.build / name) == identity["sha256"], "benchmark binary changed during campaign")
    summarize(args.output, groups, expected_runs)
    outcome = {"accepted": accepted, "failed": failures, "observations": ordinal,
               "matched_profiles": sum(all(len(groups[(p, e)]) == expected_runs[p] for e in ENGINES) for p in expected_runs),
               "profiles": len(expected_runs)}
    (args.output / "outcome.json").write_text(json.dumps(outcome, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(outcome), flush=True)
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
