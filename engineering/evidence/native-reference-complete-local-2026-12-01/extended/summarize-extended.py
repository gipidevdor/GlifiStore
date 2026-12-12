import argparse
import json
from pathlib import Path
from statistics import median

parser = argparse.ArgumentParser()
parser.add_argument("extended", type=Path)
parser.add_argument("paired", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--revision", required=True)
parser.add_argument("--version", required=True)
args = parser.parse_args()
backends = ("glifistore", "sqlite")

def read(path):
    return [json.loads(line) for line in path.read_text().splitlines()]

def describe(rows):
    assert len(rows) == 9
    return {"n": len(rows), "median": median(rows), "min": min(rows), "max": max(rows)}

def summarize(records, keys):
    result = {}
    for backend in backends:
        suite = [row for row in records if row["backend"] == backend]
        assert len(suite) == 9
        result[backend] = {
            key: describe([row[key] for row in suite]) for key in keys
            if all(row.get(key) is not None for row in suite)
        }
    return result

def assert_settings(config):
    if config["mode"] == "file":
        pragmas = config["sqlite_pragmas"]
        assert config["sqlite_journal_mode"] == "wal"
        assert pragmas["synchronous"] == 2
        assert pragmas["fullfsync"] == pragmas["checkpoint_fullfsync"] == 1
        assert pragmas["wal_autocheckpoint"] == 0

batch_metrics = ("batch_total_ns", "batch_prepare_ns", "batch_commit_ns",
                 "batch_checkpoint_ns", "batch_commit_and_checkpoint_ns",
                 "reopen_ns", "first_select_ns", "open_and_first_select_ns",
                 "main_bytes_after_close", "wal_bytes_after_close", "wal_bytes_after_commit")
point_metrics = ("point_total_ns", "point_prepare_ns", "point_commit_ns",
                 "point_checkpoint_ns", "point_commit_and_checkpoint_ns",
                 "main_bytes_after_close", "wal_bytes_after_close", "wal_bytes_after_commit")
batch = {}
with (args.output / "batch8-reopen-paired.jsonl").open("x") as collected:
    for row_count in (50_000, 100_000):
        for mode in ("memory", "file"):
            samples = []
            for pair in range(1, 10):
                for backend in backends if pair % 2 else tuple(reversed(backends)):
                    path = args.extended / f"{mode}-{row_count}-{pair}-{backend}.jsonl"
                    records = read(path)
                    config, sample = records
                    assert config["record"] == "configuration" and sample["record"] == "sample"
                    assert config["build_configuration"] == "Release"
                    assert config["configure_revision"] == args.revision
                    assert config["samples"] == 1 and config["rows"] == sample["rows"] == row_count
                    assert config["mode"] == sample["mode"] == mode
                    assert config["backend"] == sample["backend"] == backend
                    assert config["updates"] == sample["updates"] == 8
                    assert sample["verified"] and sample["wal_bytes_after_close"] == 0
                    if backend == "sqlite":
                        assert config["sqlite_version"] == args.version
                        assert_settings(config)
                    else:
                        assert config["glifistore_workers"] == 1 and not config["glifistore_paged_rows"]
                    if mode == "file":
                        assert sample["reopen_ns"] + sample["first_select_ns"] == sample["open_and_first_select_ns"]
                    sample["batch_total_ns"] = sample["batch_prepare_ns"] + sample["batch_commit_and_checkpoint_ns"]
                    samples.append(sample)
                    collected.write(path.read_text())
            batch[f"{mode}-{row_count}"] = summarize(samples, batch_metrics)
assert len(list(args.extended.glob("*.jsonl"))) == 72

points = {}
with (args.output / "point512-paired.jsonl").open("x") as collected:
    for kind in ("default", "paged"):
        path = args.paired / f"point-file-512-{kind}.jsonl"
        config, *records = read(path)
        samples = [row for row in records if row["record"] == "sample"]
        assert config["record"] == "configuration" and len(samples) == 18
        assert len(records) - len(samples) == 3
        assert config["rows"] == 512 and config["mode"] == "file" and config["samples"] == 9
        assert config["sqlite_version"] == config["sqlite_header_version"] == args.version
        assert config["glifistore_workers"] == 1 and config["build_configuration"] == "Release"
        assert config["configure_revision"] == args.revision
        assert config["performance_configuration_eligible"]
        assert config.get("glifistore_paged_requested_and_verified", False) == (kind == "paged")
        assert_settings(config)
        for sample in samples:
            assert sample["record"] == "sample" and sample["verified"]
            assert sample["wal_bytes_after_close"] == 0
            sample["point_total_ns"] = sample["point_prepare_ns"] + sample["point_commit_and_checkpoint_ns"]
        collected.write(path.read_text())
        points[kind] = summarize(samples, point_metrics)

result = {"verified": {"extended": 72, "point512": 36}, "batch8_reopen": batch, "point512": points}
(args.output / "extended-summary.json").write_text(json.dumps(result, indent=2) + "\n")
