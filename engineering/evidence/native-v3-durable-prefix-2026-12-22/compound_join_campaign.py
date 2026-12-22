#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run matched native compound JOIN profiles and independently check every retained observation."""

import argparse
import csv
import hashlib
import io
import json
import math
from pathlib import Path
import statistics
import subprocess
import tempfile


PROFILES = (
    ("using-small", "using", 16, 8, 8, 32, False),
    ("using-inline", "using", 4_096, 64, 32, 7, False),
    ("natural-inline", "natural", 4_096, 64, 32, 7, False),
    ("using-paged", "using", 20_000, 20_000, 10_000, 5, True),
    ("natural-paged", "natural", 20_000, 20_000, 20_000, 5, False),
    ("on-small", "on", 16, 8, 8, 32, False),
    ("on-selective", "on", 1_024, 1_024, 1_024, 3, False),
    ("on-skew", "on", 512, 256, 8, 5, False),
)
ARMS = ("prior_delta", "candidate_delta", "prior_consolidated", "candidate_consolidated", "reference")
REPEATS = 5


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def digest(path):
    result = hashlib.sha256()
    with Path(path).open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def command(*args):
    return subprocess.check_output(args, text=True).strip()


def mode(arm):
    if arm == "reference":
        return "reference"
    return "native-consolidated" if arm.endswith("consolidated") else "native-delta"


def cardinality(left, right, groups):
    matches = 0
    for ordinal in range(left):
        if ordinal % 17 != 0:
            group = ordinal % groups
            if group < right:
                matches += 1 + (right - 1 - group) // groups
    return matches


def validate(row, profile, arm):
    name, operation, left, right, groups, repetitions, work_limit = profile
    require(row["mode"] == mode(arm) and row["profile"] == name and row["operator"] == operation,
            "compound observation identity differs")
    require((row["left_rows"], row["right_rows"], row["groups"], row["repetitions"]) ==
            (left, right, groups, repetitions), "compound fixture coordinates differ")
    require(row["oracle"] == "all-cells-verified" and row["matches"] == cardinality(left, right, groups),
            "compound result differs from the independent cardinality oracle")
    first_error = "not-applicable" if arm == "reference" else (
        "projection-and-work-limit" if work_limit else "projection")
    require(row["first_error"] == first_error, "compound first-error oracle differs")
    layout = row["layout"]
    if arm == "reference":
        require(layout is None, "reference compound observation has a native placement witness")
    else:
        require(layout["consolidated_rows"] == ([left, right] if arm.endswith("consolidated") else [0, 0]),
                "compound logical placement differs from the native arm")
        require(len(layout["physical_segments"]) == 2 and
                all(type(segment) is bool for segment in layout["physical_segments"]),
                "compound physical placement witness differs")
        require(layout["physical_segments"] == [arm.endswith("consolidated")] * 2,
                "compound physical placement differs from the native arm")
    samples = row["samples_ns"]
    require(len(samples) == repetitions and all(type(value) is int and value > 0 for value in samples),
            "compound latency sample population differs")
    for field in ("setup_ns", "reopen_ns", "total_ns", "before_peak_rss_bytes"):
        require(type(row[field]) is int and row[field] > 0, "missing measured phase or resident peak")
    require(sum(samples) <= row["total_ns"], "query intervals exceed their enclosing workload")
    metrics = row["process_metrics"]
    require(metrics["scope"] == "self_process" and metrics["wall_ns"] == row["total_ns"],
            "compound process accounting boundary differs")
    require(0 < metrics["current_rss_bytes"] <= metrics["peak_rss_bytes"] and
            row["before_peak_rss_bytes"] <= metrics["peak_rss_bytes"],
            "compound resident measurement differs")
    for field in ("cpu_total_ns", "disk_read_bytes", "disk_write_bytes"):
        require(type(metrics[field]) is int and metrics[field] >= 0, "invalid process accounting")
    return row


def percentile(samples, fraction):
    return sorted(samples)[math.ceil(len(samples) * fraction) - 1]


def values(row):
    samples = row["samples_ns"]
    warm = samples[1:]
    metrics = row["process_metrics"]
    return {
        "first_query_ns": samples[0],
        "warm_query_p50_ns": percentile(warm, 0.5),
        "warm_query_p95_ns": percentile(warm, 0.95),
        "query_sum_ns": sum(samples),
        "result_rows_per_second": row["matches"] * len(samples) * 1e9 / sum(samples),
        "setup_ns": row["setup_ns"],
        "reopen_ns": row["reopen_ns"],
        "total_ns": row["total_ns"],
        "cpu_total_ns": metrics["cpu_total_ns"],
        "before_peak_rss_bytes": row["before_peak_rss_bytes"],
        "peak_rss_bytes": metrics["peak_rss_bytes"],
        "disk_read_bytes": metrics["disk_read_bytes"],
        "disk_write_bytes": metrics["disk_write_bytes"],
    }


def render(records):
    output = io.StringIO(newline="")
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(("profile", "left_rows", "right_rows", "matches", "metric", *ARMS,
                     "candidate_delta_over_prior_paired", "candidate_consolidated_over_prior_paired"))
    for profile in PROFILES:
        name, _, left, right, groups, _, _ = profile
        observations = {arm: [] for arm in ARMS}
        for repeat in range(REPEATS):
            for arm in ARMS:
                key = name, repeat, arm
                require(key in records, f"missing compound observation {key}")
                observations[arm].append(values(validate(records[key], profile, arm)))
        for metric in observations["prior_delta"][0]:
            medians = [statistics.median(record[metric] for record in observations[arm]) for arm in ARMS]
            ratios = []
            for layout in ("delta", "consolidated"):
                pairs = [(after[metric], before[metric]) for after, before in
                         zip(observations[f"candidate_{layout}"], observations[f"prior_{layout}"])]
                ratios.append(statistics.median(after / before for after, before in pairs)
                              if all(before != 0 for _, before in pairs) else "")
            writer.writerow((name, left, right, cardinality(left, right, groups), metric, *medians, *ratios))
    require(len(records) == len(PROFILES) * REPEATS * len(ARMS), "extra compound observations")
    return output.getvalue()


def read_records(directory):
    records = {}
    with (directory / "compound-raw.jsonl").open(encoding="utf-8") as source:
        for line in source:
            item = json.loads(line)
            key = item["profile"], item["repeat"], item["arm"]
            require(key not in records, f"duplicate compound observation {key}")
            records[key] = item["record"]
    return records


def verify(directory):
    records = read_records(directory)
    require(render(records) == (directory / "compound-summary.csv").read_text(encoding="utf-8"),
            "compound summary differs from independent recomputation")
    environment = json.loads((directory / "compound-environment.json").read_text(encoding="utf-8"))
    require(environment["probe_sha256"] == digest(Path(__file__).with_name("compound_join_probe.cpp")) and
            environment["runner_sha256"] == digest(Path(__file__)), "compound probe or runner digest differs")
    require(environment["profiles"] == [list(profile) for profile in PROFILES] and
            environment["repeats"] == REPEATS, "compound retained environment coordinates differ")
    expected = len(PROFILES) * REPEATS * len(ARMS)
    commands = (directory / "compound-commands.jsonl").read_text(encoding="utf-8").splitlines()
    require(len(commands) == expected, "compound command inventory differs")
    ordered = []
    for profile in PROFILES:
        for repeat in range(REPEATS):
            rotation = repeat % len(ARMS)
            for arm in ARMS[rotation:] + ARMS[:rotation]:
                ordered.append((profile[0], arm))
    for line, (profile, arm) in zip(commands, ordered):
        arguments = json.loads(line)
        require(len(arguments) == 4 and arguments[:3] ==
                [environment["binaries"][arm]["binary"], mode(arm), profile] and
                Path(arguments[3]).name == "db", "invalid compound process coordinates")
    print(f"{expected} compound observations and complete independently recomputed summary verified")


def run(args):
    require(args.prior is not None and args.candidate is not None and args.scratch is not None,
            "compound campaign requires prior, candidate and scratch coordinates")
    binaries = {"prior_delta": args.prior, "prior_consolidated": args.prior,
                "candidate_delta": args.candidate, "candidate_consolidated": args.candidate,
                "reference": args.candidate}
    identity = {}
    for arm, binary in binaries.items():
        require(command("lipo", "-archs", str(binary)) == "arm64", "compound probe is not native arm64")
        identity[arm] = {"binary": str(binary), "sha256": digest(binary),
                         "linkage": command("otool", "-L", str(binary))}
    environment = {
        "binaries": identity,
        "profiles": PROFILES,
        "repeats": REPEATS,
        "probe_sha256": digest(Path(__file__).with_name("compound_join_probe.cpp")),
        "runner_sha256": digest(Path(__file__)),
        "macos": command("sw_vers"),
        "host": command("sysctl", "-n", "hw.model"),
        "memory_bytes": int(command("sysctl", "-n", "hw.memsize")),
        "logical_processors": int(command("sysctl", "-n", "hw.ncpu")),
        "compiler": command("xcrun", "clang++", "--version"),
    }
    records = {}
    commands = []
    raw = []
    for profile in PROFILES:
        name = profile[0]
        for repeat in range(REPEATS):
            rotation = repeat % len(ARMS)
            for arm in ARMS[rotation:] + ARMS[:rotation]:
                with tempfile.TemporaryDirectory(prefix="compound-join-", dir=args.scratch) as root:
                    invocation = [str(binaries[arm]), mode(arm), name, str(Path(root) / "db")]
                    completed = subprocess.run(invocation, capture_output=True, text=True, timeout=180, check=True)
                    require(not completed.stderr.strip(), "unexpected compound probe diagnostic")
                    observation = validate(json.loads(completed.stdout), profile, arm)
                    records[name, repeat, arm] = observation
                    commands.append(json.dumps(invocation))
                    raw.append(json.dumps({"profile": name, "repeat": repeat, "arm": arm, "record": observation}))
                    print(f"{name}, pair {repeat + 1}, {arm}", flush=True)
    summary = render(records)
    for arm, binary in binaries.items():
        require(digest(binary) == identity[arm]["sha256"], "compound binary changed during measurement")
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "compound-raw.jsonl").write_text("\n".join(raw) + "\n", encoding="utf-8")
    (args.output / "compound-commands.jsonl").write_text("\n".join(commands) + "\n", encoding="utf-8")
    (args.output / "compound-summary.csv").write_text(summary, encoding="utf-8")
    (args.output / "compound-environment.json").write_text(json.dumps(environment, indent=2) + "\n",
                                                          encoding="utf-8")
    verify(args.output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prior", type=Path)
    parser.add_argument("--candidate", type=Path)
    parser.add_argument("--scratch", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    if args.verify_only:
        verify(args.output)
    else:
        run(args)


if __name__ == "__main__":
    main()
