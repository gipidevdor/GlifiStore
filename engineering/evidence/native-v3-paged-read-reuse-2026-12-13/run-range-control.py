#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure the unchanged range case without preceding TEXT point lookups."""

import argparse
import csv
import gzip
import json
from pathlib import Path
import runpy
from statistics import median
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("oracle", type=Path)
    args = parser.parse_args()
    control = args.work / "range-control"
    arms = ("prior", "candidate")
    binaries = {}
    build_commands = {}
    for arm in arms:
        folder = control / arm / "reads"
        build_argv = args.work / f"{arm}-probe/reads/text-reads.build-argv.json"
        argv = json.loads(build_argv.read_text(encoding="utf-8"))
        source = str(folder / "text-reads.cpp")
        executable = folder / "run"
        if sum(item.endswith("/reads/text-reads.cpp") for item in argv) != 1 or argv[-2] != "-o":
            raise ValueError(f"unexpected compile/link command for {arm}")
        argv = [source if item.endswith("/reads/text-reads.cpp") else item for item in argv]
        argv[-1] = str(executable)
        subprocess.run(argv, check=True)
        binaries[arm] = executable
        build_commands[arm] = argv
    (control / "compile-argv.json").write_text(json.dumps(build_commands, indent=2) + "\n",
                                              encoding="utf-8")
    invoke = runpy.run_path(str(args.oracle))["invoke"]
    with gzip.open(control / "range-control.jsonl.gz", "xt", encoding="utf-8") as raw, \
            (control / "range-control.csv").open("x", encoding="utf-8") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("rows", "pairs", "prior_ns", "candidate_ns", "paired_candidate_over_prior"))
        for rows, pairs in ((1000, 3), (100000, 7)):
            times = {arm: [] for arm in arms}
            for pair in range(1, pairs + 1):
                for arm in arms if pair % 2 else arms[::-1]:
                    with TemporaryDirectory(prefix="range-", dir=args.work / "trials") as fixture:
                        path = Path(fixture) / "entries.gsdb"
                        records = invoke(binaries[arm], "native", "file", "single", rows, path)
                    if len(records) != 3:
                        raise ValueError(f"unexpected range control records: {records}")
                    config, result, residency = records
                    if residency["record"] != "residency" or residency["peak_rss_bytes"] <= 0:
                        raise ValueError(f"unexpected range control residency: {residency}")
                    if (config["record"], config["backend"], config["mode"], config["shape"],
                        config["rows"], config["workers"]) != (
                            "configuration", "native", "file", "single", rows, 1
                        ):
                        raise ValueError(f"unexpected range control configuration: {config}")
                    if (result["record"], result["case"], result["oracle"], result["iterations"]) != (
                            "sample", "range_16", "all_cells_exact", 64
                        ) or result["median_ns"] <= 0:
                        raise ValueError(f"unexpected range sample: {result}")
                    times[arm].append(result["median_ns"])
                    raw.write(json.dumps({"rows": rows, "pair": pair, "arm": arm, "records": records},
                                         sort_keys=True) + "\n")
                    raw.flush()
            prior, candidate = (times[arm] for arm in arms)
            writer.writerow((rows, pairs, median(prior), median(candidate),
                             median(b / a for a, b in zip(prior, candidate))))


if __name__ == "__main__":
    main()
