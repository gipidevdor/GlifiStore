#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

import hashlib
import json
import pathlib
import re
import shutil
import statistics
import subprocess
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parent
ROWS = (10_000, 100_000)
PAIRS = (("prior", "candidate"), ("candidate", "prior"),
         ("prior", "candidate"), ("candidate", "prior"))
RSS = re.compile(r"^\s*(\d+)\s+maximum resident set size\s*$", re.MULTILINE)
REAL = re.compile(r"^real\s+([0-9.]+)\s*$", re.MULTILINE)


def run(args):
    with (ROOT / "commands.jsonl").open("a", encoding="utf-8") as log:
        log.write(json.dumps([str(value) for value in args]) + "\n")
    return subprocess.run(args, cwd=ROOT, text=True, capture_output=True, check=True)


def sha(path):
    result = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def measure():
    observed = ROOT / "measured"
    observed.mkdir(exist_ok=True)
    raw = ROOT / "measurements.jsonl"
    for rows in ROWS:
        seed = ROOT / "fixtures" / f"{rows}.gsdb"
        wal = pathlib.Path(str(seed) + ".wal")
        seed_sha = sha(seed)
        wal_sha = sha(wal) if wal.exists() else None
        for pair, order in enumerate(PAIRS, start=1):
            for variant in order:
                item = f"{rows}-{pair}-{variant}"
                database = observed / f"{item}.gsdb"
                shutil.copyfile(seed, database)
                if wal_sha is not None:
                    shutil.copyfile(wal, pathlib.Path(str(database) + ".wal"))
                assert sha(database) == seed_sha
                start = time.perf_counter_ns()
                result = run(["/usr/bin/time", "-lp", ROOT / f"{variant}-probe", "append",
                              database, str(rows)])
                process_wall_ns = time.perf_counter_ns() - start
                (observed / f"{item}.time.txt").write_text(result.stderr, encoding="utf-8")
                parsed = json.loads(result.stdout)
                if parsed["acknowledged_rows"] != [1, 1]:
                    raise RuntimeError(f"wrong INSERT result in {item}")
                rss = RSS.search(result.stderr)
                real = REAL.search(result.stderr)
                if not rss or not real:
                    raise RuntimeError(f"native time output missing fields in {item}")
                finding = {"fixture_rows": rows, "columns": 8, "pair": pair, "variant": variant,
                           "variant_order": list(order), "fixture_sha256": seed_sha,
                           "fixture_wal_sha256": wal_sha, "process_wall_ns": process_wall_ns,
                           "native_time_real_seconds": real.group(1), "peak_rss_bytes": int(rss.group(1)),
                           **parsed}
                with raw.open("a", encoding="utf-8") as data:
                    data.write(json.dumps(finding) + "\n")
    print("quiet timing window complete", flush=True)


def digest(rows):
    result = 14_695_981_039_346_656_037
    for row in range(rows):
        for column in range(8):
            cell = row if column == 0 else (row * (column * 17 + 3) + column * 127) % 1_000_003 - 500_001
            for byte in cell.to_bytes(8, "little", signed=True):
                result = ((result ^ byte) * 1_099_511_628_211) % (1 << 64)
    return f"{result:x}"


def verify():
    raw = [json.loads(line) for line in (ROOT / "measurements.jsonl").read_text().splitlines()]
    digest_by_rows = {rows: digest(rows + 2) for rows in ROWS}
    with (ROOT / "exact-verified.jsonl").open("w", encoding="utf-8") as out:
        for record in raw:
            rows = record["fixture_rows"]
            variant = record["variant"]
            name = f"{rows}-{record['pair']}-{variant}.gsdb"
            entry = ROOT / "measured" / name
            result = run([ROOT / f"{variant}-probe", "verify", entry, str(rows + 2)])
            oracle = json.loads(result.stdout)
            expected = {"rows": rows + 2, "columns": 8, "fnv1a64": digest_by_rows[rows]}
            if oracle != expected:
                raise RuntimeError(f"rows or exact digest differs after reopen in {name}")
            out.write(json.dumps({**record, "exact_reopened": oracle}) + "\n")
    if len(raw) != len(ROWS) * len(PAIRS) * 2:
        raise RuntimeError("paired sample count differs")

    metrics = ["open_ns", "first_ns", "second_ns", "process_wall_ns", "peak_rss_bytes"]
    summary = {}
    for rows in ROWS:
        summary[rows] = {}
        for variant in ("prior", "candidate"):
            samples = [record for record in raw if record["fixture_rows"] == rows and record["variant"] == variant]
            summary[rows][variant] = {metric: statistics.median(sample[metric] for sample in samples)
                                      for metric in metrics}
            summary[rows][variant]["exact_reopened_digest"] = digest_by_rows[rows]
    result = json.dumps(summary, indent=2)
    (ROOT / "summary.json").write_text(result + "\n", encoding="utf-8")
    print(result)


if __name__ == "__main__":
    if len(sys.argv) != 2 or sys.argv[1] not in ("measure", "verify"):
        raise SystemExit("usage: run_pair.py measure|verify")
    (measure if sys.argv[1] == "measure" else verify)()
