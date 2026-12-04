# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare identical verified order windows on prior and candidate native builds."""

import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
from statistics import median
import subprocess


CASES = (
    (32, "literal"),
    (1_000, "literal"),
    (100_000, "literal"),
    (100_000, "half"),
    (100_000, "sparse"),
    (100_000, "direct"),
    (100_000, "fallback"),
)
PEAK_RSS = re.compile(r"^\s*(\d+)\s+maximum resident set size\s*$", re.MULTILINE)


def observe(binary, rows, mode, pair, label, order):
    command = ["/usr/bin/time", "-l", str(binary), str(rows), mode]
    process = subprocess.run(command, capture_output=True, check=True, text=True, timeout=30)
    actual_rows, actual_mode, count, elapsed, digest, witness = process.stdout.strip().split(",")
    rss = PEAK_RSS.findall(process.stderr)
    if (int(actual_rows), actual_mode) != (rows, mode) or witness != "qualified" or len(rss) != 1:
        raise RuntimeError(f"ineligible order sample: {process.stdout!r}, {process.stderr!r}")
    if min(int(count), int(elapsed), int(rss[0])) <= 0:
        raise RuntimeError(f"invalid order sample values: {process.stdout!r}")
    return {
        "rows": rows,
        "mode": mode,
        "pair": pair,
        "label": label,
        "order": order,
        "query_count": int(count),
        "elapsed_ns": int(elapsed),
        "exact_digest": int(digest),
        "peak_rss_bytes": int(rss[0]),
        "qualified": True,
    }


def describe(values):
    return {"minimum": min(values), "median": median(values), "maximum": max(values)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 10, 2), default=9)
    args = parser.parse_args()
    binaries = {"baseline": args.baseline.resolve(), "candidate": args.candidate.resolve()}
    args.output.mkdir()
    summary = {}
    with (args.output / "raw.jsonl").open("x") as raw:
        for rows, mode in CASES:
            measures = defaultdict(list)
            for pair in range(1, args.pairs + 1):
                order = tuple(binaries) if pair % 2 else tuple(reversed(binaries))
                observations = [observe(binaries[label], rows, mode, pair, label, order) for label in order]
                left, right = observations
                if (left["exact_digest"], left["query_count"]) != (right["exact_digest"], right["query_count"]):
                    raise RuntimeError(f"order probes disagree: {left!r}, {right!r}")
                for item in observations:
                    measures[item["label"]].append((item["elapsed_ns"] / item["query_count"], item["peak_rss_bytes"]))
                    raw.write(json.dumps(item) + "\n")
            summary[f"{mode}-{rows}"] = {
                label: {
                    "n": len(pairs),
                    "query_ns": describe([latency for latency, _ in pairs]),
                    "peak_rss_bytes": describe([rss for _, rss in pairs]),
                }
                for label, pairs in measures.items()
            }
            summary[f"{mode}-{rows}"]["paired_baseline_over_candidate"] = describe([
                base[0] / candidate[0] for base, candidate in zip(measures["baseline"], measures["candidate"])
            ])
            print(f"{mode}-{rows}: {args.pairs} exact pairs", flush=True)
    (args.output / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")


if __name__ == "__main__":
    main()
