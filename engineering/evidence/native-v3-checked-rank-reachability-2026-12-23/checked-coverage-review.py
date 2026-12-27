#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Read retained native coverage profiles and locate changed-source branch obligations."""

import csv
from functools import cache
import json
from pathlib import Path
import re
import subprocess

ROOT = Path.cwd().resolve()
SCRATCH = Path('/private/var/tmp/glifistore-next-arch.uDrzs7')
BUILD = SCRATCH / 'prior-build'
PROFILE = BUILD / 'verification/coverage'
SOURCES = {
    'glifistore_paged_fault_tests': [
        'src/storage/paged/file.cpp', 'src/storage/paged/reachability.cpp',
        'src/storage/paged/reachability.hpp', 'src/storage/paged/rows.cpp',
    ],
    'glifistore_paged_storage_tests': [
        'src/storage/paged/file.cpp', 'src/storage/paged/reachability.cpp',
        'src/storage/paged/reachability.hpp', 'src/storage/paged/rows.cpp',
    ],
    'glifistore_paged_rows_tests': ['src/storage/paged/rows.cpp', 'src/storage/paged/rows.hpp'],
    'glifistore_paged_row_update_tests': ['src/storage/paged/row_update.cpp', 'src/storage/paged/rows.cpp'],
    'glifistore_paged_primary_index_tests': ['src/storage/paged/primary_index.cpp', 'src/storage/paged/primary_index.hpp'],
    'glifistore_concurrent_writer_fault_tests': [
        'src/catalog/paged_catalog_reader.cpp', 'src/catalog/paged_catalog_reader.hpp',
        'src/storage/paged/primary_index.cpp', 'src/storage/paged/primary_index.hpp',
        'src/core/paged_transaction.cpp', 'src/storage/paged/file.cpp',
    ],
    'glifistore_paged_catalog_reader_tests': [
        'src/catalog/paged_catalog_reader.cpp', 'src/catalog/paged_catalog_reader.hpp',
        'src/core/paged_transaction.cpp', 'src/storage/paged/primary_index.cpp',
        'src/storage/paged/rows.cpp', 'src/storage/paged/rows.hpp',
    ],
    'glifistore_paged_catalog_writer_tests': [
        'src/catalog/paged_catalog_writer.cpp', 'src/catalog/paged_catalog_writer.hpp',
        'src/catalog/paged_catalog_reader.cpp', 'src/storage/paged/rows.cpp',
        'src/storage/paged/row_append.cpp', 'src/storage/paged/row_update.cpp',
        'src/core/paged_transaction.cpp', 'src/execution/paged_dml.hpp',
    ],
    'glifistore_engine_tests': [
        'src/execution/executor.cpp', 'src/execution/resident_operator_rows.hpp',
        'src/catalog/paged_catalog_reader.cpp', 'src/core/paged_transaction.cpp',
    ],
    'glifistore_v3_public_database_tests': [
        'src/core/paged_transaction.cpp', 'src/catalog/paged_catalog_writer.cpp',
        'src/catalog/paged_catalog_reader.cpp', 'src/storage/paged/file.cpp',
        'src/execution/executor.cpp', 'src/storage/paged/rows.cpp', 'src/storage/paged/reachability.cpp',
    ],
}


def changed_lines():
    # Use exact added line sets, including replacement lines and new source files.
    result = {}
    path = None
    diff = subprocess.check_output(['git', 'diff', '--unified=0', '--no-ext-diff', 'HEAD', '--', 'src', 'include'], text=True)
    for line in diff.splitlines():
        if line.startswith('+++ b/'):
            path = line[6:]
        match = re.match(r'^@@ .*? \+(\d+)(?:,(\d+))? @@', line)
        if match and path:
            first = int(match.group(1))
            count = int(match.group(2)) if match.group(2) is not None else 1
            result.setdefault(path, set()).update(range(first, first + count))
    untracked = subprocess.check_output(['git', 'ls-files', '--others', '--exclude-standard', 'src', 'include'], text=True).splitlines()
    for path in untracked:
        result[path] = set(range(1, len((ROOT / path).read_text().splitlines()) + 1))
    return result


def changed(path, start, end, changes):
    return any(line in changes.get(path, set()) for line in range(start, end + 1))


@cache
def source_path(filename):
    # Coverage reports can use the compiler's spelling of the checkout path.
    resolved = Path(filename).resolve()
    return str(resolved.relative_to(ROOT)) if resolved.is_relative_to(ROOT) else str(resolved)


@cache
def source_lines(path):
    return (ROOT / path).read_text().splitlines()


def summary():
    relevant = {name for paths in SOURCES.values() for name in paths}
    with (SCRATCH / 'checked-coverage-files.csv').open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(['binary', 'source', 'lines_covered', 'lines_mapped', 'functions_covered', 'functions_mapped', 'regions_covered', 'regions_mapped', 'branches_covered', 'branches_mapped'])
        for path in sorted(PROFILE.glob('reports/*/summary.json')):
            report = json.loads(path.read_text())['data'][0]
            for source in report['files']:
                relative = source_path(source['filename'])
                if relative not in relevant:
                    continue
                count = source['summary']
                metrics = [v for metric in ('lines', 'functions', 'regions', 'branches') for v in (count[metric]['covered'], count[metric]['count'])]
                writer.writerow([path.parent.name, relative, *metrics])


def collect():
    changes = changed_lines()
    with (SCRATCH / 'checked-coverage-functions.csv').open('w', newline='') as function_out, (SCRATCH / 'checked-coverage-uncovered-branches.csv').open('w', newline='') as branch_out, (SCRATCH / 'checked-coverage-detail-invocations.jsonl').open('w') as invocation_out:
        functions = csv.writer(function_out, lineterminator="\n")
        branches = csv.writer(branch_out, lineterminator="\n")
        functions.writerow(['binary', 'source', 'first_changed_mapped_line', 'function_name', 'call_count', 'changed_regions_executed', 'changed_regions_mapped', 'changed_branch_directions_executed', 'changed_branch_directions_mapped', 'function_branch_directions_executed', 'function_branch_directions_mapped'])
        branches.writerow(['binary', 'source', 'line', 'column', 'function_name', 'true_count', 'false_count', 'changed_source_text'])
        for executable, paths in SOURCES.items():
            profile = PROFILE / 'reports' / executable / 'coverage.profdata'
            if not profile.exists():
                raise RuntimeError(f'Missing expected profile: {profile}')
            argv = ['xcrun', 'llvm-cov', 'export', str(BUILD / executable), f'--instr-profile={profile}', '--num-threads=2', '--debuginfod=false', '--check-binary-ids', '--skip-expansions', '--sources', *(str(ROOT / path) for path in paths)]
            invocation_out.write(json.dumps(argv) + '\n')
            proc = subprocess.run(argv, capture_output=True, timeout=60, check=False)
            if proc.returncode != 0 or proc.stderr:
                raise RuntimeError(f'Unexpected export diagnostics for {executable}: {proc.stderr!r}')
            report = json.loads(proc.stdout)['data'][0]
            for function in report['functions']:
                filenames = function['filenames']
                mapped = {}
                for region in function['regions']:
                    first, _, last, _, count, file_id, _, kind = region
                    if kind != 0:
                        continue
                    path = source_path(filenames[file_id])
                    if path not in paths or not changed(path, first, last, changes):
                        continue
                    mapped.setdefault(path, []).append((first, last, count))
                for path, regions in mapped.items():
                    all_branches = []
                    relevant_branches = []
                    for branch in function['branches']:
                        first, col, last, _, true_count, false_count, file_id, _, _ = branch
                        branch_path = source_path(filenames[file_id])
                        if branch_path != path:
                            continue
                        all_branches.append((true_count, false_count))
                        if changed(path, first, last, changes):
                            relevant_branches.append((true_count, false_count))
                            if true_count == 0 or false_count == 0:
                                line = source_lines(path)[first - 1].strip()
                                branches.writerow([executable, path, first, col, function['name'], true_count, false_count, line])
                    first = min(line for start, end, _ in regions for line in changes[path] if start <= line <= end)
                    hit = sum(count > 0 for _, _, count in regions)
                    covered = sum(c > 0 for pair in relevant_branches for c in pair)
                    total_covered = sum(c > 0 for pair in all_branches for c in pair)
                    functions.writerow([executable, path, first, function['name'], function['count'], hit, len(regions), covered, 2 * len(relevant_branches), total_covered, 2 * len(all_branches)])


if __name__ == '__main__':
    summary()
    collect()
