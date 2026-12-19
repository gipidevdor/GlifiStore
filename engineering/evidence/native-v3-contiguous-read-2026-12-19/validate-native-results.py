#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Independently verify and summarize retained scale and isolated native controls."""

import argparse
import csv
import gzip
import hashlib
import json
import re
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


def control_summary(summary, key, pairs, before, after):
    ratios = [current / old for old, current in zip(before, after)]
    numeric_row(summary.pop(key), {"pairs": pairs, "denominator_median": median(before),
                                   "numerator_median": median(after), "paired_ratio_median": median(ratios),
                                   "min_ratio": min(ratios), "max_ratio": max(ratios)})
    print(f"{','.join(key)},{median(before):g},{median(after):g},"
          f"{median(ratios):.6g} [{min(ratios):.6g},{max(ratios):.6g}],{variation(key[-1], ratios)}")


def window(directory):
    environment = read_json(directory / "window-environment.json")
    require(environment.get("finished"), "window campaign lacks final attestation")
    rows, columns = environment["rows"], environment["columns"]
    require((rows, columns) == (100_000, 30), "window fixture dimensions differ")
    oracles = expected(rows, columns)
    pairs = environment["pairs"]
    layouts = tuple(environment["layouts"])
    require(pairs in (3, 5) and layouts == ("delta", "consolidated"), "window pair profile differs")
    arms = ("prior", "candidate")
    metrics = ("live_ns", "reopen_window_ns", "reopen_ns", "commit_ns", "live_rss_bytes", "live_peak_rss_bytes",
               "reopen_rss_bytes", "reopen_peak_rss_bytes", "main_bytes")
    schema = environment.get("window_schema", 1)
    require(schema in (1, 2), "unrecognized window record schema")
    comparison_series = [("owner", "live", "reopened", "first_window_ns", "live_ns", "reopen_window_ns")]
    memory_boundaries = ["live", "reopen"]
    oracle_marker = "stock_cells_order_error_and_file_bytes_exact"
    if schema == 2:
        start, end = rows // 4 + 1, rows // 4 + 129
        require(environment["second_interval"] == [start, end] and end <= rows // 2 + 1 - 64,
                "the independent interval is out of bounds or overlaps the first window")
        second_oracle = (end - start, digest(value for row in range(start, end) for value in fixture_row(row, columns)))
        metrics += ("reopen_second_window_ns", "reopen_second_rss_bytes", "reopen_second_peak_rss_bytes",
                    "live_count_ns", "live_count_rss_bytes", "live_count_peak_rss_bytes", "cold_count_open_ns",
                    "cold_count_ns", "cold_count_rss_bytes", "cold_count_peak_rss_bytes")
        memory_boundaries += ["reopen_second", "live_count", "cold_count"]
        comparison_series += [("interval", "reopened_first", "reopened_second", "window_ns",
                               "reopen_window_ns", "reopen_second_window_ns"),
                              ("owner", "live_after_window", "reopened_first", "count_ns",
                               "live_count_ns", "cold_count_ns")]
        oracle_marker = "stock_two_intervals_count_order_error_file_bytes_exact"
    records = raw(directory / "window-raw.jsonl.gz")
    require(len(records) == pairs * len(layouts) * len(arms), "wrong window sample count")
    groups = defaultdict(dict)
    for record in records:
        layout, pair, arm = record["layout"], record["pair"], record["arm"]
        require(layout in layouts and 1 <= pair <= pairs and arm in arms, "wrong window coordinates")
        order = arms if pair % 2 else arms[::-1]
        require(record["position"] == order.index(arm) and arm not in groups[layout, pair], "wrong window order")
        require(record["engine"] == layout and record["oracle"] == oracle_marker and
                (record["rows"], record["digest"]) == oracles["wide_page"], "window exact oracle differs")
        if schema == 2:
            require((record["second_start"], record["second_end"]) == (start, end) and
                    (record["second_rows"], record["second_digest"]) == second_oracle,
                    "second window exact bounds or cell oracle differs")
            for boundary in ("live_count", "cold_count"):
                require((record[boundary + "_rows"], record[boundary + "_digest"]) == oracles["count"],
                        f"{boundary} exact count oracle differs")
        require(re.fullmatch(r"[0-9a-f]{64}", record["main_sha256"]) and
                record["wal_sha256"] == hashlib.sha256(b"").hexdigest(), "window fingerprint differs")
        for boundary in memory_boundaries:
            require(record[boundary + "_peak_rss_bytes"] >= record[boundary + "_rss_bytes"],
                    f"invalid {boundary} peak RSS")
        values = {key: positive(record[key]) for key in metrics}
        if layout == "consolidated":
            values["consolidation_ns"] = positive(record["consolidation_ns"])
        else:
            require(record["consolidation_ns"] == 0, "unexpected delta consolidation")
        groups[layout, pair][arm] = values
    keys = ("layout", "comparison", "denominator", "numerator", "metric")
    summary = read_summary(directory / "window-summary.csv", keys)
    oracle_description = "exact cell and count oracles" if schema == 2 else "exact cell oracle"
    print(f"\nPASS isolated window: {len(records)} process observations, {oracle_description}, empty WAL fingerprints")
    for layout in layouts:
        rounds = [groups[layout, pair] for pair in range(1, pairs + 1)]
        require(all(set(group) == set(arms) for group in rounds), "incomplete window pair")
        for metric in rounds[0]["prior"]:
            control_summary(summary, (layout, "arm", "prior", "candidate", metric), pairs,
                            [group["prior"][metric] for group in rounds],
                            [group["candidate"][metric] for group in rounds])
        for arm in arms:
            for comparison, denominator, numerator, metric, before_key, after_key in comparison_series:
                control_summary(summary, (layout, comparison, arm + "/" + denominator, arm + "/" + numerator, metric), pairs,
                                [group[arm][before_key] for group in rounds],
                                [group[arm][after_key] for group in rounds])
    require(not summary, "unexpected window summary rows")


def warm(directory):
    environment = read_json(directory / "warm-environment.json")
    require(environment.get("finished"), "warm campaign lacks final attestation")
    rows, widths, pairs = environment["rows"], tuple(environment["columns"]), environment["pairs"]
    layouts = tuple(environment["layouts"])
    profiles = tuple(tuple(profile) for profile in environment["profiles"])
    stock_only = (("prior", "stock"), ("candidate", "stock"))
    require(rows == 10_000 and widths and len(widths) == len(set(widths)) and set(widths) <= {3, 30} and
            pairs in (3, 5) and layouts == ("delta", "consolidated") and
            profiles in (stock_only, stock_only + (("candidate", "point_first"), ("prior", "point_first"))) and
            environment["stock_calls"] == 6 and environment["steady_calls"] == 31,
            "warm control profile differs")
    oracles = {columns: expected(rows, columns) for columns in widths}
    records = raw(directory / "warm-raw.jsonl.gz")
    require(len(records) == pairs * len(layouts) * len(profiles) * len(widths), "wrong warm process observation count")
    groups = defaultdict(dict)
    for record in records:
        columns, layout, pair, profile = record["columns"], record["layout"], record["pair"], (record["arm"], record["mode"])
        require(columns in widths and layout in layouts and 1 <= pair <= pairs and profile in profiles, "wrong warm coordinates")
        order = profiles if pair % 2 else profiles[::-1]
        require(record["position"] == order.index(profile) and profile not in groups[columns, layout, pair], "wrong warm order")
        require(record["oracle"] == "all_warm_cells_order_and_file_bytes_exact" and record["engine"] == layout and
                (record["rows"], record["columns"]) == (rows, columns), "wrong warm fixture or oracle")
        stock_queries = {"count", "point", "filtered_sum", "grouped_count"} if profile[1] == "stock" else {"count", "point"}
        require(set(record["stock"]) == stock_queries and set(record["steady"]) == {"count", "point"},
                "warm preparation differs")
        for boundary, count in (("stock", 6), ("steady", 31)):
            for query, items in record[boundary].items():
                require(len(items) == count, "warm call count differs")
                for sample in items:
                    require((sample["rows"], sample["digest"]) == oracles[columns][query], "warm exact call oracle differs")
                    positive(sample["ns"])
        require(re.fullmatch(r"[0-9a-f]{64}", record["main_sha256"]) and
                record["wal_sha256"] == hashlib.sha256(b"").hexdigest(), "warm fingerprint differs")
        metrics = {name: positive(record[name]) for name in ("rss_bytes", "peak_rss_bytes", "main_bytes")}
        require(metrics["peak_rss_bytes"] >= metrics["rss_bytes"], "invalid warm RSS peak")
        for query in ("count", "point"):
            stock = [sample["ns"] for sample in record["stock"][query]]
            steady = sorted(sample["ns"] for sample in record["steady"][query])
            metrics[f"{query}_first_ns"] = stock[0]
            metrics[f"{query}_stock_warm_ns"] = median(stock[1:])
            for ordinal in range(1, 6):
                metrics[f"{query}_stock_warm_{ordinal}_ns"] = stock[ordinal]
            metrics[f"{query}_steady_median_ns"] = steady[15]
            metrics[f"{query}_steady_p90_ns"] = steady[27]
            metrics[f"{query}_steady_min_ns"] = steady[0]
            metrics[f"{query}_steady_max_ns"] = steady[-1]
        groups[columns, layout, pair][profile] = metrics
    keys = ("rows", "columns", "layout", "mode", "metric")
    summary = read_summary(directory / "warm-summary.csv", keys)
    print(f"\nPASS isolated warm queries: {len(records)} process observations, exact per-call oracles and empty WAL fingerprints")
    for columns in widths:
        for layout in layouts:
            rounds = [groups[columns, layout, pair] for pair in range(1, pairs + 1)]
            require(all(set(group) == set(profiles) for group in rounds), "incomplete warm pair")
            for mode in dict.fromkeys(profile[1] for profile in profiles):
                for metric in rounds[0]["prior", mode]:
                    before = [group["prior", mode][metric] for group in rounds]
                    after = [group["candidate", mode][metric] for group in rounds]
                    ratios = [b / a for a, b in zip(before, after)]
                    key = str(rows), str(columns), layout, mode, metric
                    numeric_row(summary.pop(key), {"pairs": pairs, "prior_median": median(before),
                                                   "candidate_median": median(after), "paired_ratio_median": median(ratios),
                                                   "min_ratio": min(ratios), "max_ratio": max(ratios)})
                    print(f"{','.join(key)},{median(before):g},{median(after):g},"
                          f"{median(ratios):.6g} [{min(ratios):.6g},{max(ratios):.6g}],{variation(metric, ratios)}")
    require(not summary, "unexpected warm summary rows")


def boundary(directory):
    environment = read_json(directory / "admission-boundary-environment.json")
    require(environment.get("finished"), "boundary campaign lacks final attestation")
    sizes, widths, pairs = tuple(environment["rows"]), tuple(environment["columns"]), environment["pairs"]
    layouts = tuple(environment["layouts"])
    arms = ("prior", "candidate")
    require(sizes and all(type(value) is int for value in sizes) and len(sizes) == len(set(sizes)) and
            set(sizes) <= {256, 512} and widths and all(type(value) is int for value in widths) and
            len(widths) == len(set(widths)) and set(widths) <= {3, 30} and
            pairs in (3, 5) and layouts == ("delta", "consolidated") and
            set(environment["arms"]) == set(arms), "boundary control profile differs")
    intervals = {rows: (rows // 2 + 1 - rows // 8, rows // 2 + 1 + rows // 8) for rows in sizes}
    require(environment["intervals"] == {str(rows): list(bounds) for rows, bounds in intervals.items()},
            "boundary interval coordinates differ")
    for arm in arms:
        attested = environment["arms"][arm]
        manifests = list(directory.glob(f"*{arm}-source-sha256.txt"))
        require(len(manifests) == 1 and
                hashlib.sha256(manifests[0].read_bytes()).hexdigest() == attested["source_manifest_sha256"],
                f"boundary {arm} source manifest differs from attestation")
    old, new = (environment["arms"][arm] for arm in arms)
    require(old["revision"] == new["revision"] and old["release"] == new["release"],
            "boundary Release settings or baseline revisions differ")

    oracles = {(rows, columns): (rows // 4, digest(cell for row in range(*intervals[rows])
                                                    for cell in fixture_row(row, columns)))
               for rows in sizes for columns in widths}
    sequence = [(rows, columns, layout, pair, position, arm)
                for rows in sizes for columns in widths for layout in layouts for pair in range(1, pairs + 1)
                for position, arm in enumerate(arms if pair % 2 else arms[::-1])]
    records = raw(directory / "admission-boundary-raw.jsonl.gz")
    require(len(records) == len(sequence), "wrong boundary process observation count")
    groups = defaultdict(dict)
    for record, (rows, columns, layout, pair, position, arm) in zip(records, sequence):
        require(all(type(record[name]) is int for name in ("source_rows", "columns", "selected_rows", "lower", "upper", "pair", "position")) and
                (record["source_rows"], record["columns"], record["layout"], record["pair"], record["position"],
                 record["arm"]) == (rows, columns, layout, pair, position, arm), "wrong boundary pair order")
        require(record["engine"] == layout and record["oracle"] == "stock_admission_boundary_cells_order_file_bytes_exact" and
                (record["lower"], record["upper"]) == intervals[rows] and
                (record["selected_rows"], record["digest"]) == oracles[rows, columns], "boundary exact cell oracle differs")
        require(re.fullmatch(r"[0-9a-f]{64}", record["main_sha256"]) and
                record["wal_sha256"] == hashlib.sha256(b"").hexdigest(), "boundary fingerprint differs")
        metrics = {name: positive(record[name]) for name in ("live_ns", "commit_ns", "rss_bytes", "peak_rss_bytes", "main_bytes")}
        require(metrics["peak_rss_bytes"] >= metrics["rss_bytes"], "invalid boundary RSS peak")
        if layout == "consolidated":
            metrics["consolidation_ns"] = positive(record["consolidation_ns"])
        else:
            require(record["consolidation_ns"] == 0, "unexpected boundary delta consolidation")
        require(arm not in groups[rows, columns, layout, pair], "duplicate boundary observation")
        groups[rows, columns, layout, pair][arm] = metrics

    keys = ("rows", "columns", "selected_rows", "layout", "metric")
    summary = read_summary(directory / "admission-boundary-summary.csv", keys)
    print(f"\nPASS isolated admission boundary: {len(records)} process observations, exact cell oracles and empty WAL fingerprints")
    for rows in sizes:
        for columns in widths:
            for layout in layouts:
                rounds = [groups[rows, columns, layout, pair] for pair in range(1, pairs + 1)]
                require(all(set(group) == set(arms) for group in rounds), "incomplete boundary pair")
                for metric in rounds[0]["prior"]:
                    before, after = ([group[arm][metric] for group in rounds] for arm in arms)
                    ratios = [b / a for a, b in zip(before, after)]
                    key = str(rows), str(columns), str(rows // 4), layout, metric
                    numeric_row(summary.pop(key), {"pairs": pairs, "prior_median": median(before),
                                                   "candidate_median": median(after), "paired_ratio_median": median(ratios),
                                                   "min_ratio": min(ratios), "max_ratio": max(ratios)})
                    print(f"{','.join(key)},{median(before):g},{median(after):g},"
                          f"{median(ratios):.6g} [{min(ratios):.6g},{max(ratios):.6g}],{variation(metric, ratios)}")
    require(not summary, "unexpected boundary summary rows")


def checkpoint(directory):
    environment = read_json(directory / "checkpoint-environment.json")
    require(environment.get("finished"), "checkpoint campaign lacks final attestation")
    oracles = expected(environment["rows"], environment["columns"])
    pairs = environment["pairs"]
    layouts = tuple(environment["layouts"])
    profiles = (("prior", "without_extent"), ("candidate", "without_extent"),
                ("candidate", "with_extent"), ("prior", "with_extent"))
    records = raw(directory / "checkpoint-raw.jsonl.gz")
    require(len(records) == pairs * len(layouts) * len(profiles), "wrong checkpoint sample count")
    seeds = {layout: read_json(directory / f"{layout}-seed.json") for layout in layouts}
    for layout, seed in seeds.items():
        require(seed["stock"]["engine"] == layout and seed["stock"]["wal_bytes"] == 0, "bad checkpoint seed")
        for query, answer in oracles.items():
            observed = seed["stock"]["queries"][query]
            require((observed["rows"], observed["digest"]) == answer, f"bad checkpoint seed {query} oracle")
        require(all(file["bytes"] == 0 for name, file in seed["files"].items() if name.endswith(".wal")),
                "checkpoint seed WAL is not empty")
    groups = defaultdict(dict)
    for record in records:
        layout, pair, arm = record["layout"], record["pair"], (record["arm"], record["mode"])
        require(layout in layouts and 1 <= pair <= pairs and arm in profiles, "wrong checkpoint coordinates")
        order = profiles if pair % 2 else profiles[::-1]
        require(record["position"] == order.index(arm) and arm not in groups[layout, pair], "wrong checkpoint order")
        require(record["files_before"] == record["files_after"] == seeds[layout]["files"], "checkpoint seed changed")
        require(record["oracle"] == "stock_point_checkpoint_rollback_exact" and
                record["point_digest"] == oracles["point"][1], "checkpoint point oracle differs")
        if arm[1] == "with_extent":
            positive(record["accounting_ns"])
        else:
            require(record["accounting_ns"] == 0, "unexpected checkpoint accounting")
        samples = record["rollback_warm_samples_ns"]
        require(len(samples) == 3 and record["rollback_warm_ns"] == median(positive(sample) for sample in samples),
                "checkpoint warm sample summary differs")
        groups[layout, pair][arm] = {key: positive(record[key]) for key in
                                     ("rollback_first_ns", "rollback_warm_ns", "peak_rss_bytes")}
    keys = ("layout", "comparison", "denominator", "numerator", "metric")
    summary = read_summary(directory / "checkpoint-summary.csv", keys)
    print(f"\nPASS checkpoint: {len(records)} process observations, exact point oracle and unchanged seed hashes")
    comparisons = [("arm", ("prior", mode), ("candidate", mode)) for mode in ("without_extent", "with_extent")]
    comparisons += [("preparation", (arm, "without_extent"), (arm, "with_extent")) for arm in ("prior", "candidate")]
    for layout in layouts:
        rounds = [groups[layout, pair] for pair in range(1, pairs + 1)]
        require(all(set(group) == set(profiles) for group in rounds), "incomplete checkpoint pair")
        for kind, a, b in comparisons:
            for metric in ("rollback_first_ns", "rollback_warm_ns", "peak_rss_bytes"):
                control_summary(summary, (layout, kind, "/".join(a), "/".join(b), metric), pairs,
                                [group[a][metric] for group in rounds], [group[b][metric] for group in rounds])
    require(not summary, "unexpected checkpoint summary rows")


def planner(directory):
    environment = read_json(directory / "planner-environment.json")
    require(environment.get("finished"), "planner campaign lacks final attestation")
    shapes = dict(environment["cases"])
    columns = environment["columns"]
    arms = ("prior", "candidate")
    phases = ("staging", "plan", "publish")
    metrics = tuple(f"{phase}_{quantity}" for phase in phases for quantity in ("ns", "rss_bytes", "peak_rss_bytes"))
    metrics += ("commit_ns", "page_count", "main_bytes")
    records = raw(directory / "planner-raw.jsonl.gz")
    require(len(records) == sum(shapes.values()) * len(arms), "wrong planner sample count")
    groups, fingerprints = defaultdict(dict), {}
    for record in records:
        rows, pair, arm = record["rows"], record["pair"], record["arm"]
        require(rows in shapes and 1 <= pair <= shapes[rows] and record["cols"] == columns and arm in arms,
                "unadmitted planner observation")
        order = arms if pair % 2 else arms[::-1]
        require(record["position"] == order.index(arm) and arm not in groups[rows, pair], "wrong planner pair order")
        require(record["oracle"] == "all_cells_and_three_keys_exact" and
                record["commit_ns"] == record["plan_ns"] + record["publish_ns"], "planner oracle/phase sum differs")
        identity = tuple(record[key] for key in ("main_bytes", "page_count", "main_sha256", "wal_sha256"))
        require(re.fullmatch(r"[0-9a-f]{64}", identity[2]) and identity[3] == hashlib.sha256(b"").hexdigest(),
                "invalid planner fingerprint")
        require(fingerprints.setdefault(rows, identity) == identity, "planner committed bytes differ")
        prior_peak = 0
        for phase in phases:
            peak = record[f"{phase}_peak_rss_bytes"]
            require(peak >= prior_peak and peak >= record[f"{phase}_rss_bytes"], "planner RSS peak differs")
            prior_peak = peak
        groups[rows, pair][arm] = {key: positive(record[key]) for key in metrics}
    summary = read_summary(directory / "planner-summary.csv", ("rows", "columns", "metric"))
    print(f"\nPASS private planner: {len(records)} process observations, exact common durable file SHA-256 per shape")
    for rows, pairs in shapes.items():
        rounds = [groups[rows, pair] for pair in range(1, pairs + 1)]
        require(all(set(group) == set(arms) for group in rounds), "incomplete planner pair")
        for metric in metrics:
            before, after = ([group[arm][metric] for group in rounds] for arm in arms)
            ratios = [b / a for a, b in zip(before, after)]
            row = summary.pop((str(rows), str(columns), metric))
            numeric_row(row, {"pairs": pairs, "prior_median": median(before), "candidate_median": median(after),
                              "paired_ratio_median": median(ratios), "min_ratio": min(ratios), "max_ratio": max(ratios)})
            print(f"{rows},{columns},{metric},{median(before):g},{median(after):g},"
                  f"{median(ratios):.6g} [{min(ratios):.6g},{max(ratios):.6g}],{variation(metric, ratios)}")
    require(not summary, "unexpected planner summary rows")


def staged(directory):
    environment = read_json(directory / "staged-environment.json")
    require(environment.get("finished"), "staged campaign lacks final attestation")
    shapes, pairs = tuple(tuple(shape) for shape in environment["shapes"]), environment["pairs"]
    arms = ("prior", "candidate")
    metrics = ("append_ns", "prepare_ns", "append_and_commit_ns", "prepare_and_commit_ns",
               "prepare_peak_rss_bytes", "commit_ns", "commit_peak_rss_bytes", "main_bytes", "allocated_bytes")
    scratch_metrics = ("scratch_logical_bytes", "scratch_allocated_bytes")
    records = raw(directory / "staged-raw.jsonl.gz")
    require(len(records) == len(shapes) * pairs * len(arms), "wrong staged sample count")
    groups = defaultdict(dict)
    for record in records:
        shape = (record["source"], record["carrier"], record["frames"])
        repeat, arm = record["repeat"], record["arm"]
        require(shape in shapes and 1 <= repeat <= pairs and arm in arms, "unadmitted staged observation")
        order = arms if repeat % 2 else arms[::-1]
        require(tuple(record["pair_order"]) == order and arm not in groups[shape, repeat], "wrong staged pair order")
        require(record["oracle"] == "main_exact_reopened" and record["wal_bytes"] == 0 and
                record["main_bytes"] == (shape[2] + 5) * 16384, "staged oracle/file extent differs")
        require(record["prepare_ns"] >= record["append_ns"] and
                record["append_and_commit_ns"] == record["append_ns"] + record["commit_ns"] and
                record["prepare_and_commit_ns"] == record["prepare_ns"] + record["commit_ns"] and
                record["commit_peak_rss_bytes"] >= record["prepare_peak_rss_bytes"], "staged phase boundary differs")
        measured = {metric: positive(record[metric]) for metric in metrics}
        logical, allocated = (record[key] for key in scratch_metrics)
        if shape[0] == "staged":
            require((shape[2] - 1) * 16384 < logical <= shape[2] * 16384 and
                    type(allocated) is int and allocated >= 0 and allocated % 512 == 0, "staged scratch extent differs")
            measured.update(zip(scratch_metrics, (logical, allocated)))
        else:
            require(logical == allocated == 0, "resident path unexpectedly acquired scratch")
        groups[shape, repeat][arm] = measured
    keys = ("source", "carrier", "frames", "metric")
    summary = read_summary(directory / "staged-summary.csv", keys)
    print(f"\nPASS staged preparation: {len(records)} process observations, exact reopened oracle markers and canonical extents")
    for shape in shapes:
        rounds = [groups[shape, repeat] for repeat in range(1, pairs + 1)]
        require(all(set(group) == set(arms) for group in rounds), "incomplete staged pair")
        for metric in rounds[0]["prior"]:
            before, after = ([group[arm][metric] for group in rounds] for arm in arms)
            ratios = [b / a for a, b in zip(before, after)] if min(before) > 0 else []
            key = tuple(str(value) for value in shape) + (metric,)
            row = summary.pop(key)
            numeric_row(row, {"pairs": pairs, "prior_median": median(before), "candidate_median": median(after),
                              "paired_candidate_over_prior": median(ratios) if ratios else None,
                              "min_paired_ratio": min(ratios) if ratios else None, "max_paired_ratio": max(ratios) if ratios else None})
            interval = f"{median(ratios):.6g} [{min(ratios):.6g},{max(ratios):.6g}]" if ratios else ""
            print(f"{','.join(key)},{median(before):g},{median(after):g},{interval},{variation(metric, ratios) if ratios else ''}")
    require(not summary, "unexpected staged summary rows")


def consistent_sources(directories):
    for arm in ("prior", "candidate"):
        digests = set()
        for directory in directories:
            manifests = list(directory.glob(f"*{arm}-source-sha256.txt"))
            require(len(manifests) == 1, f"missing or ambiguous {arm} source manifest in {directory}")
            digests.add(hashlib.sha256(manifests[0].read_bytes()).hexdigest())
        require(len(digests) == 1, f"{arm} source manifests differ across campaigns")
        print(f"PASS {arm} source manifest identical across {len(directories)} controls: {digests.pop()}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scale", type=Path)
    parser.add_argument("--join", type=Path)
    parser.add_argument("--window", type=Path)
    parser.add_argument("--warm", type=Path)
    parser.add_argument("--boundary", type=Path)
    parser.add_argument("--checkpoint", type=Path)
    parser.add_argument("--planner", type=Path)
    parser.add_argument("--staged", type=Path)
    args = parser.parse_args()
    require(args.scale or args.join or args.window or args.warm or args.boundary or args.checkpoint or args.planner or args.staged,
            "supply at least one result directory")
    if args.scale:
        scale(args.scale)
    if args.join:
        join(args.join)
    if args.window:
        window(args.window)
    if args.warm:
        warm(args.warm)
    if args.boundary:
        boundary(args.boundary)
    if args.checkpoint:
        checkpoint(args.checkpoint)
    if args.planner:
        planner(args.planner)
    if args.staged:
        staged(args.staged)
    consistent_sources([directory for directory in
                        (args.scale, args.join, args.window, args.warm, args.boundary, args.checkpoint, args.planner, args.staged)
                        if directory])
