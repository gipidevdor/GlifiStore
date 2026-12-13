#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare fresh-process native V3 point and first-write boundaries."""

import argparse
from datetime import datetime, timezone
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import shutil
from statistics import median
import subprocess
import tempfile
import time

HERE = Path(__file__).resolve().parent
CASES = (
    ("text", "hit"),
    ("text", "miss"),
    ("text", "delete"),
    ("ordered", "acquire"),
    ("inverted", "acquire"),
)
SIZES = ((256, 5), (16_384, 7))


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def sha(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def launch(output, command, timeout=180):
    args = [str(option) for option in command]
    with (output / "commands.jsonl").open("a", encoding="utf-8") as log:
        log.write(json.dumps(args) + "\n")
    start = time.perf_counter_ns()
    result = subprocess.run(args, text=True, capture_output=True, timeout=timeout)
    wall_ns = time.perf_counter_ns() - start
    require(result.returncode == 0, f"{args} returned {result.returncode}: {result.stderr.strip()}")
    return result.stdout.strip(), wall_ns


def configured(build, source):
    cache = {}
    for line in (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
        if line and not line.startswith(("//", "#")) and "=" in line:
            key, value = line.split("=", 1)
            cache[key.split(":", 1)[0]] = value
    require(Path(cache["CMAKE_HOME_DIRECTORY"]).resolve() == source, "unexpected build owner")
    require(cache["CMAKE_BUILD_TYPE"] == "Release" and cache["CMAKE_CXX_FLAGS_RELEASE"] == "-O3 -DNDEBUG"
            and not cache["CMAKE_CXX_FLAGS"], "expected unmodified Release flags")
    options = (
        "GLIFISTORE_SANITIZERS", "GLIFISTORE_THREAD_SANITIZER", "GLIFISTORE_COVERAGE",
        "GLIFISTORE_FUZZING", "GLIFISTORE_STATIC_ANALYSIS",
    )
    for option in options:
        require(cache[option].upper() in ("0", "OFF", "FALSE", "NO"), f"unexpected instrumentation: {option}")
    return {key: cache[key] for key in ("CMAKE_CXX_COMPILER", "CMAKE_OSX_ARCHITECTURES",
                                       "CMAKE_OSX_SYSROOT", "CMAKE_OSX_DEPLOYMENT_TARGET")}


def compile_probe(output, binary, host, source, build):
    archives = [build / f"libglifistore_{part}.a" for part in ("engine", "storage", "grammar", "foundation")]
    identities = {archive.name: sha(archive) for archive in archives}
    command = [host["CMAKE_CXX_COMPILER"], "-std=c++23", "-arch", "arm64", "-O3", "-DNDEBUG",
               "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-Wconversion", "-Wshadow",
               "-Wold-style-cast", "-Werror=unused-result", "-I", source / "src", "-I", source / "include"]
    if sysroot := host["CMAKE_OSX_SYSROOT"]:
        command.extend(("-isysroot", sysroot))
    if deployment := host["CMAKE_OSX_DEPLOYMENT_TARGET"]:
        command.append(f"-mmacosx-version-min={deployment}")
    command.extend((HERE / "point_probe.cpp", *archives, "-framework", "CoreFoundation", "-o", binary))
    launch(output, command)
    require(identities == {archive.name: sha(archive) for archive in archives}, "a linked archive changed")
    revision, _ = launch(output, ("git", "-C", source, "rev-parse", "HEAD"))
    status, _ = launch(output, ("git", "-C", source, "status", "--porcelain"))
    diff, _ = launch(output, ("git", "-C", source, "diff", "--binary", "HEAD", "--", "src", "include", "cmake",
                              "CMakeLists.txt", "CMakePresets.json"))
    return {"revision": revision, "status": status, "binary_sha256": sha(binary),
            "native_source_diff_sha256": hashlib.sha256(diff.encode("utf-8")).hexdigest(),
            "archive_sha256": identities}


def wal(path):
    return path.with_suffix(".gsdb.wal")


def observe_size(output, work, binaries, rows, pairs, raw):
    work.mkdir()
    fixtures = {}
    for fixture in ("text", "ordered", "inverted"):
        seed = work / f"{fixture}.gsdb"
        launch(output, (binaries["baseline"], "seed", seed, fixture, rows))
        exact = {"exact": True, "rows": rows, "columns": 3 if fixture == "text" else 30}
        for binary in binaries.values():
            checked = json.loads(launch(output, (binary, "verify", seed, fixture, rows))[0])
            require(checked == exact, "fixture oracle failed")
        before = json.loads(launch(output, (binaries["baseline"], "anchor", seed))[0])
        fixtures[fixture] = (seed, sha(seed), before, exact)
    observations = []
    for index in range(1, pairs + 1):
        arms = ("baseline", "candidate") if index % 2 else ("candidate", "baseline")
        for fixture, action in CASES if index % 2 else CASES[::-1]:
            seed, seed_sha, before, fixture_exact = fixtures[fixture]
            for arm in arms:
                file = seed
                if action == "delete":
                    file = work / "delete.gsdb"
                    shutil.copyfile(seed, file)
                    shutil.copyfile(wal(seed), wal(file))
                    require(sha(file) == seed_sha and wal(file).stat().st_size == 0, "copy differs")
                result, wall_ns = launch(output, (binaries[arm], "measure", file, fixture, rows, action))
                data = json.loads(result)
                require(data["action_ns"] > 0 and data["open_ns"] > 0 and data["peak_rss_bytes"] > 0
                        and (data["begin_ns"] > 0) == (action == "acquire"), "insufficient measurement")
                if action == "delete":
                    after = json.loads(launch(output, (binaries[arm], "anchor", file))[0])
                    exact = json.loads(launch(output, (binaries[arm], "verify", file, fixture, rows, "delete"))[0])
                    require(after["generation"] == before["generation"] + 1 and
                            after["high_water"] >= before["high_water"], "wrong published generation or extent")
                    require(exact == {"exact": True, "rows": rows - 1, "columns": 3}, "wrong durable rows")
                    file.unlink()
                    wal(file).unlink()
                else:
                    after = before
                    exact = fixture_exact
                record = dict(data, fixture=fixture, action=action, arm=arm, pair=index, rows=rows,
                              arm_order=arms, process_wall_ns=wall_ns, fixture_sha256=seed_sha,
                              main_page_growth=after["high_water"] - before["high_water"],
                              main_byte_growth=after["main_bytes"] - before["main_bytes"],
                              generation_delta=after["generation"] - before["generation"], reopened_exact=exact)
                observations.append(record)
                raw.write(json.dumps(record) + "\n")
                raw.flush()
    for seed, seed_sha, _, _ in fixtures.values():
        require(sha(seed) == seed_sha and wal(seed).stat().st_size == 0, "changed canonical seed")
    return observations


def observe(output, work, binaries):
    observations = []
    with (output / "raw.jsonl").open("x", encoding="utf-8") as raw:
        for rows, pairs in SIZES:
            observations.extend(observe_size(output, work / str(rows), binaries, rows, pairs, raw))
    return observations


def summarize(output, observations):
    results = {}
    metrics = ("open_ns", "begin_ns", "action_ns", "open_rss_bytes", "end_rss_bytes", "peak_rss_bytes",
               "main_page_growth", "main_byte_growth")
    for rows, pairs in SIZES:
        results[rows] = {}
        for fixture, action in CASES:
            case = [item for item in observations
                    if (item["rows"], item["fixture"], item["action"]) == (rows, fixture, action)]
            left = [item for item in case if item["arm"] == "baseline"]
            right = [item for item in case if item["arm"] == "candidate"]
            require(len(left) == len(right) == pairs, "paired count differs")
            summary = {}
            for metric in metrics:
                previous = [item[metric] for item in left]
                candidate = [item[metric] for item in right]
                ratios = [Fraction(c, b) for b, c in zip(previous, candidate) if b]
                summary[metric] = {"baseline_median": median(previous), "candidate_median": median(candidate),
                                   "baseline_range": [min(previous), max(previous)],
                                   "candidate_range": [min(candidate), max(candidate)],
                                   "median_ratio": round(float(median(ratios)), 6) if len(ratios) == pairs else None}
            results[rows][f"{fixture}-{action}"] = summary
    (output / "summary.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(results, indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("baseline_source", "baseline_build", "candidate_source", "candidate_build", "output"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda arg: Path(arg).resolve())
    args = parser.parse_args()
    args.output.mkdir()
    roots = {"baseline": (args.baseline_source, args.baseline_build),
             "candidate": (args.candidate_source, args.candidate_build)}
    toolchains = {arm: configured(build, source) for arm, (source, build) in roots.items()}
    require(toolchains["baseline"] == toolchains["candidate"], "native toolchains differ")
    with tempfile.TemporaryDirectory(prefix="fixtures-", dir=HERE) as directory:
        work = Path(directory)
        binaries = {arm: work / f"{arm}-probe" for arm in roots}
        identities = {arm: compile_probe(args.output, binaries[arm], toolchains[arm], source, build)
                      for arm, (source, build) in roots.items()}
        require(identities["baseline"]["revision"] == "d939b8f53f7ac27f96dacf061f95ae361f2e1c5e"
                and not identities["baseline"]["status"], "expected clean exact baseline")
        environment = {key: launch(args.output, argv)[0] for key, argv in (
            ("os", ("sw_vers",)), ("cpu", ("sysctl", "-n", "machdep.cpu.brand_string")),
            ("compiler", (toolchains["baseline"]["CMAKE_CXX_COMPILER"], "--version")),
            ("arch", ("uname", "-m")), ("sdk", ("xcrun", "--show-sdk-version")),
        )}
        environment.update(at=datetime.now(timezone.utc).isoformat(timespec="seconds"), sizes=[dict(rows=rows, pairs=pairs) for rows, pairs in SIZES],
                            toolchain=toolchains["baseline"], arms=identities,
                           source_sha256={file.name: sha(file) for file in (HERE / "point_probe.cpp", HERE / "pair.py")})
        (args.output / "environment.json").write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")
        observations = observe(args.output, work, binaries)
        require(all(sha(binaries[arm]) == identities[arm]["binary_sha256"] for arm in roots),
                "a timed binary changed")
    summarize(args.output, observations)


if __name__ == "__main__":
    main()
