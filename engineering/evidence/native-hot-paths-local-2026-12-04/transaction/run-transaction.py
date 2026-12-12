# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare checked variable-width file mutations across two native builds."""

import argparse
import csv
import importlib.util
import json
from pathlib import Path
from statistics import median
import sys


def load_observer(source):
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location('variable_width', source)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('observer', type=Path)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('scratch', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('base_revision')
    args = parser.parse_args()
    observer = load_observer(args.observer)
    baseline = args.baseline.resolve(strict=True)
    candidate = args.candidate.resolve(strict=True)
    scratch = args.scratch.resolve(strict=True)
    variants = ('baseline', 'candidate', 'reference')
    programs = {'baseline': (baseline, 'glifistore'),
                'candidate': (candidate, 'glifistore'),
                'reference': (baseline, 'sqlite')}
    metrics = ('point_prepare_ns', 'point_commit_ns', 'point_checkpoint_ns',
               'point_commit_and_checkpoint_ns', 'point_total_ns', 'main_bytes_after_close',
               'wal_bytes_after_commit')
    measurements = []
    summaries = []

    for rows in observer.SHAPES:
        groups = {variant: [] for variant in variants}
        for pair in range(1, observer.PAIRS + 1):
            rotation = (pair - 1) % len(variants)
            order = variants[rotation:] + variants[:rotation]
            for variant in order:
                binary, backend = programs[variant]
                record = observer.observe(binary, scratch, backend, rows, pair, args.base_revision, '3.54.1')
                configuration = record['configuration']
                if variant == 'reference':
                    assert not configuration['instrumented'] and configuration['configure_dirty_state'] == 'false'
                measurements.append({'variant': variant, 'order': order, **record})
                groups[variant].append(record['sample'])
        for variant in variants:
            for metric in metrics:
                series = [sample[metric] for sample in groups[variant] if sample[metric] is not None]
                if not series:
                    continue
                ratios = []
                if variant == 'candidate':
                    earlier = [sample[metric] for sample in groups['baseline']]
                    ratios = [before / after for before, after in zip(earlier, series) if after > 0]
                summaries.append((rows, variant, metric, len(series), min(series), median(series), max(series),
                                  median(ratios) if ratios else ''))
        print(f'variable-width {rows}: {observer.PAIRS} exact triples', flush=True)

    args.output.mkdir()
    with (args.output / 'variable-width.jsonl').open('x') as output:
        for record in measurements:
            print(json.dumps(record), file=output)
    with (args.output / 'variable-width-summary.csv').open('x', newline='') as output:
        writer = csv.writer(output, lineterminator='\n')
        writer.writerow(('rows', 'variant', 'metric', 'samples', 'min', 'median', 'max', 'paired_base_over_candidate'))
        writer.writerows(summaries)


if __name__ == '__main__':
    main()
