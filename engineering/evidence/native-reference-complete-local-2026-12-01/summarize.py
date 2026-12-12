"""Summarize accepted stock, isolated RSS and warm read observations."""

import argparse
from collections import defaultdict
import json
from pathlib import Path
from statistics import median


def load(path):
    return [json.loads(line) for line in path.read_text().splitlines()]


def describe(values):
    return {"count": len(values), "min": min(values), "median": median(values), "max": max(values)}


def summarize(records, pair_names, glifi, reference, metrics):
    output = {"metrics": {}}
    grouped = {backend: [row for row in records if row["backend"] == backend] for backend in pair_names}
    assert grouped[glifi] and all(len(group) == len(grouped[glifi]) for group in grouped.values())
    assert all(row["verified"] for row in records)
    for name in metrics:
        if grouped[glifi][0].get(name) is None:
            continue
        values = {backend: [row[name] for row in group] for backend, group in grouped.items()}
        assert all(type(sample) in (int, float) and sample >= 0 for group in values.values() for sample in group)
        entry = {backend: describe(group) for backend, group in values.items()}
        if name != "point_commit_ns" or rows_are_memory(records):
            entry["reference_over_glifistore"] = {
                variant: entry[variant]["median"] / entry[glifi]["median"]
                for variant in reference if entry[glifi]["median"] > 0
            }
        output["metrics"][name] = entry
    return output


def rows_are_memory(records):
    return all(row["mode"] == "memory" for row in records)


def stock(raw, revision):
    groups = defaultdict(list)
    inputs = sorted((raw / "paired").glob("*.jsonl"))
    assert len(inputs) == 24
    for path in inputs:
        configuration, *records = load(path)
        assert configuration["configure_revision"] == revision and configuration["configure_dirty_state"] == "false"
        assert configuration["build_configuration"] == "Release" and configuration["sqlite_version"] == "3.54.1"
        assert configuration["sqlite_version"] == configuration["sqlite_header_version"]
        assert configuration["glifistore_workers"] == 1 and not configuration["instrumented"]
        assert configuration["compiler_optimization_enabled"] and configuration["performance_configuration_eligible"]
        case = path.stem.rsplit("-", 1)[0]
        if configuration["mode"] == "file":
            settings = configuration["sqlite_pragmas"]
            assert configuration["sqlite_journal_mode"] == "wal" and settings["synchronous"] == 2
            assert settings["fullfsync"] == settings["checkpoint_fullfsync"] == 1
            assert settings["wal_autocheckpoint"] == 0
        samples = [row for row in records if row["record"] == "sample"]
        assert len(samples) == 18
        for row in samples:
            row["mode"] = configuration["mode"]
            if "point_prepare_ns" in row:
                row["point_total_ns"] = row["point_prepare_ns"] + row["point_commit_and_checkpoint_ns"]
            if row["mode"] == "file":
                assert row["main_bytes_after_close"] > 0 and row["wal_bytes_after_close"] == 0
        groups[case].extend(samples)
    metrics = (
        "bulk_insert_ns", "aggregate_ns", "point_prepare_ns", "point_commit_ns",
        "point_commit_and_checkpoint_ns", "point_total_ns", "main_bytes_after_close", "wal_bytes_after_close",
        "wal_bytes_after_commit",
    )
    result = {
        case: summarize(records, ("glifistore", "sqlite"), "glifistore", ("sqlite",), metrics)
        for case, records in sorted(groups.items())
    }
    return result, sum(map(len, groups.values()))


def isolated_rss(raw):
    observations = load(raw / "isolated-rss.jsonl")
    assert len(observations) == 72
    groups = defaultdict(list)
    for row in observations:
        groups[f"{row['mode']}-{row['rows']}"].append(
            dict(row["sample"], mode=row["mode"], peak_rss_bytes=row["peak_rss_bytes"])
        )
    metrics = ("peak_rss_bytes", "main_bytes_after_close")
    return {
        case: summarize(records, ("glifistore", "sqlite"), "glifistore", ("sqlite",), metrics)
        for case, records in sorted(groups.items())
    }, len(observations)


def reads(raw):
    observations = load(raw / "warm-reads.jsonl")
    assert len(observations) == 630
    groups = defaultdict(list)
    for row in observations:
        case = (row["population"], row["mode"], row["rows"], row["case"])
        row["ns_per_query"] = row["elapsed_ns"] / row["iterations"]
        groups[case].append(row)
    result = {}
    for (population, mode, rows, workload), records in sorted(groups.items()):
        baseline = ("sqlite", "sqlite_reused") if population == "paired" else ("glifistore_auto",)
        for pair in range(1, 10):
            matched = [row for row in records if row["pair"] == pair]
            assert len(matched) == len(baseline) + 1 and len({row["exact_digest"] for row in matched}) == 1
        data = summarize(records, ("glifistore",) + baseline, "glifistore", baseline, ("ns_per_query",))
        if population == "auto":
            data["metrics"]["ns_per_query"]["serial_over_automatic"] = (
                data["metrics"]["ns_per_query"]["glifistore"]["median"]
                / data["metrics"]["ns_per_query"]["glifistore_auto"]["median"]
            )
            del data["metrics"]["ns_per_query"]["reference_over_glifistore"]
        data["participants"] = {row["backend"]: row["participants"] for row in records}
        result[f"{population}-{mode}-{rows}-{workload}"] = data
    return result, len(observations)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("revision")
    args = parser.parse_args()
    base, base_count = stock(args.raw, args.revision)
    rss, rss_count = isolated_rss(args.raw)
    warm, warm_count = reads(args.raw)
    report = {
        "source_revision": args.revision,
        "verified_observations": {"stock": base_count, "isolated_rss": rss_count, "warm_reads": warm_count},
        "stock": base, "isolated_rss": rss, "warm_reads": warm,
    }
    print(json.dumps(report, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
