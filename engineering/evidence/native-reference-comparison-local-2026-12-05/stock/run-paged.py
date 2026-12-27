# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Verify matched indexed point updates with the ordinary and opt-in file layouts."""

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('ordinary', type=Path)
    parser.add_argument('paged', type=Path)
    parser.add_argument('scratch', type=Path)
    parser.add_argument('output', type=Path)
    arguments = parser.parse_args()
    if not arguments.scratch.is_dir() or any(arguments.scratch.iterdir()):
        parser.error('expected an empty scratch parent')
    arguments.output.mkdir(exist_ok=False)
    results = []
    measures = ('point_prepare_ns', 'point_commit_ns', 'point_checkpoint_ns',
                'point_commit_and_checkpoint_ns', 'main_bytes_after_close')
    for layout, probe in (('ordinary', arguments.ordinary), ('paged', arguments.paged)):
        command = [str(probe.resolve()), '--rows', '512', '--samples', '9', '--mode', 'file',
                   '--workload', 'point-update', '--directory', str(arguments.scratch.resolve())]
        observed = subprocess.check_output(command, text=True, timeout=180)
        config, *records = map(json.loads, observed.splitlines())
        assert config['mode'] == 'file' and config['rows'] == 512 and config['samples'] == 9
        assert config['performance_configuration_eligible'] and not config['instrumented']
        assert config['sqlite_version'] == config['sqlite_header_version'] == '3.54.1'
        assert config['sqlite_journal_mode'] == 'wal'
        pragmas = config['sqlite_pragmas']
        assert (pragmas['synchronous'], pragmas['fullfsync'], pragmas['checkpoint_fullfsync'],
                pragmas['wal_autocheckpoint']) == (2, 1, 1, 0)
        samples = [record for record in records if record['record'] == 'sample']
        assert len(samples) == 18
        for backend in ('glifistore', 'sqlite'):
            observations = [row for row in samples if row['backend'] == backend]
            assert [row['sample'] for row in observations] == list(range(1, 10))
            assert all(row['verified'] and row['wal_bytes_after_close'] == 0 for row in observations)
            for metric in measures:
                values = [row[metric] for row in observations if row[metric] is not None]
                if values:
                    assert len(values) == 9
                    results.append((layout, backend, metric, len(values), min(values),
                                    statistics.median(values), max(values)))
        assert not any(arguments.scratch.iterdir())
        (arguments.output / f'{layout}.jsonl').write_text(observed)
    with (arguments.output / 'paged-summary.csv').open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(('layout', 'backend', 'metric', 'samples', 'min', 'median', 'max'))
        writer.writerows(results)


if __name__ == '__main__':
    main()
