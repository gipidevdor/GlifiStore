#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure selective decoding and opt-in consolidation against the first candidate."""

import argparse
from collections import defaultdict
import csv
import gzip
import json
from pathlib import Path
import runpy
from statistics import median
import subprocess
from tempfile import TemporaryDirectory


CASES = (
    ("delta", 10_000, 10, False),
    ("delta", 100_000, 30, False),
    ("delta", 1_000_000, 30, False),
    ("consolidated", 100_000, 30, False),
    ("consolidated", 100_000, 30, True),
    ("consolidated", 1_000_000, 30, True),
)
WORKER_CASES = (("consolidated", 100_000, 30, True), ("consolidated", 1_000_000, 30, True))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "after", "oracle", "output", "scratch"):
        parser.add_argument("--" + name, required=True, type=Path)
    args = parser.parse_args()
    oracle = runpy.run_path(str(args.oracle))
    require = oracle["require"]
    binaries = {"before": args.before, "after": args.after}
    fingerprints = {role: oracle["binary_manifest"](binary) for role, binary in binaries.items()}
    args.output.mkdir()
    observations = defaultdict(dict)
    with gzip.open(args.output / "followup.jsonl.gz", "xt", encoding="utf-8") as raw, \
            (args.output / "followup-commands.jsonl").open("x", encoding="utf-8") as commands:
        cohorts = [(case, False) for case in CASES] + [(case, True) for case in WORKER_CASES]
        for (layout, rows, columns, direct), compare_workers in cohorts:
            for repeat in range(1, 4):
                order = ("before", "after") if repeat % 2 else ("after", "before")
                for role in order:
                    print(layout, rows, columns, direct, compare_workers, repeat, role, flush=True)
                    with TemporaryDirectory(prefix="layout-", dir=args.scratch) as fresh:
                        binary = args.after if compare_workers else binaries[role]
                        command = [str(binary), layout, "durable", "single",
                                   str(rows), str(columns), str(Path(fresh) / "trial")]
                        if direct:
                            command.append("--paged-consolidation")
                        if compare_workers and role == "before":
                            command.append("--one-worker")
                        print(json.dumps(command), file=commands, flush=True)
                        response = subprocess.run(command, capture_output=True, text=True, timeout=360, check=True)
                        trial = oracle["checked_json"](response.stdout)
                        oracle["validate_scale"](trial, layout, "durable", rows, columns, False, Path(fresh))
                        require(not response.stderr and trial["status"] == "ok", "unexpected trial outcome")
                        require(trial.get("paged_consolidation", False) is direct, "wrong placement profile")
                        expected_workers = "single" if compare_workers and role == "before" else "automatic"
                        if direct and (role == "after" or compare_workers):
                            require(trial["consolidation_worker_mode"] == expected_workers,
                                    "wrong worker admission")
                        trial["scratch_allocated_bytes"] = oracle["allocation"](Path(fresh))
                        record = trial | {"arm": role, "repeat": repeat, "worker_control": compare_workers}
                        print(json.dumps(record, separators=(",", ":"), sort_keys=True), file=raw, flush=True)
                    summary = {k: v["ns"] for k, v in trial["phases"].items() if v}
                    for query, values in trial["queries"].items():
                        summary[f"{query}_first"] = values["first_ns"]
                        summary[f"{query}_warm"] = median(values["warm_samples_ns"])
                    for key in ("peak_rss_bytes", "main_bytes", "scratch_allocated_bytes"):
                        summary[key] = trial[key]
                    for metric, value in summary.items():
                        observations[layout, rows, columns, direct, compare_workers, metric][role, repeat] = value
    with (args.output / "followup.csv").open("x", encoding="utf-8") as output:
        table = csv.writer(output, lineterminator="\n")
        table.writerow(("layout", "rows", "columns", "paged_consolidation", "worker_control", "metric", "before_median",
                        "after_median", "paired_after_over_before"))
        for dimensions, entries in sorted(observations.items()):
            before, after = ([entries[role, repeat] for repeat in range(1, 4)] for role in binaries)
            table.writerow((*dimensions, median(before), median(after),
                            median(new / old for old, new in zip(before, after))))
    require(all(oracle["binary_manifest"](binary) == fingerprints[role] for role, binary in binaries.items()),
            "a measured binary changed")
    (args.output / "followup-binaries.json").write_text(json.dumps(fingerprints, indent=2) + "\n",
                                                        encoding="utf-8")


if __name__ == "__main__":
    main()
