#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure paired, checked durable singleton appends against exact Release archives."""

import argparse
import csv
from datetime import datetime, timezone
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import platform
import re
import shutil
from statistics import median
import subprocess
import tempfile
from time import perf_counter_ns


HERE = Path(__file__).resolve().parent
SHAPES = (10_000, 100_000, 999_999)
ARMS = ("prior", "candidate")
ARCHIVES = tuple(f"libglifistore_{part}.a" for part in ("engine", "storage", "grammar", "foundation"))
METRICS = ("insert_ns", "commit_ns", "insert_and_commit_ns", "growth_bytes", "rss_before_bytes",
           "rss_after_bytes", "peak_through_append_bytes")
MAX_PAIRS_PER_SHAPE = 10


def require(condition, label):
    if not condition:
        raise ValueError(label)


def command_text(*command):
    return subprocess.check_output(command, text=True, timeout=30).strip()


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def cmake_settings(build, source):
    cache = build / "CMakeCache.txt"
    lines = (line.split("=", 1) for line in cache.read_text(encoding="utf-8").splitlines()
             if line and not line.startswith(("//", "#")) and "=" in line)
    settings = {key.split(":", 1)[0]: value for key, value in lines}
    require(Path(settings["CMAKE_HOME_DIRECTORY"]).resolve() == source, "build belongs to another source tree")
    require(settings["CMAKE_BUILD_TYPE"] == "Release" and settings["CMAKE_CXX_FLAGS"] == ""
            and settings["CMAKE_CXX_FLAGS_RELEASE"] == "-O3 -DNDEBUG", "expected stock native Release flags")
    for key in ("GLIFISTORE_SANITIZERS", "GLIFISTORE_THREAD_SANITIZER", "GLIFISTORE_COVERAGE",
                "GLIFISTORE_STATIC_ANALYSIS", "GLIFISTORE_FUZZING"):
        require(settings[key] == "OFF", f"expected instrument-disabled build setting {key}")
    return {key: settings[key] for key in (
        "CMAKE_CXX_COMPILER", "CMAKE_CXX_FLAGS_RELEASE", "CMAKE_OSX_ARCHITECTURES", "CMAKE_OSX_SYSROOT",
        "CMAKE_OSX_DEPLOYMENT_TARGET",
    )}


def format_check(source_root, probe):
    formatter = source_root / ".tools/venv/bin/clang-format"
    if not formatter.is_file():
        formatter = shutil.which("clang-format")
    require(formatter is not None, "no pinned formatter available")
    required = (source_root / ".clang-format-version").read_text(encoding="utf-8").strip()
    version = command_text(str(formatter), "--version")
    matched = re.search(r"\bversion ([0-9]+\.[0-9]+\.[0-9]+)(?:\s|$)", version)
    require(matched and matched.group(1) == required, "pinned formatter version mismatch")
    command = [str(formatter), f"--style=file:{source_root / '.clang-format'}", "--dry-run", "--Werror",
               "--fail-on-incomplete-format", str(probe)]
    subprocess.run(command, check=True, timeout=30)
    return {"version": version, "command": command}


def build_probe(source_root, build, probe, binary, settings):
    archives = [build / archive for archive in ARCHIVES]
    command = [settings["CMAKE_CXX_COMPILER"], "-std=c++23", "-O3", "-DNDEBUG", "-arch", "arm64",
               "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-I", str(source_root / "include"),
               "-I", str(source_root / "src"), "-I", str(build / "generated")]
    if settings["CMAKE_OSX_SYSROOT"]:
        command.extend(("-isysroot", settings["CMAKE_OSX_SYSROOT"]))
    if settings["CMAKE_OSX_DEPLOYMENT_TARGET"]:
        command.append(f"-mmacosx-version-min={settings['CMAKE_OSX_DEPLOYMENT_TARGET']}")
    command.extend((str(probe), *(str(archive) for archive in archives), "-framework", "CoreFoundation", "-o",
                    str(binary)))
    identity = {str(archive): sha256(archive) for archive in archives}
    subprocess.run(command, check=True, timeout=120)
    require(all(sha256(Path(path)) == fingerprint for path, fingerprint in identity.items()),
            "an engine archive changed during link")
    return {"path": str(binary), "sha256": sha256(binary), "archives_sha256": identity, "link_command": command,
            "linkage": command_text("otool", "-L", str(binary)), "settings": settings}


def run_trial(binary, scratch, variant, rows, pair, order):
    print(f"{rows} × 30  {variant}  pair {pair}", flush=True)
    with tempfile.TemporaryDirectory(prefix="trial-", dir=scratch) as directory:
        path = Path(directory) / "append.gsdb"
        command = [str(binary), str(rows), str(path), variant]
        start = perf_counter_ns()
        process = subprocess.run(command, text=True, capture_output=True, timeout=180)
        duration = perf_counter_ns() - start
        require(process.returncode == 0 and not process.stderr, f"{variant} {rows}: {process.stderr.strip()}")
        result = json.loads(process.stdout)
        require(result["main_after_bytes"] == path.stat().st_size, "emitted extent differs from the native file")
        with path.open("rb") as file:
            require(file.read(8) == b"GLIFR003", "expected the V3 file identity")
    for key, value in {"variant": variant, "rows": rows, "columns": 30, "snapshot_verified": True,
                       "reopen_verified": True, "wal_bytes": 0}.items():
        require(type(result[key]) is type(value) and result[key] == value, f"invalid observation {key}")
    for key in (*METRICS, "main_before_bytes", "main_after_bytes"):
        require(type(result[key]) is int and result[key] > 0, f"invalid measured value {key}")
    require(result["insert_and_commit_ns"] == result["insert_ns"] + result["commit_ns"], "incorrect time total")
    require(result["growth_bytes"] == result["main_after_bytes"] - result["main_before_bytes"],
            "incorrect net file growth")
    return result | {"pair": pair, "order": list(order), "process_wall_ns": duration}


def summarize(path, observations):
    groups = {}
    for row in observations:
        groups.setdefault(row["rows"], {}).setdefault(row["pair"], {})[row["variant"]] = row
    with path.open("x", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("seed_rows", "columns", "metric", "pairs", "prior_median", "prior_min", "prior_max",
                         "candidate_median", "candidate_min", "candidate_max", "median_paired_candidate_over_prior"))
        for rows, pairs in sorted(groups.items()):
            for metric in METRICS:
                left = [pair["prior"][metric] for pair in pairs.values()]
                right = [pair["candidate"][metric] for pair in pairs.values()]
                ratios = [Fraction(candidate, prior) for prior, candidate in zip(left, right)]
                values = (median(left), min(left), max(left), median(right), min(right), max(right))
                writer.writerow((rows, 30, metric, len(pairs), *values, f"{float(median(ratios)):.8g}"))


def parse_args():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("prior-source", "prior-build", "candidate-source", "candidate-build", "output", "scratch"):
        parser.add_argument(f"--{option}", required=True, type=lambda value: Path(value).resolve())
    parser.add_argument("--prior-revision", required=True)
    parser.add_argument("--pairs", type=int, default=5, choices=range(1, MAX_PAIRS_PER_SHAPE + 1))
    parser.add_argument("--rows", type=int, nargs="+", default=SHAPES, choices=SHAPES)
    return parser.parse_args()


def main():
    args = parse_args()
    require(platform.system() == "Darwin" and platform.machine() == "arm64", "requires native macOS arm64")
    require(re.fullmatch(r"[a-f0-9]{40}", args.prior_revision), "expected the full prior Git identity")
    require(len(set(args.rows)) == len(args.rows) and args.scratch.is_dir(), "invalid fixture schedule or scratch")
    require(not args.output.exists(), "evidence output already exists")
    build_settings = {arm: cmake_settings(getattr(args, f"{arm}_build"), getattr(args, f"{arm}_source"))
                      for arm in ARMS}
    require(build_settings["prior"] == build_settings["candidate"], "different Release compiler or OS policy")
    probe = HERE / "append_probe.cpp"
    source_digest = sha256(probe)
    formatting = format_check(args.candidate_source, probe)
    recorded_at = datetime.now(timezone.utc).isoformat(timespec="seconds")
    with tempfile.TemporaryDirectory(prefix="append-probes-", dir=args.scratch) as directory:
        workspace = Path(directory)
        identities = {arm: build_probe(getattr(args, f"{arm}_source"), getattr(args, f"{arm}_build"), probe,
                                      workspace / arm, build_settings[arm]) for arm in ARMS}
        observations = []
        for shape_index, rows in enumerate(args.rows):
            for pair in range(1, args.pairs + 1):
                order = ARMS if (shape_index + pair) % 2 else ARMS[::-1]
                results = [run_trial(workspace / arm, workspace, arm, rows, pair, order) for arm in order]
                require(results[0]["main_before_bytes"] == results[1]["main_before_bytes"],
                        "matched seed generation extents differ")
                observations.extend(results)
        require(sha256(probe) == source_digest and
                all(sha256(Path(record["path"])) == record["sha256"] for record in identities.values()),
                "a timed input changed")
    args.output.mkdir()
    environment = {
        "recorded_at_utc": recorded_at,
        "completed_at_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "prior_revision": args.prior_revision,
        "candidate_git_head": command_text("git", "-C", str(args.candidate_source), "rev-parse", "HEAD"),
        "host": command_text("sw_vers"),
        "cpu": command_text("sysctl", "-n", "machdep.cpu.brand_string"),
        "ram_bytes": int(command_text("sysctl", "-n", "hw.memsize")),
        "compiler": command_text(build_settings["candidate"]["CMAKE_CXX_COMPILER"], "--version"),
        "formatter": formatting,
        "source_sha256": source_digest,
        "binaries": identities,
        "schedule": {"seed_rows": args.rows, "columns": 30, "pairs_per_shape": args.pairs},
    }
    with (args.output / "environment.json").open("x", encoding="utf-8") as stream:
        json.dump(environment, stream, indent=2)
        stream.write("\n")
    with (args.output / "raw.jsonl").open("x", encoding="utf-8") as stream:
        for row in observations:
            print(json.dumps(row, separators=(",", ":"), ensure_ascii=False), file=stream)
    summarize(args.output / "summary.csv", observations)


if __name__ == "__main__":
    main()
