#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Paired native private-row planner and durable publication phase measurements."""

import argparse
import csv
from datetime import datetime
import gzip
import json
import os
from pathlib import Path
import runpy
import shutil
from statistics import median
import subprocess
import sys
from tempfile import TemporaryDirectory


CASES = ((1_000, 5), (100_000, 5), (1_000_000, 3))
ARMS = ("prior", "candidate")
PHASES = ("staging", "plan", "publish")
METRICS = tuple(f"{phase}_{quantity}" for phase in PHASES
                for quantity in ("ns", "rss_bytes", "peak_rss_bytes")) + ("commit_ns", "page_count", "main_bytes")
SUPPORT = "engineering/evidence/native-v3-inline-text-2026-12-15/paired-text.py"


def link(args, arm, temporary, support, oracle):
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    root = getattr(args, arm + "_source")
    build = getattr(args, arm + "_build")
    release = oracle["check_release"](root, build / "glifistore_reference_scale")
    directory = temporary / arm
    directory.mkdir()
    source = directory / "private-planner.cpp"
    shutil.copyfile(args.probe, source)
    binary = directory / "private-planner"
    adapter = (sys.executable, "-B", str(args.repo / support["ADAPTER"]), str(build), str(source), str(binary))
    archives = {name: digest(build / name) for name in support["ARCHIVES"]}
    for name in archives:
        require(command(("lipo", "-archs", str(build / name))) == "arm64", "non-native archive")
    subprocess.run(adapter, check=True, timeout=120)
    argv_path = source.with_suffix(".build-argv.json")
    argv = json.loads(argv_path.read_text(encoding="utf-8"))
    require("-O3" in argv and "-DNDEBUG" in argv and "-std=c++23" in argv and
            not any("GLIFISTORE_VFS_FAULT_TESTING" in flag for flag in argv), "unexpected probe flags")
    require(all(argv.count(str(build / name)) == 1 for name in support["ARCHIVES"]), "different archives")
    require(command(("lipo", "-archs", str(binary))) == "arm64", "non-native probe")
    require(archives == {name: digest(build / name) for name in archives}, "archives changed while linking")
    support["write_json"](args.output / f"planner-{arm}-link-argv.json", argv)
    manifest_path = args.output / f"planner-{arm}-source-sha256.txt"
    manifest_path.write_text(support["source_manifest"](root, command, digest), encoding="utf-8")
    # Build paths and the embedded dirty-status flag identify the two source owners.
    normalized = [arg.replace(str(root), "{source}").replace(str(build), "{build}")
                  .replace(str(directory), "{probe}") for arg in argv
                  if not arg.startswith("-DGLIFISTORE_SQLCMP_DIRTY=")]
    return binary, {
        "source": str(root), "revision": command(("git", "rev-parse", "HEAD"), root),
        "source_manifest_sha256": digest(manifest_path), "release": release,
        "compile_commands_sha256": digest(build / "compile_commands.json"), "archives": archives,
        "binary": oracle["binary_manifest"](binary), "normalized_link_argv": normalized,
    }


def observe(binary, rows, directory, commands, oracle):
    require, number, digest = (oracle[key] for key in ("require", "number", "sha"))
    main = directory / "trial.gsdb"
    argv = (str(binary), str(main), str(rows))
    print(json.dumps({"argv": argv, "TMPDIR": str(directory)}), file=commands, flush=True)
    process = subprocess.run(argv, capture_output=True, text=True, timeout=240,
                             env=dict(os.environ, TMPDIR=str(directory)))
    require(process.returncode == 0 and not process.stderr.strip(),
            f"probe status {process.returncode}\n{process.stdout}\n{process.stderr}")
    record = oracle["checked_json"](process.stdout)
    require((record["oracle"], record["rows"], record["cols"]) ==
            ("all_cells_and_three_keys_exact", rows, 30), "probe shape or exact result oracle differs")
    record["commit_ns"] = number(record["plan_ns"], "plan ns", 1) + number(record["publish_ns"], "publish ns", 1)
    for metric in METRICS:
        number(record[metric], metric, 1)
    prior_peak = 0
    for phase in PHASES:
        peak = record[f"{phase}_peak_rss_bytes"]
        require(peak >= record[f"{phase}_rss_bytes"] and peak >= prior_peak, "invalid phase RSS high-water mark")
        prior_peak = peak
    wal = Path(str(main) + ".wal")
    require(main.is_file() and wal.is_file() and main.stat().st_size == record["main_bytes"] and
            wal.stat().st_size == 0, "durable extent or WAL differs")
    record["main_sha256"] = digest(main)
    record["wal_sha256"] = digest(wal)
    return record


def collect(args, binaries, oracle):
    require = oracle["require"]
    with (
        (args.output / "planner-commands.jsonl").open("x", encoding="utf-8") as commands,
        gzip.open(args.output / "planner-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "planner-summary.csv").open("x", encoding="utf-8") as summary,
    ):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("rows", "columns", "pairs", "metric", "prior_median", "candidate_median",
                         "paired_ratio_median", "min_ratio", "max_ratio"))
        for rows, pairs in CASES:
            records = {arm: [] for arm in ARMS}
            witness = None
            for pair in range(1, pairs + 1):
                order = ARMS if pair % 2 else ARMS[::-1]
                for position, arm in enumerate(order):
                    print(f"private planner {rows:,} x 30: {arm}, pair {pair}/{pairs}", flush=True)
                    # No observation leaves a durable database or scratch extent behind.
                    with TemporaryDirectory(prefix="private-planner-trial-", dir=args.scratch) as fresh:
                        record = observe(binaries[arm], rows, Path(fresh), commands, oracle)
                    identity = (record["main_bytes"], record["page_count"], record["main_sha256"], record["wal_sha256"])
                    if witness is None:
                        witness = identity
                    require(identity == witness, "durable byte oracle differs between processes")
                    records[arm].append(record)
                    print(json.dumps(record | {"arm": arm, "pair": pair, "position": position},
                                     sort_keys=True, allow_nan=False), file=raw, flush=True)
            for metric in METRICS:
                before, after = ([record[metric] for record in records[arm]] for arm in ARMS)
                ratios = [right / left for left, right in zip(before, after)]
                writer.writerow((rows, 30, pairs, metric, median(before), median(after), median(ratios),
                                 min(ratios), max(ratios)))
            summary.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_source", "candidate_source", "prior_build", "candidate_build", "scratch", "output", "probe"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    support = runpy.run_path(str(args.repo / SUPPORT))
    helper = args.repo / support["HELPER"]
    oracle = runpy.run_path(str(helper))
    command, digest, require = (oracle[key] for key in ("command", "sha", "require"))
    require(command(("uname", "-m")) == "arm64" and command(("uname", "-s")) == "Darwin", "non-native host")
    require(args.prior_source != args.candidate_source and args.prior_build != args.candidate_build and
            args.scratch.is_dir() and shutil.disk_usage(args.scratch).free >= 2 * 1024**3,
            "need distinct native builds and a scratch parent with at least 2 GiB free")
    require(not command(("git", "status", "--porcelain"), args.prior_source), "baseline source differs from HEAD")
    inputs = {"runner": Path(__file__), "probe": args.probe, "oracle": helper,
              "adapter": args.repo / support["ADAPTER"], "support": args.repo / SUPPORT}
    input_sha = {name: digest(path) for name, path in inputs.items()}
    args.output.mkdir()
    shutil.copyfile(args.probe, args.output / "private-planner.cpp")
    shutil.copyfile(Path(__file__), args.output / "private-planner-pairs.py")
    with TemporaryDirectory(prefix="private-planner-link-", dir=args.scratch) as temporary:
        binaries, arms = {}, {}
        for arm in ARMS:
            binaries[arm], arms[arm] = link(args, arm, Path(temporary), support, oracle)
        prior, candidate = (arms[arm] for arm in ARMS)
        require(prior["revision"] == candidate["revision"] and prior["release"] == candidate["release"] and
                prior["normalized_link_argv"] == candidate["normalized_link_argv"],
                "Release configurations, compiler flags or base revisions differ")
        require(prior["binary"]["linkage"].splitlines()[1:] == candidate["binary"]["linkage"].splitlines()[1:],
                "probe linkage differs")
        environment = {
            "started": datetime.now().astimezone().isoformat(), "host": command(("sw_vers",)),
            "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")), "cases": CASES,
            "columns": 30, "arms": arms, "input_sha256": input_sha,
            "boundary": "private append staging, plan_paged_table_replacements, publish_paged_catalog timed separately",
            "oracle": "every reopened cell, first/middle/last key, exact main bytes and retired WAL",
            "file_cache": "fresh scratch owner and durable pair per process; no OS cache flush",
        }
        metadata = args.output / "planner-environment.json"
        support["write_json"](metadata, environment)
        collect(args, binaries, oracle)
        for arm in ARMS:
            info = arms[arm]
            build = getattr(args, arm + "_build")
            manifest_path = args.output / f"planner-{arm}-source-sha256.txt"
            require(info["binary"] == oracle["binary_manifest"](binaries[arm]), "probe changed during measurement")
            require(info["archives"] == {name: digest(build / name) for name in info["archives"]}, "archives changed")
            require(info["compile_commands_sha256"] == digest(build / "compile_commands.json"), "compile commands changed")
            require(info["source_manifest_sha256"] == digest(manifest_path) and
                    support["source_manifest"](Path(info["source"]), command, digest) == manifest_path.read_text(encoding="utf-8"),
                    "source changed")
        require(input_sha == {name: digest(path) for name, path in inputs.items()}, "collection inputs changed")
        environment["finished"] = datetime.now().astimezone().isoformat()
        support["write_json"](metadata, environment)


if __name__ == "__main__":
    main()
