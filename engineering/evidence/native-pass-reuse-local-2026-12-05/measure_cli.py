# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

import json
import os
from pathlib import Path
import statistics
import subprocess
import sys
import time

work = Path(sys.argv[1])
programs = {label: work / label for label in ('prior', 'candidate')}
setup = b'CREATE TABLE samples (id BIGINT PRIMARY KEY);\nINSERT INTO samples VALUES (1), (2);\n'
query = b'SELECT COUNT(*), SUM(id) FROM samples;'
expected = b'2\t3\n'
limit = 2 ** 20
cases = {
    'quit': (b'.quit\n', b'', b'', 0),
    'short_sql': (setup + query + b'\n.quit\n', expected, b'', 0),
    '4095_lf': (setup + query.ljust(4095) + b'\n', expected, b'', 0),
    '4096_crlf': (setup + query.ljust(4096) + b'\r\n', expected, b'', 0),
    'limit_crlf': (setup + query.ljust(limit) + b'\r\n', expected, b'', 0),
    'over_limit_then_query': (setup + query.ljust(limit + 1) + b'\n' + query + b'\n',
                              expected, b'input line exceeds 1 MiB limit\n', 1),
}


def run_once(program, source, output_expected, error_expected, status_expected):
    with source.open('rb') as child_input:
        start = time.perf_counter_ns()
        with subprocess.Popen([program], stdin=child_input, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE) as child:
            output = child.stdout.read()
            error = child.stderr.read()
            _, status, usage = os.wait4(child.pid, 0)
            child.returncode = os.waitstatus_to_exitcode(status)
        duration_ns = time.perf_counter_ns() - start
    if (output, error, child.returncode) != (output_expected, error_expected, status_expected):
        raise RuntimeError(f'{program} {source}: {output!r}, {error!r}, {child.returncode!r}')
    return duration_ns, usage.ru_maxrss


pair_count = 30
with (work / 'cli-observations.jsonl').open('w') as raw:
    for case, (content, output, error, status) in cases.items():
        source = work / f'{case}.sql'
        source.write_bytes(content)
        samples = {label: [] for label in programs}
        for program in programs.values():
            run_once(program, source, output, error, status)
        for pair in range(pair_count):
            order = tuple(programs) if pair % 2 == 0 else tuple(reversed(programs))
            for label in order:
                time_ns, max_rss_bytes = run_once(programs[label], source, output, error, status)
                samples[label].append((time_ns, max_rss_bytes))
                raw.write(json.dumps({'case': case, 'pair': pair, 'variant': label,
                                      'elapsed_ns': time_ns, 'peak_rss_bytes': max_rss_bytes}) + '\n')
        print(case, {label: {'median_us': round(statistics.median(x[0] for x in values) / 1000, 3),
                             'median_rss_kib': statistics.median(x[1] for x in values) / 1024}
                     for label, values in samples.items()})
