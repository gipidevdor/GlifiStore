#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Repeat the unchanged 1-GiB default consolidated boundary in alternating native order."""

import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import runpy
import statistics
import sys

sys.dont_write_bytecode = True
ROOT = Path.cwd()
sys.path.insert(0, str(ROOT / 'engineering'))
import paired_system_campaign as system
import reference_campaign as campaign

REPEATS = 4
COORDINATES = ('1024',)
METRICS = ('load_ns', 'commit_checkpoint_ns', 'load_wall_ns', 'scan_wall_ns')


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def values(record):
    process = record['process_metrics']
    return {**{key: record[key] for key in METRICS},
            'cpu_total_ns': process['cpu_total_ns'], 'disk_write_bytes': process['disk_write_bytes'],
            'peak_rss_bytes': process['peak_rss_bytes']}


def check(rows):
    require(len(rows) == REPEATS * 2, 'invalid diagnostic population')
    pairs = {}
    for index, row in enumerate(rows):
        pair, arm, record = row['pair'], row['arm'], row['record']
        order = ('prior', 'candidate') if pair % 2 == 0 else ('candidate', 'prior')
        require(pair == index // 2 and arm == order[index % 2], 'invalid interleaved order')
        require(record['workload'] == 'large_partitioned_text' and record['logical_mib'] == 1024 and
                record['engine'] == 'consolidated' and record['oracle'] == 'verified' and
                record['logical_payload_bytes'] == 1024**3, 'invalid diagnostic oracle or shape')
        require(all(isinstance(x, int) and x > 0 for x in values(record).values()), 'invalid metric')
        pairs[pair, arm] = values(record)
    result = io.StringIO(newline='')
    writer = csv.writer(result, lineterminator='\n')
    writer.writerow(['metric', 'prior_median', 'candidate_median', 'paired_median_candidate_over_prior', 'paired_min', 'paired_max'])
    for metric in pairs[0, 'prior']:
        old = [pairs[i, 'prior'][metric] for i in range(REPEATS)]
        new = [pairs[i, 'candidate'][metric] for i in range(REPEATS)]
        ratios = [b / a for a, b in zip(old, new)]
        writer.writerow([metric, statistics.median(old), statistics.median(new), statistics.median(ratios), min(ratios), max(ratios)])
    return result.getvalue()


def verify(output):
    rows = [json.loads(line) for line in (output / 'large-diagnostic-raw.jsonl').read_text().splitlines()]
    require((output / 'large-diagnostic-summary.csv').read_text() == check(rows), 'diagnostic statistics differ')
    env = json.loads((output / 'large-diagnostic-environment.json').read_text())
    commands = [json.loads(line) for line in (output / 'large-diagnostic-commands.jsonl').read_text().splitlines()]
    require(len(commands) == len(rows) and env['runner_sha256'] == sha(Path(__file__)), 'diagnostic provenance differs')
    for row, command in zip(rows, commands):
        require(command[:-1] == [env['binaries'][row['arm']]['path'], 'consolidated', '1024'], 'diagnostic command differs')
    print(f'Verified {len(rows)} alternating diagnostic observations.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('run', 'verify'))
    parser.add_argument('--scratch', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if args.action == 'verify':
        verify(args.output)
        return
    oracle = runpy.run_path(str(campaign.ORACLE))
    binaries = {arm: (args.scratch / f'{arm}-build' / 'glifistore_reference_large').resolve(strict=True)
                for arm in ('prior', 'candidate')}
    env = {'runner_sha256': sha(Path(__file__)), 'system_runner_sha256': sha(Path(system.__file__)),
           'binaries': {arm: {'path': str(path), 'sha256': sha(path)} for arm, path in binaries.items()}}
    args.output.mkdir()
    (args.output / 'large-diagnostic-environment.json').write_text(json.dumps(env, indent=2) + '\n')
    rows = []
    with (args.output / 'large-diagnostic-commands.jsonl').open('w') as commands, \
            (args.output / 'large-diagnostic-raw.jsonl').open('w') as raw:
        for pair in range(REPEATS):
            order = ('prior', 'candidate') if pair % 2 == 0 else ('candidate', 'prior')
            for arm in order:
                record = system.run_trial(oracle, binaries[arm], 'consolidated', 'large', COORDINATES, args.scratch, commands)
                row = {'pair': pair, 'arm': arm, 'record': record}
                rows.append(row)
                raw.write(json.dumps(row) + '\n')
                raw.flush()
                print(f'{pair+1}/{REPEATS} {arm} accepted', flush=True)
    require(all(sha(path) == env['binaries'][arm]['sha256'] for arm, path in binaries.items()), 'diagnostic binary changed')
    (args.output / 'large-diagnostic-summary.csv').write_text(check(rows))
    verify(args.output)


if __name__ == '__main__':
    main()
