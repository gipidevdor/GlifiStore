"""Measure checked SQL fixtures with raw native comparator output."""

import argparse
import json
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser()
for name in ("baseline", "control", "candidate", "scratch", "raw"):
    parser.add_argument(name, type=Path)
args = parser.parse_args()
args.raw.mkdir(parents=True, exist_ok=True)

def measure(engine, variant, scenario, repetition, rows, mode, workload):
    command = [str(engine.resolve()), "--rows", str(rows), "--samples", "9", "--mode", mode]
    if workload == "point":
        command += ["--workload", "point-update"]
    if mode == "file":
        command += ["--directory", str(args.scratch.resolve())]
    output = subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True).stdout
    records = [json.loads(line) for line in output.splitlines()]
    assert records[0]["performance_configuration_eligible"]
    assert records[0]["rows"] == rows and records[0]["mode"] == mode
    observations = [record for record in records if record["record"] == "sample"]
    assert len(observations) == 18 and all(sample["verified"] for sample in observations)
    assert not any(args.scratch.iterdir())
    destination = args.raw / f"{scenario}-{variant}-{repetition}.jsonl"
    destination.write_text(output)

for label, small, mode, workload, pairs in (
    ("bulk-memory-1000", 1000, "memory", "bulk", 3),
    ("bulk-memory-50000", 50000, "memory", "bulk", 3),
    ("bulk-memory-100000", 100000, "memory", "bulk", 3),
    ("bulk-file-50000", 50000, "file", "bulk", 3),
    ("bulk-file-100000", 100000, "file", "bulk", 3),
    ("point-memory-50000", 50000, "memory", "point", 3),
    ("point-file-50000", 50000, "file", "point", 2),
    ("append-control-memory-100000", 100000, "memory", "bulk", 3),
):
    baseline_name = "control" if label.startswith("append-control") else "baseline"
    for repetition in range(1, pairs + 1):
        order = (baseline_name, "candidate") if repetition % 2 else ("candidate", baseline_name)
        for variant in order:
            measure(getattr(args, variant), variant, label, repetition, small, mode, workload)
    print(label, flush=True)
