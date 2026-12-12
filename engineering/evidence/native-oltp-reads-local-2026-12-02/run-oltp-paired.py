"""Measure the integrated candidate against the preceding self-contained binaries."""

import argparse
import csv
import json
from pathlib import Path
from statistics import median
import subprocess


def observe_reads(scratch, variant, mode, rows):
    reference = variant == "reference"
    binary = scratch / f"{'candidate' if reference else variant}-warm-reads"
    command = [str(binary), "sqlite" if reference else "glifistore", mode, str(rows)]
    if mode == "file":
        command.append(str(scratch / "data"))
    result = {}
    for backend, participants, case, iterations, elapsed, digest in csv.reader(
        subprocess.check_output(command, text=True).splitlines()
    ):
        assert int(participants) == 1
        label = "reference_reused" if backend == "sqlite_reused" else variant
        assert (label, case) not in result and int(elapsed) > 0
        result[label, case] = (int(elapsed) / int(iterations), int(iterations), int(digest))
    assert len(result) == (10 if reference else 5)
    return result


def observe_reopen(scratch, variant):
    reference = variant == "reference"
    binary = scratch / f"{'candidate' if reference else variant}-extended"
    command = [str(binary), "sqlite" if reference else "glifistore", "file", "100000", "1",
               str(scratch / "data")]
    records = [json.loads(line) for line in subprocess.check_output(command, text=True).splitlines()]
    result, = [record for record in records if record["record"] == "sample"]
    assert result["verified"] is True and result["rows"] == 100_000 and result["wal_bytes_after_close"] == 0
    return result


def store(output, groups, mode, rows, pair, order, variant, case, elapsed, extra):
    entry = dict(pair=pair, order=order, mode=mode, rows=rows, variant=variant, case=case, ns=elapsed, **extra)
    print(json.dumps(entry), file=output)
    groups.setdefault((mode, rows, case, variant), []).append(elapsed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("evidence", type=Path)
    options = parser.parse_args()
    scratch = options.scratch.resolve(strict=True)
    evidence = options.evidence.resolve(strict=True)
    groups = {}
    with (evidence / "oltp-paired.jsonl").open("x") as output:
        for mode, rows in (("memory", 1_000), ("file", 1_000), ("memory", 100_000), ("file", 100_000)):
            for pair in range(1, 10):
                choices = ("control", "candidate", "reference")
                rotation = (pair - 1) % len(choices)
                order = choices[rotation:] + choices[:rotation]
                results = {}
                for variant in order:
                    results.update(observe_reads(scratch, variant, mode, rows))
                for (variant, case), (elapsed, iterations, digest) in results.items():
                    assert (iterations, digest) == results["control", case][1:]
                    store(output, groups, mode, rows, pair, order, variant, case, elapsed,
                          dict(iterations=iterations, exact_digest=digest))
                assert not any((scratch / "data").iterdir())
            print(f"{mode} {rows}: nine complete warm read pairs", flush=True)

        for pair in range(1, 10):
            choices = ("control", "candidate", "reference")
            rotation = (pair - 1) % len(choices)
            order = choices[rotation:] + choices[:rotation]
            for variant in order:
                observation = observe_reopen(scratch, variant)
                for case in ("reopen_ns", "first_select_ns", "open_and_first_select_ns"):
                    store(output, groups, "file", 100_000, pair, order, variant, case, observation[case],
                          dict(verified_exact_rows=True, main_bytes=observation["main_bytes_after_close"]))
            assert not any((scratch / "data").iterdir())
    with (evidence / "oltp-summary.csv").open("x") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("mode", "rows", "case", "variant", "samples", "min_ns", "median_ns", "max_ns"))
        for (mode, rows, case, variant), samples in sorted(groups.items()):
            assert len(samples) == 9
            writer.writerow((mode, rows, case, variant, len(samples), min(samples), median(samples), max(samples)))


if __name__ == "__main__":
    main()
