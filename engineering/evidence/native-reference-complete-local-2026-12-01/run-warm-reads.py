"""Run exact warm reads in separate backend processes and alternate order."""

import argparse
import csv
import json
from pathlib import Path
import subprocess


CASES = {
    "point_hit": 128,
    "point_miss": 128,
    "ordered_range_16": 32,
    "filtered_count": 32,
    "unordered_top_16": 16,
}


def observe(binary, data, backend, mode, rows, pair, population):
    cli_backend = "sqlite_reuse_first" if backend == "sqlite" and pair % 2 == 0 else backend
    command = [str(binary), cli_backend, mode, str(rows)]
    if mode == "file":
        command.append(str(data))
    lines = subprocess.check_output(command, text=True).splitlines()
    variants = ("sqlite", "sqlite_reused") if backend == "sqlite" else (backend,)
    seen = set()
    observations = []
    for line in csv.reader(lines):
        variant, participants, case, iterations, elapsed, digest = line
        assert variant in variants and case in CASES and (variant, case) not in seen
        assert int(iterations) == CASES[case] and int(elapsed) > 0 and int(digest) >= 0
        assert int(participants) == 1 if variant != "glifistore_auto" else 1 <= int(participants) <= 8
        seen.add((variant, case))
        observations.append(
            dict(population=population, mode=mode, rows=rows, pair=pair, backend=variant,
                 participants=int(participants), case=case, iterations=int(iterations),
                 elapsed_ns=int(elapsed), exact_digest=int(digest), verified=True)
        )
    assert len(seen) == len(CASES) * len(variants) and not any(data.iterdir())
    return observations


def campaign(binary, data, output, mode, rows, population, backends):
    for pair in range(1, 10):
        order = backends if pair % 2 else tuple(reversed(backends))
        verified = []
        for backend in order:
            verified += observe(binary, data, backend, mode, rows, pair, population)
        for case in CASES:
            assert len({record["exact_digest"] for record in verified if record["case"] == case}) == 1
        for record in verified:
            print(json.dumps(record), file=output)
    print(f"{population}-{mode}-{rows}: nine pairs verified", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    binary, data = args.binary.resolve(strict=True), args.data.resolve(strict=True)
    assert binary.is_file() and data.is_dir() and not any(data.iterdir())
    with args.output.open("x", encoding="utf-8") as output:
        for rows in (1_000, 100_000):
            for mode in ("memory", "file"):
                campaign(binary, data, output, mode, rows, "paired", ("glifistore", "sqlite"))
        campaign(binary, data, output, "memory", 100_000, "auto", ("glifistore", "glifistore_auto"))


if __name__ == "__main__":
    main()
