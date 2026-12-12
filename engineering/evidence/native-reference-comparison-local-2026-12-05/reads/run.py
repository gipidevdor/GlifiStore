# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record serial paired warm read observations and untimed reference query plans."""

import argparse
from collections import defaultdict
import csv
import json
from pathlib import Path
from statistics import median
import subprocess


CASES = {
    "point_hit": 2_048,
    "point_miss": 2_048,
    "ordered_range_16": 256,
    "filtered_count": 32,
    "unordered_top_16": 16,
    "count_sum_min_max": 4,
    "group_having": 4,
    "distinct": 4,
    "text_equality_count": 4,
    "ascii_like": 4,
    "unicode_like": 4,
    "calendar_text_range": 4,
    "conditional_rows_16": 4,
    "owning_text_rows": 4,
}
POPULATIONS = {
    "memory-1000": ("memory", 1_000),
    "memory-50000": ("memory", 50_000),
    "memory-100000": ("memory", 100_000),
    "file-1000": ("file", 1_000),
    "file-100000": ("file", 100_000),
}


def checked(condition, context):
    if not condition:
        raise ValueError(context)


def call(binary, data, backend, mode, rows):
    command = [str(binary), backend, mode, str(rows)]
    if mode == "file":
        command.append(str(data))
    process = subprocess.run(command, capture_output=True, text=True, timeout=180, check=True)
    checked(not process.stderr, f"unexpected probe diagnostic: {process.stderr}")
    checked(not any(data.iterdir()), "probe left an owned database or sidecar behind")
    return command, list(map(json.loads, process.stdout.splitlines()))


def check_configuration(config, backend, mode, rows, reference_version):
    checked(config["record"] == "configuration" and config["backend"] == backend
            and config["rows_per_table"] == rows and config["mode"] == mode,
            f"unexpected observation dimensions: {config}")
    checked(config["build_configuration"] == "Release" and config["architecture"] == "arm64",
            f"unsupported benchmark build: {config}")
    participants = config["participants"]
    checked(1 <= participants <= 8 if backend == "glifistore_auto" else participants == 1,
            f"unexpected engine participant count: {config}")
    if backend.startswith("sqlite"):
        checked(config["sqlite_version"] == config["sqlite_header_version"] == reference_version
                and config["sqlite_source_id"] and config["sqlite_auxiliary_workers"] == 0,
                f"incorrect reference identity or worker count: {config}")
        if mode == "file":
            pragmas = config["pragmas"]
            checked(config["journal"] == "wal"
                    and (pragmas["synchronous"], pragmas["fullfsync"], pragmas["checkpoint_fullfsync"],
                         pragmas["wal_autocheckpoint"]) == (2, 1, 1, 0),
                    f"incorrect reference file settings: {config}")


def observe(binary, data, backend, mode, rows, pair, order, version):
    reuse_first = backend == "sqlite" and pair % 4 in (2, 3)
    cli_mode = "sqlite_reuse_first" if reuse_first else backend
    command, records = call(binary, data, cli_mode, mode, rows)
    config, *samples, peak = records
    check_configuration(config, backend, mode, rows, version)
    checked(peak["record"] == "peak" and type(peak["peak_rss_bytes"]) is int and peak["peak_rss_bytes"] > 0,
            f"missing process peak: {peak}")
    variants = ("sqlite", "sqlite_reused") if backend == "sqlite" else (backend,)
    seen = set()
    for sample in samples:
        key = sample["backend"], sample["case"]
        checked(sample["record"] == "sample" and key not in seen and key[0] in variants
                and key[1] in CASES and sample["participants"] == config["participants"]
                and sample["iterations"] == CASES[key[1]] and type(sample["elapsed_ns"]) is int
                and sample["elapsed_ns"] > 0 and type(sample["exact_digest"]) is int
                and sample["exact_digest"] >= 0 and sample["verified"] is True, f"invalid sample: {sample}")
        for counter in ("warm_reprepare", "timed_reprepare"):
            value = sample[counter]
            checked(type(value) is int and value >= 0 and (key[0] == "sqlite_reused" or value == 0),
                    f"invalid native reprepare counter: {sample}")
        seen.add(key)
    checked(seen == {(variant, case) for variant in variants for case in CASES}, f"incomplete case set: {seen}")
    return dict(mode=mode, rows=rows, pair=pair, backend_order=order, backend=backend,
                reference_reuse_first=reuse_first if backend == "sqlite" else None,
                command=command, configuration=config, peak_rss_bytes=peak["peak_rss_bytes"],
                samples=samples)


def collect(binary, data, stream, summary, peaks, mode, rows, pairs, backends, version):
    population = "automatic" if "glifistore_auto" in backends else "matched"
    for pair in range(1, pairs + 1):
        order = backends if pair % 2 else tuple(reversed(backends))
        processes = [observe(binary, data, backend, mode, rows, pair, order, version) for backend in order]
        checked(len({proc["configuration"]["configure_revision"] for proc in processes}) == 1,
                "paired source revisions differ")
        samples = [sample for proc in processes for sample in proc["samples"]]
        for case in CASES:
            checked(len({sample["exact_digest"] for sample in samples if sample["case"] == case}) == 1,
                    f"paired result identity differs for {case}")
        for proc in processes:
            peaks[population, mode, rows, proc["backend"]].append(proc["peak_rss_bytes"])
            print(json.dumps({"population": population, **proc}, ensure_ascii=False), file=stream)
        for sample in samples:
            summary[population, mode, rows, sample["case"], sample["backend"]].append(
                sample["elapsed_ns"] / sample["iterations"])
    print(f"{population}-{mode}-{rows}: {pairs} verified pairs", flush=True)


def plans(binary, data, stream, populations, version):
    for mode, rows in populations:
        command, records = call(binary, data, "sqlite_plan", mode, rows)
        config, *observations = records
        check_configuration(config, "sqlite_plan", mode, rows, version)
        checked([item["case"] for item in observations] == list(CASES), "incomplete plan set")
        for item in observations:
            checked(item["record"] == "plan" and item["plan"], f"invalid plan: {item}")
        print(json.dumps(dict(command=command, configuration=config, plans=observations), ensure_ascii=False),
              file=stream)


def summarize(output, groups, peaks, pairs):
    with (output / "summary.csv").open("x", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("population", "mode", "rows", "case", "backend", "samples", "min_ns",
                         "median_ns", "max_ns", "median_paired_over_glifistore"))
        for key, values in sorted(groups.items()):
            checked(len(values) == pairs, f"incomplete timing summary: {key}")
            serial = groups[(*key[:-1], "glifistore")]
            speed = median(value / native for value, native in zip(values, serial))
            writer.writerow((*key, len(values), min(values), median(values), max(values), speed))
    with (output / "peak.csv").open("x", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("population", "mode", "rows", "backend", "samples", "min_bytes",
                         "median_bytes", "max_bytes"))
        for key, values in sorted(peaks.items()):
            checked(len(values) == pairs, f"incomplete RSS summary: {key}")
            writer.writerow((*key, len(values), min(values), median(values), max(values)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 10, 2), default=9)
    parser.add_argument("--population", choices=tuple(POPULATIONS), action="append")
    parser.add_argument("--auto", action="store_true", help="add the automatic GlifiStore worker control")
    parser.add_argument("--skip-plans", action="store_true")
    parser.add_argument("--reference-version", default="3.54.1")
    args = parser.parse_args()
    binary, data, output = (path.resolve(strict=True) for path in (args.binary, args.data, args.output))
    checked(binary.is_file() and data.is_dir() and not any(data.iterdir()) and output.is_dir()
            and data != output, "expected a binary, an empty data directory and a separate results directory")
    names = dict.fromkeys(args.population) if args.population else POPULATIONS
    populations = [POPULATIONS[name] for name in names]
    groups, peaks = defaultdict(list), defaultdict(list)
    with (output / "paired.jsonl").open("x", encoding="utf-8") as observations:
        for mode, rows in populations:
            collect(binary, data, observations, groups, peaks, mode, rows, args.pairs,
                    ("glifistore", "sqlite"), args.reference_version)
        if args.auto:
            collect(binary, data, observations, groups, peaks, "memory", 100_000, args.pairs,
                    ("glifistore", "glifistore_auto"), args.reference_version)
    summarize(output, groups, peaks, args.pairs)
    if not args.skip_plans:
        with (output / "plans.jsonl").open("x", encoding="utf-8") as outputs:
            plans(binary, data, outputs, populations, args.reference_version)


if __name__ == "__main__":
    main()
