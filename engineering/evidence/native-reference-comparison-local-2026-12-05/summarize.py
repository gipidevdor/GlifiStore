# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Combine the checked population medians into one machine-readable matrix."""

import argparse
from collections import defaultdict
import csv
import json
from pathlib import Path


BACKENDS = {
    'glifistore': 'glifistore',
    'glifistore_auto': 'glifistore_auto',
    'sqlite': 'reference',
    'reference_fresh': 'reference',
    'sqlite_fresh': 'reference',
    'reference_reuse': 'reference_reuse',
    'sqlite_reused': 'reference_reuse',
}


def records(root, name):
    with (root / name).open(newline='', encoding='utf-8') as stream:
        yield from csv.DictReader(stream)


def unit(metric):
    return 'ns' if metric.endswith('_ns') else 'bytes'


def add(groups, category, mode, rows, workload, metric, samples, backend, value):
    if value == '' or value is None:
        return
    identity = (category, mode, int(rows), workload, metric, unit(metric), int(samples))
    backend = BACKENDS[backend]
    if backend in groups[identity]:
        raise ValueError(f'duplicate observation for {identity}, {backend}')
    groups[identity][backend] = value


def stock(root, groups):
    for row in records(root, 'stock/stock-summary.csv'):
        for backend, source in (('glifistore', 'glifi_median'), ('sqlite', 'reference_median')):
            add(groups, 'stock', row['mode'], row['rows'], row['workload'], row['metric'], row['pairs'],
                backend, row[source])
    for row in records(root, 'stock/paged/paged-summary.csv'):
        add(groups, 'paged_control', 'file', 512, row['layout'], row['metric'], row['samples'],
            row['backend'], row['median'])
    rss = json.loads((root / 'stock/rss/rss-summary.json').read_text())
    for condition, backends in rss.items():
        mode, rows = condition.split('-')
        for backend, observation in backends.items():
            add(groups, 'isolated_bulk', mode, rows, 'bulk_and_aggregate', 'peak_rss_bytes', observation['n'],
                backend, observation['median_bytes'])


def reads(root, groups):
    for row in records(root, 'reads/summary.csv'):
        add(groups, f"reads_{row['population']}", row['mode'], row['rows'], row['case'], 'latency_ns',
            row['samples'], row['backend'], row['median_ns'])
    for row in records(root, 'reads/peak.csv'):
        add(groups, f"reads_{row['population']}", row['mode'], row['rows'], 'read_suite', 'peak_rss_bytes',
            row['samples'], row['backend'], row['median_bytes'])


def writes(root, groups):
    for row in records(root, 'writes/prepared-insert-summary.csv'):
        add(groups, 'prepared_insert', 'memory', row['rows'], 'bulk', 'latency_ns', row['samples'],
            row['backend'], row['median_ns'])
    summary = json.loads((root / 'writes/point-and-batch-summary.json').read_text())
    for workload, conditions in summary.items():
        for condition, backends in conditions.items():
            mode, rows = condition.split('-')
            for backend in ('glifistore', 'sqlite'):
                for metric, observation in backends[backend].items():
                    if observation:
                        add(groups, 'mutation', mode, rows, workload, metric, observation['n'], backend,
                            observation['median'])
    for row in records(root, 'lifecycle/lifecycle-summary.csv'):
        add(groups, 'transaction_lifecycle', row['mode'], row['rows'], 'create_and_rollback', row['metric'],
            row['samples'], row['backend'], row['median'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('campaign', type=Path)
    arguments = parser.parse_args()
    groups = defaultdict(dict)
    for family in (stock, reads, writes):
        family(arguments.campaign, groups)
    columns = ('glifistore', 'reference', 'reference_reuse', 'glifistore_auto')
    with (arguments.campaign / 'matrix.csv').open('w', newline='', encoding='utf-8') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(('population', 'mode', 'rows_per_table', 'workload', 'metric', 'unit', 'samples', *columns))
        for identity, values in sorted(groups.items()):
            writer.writerow((*identity, *(values.get(backend, '') for backend in columns)))


if __name__ == '__main__':
    main()
