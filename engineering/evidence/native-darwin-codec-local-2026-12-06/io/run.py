#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Check requested native read/stat counts, then measure checked warm opens."""

import argparse
import csv
from pathlib import Path
from statistics import median
import subprocess
import tempfile


def observe(binary, scratch):
    with tempfile.TemporaryDirectory(dir=scratch) as fixture:
        completed = subprocess.run(
            [binary, fixture], capture_output=True, check=True, text=True, timeout=30
        )
    if completed.stderr:
        raise RuntimeError(completed.stderr)
    return list(csv.reader(completed.stdout.splitlines()))


def trace_rows(probe_dir, scratch):
    root, payload, padding = (0, 16384, 16384, 16384), (32768, 60001), (92769, 5535)
    cases = {
        "snapshot": ((5, 4), root + payload + padding, True),
        "snapshot-eof": ((2, 2), root, False),
        "snapshot-io": ((2, 2), root, False),
        "snapshot-degraded": ((5, 4), root + payload + padding, True),
        "pager": ((2, 2), root, True),
        "pager-io": ((2, 2), root, False),
        "pager-degraded": ((2, 2), root, True),
    }
    for position, variant in enumerate(("baseline", "candidate")):
        rows = observe(probe_dir / f"trace-{variant}", scratch)
        if [row[0] for row in rows] != list(cases):
            raise RuntimeError("unexpected set of native open observations")
        for shape, stats, reads, *requests in rows:
            expected_stats, baseline, complete = cases[shape]
            if position == 0:
                expected_reads = baseline
            else:
                continuation = baseline[4:] if complete else baseline[2:]
                expected_reads = (0, 32768) + continuation
            if (int(stats), int(reads), tuple(map(int, requests))) != (
                expected_stats[position],
                len(expected_reads) // 2,
                expected_reads,
            ):
                raise RuntimeError(f"unexpected {variant} {shape} trace: {requests}, fstat={stats}")
            offsets = " ".join(
                f"{offset}:{length}" for offset, length in zip(requests[::2], requests[1::2])
            )
            yield [variant, shape, stats, reads, offsets]


def timing_rows(probe_dir, scratch):
    for pair in range(1, 8):
        variants = ("baseline", "candidate") if pair % 2 else ("candidate", "baseline")
        for variant in variants:
            for shape, duration in observe(probe_dir / f"timing-{variant}", scratch):
                if int(duration) <= 0 or shape not in ("snapshot", "pager"):
                    raise RuntimeError("unsuitable timing probe result")
                yield [pair, variant, shape, int(duration)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("--trace-only", action="store_true")
    args = parser.parse_args()
    args.output.mkdir()
    probe_dir = Path(__file__).resolve().parent
    with (args.output / "trace.csv").open("w") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("variant", "shape", "fstat_calls", "pread_calls", "offset_length_pairs"))
        writer.writerows(trace_rows(probe_dir, args.scratch))
    if args.trace_only:
        return
    timed = list(timing_rows(probe_dir, args.scratch))
    with (args.output / "raw.csv").open("w") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("pair", "variant", "shape", "process_median_ns"))
        writer.writerows(timed)
    with (args.output / "summary.csv").open("w") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("shape", "baseline_ns", "candidate_ns", "median_paired_ratio"))
        for shape in ("snapshot", "pager"):
            prior = [row[3] for row in timed if row[1:3] == ["baseline", shape]]
            candidate = [row[3] for row in timed if row[1:3] == ["candidate", shape]]
            ratios = [after / before for before, after in zip(prior, candidate)]
            writer.writerow((shape, median(prior), median(candidate), median(ratios)))


if __name__ == "__main__":
    main()
