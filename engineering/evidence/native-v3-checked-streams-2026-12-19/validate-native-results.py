#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Independently verify and summarize retained scale and isolated join observations."""

import argparse
import csv
import gzip
import json
from collections import Counter, defaultdict
from functools import lru_cache
from math import isclose
from pathlib import Path
from statistics import median


SCALE_ARMS = (("prior", "delta"), ("candidate", "delta"), ("prior", "consolidated"),
              ("candidate", "consolidated"), ("reference", "reference"))
JOIN_ARMS = (("prior", "alone"), ("candidate", "alone"),
             ("candidate", "after_window"), ("prior", "after_window"))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def reject_duplicate_keys(entries):
    result = {}
    for key, value in entries:
        require(key not in result, f"duplicate JSON key {key}")
        result[key] = value
    return result


def reject_constant(value):
    raise ValueError(f"nonfinite JSON value {value}")


def parse_json(text):
    return json.loads(text, object_pairs_hook=reject_duplicate_keys, parse_constant=reject_constant)


def read_json(path):
    return parse_json(path.read_text())


def raw(path):
    with gzip.open(path, "rt") as stream:
        return [parse_json(line) for line in stream]


def digest(cells):
    result = 0xcbf29ce484222325
    for cell in cells:
        for byte in cell.to_bytes(8, "little", signed=True):
            result ^= byte
            result = (result * 0x100000001b3) % (1 << 64)
    return format(result, "x")


def fixture_row(row, width):
    return (row, row % 997 - 498, row % 8, *(
        (row * (column + 3) + column * 17) % 8191 - 4095 for column in range(3, width)))


@lru_cache(maxsize=8)
def expected(rows, columns):
    ids = range(1, rows + 1)
    values = sum(max(0, row % 997 - 498) for row in ids)
    counts = sorted(Counter(row % 8 for row in ids).items())
    point = rows // 2 + 1
    page = range(max(1, point - 64), min(rows + 1, max(1, point - 64) + 128))
    join = range(max(1, rows // 2), min(rows + 1, max(1, rows // 2) + 16))
    return {
        "count": (1, digest([rows])),
        "filtered_sum": (1, digest([values])),
        "grouped_count": (len(counts), digest(value for group in counts for value in group)),
        "point": (1, digest(fixture_row(point, columns))),
        "wide_page": (len(page), digest(value for row in page for value in fixture_row(row, columns))),
        "equi_join": (len(join), digest(value for row in join for value in (row, row % 997 - 498))),
    }


def positive(value):
    require(type(value) is int and value > 0, f"invalid positive measurement {value}")
    return value


def metric_series(arms, key):
    return [record[key] for record in arms]


def scale_metrics(record):
    metrics = {key: positive(record[key]) for key in ("main_bytes", "allocated_bytes", "peak_rss_bytes")}
    require(record["peak_rss_bytes"] >= positive(record["rss_bytes"]), "invalid RSS peak")
    phases = record["phases"]
    present = {"open", "load", "commit", "rollback", "reopen"}
    if record["engine"] == "consolidated":
        present.add("consolidate")
    if record["engine"] == "reference":
        present.add("checkpoint")
        settings = record["settings"]
        require(all(settings[key] == value for key, value in {
            "journal_mode": "wal", "synchronous": 2, "fullfsync": 1,
            "checkpoint_fullfsync": 1, "wal_autocheckpoint": 0}.items()), "durability differs")
    require(set(phases) == {"open", "load", "commit", "rollback", "reopen", "consolidate", "checkpoint"} and
            {key for key, value in phases.items() if value is not None} == present, "invalid phase set")
    for key in present:
        phase = phases[key]
        positive(phase["ns"])
        require(record["peak_rss_bytes"] >= positive(phase["peak_rss_bytes"]) >= positive(phase["rss_bytes"]),
                f"invalid phase RSS at {key}")
        if key not in ("commit", "checkpoint"):
            metrics[f"{key}_ns"] = phase["ns"]
    metrics["commit_and_checkpoint_ns"] = phases["commit"]["ns"] + (
        phases["checkpoint"]["ns"] if phases["checkpoint"] is not None else 0)
    oracles = expected(record["rows"], record["columns"])
    require(set(record["queries"]) == set(oracles), "query set differs")
    for key, result in record["queries"].items():
        require((result["rows"], result["digest"]) == oracles[key], f"{key} exact oracle differs")
        require(len(result["warm_samples_ns"]) == 5, f"wrong repeated sample count for {key}")
        metrics[f"{key}_first_ns"] = positive(result["first_ns"])
        metrics[f"{key}_repeated_ns"] = median(positive(value) for value in result["warm_samples_ns"])
    return metrics


def read_summary(path, keys):
    with path.open(newline="") as stream:
        table = {}
        for row in csv.DictReader(stream):
            key = tuple(row[name] for name in keys)
            require(key not in table, f"duplicate summary row {key}")
            table[key] = row
        return table


def numeric_row(row, expected_fields):
    for field, value in expected_fields.items():
        actual = row[field]
        require((actual == "" if value is None else isclose(float(actual), value, rel_tol=1e-12)),
                f"summary {field} differs: {actual} vs {value}")


def variation(metric, ratios):
    threshold = 1.01 if metric.endswith("bytes") and "rss" in metric else 1.10
    if "bytes" in metric and "rss" not in metric:
        return "size grew" if all(value > 1 for value in ratios) else ""
    if min(ratios) > threshold:
        return "all pairs slower/larger"
    if median(ratios) > threshold:
        return "median regression, overlap"
    return ""


def scale(directory):
    environment = read_json(directory / "scale-environment.json")
    require(environment.get("finished"), "campaign lacks final attestation")
    shapes = {(rows, columns): pairs for rows, columns, pairs, measure_prior in environment["shapes"]
              if measure_prior}
    require(len(shapes) == len(environment["shapes"]), "unpaired shape")
    records = raw(directory / "scale-raw.jsonl.gz")
    by_pair = defaultdict(dict)
    reference_settings = None
    for record in records:
        arm = (record["arm"], record["engine"])
        shape = (record["rows"], record["columns"])
        pair = record["pair"]
        require(shape in shapes and 1 <= pair <= shapes[shape] and arm in SCALE_ARMS,
                "unadmitted scale observation")
        require(record["status"] == "ok" and record["mode"] == "durable" and
                record["layout"] == "single" and record["shards"] == 1 and
                record["committed_rows"] == record["rows"] and record["wal_bytes"] == 0,
                "scale result or WAL differs")
        rotated = SCALE_ARMS[(pair - 1):] + SCALE_ARMS[:(pair - 1)]
        require(record["position"] == rotated.index(arm), "scale pair order differs")
        group = by_pair[shape, pair]
        require(arm not in group, "duplicate scale arm")
        group[arm] = scale_metrics(record)
        if arm[0] == "reference":
            identity = tuple(record[key] for key in ("sql_version", "sql_source_id", "compile_options", "settings"))
            if reference_settings is None:
                reference_settings = identity
            require(identity == reference_settings, "reference provenance/configuration changed")
    require(len(records) == sum(shapes.values()) * len(SCALE_ARMS), "wrong scale sample count")
    summary = read_summary(directory / "scale-summary.csv", ("engine", "rows", "columns", "metric"))
    print(f"PASS scale: {len(records)} process observations, exact oracles, retired WAL, complete paired rounds")
    for (rows, columns), pairs in shapes.items():
        groups = [by_pair[(rows, columns), pair] for pair in range(1, pairs + 1)]
        require(all(set(group) == set(SCALE_ARMS) for group in groups), "incomplete scale pair")
        control = [group[("reference", "reference")] for group in groups]
        for layout in ("delta", "consolidated"):
            before = [group[("prior", layout)] for group in groups]
            after = [group[("candidate", layout)] for group in groups]
            print(f"\nScale {rows:,} x {columns}, {layout}, {pairs} pairs")
            print("metric,prior,candidate,reference,paired_candidate/prior [min,max],reference/candidate,note")
            for metric in sorted(after[0]):
                base, candidate = metric_series(before, metric), metric_series(after, metric)
                reference = metric_series(control, metric) if metric in control[0] else None
                ratios = [b / a for a, b in zip(base, candidate)]
                external = median(a / b for a, b in zip(reference, candidate)) if reference else None
                row = summary.pop((layout, str(rows), str(columns), metric))
                numeric_row(row, {"pairs": pairs, "prior_median": median(base),
                                  "candidate_median": median(candidate),
                                  "reference_median": median(reference) if reference else None,
                                  "median_candidate_over_prior": median(ratios), "min_candidate_over_prior": min(ratios),
                                  "max_candidate_over_prior": max(ratios), "median_reference_over_candidate": external})
                print(f"{metric},{median(base):g},{median(candidate):g},{median(reference) if reference else ''},"
                      f"{median(ratios):.6g} [{min(ratios):.6g},{max(ratios):.6g}],"
                      f"{external if external else ''},{variation(metric, ratios)}")
    require(not summary, "unexpected scale summary rows")


def join(directory):
    environment = read_json(directory / "join-environment.json")
    require(environment.get("finished"), "join campaign lacks final attestation")
    oracles = expected(environment["rows"], environment["columns"])
    pairs = environment["pairs"]
    layouts = tuple(environment["layouts"])
    records = raw(directory / "join-raw.jsonl.gz")
    require(len(records) == pairs * len(layouts) * len(JOIN_ARMS), "wrong join sample count")
    groups = defaultdict(dict)
    seeds = {layout: read_json(directory / f"{layout}-seed.json") for layout in layouts}
    for layout, seed in seeds.items():
        require(seed["stock"]["engine"] == layout and seed["stock"]["wal_bytes"] == 0, "bad join seed")
        for query, answer in oracles.items():
            observed = seed["stock"]["queries"][query]
            require((observed["rows"], observed["digest"]) == answer, f"bad seed {query} oracle")
        require(all(file["bytes"] == 0 for name, file in seed["files"].items() if name.endswith(".wal")),
                "seed WAL is not empty")
    for record in records:
        layout, pair, arm = record["layout"], record["pair"], (record["arm"], record["mode"])
        require(layout in layouts and 1 <= pair <= pairs and arm in JOIN_ARMS, "wrong join coordinates")
        order = JOIN_ARMS if pair % 2 else JOIN_ARMS[::-1]
        require(record["position"] == order.index(arm) and arm not in groups[layout, pair], "wrong join pair order")
        require(record["files_before"] == record["files_after"] == seeds[layout]["files"], "fixture changed")
        require(record["oracle"] == "stock_cells_exact" and (record["join_rows"], record["join_digest"]) ==
                oracles["equi_join"], "join exact oracle differs")
        window = record["window"]
        if arm[1] == "after_window":
            require((window["rows"], window["digest"]) == oracles["wide_page"], "window oracle differs")
            positive(window["ns"])
        else:
            require(window is None, "unexpected warmup")
        require(record["peak_rss_bytes"] >= positive(record["rss_bytes"]), "invalid join RSS")
        groups[layout, pair][arm] = {key: positive(record[key]) for key in ("join_ns", "open_ns", "rss_bytes", "peak_rss_bytes")}
    summary = read_summary(directory / "join-summary.csv", ("layout", "comparison", "denominator", "numerator", "metric"))
    print(f"\nPASS isolated join: {len(records)} process observations, exact cell oracles and unchanged fixture hashes")
    comparisons = [("arm", ("prior", mode), ("candidate", mode)) for mode in ("alone", "after_window")]
    comparisons += [("preparation", (arm, "alone"), (arm, "after_window")) for arm in ("prior", "candidate")]
    for layout in layouts:
        rounds = [groups[layout, pair] for pair in range(1, pairs + 1)]
        require(all(set(group) == set(JOIN_ARMS) for group in rounds), "incomplete join pair")
        for kind, a, b in comparisons:
            for metric in ("join_ns", "open_ns", "rss_bytes", "peak_rss_bytes"):
                before = [group[a][metric] for group in rounds]
                after = [group[b][metric] for group in rounds]
                ratios = [current / old for old, current in zip(before, after)]
                row = summary.pop((layout, kind, "/".join(a), "/".join(b), metric))
                numeric_row(row, {"pairs": pairs, "denominator_median": median(before),
                                  "numerator_median": median(after), "paired_ratio_median": median(ratios),
                                  "min_ratio": min(ratios), "max_ratio": max(ratios)})
                print(f"{layout},{kind},{'/'.join(a)},{'/'.join(b)},{metric},{median(before):g},{median(after):g},"
                      f"{median(ratios):.6g} [{min(ratios):.6g},{max(ratios):.6g}],{variation(metric, ratios)}")
    require(not summary, "unexpected join summary rows")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scale", type=Path)
    parser.add_argument("--join", type=Path)
    args = parser.parse_args()
    require(args.scale or args.join, "supply at least one result directory")
    if args.scale:
        scale(args.scale)
    if args.join:
        join(args.join)
