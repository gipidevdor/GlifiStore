#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Render exact sparse submission geometry, actual filesystem counters and maintenance cost."""

import csv
import pathlib
import sys


root = pathlib.Path(sys.argv[1])
with (root / "sparse-release-summary.csv").open(newline="") as source:
    rows = list(csv.DictReader(source))
by_key = {(int(row["rows"]), row["metric"]): row for row in rows}
sizes = sorted({key[0] for key in by_key})
if len(sizes) != 4 or len(by_key) != len(rows) or len(rows) != 40:
    raise ValueError("unexpected physical release summary shape")


def value(size, metric, field="candidate_median", denominator=1):
    return float(by_key[size, metric][field]) / denominator


def mib(size, metric, field="candidate_median"):
    return value(size, metric, field, 2 ** 20)


lines = ["# Explicit physical maintenance after consolidation", "",
         "Three independent alternating pairs per size use the same byte-copied predecessor seed, on an admitted Darwin filesystem. A 30-BIGINT HYBRID table is consolidated and two additional committed catalog generations advance the retained predecessor horizon. The prior arm checkpoints a settled seed. The candidate invokes explicit sparse maintenance including checkpoint, both checked graph walks, the submitted native ranges and the final full barrier. The prior observation controls setup and idle physical space. It performs no equivalent physical-space release.", "",
         "| Live rows | Logical MiB | Prior allocated MiB | Candidate allocated before → after MiB | Actual allocated saving MiB | Submitted pages | Candidate wall ms | Candidate CPU ms | Candidate peak RSS MiB |",
         "| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |"]
for size in sizes:
    logical = mib(size, "logical_extent_bytes")
    before = mib(size, "allocated_before_bytes")
    after = mib(size, "allocated_after_bytes")
    previous = mib(size, "allocated_after_bytes", "prior_median")
    saving = mib(size, "saved_bytes")
    pages = int(value(size, "submitted_pages"))
    elapsed = value(size, "wall_ns", denominator=1_000_000)
    cpu = value(size, "cpu_total_ns", denominator=1_000_000)
    rss = mib(size, "peak_rss_bytes")
    lines.append(f"| {size:,} | {logical:.3f} | {previous:.3f} | {before:.3f} → {after:.3f} | {saving:.3f} | "
                 f"{pages:,} | {elapsed:.3f} | {cpu:.3f} | {rss:.3f} |")

largest = sizes[-1]
low = mib(largest, "saved_bytes", "paired_min_difference")
high = mib(largest, "saved_bytes", "paired_max_difference")
ratio = mib(largest, "saved_bytes") / mib(largest, "allocated_before_bytes")
lines += ["", f"At {largest:,} rows, the median reduction in descriptor-attributed allocated bytes is {ratio:.1%} "
          f"with per-pair saving {low:.3f}–{high:.3f} MiB. The native count includes already sparse addresses on a repeated request. Logical file length and durable allocation authority remain unchanged. Actual retained filesystem snapshots, clones and device allocation can change the physical benefit.", "",
          "The independent population verifies every typed cell and both marker fields in separately reopened processes before and after each trial. The native candidate rejects a retained old snapshot while preserving the old and current exact values. A fresh seed has canonical nonzero images at the submitted coordinates. Both 16-KiB anchors and every unchanged image retain their exact bytes. Every changed whole page reads as zero, the exact changed count equals the submitted count, and the WAL is empty. Within each scale the full seed digest is identical across arms and the final digest is stable per arm. Physical allocation comes from Darwin st_blocks times 512 bytes, independently of the unchanged logical extent. Process counters cover the single maintenance boundary in each fresh process. Peak RSS is that process high water. It excludes the separate setup and exact-check processes.", "",
          "[Raw records](sparse-release-raw.jsonl) · [Paired summary](sparse-release-summary.csv) · [Environment](sparse-release-environment.json) · [Commands](sparse-release-commands.jsonl) · [Build identity](sparse-release-build-identity.json) · [Probe](sparse-release-probe.cpp) · [Reproduction](sparse-release-reproduction.md).", ""]
report = "\n".join(lines)
(root / "sparse-release-results.md").write_text(report)
