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
    "small_memory": ("consolidated", "memory", "single", "1000", "3"),
    "wide_durable": ("consolidated", "durable", "single", "33000", "30"),
    "scale_memory": ("consolidated", "memory", "partitioned", "1000000", "30"),
    "scale_durable": ("consolidated", "durable", "partitioned", "1000000", "30"),
    "delta_durable": ("delta", "durable", "partitioned", "1000000", "30"),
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
    for phase, values in run["phases"].items():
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
        writer.writerow(["workload", "phase", "metric", "prior_median", "candidate_median", "candidate_over_prior"])
        for identity, pair in sorted(samples.items()):
            prior, candidate = [statistics.median(pair[name]) for name in ("prior", "candidate")]
            writer.writerow([*identity, prior, candidate, f"{candidate / prior:.6f}" if prior else ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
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
    order = ("prior", "candidate")
    workloads = arguments.workload or WORKLOADS
    with (arguments.output / "raw.jsonl").open("w", encoding="utf-8") as raw:
        for pair in range(arguments.pairs):
            versions = order if pair % 2 == 0 else order[::-1]
            for workload in workloads:
                pair_results = {}
                for version in versions:
                    print(f"{pair + 1} {workload} {version}", flush=True)
                    observation = run_fixture(binaries[version], WORKLOADS[workload], arguments.scratch)
                    record = {"workload": workload, "version": version, "pair": pair + 1, **observation}
                    raw.write(json.dumps(record, sort_keys=True) + "\n")
                    raw.flush()
                    records.append(record)
                    queries = observation["measurement"]["queries"]
                    pair_results[version] = {name: (value["rows"], value["digest"]) for name, value in queries.items()}
                assert pair_results["prior"] == pair_results["candidate"]
    write_summary(records, arguments.output / "summary.csv")


if __name__ == "__main__":
    main()
