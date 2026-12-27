import csv
from pathlib import Path
import statistics
import subprocess
import sys

root = Path(sys.argv[1])
fixtures = ('mixed_select', 'bulk_insert', 'typed_values', 'short_text', 'long_text', 'doubled_text')
paired = {fixture: [] for fixture in fixtures}
with (root / 'frontend-paired.csv').open('w', newline='') as stream:
    writer = csv.writer(stream, lineterminator='\n')
    writer.writerow(['fixture', 'pair', 'candidate_first', 'bytes', 'iterations', 'baseline_ns', 'candidate_ns'])
    for sample in range(1, 16):
        for index, fixture in enumerate(fixtures):
            candidate_first = (sample + index) % 2 == 0
            routes = ('candidate', 'base') if candidate_first else ('base', 'candidate')
            elapsed = {}
            dimensions = None
            for route in routes:
                name, length, iterations, ns = subprocess.check_output(
                    [root / f'parser-{route}', fixture], text=True).strip().split(',')
                assert name == fixture
                if dimensions is None:
                    dimensions = (length, iterations)
                assert dimensions == (length, iterations)
                elapsed[route] = int(ns)
            writer.writerow([fixture, sample, int(candidate_first), *dimensions, elapsed['base'], elapsed['candidate']])
            paired[fixture].append(elapsed['candidate'] / elapsed['base'])
for fixture, ratios in paired.items():
    print(f'{fixture}: median candidate/baseline {statistics.median(ratios):.4f}, paired wins {sum(r < 1 for r in ratios)}/{len(ratios)}')
