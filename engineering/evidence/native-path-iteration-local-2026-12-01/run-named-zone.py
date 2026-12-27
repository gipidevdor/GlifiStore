import csv
from pathlib import Path
from statistics import median
import subprocess
import sys

root = Path(sys.argv[1])
samples = {}
with (root / 'named-zone-paired.csv').open('w', newline='') as stream:
    writer = csv.writer(stream, lineterminator='\n')
    writer.writerow(('zone', 'pair', 'candidate_first', 'candidates', 'iterations',
                     'baseline_ns', 'candidate_ns', 'digest'))
    for pair in range(1, 12):
        order = ('baseline', 'candidate') if pair % 2 else ('candidate', 'baseline')
        runs = {}
        for variant in order:
            lines = subprocess.check_output((root / variant / 'zone',), text=True).splitlines()
            runs[variant] = {zone: (count, steps, int(ns), digest)
                             for zone, count, steps, ns, digest in csv.reader(lines)}
        assert runs['baseline'].keys() == runs['candidate'].keys()
        for zone, (count, steps, ns, digest) in runs['baseline'].items():
            candidate_count, candidate_steps, candidate_ns, candidate_digest = runs['candidate'][zone]
            assert (count, steps, digest) == (candidate_count, candidate_steps, candidate_digest)
            writer.writerow((zone, pair, int(order[0] == 'candidate'), count, steps, ns, candidate_ns, digest))
            samples.setdefault(zone, []).append((ns / int(steps), candidate_ns / int(steps)))
for zone, data in samples.items():
    print(zone, round(median(row[0] for row in data), 3),
          round(median(row[1] for row in data), 3),
          round(median(new / old for old, new in data), 4))
