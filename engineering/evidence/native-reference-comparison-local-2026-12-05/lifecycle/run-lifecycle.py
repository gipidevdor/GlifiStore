# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run exact CREATE TABLE and rollback fixtures in serial paired populations."""

import argparse
import csv
import json
from pathlib import Path
from statistics import median
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    parser.add_argument('scratch', type=Path)
    parser.add_argument('output', type=Path)
    arguments = parser.parse_args()
    if not arguments.scratch.is_dir() or any(arguments.scratch.iterdir()):
        parser.error('expected an empty scratch parent')
    arguments.output.mkdir(exist_ok=False)
    metrics = ('create_prepare_ns', 'create_commit_ns', 'create_checkpoint_ns', 'create_total_ns',
               'mixed_prepare_ns', 'rollback_ns', 'mixed_rollback_total_ns')
    summaries = []
    for mode in ('memory', 'file'):
        for rows in (1000, 100000):
            command = [str(arguments.probe.resolve()), '--mode', mode, '--rows', str(rows), '--samples', '9']
            if mode == 'file':
                command.extend(('--directory', str(arguments.scratch.resolve())))
            raw = subprocess.check_output(command, timeout=180, text=True)
            config, *samples = map(json.loads, raw.splitlines())
            assert config['mode'] == mode and config['rows'] == rows and config['samples'] == 9
            assert config['performance_configuration_eligible'] and not config['instrumented']
            assert config['sqlite_version'] == config['sqlite_header_version'] == '3.54.1'
            if mode == 'file':
                settings = config['sqlite_pragmas']
                assert config['sqlite_journal_mode'] == 'wal'
                assert (settings['synchronous'], settings['fullfsync'], settings['checkpoint_fullfsync'],
                        settings['wal_autocheckpoint']) == (2, 1, 1, 0)
            assert len(samples) == 18
            for backend in ('glifistore', 'sqlite'):
                observed = [row for row in samples if row['backend'] == backend]
                assert [row['sample'] for row in observed] == list(range(1, 10))
                assert all(row['record'] == 'lifecycle_sample' and row['verified'] for row in observed)
                for metric in metrics:
                    values = [row[metric] for row in observed]
                    assert all(value >= 0 for value in values)
                    summaries.append((mode, rows, backend, metric, len(values), min(values), median(values),
                                      max(values)))
            assert not any(arguments.scratch.iterdir())
            (arguments.output / f'{mode}-{rows}.jsonl').write_text(raw)
            print(f'lifecycle-{mode}-{rows}: nine pairs verified', flush=True)
    with (arguments.output / 'lifecycle-summary.csv').open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(('mode', 'rows', 'backend', 'metric', 'samples', 'min', 'median', 'max'))
        writer.writerows(summaries)


if __name__ == '__main__':
    main()
