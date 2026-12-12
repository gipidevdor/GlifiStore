import csv
from pathlib import Path
import statistics
import subprocess

measurements = []
for key_type in ('date', 'text', 'bigint'):
    for order in ('ordered', 'late') if key_type != 'bigint' else ('ordered',):
        for variant in ('baseline', 'candidate'):
            subprocess.check_call((f'./{variant}', key_type, order, 'decode', f'{variant}.gsdb-payload'))
        assert Path('baseline.gsdb-payload').read_bytes() == Path('candidate.gsdb-payload').read_bytes()
        Path('baseline.gsdb-payload').unlink()
        Path('candidate.gsdb-payload').unlink()
        for operation in ('count', 'decode'):
            results = {'baseline': [], 'candidate': []}
            for trial in range(11):
                variants = ('baseline', 'candidate') if trial % 2 == 0 else ('candidate', 'baseline')
                observations = {}
                for variant in variants:
                    elapsed, rss, extent, crc = subprocess.check_output(
                        (f'./{variant}', key_type, order, operation), text=True).strip().split(',')
                    result = (float(elapsed), int(rss), int(extent), int(crc))
                    measurements.append((key_type, order, operation, variant, trial + 1, *result))
                    results[variant].append(result)
                    observations[variant] = result
                assert observations['baseline'][2:] == observations['candidate'][2:], observations
            medians = [[statistics.median(record[metric] for record in results[variant])
                        for metric in (0, 1)] for variant in ('baseline', 'candidate')]
            print(key_type, order, operation, *medians, flush=True)

with Path('typed-key-paired.csv').open('w', newline='') as stream:
    writer = csv.writer(stream, lineterminator='\n')
    writer.writerow(('type', 'order', 'operation', 'variant', 'pair', 'median_ms',
                     'peak_rss_bytes', 'extent_bytes', 'crc32c'))
    writer.writerows(measurements)
