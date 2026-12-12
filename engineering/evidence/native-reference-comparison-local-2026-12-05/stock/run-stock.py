# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess


def summarize(data, width, row_count, mode, workload):
    ordered = {}
    for observation in data:
        ordered.setdefault(observation['sample'], []).append(observation)
    assert tuple(sorted(ordered)) == tuple(range(1, width + 1))
    pairs = []
    for observations in ordered.values():
        assert [row['backend'] for row in observations] == ['glifistore', 'sqlite']
        assert all(row['verified'] for row in observations)
        grouped = {row['backend']: row for row in observations}
        if mode == 'file':
            assert all(row['main_bytes_after_close'] > 0 and row['wal_bytes_after_close'] == 0
                       for row in observations)
        if workload == 'point-update':
            for row in observations:
                row['inclusive_point_ns'] = row['point_prepare_ns'] + row['point_commit_and_checkpoint_ns']
            if mode == 'file':
                assert grouped['glifistore']['wal_bytes_after_commit'] == 0
                assert grouped['sqlite']['wal_bytes_after_commit'] > 0
        pairs.append((grouped['glifistore'], grouped['sqlite']))
    metrics = ('bulk_insert_ns', 'aggregate_ns', 'point_prepare_ns', 'point_commit_ns',
               'point_checkpoint_ns', 'point_commit_and_checkpoint_ns', 'inclusive_point_ns',
               'main_bytes_after_close', 'wal_bytes_after_commit')
    for metric in metrics:
        if metric not in pairs[0][0]:
            continue
        left = [g[metric] for g, _ in pairs if g[metric] is not None]
        right = [s[metric] for _, s in pairs if s[metric] is not None]
        if not (left or right):
            continue
        independent = not (mode == 'file' and metric == 'point_commit_ns')
        paired = [s[metric] / g[metric] for g, s in pairs
                  if g[metric] is not None and g[metric] > 0 and s[metric] is not None] if independent else []

        def stats(values):
            return (min(values), statistics.median(values), max(values)) if values else ('', '', '')

        yield (row_count, mode, workload, metric, width, *stats(left), *stats(right), *stats(paired))


def main():
    parser = argparse.ArgumentParser(description='Run the bounded paired stock comparison.')
    parser.add_argument('binary', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('database_parent', type=Path)
    parser.add_argument('revision')
    parser.add_argument('--configure-dirty', default='false', choices=('false', 'true', 'unknown'))
    args = parser.parse_args()
    assert args.binary.is_file() and args.database_parent.is_dir()
    assert not any(args.database_parent.iterdir())
    width = 9
    args.output.mkdir(parents=True, exist_ok=True)
    raw_dir = args.output / 'raw'
    raw_dir.mkdir()
    collected = []
    for mode in ('memory', 'file'):
        for row_count in (1000, 10000, 50000, 100000):
            for workload in ('bulk', 'point-update'):
                name = f'{mode}-{row_count}-{workload}'
                command = [str(args.binary.resolve()), '--rows', str(row_count), '--samples', str(width),
                           '--mode', mode]
                if mode == 'file':
                    command.extend(('--directory', str(args.database_parent.resolve())))
                if workload == 'point-update':
                    command.extend(('--workload', 'point-update'))
                raw = subprocess.check_output(command, text=True, timeout=180)
                (raw_dir / f'{name}.jsonl').write_text(raw)
                config, *records = (json.loads(line) for line in raw.splitlines())
                assert config['record'] == 'configuration'
                assert config['configure_revision'] == args.revision and config['configure_dirty_state'] == args.configure_dirty
                assert config['build_configuration'] == 'Release' and not config['instrumented']
                assert config['compiler_optimization_enabled'] and config['performance_configuration_eligible']
                assert config['sqlite_version'] == config['sqlite_header_version'] == '3.54.1'
                assert config['mode'] == mode and config['rows'] == row_count and config['samples'] == width
                assert config['glifistore_workers'] == 1 and config['batch_rows'] == 128
                if mode == 'file':
                    assert config['sqlite_journal_mode'] == 'wal'
                    settings = config['sqlite_pragmas']
                    assert settings['synchronous'] == 2
                    assert settings['fullfsync'] == settings['checkpoint_fullfsync'] == 1
                    assert settings['wal_autocheckpoint'] == 0 and settings['page_size'] == 4096
                observations = [row for row in records if row['record'] == 'sample']
                assert len(observations) == 2 * width
                collected.extend(summarize(observations, width, row_count, mode, workload))
                assert not any(args.database_parent.iterdir()), 'comparison left database files'
                print(f'{name}: {width} exact pairs', flush=True)
    with (args.output / 'stock-summary.csv').open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(('rows', 'mode', 'workload', 'metric', 'pairs', 'glifi_min', 'glifi_median',
                         'glifi_max', 'reference_min', 'reference_median', 'reference_max',
                         'paired_ratio_min', 'paired_ratio_median', 'paired_ratio_max'))
        writer.writerows(collected)


if __name__ == '__main__':
    main()
