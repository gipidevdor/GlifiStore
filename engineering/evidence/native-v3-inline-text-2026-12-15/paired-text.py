#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare isolated V3 TEXT reads on paired native Release builds."""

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
CASES = (
    ("range_16", 1_000, 3),
    ("range_16", 100_000, 7),
    ("first_miss", 1_000, 3),
    ("first_miss", 100_000, 7),
    ("first_miss_overflow", 100_000, 3),
)
ARCHIVES = tuple(f"libglifistore_{part}.a" for part in ("engine", "storage", "grammar", "foundation"))
HELPER = "engineering/evidence/native-v3-paged-reference-2026-12-13/run.py"
ADAPTER = "engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py"
FIXTURE = "engineering/evidence/native-text-primary-local-2026-12-06"
SOURCE_PATHS = ("include", "src", "grammar", "benchmarks", "cmake", "CMakeLists.txt", "CMakePresets.json")


def write_json(path, value):
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def source_manifest(root, command, digest):
    arguments = ("git", "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", *SOURCE_PATHS)
    files = sorted(set(command(arguments, root).split("\0")) - {""})
    return "".join(f"{digest(root / name)}  {name}\n" for name in files)


def link_probe(args, arm, build, source, paths, oracle):
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    check_release = oracle["check_release"]
    source_root = Path(command(("git", "rev-parse", "--show-toplevel"), build)).resolve()
    release = check_release(source_root, build / "glifistore_sqlite_comparison")
    archives = {name: digest(build / name) for name in ARCHIVES}
    for archive in ARCHIVES:
        require(command(("lipo", "-archs", str(build / archive))) == "arm64", f"{archive} is not native arm64")
    probe = paths / arm
    shutil.copytree(source, probe)
    executable = probe / "run"
    probe_source = probe / "reads/text-reads.cpp"
    adapter_command = (sys.executable, "-B", str(args.repo / ADAPTER), str(build), str(probe_source),
                       str(executable))
    subprocess.run(adapter_command, check=True, timeout=120)
    link_command = json.loads(probe_source.with_suffix(".build-argv.json").read_text(encoding="utf-8"))
    compiled = {
        "CONFIG": '"Release"',
        "SYSTEM": '"Darwin"',
        "PROCESSOR": '"arm64"',
        "FLAGS_HEX": '""',
        "CONFIG_FLAGS_HEX": '"' + "-O3 -DNDEBUG".encode().hex() + '"',
        "ASAN": "0",
        "TSAN": "0",
        "COVERAGE": "0",
        "FUZZING": "0",
    }
    prefix = "-DGLIFISTORE_SQLCMP_"
    for name, value in compiled.items():
        key = prefix + name + "="
        require([argument for argument in link_command if argument.startswith(key)] == [key + value],
                f"{arm} link command differs in {name}")
    require(len(link_command) > 2 and "-O3" in link_command and "-DNDEBUG" in link_command and
            link_command[-2:] == ["-o", str(executable)] and str(probe_source) in link_command,
            f"{arm} probe compile inputs differ")
    require(all(link_command.count(str(build / name)) == 1 for name in ARCHIVES),
            f"{arm} probe link inputs differ")
    require(command(("lipo", "-archs", str(executable))) == "arm64", f"{arm} executable is not native arm64")
    require(archives == {name: digest(build / name) for name in ARCHIVES}, f"{arm} archives changed")
    source_hashes = args.output / f"{arm}-source-sha256.txt"
    source_hashes.write_text(source_manifest(source_root, command, digest), encoding="utf-8")
    write_json(args.output / f"{arm}-link-argv.json", link_command)
    result = {
        "source": str(source_root),
        "revision": command(("git", "rev-parse", "HEAD"), source_root),
        "dirty_production": bool(command(("git", "status", "--porcelain", "--", *SOURCE_PATHS), source_root)),
        "release": release,
        "source_manifest_sha256": digest(source_hashes),
        "archive_sha256": archives,
        "adapter_command": adapter_command,
        "probe": oracle["binary_manifest"](executable),
    }
    return result, executable


def verify_observation(records, case, rows, oracle):
    require, number = (oracle[name] for name in ("require", "number"))
    overflow = case == "first_miss_overflow"
    require(len(records) == (4 if overflow else 3), "unexpected number of native observations")
    config, result, *tail = records
    require((config["record"], config["backend"], config["mode"], config["shape"], config["rows"],
             config["workers"]) == ("configuration", "native", "file", "single", rows, 1),
            "native cohort differs")
    range_case = case == "range_16"
    require((result["record"], result["case"], result["iterations"], result["oracle"]) ==
            ("sample", "range_16" if range_case else "point_miss", 64 if range_case else 1, "all_cells_exact"),
            "query observation does not match the cohort")
    metrics = {name: number(result[name], name, 1) for name in ("median_ns", "p95_ns", "total_ns")}
    require(metrics["median_ns"] <= metrics["p95_ns"] <= metrics["total_ns"], "invalid timing relation")
    if not range_case:
        require(len(set(metrics.values())) == 1, "first query used more than one observation")
    require(tail[-1]["record"] == "residency", "unexpected process residency record")
    metrics["peak_rss_bytes"] = number(tail[-1]["peak_rss_bytes"], "peak_rss_bytes", 1)
    if overflow:
        require(tail[0] == {"record": "overflow_witness", "key_bytes": 2060, "exact": True},
                "overflow row did not pass the readback witness")
    return metrics


def trial(binary, case, rows, fixture, oracle):
    require = oracle["require"]
    database = fixture / "entries.gsdb"
    argv = (str(binary), "native", "file", "single", str(rows), str(database), case)
    process = subprocess.run(argv, capture_output=True, text=True, timeout=180)
    require(process.returncode == 0 and not process.stderr.strip(),
            f"{argv!r}: status {process.returncode}\n{process.stdout}\n{process.stderr}")
    records = [oracle["checked_json"](line) for line in process.stdout.splitlines() if line]
    metrics = verify_observation(records, case, rows, oracle)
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
                    with TemporaryDirectory(prefix="native-text-", dir=args.scratch) as fresh:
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_build", "candidate_build", "scratch", "output", "patch"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    oracle = runpy.run_path(str(args.repo / HELPER))
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    require(command(("uname", "-m")) == "arm64" and command(("uname", "-s")) == "Darwin",
            "the paired run requires native Apple arm64")
    require(args.prior_build != args.candidate_build and args.scratch.is_dir(),
            "need two distinct Release trees and an existing scratch parent")
    args.output.mkdir()
    with TemporaryDirectory(prefix="native-text-probes-", dir=args.scratch) as temporary:
        paths = Path(temporary)
        source = paths / "source"
        for relative in ("common/text_keys.hpp", "reads/text-reads.cpp"):
            target = source / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(args.repo / FIXTURE / relative, target)
        patch = args.patch.read_bytes()
        if args.patch.suffix == ".gz":
            patch = gzip.decompress(patch)
        subprocess.run(["patch", "--batch", "--forward", "-p1"], input=patch,
                       cwd=source, check=True, timeout=30)
        arms, binaries = {}, {}
        for arm in ARMS:
            arms[arm], binaries[arm] = link_probe(args, arm, getattr(args, arm + "_build"), source, paths, oracle)
        require(arms["prior"]["release"] == arms["candidate"]["release"], "paired Release flags differ")
        require(arms["prior"]["source"] != arms["candidate"]["source"], "Release builds share a source")
        require(arms["prior"]["probe"]["linkage"].splitlines()[1:] ==
                arms["candidate"]["probe"]["linkage"].splitlines()[1:], "probe dynamic linkage differs")
        input_paths = {
            "fixture": args.repo / FIXTURE / "reads/text-reads.cpp",
            "keys": args.repo / FIXTURE / "common/text_keys.hpp",
            "patched_fixture": source / "reads/text-reads.cpp",
            "isolation_patch": args.patch,
            "runner": Path(__file__),
            "adapter": args.repo / ADAPTER,
            "release_verifier": args.repo / HELPER,
        }
        provenance = {
            "started": datetime.now().astimezone().isoformat(),
            "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")),
            "memory_bytes": int(command(("sysctl", "-n", "hw.memsize"))),
            "host": command(("sw_vers",)),
            "toolchain": command((arms["prior"]["release"]["CMAKE_CXX_COMPILER"], "--version")),
            "workloads": CASES,
            "input_sha256": {name: digest(path) for name, path in input_paths.items()},
            "arms": arms,
        }
        write_json(args.output / "environment.json", provenance)
        run_cases(args, binaries, oracle)
        for arm in ARMS:
            build = getattr(args, arm + "_build")
            root = Path(arms[arm]["source"])
            require(arms[arm]["probe"] == oracle["binary_manifest"](binaries[arm]), f"{arm} probe changed")
            require(arms[arm]["archive_sha256"] == {name: digest(build / name) for name in ARCHIVES},
                    f"{arm} archives changed during measurement")
            require((args.output / f"{arm}-source-sha256.txt").read_text(encoding="utf-8") ==
                    source_manifest(root, command, digest), f"{arm} measured sources changed")
        require(provenance["input_sha256"] == {name: digest(path) for name, path in input_paths.items()},
                "fixture inputs changed during measurement")
        provenance["finished"] = datetime.now().astimezone().isoformat()
        write_json(args.output / "environment.json", provenance)


if __name__ == "__main__":
    main()
