#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare native checkpoint opens with the same verified file and a warm filesystem cache."""

import csv
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile


def main():
    before, after, output = (Path(arg).resolve() for arg in sys.argv[1:])
    variants = {"prior": before, "candidate": after}
    sizes = {"empty": 0, "small": 65536, "large_partial": 192 * 1024 * 1024 + 17}
    samples = {}
    output.mkdir()
    with tempfile.TemporaryDirectory(prefix="checkpoint-", dir=output) as temporary, (
        output / "checkpoint-raw.csv"
    ).open("w", newline="") as raw:
        writer = csv.writer(raw, lineterminator="\n")
        writer.writerow(["case", "bytes", "pair", "version", "open_ns", "peak_bytes"])
        for case, size in sizes.items():
            fixture = str(Path(temporary) / case)
            subprocess.run([before, "create", fixture, str(size)], check=True, timeout=120)
            for pair in range(10):
                for variant in (list(variants) if pair % 2 == 0 else list(reversed(variants))):
                    run = subprocess.run(
                        [variants[variant], "open", fixture, str(size)],
                        capture_output=True, check=True, text=True, timeout=120,
                    )
                    recorded = tuple(map(int, run.stdout.strip().split(",")))
                    assert len(recorded) == 2 and min(recorded) > 0
                    writer.writerow((case, size, pair + 1, variant, *recorded))
                    samples.setdefault((case, variant), []).append(recorded)
            Path(fixture).unlink()
            Path(fixture + ".wal").unlink()
    with (output / "checkpoint-summary.csv").open("w", newline="") as summary:
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(["case", "metric", "prior_median", "candidate_median", "candidate_over_prior"])
        for case in sizes:
            prior, candidate = [list(zip(*samples[case, variant])) for variant in variants]
            for metric, before, after in zip(("open_ns", "peak_bytes"), prior, candidate):
                first, second = statistics.median(before), statistics.median(after)
                writer.writerow((case, metric, first, second, f"{second / first:.6f}"))


if __name__ == "__main__":
    main()
