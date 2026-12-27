#!/usr/bin/env python3
"""Pair serial native samples and require exact output signatures."""
import argparse
import csv
from pathlib import Path
import random
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("control", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--rounds", default=9, type=int)
    args = parser.parse_args()
    programs = {"control": args.control, "candidate": args.candidate}
    widths = (16, 256, 257, 4096, 10000)
    workloads = ("adopt", "lookup", "select", "update", "insert")
    cases = [(workload, width) for width in widths for workload in workloads]
    output = csv.writer(sys.stdout, lineterminator="\n")
    output.writerow(("round", "variant", "workload", "width", "operations", "nanoseconds",
                     "peak_rss_bytes", "result"))
    for round_index in range(args.rounds):
        random.Random(round_index).shuffle(cases)
        for index, (workload, width) in enumerate(cases):
            variants = ("control", "candidate") if (round_index + index) % 2 == 0 else (
                "candidate", "control")
            witnesses = {}
            rows = []
            for variant in variants:
                observed = subprocess.check_output(
                    [programs[variant], workload, str(width)], text=True).strip().split(",")
                case, size, operations, elapsed, rss, result = observed
                if (case, int(size)) != (workload, width) or int(elapsed) <= 0 or int(rss) <= 0:
                    raise RuntimeError(f"invalid sample {variant}: {observed}")
                witnesses[variant] = (operations, result)
                rows.append([round_index + 1, variant, *observed])
            if witnesses["control"] != witnesses["candidate"]:
                raise RuntimeError(f"result mismatch for {workload}, {width}: {witnesses}")
            output.writerows(rows)
            sys.stdout.flush()


if __name__ == "__main__":
    main()
