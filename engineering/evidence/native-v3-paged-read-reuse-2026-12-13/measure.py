#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Pair V3 Release SQL reads on checked text and scale fixtures."""

import argparse
from collections import defaultdict
import csv
import gzip
import json
from pathlib import Path
import runpy
from statistics import median
from tempfile import TemporaryDirectory
from types import SimpleNamespace


ARMS = ("prior", "candidate")
TEXT_CASES = ((1000, 3), (100000, 7))
SCALE_CASES = (("delta", 1000), ("delta", 1000000), ("consolidated", 100000))


def order(pair):
    return ARMS if pair % 2 else ARMS[::-1]


def timed_results(trial):
    for query, values in trial["queries"].items():
        yield query + "_first", values["first_ns"]
        yield query + "_warm", median(values["warm_samples_ns"])
    yield "peak_rss_bytes", trial["peak_rss_bytes"]
    yield "main_bytes", trial["main_bytes"]


def text_trials(args, oracle, commands, results):
    probe = runpy.run_path(str(args.text_oracle))
    binaries = {"prior": args.prior_text, "candidate": args.candidate_text}
    with gzip.open(args.output / "text.jsonl.gz", "xt", encoding="utf-8") as raw:
        for rows, pairs in TEXT_CASES:
            for pair in range(1, pairs + 1):
                for arm in order(pair):
                    print("TEXT", rows, pair, arm, flush=True)
                    with TemporaryDirectory(prefix="text-", dir=args.scratch) as fresh:
                        fixture = Path(fresh)
                        command = [str(binaries[arm]), "native", "file", "single", str(rows),
                                   str(fixture / "entries.gsdb")]
                        print(json.dumps(command), file=commands, flush=True)
                        documents = probe["read_observation"](binaries[arm], "native", "file", "single",
                                                              rows, fixture)
                        allocated = oracle["allocation"](fixture)
                    trial = {"rows": rows, "pair": pair, "arm": arm, "allocation_bytes": allocated,
                             "observation": documents}
                    print(json.dumps(trial, separators=(",", ":"), sort_keys=True), file=raw, flush=True)
                    for observation in documents:
                        if observation["record"] == "sample":
                            key = ("text", "delta", rows, 2, observation["case"])
                            results[key][arm, pair] = observation["median_ns"]


def scale_trials(args, oracle, commands, results):
    binaries = {"prior": args.prior_scale, "candidate": args.candidate_scale}
    ordinal = 0
    with gzip.open(args.output / "scale.jsonl.gz", "xt", encoding="utf-8") as raw:
        for layout, rows in SCALE_CASES:
            for pair in range(1, 4):
                for arm in order(pair):
                    ordinal += 1
                    trial, _ = oracle["scale_trial"](
                        SimpleNamespace(scale=binaries[arm], scratch=args.scratch, timeout=360),
                        args.output, layout, "durable", rows, 30, pair, ordinal, False, commands,
                    )
                    print(json.dumps(trial | {"arm": arm}, separators=(",", ":"), sort_keys=True),
                          file=raw, flush=True)
                    oracle["require"](trial["status"] == "ok", f"scale witness {ordinal} failed")
                    for metric, value in timed_results(trial):
                        results["scale", layout, rows, 30, metric][arm, pair] = value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("prior_text", "candidate_text", "prior_scale", "candidate_scale",
                 "text_oracle", "scale_oracle", "prior_source", "candidate_source", "scratch", "output"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=Path)
    args = parser.parse_args()
    oracle = runpy.run_path(str(args.scale_oracle))
    require, command = oracle["require"], oracle["command"]
    releases = {
        arm: oracle["check_release"](source.resolve(), executable.resolve())
        for arm, source, executable in (("prior", args.prior_source, args.prior_scale),
                                        ("candidate", args.candidate_source, args.candidate_scale))
    }
    require(releases["prior"] == releases["candidate"], "Release settings differ")
    binaries = (args.prior_text, args.candidate_text, args.prior_scale, args.candidate_scale)
    fingerprints = [oracle["binary_manifest"](binary) for binary in binaries]
    args.output.mkdir()
    results = defaultdict(dict)
    with (args.output / "commands.jsonl").open("x", encoding="utf-8") as commands:
        text_trials(args, oracle, commands, results)
        scale_trials(args, oracle, commands, results)
    with (args.output / "summary.csv").open("x", encoding="utf-8") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("fixture", "layout", "rows", "columns", "metric", "pairs", "prior_median",
                         "candidate_median", "paired_candidate_over_prior"))
        for key, entries in sorted(results.items()):
            pairs = len(entries) // 2
            require(set(entries) == {(arm, i) for arm in ARMS for i in range(1, pairs + 1)},
                    "incomplete pairing")
            old, new = ([entries[arm, i] for i in range(1, pairs + 1)] for arm in ARMS)
            writer.writerow((*key, pairs, median(old), median(new), median(b / a for a, b in zip(old, new))))
    require([oracle["binary_manifest"](binary) for binary in binaries] == fingerprints,
            "a measured binary changed")
    environment = {
        "revision_prior": command(("git", "rev-parse", "HEAD"), args.prior_source),
        "revision_candidate": command(("git", "rev-parse", "HEAD"), args.candidate_source),
        "release": releases, "binaries": fingerprints, "host": command(("sw_vers",)),
        "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")),
        "oracle_sha256": {name: oracle["sha"](getattr(args, name)) for name in ("scale_oracle", "text_oracle")},
    }
    (args.output / "environment.json").write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
