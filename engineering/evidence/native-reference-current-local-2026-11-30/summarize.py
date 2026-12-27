import collections
import json
from pathlib import Path
from statistics import median

root = Path(__file__).parent / "raw"
engines = ("glifistore", "sqlite")

def read(path):
    return [json.loads(line) for line in path.read_text().splitlines()]

def describe(values):
    return {"n": len(values), "min": min(values), "median": median(values), "max": max(values)}

def summarize(groups):
    output = {}
    for case, records in sorted(groups.items()):
        assert all(record["verified"] for record in records)
        output[case] = {}
        for backend in engines:
            samples = [record for record in records if record["backend"] == backend]
            assert len(samples) in (9, 27)
            candidate_keys = ("bulk_insert_ns", "aggregate_ns", "point_prepare_ns", "point_commit_ns",
                              "point_checkpoint_ns", "point_commit_and_checkpoint_ns", "point_total_ns",
                              "batch_prepare_ns", "batch_commit_ns", "batch_checkpoint_ns",
                              "batch_commit_and_checkpoint_ns", "batch_total_ns", "reopen_ns",
                              "first_select_ns", "open_and_first_select_ns", "main_bytes_after_close",
                              "wal_bytes_after_close", "wal_bytes_after_commit", "peak_rss_bytes")
            output[case][backend] = {
                name: describe([record[name] for record in samples])
                for name in candidate_keys if samples[0].get(name) is not None
            }
        output[case]["sqlite_median_over_glifistore"] = {
            key: output[case]["sqlite"][key]["median"] / value["median"]
            for key, value in output[case]["glifistore"].items()
            if key in output[case]["sqlite"] and value["median"] and output[case]["sqlite"][key]["median"]
        }
    return output

stock = collections.defaultdict(list)
stock_paths = sorted((root / "paired").glob("*.jsonl"))
assert len(stock_paths) == 26
stock_sessions = {}
for path in stock_paths:
    records = read(path)
    config, = [record for record in records if record["record"] == "configuration"]
    assert config["build_configuration"] == "Release" and config["sqlite_version"] == "3.54.1"
    if config["mode"] == "file":
        pragmas = config["sqlite_pragmas"]
        assert config["sqlite_journal_mode"] == "wal" and pragmas["synchronous"] == 2
        assert pragmas["fullfsync"] == pragmas["checkpoint_fullfsync"] == 1
        assert pragmas["wal_autocheckpoint"] == 0
    case = path.stem
    if not case.endswith(("default", "paged")):
        case = case.rsplit("-", 1)[0]
    samples = [record for record in records if record["record"] == "sample"]
    assert len(samples) == 18
    for sample in samples:
        if "point_prepare_ns" in sample:
            sample["point_total_ns"] = sample["point_prepare_ns"] + sample["point_commit_and_checkpoint_ns"]
    stock[case].extend(samples)
    stock_sessions.update(summarize({path.stem: samples}))

rss = collections.defaultdict(list)
rss_records = read(root / "isolated-rss.jsonl")
assert len(rss_records) == 72
for record in rss_records:
    rss[f"bulk-{record['mode']}-{record['rows']}"].append(
        dict(record["sample"], peak_rss_bytes=record["peak_rss_bytes"]))

extra = collections.defaultdict(list)
extra_paths = sorted((root / "extended").glob("*.jsonl"))
assert len(extra_paths) == 72
for path in extra_paths:
    sample, = [record for record in read(path) if record["record"] == "sample"]
    sample["batch_total_ns"] = sample["batch_prepare_ns"] + sample["batch_commit_and_checkpoint_ns"]
    extra[f"batch8-{sample['mode']}-{sample['rows']}"].append(sample)

print(json.dumps({
    "verified_observations": {"stock": sum(map(len, stock.values())), "isolated_rss": len(rss_records),
                              "supplementary": len(extra_paths)},
    "stock": summarize(stock),
    "stock_sessions": stock_sessions,
    "isolated_rss": summarize(rss),
    "supplementary": summarize(extra),
}, indent=2, sort_keys=True))
