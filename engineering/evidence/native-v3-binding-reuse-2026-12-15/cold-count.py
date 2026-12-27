#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect a fresh-file COUNT control with the stock native Release scale probe."""

import argparse
import csv
from datetime import datetime
import gzip
import json
from pathlib import Path
import runpy
from statistics import median
from types import SimpleNamespace


ORACLE = "engineering/evidence/native-v3-paged-reference-2026-12-13/run.py"
ARMS = ("prior", "candidate")
SHAPES = (("delta", 1_000, 3), ("consolidated", 100_000, 30))
PAIRS = 3
SETUP = ("open", "load", "commit", "consolidate")


def measure(trial):
    count = trial["queries"]["count"]
    phases = trial["phases"]
    metrics = {
        "count_first_ns": count["first_ns"],
        "count_warm_ns": median(count["warm_samples_ns"]),
        "setup_ns": sum(phases[name]["ns"] for name in SETUP if phases[name] is not None),
        "peak_rss_bytes": trial["peak_rss_bytes"],
        "main_bytes": trial["main_bytes"],
        "allocated_bytes": trial["scratch_allocated_bytes"],
    }
    metrics.update({f"{name}_ns": phases[name]["ns"] for name in SETUP if phases[name] is not None})
    return metrics


def collect(args, oracle, binaries):
    with (
        (args.output / "count-commands.jsonl").open("x", encoding="utf-8") as commands,
        gzip.open(args.output / "count-scale.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "count-summary.csv").open("x", encoding="utf-8") as summary,
    ):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("engine", "rows", "columns", "pairs", "metric", "prior_median",
                         "candidate_median", "paired_candidate_over_prior", "min_paired_ratio", "max_paired_ratio"))
        ordinal = 0
        for engine, rows, columns in SHAPES:
            observations = {arm: [] for arm in ARMS}
            for repeat in range(1, PAIRS + 1):
                order = ARMS if repeat % 2 else ARMS[::-1]
                for arm in order:
                    ordinal += 1
                    probe = SimpleNamespace(scale=binaries[arm], scratch=args.scratch, timeout=360)
                    result, _ = oracle["scale_trial"](
                        probe, args.output, engine, "durable", rows, columns, repeat, ordinal, False, commands)
                    print(json.dumps(result | {"arm": arm, "order": order}, allow_nan=False, sort_keys=True),
                          file=raw, flush=True)
                    oracle["require"](result["status"] == "ok", f"COUNT control {ordinal} was not admitted")
                    observations[arm].append(measure(result))
            for metric in observations["prior"][0]:
                prior, current = ([sample[metric] for sample in observations[arm]] for arm in ARMS)
                ratios = [b / a for a, b in zip(prior, current)]
                writer.writerow((engine, rows, columns, PAIRS, metric, median(prior), median(current), median(ratios),
                                 min(ratios), max(ratios)))
            summary.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_build", "candidate_build", "scratch", "output"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    helper = args.repo / ORACLE
    oracle = runpy.run_path(str(helper))
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    require(command(("uname", "-m")) == "arm64" and command(("uname", "-s")) == "Darwin",
            "the paired run requires native Apple arm64")
    require(args.prior_build != args.candidate_build and args.scratch.is_dir(),
            "need two distinct Release trees and an existing scratch parent")
    binaries, arms = {}, {}
    for arm in ARMS:
        build = getattr(args, arm + "_build")
        source = Path(command(("git", "rev-parse", "--show-toplevel"), build)).resolve()
        binary = build / "glifistore_reference_scale"
        release = oracle["check_release"](source, binary)
        require(command(("lipo", "-archs", str(binary))) == "arm64", f"{arm} binary is not native arm64")
        binaries[arm] = binary
        arms[arm] = {
            "source": str(source),
            "revision": command(("git", "rev-parse", "HEAD"), source),
            "release": release,
            "binary": oracle["binary_manifest"](binary),
        }
    require(arms["prior"]["source"] != arms["candidate"]["source"], "Release builds share a source")
    require(arms["prior"]["release"] == arms["candidate"]["release"], "paired Release flags differ")
    require(arms["prior"]["binary"]["linkage"].splitlines()[1:] ==
            arms["candidate"]["binary"]["linkage"].splitlines()[1:], "binary dynamic linkage differs")

    input_paths = {"runner": Path(__file__), "scale_oracle": helper}
    environment = {
        "started": datetime.now().astimezone().isoformat(),
        "host": command(("sw_vers",)),
        "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")),
        "shapes": SHAPES,
        "pairs": PAIRS,
        "arms": arms,
        "input_sha256": {name: digest(path) for name, path in input_paths.items()},
    }
    args.output.mkdir()
    output = args.output / "count-environment.json"
    output.write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")
    collect(args, oracle, binaries)
    for arm in ARMS:
        require(arms[arm]["binary"] == oracle["binary_manifest"](binaries[arm]), f"{arm} binary changed")
    require(environment["input_sha256"] == {name: digest(path) for name, path in input_paths.items()},
            "the collection inputs changed")
    environment["finished"] = datetime.now().astimezone().isoformat()
    output.write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
