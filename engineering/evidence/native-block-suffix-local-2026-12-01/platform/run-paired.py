import csv
from io import StringIO
from pathlib import Path
from statistics import median
import subprocess
import sys

base, candidate, output = (Path(arg).resolve() for arg in sys.argv[1:4])
pairs = int(sys.argv[4])
records = {}
with (output / "column-paired.csv").open("w") as stream:
    writer = csv.writer(stream)
    writer.writerow(("pair", "run_order", "bit_width", "rows", "mode", "iterations",
                     "baseline_elapsed_ns", "candidate_elapsed_ns", "exact_digest"))
    for pair in range(pairs):
        order = (base, candidate) if pair % 2 == 0 else (candidate, base)
        results = {program: list(csv.DictReader(StringIO(subprocess.check_output([program], text=True))))
                   for program in order}
        assert len(results[base]) == len(results[candidate])
        for before, after in zip(results[base], results[candidate]):
            fields = ("width", "rows", "mode", "iterations", "digest")
            assert all(before[field] == after[field] for field in fields)
            case = tuple(before[field] for field in fields[:3])
            previous_time, current_time = (int(row["elapsed_ns"]) for row in (before, after))
            writer.writerow((pair + 1, "baseline_first" if pair % 2 == 0 else "candidate_first",
                             *case, before["iterations"], previous_time, current_time, before["digest"]))
            records.setdefault(case, []).append((previous_time, current_time, int(before["iterations"])))

with (output / "column-summary.csv").open("w") as stream:
    writer = csv.writer(stream)
    writer.writerow(("bit_width", "rows", "mode", "baseline_median_ns", "candidate_median_ns",
                     "median_speedup", "candidate_wins"))
    for case, values in records.items():
        writer.writerow((*case, round(median(a / n for a, b, n in values), 2),
                         round(median(b / n for a, b, n in values), 2),
                         round(median(a / b for a, b, n in values), 3),
                         sum(b < a for a, b, n in values)))
