#!/usr/bin/env python3
"""Collect native pairs from the exact paged-file pin entry point."""

import csv
import random
import re
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path


def main():
    control, candidate, output = (Path(arg).resolve() for arg in sys.argv[1:])
    cases = [("hits", size) for size in (12, 16, 17, 64, 512, 2048, 4096)] + [
        ("churn", 16), ("churn", 64), ("churn", 2048)
    ]
    rows = []
    rng = random.Random(217)
    with tempfile.TemporaryDirectory(prefix="glifistore-v3-cache-") as directory:
        fixture = Path(directory) / "checked.gsdb"
        subprocess.run([control, "fixture", fixture, "4096"], check=True, timeout=30)
        initial_size = fixture.stat().st_size
        for pair in range(9):
            rng.shuffle(cases)
            for mode, frames in cases:
                commands = [("control", control), ("candidate", candidate)]
                if pair % 2:
                    commands.reverse()
                results = {}
                for name, program in commands:
                    result = subprocess.run(
                        ["/usr/bin/time", "-l", program, mode, fixture, str(frames)],
                        check=True, capture_output=True, text=True, timeout=30,
                    )
                    duration, visits, digest = map(int, result.stdout.split(","))
                    peak = re.search(r"^\s*(\d+)\s+maximum resident set size$", result.stderr, re.MULTILINE)
                    if peak is None:
                        raise RuntimeError("native peak RSS was unavailable")
                    results[name] = (duration, visits, digest, int(peak.group(1)))
                before, after = results["control"], results["candidate"]
                if before[1:3] != after[1:3]:
                    raise RuntimeError(f"paired oracle differs for {mode} {frames}")
                rows.append([mode, frames, pair + 1, before[1], before[2], before[0], after[0], before[3], after[3]])
        if fixture.stat().st_size != initial_size or fixture.with_suffix(".gsdb.wal").stat().st_size != 0:
            raise RuntimeError("read probes modified the fixture extents")
    with output.open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["mode", "frames", "pair", "visits", "digest", "control_ns", "candidate_ns",
                         "control_peak_rss_bytes", "candidate_peak_rss_bytes"])
        writer.writerows(rows)
    for mode, frames in sorted(cases, reverse=True):
        group = [row for row in rows if row[:2] == [mode, frames]]
        control_ns = statistics.median(row[5] / row[3] for row in group)
        candidate_ns = statistics.median(row[6] / row[3] for row in group)
        ratio = statistics.median(row[6] / row[5] for row in group)
        rss_delta = statistics.median(row[8] - row[7] for row in group) / 1024
        print(f"{mode:5} {frames:4}: {control_ns:8.1f} -> {candidate_ns:8.1f} ns/op, paired ratio {ratio:.4f}, "
              f"median peak RSS delta {rss_delta:+.0f} KiB")


if __name__ == "__main__":
    main()
