#!/usr/bin/env python3
"""Check exact witnesses and collect native elapsed and process peak observations."""
import csv
import io
import random
import re
import statistics
import subprocess
import sys
from pathlib import Path


def main():
    directory = Path(sys.argv[1]).resolve()
    pairs = int(sys.argv[2])
    if not 1 <= pairs <= 31:
        raise ValueError("use 1..31 pairs")
    rows = []
    peak_rows = []
    samples = {}
    generator = random.Random(49012)
    shapes = [(mode, fixture) for mode in ("run", "metadata") for fixture in ("dense", "sparse")]
    for pair in range(pairs):
        batch = shapes[:]
        generator.shuffle(batch)
        for mode, fixture in batch:
            binaries = {"control": directory / "control-probe", "candidate": directory / "candidate-probe"}
            order = ("control", "candidate") if pair % 2 == 0 else ("candidate", "control")
            outcomes = {}
            input_path = directory / (fixture + ".pages")
            for variant in order:
                process = subprocess.run(
                    ["/usr/bin/time", "-l", binaries[variant], mode, fixture, input_path],
                    check=True, capture_output=True, text=True, timeout=30
                )
                observation = re.search(r"(?m)^\s*(\d+)\s+maximum resident set size$", process.stderr)
                if observation is None:
                    raise RuntimeError("native process peak RSS missing")
                peak_rows.append((pair + 1, mode, fixture, order[0], variant, int(observation[1])))
                outcomes[variant] = list(csv.DictReader(io.StringIO(process.stdout)))
            base, revised = outcomes["control"], outcomes["candidate"]
            if len(base) != len(revised) or not base:
                raise RuntimeError("inconsistent sample count")
            for control, candidate in zip(base, revised):
                witness = ("workload", "capacity", "operations", "witness")
                if any(control[field] != candidate[field] for field in witness):
                    raise RuntimeError(f"semantic mismatch: {control}, {candidate}")
                workload = control["workload"]
                count = int(control["operations"])
                prior = int(control["elapsed_ns"])
                new = int(candidate["elapsed_ns"])
                rows.append((pair + 1, fixture, workload, control["capacity"], count, order[0],
                             prior, new, control["witness"]))
                samples.setdefault((fixture, workload, int(control["capacity"])), []).append((prior / count, new / count))

    def write_csv(name, fields, corpus):
        with (directory / name).open("w", newline="") as output:
            writer = csv.writer(output, lineterminator="\n")
            writer.writerow(fields)
            writer.writerows(corpus)

    write_csv("paired.csv", ["pair", "fixture", "workload", "frames", "operations", "first",
                             "control_ns", "candidate_ns", "exact_witness"], rows)
    write_csv("peak.csv", ["pair", "mode", "fixture", "first", "variant", "peak_rss_bytes"], peak_rows)
    summary = []
    for (fixture, workload, frames), values in sorted(samples.items()):
        before, after = zip(*values)
        ratio = [candidate / control for control, candidate in values]
        summary.append((fixture, workload, frames, len(values), f"{statistics.median(before):.3f}",
                        f"{statistics.median(after):.3f}", f"{statistics.median(ratio):.4f}",
                        sum(candidate < control for control, candidate in values)))
    write_csv("summary.csv", ["fixture", "workload", "frames", "pairs", "control_ns_per_op",
                              "candidate_ns_per_op", "paired_ratio", "candidate_faster_pairs"], summary)
    print((directory / "summary.csv").read_text(), end="")


if __name__ == "__main__":
    main()
