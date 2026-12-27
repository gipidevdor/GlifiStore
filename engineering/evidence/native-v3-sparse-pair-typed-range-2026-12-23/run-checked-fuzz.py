#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run bounded repository fuzz profiles with private canonical deferred redo and pair-index seeds."""

import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import time


import sys

ROOT = Path.cwd().resolve()
ITERATION = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path('/private/var/tmp/glifistore-sparse.8OtT4A')
BUILD = ITERATION / 'fuzz-build'
WORK = ITERATION / 'checked-fuzz-work'
HARNESSES = ('sql_frontend', 'paged_file')


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    require(Path.cwd().resolve() == ROOT.resolve(), 'run from the agreed checkout')
    WORK.mkdir()
    results = []
    environment = dict(os.environ, ASAN_OPTIONS='halt_on_error=1', UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
    with (ITERATION / 'checked-fuzz-invocations.jsonl').open('w', encoding='utf-8') as commands, \
            (ITERATION / 'checked-fuzz-seeds.txt').open('w', encoding='utf-8') as seeds, \
            (ITERATION / 'checked-fuzz-runner.log').open('w', encoding='utf-8') as log:
        for harness in HARNESSES:
            corpus = WORK / 'corpus' / harness
            artifacts = WORK / 'artifacts' / harness
            corpus.mkdir(parents=True)
            artifacts.mkdir(parents=True)
            source_corpus = ROOT / 'fuzzing/corpus' / harness
            if source_corpus.exists():
                for seed in sorted(source_corpus.rglob('*')):
                    require(not seed.is_symlink(), 'unsafe committed corpus path')
                    if seed.is_file():
                        relative = seed.relative_to(source_corpus)
                        destination = corpus / relative
                        destination.parent.mkdir(exist_ok=True, parents=True)
                        shutil.copyfile(seed, destination)
                        print(f'{harness}/{relative.as_posix()} {digest(destination)} {destination.stat().st_size}', file=seeds)
            if harness == 'paged_file':
                seed_names = ('deferred-first', 'deferred-second', 'installed-index-degree',
                              'installed-index-tag', 'installed-index-version', 'installed-pair-reseal')
                for name in seed_names:
                    seed = ITERATION / 'pair-fuzz-seeds' / name
                    require(seed.is_file() and not seed.is_symlink(), 'unsafe supplemental seed')
                    destination = corpus / ('deferred-' + seed.name)
                    shutil.copyfile(seed, destination)
                    print(f'{harness}/{destination.name} {digest(destination)} {destination.stat().st_size}', file=seeds)
            inventory = (BUILD / 'verification' / f'fuzz-{harness}.txt').read_text(encoding='utf-8').splitlines()
            require(len(inventory) == 1, 'fuzzer inventory must identify exactly one binary')
            binary = Path(inventory[0]).resolve(strict=True)
            require(binary.is_relative_to(BUILD.resolve()) and binary.name == f'glifistore_fuzz_{harness}',
                    'fuzzer inventory escaped the selected build')
            argv = [str(binary), '-seed=475344', '-runs=10000', '-max_len=4096', '-max_total_time=20',
                    '-timeout=2', '-rss_limit_mb=512', f'-artifact_prefix={artifacts}/', str(corpus)]
            print(json.dumps({'argv': argv, 'sha256': digest(binary), 'env': {
                'ASAN_OPTIONS': environment['ASAN_OPTIONS'], 'UBSAN_OPTIONS': environment['UBSAN_OPTIONS']}}),
                  file=commands, flush=True)
            started = time.monotonic()
            result_log = ITERATION / f'checked-fuzz-{harness}.log'
            with result_log.open('wb') as output:
                result = subprocess.run(argv, env=environment, stdout=output, stderr=subprocess.STDOUT,
                                        timeout=60, check=False)
            elapsed = time.monotonic() - started
            print(f'{harness} exit {result.returncode} seconds {elapsed:.3f}', file=log, flush=True)
            require(result.returncode == 0, f'{harness} failed; preserve artifacts')
            require(not any(artifacts.iterdir()), f'{harness} emitted failure artifacts')
            content = result_log.read_text(encoding='utf-8', errors='strict')
            completed = re.search(r'Done (\d+) runs in (\d+) second\(s\)', content)
            final = re.search(r'#(\d+)\s+DONE.*?cov: (\d+) ft: (\d+).*?rss: (\d+)Mb', content)
            require(completed is not None and final is not None and completed.group(1) == final.group(1),
                    'missing actual bounded completion counters')
            require('ERROR: AddressSanitizer' not in content and 'runtime error:' not in content,
                    'unexpected sanitizer diagnostic')
            results.append((harness, *completed.groups(), *final.groups()[1:]))
    report = ['# Bounded sanitizer fuzz profiles', '',
              'The two existing repository harnesses use LLVM with ASan/UBSan and libFuzzer, the exact',
              'repository seed/options, private copies of committed corpora and the native test owners.', '',
              '| Harness | Actual runs | Reported seconds | Coverage counters | Features | Final RSS (MiB) |',
              '| --- | ---: | ---: | ---: | ---: | ---: |']
    for result in results:
        report.append('| ' + ' | '.join(result) + ' |')
    report += ['', 'Both harnesses exited successfully with zero failure artifacts. The paged file harness',
               'uses its embedded ordinary, deferred prefix and installed two-BIGINT pair catalog seeds,',
               'plus six retained control inputs targeting checked tuple pages. A bounded successful',
               'campaign does not establish exhaustive coverage.', '']
    (ITERATION / 'checked-fuzz-summary.md').write_text('\n'.join(report), encoding='utf-8')
    generated = [path for path in WORK.rglob('*') if path.is_file()]
    allocation = sum(path.stat().st_blocks * 512 for path in generated)
    logical = sum(path.stat().st_size for path in generated)
    (ITERATION / 'checked-fuzz-cleanup.log').write_text(
        f'No failure artifacts. Copied and generated corpus files: {len(generated)}\n'
        f'Logical bytes: {logical}\nAllocated bytes: {allocation}\n', encoding='utf-8')
    require(WORK.is_dir() and not WORK.is_symlink(), 'unsafe fuzz cleanup root')
    shutil.rmtree(WORK)
    print('\n'.join(report))


if __name__ == '__main__':
    main()
