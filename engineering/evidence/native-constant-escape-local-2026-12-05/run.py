# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
import json
from pathlib import Path
from statistics import median
from subprocess import run

observations = []
for pair in range(5):
    versions = ('prior', 'candidate') if pair % 2 == 0 else ('candidate', 'prior')
    for version in versions:
        result = run(['/usr/bin/time', '-l', f'./probe-{version}'], check=True, capture_output=True, text=True)
        peak = int(next(line.split()[0] for line in result.stderr.splitlines() if 'maximum resident set size' in line))
        for line in result.stdout.splitlines():
            workload, *samples = line.split('\t')
            observations.append(dict(pair=pair, version=version, workload=workload,
                                     samples_ns=[int(sample) for sample in samples], process_peak_rss_bytes=peak))
with Path('raw.jsonl').open('w') as stream:
    for observation in observations:
        stream.write(json.dumps(observation) + '\n')
print('workload | prior median µs | candidate median µs | paired median ratio')
for workload in dict.fromkeys(item['workload'] for item in observations):
    versions = {'prior': [], 'candidate': []}
    for observation in observations:
        if observation['workload'] == workload:
            versions[observation['version']].append(median(observation['samples_ns']))
    prior, candidate = [median(samples) / 1000 for samples in versions.values()]
    assert len(versions['prior']) == len(versions['candidate']) == 5
    speedup = median(x / y for x, y in zip(versions['prior'], versions['candidate']))
    print(f'{workload} | {prior:.3f} | {candidate:.3f} | {speedup:.3f}')
print('process maximum resident set size MiB')
for version in ('prior', 'candidate'):
    by_pair = {item['pair']: item['process_peak_rss_bytes'] for item in observations if item['version'] == version}
    print(f'{version} | {median(by_pair.values()) / 1024**2:.2f} | {list(by_pair.values())}')
