#!/usr/bin/env python3
import csv
import random
import statistics
import subprocess
from collections import defaultdict
from pathlib import Path
import sys


def observe(binary, shape, count, samples):
    run = subprocess.run(
        ["/usr/bin/time", "-l", binary, shape, str(count), str(samples)],
        capture_output=True,
        text=True,
        check=True,
        timeout=30,
    )
    lines = run.stdout.splitlines()
    if len(lines) != samples + 1 or lines[-1] != f"verified {(samples + 1) * count} typed rows":
        raise RuntimeError(f"probe oracle was not reported for {binary} {shape}")
    peaks = [line for line in run.stderr.splitlines() if "maximum resident set size" in line]
    if len(peaks) != 1:
        raise RuntimeError("native process peak RSS missing")
    return [int(value) for value in lines[:-1]], int(peaks[0].split()[0])


def main():
    control, candidate, directory = (Path(arg).resolve() for arg in sys.argv[1:])
    fixtures = [
        ("ordered_bigint", 16, 127),
        ("no_key", 50000, 13),
        ("ordered_bigint", 50000, 13),
        ("unordered_bigint", 50000, 13),
        ("late_bigint", 50000, 13),
        ("unordered_text", 50000, 13),
        ("mixed_text", 50000, 13),
    ]
    values = defaultdict(list)
    with (directory / "paired.csv").open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["shape", "rows", "pair", "variant_order", "sample", "control_ns", "candidate_ns",
                         "control_process_peak_rss_bytes", "candidate_process_peak_rss_bytes"])
        for pair in range(7):
            cases = fixtures.copy()
            random.Random(726411 + pair).shuffle(cases)
            for shape, count, samples in cases:
                order = ("control", "candidate") if pair % 2 == 0 else ("candidate", "control")
                binaries = {"control": control, "candidate": candidate}
                observations = {name: observe(binaries[name], shape, count, samples) for name in order}
                ref_ns, ref_rss = observations["control"]
                new_ns, new_rss = observations["candidate"]
                ref_median, new_median = statistics.median(ref_ns), statistics.median(new_ns)
                values[(shape, count)].append((ref_median, new_median, ref_rss, new_rss, new_median / ref_median))
                for sample, (ref, new) in enumerate(zip(ref_ns, new_ns), 1):
                    writer.writerow([shape, count, pair + 1, "/".join(order), sample, ref, new, ref_rss, new_rss])
    with (directory / "summary.csv").open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["shape", "rows", "process_pairs", "control_median_ns", "candidate_median_ns",
                         "control_process_peak_rss_bytes", "candidate_process_peak_rss_bytes", "median_paired_ratio"])
        for shape, count, _ in fixtures:
            samples = values[(shape, count)]
            writer.writerow([shape, count, len(samples), *[statistics.median(column) for column in zip(*samples)]])
    print((directory / "summary.csv").read_text(), end="")


if __name__ == "__main__":
    main()
