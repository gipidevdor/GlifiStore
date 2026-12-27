#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Bounded paired native small-checkpoint measurements and offline recount."""

import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

PROFILES = (
    ('mixed', 'delta', 10000, 1), ('mixed', 'consolidated', 10000, 1),
    ('mixed', 'delta', 10000, 24), ('mixed', 'consolidated', 10000, 24),
    ('mixed', 'delta', 100000, 24), ('mixed', 'consolidated', 100000, 24),
    ('bulk', '', 1000, 3), ('bulk', '', 10000, 30),
)
ARMS = (
    ('prior-default', 'prior', 'default'),
    ('candidate-default', 'candidate', 'default'),
    ('candidate-immediate', 'candidate', 'immediate'),
    ('prior-explicit', 'prior', 'explicit'),
    ('candidate-explicit', 'candidate', 'explicit'),
    ('reference', 'candidate', 'reference'),
)
REPEATS = 3
FIELDS = (
    'workload', 'placement', 'rows', 'operations', 'columns', 'arm', 'samples',
    'prepare_ms', 'ack_ms', 'ack_p50_ms', 'ack_p99_ms', 'read_ms', 'checkpoint_ms',
    'combined_commit_checkpoint_ms', 'total_ms', 'reopen_ms', 'throughput_per_s',
    'peak_rss_mib', 'measured_writes_mib', 'wal_before_checkpoint_bytes', 'main_file_mib',
    'paired_ack_ratio_to_prior', 'paired_combined_ratio_to_prior', 'paired_total_ratio_to_prior',
    'paired_rss_ratio_to_prior', 'paired_write_ratio_to_prior',
)


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def digest(path):
    checksum = hashlib.sha256()
    with Path(path).open('rb') as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b''):
            checksum.update(chunk)
    return checksum.hexdigest()


def integer(value, minimum=0):
    return type(value) is int and value >= minimum


def command(*args):
    return subprocess.check_output(args, text=True).strip()


def native_args(profile, mode):
    workload, placement, rows, extent = profile
    return [workload, mode, *([placement] if placement else []), str(rows), str(extent)]


def validate(sample):
    arm, repeat = sample['arm'], sample['repeat']
    record = sample['record']
    modes = {name: mode for name, _, mode in ARMS}
    require(arm in modes and integer(repeat) and repeat < REPEATS, 'unexpected arm or repeat')
    require(record['mode'] == modes[arm] and record['oracle'] == 'all-cells-verified',
            'mode or oracle differs')
    for key in ('rows', 'total_ns', 'reopen_ns', 'main_bytes'):
        require(integer(record[key], 1), f'invalid {key}')
    for key in ('checkpoint_ns', 'wal_before_checkpoint_bytes'):
        require(integer(record[key]), f'invalid {key}')
    if record['workload'] == 'mixed':
        n = record['operations']
        require(integer(n, 1), 'invalid operation count')
        profile = ('mixed', record['placement'], record['rows'], n)
        phases = []
        for key in ('prepare_samples_ns', 'commit_samples_ns', 'read_samples_ns'):
            samples = record[key]
            require(len(samples) == n and all(integer(value, 1) for value in samples),
                    f'invalid {key}')
            phases.extend(samples)
        require(sum(phases) + record['checkpoint_ns'] <= record['total_ns'], 'mixed phase boundary differs')
    else:
        require(record['workload'] == 'bulk', 'invalid workload')
        profile = ('bulk', '', record['rows'], record['columns'])
        for key in ('load_ns', 'commit_ns', 'durable_ns'):
            require(integer(record[key], 1), f'invalid {key}')
        require(record['commit_ns'] + record['checkpoint_ns'] <= record['durable_ns'] and
                record['load_ns'] + record['durable_ns'] <= record['total_ns'], 'bulk phase boundary differs')
    require(profile in PROFILES, 'unexpected profile')
    metrics = record['process_metrics']
    require(metrics['scope'] == 'self_process' and metrics['wall_ns'] == record['total_ns'] and
            integer(metrics['current_rss_bytes'], 1) and
            integer(metrics['peak_rss_bytes'], metrics['current_rss_bytes']) and
            integer(metrics['disk_write_bytes'], 1), 'invalid resource measurement')
    if arm in ('prior-default', 'candidate-immediate'):
        require(record['wal_before_checkpoint_bytes'] == 0, 'immediate control retains WAL')
    if arm == 'reference':
        require(record['wal_before_checkpoint_bytes'] > 0 and record['checkpoint_ns'] > 0,
                'reference retained WAL boundary differs')
    if arm == 'candidate-default':
        require(record['wal_before_checkpoint_bytes'] <= 1024 * 1024,
                'automatic default exceeded the bounded prefix')
    return profile, arm, repeat


def observations(samples):
    records = {}
    for sample in samples:
        key = validate(sample)
        require(key not in records, 'duplicate paired observation')
        records[key] = sample['record']
    expected = {(profile, arm, repeat) for profile in PROFILES for arm, _, _ in ARMS for repeat in range(REPEATS)}
    require(set(records) == expected, 'paired profile matrix differs')
    return records


def phases(record):
    if record['workload'] == 'mixed':
        values = record['commit_samples_ns']
        prepare = sum(record['prepare_samples_ns'])
        ack = sum(values)
        middle = statistics.median(values)
        tail = max(values)  # Up to 24 samples: nearest-rank p99 is the maximum.
        read = sum(record['read_samples_ns'])
        combined = ack + record['checkpoint_ns']
        count = record['operations']
    else:
        prepare = record['load_ns']
        ack = middle = tail = record['commit_ns']
        read = 0
        combined = record['durable_ns']
        count = record['rows']
    return dict(prepare=prepare, ack=ack, ack_p50=middle, ack_p99=tail, read=read,
                checkpoint=record['checkpoint_ns'], combined=combined, total=record['total_ns'],
                reopen=record['reopen_ns'], throughput=count * 1e9 / record['total_ns'],
                rss=record['process_metrics']['peak_rss_bytes'], writes=record['process_metrics']['disk_write_bytes'],
                retained=record['wal_before_checkpoint_bytes'], main=record['main_bytes'])


def summarize(samples):
    records = observations(samples)
    output = io.StringIO(newline='')
    writer = csv.DictWriter(output, fieldnames=FIELDS, lineterminator='\n')
    writer.writeheader()
    for profile in PROFILES:
        workload, placement, rows, extent = profile
        for arm, _, _ in ARMS:
            runs = [phases(records[profile, arm, repeat]) for repeat in range(REPEATS)]
            def median(key, scale=1):
                return statistics.median(run[key] for run in runs) / scale
            row = dict(workload=workload, placement=placement, rows=rows,
                       operations=extent if workload == 'mixed' else 1,
                       columns=3 if workload == 'mixed' else extent, arm=arm, samples=REPEATS,
                       prepare_ms=median('prepare', 1e6), ack_ms=median('ack', 1e6),
                       ack_p50_ms=median('ack_p50', 1e6), ack_p99_ms=median('ack_p99', 1e6),
                       read_ms=median('read', 1e6), checkpoint_ms=median('checkpoint', 1e6),
                       combined_commit_checkpoint_ms=median('combined', 1e6), total_ms=median('total', 1e6),
                       reopen_ms=median('reopen', 1e6), throughput_per_s=median('throughput'),
                       peak_rss_mib=median('rss', 1024 * 1024), measured_writes_mib=median('writes', 1024 * 1024),
                       wal_before_checkpoint_bytes=int(median('retained')), main_file_mib=median('main', 1024 * 1024))
            if arm.startswith('candidate-'):
                prior = 'prior-explicit' if arm == 'candidate-explicit' else 'prior-default'
                baseline = [phases(records[profile, prior, repeat]) for repeat in range(REPEATS)]
                for key in ('ack', 'combined', 'total', 'rss', 'writes'):
                    measurement = 'write' if key == 'writes' else key
                    row[f'paired_{measurement}_ratio_to_prior'] = statistics.median(
                        candidate[key] / earlier[key] for candidate, earlier in zip(runs, baseline))
            writer.writerow({key: format(value, '.9f') if isinstance(value, float) else value for key, value in row.items()})
    return output.getvalue()


def report(summary):
    rows = list(csv.DictReader(io.StringIO(summary)))
    lines = [
        '# Automatic bounded small checkpoint prefixes', '',
        'Three fresh-process repetitions of each profile and source/option. The single-writer mixed profile',
        'alternates point UPDATE, DELETE and INSERT on distinct keys in separate transactions, with an exact',
        'point visibility read after each acknowledgement. Both requested native placements are verified before',
        'measurement; the external reference uses its one matched layout. Single-commit controls measure',
        'one UPDATE and an explicit checkpoint. The two bulk controls use the exact integer fixture and',
        'all-cell verification of the earlier staged bulk campaign. All workloads verify all rows after reopen.',
        'The setup seed and optional consolidation are outside the measured interval.', '',
        'Acknowledgement and prepared/read time are summed across the measured operations. For mixed',
        'workloads, the combined commit/checkpoint time sums commit intervals and the final checkpoint;',
        'for bulk it measures the whole commit-to-checkpoint interval. Total includes preparation, visibility',
        'reads and explicit checkpoint. RSS is the process high-water mark at the end of the measured',
        'interval (including setup). Attributed writes span the measured work, including checkpoint.', '',
        '| Workload | Layout | Rows | Writes | Columns | Arm | Prepare ms | Ack ms | Ack P50 ms | Ack P99 ms | Point read ms | Checkpoint ms | Combined ms | Total ms | Reopen ms | Throughput/s |',
        '| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |',
    ]
    def dimensions(row):
        return [row['workload'], row['placement'] or '—', f"{int(row['rows']):,}", row['operations'], row['columns'], row['arm']]
    def fmt(row, keys):
        return [f'{float(row[key]):,.3f}' for key in keys]
    def append(row):
        lines.append('| ' + ' | '.join(row) + ' |')
    for row in rows:
        append(dimensions(row) + fmt(row, ('prepare_ms', 'ack_ms', 'ack_p50_ms', 'ack_p99_ms', 'read_ms',
                                            'checkpoint_ms', 'combined_commit_checkpoint_ms', 'total_ms',
                                            'reopen_ms', 'throughput_per_s')))
    lines += ['', '| Workload | Layout | Rows | Writes | Columns | Arm | Peak RSS MiB | Attributed writes MiB | WAL bytes before checkpoint | Main file MiB |',
              '| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |']
    for row in rows:
        append(dimensions(row) + fmt(row, ('peak_rss_mib', 'measured_writes_mib')) +
               [f"{int(row['wal_before_checkpoint_bytes']):,}"] + fmt(row, ('main_file_mib',)))
    lines += ['', '| Workload | Layout | Rows | Writes | Columns | Arm | Paired ack ratio | Paired combined ratio | Paired total ratio | Paired RSS ratio | Paired writes ratio |',
              '| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: |']
    for row in rows:
        if row['arm'].startswith('candidate-'):
            append(dimensions(row) + fmt(row, ('paired_ack_ratio_to_prior', 'paired_combined_ratio_to_prior',
                                                'paired_total_ratio_to_prior', 'paired_rss_ratio_to_prior',
                                                'paired_write_ratio_to_prior')))
    lines += ['', 'Paired ratios are the median of repetition-matched candidate divided by prior observations.',
              'Explicit prior and candidate arms select the existing broader deferred option; the candidate',
              'immediate control disables automatic small selection. Both default arms use their respective',
              'source defaults. The process-loss and native transfer witnesses are separate correctness evidence.', '']
    return '\n'.join(lines)


def run(args):
    destination = args.output.resolve()
    destination.mkdir(parents=True, exist_ok=False)
    binaries = {'prior': args.prior.resolve(), 'candidate': args.candidate.resolve()}
    environment = dict(profiles=PROFILES, arms=ARMS, repeats=REPEATS,
                       prior_sha256=digest(binaries['prior']), candidate_sha256=digest(binaries['candidate']),
                       prior_path=str(binaries['prior']), candidate_path=str(binaries['candidate']),
                       source_sha256=digest(Path(__file__).with_name('small-checkpoint-probe.cpp')),
                       runner_sha256=digest(Path(__file__)), machine=command('uname', '-m'),
                       os_build=command('sw_vers', '-buildVersion'), os_version=command('sw_vers', '-productVersion'),
                       hardware=command('sysctl', '-n', 'hw.model'), cpu=command('sysctl', '-n', 'machdep.cpu.brand_string'),
                       reference=command('/opt/homebrew/opt/sqlite/bin/sqlite3', '--version'),
                       schedule='cyclic permutation by profile and repetition; one process at a time')
    (destination / 'small-checkpoint-environment.json').write_text(json.dumps(environment, indent=2) + '\n')
    samples = []
    with (destination / 'small-checkpoint-raw.jsonl').open('w') as raw, \
         (destination / 'small-checkpoint-commands.jsonl').open('w') as commands:
        for index, profile in enumerate(PROFILES):
            for repeat in range(REPEATS):
                turn = (index + repeat) % len(ARMS)
                for arm, source, mode in ARMS[turn:] + ARMS[:turn]:
                    with tempfile.TemporaryDirectory(prefix='small-checkpoint-fixture-', dir=args.scratch) as root:
                        argv = [str(binaries[source]), *native_args(profile, mode), str(Path(root) / 'fixture')]
                        result = subprocess.run(argv, capture_output=True, text=True, timeout=180, check=True)
                        require(not result.stderr, f'unexpected diagnostics for {arm}: {result.stderr}')
                        sample = dict(arm=arm, repeat=repeat, record=json.loads(result.stdout))
                        validate(sample)
                        commands.write(json.dumps(dict(profile=profile, arm=arm, repeat=repeat, argv=argv)) + '\n')
                        raw.write(json.dumps(sample, sort_keys=True) + '\n')
                        commands.flush()
                        raw.flush()
                        samples.append(sample)
                    print(f'Accepted {profile} {arm} repeat {repeat+1}', flush=True)
    require(all(digest(binary) == environment[f'{source}_sha256'] for source, binary in binaries.items()),
            'benchmark binary changed during campaign')
    summary = summarize(samples)
    (destination / 'small-checkpoint-summary.csv').write_text(summary)
    (destination / 'small-checkpoint-results.md').write_text(report(summary))
    print(f'Accepted {len(samples)} observations', flush=True)


def verify(destination):
    records = [json.loads(line) for line in (destination / 'small-checkpoint-raw.jsonl').read_text().splitlines()]
    environment = json.loads((destination / 'small-checkpoint-environment.json').read_text())
    commands = [json.loads(line) for line in (destination / 'small-checkpoint-commands.jsonl').read_text().splitlines()]
    require(tuple(map(tuple, environment['profiles'])) == PROFILES and
            tuple(map(tuple, environment['arms'])) == ARMS and environment['repeats'] == REPEATS,
            'campaign profile declaration differs')
    require(environment['source_sha256'] == digest(Path(__file__).with_name('small-checkpoint-probe.cpp')) and
            environment['runner_sha256'] == digest(Path(__file__)), 'retained reproduction sources differ')
    require(len(records) == len(commands), 'command inventory differs from raw observations')
    modes = {arm: (source, mode) for arm, source, mode in ARMS}
    for observation, invocation in zip(records, commands):
        profile, arm, repeat = validate(observation)
        source, mode = modes[arm]
        expected = [environment[f'{source}_path'], *native_args(profile, mode)]
        require(tuple(invocation['profile']) == profile and invocation['arm'] == arm and
                invocation['repeat'] == repeat and invocation['argv'][:-1] == expected,
                'saved native command differs from its observation')
    summary = summarize(records)
    require((destination / 'small-checkpoint-summary.csv').read_text() == summary and
            (destination / 'small-checkpoint-results.md').read_text() == report(summary),
            'summary or rendered report differs from raw observations')
    print(f'Verified {len(records)} observations and {len(PROFILES) * len(ARMS)} summaries')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='operation', required=True)
    measurement = commands.add_parser('run')
    for name in ('prior', 'candidate', 'scratch', 'output'):
        measurement.add_argument('--' + name, type=Path, required=True)
    validation = commands.add_parser('verify')
    validation.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.operation == 'run':
        run(args)
    else:
        verify(args.output)


if __name__ == '__main__':
    main()
