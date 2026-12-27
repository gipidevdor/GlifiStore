#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare reused worker dispatch with matched immutable workload extents."""

import argparse
import csv
import json
from pathlib import Path
from statistics import median
import subprocess


CASES = {
    'serial': (32, 1, 4_096),
    'single': (1, 4, 8_192),
    'short': (32, 4, 1_024),
    'uneven': (515, 4, 256),
    'wide': (131_075, 4, 32),
}
METRICS = ('ns_per_batch', 'peak_after')


def observe(binary, case):
    output = subprocess.run([binary, case], check=True, capture_output=True, text=True, timeout=60)
    observed = json.loads(output.stdout)
    assert tuple(observed[key] for key in ('items', 'workers', 'runs')) == CASES[case]
    assert len(observed['samples_ns']) == 11 and min(observed['samples_ns']) > 0
    assert observed['peak_after'] >= observed['peak_before'] > 0
    observed['ns_per_batch'] = median(observed['samples_ns']) / observed['runs']
    return observed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('prior', type=Path)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--pairs', type=int, default=7, choices=range(1, 16))
    args = parser.parse_args()
    args.out.mkdir()
    binaries = {'prior': args.prior.resolve(), 'candidate': args.candidate.resolve()}
    records = {(case, metric): [] for case in CASES for metric in METRICS}
    with (args.out / 'worker-raw.jsonl').open('w', encoding='utf-8') as raw:
        for pair in range(args.pairs):
            order = tuple(binaries)
            if pair % 2:
                order = order[::-1]
            for case in CASES:
                pair_results = {}
                for arm in order:
                    sample = observe(binaries[arm], case)
                    print(json.dumps({'case': case, 'pair': pair + 1, 'arm': arm, **sample}, sort_keys=True),
                          file=raw, flush=True)
                    pair_results[arm] = sample
                for metric in METRICS:
                    records[case, metric].append(tuple(pair_results[arm][metric] for arm in binaries))
    with (args.out / 'worker-summary.csv').open('w', encoding='utf-8', newline='') as summary:
        writer = csv.writer(summary, lineterminator='\n')
        writer.writerow(('case', 'metric', 'prior_median', 'candidate_median', 'median_paired_ratio'))
        for (case, metric), samples in records.items():
            prior, candidate = zip(*samples)
            writer.writerow((case, metric, median(prior), median(candidate),
                             f'{median(after / before for before, after in samples):.6f}'))


if __name__ == '__main__':
    main()
