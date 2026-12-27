#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Measure paired native same-extent commits to identical independent clones."""

import argparse
import csv
import hashlib
from pathlib import Path
import statistics
import subprocess
import tempfile


FIXTURES = {
    "large-identical": "large-sparse",
    "large-sparse": "large-sparse",
    "dense": "dense",
    "small": "small",
}


def run(args):
    return subprocess.run(args, check=True, capture_output=True, text=True, timeout=120).stdout


def clone(source, target):
    run(["/bin/cp", "-c", source, target])
    run(["/bin/cp", "-c", f"{source}.wal", f"{target}.wal"])


def benchmark(prior, candidate, root, pairs, selected, output):
    binaries = {"prior": prior, "candidate": candidate}
    all_pairs = {case: [] for case in selected}
    with tempfile.TemporaryDirectory(prefix="sparse-wal-", dir=root) as temporary:
        temporary = Path(temporary)
        templates = {FIXTURES[case] for case in selected}
        for fixture in sorted(templates):
            run([prior, "create", fixture, temporary / f"{fixture}.gsdb"])
        with (output / "sparse-commit-raw.csv").open("w", newline="") as raw:
            writer = csv.writer(raw, lineterminator="\n")
            writer.writerow(("case", "pair", "version", "commit_ns", "peak_bytes"))
            for case in selected:
                for pair in range(pairs):
                    results = {}
                    for arm in (("prior", "candidate") if pair % 2 == 0 else ("candidate", "prior")):
                        source = temporary / f"{FIXTURES[case]}.gsdb"
                        target = temporary / "commit.gsdb"
                        clone(source, target)
                        ns, peak = map(int, run([binaries[arm], "observe", case, target]).strip().split(","))
                        if ns <= 0 or peak <= 0:
                            raise RuntimeError("invalid native sample")
                        writer.writerow((case, pair + 1, arm, ns, peak))
                        results[arm] = (ns, peak)
                        target.unlink()
                        Path(f"{target}.wal").unlink()
                    all_pairs[case].append(results)

    with (output / "sparse-commit-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("case", "metric", "prior_median", "candidate_median", "median_paired_ratio"))
        for case, observations in all_pairs.items():
            for column, metric in enumerate(("commit_ns", "peak_bytes")):
                before = [sample["prior"][column] for sample in observations]
                after = [sample["candidate"][column] for sample in observations]
                ratio = statistics.median(second / first for first, second in zip(before, after))
                writer.writerow((case, metric, statistics.median(before), statistics.median(after), f"{ratio:.6f}"))
    with (output / "sparse-commit-executables.sha256").open("w") as evidence:
        for arm, binary in binaries.items():
            evidence.write(f"{hashlib.sha256(binary.read_bytes()).hexdigest()}  {arm}\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--scratch", type=Path)
    parser.add_argument("--pairs", type=int, default=7, choices=range(1, 21))
    parser.add_argument("--case", dest="selected", action="append", choices=tuple(FIXTURES))
    args = parser.parse_args()
    args.output.mkdir()
    benchmark(args.prior.resolve(), args.candidate.resolve(), args.scratch,
              args.pairs, args.selected or tuple(FIXTURES), args.output)
