#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare checked cold V3 reads against the preceding resident open."""

import argparse
from collections import defaultdict
import csv
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import runpy
from statistics import median
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
SCALE = runpy.run_path(str(HERE.parent / "native-v3-storage-gaps-local-2026-12-12" / "run.py"))
LAYOUTS = ("delta", "consolidated")
READS = ("prefix", "point", "miss", "count", "snapshot", "order")
ROWS = (10_000, 100_000, 1_000_000)
SAMPLES = 3


def build_probe(source, build, binary):
    settings = {}
    for line in (build / "CMakeCache.txt").read_text().splitlines():
        if line and not line.startswith(("#", "//")) and "=" in line:
            name, value = line.split("=", 1)
            settings[name.split(":", 1)[0]] = value
    SCALE["require"](Path(settings["CMAKE_HOME_DIRECTORY"]).resolve() == source, "different build owner")
    SCALE["require"](settings["CMAKE_BUILD_TYPE"] == "Release" and
                     settings["CMAKE_CXX_FLAGS_RELEASE"] == "-O3 -DNDEBUG", "expected stock Release")
    for option in ("GLIFISTORE_SANITIZERS", "GLIFISTORE_THREAD_SANITIZER", "GLIFISTORE_COVERAGE",
                   "GLIFISTORE_STATIC_ANALYSIS", "GLIFISTORE_FUZZING"):
        SCALE["require"](settings[option].upper() in {"OFF", "FALSE", "NO", "0"},
                         f"instrumentation enabled: {option}")
    toolchain = {key: settings[key] for key in ("CMAKE_CXX_COMPILER", "CMAKE_OSX_ARCHITECTURES",
                                                "CMAKE_OSX_SYSROOT", "CMAKE_OSX_DEPLOYMENT_TARGET")}
    archives = [build / f"libglifistore_{part}.a" for part in ("engine", "storage", "grammar", "foundation")]
    command = [toolchain["CMAKE_CXX_COMPILER"], "-std=c++23", "-arch", "arm64", "-O3", "-DNDEBUG",
               "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-Wconversion", "-Wshadow",
               "-Wold-style-cast", "-Werror=unused-result", "-I", str(source / "src"),
               "-I", str(source / "include"), str(HERE / "paged_read_probe.cpp")]
    if toolchain["CMAKE_OSX_SYSROOT"]:
        command.extend(("-isysroot", toolchain["CMAKE_OSX_SYSROOT"]))
    if toolchain["CMAKE_OSX_DEPLOYMENT_TARGET"]:
        command.append(f"-mmacosx-version-min={toolchain['CMAKE_OSX_DEPLOYMENT_TARGET']}")
    command.extend((*map(str, archives), "-framework", "CoreFoundation", "-o", str(binary)))
    subprocess.run(command, check=True, timeout=120)
    return {"toolchain": toolchain, "command": command, "binary": SCALE["manifest"](binary),
            "archives_sha256": {archive.name: digest(archive) for archive in archives}}


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            sha.update(chunk)
    return sha.hexdigest()


def measure(benchmark, binaries, scratch):
    observations = []
    for rows in ROWS:
        for layout in LAYOUTS:
            with tempfile.TemporaryDirectory(prefix="paged-read-fixture-", dir=scratch) as work:
                prefix = Path(work) / "trial"
                fixture = json.loads(SCALE["launch"](
                    [str(benchmark), layout, "durable", "single", str(rows), "30", str(prefix)]))
                file = prefix.with_name("trial-0.db")
                wal = file.with_suffix(".db.wal")
                SCALE["require"](fixture["status"] == "ok" and fixture["committed_rows"] == rows
                                 and wal.stat().st_size == 0, "invalid seeded file")
                identity = digest(file)
                for pair in range(1, SAMPLES + 1):
                    order = ("prior", "revised") if pair % 2 else ("revised", "prior")
                    for read in READS if pair % 2 else READS[::-1]:
                        for arm in order:
                            print(f"{rows} {layout} {read} {pair} {arm}", flush=True)
                            result = json.loads(SCALE["launch"]([str(binaries[arm]), str(file), str(rows), read]))
                            observations.append(dict(result, rows=rows, columns=30, layout=layout, mode=read,
                                                     pair=pair, arm=arm, file_bytes=file.stat().st_size))
                SCALE["require"](digest(file) == identity and wal.stat().st_size == 0,
                                 "a read modified the seeded file")
    return observations


def summarize(output, observations):
    groups = defaultdict(list)
    for item in observations:
        key = item["rows"], item["layout"], item["mode"], item["arm"]
        groups[key].append(item)
    with output.open("x", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("rows", "columns", "layout", "mode", "arm", "metric",
                         "samples", "median", "minimum", "maximum"))
        for (rows, layout, mode, arm), group in sorted(groups.items()):
            for name in ("open_ns", "query_ns", "open_and_query_ns", "open_rss_bytes", "peak_rss_bytes"):
                samples = [item["open_ns"] + item["query_ns"] if name == "open_and_query_ns" else item[name]
                           for item in group]
                writer.writerow((rows, 30, layout, mode, arm, name,
                                 len(samples), median(samples), min(samples), max(samples)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("prior_source", "prior_build", "revised_source", "revised_build", "scratch", "output"):
        parser.add_argument("--" + name.replace("_", "-"), required=True,
                            type=lambda arg: Path(arg).resolve())
    args = parser.parse_args()
    benchmark = args.prior_build / "glifistore_reference_scale"
    with tempfile.TemporaryDirectory(prefix="paged-read-probes-", dir=args.scratch) as work:
        binaries = {arm: Path(work) / arm for arm in ("prior", "revised")}
        manifests = {arm: build_probe(getattr(args, f"{arm}_source"), getattr(args, f"{arm}_build"), binary)
                     for arm, binary in binaries.items()}
        SCALE["require"](manifests["prior"]["toolchain"] == manifests["revised"]["toolchain"],
                         "different native toolchains")
        observations = measure(benchmark, binaries, args.scratch)
        SCALE["require"](all(SCALE["manifest"](binary) == manifests[arm]["binary"]
                             for arm, binary in binaries.items()), "a timed binary changed")
    args.output.mkdir()
    launch = SCALE["launch"]
    environment = dict(recorded_at_utc=datetime.now(timezone.utc).isoformat(timespec="seconds"),
                       host=launch(["sw_vers"]).strip(), cpu=launch(["sysctl", "-n", "machdep.cpu.brand_string"]).strip(),
                       memory_bytes=int(launch(["sysctl", "-n", "hw.memsize"])),
                       compiler=launch(["xcrun", "clang++", "--version"]).strip(),
                       architecture=launch(["uname", "-m"]).strip(),
                       samples=SAMPLES, seed_binary=SCALE["manifest"](benchmark), probes=manifests)
    (args.output / "environment.json").write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")
    SCALE["write_jsonl"](args.output / "raw.jsonl.gz", observations)
    summarize(args.output / "summary.csv", observations)


if __name__ == "__main__":
    main()
