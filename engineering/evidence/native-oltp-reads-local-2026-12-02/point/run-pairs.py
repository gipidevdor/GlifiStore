"""Measure checked ordinary file point reads with alternating native binaries."""

import argparse
import csv
from collections import defaultdict
from pathlib import Path
from statistics import median
import subprocess
from tempfile import TemporaryDirectory


def observe(binary, parent):
    with TemporaryDirectory(prefix="point-campaign-", dir=parent) as directory:
        rows = list(csv.reader(subprocess.check_output([str(binary), directory], text=True).splitlines()))
    checked = {}
    for shape, phase, query, extent, repetitions, elapsed, digest in rows:
        key = (shape, phase, query, int(extent), int(repetitions))
        assert key not in checked and int(elapsed) > 0
        checked[key] = (int(elapsed), int(digest))
    assert len(checked) == 37
    return checked


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("control", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("parent", type=Path)
    parser.add_argument("evidence", type=Path)
    args = parser.parse_args()
    control = args.control.resolve(strict=True)
    candidate = args.candidate.resolve(strict=True)
    summary = defaultdict(list)
    with (args.evidence / "point-paired.csv").open("x", encoding="utf-8") as destination:
        writer = csv.writer(destination, lineterminator="\n")
        writer.writerow(("pair", "candidate_first", "shape", "phase", "query", "rows", "iterations",
                         "baseline_total_ns", "candidate_total_ns", "exact_digest"))
        for pair in range(1, 10):
            variants = (candidate, control) if pair % 2 == 0 else (control, candidate)
            samples = {binary: observe(binary, args.parent) for binary in variants}
            prior, current = (samples[binary] for binary in (control, candidate))
            assert prior.keys() == current.keys()
            for key, (baseline, digest) in prior.items():
                measured, verified = current[key]
                assert digest == verified, key
                writer.writerow((pair, int(pair % 2 == 0), *key, baseline, measured, digest))
                iterations = key[-1]
                summary[key].append((baseline / iterations, measured / iterations))
            for shape in ("file_dense", "file_sparse", "file_small", "file_unordered", "file_nullable"):
                elapsed = []
                for rows in (prior, current):
                    elapsed.append(sum(duration for (case, phase, query, _, _), (duration, _) in rows.items()
                                       if case == shape and (query == "open" or phase == "first_after_reopen")))
                extent = next(key[3] for key in prior if key[0] == shape)
                summary[(shape, "reopened", "open_and_first_hit", extent, 1)].append(tuple(elapsed))
    with (args.evidence / "point-summary.csv").open("x", encoding="utf-8") as destination:
        writer = csv.writer(destination, lineterminator="\n")
        writer.writerow(("shape", "phase", "query", "rows", "iterations", "pairs", "baseline_median_ns",
                         "candidate_median_ns", "median_paired_baseline_over_candidate", "candidate_wins"))
        for key, durations in summary.items():
            baseline, candidate = zip(*durations)
            writer.writerow((*key, len(durations), round(median(baseline), 2), round(median(candidate), 2),
                             round(median(a / b for a, b in durations), 4), sum(b < a for a, b in durations)))


if __name__ == "__main__":
    main()
