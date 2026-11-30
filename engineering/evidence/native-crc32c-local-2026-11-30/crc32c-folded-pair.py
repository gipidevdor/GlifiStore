import csv
import subprocess
import sys

writer = csv.writer(sys.stdout, lineterminator='\n')
writer.writerow(['pair', 'variant', 'case', 'size_bytes', 'offset', 'calls', 'elapsed_ns', 'crc32c'])
for pair in range(1, 12):
    order = ['baseline', 'final'] if pair % 2 else ['final', 'baseline']
    observed = {}
    for variant in order:
        records = list(csv.reader(subprocess.check_output([f'./{variant}'], text=True).splitlines()))
        assert len(records) == 64
        observed[variant] = {tuple(r[:3]): (r[3], r[5]) for r in records}
        for row in records:
            writer.writerow([pair, variant, *row])
    assert observed['baseline'] == observed['final']
