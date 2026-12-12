import csv
from pathlib import Path
import re
import statistics
import subprocess
import sys

root = Path(sys.argv[1])
samples = {"baseline": [], "candidate": []}
with (root / "value-delta-peak.csv").open("w", newline="") as output:
    rows = csv.writer(output, lineterminator="\n")
    rows.writerow(("pair", "variant", "maximum_resident_bytes"))
    for pair in range(1, 8):
        variants = ("baseline", "candidate") if pair % 2 else ("candidate", "baseline")
        for variant in variants:
            result = subprocess.run(
                ("/usr/bin/time", "-l", root / variant, root / "peak-wire"),
                check=True, text=True, capture_output=True,
            )
            match = re.search(r"^\s*(\d+)\s+maximum resident set size", result.stderr, re.MULTILINE)
            assert match is not None, result.stderr
            peak = int(match.group(1))
            rows.writerow((pair, variant, peak))
            samples[variant].append(peak)
print({variant: statistics.median(values) for variant, values in samples.items()})
