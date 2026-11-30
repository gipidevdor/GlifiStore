import csv
from pathlib import Path
from statistics import median
import subprocess
import sys

scratch = Path(sys.argv[1]).resolve()
shapes = ['empty', 'row_and_base', 'wide_schema']
results = []
for pair in range(8):
    routes = ['reference', 'selected'] if pair % 2 == 0 else ['selected', 'reference']
    for shape in shapes[pair % 3:] + shapes[:pair % 3]:
        samples = {}
        for route in routes:
            text = subprocess.check_output([scratch / f'probe-{route}', shape], text=True)
            observed_shape, count, elapsed = text.strip().split(',')
            assert observed_shape == shape and int(count) > 0 and int(elapsed) > 0
            samples[route] = (int(count), int(elapsed))
        assert samples['reference'][0] == samples['selected'][0]
        results.append((pair + 1, shape, routes[0], samples['reference'][0],
                        samples['reference'][1], samples['selected'][1]))
with (scratch / 'no-op-consolidation-paired.csv').open('w', newline='') as stream:
    out = csv.writer(stream, lineterminator='\n')
    out.writerow(['pair', 'shape', 'first', 'operations', 'reference_ns', 'selected_ns'])
    out.writerows(results)
for shape in shapes:
    rows = [row for row in results if row[1] == shape]
    reference_ns = median(reference / count for _, _, _, count, reference, selected in rows)
    selected_ns = median(selected / count for _, _, _, count, reference, selected in rows)
    speedup = median(reference / selected for _, _, _, count, reference, selected in rows)
    print(f'{shape}: {reference_ns:.3f} -> {selected_ns:.3f} ns/op; {speedup:.3f}x median paired')
