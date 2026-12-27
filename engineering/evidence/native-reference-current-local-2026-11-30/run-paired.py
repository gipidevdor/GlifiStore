import argparse
import json
import subprocess
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("comparator", type=Path)
parser.add_argument("scratch", type=Path)
parser.add_argument("raw", type=Path)
parser.add_argument("--paged", type=Path)
parser.add_argument("--only-paged", action="store_true")
args = parser.parse_args()
args.raw.mkdir(parents=True, exist_ok=True)

def run(binary, label, rows, mode, point):
    command = [str(binary.resolve()), "--rows", str(rows), "--samples", "9", "--mode", mode]
    if point:
        command += ["--workload", "point-update"]
    if mode == "file":
        command += ["--directory", str(args.scratch.resolve())]
    output = subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True).stdout
    records = [json.loads(line) for line in output.splitlines()]
    configuration = records[0]
    assert configuration["rows"] == rows and configuration["samples"] == 9
    assert configuration["mode"] == mode and configuration["performance_configuration_eligible"]
    assert configuration["sqlite_version"] == configuration["sqlite_header_version"]
    assert configuration["compiler_optimization_enabled"] and not configuration["instrumented"]
    assert configuration["glifistore_workers"] == 1
    samples = [record for record in records if record["record"] == "sample"]
    assert len(samples) == 18 and all(record["verified"] for record in samples)
    for backend in ("glifistore", "sqlite"):
        assert [record["sample"] for record in samples if record["backend"] == backend] == list(range(1, 10))
    with (args.raw / (label + ".jsonl")).open("x") as destination:
        destination.write(output)
    print(label, flush=True)

if not args.only_paged:
    for rows in (1000, 10000, 50000, 100000):
        for mode in ("memory", "file"):
            run(args.comparator, f"bulk-{mode}-{rows}-1", rows, mode, False)
            run(args.comparator, f"point-{mode}-{rows}-1", rows, mode, True)
    for repetition in (2, 3):
        for rows in (1000, 10000, 50000, 100000):
            run(args.comparator, f"point-memory-{rows}-{repetition}", rows, "memory", True)

if args.paged:
    run(args.comparator, "point-file-512-default", 512, "file", True)
    run(args.paged, "point-file-512-paged", 512, "file", True)
