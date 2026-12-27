import csv
from pathlib import Path
import statistics
import subprocess
import sys
scratch = Path(sys.argv[1])
fixtures = ('wide_names', 'colliding_names', 'parameter_insert', 'simple_select', 'mixed_select', 'bulk_insert', 'typed_values', 'short_text', 'long_text', 'doubled_text', 'late_escape')
raw = []
ratios = {fixture: [] for fixture in fixtures}
for sample in range(13):
    for index, fixture in enumerate(fixtures):
        order = ('base', 'candidate') if (index + sample) % 2 == 0 else ('candidate', 'base')
        elapsed = {}
        dimensions = None
        for route in order:
            name, extent, iterations, ns = subprocess.check_output((scratch / f'parser-{route}', fixture), text=True).strip().split(',')
            assert name == fixture
            if dimensions is None:
                dimensions = (extent, iterations)
            assert dimensions == (extent, iterations)
            elapsed[route] = int(ns)
        raw.append((sample, fixture, *dimensions, order[0], elapsed['base'], elapsed['candidate']))
        ratios[fixture].append(elapsed['candidate'] / elapsed['base'])
with (scratch / 'reserved-name-paired.csv').open('w', newline='') as target:
    writer = csv.writer(target, lineterminator='\n')
    writer.writerow(('sample', 'fixture', 'bytes', 'iterations', 'first', 'baseline_ns', 'candidate_ns'))
    writer.writerows(raw)
for fixture, timings in ratios.items():
    print(f'{fixture}: median ratio {statistics.median(timings):.4f}, paired wins {sum(t < 1 for t in timings)}/{len(timings)}')
