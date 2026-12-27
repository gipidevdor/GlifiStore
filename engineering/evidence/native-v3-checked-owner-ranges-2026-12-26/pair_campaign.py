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
import sys
import subprocess
import tempfile

ARMS = ("prior", "candidate", "reference")
SCALES = (1000, 10000, 100000, 1000000)
BOUNDARIES = ("reopen", "canonical", "retained-checkpoint")
METRICS = {
    "load_ms": lambda x: x["load_ns"] / 1e6,
    "reopen_ms": lambda x: x["reopen_ns"] / 1e6,
    "hit_us": lambda x: statistics.median(x["hits_ns"]) / 1e3,
    "miss_ms": lambda x: statistics.median(x["misses_ns"]) / 1e6,
    "first_miss_ms": lambda x: x["misses_ns"][0] / 1e6,
    "later_miss_us": lambda x: statistics.median(x["misses_ns"][1:]) / 1e3,
    "update_prepare_ms": lambda x: x["update_ns"] / 1e6,
    "update_durable_ms": lambda x: x["update_commit_ns"] / 1e6,
    "delete_prepare_ms": lambda x: x["delete_ns"] / 1e6,
    "delete_durable_ms": lambda x: x["delete_commit_ns"] / 1e6,
    "loaded_mib": lambda x: x["main_extent_loaded"] / 2**20,
    "mutated_mib": lambda x: x["main_extent_mutated"] / 2**20,
    "peak_rss_mib": lambda x: x["process_metrics"]["peak_rss_bytes"] / 2**20,
    "process_disk_reads_mib": lambda x: x["process_metrics"]["disk_read_bytes"] / 2**20,
    "process_disk_writes_mib": lambda x: x["process_metrics"]["disk_write_bytes"] / 2**20,
}
FIELDS = ("rows", "indicator", *ARMS, "candidate_prior_ratio", "candidate_reference_ratio",
          "candidate_prior_min", "candidate_prior_max")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()



def read_build_identity():
    identity = Path(__file__).with_name("pair-build-identity.json")
    value = json.loads(identity.read_text())
    require(value["probe_source_sha256"] == digest(Path(__file__).with_name("pair_probe.cpp")),
            "linked probe source differs")
    return identity, value


def verify_linked_binaries(identity, prior, candidate):
    for arm, binary in (("prior", prior), ("candidate", candidate)):
        build = identity[arm]
        require(str(binary) == build["command"][-1] and digest(binary) == build["binary_sha256"],
                f"{arm} linked probe identity differs")
        require(len(build["archive_sha256"]) == 4, "linked native archive inventory differs")
        for name, expected in build["archive_sha256"].items():
            require(digest(Path(name)) == expected, f"linked native archive changed: {name}")


def verify_recorded_identity(directory, environment, identity_file, identity):
    require(environment["build_identity_sha256"] == digest(identity_file) and
            environment["probe_source_sha256"] == identity["probe_source_sha256"] and
            environment["runner_source_sha256"] == digest(Path(__file__)),
            "retained pair source or link identity differs")
    for arm in ("prior", "candidate"):
        build = identity[arm]
        require(environment[f"{arm}_binary_sha256"] == build["binary_sha256"],
                f"retained {arm} binary digest differs")
        manifest = build["production_source_manifest"]
        name = f"{arm}-source-sha256.txt"
        require(manifest["name"] == name and len(manifest["sha256"]) == 64,
                "invalid recorded production manifest identity")
        path = directory / name
        if path.exists() or directory.resolve() == Path(__file__).resolve().parent:
            require(path.is_file() and not path.is_symlink() and digest(path) == manifest["sha256"],
                    f"retained {arm} production source manifest differs")

def verify_record(result, rows, arm, boundary):
    require(result["rows"] == rows and result["oracle_rows"] == rows - 1, "exact oracle count differs")
    require(result["mode"] == ("reference" if arm == "reference" else "native"), "arm differs")
    require((result["canonical_miss_ns"] > 0) if boundary == "canonical" else result["canonical_miss_ns"] == 0,
            "canonical first miss boundary differs")
    require((result["checkpoint_warmup_ns"] > 0) if boundary == "retained-checkpoint"
            else result["checkpoint_warmup_ns"] == 0, "retained checkpoint warmup boundary differs")
    require(len(result["hits_ns"]) == 32 and len(result["misses_ns"]) == 4, "probe count differs")
    require(all(x > 0 for x in result["hits_ns"] + result["misses_ns"]), "invalid latency sample")
    for key in ("load_ns", "reopen_ns", "update_ns", "update_commit_ns", "delete_ns", "delete_commit_ns",
                "main_extent_loaded", "main_extent_mutated"):
        require(result[key] > 0, f"nonpositive {key}")
    metrics = result["process_metrics"]
    require(metrics["scope"] == "self_process" and metrics["peak_rss_bytes"] >= metrics["current_rss_bytes"] > 0 and
            metrics["cpu_total_ns"] == metrics["cpu_user_ns"] + metrics["cpu_system_ns"] and
            metrics["disk_read_bytes"] >= 0 and metrics["disk_write_bytes"] >= 0, "invalid process counters")


def summarize(records, scales, repeats, boundary):
    observations = {}
    for item in records:
        key = (item["rows"], item["repeat"], item["arm"])
        require(key not in observations and item["accepted"] is True, "duplicate or incomplete observation")
        verify_record(item["result"], key[0], key[2], boundary)
        observations[key] = item["result"]
    require(observations.keys() == set(itertools.product(scales, range(repeats), ARMS)), "incomplete matched observations")
    summary = []
    metrics = dict(METRICS)
    if boundary == "canonical":
        metrics = {"canonical_miss_us": lambda x: x["canonical_miss_ns"] / 1e3, **metrics}
    if boundary == "retained-checkpoint":
        metrics = {"checkpoint_warmup_ms": lambda x: x["checkpoint_warmup_ns"] / 1e6, **metrics}
    for rows in scales:
        for name, extract in metrics.items():
            values = {arm: [extract(observations[rows, repeat, arm]) for repeat in range(repeats)] for arm in ARMS}
            ratios = {arm: [numerator / denominator for numerator, denominator in zip(values["candidate"], values[arm])
                            if denominator > 0] for arm in ("prior", "reference")}

            def stat(arm, reducer):
                return reducer(ratios[arm]) if len(ratios[arm]) == repeats else ""

            summary.append(dict(zip(FIELDS, (rows, name, *(statistics.median(values[arm]) for arm in ARMS),
                                           stat("prior", statistics.median), stat("reference", statistics.median),
                                           stat("prior", min), stat("prior", max)))))
    return summary


def prefix_for(boundary):
    return "pair" if boundary == "reopen" else f"pair-{boundary}"


def emit(directory, summary, scales, repeats, boundary):
    prefix = prefix_for(boundary)
    with (directory / f"{prefix}-summary.csv").open("w", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=FIELDS, lineterminator="\n")
        writer.writeheader()
        writer.writerows(summary)
    lines = [f"# Checked BIGINT-pair index refinement, {boundary} profile", "",
             f"{len(scales) * repeats * len(ARMS)} exact observations over {repeats} matched triplets per scale.",
             "Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.",
             "The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.",
             "The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.", ""]
    if boundary == "canonical":
        lines += ["This separate profile executes one first negative query immediately after the acknowledged seed, before closing its owner. The entire subsequent reopen and mutation sequence remains verified. Values must be compared within this profile because that extra query can warm persisted pages.", ""]
    elif boundary == "retained-checkpoint":
        lines += ["After reopening and completing the original read probes, a transaction executes an exact missing-pair DELETE and rolls back. That separate setup latency includes checkpoint admission and the absent mutation. The subsequent timed successful mutations reuse the retained owner, with unchanged persistent extent before their start. Compare within this profile.", ""]
    else:
        lines += ["The first miss uses the midpoint prefix. The following three use the first, third and fourth fifths. Every miss has trailing coordinate −1 and every two gaps have a live separator. The first report measures the complete initial census. The later trial median covers three different gaps on that same generation.", ""]
    for rows in scales:
        lines += [f"## {rows:,} input rows", "", "| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |",
                  "| --- | ---: | ---: | ---: | ---: | ---: |"]
        for row in summary:
            if row["rows"] == rows:
                cells = [f"{row[k]:,.4f}" if isinstance(row[k], (float, int)) else "—" for k in FIELDS[2:7]]
                lines.append("| " + " | ".join([row["indicator"], *cells]) + " |")
        lines.append("")
    lines += [f"[Accepted observations]({prefix}-raw.jsonl) · [Paired statistics]({prefix}-summary.csv) · [Commands]({prefix}-commands.jsonl) · [Environment]({prefix}-environment.json).", ""]
    (directory / f"{prefix}-results.md").write_text("\n".join(lines))


def run(args):
    scales = tuple(args.scales)
    boundary = args.boundary
    prefix = prefix_for(boundary)
    require(scales and all(scale in SCALES for scale in scales) and len(scales) == len(set(scales)), "invalid scales")
    require(1 <= args.repeats <= 10, "repeat bound exceeded")
    output = args.output.resolve()
    require(not output.exists(), "accepted output already exists")
    prior, candidate = args.prior.resolve(), args.candidate.resolve()
    identity_file, identity = read_build_identity()
    verify_linked_binaries(identity, prior, candidate)
    identity_sha = digest(identity_file)
    probe_sha = digest(Path(__file__).with_name("pair_probe.cpp"))
    runner_sha = digest(Path(__file__))
    observed, commands = [], []
    orders = tuple(ARMS[index:] + ARMS[:index] for index in range(len(ARMS)))
    for rows in scales:
        for repeat in range(args.repeats):
            for position, arm in enumerate(orders[repeat % len(orders)]):
                mode = "reference" if arm == "reference" else "native"
                binary = prior if arm == "prior" else candidate
                with tempfile.TemporaryDirectory(prefix="pair-campaign-", dir=args.scratch) as temporary:
                    path = Path(temporary) / ("sample.db" if arm == "reference" else "sample.gsdb")
                    cmd = [str(binary), mode, str(path), str(rows)]
                    if boundary != "reopen":
                        cmd.append(boundary)
                    proc = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
                    require(proc.returncode == 0 and not proc.stderr, f"{arm} {rows} failed: {proc.stderr.strip()}")
                    result = json.loads(proc.stdout)
                    verify_record(result, rows, arm, boundary)
                    observed.append({"rows": rows, "repeat": repeat, "arm": arm, "accepted": True, "result": result})
                    commands.append({"rows": rows, "repeat": repeat, "arm": arm, "position": position, "argv": cmd})
                print(f"accepted {rows} {repeat + 1}/{args.repeats} {arm}", flush=True)
    summary = summarize(observed, scales, args.repeats, boundary)
    verify_linked_binaries(identity, prior, candidate)
    require(identity_sha == digest(identity_file) and probe_sha == digest(Path(__file__).with_name("pair_probe.cpp"))
            and runner_sha == digest(Path(__file__)), "pair benchmark identity changed during measurement")
    environment = {"scales": scales, "repeats": args.repeats, "boundary": boundary, "platform": platform.platform(),
                   "host": subprocess.check_output(["sw_vers"], text=True),
                   "prior_binary_sha256": digest(prior), "candidate_binary_sha256": digest(candidate),
                   "probe_source_sha256": probe_sha, "runner_source_sha256": runner_sha,
                   "build_identity_sha256": identity_sha, "argv": list(sys.argv),
                   "prior_linked_libraries": subprocess.check_output(["otool", "-L", str(prior)], text=True),
                   "candidate_linked_libraries": subprocess.check_output(["otool", "-L", str(candidate)], text=True),
                   "reference_library_sha256": digest(Path("/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib")),
                   "reference_header_sha256": digest(Path("/opt/homebrew/opt/sqlite/include/sqlite3.h"))}
    output.mkdir()
    for name, items in ((f"{prefix}-raw.jsonl", observed), (f"{prefix}-commands.jsonl", commands)):
        (output / name).write_text("".join(json.dumps(item, sort_keys=True) + "\n" for item in items))
    (output / f"{prefix}-environment.json").write_text(json.dumps(environment, indent=2) + "\n")
    emit(output, summary, scales, args.repeats, boundary)


def verify(directory, boundary):
    require(boundary in BOUNDARIES, "invalid pair boundary")
    prefix = prefix_for(boundary)
    environment = json.loads((directory / f"{prefix}-environment.json").read_text())
    require(environment["boundary"] == boundary, "pair campaign environment differs")
    identity_file, identity = read_build_identity()
    verify_recorded_identity(directory, environment, identity_file, identity)
    observed = [json.loads(line) for line in (directory / f"{prefix}-raw.jsonl").read_text().splitlines()]
    scales, repeats = tuple(environment["scales"]), environment["repeats"]
    require(scales and all(scale in SCALES for scale in scales) and len(scales) == len(set(scales)) and
            type(repeats) is int and 1 <= repeats <= 10, "retained campaign plan is outside admitted bounds")
    summary = summarize(observed, scales, repeats, boundary)
    commands = [json.loads(line) for line in (directory / f"{prefix}-commands.jsonl").read_text().splitlines()]
    expected = set(itertools.product(scales, range(repeats), ARMS))
    require(len(commands) == len(expected), "command inventory differs")
    seen = set()
    orders = tuple(ARMS[index:] + ARMS[:index] for index in range(len(ARMS)))
    for item in commands:
        key = (item["rows"], item["repeat"], item["arm"])
        require(key in expected and key not in seen, "unexpected command coordinate")
        seen.add(key)
        require(item["position"] == orders[key[1] % len(orders)].index(key[2]), "arm ordering differs")
        linked = identity["prior" if key[2] == "prior" else "candidate"]
        require(item["argv"][0] == linked["command"][-1] and
                item["argv"][1] == ("reference" if key[2] == "reference" else "native") and
                item["argv"][3] == str(key[0]) and item["argv"][4:] == ([boundary] if boundary != "reopen" else []),
                "command argument differs")
    with tempfile.TemporaryDirectory(prefix="pair-verify-") as temporary:
        recreated = Path(temporary)
        emit(recreated, summary, tuple(environment["scales"]), environment["repeats"], boundary)
        for name in (f"{prefix}-summary.csv", f"{prefix}-results.md"):
            require((directory / name).read_bytes() == (recreated / name).read_bytes(), f"derived {name} differs")
    print(f"verified {len(observed)} accepted observations")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    campaign = sub.add_parser("run")
    for label in ("prior", "candidate", "scratch", "output"):
        campaign.add_argument(f"--{label}", type=Path, required=True)
    campaign.add_argument("--repeats", type=int, default=3)
    campaign.add_argument("--boundary", choices=BOUNDARIES, default="reopen")
    campaign.add_argument("--scales", nargs="+", type=int, default=SCALES)
    check = sub.add_parser("verify")
    check.add_argument("directory", type=Path)
    check.add_argument("--boundary", choices=BOUNDARIES, default="reopen")
    args = parser.parse_args()
    if args.command == "run":
        run(args)
    else:
        verify(args.directory, args.boundary)
