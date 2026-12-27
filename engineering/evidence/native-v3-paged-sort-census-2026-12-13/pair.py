#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare qualified native V3 ORDER BY FETCH in paired fresh processes."""

import argparse
from datetime import datetime, timezone
from fractions import Fraction
import hashlib
import json
from pathlib import Path
from statistics import median
import subprocess
import tempfile
import time

HERE = Path(__file__).resolve().parent
BASELINE = "fad16030db0bdb65acbe4ae63ac27bee4f439c65"
CASES = (
    (256, 5, ("unfiltered", "filtered", "nullable", "direct")),
    (16_383, 5, ("unfiltered",)),
    (16_384, 7, ("unfiltered", "filtered")),
    (16_385, 5, ("unfiltered", "filtered")),
    (65_536, 7, ("unfiltered", "filtered", "sparse", "owning", "one-key",
                 "cutoff-16383", "cutoff-16384", "cutoff-16385")),
    (100_000, 7, ("unfiltered", "filtered", "nullable")),
)

SELECTED_SOURCES = (
    "CMakeLists.txt", "CMakePresets.json", "src/execution/executor.cpp",
    "src/execution/paged_ordinal_range.hpp", "src/execution/paged_sql_cells.hpp",
    "src/execution/ordered_sort_work.hpp", "src/platform/ordered_sort_work.cpp",
    "src/core/database.cpp", "src/core/state.hpp", "src/storage/paged/file.cpp",
    "src/storage/paged/file.hpp", "src/storage/paged/reclamation_census.cpp",
    "src/storage/paged/reclamation_census.hpp",
)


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


def source_manifest(source):
    return {name: sha(source / name) if (source / name).is_file() else None
            for name in SELECTED_SOURCES}


def compile_probe(output, binary, host, source, build, probe_source):
    archives = [build / f"libglifistore_{part}.a" for part in ("engine", "storage", "grammar", "foundation")]
    identities = {archive.name: sha(archive) for archive in archives}
    selected_sources = source_manifest(source)
    command = [host["CMAKE_CXX_COMPILER"], "-std=c++23", "-arch", "arm64", "-O3", "-DNDEBUG",
               "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-Wconversion", "-Wshadow",
               "-Wold-style-cast", "-Werror=unused-result", "-I", source / "src", "-I", source / "include"]
    if sysroot := host["CMAKE_OSX_SYSROOT"]:
        command.extend(("-isysroot", sysroot))
    if deployment := host["CMAKE_OSX_DEPLOYMENT_TARGET"]:
        command.append(f"-mmacosx-version-min={deployment}")
    command.extend((HERE / probe_source, *archives, "-framework", "CoreFoundation", "-o", binary))
    launch(output, command)
    require(identities == {archive.name: sha(archive) for archive in archives}, "a linked archive changed")
    require(selected_sources == source_manifest(source), "a selected source changed during linking")
    revision, _ = launch(output, ("git", "-C", source, "rev-parse", "HEAD"))
    status, _ = launch(output, ("git", "-C", source, "status", "--porcelain"))
    diff, _ = launch(output, ("git", "-C", source, "diff", "--binary", "HEAD", "--", "src", "include", "cmake",
                              "CMakeLists.txt", "CMakePresets.json"))
    return {"revision": revision, "status": status, "binary_sha256": sha(binary),
            "native_source_diff_sha256": hashlib.sha256(diff.encode("utf-8")).hexdigest(),
            "archive_sha256": identities, "selected_source_sha256": selected_sources}


def observe(output, work, binaries):
    observations = []
    controls = []
    peak_fixture_logical_bytes = 0
    peak_fixture_allocated_bytes = 0
    with (output / "raw.jsonl").open("x", encoding="utf-8") as raw:
        for rows, pairs, cases in CASES:
            file = work / f"{rows}.gsdb"
            wal = file.with_suffix(".gsdb.wal")
            launch(output, (binaries["baseline"], "seed", file, rows))
            require(wal.stat().st_size == 0, "seed WAL was not retired")
            seed_sha = sha(file)
            peak_fixture_logical_bytes = max(peak_fixture_logical_bytes, file.stat().st_size)
            peak_fixture_allocated_bytes = max(peak_fixture_allocated_bytes, file.stat().st_blocks * 512)
            signatures = {}
            for pair in range(1, pairs + 1):
                order = ("baseline", "candidate") if pair % 2 else ("candidate", "baseline")
                for case in cases if pair % 2 else cases[::-1]:
                    for arm in order:
                        result, process_wall_ns = launch(output, (binaries[arm], "measure", file, rows, case))
                        result = json.loads(result)
                        require(result["qualified"] and result["execute_ns"] > 0 and result["query_ns"] > 0
                                and result["peak_rss_bytes"] > 0, "native route or measurement unavailable")
                        require(result["result_rows"] == 16, "timed query has wrong cardinality")
                        if case.startswith("cutoff-"):
                            require(result["matching_rows"] == int(case.split("-")[1]), "filtered threshold count differs")
                        signature = result["matching_rows"], result["result_rows"], result["exact_digest"]
                        require(signatures.setdefault(case, signature) == signature, "ordered arm results differ")
                        sample = dict(result, rows=rows, case=case, pair=pair, arm=arm, arm_order=order,
                                      process_wall_ns=process_wall_ns, fixture_sha256=seed_sha,
                                      fixture_logical_bytes=file.stat().st_size, fixture_allocated_bytes=file.stat().st_blocks * 512)
                        observations.append(sample)
                        raw.write(json.dumps(sample) + "\n")
                        raw.flush()
            if rows in (256, 100_000):
                for arm, binary in binaries.items():
                    result, _ = launch(output, (binary, "controls", file, rows))
                    expected = {"bind_error": True, "late_projection_error": True, "exhausted_offset": True,
                                "work_limit": rows == 100_000}
                    data = json.loads(result)
                    require(data == expected, "wrong SQL error and work-limit controls")
                    controls.append(dict(data, rows=rows, arm=arm))
            require(sha(file) == seed_sha and wal.stat().st_size == 0, "read-only probes altered fixture")
            file.unlink()
            wal.unlink()
    witness = dict(controls=controls, exact_sample_count=len(observations),
                   peak_fixture_logical_bytes=peak_fixture_logical_bytes,
                   peak_fixture_allocated_bytes=peak_fixture_allocated_bytes)
    (output / "oracle.json").write_text(json.dumps(witness, indent=2) + "\n", encoding="utf-8")
    return observations


def summarize(output, observations):
    results = {}
    metrics = ("open_ns", "execute_ns", "drain_ns", "query_ns", "open_rss_bytes",
               "end_rss_bytes", "peak_rss_bytes")
    for rows, pairs, cases in CASES:
        results[rows] = {}
        for case in cases:
            group = [item for item in observations if (item["rows"], item["case"]) == (rows, case)]
            left = [item for item in group if item["arm"] == "baseline"]
            right = [item for item in group if item["arm"] == "candidate"]
            require(len(left) == len(right) == pairs, "paired sample count differs")
            require(all(a["pair"] == b["pair"] for a, b in zip(left, right)), "pair order differs")
            summary = {}
            for metric in metrics:
                previous = [item[metric] for item in left]
                candidate = [item[metric] for item in right]
                ratios = [Fraction(c, b) for b, c in zip(previous, candidate) if b]
                summary[metric] = {"baseline_median": median(previous), "candidate_median": median(candidate),
                                   "baseline_range": [min(previous), max(previous)],
                                   "candidate_range": [min(candidate), max(candidate)],
                                   "median_ratio": round(float(median(ratios)), 6) if len(ratios) == pairs else None}
            results[rows][case] = summary
    (output / "summary.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(results, indent=2))


def observe_reclaim(output, work, binaries):
    all_samples = []
    summary = {}
    with (output / "reclaim-raw.jsonl").open("x", encoding="utf-8") as raw:
        for extent in (1024, 1 << 24):
            samples = []
            for pair in range(1, 8):
                order = ("baseline", "candidate") if pair % 2 else ("candidate", "baseline")
                for arm in order:
                    file = work / f"reclaim-{extent}-{pair}-{arm}.gsdb"
                    result, process_wall_ns = launch(output, (binaries[arm], file, extent))
                    values = json.loads(result)
                    require(values["reserve_id"] == 1 and values["generation"] == 2
                            and values["pinned_and_reopened_exact"], "sparse reclaim oracle differs")
                    require(values["operation_ns"] > 0 and values["peak_rss_bytes"] > 0 and
                            0 < values["initial_st_blocks"] <= 512 and 0 < values["final_st_blocks"] <= 512 and
                            values["initial_logical_bytes"] == (extent + 2) * 16384 and
                            values["final_logical_bytes"] == (extent + 3) * 16384,
                            "sparse reclaim timing or physical extent differs")
                    record = dict(values, extent=extent, pair=pair, arm=arm, arm_order=order,
                                  process_wall_ns=process_wall_ns)
                    samples.append(record)
                    raw.write(json.dumps(record) + "\n")
                    raw.flush()
                    file.unlink()
                    file.with_suffix(".gsdb.wal").unlink()
            all_samples.extend(samples)
            summary[extent] = {}
            for metric in ("operation_ns", "before_rss_bytes", "end_rss_bytes", "peak_rss_bytes",
                           "initial_st_blocks", "final_st_blocks"):
                baseline = [item[metric] for item in samples if item["arm"] == "baseline"]
                candidate = [item[metric] for item in samples if item["arm"] == "candidate"]
                require(len(baseline) == len(candidate) == 7, "reclaim pair count differs")
                summary[extent][metric] = {
                    "baseline_median": median(baseline), "candidate_median": median(candidate),
                    "baseline_range": [min(baseline), max(baseline)],
                    "candidate_range": [min(candidate), max(candidate)],
                    "median_ratio": round(float(median(Fraction(c, b) for b, c in zip(baseline, candidate))), 6),
                }
    (output / "reclaim-summary.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    return all_samples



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
        probe_sources = {"order": "order_probe.cpp", "reclaim": "reclaim_probe.cpp"}
        binaries = {kind: {arm: work / f"{arm}-{kind}-probe" for arm in roots} for kind in probe_sources}
        identities = {
            kind: {arm: compile_probe(args.output, binaries[kind][arm], toolchains[arm], source, build, filename)
                   for arm, (source, build) in roots.items()}
            for kind, filename in probe_sources.items()
        }
        require(all(arms["baseline"]["revision"] == BASELINE and not arms["baseline"]["status"]
                    for arms in identities.values()), "expected clean exact baseline")
        for arm in roots:
            require(identities["order"][arm]["archive_sha256"] == identities["reclaim"][arm]["archive_sha256"]
                    and identities["order"][arm]["selected_source_sha256"] ==
                    identities["reclaim"][arm]["selected_source_sha256"], "linked source identity differs by probe")
        environment = {key: launch(args.output, argv)[0] for key, argv in (
            ("os", ("sw_vers",)), ("cpu", ("sysctl", "-n", "machdep.cpu.brand_string")),
            ("compiler", (toolchains["baseline"]["CMAKE_CXX_COMPILER"], "--version")),
            ("arch", ("uname", "-m")), ("sdk", ("xcrun", "--show-sdk-version")),
        )}
        environment.update(at=datetime.now(timezone.utc).isoformat(timespec="seconds"),
                           sizes=[dict(rows=rows, pairs=pairs, cases=cases) for rows, pairs, cases in CASES],
                           toolchain=toolchains["baseline"], arms=identities,
                           source_sha256={name: sha(HERE / name) for name in (*probe_sources.values(), "pair.py")})
        (args.output / "environment.json").write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")
        observe_reclaim(args.output, work, binaries["reclaim"])
        observations = observe(args.output, work, binaries["order"])
        require(all(sha(binaries[kind][arm]) == identities[kind][arm]["binary_sha256"]
                    for kind in probe_sources for arm in roots), "a timed binary changed")
        require(all(source_manifest(source) == identities["order"][arm]["selected_source_sha256"]
                    for arm, (source, _) in roots.items()), "a selected source changed during measurement")
    summarize(args.output, observations)


if __name__ == "__main__":
    main()
