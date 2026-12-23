#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

import argparse
import csv
import hashlib
import itertools
import json
from pathlib import Path
import platform
import statistics
import subprocess
import tempfile


SCALES = (1000, 10000, 100000)
SHAPES = ("narrow", "broad", "narrow_projected_join", "narrow_ordered_projection")
ARMS = ("prior_delta", "candidate_delta", "reference", "candidate_consolidated", "prior_consolidated")
REPEATS = 3
ARCHIVES = ("engine", "storage", "grammar", "foundation")
METRICS = {
    "cold_ms": lambda x: x["query_ns"][0] / 1e6,
    "warm_ms": lambda x: statistics.median(x["query_ns"][1:]) / 1e6,
    "reopen_ms": lambda x: x["reopen_ns"] / 1e6,
    "peak_rss_mib": lambda x: x["process_metrics"]["peak_rss_bytes"] / 2**20,
    "current_rss_mib": lambda x: x["process_metrics"]["current_rss_bytes"] / 2**20,
    "disk_write_mib": lambda x: x["process_metrics"]["disk_write_bytes"] / 2**20,
    "disk_read_mib": lambda x: x["process_metrics"]["disk_read_bytes"] / 2**20,
}
FIELDS = ("rows", "shape", "indicator", *ARMS, "delta_candidate_prior_ratio",
          "consolidated_candidate_prior_ratio", "delta_candidate_reference_ratio",
          "consolidated_candidate_reference_ratio")


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            sha.update(chunk)
    return sha.hexdigest()


def build(scratch, arm, source):
    root = source if arm == "candidate" else scratch / "prior"
    probe = scratch / "join-pipeline-probe.cpp"
    archives = [scratch / f"{arm}-build" / f"libglifistore_{name}.a" for name in ARCHIVES]
    binary = scratch / f"join-pipeline-{arm}"
    flags = ["/usr/bin/c++", "-O3", "-DNDEBUG", "-std=c++23", "-arch", "arm64", "-Wall", "-Wextra",
             "-Wpedantic", "-Werror", "-Wconversion", "-Wshadow", "-Wold-style-cast",
             "-Wimplicit-fallthrough", "-Werror=unused-result", *("-I" + str(root / folder) for folder in
             ("include", "src", "benchmarks")), "-isystem", "/opt/homebrew/opt/sqlite/include"]
    command = [*flags, str(probe), str(archives[0]), "/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib",
               *(str(a) for a in archives[1:]), "-framework", "CoreFoundation", "-o", str(binary)]
    before = {str(a): digest(a) for a in archives}
    result = subprocess.run(command, capture_output=True, text=True, timeout=120, check=False)
    identity = {"command": command, "archive_sha256": before, "probe_sha256": digest(probe),
                "returncode": result.returncode, "stdout": result.stdout, "stderr": result.stderr}
    if result.returncode != 0:
        raise RuntimeError(identity)
    if before != {str(a): digest(a) for a in archives}:
        raise RuntimeError("library archive changed during link")
    identity["binary_sha256"] = digest(binary)
    (scratch / f"join-pipeline-{arm}-identity.json").write_text(json.dumps(identity, indent=2) + "\n")
    if arm == "candidate":
        analysis = scratch / "join-pipeline-analysis"
        analysis.mkdir(exist_ok=True)
        (analysis / "compile_commands.json").write_text(json.dumps([
            {"directory": str(scratch), "file": str(probe), "arguments": [*flags, "-c", str(probe)]}], indent=2))
    print(f"{arm}: {identity['binary_sha256']}")


def mode_for(arm):
    return arm if arm == "reference" else "native_" + arm.split("_", 1)[1]


def binary_for(scratch, arm):
    return scratch / ("join-pipeline-candidate" if arm == "reference" else "join-pipeline-" + arm.split("_", 1)[0])


def order_for(repeat):
    # The middle run reverses both prior/candidate pairs. Rotate the last run
    # to move the independent reference between the two layouts.
    if repeat == 1:
        return tuple(reversed(ARMS))
    if repeat == 2:
        return ARMS[2:] + ARMS[:2]
    return ARMS


def call(command, log):
    result = subprocess.run([str(x) for x in command], capture_output=True, text=True, timeout=180, check=False)
    observation = {"command": [str(x) for x in command], "returncode": result.returncode,
                   "stdout": result.stdout, "stderr": result.stderr}
    log.write(json.dumps(observation) + "\n")
    log.flush()
    if result.returncode != 0 or result.stderr:
        raise RuntimeError(observation)
    return result.stdout


def check_record(record):
    rows, shape, arm, repeat = (record[k] for k in ("rows", "shape", "arm", "repeat"))
    if rows not in SCALES or shape not in SHAPES or arm not in ARMS or repeat not in range(REPEATS):
        raise RuntimeError("unexpected observation coordinates")
    if record["mode"] != mode_for(arm) or record["oracle_rows"] != (rows if shape == "broad" else 32):
        raise RuntimeError("unexpected workload or oracle cardinality")
    timings = record["query_ns"]
    if len(timings) != 8 or any(type(t) is not int or t <= 0 for t in timings) or record["reopen_ns"] <= 0:
        raise RuntimeError("invalid measured query intervals")
    metrics = record["process_metrics"]
    if (metrics["scope"] != "self_process" or metrics["peak_rss_bytes"] < metrics["current_rss_bytes"] or
        metrics["current_rss_bytes"] <= 0 or metrics["disk_read_bytes"] < 0 or metrics["disk_write_bytes"] < 0 or
        metrics["wall_ns"] < sum(timings) + record["reopen_ns"] or
        metrics["cpu_total_ns"] != metrics["cpu_user_ns"] + metrics["cpu_system_ns"]):
        raise RuntimeError("invalid process metrics")


def summarize(records):
    by_key = {}
    for record in records:
        check_record(record)
        key = tuple(record[k] for k in ("rows", "shape", "arm", "repeat"))
        if key in by_key:
            raise RuntimeError("duplicate observation")
        by_key[key] = record
    expected = set(itertools.product(SCALES, SHAPES, ARMS, range(REPEATS)))
    if set(by_key) != expected:
        raise RuntimeError("incomplete paired measurement")
    for rows, shape in itertools.product(SCALES, SHAPES):
        for indicator, measure in METRICS.items():
            values = {arm: [measure(by_key[rows, shape, arm, r]) for r in range(REPEATS)] for arm in ARMS}
            ratio = lambda a, b: (statistics.median(x / y for x, y in zip(values[a], values[b]))
                                  if all(v > 0 for v in values[b]) else None)
            yield dict(zip(FIELDS, (rows, shape, indicator, *(statistics.median(values[a]) for a in ARMS),
                                   ratio("candidate_delta", "prior_delta"),
                                   ratio("candidate_consolidated", "prior_consolidated"),
                                   ratio("candidate_delta", "reference"),
                                   ratio("candidate_consolidated", "reference"))))



def markdown(report):
    lines = ["# Checked projected dense ranges and independent JOIN pipelines", "",
             "Three paired fresh read processes for each shape and arm. Fixture setup runs in separate processes.",
             "Each read checks every ordered emitted BIGINT pair against its independent formula.",
             "The first query is the first call on a newly opened owner; the host page cache is not cleared.",
             "Warm latency is the median of seven calls per process, then the median of three process observations.",
             "The narrow window returns 32 rows at varying input coordinates. The broad window returns every source row.",
             "The original broad and narrow shape joins a six-lane derived source to two two-lane dimensions.",
             "The projected JOIN control requires only its original id and bucket lanes. The direct ordered projection selects id and v2.",
             "Peak RSS is measured within the read subprocess. I/O includes query scratch and other attributed writes.",
             "Ratios are medians of the three paired ratios; lower latency, RSS and I/O ratios indicate smaller cost.",
             "", "| Source rows | Shape | Indicator | Prior delta | Candidate delta | Reference | Candidate consolidated | Prior consolidated | Delta ratio | Consolidated ratio |",
             "| ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |"]
    def display(value):
        return "—" if value is None else f"{value:.6g}"
    for row in report:
        lines.append("| " + " | ".join(str(row[k]) for k in FIELDS[:3]) + " | " +
                     " | ".join(display(row[k]) for k in (*ARMS, "delta_candidate_prior_ratio",
                                                         "consolidated_candidate_prior_ratio")) + " |")
    return "\n".join(lines) + "\n"


def verify(output):
    raw = output / "join-pipeline-raw.jsonl"
    records = [json.loads(line) for line in raw.read_text().splitlines()]
    report = list(summarize(records))
    accepted_calls = []
    seeds = set()
    for line in (output / "join-pipeline-commands.jsonl").read_text().splitlines():
        entry = json.loads(line)
        if entry["returncode"] != 0 or entry["stderr"]:
            raise RuntimeError("failed subprocess in accepted campaign")
        executable, action, mode, path, count, shape = entry["command"]
        rows = int(count)
        stem = Path(path).stem
        arm = next((name for name in ARMS if stem == f"{name}-{rows}"), None)
        expected_binary = "join-pipeline-candidate" if arm == "reference" else (
            "join-pipeline-" + arm.split("_", 1)[0] if arm is not None else None)
        if (arm is None or rows not in SCALES or Path(executable).name != expected_binary or
            mode != mode_for(arm) or shape not in SHAPES):
            raise RuntimeError("native command identity or workload differs")
        if action == "seed":
            if entry["stdout"] or (rows, arm) in seeds or shape != "broad":
                raise RuntimeError("unexpected seed command")
            seeds.add((rows, arm))
        elif action == "read" and (rows, arm) in seeds:
            accepted_calls.append((arm, rows, shape, json.loads(entry["stdout"])))
        else:
            raise RuntimeError("sample lacks an admitted seeded fixture")
    if len(accepted_calls) != len(records) or seeds != set(itertools.product(SCALES, ARMS)):
        raise RuntimeError("raw/command observation count differs")
    schedule = [(rows, shape, arm, repeat) for rows in SCALES for shape in SHAPES
                for repeat in range(REPEATS) for arm in order_for(repeat)]
    for (arm, rows, shape, call_result), record, expected in zip(accepted_calls, records, schedule):
        if ((rows, shape, arm, record["repeat"]) != expected or record["arm"] != arm or
            call_result != {k: v for k, v in record.items() if k not in ("arm", "repeat")}):
            raise RuntimeError("raw observation or its scheduled native command differs")
    with (output / "join-pipeline-summary.csv").open(newline="") as stream:
        persisted = list(csv.DictReader(stream))
    expected_rows = [{k: "" if v is None else str(v) for k, v in row.items()} for row in report]
    if persisted != expected_rows:
        raise RuntimeError("summary differs from exact raw recalculation")
    if (output / "join-pipeline-results.md").read_text() != markdown(report):
        raise RuntimeError("Markdown report differs from independently recalculated results")
    print(json.dumps({"accepted": len(records), "summary_rows_verified": len(report), "status": "verified"}))


def check_identities(scratch, identities):
    for arm, identity in identities.items():
        if (identity["binary_sha256"] != digest(scratch / f"join-pipeline-{arm}") or
            identity["probe_sha256"] != digest(scratch / "join-pipeline-probe.cpp") or
            identity["archive_sha256"] != {name: digest(Path(name)) for name in identity["archive_sha256"]}):
            raise RuntimeError("probe or native archive differs from linked identity")


def run(scratch, output):
    output.mkdir(parents=True, exist_ok=False)
    identities = {arm: json.loads((scratch / f"join-pipeline-{arm}-identity.json").read_text())
                  for arm in ("prior", "candidate")}
    check_identities(scratch, identities)
    (output / "join-pipeline-build-identity.json").write_text(json.dumps(identities, indent=2) + "\n")
    (output / "join-pipeline-environment.json").write_text(json.dumps({"platform": platform.platform(),
        "machine": platform.machine(), "repeats": REPEATS, "ordered_profiles": list(itertools.product(SCALES, SHAPES)),
        "read_order": [order_for(r) for r in range(REPEATS)], "query_calls_per_read": 8,
        "boundary": "fresh read subprocess; fixture setup excluded; first call plus seven repeated calls; no prepare reuse other than engine's ordinary cache"}, indent=2) + "\n")
    records = []
    with tempfile.TemporaryDirectory(prefix="join-pipeline-fixtures-", dir=scratch) as temporary, \
         (output / "join-pipeline-commands.jsonl").open("w") as commands, \
         (output / "join-pipeline-raw.jsonl").open("w") as raw:
        for rows in SCALES:
            fixtures = {arm: Path(temporary) / f"{arm}-{rows}.gsdb" for arm in ARMS}
            for arm, path in fixtures.items():
                call([binary_for(scratch, arm), "seed", mode_for(arm), path, rows, "broad"], commands)
            for shape in SHAPES:
                for repeat in range(REPEATS):
                    for arm in order_for(repeat):
                        result = json.loads(call([binary_for(scratch, arm), "read", mode_for(arm), fixtures[arm],
                                                  rows, shape], commands))
                        result.update(arm=arm, repeat=repeat)
                        check_record(result)
                        records.append(result)
                        raw.write(json.dumps(result) + "\n")
                        raw.flush()
                print(f"{rows} rows {shape}: {len(records)} observed", flush=True)
    check_identities(scratch, identities)
    report = list(summarize(records))
    with (output / "join-pipeline-summary.csv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, FIELDS, lineterminator="\n")
        writer.writeheader()
        writer.writerows(report)
    (output / "join-pipeline-results.md").write_text(markdown(report))
    verify(output)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("build", "run", "verify"))
    parser.add_argument("scratch", type=Path)
    parser.add_argument("target")
    args = parser.parse_args()
    scratch = args.scratch.resolve()
    if args.action == "build":
        if args.target not in ("prior", "candidate"):
            raise RuntimeError("invalid build arm")
        source = Path(subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip())
        build(scratch, args.target, source)
    elif args.action == "run":
        run(scratch, Path(args.target).resolve())
    else:
        verify(Path(args.target).resolve())


if __name__ == "__main__":
    main()
