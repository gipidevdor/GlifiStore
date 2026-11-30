import csv
from pathlib import Path
import re
from statistics import median
import sys

root = Path(sys.argv[1])
variants = ('baseline', 'candidate')
measurements = {}
peak = {v: [] for v in variants}
with (root / 'paired.csv').open('w') as paired, (root / 'process-rss.csv').open('w') as rss:
    paired_writer = None
    rss_writer = csv.writer(rss, lineterminator='\n')
    rss_writer.writerow(['pair', 'variant', 'maximum_resident_bytes'])
    for pair in range(1, 8):
        for variant in variants:
            with (root / f'{pair}-{variant}.csv').open() as data:
                rows = list(csv.DictReader(data))
            keys = {(r['width'], r['rows'], r['mode'], r['operation']) for r in rows}
            assert len(rows) == len(keys) == 108
            for r in rows:
                key = (int(r['width']), int(r['rows']), r['mode'], r['operation'])
                digest = (r['sample_sum'], r['encoding_digest'])
                timing = measurements.setdefault(key, {'baseline': [], 'candidate': [], 'digest': digest})
                assert timing['digest'] == digest
                assert int(r['iterations']) == 4096
                timing[variant].append(int(r['elapsed_ns']) / int(r['iterations']))
                line = {'pair': pair, 'variant': variant, **r}
                if paired_writer is None:
                    paired_writer = csv.DictWriter(paired, fieldnames=list(line), lineterminator='\n')
                    paired_writer.writeheader()
                paired_writer.writerow(line)
            raw = (root / f'{pair}-{variant}.time').read_text()
            observed = re.search(r'^\s*(\d+)\s+maximum resident set size$', raw, re.MULTILINE)
            assert observed
            value = int(observed.group(1))
            rss_writer.writerow([pair, variant, value])
            peak[variant].append(value)
with (root / 'medians.csv').open('w') as summary:
    writer = csv.writer(summary, lineterminator='\n')
    writer.writerow(['width', 'rows', 'mode', 'operation', 'baseline_ns', 'candidate_ns', 'baseline_over_candidate'])
    for key, timing in sorted(measurements.items()):
        before, after = (median(timing[v]) for v in variants)
        writer.writerow([*key, before, after, before / after])
        if key[1] == 256 or after > 1.10 * before and after - before > 5:
            print(*key, f'{before:.2f} -> {after:.2f} ns/block, {before / after:.2f}x')
for variant, values in peak.items():
    print(variant, 'peak RSS bytes minimum, median, maximum:', min(values), median(values), max(values))
