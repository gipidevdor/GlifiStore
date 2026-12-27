#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Recompute paired reference statistics from retained exact observations."""

import argparse
import csv
import gzip
import io
import json
import runpy
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True
import paired_reference_iteration as paired
import reference_campaign as campaign
import validate_reference_campaign as validation


def validate_identity(output, env, profiles, prior_source, oracle, *, runner_path=Path(paired.__file__),
                      support=None):
    require, sha = validation.require, oracle["sha"]
    require(env["runner_sha256"] == sha(runner_path) and
            env["campaign_oracle_sha256"] == sha(campaign.ORACLE) and
            env["support_sha256"] == (paired.support_identity(sha) if support is None else support),
            "qualification or fixture oracle identity differs")
    arms = env["arms"]
    require(isinstance(arms, dict) and set(arms) == {"prior", "candidate"}, "invalid measured arms")
    revision = arms["prior"]["revision"]
    require(isinstance(revision, str) and len(revision) == 40 and
            all(digit in "0123456789abcdef" for digit in revision) and revision == arms["candidate"]["revision"],
            "invalid paired base revision")
    config = arms["prior"]["build"]
    require(isinstance(config, dict) and config == arms["candidate"]["build"] and
            config.get("CMAKE_BUILD_TYPE") == "Release" and config.get("CMAKE_CXX_FLAGS") == "" and
            config.get("CMAKE_CXX_FLAGS_RELEASE") == "-O3 -DNDEBUG", "invalid paired Release configuration")
    binary_names = {campaign.binary_for(workload) for workload, _, _ in profiles}
    for arm, source in (("prior", prior_source), ("candidate", campaign.ROOT)):
        identity = arms[arm]
        native_contract = identity.get("native_checkpoint_contract", campaign.NATIVE_IMMEDIATE_CHECKPOINT)
        require(native_contract in (campaign.NATIVE_IMMEDIATE_CHECKPOINT, campaign.NATIVE_EXPLICIT_CHECKPOINT),
                "invalid measured arm checkpoint contract")
        path = validation.regular(output / f"{arm}-source-sha256.txt")
        require(path.stat().st_size <= validation.MAX_LINE and
                validation.HEX_DIGEST.fullmatch(identity["source_manifest_sha256"]) and
                sha(path) == identity["source_manifest_sha256"], "retained source digest differs")
        if source is not None:
            require(path.read_text(encoding="utf-8") == paired.manifest(source.resolve(), oracle),
                    f"{arm} source manifest differs")
            require(native_contract == campaign.native_checkpoint_contract(source.resolve()),
                    f"{arm} checkpoint contract differs from its measured source")
            if arm == "prior":
                require(oracle["command"](("git", "rev-parse", "HEAD"), source) == revision,
                        "prior source revision differs")
        binaries = identity["binaries"]
        require(isinstance(binaries, dict) and set(binaries) == binary_names, "invalid paired binary inventory")
        directories = set()
        for name, binary in binaries.items():
            path = Path(binary["path"])
            require(path.is_absolute() and path.name == name and
                    validation.HEX_DIGEST.fullmatch(binary["sha256"]) and
                    isinstance(binary["linkage"], str) and binary["linkage"], "invalid measured binary identity")
            directories.add(path.parent)
        require(len(directories) == 1, "measured binaries do not belong to one build")
        archives = identity["archives"]
        require(isinstance(archives, dict) and set(archives) == set(paired.ARCHIVES) and
                all(validation.HEX_DIGEST.fullmatch(digest) for digest in archives.values()) and
                validation.HEX_DIGEST.fullmatch(identity["compile_commands_sha256"]), "invalid measured archive identity")
    for name in binary_names:
        prior = arms["prior"]["binaries"][name]
        candidate = arms["candidate"]["binaries"][name]
        require(prior["path"] != candidate["path"] and
                prior["linkage"].splitlines()[1:] == candidate["linkage"].splitlines()[1:],
                "paired binary identities or dynamic dependencies differ")


def validate_command(argv, env, arm, engine, workload, coords, prefixes, *, scratch_prefix="paired-analytic-"):
    require = validation.require
    require(isinstance(argv, list) and argv and all(isinstance(item, str) and item for item in argv),
            "invalid native command observation")
    binary_arm = "prior" if arm == "reference" else arm
    binary = env["arms"][binary_arm]["binaries"][campaign.binary_for(workload)]["path"]
    prefix = Path(argv[-1])
    require(prefix.is_absolute() and prefix.name == "trial" and prefix not in prefixes and
            prefix.parent.name.startswith(scratch_prefix) and prefix.parent.name != scratch_prefix and
            prefix.parent.parent == Path(env["scratch"]), "native trial scratch prefix differs")
    require(argv == campaign.argument_vector(binary, engine, workload, coords, prefix),
            "native command differs from profile or binary identity")
    prefixes.add(prefix)


def validate(output, prior_source):
    require = validation.require
    require(output.is_dir() and not output.is_symlink(), "a retained evidence directory is required")
    oracle = runpy.run_path(str(campaign.ORACLE))
    env = validation.read_json(output / "environment.json")
    profiles = [(workload, tuple(coords), pairs) for workload, coords, pairs in env["profiles"]]
    require(profiles in (list(paired.PROFILES), [p for p in paired.PROFILES if p[0] == "analytic"],
                         [p for p in paired.PROFILES if p[0] == "scale"]), "unexpected qualification profile list")
    validate_identity(output, env, profiles, prior_source, oracle)
    stream = io.StringIO(newline="")
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(("workload", "rows", "columns_or_operations", "engine", "pairs", "metric",
                     "prior_median", "candidate_median", "reference_median", "median_candidate_over_prior",
                     "min_candidate_over_prior", "max_candidate_over_prior", "median_reference_over_candidate"))
    count = 0
    prefixes = set()
    reference_identity = {}
    with (validation.regular(output / "commands.jsonl").open(encoding="utf-8") as commands,
          gzip.open(validation.regular(output / "paired-raw.jsonl.gz"), "rt", encoding="utf-8") as raw):
        for workload, coords, pairs in profiles:
            samples = {arm_engine: [] for arm_engine in paired.ARMS}
            for repeat in range(pairs):
                shift = repeat % len(paired.ARMS)
                order = paired.ARMS[shift:] + paired.ARMS[:shift]
                for position, (arm, engine) in enumerate(order):
                    command = validation.bounded_line(commands, "paired command")
                    line = validation.bounded_line(raw, "paired raw observation")
                    require(command and line, "missing paired command or raw observation")
                    validate_command(validation.checked_json(command), env, arm, engine, workload, coords, prefixes)
                    record = validation.checked_json(line)
                    require(isinstance(record, dict) and record.get("status") == "ok" and record.get("arm") == arm and
                            record.get("engine") == engine and record.get("workload_profile") == workload and
                            validation.integer(record["pair"], "pair", 1) == repeat + 1 and
                            validation.integer(record["position"], "position") == position,
                            "paired raw coordinates differ")
                    metrics = validation.validate_record(oracle, record, workload, coords, engine)
                    if engine == "reference":
                        paired.verify_reference(reference_identity, record, workload, require)
                    samples[arm, engine].append(metrics)
                    count += 1
            paired.summarize(writer, workload, coords, samples, pairs)
        require(not validation.bounded_line(commands, "paired command") and
                not validation.bounded_line(raw, "paired observation"), "extra paired commands or observations")
    lines = stream.getvalue().splitlines(keepends=True)
    with validation.regular(output / "paired-summary.csv").open(newline="", encoding="utf-8") as summary:
        for expected in lines:
            require(validation.bounded_line(summary, "paired summary") == expected, "paired summary differs")
        require(not validation.bounded_line(summary, "paired summary"), "extra paired summary rows")
    expected = {"accepted": count, "matched_profiles": len(profiles)}
    outcome = validation.read_json(output / "outcome.json")
    require(isinstance(outcome, dict) and set(outcome) == set(expected) and
            all(type(outcome[name]) is int and outcome[name] == value for name, value in expected.items()),
            "qualification outcome differs")
    return {"offline_validation": "verified", "accepted": count, "matched_profiles": len(profiles),
            "summary_rows_verified": len(lines) - 1}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--prior-source", type=Path)
    args = parser.parse_args()
    try:
        result = validate(args.output, args.prior_source)
    except (ValueError, KeyError, TypeError, OSError, EOFError, OverflowError, csv.Error, RecursionError,
            subprocess.SubprocessError) as error:
        print(f"Offline paired validation failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps(result, sort_keys=True, allow_nan=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
