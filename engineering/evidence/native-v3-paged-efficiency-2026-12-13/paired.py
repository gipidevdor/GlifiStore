#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare V3 revisions with the retained scale oracle and an external control."""

import argparse
from collections import defaultdict
import csv
import gzip
import json
from pathlib import Path
import runpy
from statistics import median
from types import SimpleNamespace


CASES = ((1_000, 30), (100_000, 30), (1_000_000, 30))
LAYOUTS = ("delta", "consolidated")
REPEATS = 3


def metrics(trial):
    observations = {name: phase["ns"] for name, phase in trial["phases"].items() if phase}
    for query, values in trial["queries"].items():
        observations[f"{query}_first"] = values["first_ns"]
        observations[f"{query}_warm"] = median(values["warm_samples_ns"])
    observations.update({name: trial[name] for name in ("peak_rss_bytes", "main_bytes", "scratch_allocated_bytes")})
    return observations


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "after", "before_point", "after_point", "oracle", "output", "scratch",
                 "source", "prior_source"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=Path)
    parser.add_argument("--render-only", action="store_true")
    args = parser.parse_args()
    oracle = runpy.run_path(str(args.oracle))
    require = oracle["require"]
    binaries = {"before": args.before, "after": args.after, "reference": args.before}
    point_binaries = {"before": args.before_point, "after": args.after_point}
    source_dirs = {"before": args.prior_source, "after": args.source}
    release = {
        role: oracle["check_release"](source_dirs[role].resolve(), path.resolve())
        for role, path in binaries.items() if role in source_dirs
    }
    require(release["before"] == release["after"], "Release settings differ")
    manifests = {role: oracle["binary_manifest"](binary) for role, binary in binaries.items()}
    point_manifests = {role: oracle["binary_manifest"](binary) for role, binary in point_binaries.items()}
    if not args.render_only:
        collect(args, oracle, binaries, point_binaries)
    with gzip.open(args.output / "raw.jsonl.gz", "rt", encoding="utf-8") as raw:
        trials = [oracle["checked_json"](line) for line in raw]
    with gzip.open(args.output / "point.jsonl.gz", "rt", encoding="utf-8") as raw:
        point = [oracle["checked_json"](line) for line in raw if line]
    require(len(trials) == 39 and all(t["status"] == "ok" and t["wal_bytes"] == 0 for t in trials),
            "incomplete durable comparison")
    require(sum(t["record"] == "sample" and t["verified"] and t["wal_bytes_after_close"] == 0 for t in point)
            == 40, "incomplete committed UPDATE comparison")
    observations = defaultdict(dict)
    for trial in trials:
        shape = (trial["rows"], trial["columns"])
        outcome = {name: (sample["rows"], sample["digest"]) for name, sample in trial["queries"].items()}
        require(outcome == oracle["exact_oracle"](*shape), "scale record differs from the independent oracle")
        for metric, value in metrics(trial).items():
            samples = observations[(*shape, trial["engine"], metric)]
            tag = (trial["arm"], trial["repeat"])
            require(tag not in samples, "duplicate scale observation")
            samples[tag] = value
    with (args.output / "summary.csv").open("w", encoding="utf-8") as report:
        table = csv.writer(report, lineterminator="\n")
        table.writerow(("rows", "columns", "layout", "metric", "before_median", "after_median",
                        "reference_median", "paired_after_over_before"))
        for (rows, columns, layout, metric), samples in sorted(observations.items()):
            def sample(role):
                return [samples[role, repeat] for repeat in range(1, REPEATS + 1) if (role, repeat) in samples]

            before, after, reference = (sample(role) for role in binaries)
            require(all(len(s) in (0, REPEATS) for s in (before, after, reference)), "incomplete cohort")
            ratio = median(new / old for old, new in zip(before, after)) if before else ""
            table.writerow((rows, columns, layout, metric, median(before) if before else "",
                            median(after) if after else "", median(reference) if reference else "", ratio))
    require(all(oracle["binary_manifest"](binary) == manifests[role] for role, binary in binaries.items()),
            "a measured binary changed")
    require(all(oracle["binary_manifest"](binary) == point_manifests[role]
                for role, binary in point_binaries.items()), "a measured point binary changed")
    provenance = {
        "revision_before": oracle["command"](("git", "rev-parse", "HEAD"), args.prior_source),
        "binaries": manifests, "point_binaries": point_manifests, "release": release, "trials": len(trials),
        "hardware": oracle["command"](("sysctl", "-n", "machdep.cpu.brand_string")),
        "os": oracle["command"](("sw_vers",)),
        "scratch_allocated_bytes_cumulative": sum(trial["scratch_allocated_bytes"] for trial in trials),
        "oracle_sha256": oracle["sha"](args.oracle),
    }
    (args.output / "environment.json").write_text(json.dumps(provenance, indent=2) + "\n", encoding="utf-8")


def collect(args, oracle, binaries, point_binaries):
    args.output.mkdir()
    ordinal = 0
    with gzip.open(args.output / "raw.jsonl.gz", "xt", encoding="utf-8") as raw, \
            (args.output / "commands.jsonl").open("x", encoding="utf-8") as commands:
        for rows, columns in CASES:
            for repeat in range(1, REPEATS + 1):
                schedule = [(role, layout) for layout in LAYOUTS for role in ("before", "after")]
                if repeat % 2 == 0:
                    schedule.reverse()
                if rows == CASES[-1][0]:
                    schedule.insert(repeat, ("reference", "reference"))
                for role, layout in schedule:
                    ordinal += 1
                    trial, _ = oracle["scale_trial"](
                        SimpleNamespace(scale=binaries[role], scratch=args.scratch, timeout=360),
                        args.output, layout, "durable", rows, columns, repeat, ordinal, False, commands,
                    )
                    trial["arm"] = role
                    print(json.dumps(trial, separators=(",", ":"), sort_keys=True), file=raw, flush=True)
                    oracle["require"](trial["status"] == "ok", f"trial {ordinal} failed the exact scale oracle")
        with gzip.open(args.output / "point.jsonl.gz", "xt", encoding="utf-8") as point_raw:
            for role, binary in point_binaries.items():
                for trial in oracle["point_samples"](args.output, binary, args.scratch, commands, 360):
                    print(json.dumps(trial | {"arm": role}, separators=(",", ":"), sort_keys=True),
                          file=point_raw, flush=True)


if __name__ == "__main__":
    main()
