#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Paired same-image native reclamation experiment with exact post-reopen row and file oracles."""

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


SIZES = (10_000, 100_000)
PAIRS = 5
METRICS = ("wall_ns", "cpu_total_ns", "disk_read_bytes", "disk_write_bytes", "peak_rss_bytes")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            sha.update(chunk)
    return sha.hexdigest()


def run(command, commands):
    print(json.dumps([str(part) for part in command]), file=commands, flush=True)
    completed = subprocess.run(command, check=True, capture_output=True, text=True, timeout=300)
    require(not completed.stderr.strip(), "unexpected native probe diagnostic")
    return json.loads(completed.stdout)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("prior", "candidate", "scratch", "output"):
        parser.add_argument("--" + option, required=True, type=Path)
    args = parser.parse_args()
    binaries = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    require(binaries["prior"] != binaries["candidate"], "the two native probes must be distinct")
    args.output.mkdir()
    with (tempfile.TemporaryDirectory(prefix="reclamation-paired-", dir=args.scratch) as fresh,
          (args.output / "reclamation-commands.jsonl").open("x") as commands,
          (args.output / "reclamation-raw.jsonl").open("x") as raw,
          (args.output / "reclamation-summary.csv").open("x", newline="") as summary):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("rows", "pairs", "metric", "prior_median", "candidate_median",
                         "median_candidate_over_prior", "min_candidate_over_prior", "max_candidate_over_prior"))
        root = Path(fresh)
        for rows in SIZES:
            seed = root / f"seed-{rows}.gsdb"
            seed_wal = Path(str(seed) + ".wal")
            setup = run([binaries["prior"], "setup", seed, str(rows)], commands)
            require(setup["rows"] == rows and setup["columns"] == 30 and seed_wal.stat().st_size == 0,
                    "setup does not match the admitted image")
            samples = {arm: [] for arm in binaries}
            for pair in range(PAIRS):
                order = ("prior", "candidate") if pair % 2 == 0 else ("candidate", "prior")
                files = {}
                records = {}
                for arm in order:
                    trial = root / f"trial-{rows}-{pair}-{arm}.gsdb"
                    trial_wal = Path(str(trial) + ".wal")
                    shutil.copyfile(seed, trial)
                    shutil.copyfile(seed_wal, trial_wal)
                    record = run([binaries[arm], "run", trial, str(rows), "255"], commands)
                    require(record["rows"] == rows and record["columns"] == 30 and record["reclaimed"] == 255 and
                            record["main_before_bytes"] == setup["main_bytes"] and trial_wal.stat().st_size == 0,
                            "the reclamation count, extent or WAL differs")
                    require(all(type(record["process_metrics"][metric]) is int and record["process_metrics"][metric] >= 0
                                for metric in METRICS), "invalid native process metrics")
                    files[arm] = trial
                    records[arm] = record
                    samples[arm].append(record["process_metrics"])
                require(filecmp.cmp(files["prior"], files["candidate"], shallow=False), "main bytes differ after reclaim")
                exact_sha = digest(files["prior"])
                for arm in order:
                    raw_record = records[arm] | {"arm": arm, "pair": pair + 1, "main_sha256": exact_sha,
                                                 "seed_sha256": digest(seed)}
                    print(json.dumps(raw_record), file=raw, flush=True)
                    files[arm].unlink()
                    Path(str(files[arm]) + ".wal").unlink()
            for metric in METRICS:
                before = [sample[metric] for sample in samples["prior"]]
                after = [sample[metric] for sample in samples["candidate"]]
                ratios = [new / old for old, new in zip(before, after)] if all(before) else []
                writer.writerow((rows, PAIRS, metric, statistics.median(before), statistics.median(after),
                                 statistics.median(ratios) if ratios else "", min(ratios) if ratios else "",
                                 max(ratios) if ratios else ""))
            seed.unlink()
            seed_wal.unlink()
    print(json.dumps({"accepted": len(SIZES) * PAIRS * 2, "pairs": len(SIZES) * PAIRS,
                      "exact_main_bytes": True, "probe_sha256": {arm: digest(binary) for arm, binary in binaries.items()}}))


if __name__ == "__main__":
    main()
