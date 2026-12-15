#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure durable staged and resident commits with independent page bytes."""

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
import sys
from tempfile import TemporaryDirectory


ARMS = ("prior", "candidate")
SHAPES = (("staged", 3), ("staged", 4_097), ("resident", 4_097))
PAIRS = 3


def fixture_header(source):
    text = source.read_text(encoding="utf-8")
    begin = text.index("/// Stores a little-endian fixture field one byte at a time.")
    unused = text.index("/// Assembles a little-endian fixture field from its bytes.", begin)
    active = text.index("/// Writes the fixture’s fixed ASCII wire signature.", unused)
    end = text.index("/// Recomputes the footer checksum after a controlled WAL edit.", active)
    spdx = ("// SPDX-FileCopyrightText: 2026 GlifiStore contributors\n"
            "// SPDX-License-Identifier: BSD-3-Clause\n\n")
    return spdx + text[begin:unused] + text[active:end]


def link(args, arm, build, temporary, wire_fixture, support, oracle):
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    root = Path(command(("git", "rev-parse", "--show-toplevel"), build)).resolve()
    release = oracle["check_release"](root, build / "glifistore_reference_scale")
    directory = temporary / arm
    directory.mkdir()
    source = directory / "staged-wal.cpp"
    shutil.copyfile(args.probe, source)
    (directory / "wire_fixture.inc").write_text(wire_fixture, encoding="utf-8")
    binary = directory / "staged-wal"
    argv = (sys.executable, "-B", str(args.repo / support["ADAPTER"]), str(build), str(source), str(binary))
    subprocess.run(argv, check=True, timeout=120)
    link_argv = json.loads(source.with_suffix(".build-argv.json").read_text(encoding="utf-8"))
    require("-O3" in link_argv and "-DNDEBUG" in link_argv, f"{arm} probe is not stock Release")
    require(not any("GLIFISTORE_VFS_FAULT_TESTING" in arg for arg in link_argv),
            f"{arm} probe enables injected VFS faults")
    require(command(("lipo", "-archs", str(binary))) == "arm64", f"{arm} probe is not native arm64")
    support["write_json"](args.output / f"staged-{arm}-link-argv.json", link_argv)
    manifest = support["source_manifest"](root, command, digest)
    (args.output / f"staged-{arm}-source-sha256.txt").write_text(manifest, encoding="utf-8")
    return binary, {
        "source": str(root),
        "revision": command(("git", "rev-parse", "HEAD"), root),
        "source_manifest": digest(args.output / f"staged-{arm}-source-sha256.txt"),
        "release": release,
        "archives": {name: digest(build / name) for name in support["ARCHIVES"]},
        "binary": oracle["binary_manifest"](binary),
    }


def trial(args, oracle, binary, mode, frames, commands):
    require, number = (oracle[name] for name in ("require", "number"))
    with TemporaryDirectory(prefix="staged-wal-", dir=args.scratch) as fresh:
        fixture = Path(fresh)
        database = fixture / "fixture.gsdb"
        argv = (str(binary), mode, str(frames), str(database))
        print(json.dumps(argv), file=commands, flush=True)
        process = subprocess.run(argv, capture_output=True, text=True, timeout=180)
        require(process.returncode == 0 and not process.stderr.strip(),
                f"{argv!r}: status {process.returncode}\n{process.stdout}\n{process.stderr}")
        data = oracle["checked_json"](process.stdout)
        require((data["source"], data["frames"], data["oracle"]) ==
                (mode, frames, "main_exact_reopened"), "unadmitted staged observation")
        require(number(data["wal_bytes"], "WAL bytes") == 0 and
                Path(str(database) + ".wal").stat().st_size == 0, "WAL was not retired")
        require(number(data["main_bytes"], "main bytes", 1) == database.stat().st_size,
                "main extent differs from report")
        number(data["commit_ns"], "elapsed commit ns", 1)
        number(data["commit_peak_rss_bytes"], "peak commit RSS bytes", 1)
        data["allocated_bytes"] = number(oracle["allocation"](fixture), "allocated bytes", 1)
        return data


def collect(args, binaries, oracle):
    with (
        (args.output / "staged-commands.jsonl").open("x", encoding="utf-8") as commands,
        gzip.open(args.output / "staged-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "staged-summary.csv").open("x", encoding="utf-8") as summary,
    ):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("source", "frames", "pairs", "metric", "prior_median", "candidate_median",
                         "paired_candidate_over_prior", "min_paired_ratio", "max_paired_ratio"))
        for mode, frames in SHAPES:
            observations = {arm: [] for arm in ARMS}
            for repeat in range(1, PAIRS + 1):
                order = ARMS if repeat % 2 else ARMS[::-1]
                for arm in order:
                    print(f"{mode} {frames} frames pair {repeat}/{PAIRS} {arm}", flush=True)
                    data = trial(args, oracle, binaries[arm], mode, frames, commands)
                    observations[arm].append(data)
                    print(json.dumps(data | {"arm": arm, "repeat": repeat, "pair_order": order}, sort_keys=True),
                          file=raw, flush=True)
            for name in ("commit_ns", "commit_peak_rss_bytes", "main_bytes", "allocated_bytes"):
                prior, current = ([sample[name] for sample in observations[arm]] for arm in ARMS)
                ratios = [after / before for before, after in zip(prior, current)]
                writer.writerow((mode, frames, PAIRS, name, median(prior), median(current), median(ratios),
                                 min(ratios), max(ratios)))
            summary.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_build", "candidate_build", "scratch", "output", "probe"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    prior_runner = args.probe.with_name("paired-wal.py")
    prior = runpy.run_path(str(prior_runner))
    support = runpy.run_path(str(args.repo / prior["SUPPORT"]))
    helper = args.repo / support["HELPER"]
    oracle = runpy.run_path(str(helper))
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    require(command(("uname", "-m")) == "arm64" and command(("uname", "-s")) == "Darwin",
            "the paired run requires native Apple arm64")
    require(args.prior_build != args.candidate_build and args.scratch.is_dir(),
            "need two distinct Release trees and an existing scratch parent")
    builds = {arm: getattr(args, arm + "_build") for arm in ARMS}
    prior_root = Path(command(("git", "rev-parse", "--show-toplevel"), args.prior_build)).resolve()
    fixture = prior_root / "tests/paged_storage_tests.cpp"
    input_paths = {"runner": Path(__file__), "probe": args.probe, "fixture": fixture,
                   "scale_oracle": helper, "adapter": args.repo / support["ADAPTER"]}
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
        require(arms["prior"]["source_manifest"] == digest(args.repo / prior["PRIOR"]),
                "the concrete prior tree differs from the accepted binding source")
        environment = {
            "started": datetime.now().astimezone().isoformat(),
            "host": command(("sw_vers",)),
            "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")),
            "shapes": SHAPES,
            "pairs": PAIRS,
            "arms": arms,
            "input_sha256": input_sha,
            "independent_fixture_sha256": digest(args.output / "wire-fixture.inc"),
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
            manifest = support["source_manifest"](source, command, digest)
            require(manifest == (args.output / f"staged-{arm}-source-sha256.txt").read_text(encoding="utf-8"),
                    f"{arm} source changed")
        require(input_sha == {name: digest(path) for name, path in input_paths.items()},
                "the collection inputs changed")
        environment["finished"] = datetime.now().astimezone().isoformat()
        support["write_json"](provenance, environment)


if __name__ == "__main__":
    main()
