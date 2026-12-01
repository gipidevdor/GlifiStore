import csv
from collections import defaultdict
from pathlib import Path
from statistics import median
import subprocess
import sys

root = Path(sys.argv[1])
ratios = defaultdict(list)
costs = defaultdict(list)
with (root / 'memory-point-read-paired.csv').open('w', newline='') as stream:
    writer = csv.writer(stream, lineterminator='\n')
    writer.writerow(('case', 'pair', 'candidate_first', 'rows', 'iterations',
                     'control_ns', 'candidate_ns', 'digest'))
    for pair in range(1, 10):
        order = ('controls', 'candidate') if pair % 2 else ('candidate', 'controls')
        result = {}
        for variant in order:
            lines = subprocess.check_output((root / variant / 'probe',), text=True).splitlines()
            result[variant] = {case: (rows, steps, int(ns), digest)
                               for case, rows, steps, ns, digest in csv.reader(lines)}
        assert result[order[0]].keys() == result[order[1]].keys()
        for case, (rows, steps, before, digest) in result['controls'].items():
            candidate_rows, candidate_steps, after, candidate_digest = result['candidate'][case]
            assert (rows, steps, digest) == (candidate_rows, candidate_steps, candidate_digest)
            writer.writerow((case, pair, int(order[0] == 'candidate'), rows, steps, before, after, digest))
            ratios[case].append(after / before)
            costs[case].append((before / int(steps), after / int(steps)))
for case, observations in costs.items():
    print(case, f'{median(item[0] for item in observations):.3f}',
          f'{median(item[1] for item in observations):.3f}',
          f'{median(ratios[case]):.6f}',
          f'{sum(r < 1 for r in ratios[case])}/{len(observations)}')
