#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Render exact accepted reclamation populations and separate operation boundaries."""

import argparse
import csv
import json
from pathlib import Path


NAMES = {"first_metrics": "Cold census", "same_metrics": "After same-table point UPDATE",
         "disjoint_metrics": "After disjoint INSERT", "pinned_control": "Pinned-snapshot rejection"}
UNITS = {"wall_ns": ("ms", 1e-6), "cpu_total_ns": ("ms", 1e-6), "disk_read_bytes": ("MiB", 2**-20),
         "disk_write_bytes": ("MiB", 2**-20), "peak_rss_bytes": ("MiB", 2**-20),
         "pinned_reject_ns": ("µs", 1e-3)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    root = args.output
    raw = [json.loads(line) for line in (root / "dense-reclamation-raw.jsonl").read_text().splitlines()]
    with (root / "dense-reclamation-summary.csv").open(newline="") as source:
        stats = list(csv.DictReader(source))
    sizes = sorted({record["rows"] for record in raw})
    lines = ["# Checked dense row-page reclamation", "",
             f"{len(raw)} accepted native observations at four scales with thirty columns, three alternating paired processes per scale.",
             "Each pair starts as byte-identical copies of the prior checkpointed seed. The first maintenance reclaims unreachable pages from a deleted overflow table. A point UPDATE of the measured table changes one exact cell with an older snapshot pinned. Maintenance must reject while that snapshot remains live, and releasing it permits the second reclamation. A disjoint 1-MiB INSERT follows and creates the third reclamation boundary. Each timed successful maintenance includes its explicit durable checkpoint. UPDATE, pinned read, transaction release and INSERT are outside these intervals. Every cell and the disjoint payload is checked after reopen, and exact final main bytes, extents, reclaimed counts and empty sidecar must match the predecessor for every paired observation.",
             "The pinned control measures the rejected operation alone. Attributed I/O and peak process RSS retain native counter scope; RSS accumulates earlier process work. The native reader-count witness is separate instrumented evidence. The two arms use identical single-writer group-disabled preferences. The comparison reference is the exact prior engine, since the current operation has its own page-credit and snapshot contract.", "",
             "| Rows | Cold prior (ms) | Cold candidate (ms) | Same-table prior (ms) | Same-table candidate (ms) | Disjoint prior (ms) | Disjoint candidate (ms) | Reclaimed cold / same / disjoint |",
             "| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |"]
    for size in sizes:
        values = []
        for phase in ("first_metrics", "same_metrics", "disjoint_metrics"):
            record = next(row for row in stats if int(row["rows"]) == size and row["phase"] == phase and row["metric"] == "wall_ns")
            values.extend(f"{float(record[name]) * 1e-6:.3f}" for name in ("prior_median", "candidate_median"))
        reclaimed = next(record for record in raw if record["rows"] == size)
        counts = "/".join(str(reclaimed[name]) for name in ("first_reclaimed", "same_reclaimed", "disjoint_reclaimed"))
        lines.append(f"| {size:,} | {' | '.join(values)} | {counts} |")
    lines.append("")
    for size in sizes:
        lines.extend([f"## {size:,} rows", "", "| Boundary | Metric | Unit | Prior | Candidate | Paired candidate/prior [min, max] |",
                      "| --- | --- | --- | ---: | ---: | ---: |"])
        for record in stats:
            if int(record["rows"]) != size:
                continue
            unit, scale = UNITS[record["metric"]]
            prior, candidate = [float(record[name]) * scale for name in ("prior_median", "candidate_median")]
            ratios = [record[name] for name in ("median_candidate_over_prior", "min_candidate_over_prior", "max_candidate_over_prior")]
            ratio = f"{float(ratios[0]):.3f} [{float(ratios[1]):.3f}, {float(ratios[2]):.3f}]" if ratios[0] else "—"
            lines.append(f"| {NAMES[record['phase']]} | {record['metric']} | {unit} | {prior:.3f} | {candidate:.3f} | {ratio} |")
        lines.append("")
    lines.extend(["[Accepted raw observations](dense-reclamation-raw.jsonl) · [Paired statistics](dense-reclamation-summary.csv) · [Commands](dense-reclamation-commands.jsonl) · [Environment](dense-reclamation-environment.json).", ""])
    (root / "dense-reclamation-results.md").write_text("\n".join(lines))


if __name__ == "__main__":
    main()
