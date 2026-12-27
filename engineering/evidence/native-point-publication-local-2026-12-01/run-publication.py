import csv
from pathlib import Path
from statistics import median
import subprocess
import sys

root = Path(sys.argv[1])
samples = {}
with (root / 'publication-paired.csv').open('w', newline='') as stream:
    writer = csv.writer(stream, lineterminator='\n')
    writer.writerow(('hazards', 'pair', 'candidate_first', 'iterations',
                     'baseline_ns', 'candidate_ns', 'last_generation'))
    for pair in range(1, 12):
        order = ('baseline', 'candidate') if pair % 2 else ('candidate', 'baseline')
        runs = {}
        for variant in order:
            lines = subprocess.check_output((root / variant / 'publication',), text=True).splitlines()
            runs[variant] = {int(hazards): (int(count), int(ns), generation)
                             for hazards, count, ns, generation in csv.reader(lines)}
        assert runs['baseline'].keys() == runs['candidate'].keys()
        for hazards, (count, ns, generation) in runs['baseline'].items():
            candidate_count, candidate_ns, candidate_generation = runs['candidate'][hazards]
            assert (count, generation) == (candidate_count, candidate_generation)
            writer.writerow((hazards, pair, int(order[0] == 'candidate'), count, ns, candidate_ns, generation))
            samples.setdefault(hazards, []).append((ns / count, candidate_ns / count))
for hazards, data in samples.items():
    print(hazards, round(median(row[0] for row in data), 3),
          round(median(row[1] for row in data), 3),
          round(median(new / old for old, new in data), 4))
