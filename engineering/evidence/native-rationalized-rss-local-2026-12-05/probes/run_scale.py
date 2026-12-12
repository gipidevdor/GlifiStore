#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record alternating fresh-process pairs and summarize the shared fixture."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile


WORKLOADS = {
    "delta_small": ("delta", "memory", "single", "1000", "3"),
    "delta_wide": ("delta", "durable", "single", "33000", "30"),
    "delta_memory": ("delta", "memory", "partitioned", "1000000", "30"),
    "delta_durable": ("delta", "durable", "partitioned", "1000000", "30"),
    "consolidated_narrow": ("consolidated", "durable", "single", "100000", "3"),
    "consolidated_durable": ("consolidated", "durable", "partitioned", "1000000", "30"),
}
SAMPLE_FIELDS = ("rss_bytes", "peak_bytes", "heap_live_bytes", "heap_reserved_bytes")


def measure(executable, arguments):
    process = subprocess.run(
        [str(executable), *arguments], capture_output=True, text=True, timeout=180, check=True
    )
    observations = {}
    for line in process.stderr.splitlines():
        label, phase, *values = line.split()
        assert label == "RSS" and len(values) == len(SAMPLE_FIELDS) and phase not in observations
        observations[phase] = dict(zip(SAMPLE_FIELDS, map(int, values)))
    result = json.loads(process.stdout)
    assert result["status"] == "ok"
    return result, observations


def run_fixture(executable, fixture, scratch_root):
    with tempfile.TemporaryDirectory(prefix="fixture-", dir=scratch_root) as directory:
        arguments = [*fixture, str(Path(directory) / "db")]
        result, memory = measure(executable, arguments)
        expected = int(fixture[3])
        assert result["committed_rows"] == expected
        fresh = None
        if fixture[1] == "durable":
            reopened, fresh_memory = measure(executable, [*arguments, "fresh-reopen"])
            assert reopened["rows"] == expected and reopened["point_digest"] == result["queries"]["point"]["digest"]
            fresh = {"measurement": reopened, "memory": fresh_memory}
        return {"measurement": result, "memory": memory, "fresh_reopen": fresh}


def metrics(observation):
    run = observation["measurement"]
    yield "full", "peak_bytes", run["peak_rss_bytes"]
    yield "full", "file_bytes", run["main_bytes"] + run["wal_bytes"]
    for phase, values in observation["memory"].items():
        for metric, value in values.items():
            yield phase, metric, value
    phases = run["phases"]
    if phases["load"]["ns"] > 0:
        yield "load", "rows_per_second", run["committed_rows"] * 1_000_000_000 / phases["load"]["ns"]
    retire = phases["checkpoint"]["ns"] if phases["checkpoint"] is not None else 0
    yield "persist_with_checkpoint", "ns", phases["commit"]["ns"] + retire
    for phase, values in phases.items():
        if values is not None:
            yield phase, "ns", values["ns"]
    for query, values in run["queries"].items():
        yield query, "warm_ns", statistics.median(values["warm_samples_ns"])
    fresh = observation["fresh_reopen"]
    if fresh is not None:
        yield "fresh_open", "ns", fresh["measurement"]["ns"]
        for phase, values in fresh["memory"].items():
            for metric, value in values.items():
                yield "fresh_" + phase if phase != "fresh_open" else phase, metric, value


def write_summary(records, destination):
    samples = {}
    for record in records:
        for phase, metric, value in metrics(record):
            samples.setdefault((record["workload"], phase, metric), {}).setdefault(record["version"], []).append(value)
    with destination.open("w", newline="", encoding="utf-8") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(["workload", "phase", "metric", "prior_median", "candidate_median",
                         "reference_median", "candidate_over_prior", "candidate_over_reference"])
        for identity, arms in sorted(samples.items()):
            prior, candidate, reference = [statistics.median(arms[name]) if name in arms else ""
                                           for name in ("prior", "candidate", "reference")]
            writer.writerow([*identity, prior, candidate, reference,
                             f"{candidate / prior:.6f}" if prior and candidate != "" else "",
                             f"{candidate / reference:.6f}" if reference and candidate != "" else ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--reference", action="store_true", help="compare admitted delta fixtures with the reference")
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--workload", choices=WORKLOADS, action="append")
    parser.add_argument("--pairs", type=int, default=3, choices=range(1, 6))
    arguments = parser.parse_args()
    binaries = {"prior": arguments.prior.resolve(), "candidate": arguments.candidate.resolve()}
    arguments.output.mkdir()
    with (arguments.output / "executables.sha256").open("w", encoding="utf-8") as output:
        for version, binary in binaries.items():
            print(hashlib.sha256(binary.read_bytes()).hexdigest(), version, file=output)
    records = []
    workloads = arguments.workload or WORKLOADS
    with (arguments.output / "raw.jsonl").open("w", encoding="utf-8") as raw:
        for pair in range(arguments.pairs):
            for workload in workloads:
                fixture = WORKLOADS[workload]
                order = ("prior", "candidate", "reference") if arguments.reference and fixture[0] == "delta" else ("prior", "candidate")
                start = pair % len(order)
                versions = order[start:] + order[:start]
                pair_results = {}
                for version in versions:
                    print(f"{pair + 1} {workload} {version}", flush=True)
                    executable = binaries["candidate"] if version == "reference" else binaries[version]
                    selection = ("reference", *fixture[1:]) if version == "reference" else fixture
                    observation = run_fixture(executable, selection, arguments.scratch)
                    record = {"workload": workload, "version": version, "pair": pair + 1, **observation}
                    raw.write(json.dumps(record, sort_keys=True) + "\n")
                    raw.flush()
                    records.append(record)
                    queries = observation["measurement"]["queries"]
                    pair_results[version] = {name: (value["rows"], value["digest"]) for name, value in queries.items()}
                assert all(result == pair_results["prior"] for result in pair_results.values())
    write_summary(records, arguments.output / "summary.csv")


if __name__ == "__main__":
    main()
