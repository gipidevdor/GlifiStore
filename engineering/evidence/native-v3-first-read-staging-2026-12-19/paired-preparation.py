#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Pair private stage preparation, native inode allocation and durable commits."""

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


ARMS = ("prior", "candidate")
SHAPES = (("staged", "sparse", 3), ("staged", "sparse", 4_097),
          ("staged", "dense", 4_097), ("resident", "sparse", 4_097))
SUPPORT = "engineering/evidence/native-v3-inline-text-2026-12-15/paired-text.py"
PAIRS = 7


def fixture_header(source):
    text = source.read_text(encoding="utf-8")
    markers = (
        "/// Stores a little-endian fixture field one byte at a time.",
        "/// Assembles a little-endian fixture field from its bytes.",
        "/// Writes the fixture’s fixed ASCII wire signature.",
        "/// Compare fixed checksum shifts with the full byte recurrence and every prior state basis bit.",
        "struct TestRoot {",
        "/// Recomputes the footer checksum after a controlled WAL edit.",
    )
    if any(text.count(marker) != 1 for marker in markers):
        raise ValueError("independent fixture source boundaries differ")
    begin, unused, signature, native_test, roots, end = (text.index(marker) for marker in markers)
    if not begin < unused < signature < native_test < roots < end:
        raise ValueError("independent fixture source boundaries are out of order")
    spdx = ("// SPDX-FileCopyrightText: 2026 GlifiStore contributors\n"
            "// SPDX-License-Identifier: BSD-3-Clause\n\n")
    # Exclude the standalone native checksum equivalence test, which is not an independent codec.
    return spdx + text[begin:unused] + text[signature:native_test] + text[roots:end]


def source_manifest(args, arm, root, support, oracle):
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    manifest = support["source_manifest"](root, command, digest)
    if arm == "prior":
        require(manifest == args.baseline_manifest.read_text(encoding="utf-8"),
                "the baseline source differs from the accepted preceding campaign")
        require(not command(("git", "status", "--porcelain"), root), "the baseline snapshot is dirty")
    return manifest


def link(args, arm, build, temporary, wire_fixture, support, oracle):
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    root = getattr(args, f"{arm}_source")
    release = oracle["check_release"](root, build / "glifistore_reference_scale")
    directory = temporary / arm
    directory.mkdir()
    source = directory / "staging-preparation.cpp"
    shutil.copyfile(args.probe, source)
    (directory / "wire_fixture.inc").write_text(wire_fixture, encoding="utf-8")
    binary = directory / "staging-preparation"
    argv = (sys.executable, "-B", str(args.repo / support["ADAPTER"]), str(build), str(source), str(binary))
    subprocess.run(argv, check=True, timeout=120)
    link_argv = json.loads(source.with_suffix(".build-argv.json").read_text(encoding="utf-8"))
    require("-O3" in link_argv and "-DNDEBUG" in link_argv, f"{arm} probe is not stock Release")
    require(not any("GLIFISTORE_VFS_FAULT_TESTING" in arg for arg in link_argv),
            f"{arm} probe enables injected VFS faults")
    require(command(("lipo", "-archs", str(binary))) == "arm64", f"{arm} probe is not native arm64")
    support["write_json"](args.output / f"staged-{arm}-link-argv.json", link_argv)
    revision = command(("git", "rev-parse", "HEAD"), root)
    manifest = source_manifest(args, arm, root, support, oracle)
    (args.output / f"staged-{arm}-source-sha256.txt").write_text(manifest, encoding="utf-8")
    return binary, {
        "source": str(root),
        "revision": revision,
        "source_manifest": digest(args.output / f"staged-{arm}-source-sha256.txt"),
        "release": release,
        "archives": {name: digest(build / name) for name in support["ARCHIVES"]},
        "compile_commands_sha256": digest(build / "compile_commands.json"),
        "binary": oracle["binary_manifest"](binary),
    }


def trial(args, oracle, binary, mode, carrier, frames, commands):
    require, number = (oracle[name] for name in ("require", "number"))
    with TemporaryDirectory(prefix="staged-wal-", dir=args.scratch) as fresh:
        fixture = Path(fresh)
        database = fixture / "fixture.gsdb"
        argv = (str(binary), mode, carrier, str(frames), str(database))
        print(json.dumps(argv), file=commands, flush=True)
        child_environment = os.environ.copy()
        child_environment["TMPDIR"] = str(fixture)
        process = subprocess.run(argv, capture_output=True, text=True, timeout=180, env=child_environment)
        require(process.returncode == 0 and not process.stderr.strip(),
                f"{argv!r}: status {process.returncode}\n{process.stdout}\n{process.stderr}")
        data = oracle["checked_json"](process.stdout)
        require((data["source"], data["carrier"], data["frames"], data["oracle"]) ==
                (mode, carrier, frames, "main_exact_reopened"), "unadmitted staged observation")
        require(number(data["wal_bytes"], "WAL bytes") == 0 and
                Path(str(database) + ".wal").stat().st_size == 0, "WAL was not retired")
        require(number(data["main_bytes"], "main bytes", 1) == database.stat().st_size,
                "main extent differs from report")
        require(data["main_bytes"] == (frames + 5) * 16_384, "unexpected canonical main extent")
        for name in ("append_ns", "prepare_ns", "prepare_peak_rss_bytes", "commit_ns", "commit_peak_rss_bytes"):
            number(data[name], name, 1)
        require(data["prepare_ns"] >= data["append_ns"] and
                data["commit_peak_rss_bytes"] >= data["prepare_peak_rss_bytes"], "invalid preparation boundary")
        logical = number(data["scratch_logical_bytes"], "scratch logical bytes")
        allocated = number(data["scratch_allocated_bytes"], "scratch allocated bytes")
        if mode == "staged":
            require((frames - 1) * 16_384 < logical <= frames * 16_384 and allocated % 512 == 0,
                    "unadmitted native scratch extent")
        else:
            require(logical == allocated == 0, "resident preparation unexpectedly acquired scratch")
        data["append_and_commit_ns"] = data["append_ns"] + data["commit_ns"]
        data["prepare_and_commit_ns"] = data["prepare_ns"] + data["commit_ns"]
        data["allocated_bytes"] = number(oracle["allocation"](fixture), "allocated bytes", 1)
        return data


def collect(args, binaries, oracle):
    with (
        (args.output / "staged-commands.jsonl").open("x", encoding="utf-8") as commands,
        gzip.open(args.output / "staged-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "staged-summary.csv").open("x", encoding="utf-8") as summary,
    ):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("source", "carrier", "frames", "pairs", "metric", "prior_median", "candidate_median",
                         "paired_candidate_over_prior", "min_paired_ratio", "max_paired_ratio"))
        for mode, carrier, frames in SHAPES:
            observations = {arm: [] for arm in ARMS}
            for repeat in range(1, PAIRS + 1):
                order = ARMS if repeat % 2 else ARMS[::-1]
                for arm in order:
                    print(f"{mode} {carrier} {frames} frames pair {repeat}/{PAIRS} {arm}", flush=True)
                    data = trial(args, oracle, binaries[arm], mode, carrier, frames, commands)
                    observations[arm].append(data)
                    print(json.dumps(data | {"arm": arm, "repeat": repeat, "pair_order": order}, sort_keys=True),
                          file=raw, flush=True)
            metrics = ("append_ns", "prepare_ns", "append_and_commit_ns", "prepare_and_commit_ns",
                       "prepare_peak_rss_bytes", "commit_ns", "commit_peak_rss_bytes", "main_bytes", "allocated_bytes")
            if mode == "staged":
                metrics += ("scratch_logical_bytes", "scratch_allocated_bytes")
            for name in metrics:
                prior, current = ([sample[name] for sample in observations[arm]] for arm in ARMS)
                ratios = [after / before for before, after in zip(prior, current)] if min(prior) > 0 else []
                bounds = (median(ratios), min(ratios), max(ratios)) if ratios else (None, None, None)
                writer.writerow((mode, carrier, frames, PAIRS, name, median(prior), median(current), *bounds))
            summary.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_source", "candidate_source", "prior_build", "candidate_build",
                 "scratch", "output", "probe", "baseline_manifest"):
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
    builds = {arm: getattr(args, arm + "_build") for arm in ARMS}
    prior_root = args.prior_source
    fixture = prior_root / "tests/paged_storage_tests.cpp"
    input_paths = {"runner": Path(__file__), "probe": args.probe, "fixture": fixture,
                   "scale_oracle": helper, "adapter": args.repo / support["ADAPTER"],
                   "support": args.repo / SUPPORT, "baseline_manifest": args.baseline_manifest}
    input_sha = {name: digest(path) for name, path in input_paths.items()}
    extraction = fixture_header(fixture)
    args.output.mkdir()
    (args.output / "wire-fixture.inc").write_text(extraction, encoding="utf-8")
    with TemporaryDirectory(prefix="native-staged-probes-", dir=args.scratch) as temporary:
        binaries, arms = {}, {}
        for arm in ARMS:
            binaries[arm], arms[arm] = link(args, arm, builds[arm], Path(temporary), extraction, support, oracle)
        require(arms["prior"]["source"] != arms["candidate"]["source"], "Release builds share a source")
        require(arms["prior"]["release"] == arms["candidate"]["release"], "paired Release flags differ")
        require(arms["prior"]["binary"]["linkage"].splitlines()[1:] ==
                arms["candidate"]["binary"]["linkage"].splitlines()[1:], "binary dynamic linkage differs")
        environment = {
            "started": datetime.now().astimezone().isoformat(),
            "host": command(("sw_vers",)),
            "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")),
            "shapes": SHAPES,
            "pairs": PAIRS,
            "arms": arms,
            "input_sha256": input_sha,
            "independent_fixture_sha256": digest(args.output / "wire-fixture.inc"),
            "append_boundary": "sum of one synchronous append per image (independent encoding outside each interval); resident control measures its move into the reserved owner",
            "prepare_boundary": "owner creation and complete loop including independent encoding, excludes base preparation and post-preparation inode observation",
            "scratch_boundary": "own process descriptor inventory difference; read-only fstat of sole newly opened unlinked inode immediately after preparation, before durable commit; st_blocks times 512 without a sync",
            "commit_boundary": "same durable File::commit including WAL retirement as previous staged probe",
            "scratch_volume": command(("df", "-P", str(args.scratch))),
            "scratch_location": "TMPDIR is the trial-owned directory on the measured volume",
        }
        provenance = args.output / "staged-environment.json"
        support["write_json"](provenance, environment)
        collect(args, binaries, oracle)
        for arm in ARMS:
            build = builds[arm]
            require(arms[arm]["binary"] == oracle["binary_manifest"](binaries[arm]), f"{arm} binary changed")
            require(arms[arm]["archives"] == {name: digest(build / name) for name in support["ARCHIVES"]},
                    f"{arm} archives changed")
            source = Path(arms[arm]["source"])
            revision = command(("git", "rev-parse", "HEAD"), source)
            require(revision == arms[arm]["revision"], "the source revision changed")
            require(arms[arm]["compile_commands_sha256"] == digest(build / "compile_commands.json"),
                    "the compile commands changed")
            manifest = source_manifest(args, arm, source, support, oracle)
            require(manifest == (args.output / f"staged-{arm}-source-sha256.txt").read_text(encoding="utf-8"),
                    f"{arm} source changed")
        require(input_sha == {name: digest(path) for name, path in input_paths.items()},
                "the collection inputs changed")
        environment["finished"] = datetime.now().astimezone().isoformat()
        support["write_json"](provenance, environment)


if __name__ == "__main__":
    main()
