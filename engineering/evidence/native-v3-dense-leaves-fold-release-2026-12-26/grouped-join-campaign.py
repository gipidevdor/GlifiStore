#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Measure and replay the direct grouped JOIN and its native analytical controls."""

import argparse
import csv
import io
import json
from pathlib import Path
import runpy
import statistics
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path.cwd() / 'engineering'))
import paired_reference_iteration as paired
import paired_system_campaign as system
import reference_campaign as campaign
import validate_paired_reference_iteration as replay
import validate_reference_campaign as validation


PAIRS = 4
PROFILES = [(shape, coords, PAIRS) for shape, coords, _ in campaign.profiles('full', 32) if shape == 'analytic']
LAYOUTS = ('delta', 'consolidated')
ARMS = ('prior', 'candidate')
BINARY = campaign.binary_for('analytic')
METRICS = ('grouped_join_median_ns', 'grouped_join_min_ns', 'grouped_join_max_ns',
           'full_scan_median_ns', 'non_indexed_order_median_ns', 'three_table_join_median_ns',
           'window_rank_median_ns', 'process_cpu_total_ns', 'process_peak_rss_bytes',
           'process_disk_write_bytes', 'process_disk_read_bytes')


def population():
    for workload, coords, _ in PROFILES:
        for engine in LAYOUTS:
            for pair in range(PAIRS):
                order = ARMS if pair % 2 == 0 else ARMS[::-1]
                for position, arm in enumerate(order):
                    yield workload, coords, engine, pair + 1, position, arm


def support(sha):
    return system.support_identity(sha) | {Path(system.__file__).name: sha(Path(system.__file__))}


def qualify(scratch, output, oracle):
    command, sha, require = (oracle[name] for name in ('command', 'sha', 'require'))
    sources = {arm: scratch / arm for arm in ARMS}
    require(command(('uname', '-sm')) == 'Darwin arm64' and sources['candidate'] == campaign.ROOT and
            not command(('git', 'status', '--porcelain'), sources['prior']), 'expected native paired sources')
    arms = {arm: paired.attest(source, scratch / f'{arm}-build', oracle, [BINARY])
            for arm, source in sources.items()}
    output.mkdir()
    manifests = {}
    for arm, source in sources.items():
        manifests[arm] = paired.manifest(source, oracle)
        path = output / f'{arm}-source-sha256.txt'
        path.write_text(manifests[arm])
        arms[arm]['source_manifest_sha256'] = sha(path)
    env = {'arms': arms, 'scratch': str(scratch), 'runner_sha256': sha(Path(__file__)),
           'profiles': PROFILES, 'support_sha256': support(sha), 'campaign_oracle_sha256': sha(campaign.ORACLE),
           'host': command(('sysctl', '-n', 'hw.model')), 'macos': command(('sw_vers',)),
           'compiler': command(('xcrun', 'clang++', '--version')), 'processors': int(command(('sysctl', '-n', 'hw.ncpu'))),
           'ram_bytes': int(command(('sysctl', '-n', 'hw.memsize'))), 'volume': command(('df', '-P', str(scratch))).splitlines()[-1]}
    (output / 'grouped-join-environment.json').write_text(json.dumps(env, indent=2) + '\n')
    replay.validate_identity(output, env, PROFILES, sources['prior'], oracle, runner_path=Path(__file__), support=support(sha))
    with (output / 'grouped-join-commands.jsonl').open('x') as commands, (output / 'grouped-join-raw.jsonl').open('x') as raw:
        for workload, coords, engine, pair, position, arm in population():
            binary = Path(arms[arm]['binaries'][BINARY]['path'])
            record = system.run_trial(oracle, binary, engine, workload, coords, scratch, commands,
                                      arms[arm]['native_checkpoint_contract'])
            print(json.dumps(record | {'pair': pair, 'position': position, 'arm': arm}, sort_keys=True, allow_nan=False),
                  file=raw, flush=True)
            print(*coords, engine, pair, position, arm, 'accepted', flush=True)
    for arm, source in sources.items():
        before = arms[arm].copy()
        del before['source_manifest_sha256']
        require(paired.manifest(source, oracle) == manifests[arm] and
                paired.attest(source, scratch / f'{arm}-build', oracle, [BINARY]) == before,
                'measured source or binary identity changed')
    (output / 'grouped-join-summary.csv').write_text(statistics_for(output, oracle, sources['prior']))


def statistics_for(output, oracle, prior):
    require, sha = oracle['require'], oracle['sha']
    env = validation.read_json(output / 'grouped-join-environment.json')
    require(env['profiles'] == json.loads(json.dumps(PROFILES)), 'analytical profiles differ')
    replay.validate_identity(output, env, PROFILES, prior, oracle, runner_path=Path(__file__), support=support(sha))
    prefixes = set()
    samples = {}
    with (validation.regular(output / 'grouped-join-raw.jsonl').open() as raw,
          validation.regular(output / 'grouped-join-commands.jsonl').open() as commands):
        for workload, coords, engine, pair, position, arm in population():
            argv = validation.checked_json(validation.bounded_line(commands, 'grouped JOIN command'))
            replay.validate_command(argv, env, arm, engine, workload, coords, prefixes, scratch_prefix=system.SCRATCH_PREFIX)
            record = validation.checked_json(validation.bounded_line(raw, 'grouped JOIN observation'))
            require((validation.integer(record.pop('pair'), 'pair', 1),
                     validation.integer(record.pop('position'), 'position'), record.pop('arm'), record['engine']) ==
                    (pair, position, arm, engine), 'alternating population differs')
            measured = system.metrics_for(oracle, record, workload, coords, engine, env['arms'][arm]['native_checkpoint_contract'])
            samples[coords, engine, pair, arm] = measured
        require(not validation.bounded_line(commands, 'grouped JOIN command') and
                not validation.bounded_line(raw, 'grouped JOIN observation'), 'unplanned extra observation')
    result = io.StringIO(newline='')
    writer = csv.writer(result, lineterminator='\n')
    writer.writerow(['rows', 'operations', 'engine', 'pairs', 'metric', 'prior_median', 'candidate_median',
                     'paired_median_candidate_over_prior', 'paired_min', 'paired_max'])
    for _, coords, _ in PROFILES:
        for engine in LAYOUTS:
            for metric in METRICS:
                before = [samples[coords, engine, p, 'prior'][metric] for p in range(1, PAIRS + 1)]
                after = [samples[coords, engine, p, 'candidate'][metric] for p in range(1, PAIRS + 1)]
                ratios = [b / a for a, b in zip(before, after)] if min(before) > 0 else []
                writer.writerow([*coords, engine, PAIRS, metric, statistics.median(before), statistics.median(after),
                                 statistics.median(ratios) if ratios else None, min(ratios) if ratios else None,
                                 max(ratios) if ratios else None])
    return result.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('run', 'verify'))
    parser.add_argument('--scratch', type=Path)
    parser.add_argument('--prior-source', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    oracle = runpy.run_path(str(campaign.ORACLE))
    if args.action == 'run':
        if not args.scratch or args.prior_source:
            parser.error('run requires --scratch and its exact paired source owners')
        args.scratch = args.scratch.resolve(strict=True)
        args.prior_source = args.scratch / 'prior'
        qualify(args.scratch, output, oracle)
    summary = statistics_for(output, oracle, args.prior_source)
    oracle['require'](validation.regular(output / 'grouped-join-summary.csv').read_text() == summary,
                      'direct grouped JOIN summary differs')
    print(json.dumps({'accepted': len(list(population())), 'summary_rows_verified': len(summary.splitlines()) - 1,
                      'oracle': 'verified'}))


if __name__ == '__main__':
    main()
