#!/usr/bin/env python3
"""Pair the pager probes with checked output and alternating variant order."""

import argparse
import csv
import random
import statistics
import subprocess
import tempfile
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("control", type=lambda value: Path(value).resolve())
    parser.add_argument("candidate", type=lambda value: Path(value).resolve())
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    modes = [
        (mode, shape)
        for mode in ("select", "prepare", "public")
        for shape in ("tiny", "early", "fragmented", "late")
    ] + [("public", "full")]
    with tempfile.TemporaryDirectory(prefix="glifistore-pager-fixture-") as directory:
        root = Path(directory)
        variants = [("control", args.control), ("candidate", args.candidate)]
        results = {shape: [] for shape in modes}
        randomizer = random.Random(2761)
        with args.output.open("w", newline="") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow(
                ["pair", "variant", "mode", "shape", "count", "elapsed_ns", "digest"]
            )
            for pair in range(7):
                order = modes[:]
                randomizer.shuffle(order)
                for mode, shape in order:
                    observed = {}
                    for variant, binary in variants[:: 1 if pair % 2 == 0 else -1]:
                        cmd = [binary, mode, shape]
                        fixture = root / "probe.pages"
                        if mode == "public":
                            cmd.append(fixture)
                        value = subprocess.check_output(cmd, text=True, timeout=30)
                        actual_mode, actual_shape, count, nanos, digest = value.strip().split(",")
                        assert (actual_mode, actual_shape) == (mode, shape)
                        count, nanos, digest = (int(value) for value in (count, nanos, digest))
                        assert count > 0 and nanos > 0
                        observed[variant] = count, nanos, digest
                        writer.writerow([pair, variant, mode, shape, count, nanos, digest])
                        fixture.unlink(missing_ok=True)
                    before, after = observed["control"], observed["candidate"]
                    assert (before[0], before[2]) == (after[0], after[2]), (mode, shape)
                    results[(mode, shape)].append(
                        (before[1] / before[0], after[1] / after[0], after[1] / before[1])
                    )
        summary = args.output.with_name("summary.csv")
        with summary.open("w", newline="") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow(
                ["mode", "shape", "pairs", "control_ns", "candidate_ns", "paired_ratio"]
            )
            for (mode, shape), samples in results.items():
                medians = [statistics.median(column) for column in zip(*samples)]
                writer.writerow([mode, shape, len(samples), *[f"{median:.6f}" for median in medians]])


if __name__ == "__main__":
    main()
