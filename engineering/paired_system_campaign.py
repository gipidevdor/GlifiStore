#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run and independently replay all native system profiles against their exact predecessor."""

import argparse
import csv
import gzip
import io
import json
import runpy
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
import paired_reference_iteration as paired
import reference_campaign as campaign
import reference_campaign_report as comprehensive_report
import validate_paired_reference_iteration as paired_validation
import validate_reference_campaign as validation


FAMILIES = ("read", "mixed", "scale", "crud", "recovery", "analytic", "text", "large")
SCRATCH_PREFIX = "paired-system-"
HEADER = ("workload", "first_coordinate", "second_coordinate", "third_coordinate", "engine", "pairs", "metric",
          "prior_median", "candidate_median", "reference_median", "median_candidate_over_prior",
          "min_candidate_over_prior", "max_candidate_over_prior", "median_reference_over_candidate")


def plan(mode, large_mib, only):
    validation.require(mode in ("smoke", "full") and type(large_mib) is int and 32 <= large_mib <= 32768 and
                       large_mib % 32 == 0 and (only is None or only in FAMILIES), "invalid system profile plan")
    original = campaign.profiles(mode, large_mib)
    return [entry for family in FAMILIES for entry in original if entry[0] == family and (only is None or family == only)]


def support_identity(sha):
    return paired.support_identity(sha) | {Path(module.__file__).name: sha(Path(module.__file__))
                                           for module in (paired, paired_validation, comprehensive_report)}


def metrics_for(oracle, record, workload, coords, engine,
                native_contract=campaign.NATIVE_IMMEDIATE_CHECKPOINT):
    metrics = validation.validate_record(oracle, record, workload, coords, engine, native_contract)
    return metrics | {name: float(value) for name, value in
                      comprehensive_report.derived_measurements(record, workload).items()}


def reference_identity(identity, record, workload, require):
    if workload in ("scale", "crud", "analytic", "text"):
        paired.verify_reference(identity, record, workload, require)


def summarize(writer, workload, coords, samples, pairs):
    paired.summarize(writer, workload, (*coords, *("",) * (3 - len(coords))), samples, pairs)


def run_trial(oracle, binary, engine, workload, coords, scratch, commands,
              native_contract=campaign.NATIVE_IMMEDIATE_CHECKPOINT):
    with tempfile.TemporaryDirectory(prefix=SCRATCH_PREFIX, dir=scratch) as fresh:
        fixture = Path(fresh)
        argv = campaign.argument_vector(binary, engine, workload, coords, fixture / "trial")
        print(json.dumps(argv), file=commands, flush=True)
        result = campaign.native_process(argv, 3600 if workload == "large" else 300)
        validation.require(not result.stderr.strip() and len(result.stdout) <= validation.MAX_LINE,
                           "unexpected diagnostic or oversized system observation")
        record = validation.checked_json(result.stdout)
        campaign.validate_record(oracle, record, engine, workload, coords, fixture, native_contract)
        record["allocated_bytes"] = campaign.allocation(fixture)
        return record


def run(args):
    oracle = runpy.run_path(str(campaign.ORACLE))
    command, sha, require = (oracle[name] for name in ("command", "sha", "require"))
    require(command(("uname", "-s")) == "Darwin" and command(("uname", "-m")) == "arm64",
            "native Apple arm64 required")
    require(args.prior_source != campaign.ROOT and args.prior_build != args.candidate_build and
            args.scratch.is_dir() and not args.output.exists(), "distinct builds, existing scratch and new output required")
    require(not command(("git", "status", "--porcelain"), args.prior_source), "preceding source is not clean")
    profiles = plan(args.mode, args.large_mib, args.only)
    require(profiles, "empty system profile plan")
    names = sorted({campaign.binary_for(workload) for workload, _, _ in profiles})
    sources = {"prior": args.prior_source, "candidate": campaign.ROOT}
    builds = {"prior": args.prior_build, "candidate": args.candidate_build}
    arms = {arm: paired.attest(source, builds[arm], oracle, names) for arm, source in sources.items()}
    require(arms["prior"]["revision"] == arms["candidate"]["revision"] and
            arms["prior"]["build"] == arms["candidate"]["build"], "paired source or Release configuration differs")
    for name in names:
        require(arms["prior"]["binaries"][name]["linkage"].splitlines()[1:] ==
                arms["candidate"]["binaries"][name]["linkage"].splitlines()[1:], "dynamic dependencies differ")
    manifests = {arm: paired.manifest(source, oracle) for arm, source in sources.items()}
    args.output.mkdir()
    for arm, content in manifests.items():
        path = args.output / f"{arm}-source-sha256.txt"
        path.write_text(content, encoding="utf-8")
        arms[arm]["source_manifest_sha256"] = sha(path)
    environment = {"arms": arms, "profiles": profiles, "mode": args.mode, "large_mib": args.large_mib,
                   "only": args.only, "macos": command(("sw_vers",)), "host": command(("sysctl", "-n", "hw.model")),
                   "ram_bytes": int(command(("sysctl", "-n", "hw.memsize"))),
                   "processors": int(command(("sysctl", "-n", "hw.ncpu"))),
                   "compiler": command(("xcrun", "clang++", "--version")),
                   "runner_sha256": sha(Path(__file__)), "campaign_oracle_sha256": sha(campaign.ORACLE),
                   "support_sha256": support_identity(sha), "scratch": str(args.scratch),
                   "volume": command(("df", "-P", str(args.scratch))).splitlines()[-1]}
    (args.output / "environment.json").write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")
    accepted = 0
    reference = {}
    with ((args.output / "commands.jsonl").open("x", encoding="utf-8") as commands,
          gzip.open(args.output / "paired-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
          (args.output / "paired-summary.csv").open("x", newline="", encoding="utf-8") as summary):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(HEADER)
        for workload, coords, pairs in profiles:
            samples = {arm: [] for arm in paired.ARMS}
            for repeat in range(pairs):
                shift = repeat % len(paired.ARMS)
                for position, (arm, engine) in enumerate(paired.ARMS[shift:] + paired.ARMS[:shift]):
                    print(f"{workload} {'x'.join(coords)} {repeat + 1}/{pairs} {arm} {engine}", flush=True)
                    binary_arm = "prior" if arm == "reference" else arm
                    binary = builds[binary_arm] / campaign.binary_for(workload)
                    native_contract = arms[binary_arm]["native_checkpoint_contract"]
                    try:
                        record = run_trial(oracle, binary, engine, workload, coords, args.scratch, commands,
                                           native_contract)
                        metrics = metrics_for(oracle, record, workload, coords, engine, native_contract)
                        if engine == "reference":
                            reference_identity(reference, record, workload, require)
                    except (ValueError, KeyError, TypeError, OverflowError, OSError, subprocess.SubprocessError) as error:
                        (args.output / "failure.txt").write_text(str(error) + "\n" +
                            str(getattr(error, "stderr", "")) + "\n" + str(getattr(error, "stdout", "")), encoding="utf-8")
                        raise
                    samples[arm, engine].append(metrics)
                    print(json.dumps(record | {"workload_profile": workload, "arm": arm, "pair": repeat + 1,
                                              "position": position}, sort_keys=True, allow_nan=False), file=raw, flush=True)
                    accepted += 1
            summarize(writer, workload, coords, samples, pairs)
            summary.flush()
    for arm, source in sources.items():
        require(paired.manifest(source, oracle) == manifests[arm], f"{arm} sources changed during measurement")
        require(paired.attest(source, builds[arm], oracle, names) ==
                {key: value for key, value in arms[arm].items() if key != "source_manifest_sha256"},
                f"{arm} measured build identity changed")
    require(support_identity(sha) == environment["support_sha256"] and sha(Path(__file__)) == environment["runner_sha256"]
            and sha(campaign.ORACLE) == environment["campaign_oracle_sha256"], "runner or oracle changed")
    outcome = {"accepted": accepted, "matched_profiles": len(profiles)}
    (args.output / "outcome.json").write_text(json.dumps(outcome, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(outcome), flush=True)


def verify(output, prior_source):
    oracle = runpy.run_path(str(campaign.ORACLE))
    require, sha = validation.require, oracle["sha"]
    require(output.is_dir() and not output.is_symlink(), "invalid evidence directory")
    env = validation.read_json(output / "environment.json")
    profiles = plan(env["mode"], env["large_mib"], env["only"])
    require([(workload, list(coords), repeats) for workload, coords, repeats in profiles] ==
            [tuple(entry) for entry in env["profiles"]], "retained system profile differs")
    paired_validation.validate_identity(output, env, profiles, prior_source, oracle,
                                        runner_path=Path(__file__), support=support_identity(sha))
    stream = io.StringIO(newline="")
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(HEADER)
    prefixes = set()
    reference = {}
    count = 0
    with (validation.regular(output / "commands.jsonl").open(encoding="utf-8") as commands,
          gzip.open(validation.regular(output / "paired-raw.jsonl.gz"), "rt", encoding="utf-8") as raw):
        for workload, coords, pairs in profiles:
            samples = {arm: [] for arm in paired.ARMS}
            for repeat in range(pairs):
                shift = repeat % len(paired.ARMS)
                for position, (arm, engine) in enumerate(paired.ARMS[shift:] + paired.ARMS[:shift]):
                    command = validation.bounded_line(commands, "system command")
                    line = validation.bounded_line(raw, "system observation")
                    require(command and line, "missing system observation or command")
                    paired_validation.validate_command(validation.checked_json(command), env, arm, engine, workload,
                                                       coords, prefixes, scratch_prefix=SCRATCH_PREFIX)
                    record = validation.checked_json(line)
                    require(record.get("status") == "ok" and record.get("arm") == arm and record.get("engine") == engine
                            and record.get("workload_profile") == workload and
                            validation.integer(record["pair"], "pair", 1) == repeat + 1 and
                            validation.integer(record["position"], "position") == position, "system observation coordinates differ")
                    native_contract = env["arms"]["prior" if arm == "reference" else arm].get(
                        "native_checkpoint_contract", campaign.NATIVE_IMMEDIATE_CHECKPOINT)
                    metrics = metrics_for(oracle, record, workload, coords, engine, native_contract)
                    if engine == "reference":
                        reference_identity(reference, record, workload, require)
                    samples[arm, engine].append(metrics)
                    count += 1
            summarize(writer, workload, coords, samples, pairs)
        require(not validation.bounded_line(commands, "system command") and not validation.bounded_line(raw, "system observation"),
                "additional system observations or commands")
    rows = stream.getvalue().splitlines(keepends=True)
    with validation.regular(output / "paired-summary.csv").open(newline="", encoding="utf-8") as summary:
        require(all(validation.bounded_line(summary, "system summary") == line for line in rows) and
                not validation.bounded_line(summary, "system summary"), "system summary differs")
    outcome = {"accepted": count, "matched_profiles": len(profiles)}
    require(validation.read_json(output / "outcome.json") == outcome, "system outcome differs")
    print(json.dumps(outcome | {"offline_validation": "verified", "summary_rows_verified": len(rows) - 1}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    measure = sub.add_parser("run")
    for name in ("prior-source", "prior-build", "candidate-build", "scratch", "output"):
        measure.add_argument("--" + name, type=lambda s: Path(s).resolve(), required=True)
    measure.add_argument("--mode", choices=("smoke", "full"), default="full")
    measure.add_argument("--large-mib", type=int, default=32)
    measure.add_argument("--only", choices=FAMILIES)
    replay = sub.add_parser("verify")
    replay.add_argument("output", type=Path)
    replay.add_argument("--prior-source", type=Path)
    args = parser.parse_args()
    try:
        if args.action == "run":
            run(args)
        else:
            verify(args.output, args.prior_source)
    except (ValueError, KeyError, TypeError, OverflowError, OSError, subprocess.SubprocessError) as error:
        print(f"System qualification failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
