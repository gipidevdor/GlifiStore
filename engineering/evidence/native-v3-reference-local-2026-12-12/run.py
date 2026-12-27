#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect one durable scale campaign with exact result checks and isolated processes."""

import argparse
from datetime import datetime, timezone
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
from time import perf_counter_ns


ENGINES = ("delta", "consolidated", "reference")
SHAPES = ((10_000, 30), (100_000, 30), (300_000, 30), (1_000_000, 30),
          (100_000, 10), (1_000_000, 10))
WORKLOADS = {"count", "filtered_sum", "grouped_count", "point", "wide_page", "equi_join"}
OMISSION = "native derived self-join exceeds the statement work budget"


def launch(command, timeout):
    return subprocess.run(command, check=True, capture_output=True, text=True, timeout=timeout).stdout


def command_text(*command):
    return launch(command, 30).strip()


def checksum(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def manifest(binary):
    return {"path": str(binary), "sha256": checksum(binary),
            "linkage": command_text("otool", "-L", str(binary))}


def write_jsonl(path, records):
    payload = "".join(json.dumps(row, separators=(",", ":"), allow_nan=False) + "\n" for row in records)
    path.write_bytes(gzip.compress(payload.encode(), mtime=0))


def scale_trial(binary, scratch_parent, engine, rows, columns, ordinal, repeat, oracle):
    label = f"{ordinal}/54 {rows} × {columns} {engine} sample {repeat}"
    print(label, flush=True)
    with tempfile.TemporaryDirectory(prefix="trial-", dir=scratch_parent) as scratch:
        prefix = Path(scratch) / "trial"
        args = [str(binary), engine, "durable", "single", str(rows), str(columns), str(prefix)]
        started = perf_counter_ns()
        try:
            observation = json.loads(launch(args, 150))
        except subprocess.CalledProcessError as error:
            raise RuntimeError(f"{label} exited with {error.returncode}: {error.stderr.strip()}") from error
        wall_ns = perf_counter_ns() - started
        if engine != "reference":
            with (Path(scratch) / "trial-0.db").open("rb") as database:
                if database.read(8) != b"GLIFR003":
                    raise RuntimeError(f"{label} did not write a native V3 database")
        cleanup_bytes = sum(path.stat().st_blocks * 512 for path in Path(scratch).iterdir())
    required = {"engine": engine, "rows": rows, "columns": columns, "mode": "durable",
                "layout": "single", "status": "ok", "committed_rows": rows, "shards": 1, "wal_bytes": 0}
    if any(observation.get(key) != value for key, value in required.items()):
        raise RuntimeError(f"{label} produced unexpected coordinates or durable state")
    omitted = {"equi_join": OMISSION} if rows == 1_000_000 else {}
    if set(observation["queries"]) != WORKLOADS.difference(omitted):
        raise RuntimeError(f"{label} emitted a different workload")
    values = {name: (query["rows"], query["digest"]) for name, query in observation["queries"].items()}
    if oracle.setdefault((rows, columns), values) != values:
        raise RuntimeError(f"{label} emitted different query digests")
    return observation | {"repeat": repeat, "schedule_index": ordinal, "exit_code": 0,
                          "process_wall_ns": wall_ns, "omitted_queries": omitted,
                          "scratch_allocated_bytes": cleanup_bytes}


def point_trials(binary, scratch_parent):
    for rows in (10_000, 100_000):
        print(f"Durable point update, {rows} rows", flush=True)
        args = [str(binary), "--mode", "file", "--workload", "point-update",
                "--rows", str(rows), "--samples", "3", "--directory", str(scratch_parent)]
        for line in launch(args, 90).splitlines():
            yield json.loads(line)


def collect(args):
    tools = {role: manifest(binary) for role, binary in
             (("scale", args.scale), ("scale_with_omission", args.admitted_scale), ("point", args.point))}
    context = {
        "observed_at_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "host": command_text("sw_vers"),
        "architecture": command_text("uname", "-m"),
        "cpu": command_text("sysctl", "-n", "machdep.cpu.brand_string"),
        "logical_cpu_count": int(command_text("sysctl", "-n", "hw.logicalcpu")),
        "memory_bytes": int(command_text("sysctl", "-n", "hw.memsize")),
        "compiler": command_text("xcrun", "clang++", "--version"),
        "git_head": command_text("git", "rev-parse", "HEAD"),
        "git_dirty": bool(command_text("git", "status", "--porcelain")),
        "process_repeats": 3,
        "glifistore_scale_worker_cap": min(8, int(command_text("sysctl", "-n", "hw.logicalcpu"))),
        "binaries": tools,
    }
    oracle = {}
    observations = []
    for case, (rows, columns) in enumerate(SHAPES):
        binary = args.admitted_scale if rows == 1_000_000 else args.scale
        for repeat in range(1, 4):
            start = (case + repeat - 1) % len(ENGINES)
            for engine in ENGINES[start:] + ENGINES[:start]:
                observations.append(scale_trial(binary, args.scratch, engine, rows, columns,
                                                len(observations) + 1, repeat, oracle))
    point = list(point_trials(args.point, args.scratch))
    for role, binary in (("scale", args.scale), ("scale_with_omission", args.admitted_scale),
                         ("point", args.point)):
        if checksum(binary) != tools[role]["sha256"]:
            raise RuntimeError(f"{role} executable changed during the campaign")
    write_jsonl(args.output / "raw.jsonl.gz", observations)
    write_jsonl(args.output / "point-updates.jsonl.gz", point)
    context["scale_process_count"] = len(observations)
    context["scale_scratch_bytes_removed"] = sum(row["scratch_allocated_bytes"] for row in observations)
    (args.output / "environment.json").write_text(json.dumps(context, indent=2) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("scale", "admitted-scale", "point", "scratch", "output"):
        parser.add_argument("--" + name, required=True, type=lambda value: Path(value).resolve())
    collect(parser.parse_args())


if __name__ == "__main__":
    main()
