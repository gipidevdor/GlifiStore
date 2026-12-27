import csv
from pathlib import Path
import statistics
import subprocess
import sys

root = Path(sys.argv[1])
modes = ('wide-serial', 'narrow-serial', 'wide-parallel', 'nonnull-count')
repetitions = 9
measurements = {}
observations = []
for pair in range(1, repetitions + 1):
    variants = ('baseline', 'candidate') if pair % 2 else ('candidate', 'baseline')
    expectations = {}
    for variant in variants:
        directory = root / 'controls' if variant == 'baseline' else root
        probe_lines = subprocess.check_output((directory / 'probe',), text=True).splitlines()
        for name, extent, iterations, ns in csv.reader(probe_lines):
            key = name, extent
            elapsed = int(ns)
            observations.append((pair, variant, name, extent, 0, iterations, elapsed, ''))
            measurements.setdefault(key, {}).setdefault(variant, []).append(elapsed / int(iterations))
        for mode in modes:
            lines = subprocess.check_output((directory / 'projection', mode), text=True).splitlines()
            for name, width, workers, sample, ns, witness in csv.reader(lines):
                key = name, width
                stable = (name, width, workers, sample)
                if stable in expectations:
                    assert expectations[stable] == witness, f'{stable} differs'
                expectations[stable] = witness
                elapsed = int(ns)
                observations.append((pair, variant, name, width, sample, 1, elapsed, witness))
                measurements.setdefault(key, {}).setdefault(variant, []).append(elapsed)

with (root / 'paired.csv').open('w', newline='') as raw:
    output = csv.writer(raw, lineterminator='\n')
    output.writerow(('pair', 'variant', 'case', 'extent', 'sample', 'iterations', 'elapsed_ns', 'witness'))
    output.writerows(observations)
with (root / 'summary.csv').open('w', newline='') as summary:
    output = csv.writer(summary, lineterminator='\n')
    output.writerow(('case', 'extent', 'count_per_variant', 'baseline_median_ns', 'candidate_median_ns', 'candidate_over_baseline'))
    for (name, extent), times in sorted(measurements.items()):
        before = statistics.median(times['baseline'])
        after = statistics.median(times['candidate'])
        output.writerow((name, extent, len(times['baseline']), f'{before:.3f}', f'{after:.3f}', f'{after / before:.6f}'))
