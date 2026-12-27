#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Exercise the admitted bounded-predicate multi-table deferred group probe under native TSan."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile


ARCHIVES = ("libglifistore_engine.a", "libglifistore_storage.a", "libglifistore_grammar.a",
            "libglifistore_foundation.a")
REFERENCE = Path('/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib')
ROWS, UPDATES, PARTICIPANTS = 1000, 32, 8
MAX_ATTEMPTS = 4


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    checksum = hashlib.sha256()
    with path.open('rb') as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b''):
            checksum.update(chunk)
    return checksum.hexdigest()


def capture(*argv):
    return subprocess.check_output(argv, text=True, timeout=30).strip()


def read_build_cache(build):
    fields = {}
    for line in (build / 'CMakeCache.txt').read_text().splitlines():
        if '=' in line and not line.startswith(('#', '//')):
            typed_key, value = line.split('=', 1)
            fields[typed_key.split(':', 1)[0]] = value
    keys = ('GLIFISTORE_THREAD_SANITIZER', 'GLIFISTORE_SANITIZERS',
            'CMAKE_CXX_COMPILER', 'CMAKE_BUILD_TYPE')
    required = {key: fields[key] for key in keys}
    require(required[keys[0]].upper() in ('ON', 'TRUE', '1', 'YES') and
            required[keys[1]].upper() in ('OFF', 'FALSE', '0', 'NO'),
            'supplemental probe must use the native TSan build')
    return required


def link(args, root):
    paths = [args.build / name for name in ARCHIVES]
    cache = read_build_cache(args.build)
    compiler = cache['CMAKE_CXX_COMPILER']
    compiler_version = capture(compiler, '--version')
    require('Apple clang version' in compiler_version, 'TSan supplement requires the native Apple compiler')
    identity = {
        'probe': {'path': str(args.probe), 'sha256': digest(args.probe)},
        'runner_sha256': digest(Path(__file__)),
        'source_manifest': {'path': str(args.source_manifest), 'sha256': digest(args.source_manifest)},
        'build_cache': cache,
        'compiler': compiler_version,
        'archives': {str(path): digest(path) for path in paths},
        'reference_library': {str(REFERENCE): digest(REFERENCE)},
        'fixture': {'rows_per_table': ROWS, 'updates': UPDATES, 'participants': PARTICIPANTS,
                    'mode': 'group-deferred', 'max_attempts_per_shape': MAX_ATTEMPTS},
    }
    require(identity['source_manifest']['sha256'] ==
            '21e5c1172b0c652d042e85d1b614a1a5b237b307006d414f65f5f49db6be5854',
            'the integrated TSan source must match the accepted candidate manifest')
    require(identity['probe']['sha256'] ==
            '25e72a6c2ea5e033813a6db10dc10f0dfb59603a2e9ba75f62f0062302946a7f',
            'supplemental witness must reuse the exact accepted probe source')
    for path in paths:
        symbols = capture('/usr/bin/nm', '-u', str(path))
        require('__tsan_' in symbols and '__asan_' not in symbols, f'archive instrumentation differs: {path}')
    identity['instrumentation'] = 'undefined TSan runtime symbols present in each linked native archive'
    binary = args.scratch / 'predicate-tsan-probe'
    argv = [compiler, '-std=c++23', '-O1', '-g', '-arch', 'arm64', '-fsanitize=thread',
            '-fno-omit-frame-pointer', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-Wconversion',
            '-Wshadow', '-Wold-style-cast', '-Wimplicit-fallthrough', '-Werror=unused-result',
            '-I' + str(root / 'src'), '-I' + str(root / 'include'), '-I' + str(root / 'benchmarks'),
            '-isystem', '/opt/homebrew/opt/sqlite/include', str(args.probe), str(paths[0]), str(REFERENCE),
            *map(str, paths[1:]), '-framework', 'CoreFoundation', '-o', str(binary)]
    identity['link_argv'] = argv
    identity_path = args.output / 'predicate-tsan-identity.json'
    identity_path.write_text(json.dumps(identity, indent=2) + '\n')
    with (args.output / 'predicate-tsan-compile.log').open('w') as log:
        result = subprocess.run(argv, stdout=log, stderr=subprocess.STDOUT, timeout=180, check=False)
    require(result.returncode == 0, 'TSan probe link failed; see compile log')
    identity['binary'] = {'path': str(binary), 'sha256': digest(binary),
                          'format': capture('file', str(binary)), 'dependencies': capture('otool', '-L', str(binary))}
    require('arm64' in identity['binary']['format'] and 'tsan_osx' in identity['binary']['dependencies'],
            'supplemental executable lacks native TSan runtime')
    identity_path.write_text(json.dumps(identity, indent=2) + '\n')
    return binary, identity


def witness(record, shape, attempt):
    stale = shape == 'stale'
    structural = 2 * UPDATES // PARTICIPANTS if stale else 0
    require(record['mode'] == 'group-deferred' and record['rows'] == ROWS and record['operations'] == UPDATES and
            record['participants'] == PARTICIPANTS and record['stale'] == stale and record['oracle'] == 'verified',
            'incorrect supplemental workload or complete cell oracle')
    require(record['conflicts'] == 0, 'independent bounded predicate updates must not conflict')
    generations = record['generation_after'] - record['generation_before']
    update_generations = generations - structural
    require(UPDATES // PARTICIPANTS <= update_generations <= UPDATES, 'invalid group publication extent')
    # Retain semantic outcomes exclusively, never instrumented timings, RSS or throughput.
    return {'shape': shape, 'attempt': attempt, 'rows_per_table': ROWS, 'updates': UPDATES,
            'participants': PARTICIPANTS, 'conflicts': record['conflicts'], 'oracle': 'all cells and reopen',
            'structural_generations': structural, 'physical_generations': generations,
            'update_generations': update_generations, 'complete_four_group_schedule': update_generations == UPDATES // PARTICIPANTS,
            'retained_deferred_prefix': record['wal_before_checkpoint_bytes'] > 0}


def run(args):
    args.output.mkdir()
    binary, identity = link(args, Path.cwd().resolve())
    environment = dict(os.environ, TSAN_OPTIONS='halt_on_error=1')
    complete = {}
    with (args.output / 'predicate-tsan-witness.log').open('w') as log:
        log.write('Correctness only; TSan-instrumented timing observations are discarded.\n')
        log.flush()
        for shape in ('steady', 'stale'):
            complete[shape] = False
            for attempt in range(1, MAX_ATTEMPTS + 1):
                with tempfile.TemporaryDirectory(dir=args.scratch, prefix='predicate-tsan-') as name:
                    argv = [str(binary), 'group-deferred', str(ROWS), str(UPDATES), str(PARTICIPANTS), shape,
                            str(Path(name) / 'fixture')]
                    result = subprocess.run(argv, env=environment, capture_output=True, text=True, timeout=180, check=False)
                    if result.returncode or result.stderr:
                        # Keep only diagnostics on failure; stdout may contain instrumented timing observations.
                        log.write(f'{shape} attempt {attempt}: exit {result.returncode}\n{result.stderr}\n')
                        log.flush()
                        raise ValueError('TSan probe failed; see retained diagnostic')
                    try:
                        semantic = witness(json.loads(result.stdout), shape, attempt)
                    except (ValueError, KeyError) as failure:
                        log.write(f'{shape} attempt {attempt}: semantic rejection: {failure}\n')
                        log.flush()
                        raise
                    log.write(json.dumps(semantic, sort_keys=True) + '\n')
                    log.flush()
                    if semantic['complete_four_group_schedule'] and semantic['retained_deferred_prefix']:
                        complete[shape] = True
                        break
            require(complete[shape], f'no full four-group deferred schedule witnessed in {MAX_ATTEMPTS} {shape} attempts')
        for path, expected in identity['archives'].items():
            require(digest(Path(path)) == expected, 'TSan archive changed during supplemental witness')
        require(digest(binary) == identity['binary']['sha256'] and
                digest(args.probe) == identity['probe']['sha256'] and digest(Path(__file__)) == identity['runner_sha256'],
                'supplemental witness identity changed')
        log.write('PASS: both steady and stale full four-group schedules, zero conflicts and all-cell reopen oracle; no TSan diagnostics.\n')
    print('PASS: instrumented steady and stale bounded-predicate deferred groups; no timing evidence retained.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--probe', type=Path, required=True)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--source-manifest', type=Path, required=True)
    parser.add_argument('--scratch', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    run(parser.parse_args())


if __name__ == '__main__':
    main()
