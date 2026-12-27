#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare native public reopen on one exact-verified durable V3 fixture."""

import argparse
import csv
from datetime import datetime
import gzip
import json
from pathlib import Path
import runpy
from statistics import median
import subprocess
import sys
from tempfile import TemporaryDirectory


SUPPORT = "engineering/evidence/native-v3-inline-text-2026-12-15/paired-text.py"
ARMS = ("prior", "candidate")
PAIRS = 5
OPENS = 16
ROWS = 100_000
COLUMNS = 30


def link(args, arm, temporary, support, oracle):
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    build = getattr(args, arm + "_build")
    root = Path(command(("git", "rev-parse", "--show-toplevel"), build)).resolve()
    release = oracle["check_release"](root, build / "glifistore_reference_scale")
    directory = temporary / arm
    directory.mkdir()
    source = directory / "reopen.cpp"
    source.write_bytes(args.probe.read_bytes())
    binary = directory / "reopen"
    argv = (sys.executable, "-B", str(args.repo / support["ADAPTER"]), str(build), str(source), str(binary))
    subprocess.run(argv, check=True, timeout=120)
    link_argv = json.loads(source.with_suffix(".build-argv.json").read_text(encoding="utf-8"))
    require("-O3" in link_argv and "-DNDEBUG" in link_argv, f"{arm} probe is not stock Release")
    require(not any("GLIFISTORE_VFS_FAULT_TESTING" in arg for arg in link_argv),
            f"{arm} probe enables injected VFS faults")
    require(command(("lipo", "-archs", str(binary))) == "arm64", f"{arm} probe is not native arm64")
    support["write_json"](args.output / f"reopen-{arm}-link-argv.json", link_argv)
    manifest = support["source_manifest"](root, command, digest)
    manifest_path = args.output / f"reopen-{arm}-source-sha256.txt"
    manifest_path.write_text(manifest, encoding="utf-8")
    return binary, {
        "source": str(root),
        "revision": command(("git", "rev-parse", "HEAD"), root),
        "source_manifest_sha256": digest(manifest_path),
        "release": release,
        "archives": {name: digest(build / name) for name in support["ARCHIVES"]},
        "binary": oracle["binary_manifest"](binary),
    }


def seed(binary, fixture, commands, oracle):
    require = oracle["require"]
    argv = (str(binary), "consolidated", "durable", "single", str(ROWS), str(COLUMNS),
            str(fixture / "trial"), "--paged-consolidation")
    print(json.dumps(argv), file=commands, flush=True)
    process = subprocess.run(argv, capture_output=True, text=True, timeout=360)
    require(process.returncode == 0 and not process.stderr.strip(),
            f"stock seed status {process.returncode}\n{process.stdout}\n{process.stderr}")
    trial = oracle["checked_json"](process.stdout)
    oracle["validate_scale"](trial, "consolidated", "durable", ROWS, COLUMNS, False, fixture)
    require(trial["status"] == "ok" and trial["paged_consolidation"] is True and
            trial["consolidation_worker_mode"] == "automatic", "stock seed differs from the admitted profile")
    return trial, fixture / "trial-0.db"


def contents(database, oracle):
    files = (database, Path(str(database) + ".wal"))
    result = {path.name: {"bytes": path.stat().st_size, "sha256": oracle["sha"](path)} for path in files}
    oracle["require"](result[files[1].name]["bytes"] == 0, "reopen control requires an empty WAL")
    return result


def observe(binary, database, commands, oracle):
    require, number = (oracle[name] for name in ("require", "number"))
    argv = (str(binary), str(database))
    print(json.dumps(argv), file=commands, flush=True)
    process = subprocess.run(argv, capture_output=True, text=True, timeout=180)
    require(process.returncode == 0 and not process.stderr.strip(),
            f"reopen probe status {process.returncode}\n{process.stdout}\n{process.stderr}")
    record = oracle["checked_json"](process.stdout)
    require(record["oracle"] == "count_and_point_exact", "reopen result oracle was not admitted")
    series = record["open_samples_ns"]
    require(isinstance(series, list) and len(series) == OPENS, "unexpected count of open samples")
    for value in series:
        number(value, "open sample ns", 1)
    return record, {
        "first_open_ns": series[0],
        "open_median_ns": median(series),
        "remaining_open_median_ns": median(series[1:]),
        "open_peak_rss_bytes": number(record["open_peak_rss_bytes"], "open peak RSS", 1),
    }


def collect(args, binaries, prior_scale, fixture, support, oracle):
    with (
        (args.output / "reopen-commands.jsonl").open("x", encoding="utf-8") as commands,
        gzip.open(args.output / "reopen-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "reopen-summary.csv").open("x", encoding="utf-8") as summary,
    ):
        seed_record, database = seed(prior_scale, fixture, commands, oracle)
        original = contents(database, oracle)
        support["write_json"](args.output / "reopen-seed.json", {"stock": seed_record, "files": original})
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("pairs", "opens_per_arm", "metric", "prior_median", "candidate_median",
                         "paired_candidate_over_prior", "min_paired_ratio", "max_paired_ratio"))
        values = {arm: [] for arm in ARMS}
        for repeat in range(1, PAIRS + 1):
            order = ARMS if repeat % 2 else ARMS[::-1]
            for arm in order:
                print(f"reopen pair {repeat}/{PAIRS} {arm}", flush=True)
                record, metrics = observe(binaries[arm], database, commands, oracle)
                after = contents(database, oracle)
                oracle["require"](after == original, "reopen changed main or WAL bytes")
                values[arm].append(metrics)
                print(json.dumps(record | {"metrics": metrics, "arm": arm, "repeat": repeat, "pair_order": order,
                                           "files_after": after}, sort_keys=True, allow_nan=False),
                      file=raw, flush=True)
        for metric in values["prior"][0]:
            old, new = ([item[metric] for item in values[arm]] for arm in ARMS)
            ratios = [b / a for a, b in zip(old, new)]
            writer.writerow((PAIRS, OPENS, metric, median(old), median(new), median(ratios),
                             min(ratios), max(ratios)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_build", "candidate_build", "scratch", "output", "probe"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    support = runpy.run_path(str(args.repo / SUPPORT))
    helper = args.repo / support["HELPER"]
    oracle = runpy.run_path(str(helper))
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    require(command(("uname", "-m")) == "arm64" and command(("uname", "-s")) == "Darwin",
            "the paired run requires native Apple arm64")
    require(args.prior_build != args.candidate_build and args.scratch.is_dir(),
            "need two distinct Release trees and an existing scratch parent")
    prior_scale = args.prior_build / "glifistore_reference_scale"
    seed_fingerprint = oracle["binary_manifest"](prior_scale)
    input_paths = {"runner": Path(__file__), "probe": args.probe, "scale_oracle": helper,
                   "adapter": args.repo / support["ADAPTER"], "support": args.repo / SUPPORT}
    input_sha = {name: digest(path) for name, path in input_paths.items()}
    args.output.mkdir()
    with TemporaryDirectory(prefix="reopen-control-", dir=args.scratch) as fresh:
        temporary = Path(fresh)
        binaries, arms = {}, {}
        for arm in ARMS:
            binaries[arm], arms[arm] = link(args, arm, temporary, support, oracle)
        require(arms["prior"]["source"] != arms["candidate"]["source"], "Release builds share a source")
        require(arms["prior"]["release"] == arms["candidate"]["release"], "paired Release flags differ")
        require(arms["prior"]["binary"]["linkage"].splitlines()[1:] ==
                arms["candidate"]["binary"]["linkage"].splitlines()[1:], "binary dynamic linkage differs")
        fixture = temporary / "seed"
        fixture.mkdir()
        environment = {
            "started": datetime.now().astimezone().isoformat(),
            "host": command(("sw_vers",)),
            "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")),
            "rows": ROWS,
            "columns": COLUMNS,
            "pairs": PAIRS,
            "opens": OPENS,
            "arms": arms,
            "seed_binary": seed_fingerprint,
            "input_sha256": input_sha,
        }
        provenance = args.output / "reopen-environment.json"
        support["write_json"](provenance, environment)
        collect(args, binaries, prior_scale, fixture, support, oracle)
        for arm in ARMS:
            build = getattr(args, arm + "_build")
            require(arms[arm]["binary"] == oracle["binary_manifest"](binaries[arm]), f"{arm} binary changed")
            require(arms[arm]["archives"] == {name: digest(build / name) for name in support["ARCHIVES"]},
                    f"{arm} archives changed")
            source = Path(arms[arm]["source"])
            manifest = support["source_manifest"](source, command, digest)
            require(manifest == (args.output / f"reopen-{arm}-source-sha256.txt").read_text(encoding="utf-8"),
                    f"{arm} source changed")
        require(seed_fingerprint == oracle["binary_manifest"](prior_scale), "the seed executable changed")
        require(input_sha == {name: digest(path) for name, path in input_paths.items()},
                "the collection inputs changed")
        environment["finished"] = datetime.now().astimezone().isoformat()
        support["write_json"](provenance, environment)


if __name__ == "__main__":
    main()
