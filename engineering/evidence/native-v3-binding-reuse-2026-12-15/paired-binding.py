#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect isolated repeated V3 reads from two native Release builds."""

import argparse
import csv
from datetime import datetime
import gzip
import json
from pathlib import Path
import runpy
import shutil
from statistics import median
import subprocess
from tempfile import TemporaryDirectory


PRIOR_CAMPAIGN = "engineering/evidence/native-v3-inline-text-2026-12-15"
ARMS = ("prior", "candidate")
CASES = (
    ("point_hit", 1_000, 3),
    ("point_miss", 1_000, 3),
    ("point_hit", 100_000, 7),
    ("point_miss", 100_000, 7),
    ("count", 100_000, 3),
    ("fetch_zero", 100_000, 3),
)
REPETITIONS = 1_024


def trial(binary, case, rows, fixture, oracle):
    require, number = (oracle[name] for name in ("require", "number"))
    database = fixture / "entries.gsdb"
    argv = (str(binary), "native", "file", "single", str(rows), str(database), case)
    process = subprocess.run(argv, capture_output=True, text=True, timeout=180)
    require(process.returncode == 0 and not process.stderr.strip(),
            f"{argv!r}: status {process.returncode}\n{process.stdout}\n{process.stderr}")
    records = [oracle["checked_json"](line) for line in process.stdout.splitlines() if line]
    require(len(records) == 3, "unexpected number of native observations")
    config, result, residency = records
    require((config["record"], config["backend"], config["mode"], config["shape"], config["rows"],
             config["workers"]) == ("configuration", "native", "file", "single", rows, 1),
            "native cohort differs")
    require((result["record"], result["case"], result["iterations"], result["oracle"]) ==
            ("sample", case, REPETITIONS, "all_cells_exact"), "query observation does not match the cohort")
    metrics = {name: number(result[name], name, 1) for name in ("median_ns", "p95_ns", "total_ns")}
    require(metrics["median_ns"] <= metrics["p95_ns"] <= metrics["total_ns"], "invalid timing relation")
    require(residency["record"] == "residency", "unexpected process residency record")
    metrics["peak_rss_bytes"] = number(residency["peak_rss_bytes"], "peak_rss_bytes", 1)
    with database.open("rb") as file:
        require(file.read(8) == b"GLIFR003", "measured database is not V3")
    wal = database.with_suffix(database.suffix + ".wal")
    require(not wal.exists() or wal.stat().st_size == 0, "native WAL was not retired")
    metrics["main_bytes"] = database.stat().st_size
    metrics["allocation_bytes"] = oracle["allocation"](fixture)
    return argv, records, metrics


def run_cases(args, binaries, oracle):
    with (
        gzip.open(args.output / "raw.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "summary.csv").open("x", encoding="utf-8") as summary,
    ):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("case", "rows", "columns", "pairs", "metric", "prior_median",
                         "candidate_median", "paired_candidate_over_prior", "min_paired_ratio", "max_paired_ratio"))
        for case, rows, pairs in CASES:
            observations = {arm: [] for arm in ARMS}
            for pair in range(1, pairs + 1):
                order = ARMS if pair % 2 else ARMS[::-1]
                for arm in order:
                    print(f"{case} {rows} pair {pair}/{pairs} {arm}", flush=True)
                    with TemporaryDirectory(prefix="native-binding-", dir=args.scratch) as fresh:
                        argv, records, metrics = trial(binaries[arm], case, rows, Path(fresh), oracle)
                    observations[arm].append(metrics)
                    record = {"case": case, "rows": rows, "pair": pair, "order": order, "arm": arm, "argv": argv,
                              "metrics": metrics, "records": records}
                    raw.write(json.dumps(record, sort_keys=True, separators=(",", ":")) + "\n")
                    raw.flush()
            for metric in observations["prior"][0]:
                prior, current = ([sample[metric] for sample in observations[arm]] for arm in ARMS)
                oracle["require"](len(prior) == len(current) == pairs, "incomplete pairing")
                ratios = [b / a for a, b in zip(prior, current)]
                writer.writerow((case, rows, 2, pairs, metric, median(prior), median(current), median(ratios),
                                 min(ratios), max(ratios)))
            summary.flush()


def collect(args, support, oracle, paths):
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    source = paths / "source"
    fixture = args.repo / support["FIXTURE"]
    for relative in ("common/text_keys.hpp", "reads/text-reads.cpp"):
        target = source / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(fixture / relative, target)
    patch = gzip.decompress(args.patch.read_bytes())
    subprocess.run(["patch", "--batch", "--forward", "-p1"], input=patch,
                   cwd=source, check=True, timeout=30)
    arms, binaries = {}, {}
    for arm in ARMS:
        arms[arm], binaries[arm] = support["link_probe"](
            args, arm, getattr(args, arm + "_build"), source, paths, oracle)
    require(arms["prior"]["release"] == arms["candidate"]["release"], "paired Release flags differ")
    require(arms["prior"]["source"] != arms["candidate"]["source"], "Release builds share a source")
    require(arms["prior"]["probe"]["linkage"].splitlines()[1:] ==
            arms["candidate"]["probe"]["linkage"].splitlines()[1:], "probe dynamic linkage differs")

    prior_manifest = args.repo / PRIOR_CAMPAIGN / "candidate-source-sha256.txt"
    require(digest(prior_manifest) == arms["prior"]["source_manifest_sha256"],
            "the prior tree does not match the accepted inline TEXT source")
    input_paths = {
        "fixture": fixture / "reads/text-reads.cpp",
        "keys": fixture / "common/text_keys.hpp",
        "patched_fixture": source / "reads/text-reads.cpp",
        "isolation_patch": args.patch,
        "runner": Path(__file__),
        "link_helper": args.repo / PRIOR_CAMPAIGN / "paired-text.py",
        "prior_manifest": prior_manifest,
        "adapter": args.repo / support["ADAPTER"],
        "release_verifier": args.repo / support["HELPER"],
    }
    environment = {
        "started": datetime.now().astimezone().isoformat(),
        "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")),
        "memory_bytes": int(command(("sysctl", "-n", "hw.memsize"))),
        "host": command(("sw_vers",)),
        "toolchain": command((arms["prior"]["release"]["CMAKE_CXX_COMPILER"], "--version")),
        "workloads": CASES,
        "iterations": REPETITIONS,
        "input_sha256": {name: digest(path) for name, path in input_paths.items()},
        "arms": arms,
    }
    output = args.output / "environment.json"
    support["write_json"](output, environment)
    run_cases(args, binaries, oracle)
    for arm in ARMS:
        build = getattr(args, arm + "_build")
        root = Path(arms[arm]["source"])
        require(arms[arm]["probe"] == oracle["binary_manifest"](binaries[arm]), f"{arm} probe changed")
        require(arms[arm]["archive_sha256"] ==
                {name: digest(build / name) for name in support["ARCHIVES"]},
                f"{arm} archives changed during measurement")
        require((args.output / f"{arm}-source-sha256.txt").read_text(encoding="utf-8") ==
                support["source_manifest"](root, command, digest),
                f"{arm} measured sources changed")
    require(environment["input_sha256"] == {name: digest(path) for name, path in input_paths.items()},
            "fixture inputs changed during measurement")
    environment["finished"] = datetime.now().astimezone().isoformat()
    support["write_json"](output, environment)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_build", "candidate_build", "scratch", "output", "patch"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    support = runpy.run_path(str(args.repo / PRIOR_CAMPAIGN / "paired-text.py"))
    oracle = runpy.run_path(str(args.repo / support["HELPER"]))
    command, require = (oracle[name] for name in ("command", "require"))
    require(command(("uname", "-m")) == "arm64" and command(("uname", "-s")) == "Darwin",
            "the paired run requires native Apple arm64")
    require(args.prior_build != args.candidate_build and args.scratch.is_dir(),
            "need two distinct Release trees and an existing scratch parent")
    args.output.mkdir()
    with TemporaryDirectory(prefix="native-binding-probes-", dir=args.scratch) as temporary:
        collect(args, support, oracle, Path(temporary))


if __name__ == "__main__":
    main()
