#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Matched native mixed-coordinate layouts with an exact reopened row oracle."""

import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

PROFILES = (1_000, 10_000, 100_000)
ARMS = ("prior_delta", "prior_consolidated", "candidate_delta", "candidate_consolidated")
REPEATS = 5


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def sha(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def validate(record, arm, rows):
    layout = arm.split("_", 1)[1]
    require(record["layout"] == layout and record["oracle"] == "all-cells-verified" and
            (record["rows"], record["columns"]) == (rows, 10), "typed coordinate identity differs")
    for field in ("load_ns", "commit_ns", "reopen_ns", "main_before_bytes",
                  "main_after_bytes", "peak_rss_bytes"):
        require(type(record[field]) is int and record[field] > 0, "missing measured phase")
    require(record["main_before_bytes"] <= record["main_after_bytes"] and
            record["consolidate_write_bytes"] >= 0, "invalid typed placement extent")
    if layout == "delta":
        require(record["consolidate_ns"] == 0 and
                record["main_before_bytes"] == record["main_after_bytes"], "delta control changed layout")
    else:
        require(record["consolidate_ns"] > 0, "consolidation boundary missing")
    require(type(record["physical_segment"]) is bool and
            record["physical_segment"] == (arm == "candidate_consolidated"),
            "typed segment admission differs from the declared fixed-coordinate fixture")
    for field in ("count_samples_ns", "range_samples_ns", "point_samples_ns"):
        require(len(record[field]) == 5 and all(type(value) is int and value > 0 for value in record[field]),
                "typed SQL sample population differs")
    return {
        "load_ns": record["load_ns"],
        "commit_ns": record["commit_ns"],
        "consolidate_ns": record["consolidate_ns"],
        "main_before_bytes": record["main_before_bytes"],
        "main_after_bytes": record["main_after_bytes"],
        "consolidate_write_bytes": record["consolidate_write_bytes"],
        "reopen_ns": record["reopen_ns"],
        "peak_rss_bytes": record["peak_rss_bytes"],
        **{f"{kind}_first_ns": record[f"{kind}_samples_ns"][0] for kind in ("count", "range", "point")},
        **{f"{kind}_warm_median_ns": statistics.median(record[f"{kind}_samples_ns"][1:])
           for kind in ("count", "range", "point")},
    }


def render(records):
    output = io.StringIO(newline="")
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(("rows", "columns", "metric", *ARMS,
                     "candidate_delta_over_prior_paired",
                     "candidate_consolidated_over_prior_paired"))
    for rows in PROFILES:
        normalized = {arm: [] for arm in ARMS}
        for repeat in range(REPEATS):
            for arm in ARMS:
                normalized[arm].append(validate(records[(rows, repeat, arm)], arm, rows))
        for name in normalized[ARMS[0]][0]:
            medians = [statistics.median(record[name] for record in normalized[arm]) for arm in ARMS]
            ratios = []
            for layout in ("delta", "consolidated"):
                pairs = [(after[name], before[name]) for after, before in
                         zip(normalized["candidate_" + layout], normalized["prior_" + layout])]
                ratios.append(statistics.median(after / before for after, before in pairs)
                              if all(before != 0 for _, before in pairs) else "")
            writer.writerow((rows, 10, name, *medians, *ratios))
    require(len(records) == len(PROFILES) * REPEATS * len(ARMS), "extra typed observations")
    return output.getvalue()


def read_records(directory):
    records = {}
    for line in (directory / "typed-raw.jsonl").read_text(encoding="utf-8").splitlines():
        row = json.loads(line)
        key = (row["rows"], row["repeat"], row["arm"])
        require(key not in records, "duplicate typed observation")
        records[key] = row["record"]
    return records


def verify(directory):
    records = read_records(directory)
    require(render(records) == (directory / "typed-summary.csv").read_text(encoding="utf-8"),
            "typed summary differs from independent recomputation")
    print(f"{len(records)} mixed-coordinate catalog observations independently validated")


def run(args):
    args.output.mkdir()
    binaries = {"prior": args.prior, "candidate": args.candidate}
    identity = {name: {"path": str(binary), "sha256": sha(binary),
                       "arch": subprocess.check_output(["lipo", "-archs", str(binary)], text=True).strip()}
                for name, binary in binaries.items()}
    require(all(item["arch"] == "arm64" for item in identity.values()), "non-native probe")
    source = Path(__file__).with_name("typed_segment_probe.cpp")
    source_hash = sha(source)
    runner_hash = sha(Path(__file__))
    (args.output / "typed-environment.json").write_text(json.dumps({
        "binaries": identity, "profiles": PROFILES, "repeats": REPEATS,
        "probe_sha256": source_hash, "runner_sha256": runner_hash,
    }, indent=2) + "\n", encoding="utf-8")
    records = {}
    with (args.output / "typed-raw.jsonl").open("w", encoding="utf-8") as raw, \
            (args.output / "typed-commands.jsonl").open("w", encoding="utf-8") as commands:
        for rows in PROFILES:
            for repeat in range(REPEATS):
                rotation = repeat % len(ARMS)
                for arm in ARMS[rotation:] + ARMS[:rotation]:
                    name, layout = arm.split("_", 1)
                    with tempfile.TemporaryDirectory(prefix="typed-segment-probe-", dir=args.scratch) as root:
                        command = [str(binaries[name]), layout, str(rows), str(Path(root) / "db")]
                        print(json.dumps(command), file=commands, flush=True)
                        result = subprocess.run(command, capture_output=True, text=True, timeout=300, check=True)
                        require(not result.stderr.strip(), "unexpected typed probe diagnostic")
                        record = json.loads(result.stdout)
                        validate(record, arm, rows)
                        records[(rows, repeat, arm)] = record
                        print(json.dumps({"rows": rows, "repeat": repeat, "arm": arm, "record": record}),
                              file=raw, flush=True)
                        print(f"{rows} typed rows, pair {repeat + 1}, {arm}", flush=True)
    require(all(sha(binary) == identity[name]["sha256"] for name, binary in binaries.items()) and
            sha(source) == source_hash and sha(Path(__file__)) == runner_hash, "measured identity changed")
    (args.output / "typed-summary.csv").write_text(render(records), encoding="utf-8")
    verify(args.output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    measure = commands.add_parser("run")
    for name in ("prior", "candidate", "scratch", "output"):
        measure.add_argument("--" + name, type=Path, required=True)
    check = commands.add_parser("verify")
    check.add_argument("directory", type=Path)
    args = parser.parse_args()
    if args.action == "run":
        run(args)
    else:
        verify(args.directory)


if __name__ == "__main__":
    main()
