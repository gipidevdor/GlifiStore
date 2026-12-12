# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

from itertools import product
from pathlib import Path
import subprocess
import sys

scratch = Path(sys.argv[1])
fixtures = scratch / 'cases'
fixtures.mkdir()


def write_case(name, script):
    path = fixtures / f'{name}.slt'
    path.write_bytes(script.encode())
    return path


setup = 'statement ok\nCREATE TABLE t (n INTEGER)\n\n'
query = 'query I nosort repeated\nSELECT COUNT(*) FROM t\n----\n0'
cases = []
for first, second, separator in product(
        ('', 'onlyif glifistore\n', 'skipif glifistore\n', 'onlyif reference\n',
         'skipif reference\n', 'onlyif SQLiTE\n', 'skipif SQLiTE\n',
         'onlyif both\n', 'skipif both\n', 'onlyif nobody\n', 'skipif nobody\n'),
        ('', 'onlyif GLIFISTORE\n', 'onlyif reference\n', 'skipif Nobody\n'),
        ('\n\n', '\n # comment\n\n', '\r\n\r\n')):
    body = setup + first + second + query + separator + query
    cases.append(write_case(f'conditions-{len(cases)}', body))

bounds = {
    'long-line': ('unsupported-token\n' + 'x' * (2**20 + 1), ':2: line exceeds 1 MiB'),
    'line-count': ('unsupported-token\n' + '#\n' * 1_400_000, ':1400001: script line limit exceeded'),
    'record-count-terminated': ('unsupported-token\n\n' * 100_001, ':200002: record limit exceeded'),
    'record-count-trailing': ('unsupported-token\n\n' * 100_000 + 'unsupported-token',
                              ':0: script must contain 1 through 100000 records'),
    'nul': ('unsupported-token\n' + '\0', ':0: NUL byte in script'),
    'script-size': ('unsupported-token\n' + 'x' * (16 * 2**20), ':0: script exceeds 16 MiB'),
    'condition-count': ('skipif nobody\n' * 65 + query, ':65: record condition limit exceeded'),
    'condition-width': ('onlyif ' + 'c' * 65 + '\n' + query, ':1: invalid engine condition'),
    'sql-length': ('statement error\n' + '# comment\nx' + 'q' * (2**20 - 1) + '\nx', ':1: SQL exceeds 1 MiB'),
    'label-conflict': (setup + query + '\n\n' + query.replace('\n0', '\n1'),
                       ':9: query label has inconsistent expected values'),
    'no-header': ('skipif nobody\n# comment\n\n' + query, ':1: engine condition has no record'),
    'too-many-words': ('query I nosort ' + 'x ' * (2**19 - 10) + '\nSELECT n FROM t\n----',
                       ':1: query requires 1 through 256 I/R/T columns'),
    'directive-width': ('q' * (2**20) + '\nSELECT 1', ':1: unsupported SLT directive: ' + 'q' * 485),
}
negative_paths = {name: write_case(name, script) for name, (script, _) in bounds.items()}
cases.extend(negative_paths.values())
for name, script in {
    'empty': '', 'comments-only': '# skipped\n\r\n\t # skipped\r',
    'body-comments': setup + query.replace('SELECT COUNT(*)', '# ignored\nSELECT COUNT(*)'),
    'unclosed-query': 'query I nosort\nSELECT 1',
    'empty-result': setup + 'query I nosort\nSELECT n FROM t\n----\n',
    'invalid-cells': 'query II\nSELECT 0\n----\n0',
    'hash-marker': 'query I\nSELECT 1\n----\n1 values hashing to deadbeef',
    'hashed-phrase-extra': 'query T\nSELECT 1\n----\n1 values hashing to deadbeef extra',
    'wrong-values': setup + query.replace('\n0', '\n1'),
    'label-same': setup + query + '\n\n' + query.replace('repeated', 'other') + '\n\n' + query,
}.items():
    cases.append(write_case(name, script))

native = sorted(Path('tests/sql_logic/glifistore').glob('*.slt'))
common = sorted(Path('tests/sql_logic/common').glob('*.slt'))


def run(version, reference, arguments):
    result = subprocess.run([scratch / f'{version}-{reference}', *arguments], capture_output=True, timeout=100)
    return result.returncode, result.stdout, result.stderr


def compare(reference, arguments, expected_status=None):
    prior = run('prior', reference, arguments)
    candidate = run('candidate', reference, arguments)
    assert prior == candidate, f'Output mismatch for {arguments[:4]}'
    if expected_status is not None:
        assert candidate[0] == expected_status, candidate
    return candidate

for reference in (0, 1):
    compare(reference, ['--self-test'], 0)
    compare(reference, [*common, *native], 0)
    status, _, diagnostic = compare(reference, ['--engine', 'GLIFISTORE', *cases], 1)
    for name, (_, expected) in bounds.items():
        assert str(negative_paths[name]).encode() + expected.encode() in diagnostic, (name, expected)
    compare(reference, ['--engine', 'unavailable', *common], 2)

compare(1, ['--engine', 'BoTh', *common], 0)
compare(1, ['--engine', 'BoTh', *cases], 1)
compare(1, ['--engine', 'SQLiTE', *common], 0)
compare(0, ['--engine', 'reference', *common], 2)
compare(0, ['--engine', 'both', *common], 2)
print(f'Prior and candidate match byte-for-byte on status, stdout and stderr. {len(common) + len(native)} pinned scripts and {len(cases)} generated cases.')
print('Checked both reference build modes, the dual-engine order, upstream alias, and combined bound diagnostics.')
