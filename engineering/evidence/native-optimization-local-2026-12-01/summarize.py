"""Calculate medians from final checked observations."""

from collections import defaultdict
import json
from pathlib import Path
from statistics import median

root = Path(__file__).parent
records = defaultdict(list)

def describe(samples, keys):
    return {key: {"n": len(samples), "min": min(sample[key] for sample in samples),
                  "median": median(sample[key] for sample in samples),
                  "max": max(sample[key] for sample in samples)} for key in keys}

for path in sorted((root / "raw").glob("*.jsonl")):
    scenario, variant, repetition = path.stem.rsplit("-", 2)
    raw = [json.loads(line) for line in path.read_text().splitlines()]
    samples = [sample for sample in raw if sample["record"] == "sample"]
    assert len(samples) == 18 and all(sample["verified"] for sample in samples)
    for backend in ("glifistore", "sqlite"):
        population = [sample for sample in samples if sample["backend"] == backend]
        assert [sample["sample"] for sample in population] == list(range(1, 10))
        for sample in population:
            if "point_prepare_ns" in sample:
                sample["point_total_ns"] = sample["point_prepare_ns"] + sample["point_commit_and_checkpoint_ns"]
        records[scenario, variant, backend].extend(population)

report = defaultdict(dict)
for (scenario, variant, backend), samples in sorted(records.items()):
    sample = samples[0]
    keys = ("bulk_insert_ns", "aggregate_ns") if "aggregate_ns" in sample else (
        "point_prepare_ns", "point_commit_ns", "point_commit_and_checkpoint_ns", "point_total_ns"
    )
    report[scenario].setdefault(variant, {})[backend] = describe(samples, keys)

rss = defaultdict(list)
for line in (root / "rss.jsonl").read_text().splitlines():
    sample = json.loads(line)
    assert sample["measurement"]["verified"]
    rss[sample["mode"], sample["rows"], sample["variant"]].append(sample)
assert sum(map(len, rss.values())) == 72
rss_report = defaultdict(dict)
for (mode, rows, variant), samples in sorted(rss.items()):
    assert sorted(sample["pair"] for sample in samples) == list(range(1, 10))
    rss_report[f"{mode}-{rows}"][variant] = describe(samples, ("rss_bytes",))

print(json.dumps({"sql": report, "isolated_process_rss": rss_report}, indent=2, sort_keys=True))
