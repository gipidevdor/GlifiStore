import json
from pathlib import Path
import re
import statistics
import subprocess
import sys

root = Path(sys.argv[1])
output = Path(sys.argv[2])
scratch = root / 'data'
vector_control = len(sys.argv) > 3 and sys.argv[3] == '--vector-control'
fixtures = ((100000, 'file'), (100000, 'memory')) if vector_control else (
    (50000, 'file'), (50000, 'memory'), (100000, 'file'), (100000, 'memory'))
control, candidate = ('scalar', 'vector') if vector_control else ('baseline', 'packed')
prefix = 'vector-control-' if vector_control else ''
peak = re.compile(r'^\s*(\d+)\s+maximum resident set size\s*$', re.MULTILINE)
summary = []
with (output / (prefix + 'paired-rss.jsonl')).open('w') as stream:
    for size, mode in fixtures:
        samples = {control: [], candidate: []}
        for i in range(9):
            order = (control, candidate) if i % 2 == 0 else (candidate, control)
            for name in order:
                arguments = ['--mode', mode, '--rows', str(size), '--samples', '1']
                if mode == 'file':
                    arguments += ['--directory', str(scratch)]
                observed = subprocess.run(['/usr/bin/time', '-l', str(root / name), 'glifistore',
                                           *arguments], capture_output=True, check=True, text=True)
                matches = peak.findall(observed.stderr)
                assert len(matches) == 1 and int(matches[0]) > 0, observed.stderr
                sample = json.loads(observed.stdout)
                assert sample['verified'] and sample['backend'] == 'glifistore'
                assert sample['wal_bytes_after_close'] == 0
                assert not list(scratch.iterdir())
                record = {'build': name, 'rows': size, 'mode': mode, 'pair': i + 1,
                          'peak_rss_bytes': int(matches[0]), 'sample': sample, 'time_l': observed.stderr}
                samples[name].append(record)
                print(json.dumps(record), file=stream)
            baseline = samples[control][-1]['sample']
            packed = samples[candidate][-1]['sample']
            assert packed['main_bytes_after_close'] == baseline['main_bytes_after_close']
        record = {'rows': size, 'mode': mode, 'pairs': len(samples[control])}
        for name, group in samples.items():
            rss = [item['peak_rss_bytes'] for item in group]
            record[name] = {'median_rss_bytes': statistics.median(rss), 'min_rss_bytes': min(rss),
                            'max_rss_bytes': max(rss), 'median_insert_ns': statistics.median(
                                item['sample']['bulk_insert_ns'] for item in group),
                            'median_aggregate_ns': statistics.median(
                                item['sample']['aggregate_ns'] for item in group)}
        summary.append(record)
        print(json.dumps(record), flush=True)
(output / (prefix + 'summary.json')).write_text(json.dumps(summary, indent=2) + '\n')
