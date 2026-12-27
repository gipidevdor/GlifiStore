from pathlib import Path
import csv
import hashlib
import statistics
import subprocess
import sys

work = Path(sys.argv[1])
raw = []
for pair in range(1, 10):
    for case in ('offset', 'offset-zero', 'empty', 'decimal'):
        variants = ('baseline', 'candidate') if pair % 2 else ('candidate', 'baseline')
        for variant in variants:
            name, samples, elapsed = subprocess.check_output((work / variant, case), text=True).strip().split(',')
            assert name == case and samples == '50'
            raw.append((case, pair, variant, int(samples), int(elapsed)))
with (work / 'select-prefix-paired.csv').open('w', newline='') as stream:
    writer = csv.writer(stream, lineterminator='\n')
    writer.writerow(('case', 'pair', 'variant', 'repetitions', 'elapsed_ns'))
    writer.writerows(raw)
with (work / 'select-prefix-summary.txt').open('w') as stream:
    for case in ('offset', 'offset-zero', 'empty', 'decimal'):
        elapsed = lambda side: [entry[4]/entry[3] for entry in raw if entry[0] == case and entry[2] == side]
        base, cand = elapsed('baseline'), elapsed('candidate')
        paired = [right / left for left, right in zip(base, cand)]
        print(f'{case}: baseline {statistics.median(base):.2f} ns, candidate {statistics.median(cand):.2f} ns, median paired ratio {statistics.median(paired):.4f}, paired wins {sum(r < 1 for r in paired)}/{len(paired)}', file=stream)
    for name in ('baseline-executor.cpp', 'work/src/execution/executor.cpp'):
        print(f'{name} sha256 {hashlib.sha256((work/name).read_bytes()).hexdigest()}', file=stream)
