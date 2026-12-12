import csv
from pathlib import Path
import statistics
import subprocess
import sys

scratch = Path(sys.argv[1])
fixtures = (
    "early_escape",
    "sparse_escapes",
    "sparse_small",
    "late_escape",
    "doubled_text",
    "long_text",
    "short_text",
    "simple_select",
    "mixed_select",
    "bulk_insert",
    "typed_values",
)
records = {fixture: [] for fixture in fixtures}
for sample in range(13):
    sequence = fixtures if sample % 2 == 0 else fixtures[::-1]
    for index, fixture in enumerate(sequence):
        order = ("base", "candidate") if (index + sample) % 2 == 0 else ("candidate", "base")
        results = {}
        dimensions = None
        for route in order:
            value = subprocess.check_output((scratch / f"parser-{route}", fixture), text=True)
            name, extent, iterations, ns = value.strip().split(",")
            assert name == fixture
            if dimensions is None:
                dimensions = (int(extent), int(iterations))
            assert dimensions == (int(extent), int(iterations))
            results[route] = int(ns)
        records[fixture].append((sample, fixture, *dimensions, order[0], results["base"], results["candidate"]))
with (scratch / "sparse-escape-paired.csv").open("w", newline="") as target:
    writer = csv.writer(target, lineterminator="\n")
    writer.writerow(("sample", "fixture", "bytes", "iterations", "first", "baseline_ns", "candidate_ns"))
    writer.writerows(row for fixture in fixtures for row in records[fixture])
for fixture, timings in records.items():
    baseline = [row[5] / row[3] for row in timings]
    candidate = [row[6] / row[3] for row in timings]
    ratios = [after / before for before, after in zip(baseline, candidate)]
    print(f"{fixture}: baseline {statistics.median(baseline):.3f} ns, candidate "
          f"{statistics.median(candidate):.3f} ns, paired ratio {statistics.median(ratios):.4f}, "
          f"paired wins {sum(ratio < 1 for ratio in ratios)}/{len(ratios)}")
