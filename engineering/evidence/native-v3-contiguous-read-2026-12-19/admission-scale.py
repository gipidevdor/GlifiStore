#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare checked V3 phases and the external durable reference on fresh fixtures."""

import argparse
import csv
from datetime import datetime
import gzip
import json
from pathlib import Path
import plistlib
import runpy
from statistics import median
import subprocess
from tempfile import TemporaryDirectory


ORACLE = "engineering/evidence/native-v3-paged-reference-2026-12-13/run.py"
SUPPORT = "engineering/evidence/native-v3-inline-text-2026-12-15/paired-text.py"
PROFILES = (
    ("prior", "delta"), ("candidate", "delta"),
    ("prior", "consolidated"), ("candidate", "consolidated"),
    ("reference", "reference"),
)
SHAPES = ((256, 3, 5, True), (256, 30, 3, True), (512, 3, 5, True), (512, 30, 3, True),
          (1_000, 3, 5, True), (1_000, 30, 3, True), (10_000, 3, 3, True), (10_000, 30, 3, True))


def attest(source, build, oracle, support):
    command, sha = oracle["command"], oracle["sha"]
    binary = build / "glifistore_reference_scale"
    oracle["require"](command(("lipo", "-archs", str(binary))) == "arm64", "non-native probe")
    manifest = support["source_manifest"](source, command, sha)
    return {
        "revision": command(("git", "rev-parse", "HEAD"), source),
        "tree": str(source),
        "build": oracle["check_release"](source, binary),
        "binary": oracle["binary_manifest"](binary),
        "archives": {name: sha(build / name) for name in support["ARCHIVES"]},
        "compile_commands_sha256": sha(build / "compile_commands.json"),
    }, manifest


def sdk_macros(build):
    flags = [build["CMAKE_CXX_COMPILER"], "-arch", "arm64", "-std=c++23"]
    if build["CMAKE_OSX_SYSROOT"]:
        flags.extend(("-isysroot", build["CMAKE_OSX_SYSROOT"]))
    source = "#include <Availability.h>\n#include <version>\n"
    result = subprocess.run(flags + ["-dM", "-E", "-x", "c++", "-"], input=source, text=True,
                            capture_output=True, check=True, timeout=30)
    macros = {}
    for line in result.stdout.splitlines():
        fields = line.split(maxsplit=2)
        if len(fields) == 3:
            macros[fields[1]] = fields[2]
    sdk = macros["__MAC_OS_X_VERSION_MAX_ALLOWED"]
    return {
        "sdk": macros.get(sdk, sdk),
        "libcxx": macros["_LIBCPP_VERSION"],
        "apple_clang": macros["__apple_build_version__"],
        "hardening": macros["_LIBCPP_HARDENING_MODE"],
    }


def trial(args, oracle, binary, engine, rows, columns, commands):
    with TemporaryDirectory(prefix="gap-scale-", dir=args.scratch) as fresh:
        fixture = Path(fresh)
        argv = [str(binary), engine, "durable", "single", str(rows), str(columns), str(fixture / "trial")]
        print(json.dumps(argv), file=commands, flush=True)
        process = subprocess.run(argv, capture_output=True, text=True, timeout=180, check=True)
        oracle["require"](not process.stderr.strip(), process.stderr)
        record = oracle["checked_json"](process.stdout)
        oracle["validate_scale"](record, engine, "durable", rows, columns, False, fixture)
        oracle["require"](record["status"] == "ok", "unexpected capacity rejection")
        record["allocated_bytes"] = oracle["allocation"](fixture)
        return record


def metrics(record):
    results = {name: record[name] for name in ("peak_rss_bytes", "main_bytes", "allocated_bytes")}
    phases = record["phases"]
    for name in ("open", "load", "consolidate", "rollback", "reopen"):
        if phases[name] is not None:
            results[f"{name}_ns"] = phases[name]["ns"]
    checkpoint = phases["checkpoint"]
    results["commit_and_checkpoint_ns"] = phases["commit"]["ns"] + (checkpoint["ns"] if checkpoint else 0)
    for name, result in record["queries"].items():
        results[f"{name}_first_ns"] = result["first_ns"]
        results[f"{name}_repeated_ns"] = median(result["warm_samples_ns"])
    return results


def collect(args, oracle, binaries):
    with (
        (args.output / "scale-commands.jsonl").open("x", encoding="utf-8") as commands,
        gzip.open(args.output / "scale-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "scale-summary.csv").open("x", encoding="utf-8") as summary,
    ):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("engine", "rows", "columns", "pairs", "metric", "prior_median",
                         "candidate_median", "reference_median", "median_candidate_over_prior",
                         "min_candidate_over_prior", "max_candidate_over_prior",
                         "median_reference_over_candidate"))
        for rows, columns, pairs, measure_prior in SHAPES:
            profiles = tuple(profile for profile in PROFILES if measure_prior or profile[0] != "prior")
            samples = {profile: [] for profile in profiles}
            for repeat in range(pairs):
                order = profiles[repeat:] + profiles[:repeat]
                for position, (arm, engine) in enumerate(order):
                    print(f"{rows} × {columns}, pair {repeat + 1}/{pairs}, {arm} {engine}", flush=True)
                    record = trial(args, oracle, binaries[arm], engine, rows, columns, commands)
                    samples[arm, engine].append(metrics(record))
                    print(json.dumps(record | {"arm": arm, "pair": repeat + 1, "position": position},
                                     allow_nan=False, sort_keys=True), file=raw, flush=True)
            for engine in ("delta", "consolidated"):
                prior = samples.get(("prior", engine), [])
                candidate = samples["candidate", engine]
                reference = samples["reference", "reference"]
                for name in candidate[0]:
                    before, after = ([sample[name] for sample in series] for series in (prior, candidate))
                    ratios = [current / old for old, current in zip(before, after)]
                    control = [sample[name] for sample in reference] if name in reference[0] else []
                    writer.writerow((engine, rows, columns, pairs, name, median(before) if before else None,
                                     median(after), median(control) if control else None,
                                     median(ratios) if ratios else None, min(ratios) if ratios else None,
                                     max(ratios) if ratios else None, median([external / current for
                                        external, current in zip(control, after)]) if control else None))
            summary.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_source", "prior_build", "candidate_build", "scratch", "output"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    oracle = runpy.run_path(str(args.repo / ORACLE))
    support = runpy.run_path(str(args.repo / SUPPORT))
    require, command, sha = (oracle[name] for name in ("require", "command", "sha"))
    require(command(("uname", "-s")) == "Darwin" and command(("uname", "-m")) == "arm64",
            "native Apple arm64 is required")
    require(args.prior_source != args.repo and args.prior_build != args.candidate_build and args.scratch.is_dir(),
            "two distinct source and Release build trees and an existing scratch directory are required")
    require(not command(("git", "status", "--porcelain"), args.prior_source), "baseline source differs from HEAD")
    sources = {"prior": args.prior_source, "candidate": args.repo}
    builds = {"prior": args.prior_build, "candidate": args.candidate_build}
    paired = {arm: attest(sources[arm], builds[arm], oracle, support) for arm in sources}
    arms = {arm: result[0] for arm, result in paired.items()}
    require(arms["prior"]["revision"] == arms["candidate"]["revision"], "the arms have different base revisions")
    require(arms["prior"]["build"] == arms["candidate"]["build"], "Release configurations differ")
    require(arms["prior"]["binary"]["linkage"].splitlines()[1:] ==
            arms["candidate"]["binary"]["linkage"].splitlines()[1:], "dynamic dependencies differ")
    binaries = {arm: builds[arm] / "glifistore_reference_scale" for arm in sources}
    binaries["reference"] = binaries["prior"]
    args.output.mkdir()
    for arm, result in paired.items():
        (args.output / f"{arm}-source-sha256.txt").write_text(result[1], encoding="utf-8")
    tools = {"runner": Path(__file__), "scale_oracle": args.repo / ORACLE, "support": args.repo / SUPPORT}
    volume = command(("df", "-P", str(args.scratch))).splitlines()[-1].split()[0]
    filesystem = plistlib.loads(subprocess.check_output(
        ("diskutil", "info", "-plist", volume), timeout=30
    ))["FilesystemType"]
    metadata = {
        "started": datetime.now().astimezone().isoformat(),
        "host": command(("sw_vers",)),
        "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")),
        "filesystem": filesystem,
        "translation_macros": sdk_macros(arms["prior"]["build"]),
        "toolchain": command((arms["prior"]["build"]["CMAKE_CXX_COMPILER"], "--version")),
        "shapes": SHAPES,
        "arms": arms,
        "inputs_sha256": {name: sha(path) for name, path in tools.items()},
    }
    support["write_json"](args.output / "scale-environment.json", metadata)
    collect(args, oracle, binaries)
    for arm in sources:
        require(paired[arm] == attest(sources[arm], builds[arm], oracle, support), f"{arm} changed during collection")
    require(metadata["inputs_sha256"] == {name: sha(path) for name, path in tools.items()}, "runner inputs changed")
    metadata["finished"] = datetime.now().astimezone().isoformat()
    support["write_json"](args.output / "scale-environment.json", metadata)


if __name__ == "__main__":
    main()
