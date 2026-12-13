#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect exact, isolated native Release comparisons on the current V3 scale target."""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
from time import perf_counter_ns

REVISION = "1b75825e7243ea8493a4c88719c7b9432eba7581"
ENGINES = ("delta", "consolidated", "reference")
DURABLE_SHAPES = ((1_000, 30), (10_000, 30), (100_000, 30), (300_000, 30), (1_000_000, 30),
                  (100_000, 10), (1_000_000, 10))
MEMORY_SHAPES = ((100_000, 30),)
POINT_SHAPES = (10_000, 100_000)
REPEATS = 3
POINT_REPEATS = 5
PHASES = {"open", "load", "commit", "checkpoint", "consolidate", "rollback", "reopen"}
QUERIES = {"count", "filtered_sum", "grouped_count", "point", "wide_page", "equi_join"}
SOURCE_PATHS = ("include", "src", "grammar", "benchmarks", "cmake", "CMakeLists.txt", "CMakePresets.json")
MASK = 2 ** 64 - 1


def require(condition, message):
    if not condition:
        raise ValueError(message)


def checked_json(text):
    def no_constant(name):
        raise ValueError(f"unadmitted JSON constant {name}")

    def mapping(pairs):
        result = {}
        for key, value in pairs:
            require(key not in result, f"duplicate JSON key {key}")
            result[key] = value
        return result

    return json.loads(text, parse_constant=no_constant, object_pairs_hook=mapping)


def number(value, name, minimum=0):
    require(type(value) is int and value >= minimum, f"unadmitted {name}")
    return value


def sha(path):
    value = hashlib.sha256()
    with Path(path).open("rb") as file:
        for chunk in iter(lambda: file.read(1024 * 1024), b""):
            value.update(chunk)
    return value.hexdigest()


def command(argv, cwd=None):
    return subprocess.run(argv, cwd=cwd, text=True, capture_output=True, check=True, timeout=30).stdout.strip()


def attest(repo, output):
    revision = command(("git", "rev-parse", "HEAD"), repo)
    require(revision == REVISION, f"expected exact measured source {REVISION}, found {revision}")
    differences = command(("git", "diff", "--name-only", "HEAD", "--", *SOURCE_PATHS), repo)
    extras = command(("git", "ls-files", "--others", "--exclude-standard", "--", *SOURCE_PATHS), repo)
    require(not differences and not extras, "native source differs from the measured revision")
    files = command(("git", "ls-files", "-z", "--", *SOURCE_PATHS), repo).split("\0")
    manifest = "".join(f"{sha(repo / name)}  {name}\n" for name in sorted(files) if name)
    path = output / "SOURCE_SHA256SUMS"
    path.write_text(manifest, encoding="utf-8")
    return dict(git_head=revision, git_dirty=bool(command(("git", "status", "--porcelain"), repo)),
                source_manifest_sha256=sha(path), source_files=sum(bool(name) for name in files))


def binary_manifest(binary):
    return {"path": str(binary), "sha256": sha(binary), "linkage": command(("otool", "-L", str(binary)))}


def check_release(repo, scale):
    cachefile = scale.parent / "CMakeCache.txt"
    cache = {}
    for line in cachefile.read_text(encoding="utf-8").splitlines():
        if line and not line.startswith(("#", "//")) and "=" in line:
            key, value = line.split("=", 1)
            cache[key.split(":", 1)[0]] = value
    require(Path(cache["CMAKE_HOME_DIRECTORY"]).resolve() == repo, "Release tree belongs to a different source")
    require(cache["CMAKE_BUILD_TYPE"] == "Release" and
            cache["CMAKE_CXX_FLAGS_RELEASE"] == "-O3 -DNDEBUG" and not cache["CMAKE_CXX_FLAGS"],
            "comparison requires the stock Release flags")
    options = ("GLIFISTORE_SANITIZERS", "GLIFISTORE_THREAD_SANITIZER", "GLIFISTORE_COVERAGE",
               "GLIFISTORE_FUZZING", "GLIFISTORE_STATIC_ANALYSIS")
    for option in options:
        require(cache[option].upper() in {"0", "OFF", "FALSE", "NO"}, f"unexpected instrumentation {option}")
    names = ("CMAKE_BUILD_TYPE", "CMAKE_CXX_COMPILER", "CMAKE_CXX_FLAGS", "CMAKE_CXX_FLAGS_RELEASE",
             "CMAKE_OSX_ARCHITECTURES", "CMAKE_OSX_SYSROOT", "CMAKE_OSX_DEPLOYMENT_TARGET")
    return {name: cache[name] for name in names}


def cells(row, width):
    return [row, row % 997 - 498, row % 8] + [
        (row * (column + 3) + column * 17) % 8191 - 4095 for column in range(3, width)
    ]


def digest(values):
    value = 14695981039346656037
    for cell in values:
        for byte in (cell & MASK).to_bytes(8, "little"):
            value = ((value ^ byte) * 1099511628211) & MASK
    return f"{value:x}"


def exact_oracle(rows, columns):
    pointer = rows // 2 + 1
    page_first = max(1, pointer - 64)
    page_limit = min(rows + 1, page_first + 128)
    join_first = max(1, rows // 2)
    join_limit = min(rows + 1, join_first + 16)
    sum_cycles, sum_tail = divmod(rows, 997)
    positive_tail = max(0, sum_tail - 498)
    filtered_sum = sum_cycles * 498 * 499 // 2 + positive_tail * (positive_tail + 1) // 2
    group_cycles, group_tail = divmod(rows, 8)
    groups = [(group, group_cycles + int(0 < group <= group_tail)) for group in range(8)]
    groups = [pair for pair in groups if pair[1] > 0]
    return {
        "count": (1, digest([rows])),
        "filtered_sum": (1, digest([filtered_sum])),
        "grouped_count": (len(groups), digest(value for pair in groups for value in pair)),
        "point": (1, digest(cells(pointer, columns))),
        "wide_page": (page_limit - page_first,
                      digest(value for row in range(page_first, page_limit) for value in cells(row, columns))),
        "equi_join": (join_limit - join_first,
                     digest(value for row in range(join_first, join_limit) for value in (row, row % 997 - 498))),
    }


def reference_settings(record, mode):
    settings = record["settings"]
    durable = mode == "durable"
    expected = {"journal_mode": "wal" if durable else "memory", "synchronous": 2 if durable else 0,
                "fullfsync": int(durable), "checkpoint_fullfsync": int(durable), "wal_autocheckpoint": 0}
    require(all(type(settings.get(key)) is type(value) and settings[key] == value for key, value in expected.items()),
            "reported reference durability settings differ")
    number(settings["variable_limit"], "reference variable limit", 960)
    number(settings["page_size"], "reference page size", 1)
    number(settings["max_page_count"], "reference max page count", 1)
    require(type(settings["cache_size"]) is int, "reference cache setting missing")
    for key in ("sql_version", "sql_source_id"):
        require(isinstance(record[key], str) and record[key], "reference version or source identity missing")
    compile_options = record["compile_options"]
    require(isinstance(compile_options, list) and compile_options and
            all(isinstance(item, str) and item for item in compile_options), "missing reference compile options")
    return {key: record[key] for key in ("sql_version", "sql_source_id", "settings", "compile_options")}


def validate_scale(record, engine, mode, rows, columns, capacity, scratch):
    durable = mode == "durable"
    scenario = dict(engine=engine, mode=mode, layout="single", rows=rows, columns=columns, shards=1)
    require(all(type(record.get(key)) is type(value) and record[key] == value for key, value in scenario.items()),
            "stock probe emitted different coordinates")
    require(set(record["phases"]) == PHASES and record["status"] in {"ok", "limit"},
            "unexpected stock probe phases or status")
    require(number(record["wal_bytes"], "WAL bytes") == 0, "WAL was not retired")
    require(bool(record.get("capacity_witness", False)) == capacity, "capacity mode marker differs")
    if record["status"] == "limit":
        require(not capacity and engine != "reference" and not record["queries"] and
                record["committed_rows"] == 0 and
                0 <= number(record["accepted_before_rejection"], "rows accepted before rollback") < rows and
                record["limit_reason"], "unexpected native capacity rejection")
        active = {"open", "load", "rollback"}
    else:
        require(number(record["committed_rows"], "committed rows") == rows, "wrong committed row count")
        expected = exact_oracle(rows, columns)
        if capacity:
            require(record.get("rejected_next_row") is True, "missing checked next-row rejection")
            expected = {key: expected[key] for key in ("count", "point")}
        require(record["queries"].keys() == expected.keys(), "missing stock query measurement")
        for name, result in record["queries"].items():
            require((number(result["rows"], f"{name} result rows"), result["digest"]) == expected[name],
                    f"{name} differs from independent result oracle")
            number(result["first_ns"], f"{name} first execution", 1)
            require(isinstance(result["warm_samples_ns"], list) and len(result["warm_samples_ns"]) == 5,
                    f"{name} warm sample count differs")
            for sample in result["warm_samples_ns"]:
                number(sample, f"{name} warm time", 1)
        active = {"open", "load", "commit", "rollback"}
        if durable:
            active.add("reopen")
        if durable and engine == "reference":
            active.add("checkpoint")
        if engine == "consolidated":
            active.add("consolidate")
        if durable:
            file = scratch / ("trial-0.gsdb" if capacity else "trial-0.db")
            with file.open("rb") as database:
                signature = database.read(16)
            if engine != "reference":
                require(signature[:8] == b"GLIFR003", "measured native file does not use V3 storage")
                require((Path(str(file) + ".wal")).stat().st_size == 0, "native WAL differs on disk")
            else:
                require(signature == b"SQLite format 3\0", "reference file format differs")
            require(file.stat().st_size == record["main_bytes"], "main file extent differs from report")
        else:
            require(number(record["main_bytes"], "memory file size") == 0 and not list(scratch.iterdir()),
                    "memory fixture unexpectedly owns durable files")
    peak = number(record["peak_rss_bytes"], "process peak RSS", 1)
    number(record["rss_bytes"], "process live RSS", 1)
    for name, phase in record["phases"].items():
        if name not in active:
            require(phase is None, f"unexpected measured {name} phase")
            continue
        require(isinstance(phase, dict), f"missing {name} phase")
        for metric in ("ns", "rss_bytes", "peak_rss_bytes"):
            number(phase[metric], f"{name} {metric}", 1)
        require(phase["peak_rss_bytes"] <= peak, f"global peak does not include {name}")
    return reference_settings(record, mode) if engine == "reference" else None


def allocation(directory):
    return sum(path.stat().st_blocks * 512 for path in directory.iterdir() if path.is_file())


def diagnostics(output, ordinal, stdout, stderr):
    target = output / "diagnostics"
    target.mkdir(exist_ok=True)
    links = {}
    for stream, content in (("stdout", stdout), ("stderr", stderr)):
        name = f"trial-{ordinal:03d}.{stream}.txt"
        if isinstance(content, bytes):
            content = content.decode("utf-8", errors="backslashreplace")
        (target / name).write_text(content or "", encoding="utf-8")
        links[stream] = f"diagnostics/{name}"
    return links


def point_samples(output, binary, scratch, commands, timeout):
    trials = []
    for rows in POINT_SHAPES:
        with tempfile.TemporaryDirectory(prefix="point-", dir=scratch) as fresh:
            argv = [str(binary), "--mode", "file", "--workload", "point-update", "--rows", str(rows),
                    "--samples", str(POINT_REPEATS), "--directory", fresh]
            print(f"point UPDATE {rows} × 2, {POINT_REPEATS} pairs", flush=True)
            commands.write(json.dumps(argv) + "\n")
            commands.flush()
            start = perf_counter_ns()
            response = subprocess.run(argv, text=True, capture_output=True, timeout=timeout)
            elapsed_ns = perf_counter_ns() - start
            if response.returncode:
                paths = diagnostics(output, 1000 + rows, response.stdout, response.stderr)
                raise ValueError(f"stock point trial failed with {response.returncode}: {paths['stderr']}")
            require(not list(Path(fresh).iterdir()), "stock point probe left scratch files")
        records = [checked_json(line) for line in response.stdout.splitlines()]
        configs = [item for item in records if item["record"] == "configuration"]
        samples = [item for item in records if item["record"] == "sample"]
        summaries = [item for item in records if item["record"] == "summary"]
        require(len(configs) == 1 and len(samples) == POINT_REPEATS * 2 and len(summaries) == 3,
                "stock point configuration/sample count differs")
        seen = set()
        for item in samples:
            backend = item["backend"]
            repeat = number(item["sample"], "point pair index", 1)
            require(backend in ("glifistore", "sqlite") and repeat <= POINT_REPEATS and
                    (backend, repeat) not in seen and item["verified"] is True and
                    number(item["wal_bytes_after_close"], "point WAL bytes") == 0,
                    "stock point outcomes differ")
            seen.add((backend, repeat))
            for name in ("point_prepare_ns", "point_commit_ns", "point_commit_and_checkpoint_ns"):
                number(item[name], name, 1)
        trials.extend(item | {"rows": rows, "columns": 2, "process_wall_ns": elapsed_ns} for item in records)
    return trials


def scale_trial(args, output, engine, mode, rows, columns, repeat, ordinal, capacity, commands):
    record_type = "capacity" if capacity else "scale"
    print(f"{ordinal:02d} {rows} × {columns}  {mode}  {engine}  {record_type}  sample {repeat}", flush=True)
    with tempfile.TemporaryDirectory(prefix="trial-", dir=args.scratch) as name:
        fresh = Path(name)
        argv = [str(args.scale), engine, mode, "single", str(rows), str(columns), str(fresh / "trial")]
        if capacity:
            argv.append("--capacity")
        commands.write(json.dumps(argv) + "\n")
        commands.flush()
        elapsed = perf_counter_ns()
        stdout = stderr = ""
        code = 124
        base = dict(record=record_type, engine=engine, mode=mode, layout="single", rows=rows, columns=columns,
                    repeat=repeat, schedule_index=ordinal, omitted_queries={})
        try:
            response = subprocess.run(argv, text=True, capture_output=True, timeout=args.timeout)
            elapsed = perf_counter_ns() - elapsed
            stdout, stderr, code = response.stdout, response.stderr, response.returncode
            require(code == 0, f"stock child exited with {code}")
            require(not stderr, "stock child emitted unexpected diagnostics")
            record = checked_json(stdout)
            provenance = validate_scale(record, engine, mode, rows, columns, capacity, fresh)
            return record | base | dict(exit_code=code, process_wall_ns=elapsed,
                                        scratch_allocated_bytes=allocation(fresh)), provenance
        except subprocess.TimeoutExpired as failure:
            elapsed = perf_counter_ns() - elapsed
            stdout, stderr = failure.stdout, failure.stderr
            error = f"stock child exceeded {args.timeout} seconds"
        except (ValueError, KeyError, TypeError, OSError) as failure:
            error = str(failure)
        paths = diagnostics(output, ordinal, stdout, stderr)
        print(f"trial {ordinal} had a checked collection failure, see {paths['stderr']}", flush=True)
        return base | dict(status="not_admitted", error=error, diagnostics=paths, exit_code=code,
                           process_wall_ns=elapsed, scratch_allocated_bytes=allocation(fresh)), None


def serial_trials(args, output, commands, raw):
    observations = []
    provenance = {}

    def record(engine, mode, rows, columns, repeat, capacity=False):
        result, settings = scale_trial(args, output, engine, mode, rows, columns, repeat,
                                       len(observations) + 1, capacity, commands)
        if settings is not None:
            require(provenance.setdefault(mode, settings) == settings, "reference provenance changed mid-run")
            require(all(other["sql_source_id"] == settings["sql_source_id"] for other in provenance.values()),
                    "reference library changed between modes")
        observations.append(result)
        raw.write(json.dumps(result, separators=(",", ":"), allow_nan=False) + "\n")
        raw.flush()

    for mode, shapes in (("durable", DURABLE_SHAPES), ("memory", MEMORY_SHAPES)):
        for index, (rows, columns) in enumerate(shapes):
            for repeat in range(1, REPEATS + 1):
                rotate = (index + repeat - 1) % len(ENGINES)
                for engine in ENGINES[rotate:] + ENGINES[:rotate]:
                    record(engine, mode, rows, columns, repeat)
    for engine in ENGINES[:2]:
        record(engine, "durable", 1_000_000, 30, 1, True)
    return observations, provenance


def gzip_records(path, records):
    payload = "".join(json.dumps(item, separators=(",", ":"), allow_nan=False) + "\n" for item in records)
    path.write_bytes(gzip.compress(payload.encode("utf-8"), mtime=0))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "scale", "point", "scratch", "output"):
        parser.add_argument("--" + name, required=True, type=lambda value: Path(value).resolve())
    parser.add_argument("--timeout", type=int, default=240, choices=range(30, 601), metavar="SECONDS")
    args = parser.parse_args()
    require(args.scratch.is_dir() and args.scale.is_file() and args.point.is_file(), "missing tools/scratch")
    require(args.scale.parent == args.point.parent, "point and scale binaries must share one Release build")
    args.output.mkdir()
    context = attest(args.repo, args.output)
    cores = int(command(("sysctl", "-n", "hw.logicalcpu")))
    binaries = {"scale": binary_manifest(args.scale), "point": binary_manifest(args.point)}
    context.update(
        observed_at_utc=datetime.now(timezone.utc).isoformat(timespec="seconds"),
        host=command(("sw_vers",)),
        architecture=command(("uname", "-m")),
        cpu=command(("sysctl", "-n", "machdep.cpu.brand_string")),
        logical_cpu_count=cores,
        memory_bytes=int(command(("sysctl", "-n", "hw.memsize"))),
        compiler=command(("xcrun", "clang++", "--version")),
        sdk=command(("xcrun", "--show-sdk-version")),
        process_repeats=REPEATS,
        point_process_repeats=POINT_REPEATS,
        glifistore_scale_worker_cap=min(8, cores),
        binaries=binaries,
        release=check_release(args.repo, args.scale),
        timeout_seconds=args.timeout,
    )
    env_path = args.output / "environment.json"
    env_path.write_text(json.dumps(context, indent=2) + "\n", encoding="utf-8")
    journal = args.output / "raw.partial.jsonl"
    point_error = None
    with (args.output / "commands.jsonl").open("x", encoding="utf-8") as commands, \
         journal.open("x", encoding="utf-8") as raw:
        observations, provenance = serial_trials(args, args.output, commands, raw)
        try:
            point = point_samples(args.output, args.point, args.scratch, commands, args.timeout)
        except (OSError, ValueError, KeyError, TypeError, subprocess.TimeoutExpired) as failure:
            point = []
            point_error = str(failure)
    require(all(sha(path) == binaries[role]["sha256"] for role, path in (("scale", args.scale), ("point", args.point))),
            "a measured executable changed during the campaign")
    require(context["git_head"] == command(("git", "rev-parse", "HEAD"), args.repo) and
            context["source_manifest_sha256"] == attest(args.repo, args.output)["source_manifest_sha256"],
            "measured native source changed")
    gzip_records(args.output / "raw.jsonl.gz", observations)
    gzip_records(args.output / "point-updates.jsonl.gz", point)
    journal.unlink()
    failures = sum(item["status"] != "ok" for item in observations)
    context.update(scale_process_count=sum(item["record"] == "scale" for item in observations),
                   capacity_process_count=sum(item["record"] == "capacity" for item in observations),
                   scale_scratch_bytes_removed=sum(item["scratch_allocated_bytes"] for item in observations),
                   scale_max_scratch_allocated_bytes=max(item["scratch_allocated_bytes"] for item in observations),
                   failed_process_count=failures, point_error=point_error, reference=provenance)
    env_path.write_text(json.dumps(context, indent=2) + "\n", encoding="utf-8")
    if failures or point_error:
        print(f"campaign preserved with {failures} failed native observations and point_error={point_error!r}",
              flush=True)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
