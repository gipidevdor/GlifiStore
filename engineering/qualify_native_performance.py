#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Qualify a native Release candidate against the pinned performance contract."""

import argparse
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import platform
import re
import runpy
import shutil
from statistics import median
import subprocess
import sys
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT / "engineering/evidence"
COLLECTOR = EVIDENCE / "native-execution-algebra-local-2026-12-06/measure.py"
ADAPTER = EVIDENCE / "native-reference-complete-local-2026-12-01/build-adapter.py"
FIXTURE = EVIDENCE / "native-text-primary-local-2026-12-06"
INPUTS = {
    "collector": (COLLECTOR, "collector.py"),
    "build_adapter": (ADAPTER, "build-adapter.py"),
    "fixture_runner": (FIXTURE / "run-campaign.py", "run-campaign.py"),
    "common/text_keys.hpp": (FIXTURE / "common/text_keys.hpp", "common/text_keys.hpp"),
    "reads": (FIXTURE / "reads/text-reads.cpp", "reads/text-reads.cpp"),
    "writes": (FIXTURE / "writes/text-key-writes.cpp", "writes/text-key-writes.cpp"),
    "rss": (ROOT / "benchmarks/select_rss.cpp", "select_rss.cpp"),
}
ARCHIVES = tuple(f"libglifistore_{part}.a" for part in ("engine", "storage", "grammar", "foundation"))
KEY_FIELDS = ("phase", "mode", "workload", "metric")
PAIR_COUNTS = (7, 21)
ARM_NAMES = ("prior", "current")
QUALIFICATION_ERRORS = (
    AssertionError, KeyError, OSError, RuntimeError, subprocess.SubprocessError, TypeError, ValueError,
)


def digest(path):
    fingerprint = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            fingerprint.update(chunk)
    return fingerprint.hexdigest()


def native_host():
    if platform.system() != "Darwin":
        raise ValueError("the performance contract requires native macOS")
    return {
        "architecture": platform.machine(),
        "processor": command_text("/usr/sbin/sysctl", "-n", "machdep.cpu.brand_string"),
        "macos_build": command_text("/usr/bin/sw_vers", "-buildVersion"),
        "memory_bytes": int(command_text("/usr/sbin/sysctl", "-n", "hw.memsize")),
    }


def command_text(*command):
    return subprocess.check_output(command, text=True, timeout=30).strip()


def write_json(path, record):
    with path.open("x", encoding="utf-8") as stream:
        json.dump(record, stream, indent=2, sort_keys=True)
        stream.write("\n")


def checked_revision(value):
    if not isinstance(value, str) or re.fullmatch(r"[a-f0-9]{40}", value) is None:
        raise ValueError("expected a full source revision")
    return value


def read_contract(source, host):
    contract = json.loads(source)
    if type(contract["version"]) is not int or contract["version"] != 1:
        raise ValueError("unsupported performance contract version")
    if contract["host"] != host:
        raise ValueError(f"host differs from the accepted configuration: {host}")
    checked_revision(contract["baseline_revision"])
    hashes = contract["inputs_sha256"]
    for kind, (path, _) in INPUTS.items():
        if digest(path) != hashes[kind]:
            raise ValueError(f"pinned input differs for {path.name}")
    return contract


def metrics_for(job):
    phase, _, workload = job
    if phase == "reads":
        metrics = {"point_hit", "point_miss", "range_16"}
        if workload == "composite":
            metrics.add("point_hit_and")
        return metrics
    if phase == "writes":
        return {"insert_ns", "update_ns", "delete_ns", "peak_rss_bytes"}
    return {"elapsed_ns", "peak_rss_bytes", "base_rows", "delta_rows", "result_rows"}


def case_plan(contract, supported):
    limits = {}
    for key in ("latency_ratio_limit", "rss_ratio_limit"):
        value = contract[key]
        if type(value) not in (int, float):
            raise ValueError(f"{key} must be a positive number")
        limits[key] = Fraction(str(value))
        if limits[key] <= 0:
            raise ValueError(f"{key} must be positive")

    cases = {}
    cohorts = {}
    for entry in contract["cases"]:
        *subject, metric = key = tuple(entry[field] for field in KEY_FIELDS)
        job = tuple(subject)
        pairs = entry["pairs"]
        if (job not in supported or metric not in metrics_for(job)
                or type(pairs) is not int or pairs not in PAIR_COUNTS or key in cases):
            raise ValueError(f"unsupported or duplicate protected case {key}")
        if metric in {"base_rows", "delta_rows", "result_rows"}:
            raise ValueError(f"{metric} identifies a fixture rather than a performance resource")
        cases[key] = pairs, limits["rss_ratio_limit" if metric == "peak_rss_bytes" else "latency_ratio_limit"]
        cohorts.setdefault(pairs, set()).add(job)
    if not cases:
        raise ValueError("the contract must protect at least one case")
    for entry in contract.get("controls", ()):
        job = tuple(entry[field] for field in KEY_FIELDS[:-1])
        pairs = entry["pairs"]
        if (job not in supported or type(pairs) is not int or pairs not in PAIR_COUNTS
                or job in cohorts.get(pairs, ())):
            raise ValueError(f"unsupported or duplicate control {job} for {pairs} pairs")
        cohorts.setdefault(pairs, set()).add(job)
    return cases, {pairs: [job for job in supported if job in covered] for pairs, covered in cohorts.items()}


def cmake_cache(path):
    data = {}
    for line in (path / "CMakeCache.txt").read_text().splitlines():
        entry = re.fullmatch(r"([^#/:][^:]*):[^=]+=(.*)", line)
        if entry:
            data[entry[1]] = entry[2]
    return data


def clean_source(source, revision):
    top = Path(command_text("git", "-C", str(source), "rev-parse", "--show-toplevel")).resolve()
    head = command_text("git", "-C", str(source), "rev-parse", "HEAD")
    if top != source or head != revision:
        raise ValueError(f"build source {source} must resolve to revision {revision}")
    if command_text("git", "-C", str(source), "status", "--porcelain", "--untracked-files=all"):
        raise ValueError(f"build source {source} is dirty")
    return command_text("git", "-C", str(source), "rev-parse", "HEAD^{tree}")


def build_source(build, revision):
    cache = cmake_cache(build)
    if cache["CMAKE_BUILD_TYPE"] != "Release":
        raise ValueError(f"{build} must be configured for Release")
    source = Path(cache["CMAKE_HOME_DIRECTORY"]).resolve()
    clean_source(source, revision)
    return source


def stage_inputs(root, contract):
    sources = root / "sources"
    for kind, (original, relative) in INPUTS.items():
        target = sources / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(original, target)
        if digest(target) != contract["inputs_sha256"][kind]:
            raise ValueError(f"pinned input changed while staging {original.name}")
    return sources


def logged_command(command, log):
    log.write(f"$ {command!r}\n")
    log.flush()
    subprocess.run(command, check=True, stdout=log, stderr=subprocess.STDOUT, timeout=600)


def check_link_command(arguments, binary, build, revision, contract):
    profile = contract["release"]
    expected = {
        "REVISION": f'"{revision}"',
        "CONFIG": '"Release"',
        "DIRTY": '"false"',
        "SYSTEM": '"Darwin"',
        "PROCESSOR": f'"{contract["host"]["architecture"]}"',
        "COMPILER": f'"{profile["compiler"]}"',
        "FLAGS_HEX": f'"{profile["global_cxx_flags"].encode().hex()}"',
        "CONFIG_FLAGS_HEX": f'"{profile["configuration_cxx_flags"].encode().hex()}"',
        "ASAN": "0", "TSAN": "0", "COVERAGE": "0", "FUZZING": "0",
    }
    prefix = "-DGLIFISTORE_SQLCMP_"
    for key, value in expected.items():
        marker = f"{prefix}{key}="
        if [arg for arg in arguments if arg.startswith(marker)] != [marker + value]:
            raise ValueError(f"{binary.name} does not match the pinned Release {key.lower()}")
    expected_archives = {str(build / archive) for archive in ARCHIVES}
    actual_archives = [arg for arg in arguments if Path(arg).name in ARCHIVES]
    if (set(actual_archives) != expected_archives or len(actual_archives) != len(expected_archives)
            or arguments[-2:] != ["-o", str(binary)]):
        raise ValueError(f"{binary.name} has unexpected link inputs")


def link_probes(build, source, revision, root, role, sources, output, jobs, contract):
    binaries = root / role
    binaries.mkdir()
    with (output / f"{role}-build.log").open("x", encoding="utf-8") as log:
        logged_command(["cmake", "-S", str(source), "-B", str(build)], log)
        logged_command(["cmake", "--build", str(build), "--target", "glifistore_engine",
                        "--parallel", str(jobs)], log)
        archives = {name: digest(build / name) for name in ARCHIVES}
        probes = {}
        for name in ("reads", "writes", "rss"):
            probe_source = sources / INPUTS[name][1]
            binary = binaries / name
            logged_command([sys.executable, str(sources / "build-adapter.py"), str(build),
                            str(probe_source), str(binary)], log)
            arguments = json.loads(probe_source.with_suffix(".build-argv.json").read_text())
            check_link_command(arguments, binary, build, revision, contract)
            write_json(binaries / f"{name}.build-argv.json", arguments)
            probes[name] = {"sha256": digest(binary), "link_command": arguments}
    if {name: digest(build / name) for name in ARCHIVES} != archives:
        raise ValueError(f"{role} archives changed while linking")
    return {
        "revision": revision, "tree": clean_source(source, revision),
        "source_directory": str(source), "build_directory": str(build),
        "archives": archives, "probes": probes,
    }


def checked_observation(row, job, pair, order, arm):
    phase, mode, workload = job
    if (row["phase"], row["mode"], row["workload"], row["pair"], row["arm"], tuple(row["order"])) != (
            phase, mode, workload, pair, arm, order) or type(row["pair"]) is not int:
        raise ValueError(f"wrong {job} observation for pair {pair}, arm {arm}")
    metrics = row["observation"]
    if metrics.keys() != metrics_for(job) or any(type(value) is not int or value <= 0 for value in metrics.values()):
        raise ValueError(f"incomplete or invalid {job} metrics for pair {pair}, arm {arm}")
    if phase == "rss" and (metrics["base_rows"], metrics["delta_rows"], metrics["result_rows"]) != (
            32768, 17, 64 if workload.startswith("page_") else 1):
        raise ValueError(f"wrong {job} fixture geometry for pair {pair}, arm {arm}")
    return metrics


def paired_ratios(record, jobs, pairs):
    ratios = {}
    with record.open(encoding="utf-8") as stream:
        for job in jobs:
            for pair in range(1, pairs + 1):
                order = ARM_NAMES if pair % 2 else ARM_NAMES[::-1]
                observations = {}
                for arm in order:
                    line = stream.readline()
                    if not line:
                        raise ValueError(f"missing {job} observation for pair {pair}, arm {arm}")
                    observations[arm] = checked_observation(json.loads(line), job, pair, order, arm)
                for metric in metrics_for(job):
                    ratio = Fraction(observations["current"][metric], observations["prior"][metric])
                    ratios.setdefault((*job, metric), []).append(ratio)
        if stream.readline():
            raise ValueError("additional observations follow the planned paired trace")
    return ratios


def qualify(args, output):
    if not __debug__:
        raise ValueError("the pinned fixture oracles require Python assertions")
    raw_contract = args.contract.read_bytes()
    host = native_host()
    contract = read_contract(raw_contract, host)
    revisions = {"prior": contract["baseline_revision"], "current": checked_revision(args.candidate_revision)}
    builds = {"prior": args.prior_build.resolve(), "current": args.candidate_build.resolve()}
    sources = {role: build_source(builds[role], revisions[role]) for role in ARM_NAMES}
    collector = runpy.run_path(str(COLLECTOR))
    cases, cohorts = case_plan(contract, collector["benchmark_jobs"]())
    if args.jobs < 1:
        raise ValueError("the build job count must be positive")
    output.mkdir()

    try:
        return measure(args.jobs, output, raw_contract, contract, host, builds, sources, revisions, cases, cohorts)
    except QUALIFICATION_ERRORS as error:
        write_json(output / "qualification.json", {"result": "inconclusive", "diagnostic": str(error)})
        raise


def measure(jobs, output, raw_contract, contract, host, builds, sources, revisions, cases, cohorts):
    with TemporaryDirectory(prefix="qualified-probes-", dir=output) as scratch:
        root = Path(scratch)
        fixture = stage_inputs(root, contract)
        collector = runpy.run_path(str(fixture / "collector.py"))
        arms = {
            role: link_probes(builds[role], sources[role], revisions[role], root, role,
                              fixture, output, jobs, contract)
            for role in ARM_NAMES
        }
        fixture_runner = fixture / "run-campaign.py"
        collector["check_run_identity"](contract, root, fixture_runner)
        write_json(output / "provenance.json", {
            "contract_sha256": hashlib.sha256(raw_contract).hexdigest(),
            "host": host, "arms": arms,
        })

        measured = {}
        for pairs, pair_jobs in sorted(cohorts.items()):
            record = output / f"paired-{pairs}.jsonl"
            collector["run_phase"](root, pair_jobs, fixture_runner, record, pairs)
            measured[pairs] = paired_ratios(record, pair_jobs, pairs)
            collector["summarize"](record, output / f"summary-{pairs}.csv", pairs)
        for role in ARM_NAMES:
            clean_source(sources[role], revisions[role])
            if any(digest(root / role / name) != probe["sha256"]
                   for name, probe in arms[role]["probes"].items()):
                raise ValueError(f"{role} probe changed during the paired run")

    decisions = []
    for key, (pairs, limit) in cases.items():
        ratio = median(measured[pairs][key])
        result = "pass" if ratio <= limit else "regression"
        decisions.append({
            "case": dict(zip(KEY_FIELDS, key)), "pairs": pairs, "result": result,
            "ratio": str(ratio), "limit": str(limit),
        })
        print(f"{result.upper()} {' '.join(key)} {float(ratio):.4f} against {float(limit):.4f}")
    return decisions


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prior-build", type=Path, required=True)
    parser.add_argument("--candidate-build", type=Path, required=True)
    parser.add_argument("--candidate-revision", required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--contract", type=Path, default=ROOT / "engineering/native-performance-invariants.json")
    parser.add_argument("--jobs", type=int, default=3)
    args = parser.parse_args()
    output = args.output.resolve()
    try:
        if output.exists():
            raise ValueError(f"the output directory must be new: {output}")
        decisions = qualify(args, output)
        result = "regression" if any(item["result"] == "regression" for item in decisions) else "pass"
        write_json(output / "qualification.json", {"result": result, "decisions": decisions})
        return 1 if result == "regression" else 0
    except QUALIFICATION_ERRORS as error:
        print(f"inconclusive performance qualification: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
