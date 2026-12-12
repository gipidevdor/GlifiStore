#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect paired scale trials in fresh native processes."""

import argparse
from contextlib import contextmanager
from dataclasses import dataclass
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from time import perf_counter_ns


DIRECTORY = Path(__file__).resolve().parent
ROOT = DIRECTORY.parents[2]
ENGINES = ("delta", "consolidated", "reference")
MODES = ("memory", "durable")
SINGLE_ROWS = {
    3: (1000, 10000, 33333, 100000, 100001, 300000, 1000000),
    10: (1000, 10000, 100000, 1000000),
    30: (1000, 10000, 33333, 33334, 100000, 300000, 1000000),
}
PARTITIONED_ROWS = (100000, 300000, 1000000)
BOUNDARY_TRIALS = {(100001, 3), (33334, 30)}
MAX_TABLE_ROWS = 100000
MAX_CATALOG_CELLS = 1000000
SHARD_ROWS = 33000
WORKLOADS = {"count", "filtered_sum", "grouped_count", "point", "wide_page", "equi_join"}


@dataclass(frozen=True)
class Case:
    mode: str
    layout: str
    rows: int
    columns: int

    def coordinates(self, engine):
        return {"engine": engine, "mode": self.mode, "layout": self.layout,
                "rows": self.rows, "columns": self.columns}

    def limit_reason(self):
        if self.layout == "partitioned":
            return None
        row_limit = self.rows > MAX_TABLE_ROWS
        cell_limit = self.rows * self.columns > MAX_CATALOG_CELLS
        if row_limit and cell_limit:
            return "row_and_cell_limit"
        if row_limit:
            return "row_limit"
        if cell_limit:
            return "cell_limit"
        return None


def matrix(smoke):
    if smoke:
        return [Case("memory", "single", 1000, 3),
                Case("durable", "single", 1000, 30),
                Case("memory", "single", 33334, 30),
                Case("durable", "partitioned", 100000, 30)]
    single = [Case(mode, "single", rows, columns)
              for columns, sizes in SINGLE_ROWS.items() for rows in sizes for mode in MODES]
    partitioned = [Case(mode, "partitioned", rows, 30) for rows in PARTITIONED_ROWS for mode in MODES]
    return single + partitioned


@contextmanager
def atomic_output(path):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", newline="\n", delete=False,
                                     prefix=f".{path.name}.", suffix=".tmp", dir=path.parent) as output:
        temporary = Path(output.name)
        try:
            yield output
            output.close()
            temporary.replace(path)
        finally:
            temporary.unlink(missing_ok=True)


def text_command(*argv):
    return subprocess.check_output(argv, cwd=ROOT, encoding="utf-8", timeout=30).strip()


def binary_digest(binary):
    digest = hashlib.sha256()
    with binary.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def environment(binary, repeats, timeout, smoke):
    return {
        "recorded_at_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "sw_vers": text_command("sw_vers"),
        "architecture": text_command("uname", "-m"),
        "cpu": text_command("sysctl", "-n", "machdep.cpu.brand_string"),
        "memory_bytes": int(text_command("sysctl", "-n", "hw.memsize")),
        "physical_cpu_count": int(text_command("sysctl", "-n", "hw.physicalcpu")),
        "logical_cpu_count": int(text_command("sysctl", "-n", "hw.logicalcpu")),
        "compiler": text_command("xcrun", "clang++", "--version"),
        "sdk_version": text_command("xcrun", "--show-sdk-version"),
        "cmake_version": text_command("cmake", "--version"),
        "ninja_version": text_command("ninja", "--version"),
        "git_head": text_command("git", "rev-parse", "HEAD"),
        "git_dirty": bool(text_command("git", "status", "--porcelain=v1", "--untracked-files=normal")),
        "runner": str(binary),
        "runner_sha256": binary_digest(binary),
        "runner_linkage": text_command("otool", "-L", str(binary)),
        "process_repeats": repeats,
        "timeout_seconds_per_process": timeout,
        "smoke": smoke,
    }


def reject_nonfinite(value):
    raise ValueError(f"nonfinite JSON value {value}")


def run_process(binary, case, engine, expected_status, repeat, schedule_index, scratch_parent, timeout):
    coordinates = case.coordinates(engine)
    label = f"{case.mode}/{case.layout} {case.rows}×{case.columns} {engine} repeat {repeat}"
    print(f"[{schedule_index}] {label}", file=sys.stderr, flush=True)
    with tempfile.TemporaryDirectory(prefix="gfs-reference-scale-", dir=scratch_parent) as scratch:
        command = [str(binary), engine, case.mode, case.layout, str(case.rows), str(case.columns),
                   str(Path(scratch) / "trial")]
        start = perf_counter_ns()
        child = subprocess.run(command, cwd=ROOT, capture_output=True, encoding="utf-8", timeout=timeout)
        process_wall_ns = perf_counter_ns() - start
    if child.returncode != 0:
        diagnostic = (child.stderr or child.stdout).strip()
        raise RuntimeError(f"{label} exited with {child.returncode}: {diagnostic}")
    try:
        record = json.loads(child.stdout, parse_constant=reject_nonfinite)
    except ValueError as error:
        raise RuntimeError(f"{label} produced invalid JSON: {error}") from error
    if not isinstance(record, dict) or any(type(record.get(key)) is not type(expected) or
                                           record[key] != expected for key, expected in coordinates.items()):
        raise RuntimeError(f"{label} produced mismatched coordinates")
    if record.get("status") != expected_status:
        raise RuntimeError(f"{label} returned {record.get('status')!r}, expected {expected_status!r}")
    driver_fields = {"repeat": repeat, "schedule_index": schedule_index, "exit_code": child.returncode,
                     "process_wall_ns": process_wall_ns}
    if driver_fields.keys() & record.keys():
        raise RuntimeError(f"{label} produced reserved driver fields")
    return record | driver_fields


def write_record(output, record):
    output.write(json.dumps(record, ensure_ascii=False, allow_nan=False, separators=(",", ":")) + "\n")


def check_observation(case, record, oracle):
    label = case.coordinates(record["engine"])
    shards = (case.rows + SHARD_ROWS - 1) // SHARD_ROWS if case.layout == "partitioned" else 1
    if record.get("shards") != shards or record.get("peak_rss_bytes", 0) <= 0:
        raise RuntimeError(f"missing resident-memory or shard observation for {label}")
    if record["status"] == "limit":
        limit = min(MAX_TABLE_ROWS, MAX_CATALOG_CELLS // case.columns)
        if record.get("committed_rows") != 0 or record.get("accepted_before_rejection") != limit:
            raise RuntimeError(f"incorrect rejection state for {label}")
        return
    if record.get("committed_rows") != case.rows or record["queries"].keys() != WORKLOADS:
        raise RuntimeError(f"incomplete successful observation for {label}")
    actual = {name: (value["rows"], value["digest"]) for name, value in record["queries"].items()}
    if any(len(value["warm_samples_ns"]) != 5 for value in record["queries"].values()):
        raise RuntimeError(f"incorrect latency sample count for {label}")
    if actual != oracle.setdefault(case, actual):
        raise RuntimeError(f"query digests differ across observed engines or repeats for {label}")


def collect(args):
    repeats = 1 if args.smoke else 3
    metadata = environment(args.binary, repeats, args.timeout, args.smoke)
    first_records = {}
    oracle = {}
    schedule_index = 0
    inferred_count = 0
    with atomic_output(args.output) as raw:
        for case_index, case in enumerate(matrix(args.smoke)):
            limit_reason = case.limit_reason()
            witness_limit = limit_reason and (case.rows, case.columns) in BOUNDARY_TRIALS
            for repeat in range(1, repeats + 1):
                start = (case_index + repeat - 1) % len(ENGINES)
                for engine in ENGINES[start:] + ENGINES[:start]:
                    native_limit = engine != "reference" and limit_reason
                    if native_limit and repeat > 1:
                        continue
                    if native_limit and not witness_limit:
                        write_record(raw, case.coordinates(engine) | {"status": "not_admitted",
                                                                     "limit_reason": limit_reason})
                        inferred_count += 1
                        continue
                    schedule_index += 1
                    record = run_process(args.binary, case, engine, "limit" if native_limit else "ok",
                                         repeat, schedule_index, args.scratch_parent, args.timeout)
                    check_observation(case, record, oracle)
                    first_records.setdefault(engine, record)
                    write_record(raw, record)
        metadata["first_native_record_by_engine"] = first_records
        metadata["process_count"] = schedule_index
        metadata["inferred_count"] = inferred_count
        with atomic_output(args.environment) as provenance:
            json.dump(metadata, provenance, ensure_ascii=False, allow_nan=False, indent=2)
            provenance.write("\n")
    print(f"Wrote {schedule_index} measured and {inferred_count} inferred records to {args.output}",
          file=sys.stderr)


def parse_arguments():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=ROOT / "build" / "glifistore_reference_scale")
    parser.add_argument("--output", type=Path, help="destination for raw JSONL observations")
    parser.add_argument("--environment", type=Path, help="destination for JSON provenance")
    parser.add_argument("--scratch-parent", type=Path, default=Path(tempfile.gettempdir()))
    parser.add_argument("--timeout", type=int, default=240, help="seconds allowed per process")
    parser.add_argument("--smoke", action="store_true", help="run a small matrix once per backend")
    args = parser.parse_args()
    if args.smoke and (args.output is None or args.environment is None):
        parser.error("--smoke requires explicit --output and --environment destinations")
    args.binary = args.binary.resolve()
    args.output = (args.output or DIRECTORY / "raw.jsonl").resolve()
    args.environment = (args.environment or DIRECTORY / "environment.json").resolve()
    args.scratch_parent = args.scratch_parent.resolve()
    if args.output == args.environment or args.binary in (args.output, args.environment):
        parser.error("the executable, raw output and environment paths must be distinct")
    if not args.binary.is_file() or not os.access(args.binary, os.X_OK):
        parser.error(f"not an executable file: {args.binary}")
    if not args.scratch_parent.is_dir():
        parser.error(f"scratch parent is not an existing directory: {args.scratch_parent}")
    if args.timeout <= 0:
        parser.error("--timeout must be positive")
    return args


def main():
    try:
        collect(parse_arguments())
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        print(f"Reference scale campaign failed: {error}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("Reference scale campaign interrupted", file=sys.stderr)
        return 130
    return 0


if __name__ == "__main__":
    sys.exit(main())
