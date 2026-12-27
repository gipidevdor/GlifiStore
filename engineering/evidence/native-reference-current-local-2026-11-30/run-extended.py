import argparse
import json
import subprocess
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("adapter", type=Path)
parser.add_argument("scratch", type=Path)
parser.add_argument("results", type=Path)
args = parser.parse_args()
args.results.mkdir(parents=True, exist_ok=True)
assert args.scratch.is_dir() and not any(args.scratch.iterdir())

for rows in (50_000, 100_000):
    for mode in ("memory", "file"):
        for pair in range(1, 10):
            order = ("glifistore", "sqlite") if pair % 2 else ("sqlite", "glifistore")
            for backend in order:
                command = [str(args.adapter.resolve()), backend, mode, str(rows), "1"]
                if mode == "file":
                    command.append(str(args.scratch.resolve()))
                result = subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True).stdout
                records = [json.loads(line) for line in result.splitlines()]
                sample, = [record for record in records if record["record"] == "sample"]
                assert sample["rows"] == rows and sample["mode"] == mode and sample["backend"] == backend
                assert sample["updates"] == 8 and sample["verified"] and sample["wal_bytes_after_close"] == 0
                assert sample["batch_commit_and_checkpoint_ns"] == sample["batch_commit_ns"] + (sample["batch_checkpoint_ns"] or 0)
                if mode == "file":
                    assert sample["open_and_first_select_ns"] == sample["reopen_ns"] + sample["first_select_ns"]
                with (args.results / f"{mode}-{rows}-{pair}-{backend}.jsonl").open("x") as destination:
                    destination.write(result)
                assert not any(args.scratch.iterdir())
        print(f"extended-{mode}-{rows}: nine pairs verified", flush=True)
