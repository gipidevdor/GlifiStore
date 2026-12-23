#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Exercise the admitted bounded-erasure deferred group probe under native TSan."""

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
ROWS, OPERATIONS, PARTICIPANTS = 1000, 32, 8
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


def verify_manifest(path, root):
    lines = path.read_text().splitlines()
    require(0 < len(lines) <= 512, 'invalid source manifest size')
    seen = set()
    for line in lines:
        checksum, name = line.split('  ', 1)
        resolved = (root / name).resolve()
        require(len(checksum) == 64 and not Path(name).is_absolute() and resolved.is_relative_to(root) and
                name not in seen and resolved.is_file() and digest(resolved) == checksum,
                f'frozen source differs: {name}')
        seen.add(name)
    return len(seen)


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
        'fixture': {'rows': ROWS, 'mixed_operations': OPERATIONS, 'participants': PARTICIPANTS,
                    'mode': 'group-deferred', 'max_attempts_per_shape': MAX_ATTEMPTS},
    }
    identity['source_manifest']['verified_files'] = verify_manifest(args.source_manifest, root)
    require(identity['probe']['sha256'] ==
            '7d1659232f76e5b9616940b96e260bfbc3de53b268b32000ba323e5630f9773f',
            'supplemental witness must reuse the exact accepted probe source')
    for path in paths:
        symbols = capture('/usr/bin/nm', '-u', str(path))
        require('__tsan_' in symbols and '__asan_' not in symbols, f'archive instrumentation differs: {path}')
    identity['instrumentation'] = 'undefined TSan runtime symbols present in each linked native archive'
    binary = args.scratch / 'erasure-tsan-probe'
    argv = [compiler, '-std=c++23', '-O1', '-g', '-arch', 'arm64', '-fsanitize=thread',
            '-fno-omit-frame-pointer', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-Wconversion',
            '-Wshadow', '-Wold-style-cast', '-Wimplicit-fallthrough', '-Werror=unused-result',
            '-I' + str(root / 'src'), '-I' + str(root / 'include'), '-I' + str(root / 'benchmarks'),
            '-isystem', '/opt/homebrew/opt/sqlite/include', str(args.probe), str(paths[0]), str(REFERENCE),
            *map(str, paths[1:]), '-framework', 'CoreFoundation', '-o', str(binary)]
    identity['link_argv'] = argv
    identity_path = args.output / 'erasure-tsan-identity.json'
    identity_path.write_text(json.dumps(identity, indent=2) + '\n')
    with (args.output / 'erasure-tsan-compile.log').open('w') as log:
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
    structural = 2 * OPERATIONS // PARTICIPANTS if stale else 0
    require(record['mode'] == 'group-deferred' and record['rows'] == ROWS and record['operations'] == OPERATIONS and
            record['participants'] == PARTICIPANTS and record['stale'] == stale and record['oracle'] == 'verified',
            'incorrect supplemental workload or complete cell oracle')
    require(record['conflicts'] == 0, 'independent bounded primary erasures and replacements must not conflict')
    generations = record['generation_after'] - record['generation_before']
    predicate_generations = generations - structural
    require(OPERATIONS // PARTICIPANTS <= predicate_generations <= OPERATIONS, 'invalid group publication extent')
    # Retain semantic outcomes exclusively, never instrumented timings, RSS or throughput.
    return {'shape': shape, 'attempt': attempt, 'rows': ROWS, 'mixed_operations': OPERATIONS,
            'participants': PARTICIPANTS, 'conflicts': record['conflicts'], 'oracle': 'all cells and reopen',
            'structural_generations': structural, 'physical_generations': generations,
            'predicate_generations': predicate_generations, 'complete_four_group_schedule': predicate_generations == OPERATIONS // PARTICIPANTS,
            'retained_deferred_prefix': record['wal_before_checkpoint_bytes'] > 0}


def run(args):
    args.output.mkdir()
    binary, identity = link(args, Path.cwd().resolve())
    environment = dict(os.environ, TSAN_OPTIONS='halt_on_error=1')
    complete = {}
    with (args.output / 'erasure-tsan-witness.log').open('w') as log:
        log.write('Correctness only; TSan-instrumented timing observations are discarded.\n')
        log.flush()
        for shape in ('steady', 'stale'):
            complete[shape] = False
            for attempt in range(1, MAX_ATTEMPTS + 1):
                with tempfile.TemporaryDirectory(dir=args.scratch, prefix='erasure-tsan-') as name:
                    argv = [str(binary), 'group-deferred', str(ROWS), str(OPERATIONS), str(PARTICIPANTS), shape,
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
        require(digest(args.source_manifest) == identity['source_manifest']['sha256'] and
                verify_manifest(args.source_manifest, Path.cwd().resolve()) ==
                identity['source_manifest']['verified_files'], 'frozen source changed during supplemental witness')
        require(digest(binary) == identity['binary']['sha256'] and
                digest(args.probe) == identity['probe']['sha256'] and digest(Path(__file__)) == identity['runner_sha256'],
                'supplemental witness identity changed')
        log.write('PASS: both steady and stale full four-group schedules, zero conflicts and all-cell reopen oracle; no TSan diagnostics.\n')
    print('PASS: instrumented steady and stale bounded-erasure deferred groups; no timing evidence retained.')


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
