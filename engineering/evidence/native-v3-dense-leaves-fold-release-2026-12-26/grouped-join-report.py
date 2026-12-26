#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Render the bounded terminal fold results from the independently replayed analytical controls."""

import argparse
import csv
from pathlib import Path
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    root = args.output.resolve(strict=True)
    runner = Path(__file__).with_name('grouped-join-campaign.py')
    subprocess.run([sys.executable, '-B', str(runner), 'verify', '--output', str(root)], check=True)
    rows = list(csv.DictReader((root / 'grouped-join-summary.csv').read_text().splitlines()))
    intro = '''# Direct terminal grouped JOIN

Four alternating prior/candidate pairs per layout at each of 1,000, 10,000 and
100,000 rows. The native Release analytical workload is unchanged. Every
process verifies its complete analytical result oracle, including each of the
eight direct JOIN groups in every measured call. The other four measured
queries retain their own ordinary result oracles and timing populations.

Each process contributes the median of 20, 8 or 3 query calls respectively.
The paired ratio is the median of candidate/prior within the four paired
processes, with the full observed range supplied separately. The ordinal and
group charges still precede every result demand. The retained representative
and checked SUM proof remove the member coordinate stream for the admitted
terminal shape. Typed source preparation, source scratch and the ordinary
signed matcher remain within their original boundaries.

| Rows | Layout | Calls per process | Prior grouped JOIN (ms) | Candidate (ms) | Paired ratio [min, max] | Prior / candidate process peak RSS (MiB) | Prior / candidate process attributed writes (MiB) |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |'''
    lines = [intro]
    for row in rows:
        if row['metric'] != 'grouped_join_median_ns':
            continue
        cells = {entry['metric']: entry for entry in rows if entry['rows'] == row['rows'] and entry['engine'] == row['engine']}
        def process_values(name):
            return ' / '.join(f'{float(cells[name][arm + "_median"]) / 2**20:.3f}' for arm in ('prior', 'candidate'))
        ratio, lo, hi = (float(row[key]) for key in ('paired_median_candidate_over_prior', 'paired_min', 'paired_max'))
        lines.append(f"| {int(row['rows']):,} | {row['engine']} | {row['operations']} | "
                     f"{float(row['prior_median']) / 1e6:.6f} | {float(row['candidate_median']) / 1e6:.6f} | "
                     f"{ratio:.4f} [{lo:.4f}, {hi:.4f}] | {process_values('process_peak_rss_bytes')} | "
                     f"{process_values('process_disk_write_bytes')} |")
    lines.extend(['', '''Peak RSS, CPU and attributed I/O apply to the complete process, including
setup, the separate consolidation when selected and all five query families.
The grouped JOIN interval begins with the query demand and finishes when its
owned result is returned. The full paired CSV preserves the other query
medians, latency extrema, attributed disk transfers and peak RSS. The original
shape limits, exact work checks and first overflow remain separate obligations.

[Accepted observations](grouped-join-raw.jsonl) · [Paired statistics](grouped-join-summary.csv) · [Exact commands](grouped-join-commands.jsonl) · [Environment and binary identity](grouped-join-environment.json) · [Runner](grouped-join-campaign.py).''', ''])
    (root / 'grouped-join-results.md').write_text('\n'.join(lines))


if __name__ == '__main__':
    main()
