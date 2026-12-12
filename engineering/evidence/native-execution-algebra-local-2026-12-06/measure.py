#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare the previous and candidate native strategy paths in alternating fresh processes."""

import csv
from fractions import Fraction
import hashlib
import json
from itertools import product
from pathlib import Path
import platform
import re
import runpy
from statistics import median
import subprocess
from tempfile import TemporaryDirectory
import sys


def rss_sample(binary, case, _scratch):
    result = subprocess.run(
        ["/usr/bin/time", "-l", str(binary), case],
        check=True, capture_output=True, text=True, timeout=120,
    )
    fields = result.stdout.strip().split(",")
    assert len(fields) == 6 and fields[0] == case, fields
    peak = re.search(r"^\s*(\d+)\s+maximum resident set size$", result.stderr, re.MULTILINE)
    assert peak and int(fields[5]) > 0, (fields, result.stderr)
    return {
        "elapsed_ns": int(fields[5]), "peak_rss_bytes": int(peak[1]),
        "base_rows": int(fields[1]), "delta_rows": int(fields[2]), "result_rows": int(fields[4]),
    }


def run_phase(executables, pair_jobs, source, output, pairs=7):
    probe = runpy.run_path(str(source))
    with output.open("x") as stream:
        for phase, mode, workload in pair_jobs:
            for pair in range(1, pairs + 1):
                order = ("prior", "current") if pair % 2 else ("current", "prior")
                for arm in order:
                    binary = executables / arm / phase
                    with TemporaryDirectory(dir=executables) as directory:
                        scratch = Path(directory)
                        if phase == "reads":
                            raw = probe["read_observation"](binary, "native", mode, workload, 100000, scratch)
                            observation = {
                                item["case"]: item["median_ns"] for item in raw if item["record"] == "sample"
                            }
                        elif phase == "writes":
                            raw = probe["write_observation"](binary, "native", mode, workload, 100000, scratch)
                            observation = {
                                name + "_ns": raw[name]["total_ns"] for name in ("insert", "update", "delete")
                            }
                            observation["peak_rss_bytes"] = raw["peak_before_oracle_bytes"]
                        else:
                            observation = rss_sample(binary, workload, scratch)
                    item = dict(phase=phase, mode=mode, workload=workload, pair=pair, arm=arm,
                                order=order, observation=observation)
                    print(json.dumps(item, sort_keys=True), file=stream, flush=True)
            print(f"{phase} {mode} {workload}: {pairs} verified pairs", flush=True)


def summarize(source, destination, pairs=7):
    groups = {}
    for line in source.read_text().splitlines():
        row = json.loads(line)
        for metric, value in row["observation"].items():
            if metric in {"base_rows", "delta_rows", "result_rows"}:
                continue
            key = (row["phase"], row["mode"], row["workload"], metric)
            by_arm = groups.setdefault(key, {"prior": {}, "current": {}})
            by_arm[row["arm"]][row["pair"]] = value
    with destination.open("w") as stream:
        out = csv.writer(stream, lineterminator="\n")
        out.writerow(("phase", "mode", "workload", "metric", "prior_median", "current_median",
                      "median_paired_current_over_prior", "min_paired_ratio", "max_paired_ratio"))
        for key, by_arm in groups.items():
            prior, current = by_arm["prior"], by_arm["current"]
            assert prior.keys() == current.keys() == set(range(1, pairs + 1))
            ratios = [current[pair] / prior[pair] for pair in prior]
            out.writerow((*key, median(prior.values()), median(current.values()),
                          f"{median(ratios):.6f}", f"{min(ratios):.6f}", f"{max(ratios):.6f}"))


def checked_sha256(path, expected):
    if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
        raise ValueError(f"workload digest differs for {path.name}")


def check_run_identity(contract, executables, fixture_runner):
    if contract["version"] != 1:
        raise ValueError("unsupported performance contract version")
    host = contract["host"]
    native = {
        "architecture": platform.machine(),
        "processor": subprocess.check_output(
            ["/usr/sbin/sysctl", "-n", "machdep.cpu.brand_string"], text=True).strip(),
        "macos_build": subprocess.check_output(["/usr/bin/sw_vers", "-buildVersion"], text=True).strip(),
        "memory_bytes": int(subprocess.check_output(["/usr/sbin/sysctl", "-n", "hw.memsize"], text=True)),
    }
    if native != host:
        raise ValueError(f"host differs from the accepted configuration: {native}")

    hashes = contract["inputs_sha256"]
    checked_sha256(fixture_runner, hashes["fixture_runner"])
    checked_sha256(executables / "sources/common/text_keys.hpp", hashes["common/text_keys.hpp"])
    revision = {}
    prefix = "-DGLIFISTORE_SQLCMP_"
    for phase in ("reads", "writes", "rss"):
        flags = {}
        for arm in ("prior", "current"):
            argv = json.loads((executables / arm / f"{phase}.build-argv.json").read_text())
            builds = {arg[len(prefix):].split("=", 1)[0]: arg.split("=", 1)[1].strip('"')
                      for arg in argv if arg.startswith(prefix)}
            if builds["CONFIG"] != "Release" or builds["DIRTY"] != "false" or "-O3" not in argv:
                raise ValueError(f"{arm} {phase} must use a clean Release build")
            source, = (Path(arg) for arg in argv if arg.endswith(".cpp"))
            checked_sha256(source, hashes[phase])
            identity = builds.pop("REVISION")
            if not re.fullmatch(r"[a-f0-9]{40}", identity):
                raise ValueError(f"invalid revision for {arm} {phase}")
            if revision.setdefault(arm, identity) != identity:
                raise ValueError(f"mixed revisions in the {arm} probe set")
            flags[arm] = builds
        if flags["prior"] != flags["current"]:
            raise ValueError(f"Release compile settings differ for {phase}")
    if revision["prior"] != contract["baseline_revision"]:
        raise ValueError("prior probes do not use the fixed baseline revision")
    print(f"Native baseline {revision['prior']} compared with {revision['current']}", flush=True)


def paired_metrics(record):
    samples = {}
    for line in record.read_text().splitlines():
        row = json.loads(line)
        subject = (row["phase"], row["mode"], row["workload"])
        for metric, value in row["observation"].items():
            key = (*subject, metric, row["pair"], row["arm"])
            if key in samples:
                raise ValueError(f"duplicate observation for {key}")
            samples[key] = value
    return samples


def check_invariants(contract, cohorts):
    samples = {pairs: paired_metrics(record) for pairs, record in cohorts.items()}
    protected = set()
    passed = True
    for case in contract["cases"]:
        key = tuple(case[field] for field in ("phase", "mode", "workload", "metric"))
        pairs = case["pairs"]
        if key in protected or pairs not in samples:
            raise ValueError(f"invalid or duplicate invariant: {key}")
        protected.add(key)
        ratios = []
        for pair in range(1, pairs + 1):
            prior, current = [samples[pairs][(*key, pair, arm)] for arm in ("prior", "current")]
            if type(prior) is not int or type(current) is not int or min(prior, current) <= 0:
                raise ValueError(f"invalid measurement for {key}, pair {pair}")
            ratios.append(Fraction(current, prior))
        ratio = median(ratios)
        metric = case["metric"]
        tolerance = "rss_ratio_limit" if metric == "peak_rss_bytes" else "latency_ratio_limit"
        limit = Fraction(str(contract[tolerance]))
        if limit <= 0:
            raise ValueError(f"invalid limit for {key}")
        admitted = ratio <= limit
        passed &= admitted
        print(f"{'PASS' if admitted else 'REGRESSION'} {' '.join(key)} "
              f"{float(ratio):.4f} <= {float(limit):.4f} ({pairs} pairs)")
    if not protected:
        raise ValueError("the performance contract must protect at least one case")
    return passed


def run_contract(contract_path, executables, fixture_runner, output):
    contract = json.loads(contract_path.read_text())
    check_run_identity(contract, executables, fixture_runner)
    matrix = output / "paired-raw.jsonl"
    confirmation = output / "delete-confirmation.jsonl"
    run_phase(executables, benchmark_jobs(), fixture_runner, matrix)
    run_phase(executables, [("writes", "memory", "single")], fixture_runner, confirmation, pairs=21)
    summarize(matrix, output / "summary.csv")
    summarize(confirmation, output / "delete-confirmation.csv", pairs=21)
    return check_invariants(contract, {7: matrix, 21: confirmation})


def benchmark_jobs():
    jobs = list(product(("reads", "writes"), ("memory", "file"), ("single", "composite")))
    jobs.extend(("rss", "mixed", case) for case in ("text_filter", "count_bigint_mixed", "page_bigint_null"))
    return jobs


if __name__ == "__main__":
    if sys.argv[1] == "verify":
        try:
            paths = [Path(arg).resolve() for arg in sys.argv[2:]]
            sys.exit(0 if run_contract(*paths) else 1)
        except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError, AssertionError) as error:
            print(f"inconclusive performance qualification: {error}", file=sys.stderr)
            sys.exit(2)
    if len(sys.argv) == 4 and sys.argv[1] == "summarize":
        summarize(Path(sys.argv[2]), Path(sys.argv[3]))
        sys.exit()
    if sys.argv[1] == "confirm-delete":
        executables, source, output, summary = [Path(arg).resolve() for arg in sys.argv[2:]]
        run_phase(executables, [("writes", "memory", "single")], source, output, pairs=21)
        summarize(output, summary, pairs=21)
        sys.exit()
    executables, source, output, summary = [Path(arg).resolve() for arg in sys.argv[1:]]
    run_phase(executables, benchmark_jobs(), source, output)
    summarize(output, summary)
