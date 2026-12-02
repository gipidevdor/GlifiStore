import csv
import json
from collections import Counter
from pathlib import Path
from statistics import median
import sys

source, output = map(Path, sys.argv[1:3])
records = [json.loads(line) for line in source.read_text().splitlines()]
configuration = records.pop(0)
assert configuration["record"] == "configuration"
assert configuration["workload"] == "bulk_memory_prepare_control"
assert configuration["build_configuration"] == "Release"
assert configuration["batch_rows"] == 128 and configuration["glifistore_workers"] == 1
assert len(records) == 72
backends = "glifistore", "reference_fresh", "reference_reuse"
data = {}
for record in records:
    assert record["record"] == "sample" and record["verified_exact_rows"] is True
    assert record["workload"] == configuration["workload"]
    rows = record["rows"]
    assert rows in (1000, 100000) and record["count"] == rows
    remainder = rows % 997
    assert record["sum_value"] == remainder * (remainder + 1) // 2 - 498 * remainder
    assert record["sum_id"] == rows * (rows + 1) // 2
    key = rows, record["sample"]
    trials = data.setdefault(key, {})
    backend = record["backend"]
    assert backend not in trials and backend in backends and record["elapsed_ns"] > 0
    trials[backend] = record

with output.open("w") as stream:
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(("rows", "backend", "samples", "min_ns", "median_ns", "max_ns",
                     "median_paired_backend_over_glifistore"))
    for rows in (1000, 100000):
        orders = Counter()
        for sample in range(1, 13):
            trials = data[rows, sample]
            by_order = sorted(trials, key=lambda mode: trials[mode]["order"])
            assert [trials[mode]["order"] for mode in by_order] == [1, 2, 3]
            orders[tuple(by_order)] += 1
        assert len(orders) == 6 and all(count == 2 for count in orders.values())
        for backend in backends:
            trials = [data[rows, sample] for sample in range(1, 13)]
            times = [trial[backend]["elapsed_ns"] for trial in trials]
            ratios = [trial[backend]["elapsed_ns"] / trial["glifistore"]["elapsed_ns"]
                      for trial in trials]
            writer.writerow((rows, backend, len(times), min(times), median(times), max(times),
                             round(median(ratios), 6)))
