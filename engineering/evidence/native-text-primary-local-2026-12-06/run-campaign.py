#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run bounded paired native TEXT primary-key workloads on isolated fixtures."""

import argparse
import itertools
import json
from pathlib import Path
import subprocess
import tempfile


SHAPES = {"single": 1, "composite": 2}
SIZES = (1_000, 100_000)
ARMS = ("native", "reference")
READ_CASES = {"point_hit", "point_miss", "range_16"}


def invoke(executable, *args, timeout=120):
    result = subprocess.run(
        [str(executable), *map(str, args)], check=True, capture_output=True,
        text=True, timeout=timeout,
    )
    if result.stderr:
        raise RuntimeError(f"{executable.name} {args}: {result.stderr.strip()}")
    return [json.loads(line) for line in result.stdout.splitlines() if line]


def read_observation(executable, arm, mode, shape, rows, fixture):
    flags = (fixture / "entries.gsdb",) if mode == "file" else ()
    documents = invoke(executable, arm, mode, shape, rows, *flags)
    configs = [item for item in documents if item["record"] == "configuration"]
    assert len(configs) == 1, documents
    config = configs[0]
    assert (config["backend"], config["mode"], config["shape"], config["rows"], config["workers"]) == (
        arm, mode, shape, rows, 1
    ), config
    cases = READ_CASES | ({"point_hit_and"} if shape == "composite" else set())
    samples = [item for item in documents if item["record"] == "sample"]
    assert len(samples) == len(cases) and {item["case"] for item in samples} == cases
    assert all(
        item["oracle"] == "all_cells_exact" and item["median_ns"] > 0 and item["iterations"] > 0
        for item in samples
    ), samples
    return documents


def write_observation(executable, arm, mode, shape, rows, fixture):
    name = "glifistore" if arm == "native" else "reference"
    documents = invoke(executable, name, mode, SHAPES[shape], rows, fixture)
    assert len(documents) == 1, documents
    observation = documents[0]
    assert (observation["backend"], observation["mode"], observation["key_columns"], observation["rows"]) == (
        name, mode, SHAPES[shape], rows
    ), observation
    assert observation["batch_rows"] == 128 and observation["survivors"] == rows - 1
    assert observation["validated_live"], observation
    if mode == "file":
        assert observation["validated_reopen"] and observation["wal_bytes"] == 0, observation
    fields = ("insert", "update", "delete")
    assert all(observation[operation]["total_ns"] > 0 for operation in fields), observation
    return observation


def lifecycle_observation(executable, arm, shape, rows, fixture):
    documents = invoke(executable, "probe", arm, shape, rows, fixture)
    assert len(documents) == 1, documents
    observation = documents[0]
    assert (observation["backend"], observation["degree"], observation["rows"]) == (
        arm, SHAPES[shape], rows
    ), observation
    assert observation["verified"] and observation["open_plus_first_key_ns"] > 0, observation
    assert observation["peak_rss_bytes"] >= observation["rss_after_bytes"] > 0, observation
    return observation


def prepare_lifecycle(executable, shape, rows, scratch):
    fixtures = {}
    for arm in ARMS:
        fixture = scratch / f"{arm}.gsdb"
        invoke(executable, "seed", arm, shape, rows, fixture)
        invoke(executable, "verify", arm, shape, rows, fixture)
        fixtures[arm] = fixture
    return fixtures


def arm_orders(phase, rows, pairs, fresh):
    if phase == "reads" and rows == SIZES[-1] and fresh:
        rotations = list(itertools.permutations((*ARMS, "reference-fresh")))
        return [rotations[index % len(rotations)] for index in range(pairs)]
    return [ARMS if index % 2 == 0 else ARMS[::-1] for index in range(pairs)]


def measure_phase(phase, executable, scratch, output, pairs, fresh):
    modes = ("file",) if phase == "lifecycle" else ("memory", "file")
    with output.open("x", encoding="utf-8") as raw:
        for rows, shape, mode in itertools.product(SIZES, SHAPES, modes):
            with tempfile.TemporaryDirectory(dir=scratch) as cohort_dir:
                cohort = Path(cohort_dir)
                fixtures = (
                    prepare_lifecycle(executable, shape, rows, cohort) if phase == "lifecycle" else {}
                )
                for pair, order in enumerate(arm_orders(phase, rows, pairs, fresh), 1):
                    for arm in order:
                        if phase == "lifecycle":
                            result = lifecycle_observation(executable, arm, shape, rows, fixtures[arm])
                        else:
                            with tempfile.TemporaryDirectory(dir=cohort) as process_dir:
                                observe = read_observation if phase == "reads" else write_observation
                                result = observe(executable, arm, mode, shape, rows, Path(process_dir))
                        print(json.dumps(dict(
                            phase=phase, mode=mode, shape=shape, rows=rows, pair=pair,
                            arm=arm, order=order, observation=result,
                        ), sort_keys=True), file=raw, flush=True)
            print(f"{phase} {mode} {shape} {rows}: {pairs} verified pairs", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("phase", choices=("reads", "writes", "lifecycle"))
    parser.add_argument("executable", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, default=7, choices=range(1, 16))
    parser.add_argument("--fresh-reference", action="store_true")
    args = parser.parse_args()
    measure_phase(
        args.phase, args.executable.resolve(), args.scratch.resolve(), args.output,
        args.pairs, args.fresh_reference,
    )


if __name__ == "__main__":
    main()
