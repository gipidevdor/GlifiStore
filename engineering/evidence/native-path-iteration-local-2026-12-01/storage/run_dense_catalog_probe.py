import csv
from collections import defaultdict
from pathlib import Path
import statistics
import subprocess
import sys

root = Path(sys.argv[1])
samples = defaultdict(lambda: defaultdict(list))
observations = []
for pair in range(1, 10):
    order = ('baseline', 'candidate') if pair % 2 else ('candidate', 'baseline')
    exact = {}
    for variant in order:
        records = csv.reader(subprocess.check_output((root / variant,), text=True).splitlines())
        for shape, route, nanoseconds, extent, crc in records:
            key = shape, route
            if key in exact:
                assert exact[key] == (extent, crc), (key, exact[key], extent, crc)
            exact[key] = extent, crc
            elapsed = float(nanoseconds)
            observations.append((pair, variant, shape, route, elapsed, extent, crc))
            samples[key][variant].append(elapsed)

with (root / 'dense-catalog-paired.csv').open('w', newline='') as raw:
    output = csv.writer(raw, lineterminator='\n')
    output.writerow(('pair', 'variant', 'shape', 'route', 'process_median_ns', 'extent_bytes', 'crc32c'))
    output.writerows(observations)
with (root / 'dense-catalog-summary.csv').open('w', newline='') as summary:
    output = csv.writer(summary, lineterminator='\n')
    output.writerow(('shape', 'route', 'baseline_median_ns', 'candidate_median_ns', 'candidate_over_baseline'))
    for (shape, route), variants in sorted(samples.items()):
        before = statistics.median(variants['baseline'])
        after = statistics.median(variants['candidate'])
        output.writerow((shape, route, f'{before:.3f}', f'{after:.3f}', f'{after / before:.6f}'))
