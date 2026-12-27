import csv
from collections import defaultdict
from pathlib import Path
from statistics import median
import subprocess
import sys
root = Path(sys.argv[1])
candidate_route = sys.argv[2]
observations = defaultdict(list)
with (root / f'scalar-fields-{candidate_route}.csv').open('w', newline='') as stream:
    writer = csv.writer(stream, lineterminator='\n')
    writer.writerow(['field', 'pair', 'candidate_first', 'iterations', 'baseline_ns', 'candidate_ns'])
    for sample in range(1, 16):
        measurements = {}
        candidate_first = sample % 2 == 0
        routes = (candidate_route, 'base') if candidate_first else ('base', candidate_route)
        for route in routes:
            results = subprocess.check_output([root / f'fields-{route}'], text=True).splitlines()
            measurements[route] = {name: int(ns) for name, ns in (result.split(',') for result in results)}
        assert measurements['base'].keys() == measurements[candidate_route].keys()
        for name, base in measurements['base'].items():
            candidate = measurements[candidate_route][name]
            writer.writerow([name, sample, int(candidate_first), 400000, base, candidate])
            observations[name].append(candidate / base)
for name, ratios in observations.items():
    print(f'{name}: median candidate/baseline {median(ratios):.4f}, paired wins {sum(r < 1 for r in ratios)}/{len(ratios)}')
