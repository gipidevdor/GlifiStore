"""Measure the existing verified warm-read fixture with baseline and candidate."""

import csv
from pathlib import Path
from statistics import median
import subprocess
import sys


def observe(executable, mode, rows, data):
    command = [str(executable), "glifistore", mode, str(rows)]
    if mode == "file":
        command.append(str(data))
    output = subprocess.check_output(command, text=True)
    records = {}
    for backend, workers, name, iterations, elapsed, digest in csv.reader(output.splitlines()):
        assert backend == "glifistore" and workers == "1"
        assert name not in records and int(iterations) > 0 and int(elapsed) > 0
        records[name] = (int(iterations), int(elapsed), int(digest))
    assert set(records) == {"point_hit", "point_miss", "ordered_range_16", "filtered_count", "unordered_top_16"}
    assert not any(data.iterdir())
    return records


def main():
    control, candidate, data, evidence = [Path(argument).resolve() for argument in sys.argv[1:]]
    values = {}
    with (evidence / "ordered-range-paired.csv").open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("mode", "rows", "query", "pair", "candidate_first", "iterations",
                         "baseline_elapsed_ns", "candidate_elapsed_ns", "exact_digest"))
        for mode in ("memory", "file"):
            for rows in (1_000, 100_000):
                for pair in range(1, 10):
                    order = (control, candidate) if pair % 2 else (candidate, control)
                    reports = {binary: observe(binary, mode, rows, data) for binary in order}
                    for query, (iterations, baseline_ns, digest) in reports[control].items():
                        new_iterations, candidate_ns, new_digest = reports[candidate][query]
                        assert new_iterations == iterations and new_digest == digest
                        if query in ("ordered_range_16", "unordered_top_16"):
                            writer.writerow((mode, rows, query, pair, int(order[0] == candidate),
                                             iterations, baseline_ns, candidate_ns, digest))
                            ratios = values.setdefault((mode, rows, query), [])
                            ratios.append((baseline_ns / iterations, candidate_ns / iterations))
                print(f"{mode} {rows}: exact outputs in nine pairs", flush=True)
    with (evidence / "ordered-range-summary.csv").open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("mode", "rows", "query", "pairs", "baseline_median_ns", "candidate_median_ns",
                         "median_paired_candidate_over_baseline", "candidate_wins"))
        for case, observations in values.items():
            baseline, candidate = zip(*observations)
            writer.writerow((*case, len(observations), round(median(baseline), 3),
                             round(median(candidate), 3), round(median(b / a for a, b in observations), 6),
                             sum(b < a for a, b in observations)))


if __name__ == "__main__":
    main()
