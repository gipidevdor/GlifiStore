import csv
from collections import defaultdict
from pathlib import Path
from statistics import median
import subprocess
import sys


def observations(binary):
    rows = list(csv.reader(subprocess.check_output([binary], text=True).splitlines()))
    cases = {case: (int(size), int(steps), int(elapsed), int(digest))
             for case, size, steps, elapsed, digest in rows}
    assert len(cases) == len(rows) and cases
    return cases


scratch = Path(sys.argv[1]).resolve()
evidence = Path(sys.argv[2]).resolve()
suites = (("native-count", 17), ("point", 11))
samples = defaultdict(list)
with (evidence / "sql-refactor-paired.csv").open("w", newline="") as stream:
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(("suite", "case", "pair", "candidate_first", "rows", "iterations",
                     "control_ns", "candidate_ns", "exact_digest"))
    for suite, pairs in suites:
        for pair in range(1, pairs + 1):
            order = ("control", "candidate") if pair % 2 else ("candidate", "control")
            variants = {which: observations(scratch / which / suite) for which in order}
            baseline, candidate = variants["control"], variants["candidate"]
            assert baseline.keys() == candidate.keys()
            for case, (size, steps, before, digest) in baseline.items():
                current_size, current_steps, after, current_digest = candidate[case]
                assert (size, steps, digest) == (current_size, current_steps, current_digest)
                writer.writerow((suite, case, pair, int(order[0] == "candidate"), size,
                                 steps, before, after, digest))
                samples[suite, case].append((before / steps, after / steps, after / before))

with (evidence / "sql-refactor-summary.csv").open("w", newline="") as stream:
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(("suite", "case", "baseline_median_ns", "candidate_median_ns",
                     "median_candidate_baseline_ratio", "candidate_wins"))
    for (suite, case), keys in samples.items():
        writer.writerow((suite, case, f"{median(a for a, b, ratio in keys):.3f}",
                         f"{median(b for a, b, ratio in keys):.3f}",
                         f"{median(ratio for a, b, ratio in keys):.6f}",
                         sum(ratio < 1 for a, b, ratio in keys)))
