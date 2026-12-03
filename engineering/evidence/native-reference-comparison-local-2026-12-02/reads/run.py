# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure validated read batches with alternating backend order."""

import argparse
import csv
import json
from pathlib import Path
from statistics import median
import subprocess


CASES = {
    "point_hit": 2048,
    "point_miss": 2048,
    "ordered_range_16": 256,
    "filtered_count": 32,
    "unordered_top_16": 16,
}
POPULATIONS = {
    "memory-1000": ("memory", 1_000),
    "memory-50000": ("memory", 50_000),
    "memory-100000": ("memory", 100_000),
    "file-1000": ("file", 1_000),
    "file-100000": ("file", 100_000),
}


def observe(binary, data, backend, mode, rows, pair, order):
    reuse_first = backend == "sqlite" and pair % 2 == 0
    cli_backend = "sqlite_reuse_first" if reuse_first else backend
    command = [str(binary), cli_backend, mode, str(rows)]
    if mode == "file":
        command.append(str(data))
    variants = ("sqlite", "sqlite_reused") if backend == "sqlite" else (backend,)
    observed = set()
    result = []
    lines = subprocess.check_output(command, text=True).splitlines()
    for variant, participants, case, iterations, elapsed, digest in csv.reader(lines):
        assert variant in variants and (variant, case) not in observed
        assert int(iterations) == CASES[case] and int(elapsed) > 0 and int(digest) >= 0
        assert (1 <= int(participants) <= 8 if variant == "glifistore_auto" else int(participants) == 1)
        observed.add((variant, case))
        result.append(dict(
            mode=mode, rows=rows, pair=pair, backend_order=order, backend=variant,
            reference_reuse_first=reuse_first if backend == "sqlite" else None,
            participants=int(participants), case=case, iterations=int(iterations),
            elapsed_ns=int(elapsed), exact_digest=int(digest), verified=True,
        ))
    assert len(observed) == len(CASES) * len(variants) and not any(data.iterdir())
    return result


def run_population(binary, data, observations, groups, mode, rows, samples, backends):
    population = "automatic" if "glifistore_auto" in backends else "matched"
    for pair in range(1, samples + 1):
        order = backends if pair % 2 else tuple(reversed(backends))
        records = []
        for backend in order:
            records.extend(observe(binary, data, backend, mode, rows, pair, order))
        for case in CASES:
            assert len({record["exact_digest"] for record in records if record["case"] == case}) == 1
        for record in records:
            key = (population, mode, rows, record["case"], record["backend"])
            groups.setdefault(key, []).append(record["elapsed_ns"] / record["iterations"])
            print(json.dumps({"population": population, **record}), file=observations)
    print(f"{population}-{mode}-{rows}: {samples} verified pairs", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 10, 2), default=9)
    parser.add_argument("--population", choices=tuple(POPULATIONS), action="append")
    parser.add_argument("--auto", action="store_true", help="add separate 100,000-row in-memory GlifiStore control")
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    data = args.data.resolve(strict=True)
    output = args.output.resolve(strict=True)
    assert binary.is_file() and data.is_dir() and not any(data.iterdir()) and output.is_dir()
    groups = {}
    with (output / "paired.jsonl").open("x", encoding="utf-8") as observations:
        for name in (dict.fromkeys(args.population) if args.population else POPULATIONS):
            mode, rows = POPULATIONS[name]
            run_population(binary, data, observations, groups, mode, rows, args.pairs, ("glifistore", "sqlite"))
        if args.auto:
            run_population(binary, data, observations, groups, "memory", 100_000, args.pairs,
                           ("glifistore", "glifistore_auto"))
    with (output / "summary.csv").open("x", encoding="utf-8") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("population", "mode", "rows", "case", "backend", "samples", "min_ns", "median_ns", "max_ns"))
        for key, values in sorted(groups.items()):
            assert len(values) == args.pairs
            writer.writerow((*key, len(values), min(values), median(values), max(values)))


if __name__ == "__main__":
    main()
