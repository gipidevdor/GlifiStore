#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Qualify analytical changes against their exact preceding native Release build."""

import argparse
import csv
import gzip
import json
import runpy
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
import reference_campaign as campaign
import reference_serial_oracle as serial_oracle
import validate_reference_campaign as validation


ARMS = (("prior", "delta"), ("candidate", "delta"), ("prior", "consolidated"),
        ("candidate", "consolidated"), ("reference", "reference"))
PROFILES = tuple((workload, coords, 5 if workload == "analytic" and coords[0] == "1000" else pairs)
                 for family in ("analytic", "scale")
                 for workload, coords, pairs in campaign.profiles("full", 32) if workload == family)
SOURCE_PATHS = ("CMakeLists.txt", "CMakePresets.json", "cmake", "grammar", "include", "src", "benchmarks")
ARCHIVES = tuple(f"libglifistore_{part}.a" for part in ("engine", "storage", "grammar", "foundation"))


def support_identity(sha):
    return {Path(module.__file__).name: sha(Path(module.__file__))
            for module in (campaign, serial_oracle, validation)}


def verify_reference(identity, record, workload, require):
    provenance = ({"version": record["sql_version"], "source_id": record["sql_source_id"],
                   "settings": record["settings"], "compile_options": record["compile_options"]}
                  if workload == "scale" else
                  {"version": record["reference_version"], "settings": record["reference_settings"]})
    for name, value in provenance.items():
        require(identity.setdefault(name, value) == value, f"reference provenance changed: {name}")


def manifest(source, oracle):
    command, sha, require = (oracle[name] for name in ("command", "sha", "require"))
    paths = sorted(set(command(("git", "ls-files", "-z", "--cached", "--others", "--exclude-standard",
                                "--", *SOURCE_PATHS), source).split("\0")) - {""})
    require(all((source / name).is_file() and not (source / name).is_symlink() for name in paths),
            "source inventory has missing or symbolic paths")
    return "".join(f"{sha(source / name)}  {name}\n" for name in paths)


def attest(source, build, oracle, names):
    command, sha, require = (oracle[name] for name in ("command", "sha", "require"))
    identities = {}
    for name in names:
        binary = build / name
        require(command(("lipo", "-archs", str(binary))) == "arm64", "non-native probe")
        identities[name] = oracle["binary_manifest"](binary)
    archive_hashes = {name: sha(build / name) for name in ARCHIVES}
    return {"revision": command(("git", "rev-parse", "HEAD"), source),
            "build": oracle["check_release"](source, build / names[0]), "binaries": identities,
            "archives": archive_hashes, "compile_commands_sha256": sha(build / "compile_commands.json"),
            "native_checkpoint_contract": campaign.native_checkpoint_contract(source)}


def trial(oracle, binary, engine, workload, coords, scratch, commands):
    with tempfile.TemporaryDirectory(prefix="paired-analytic-", dir=scratch) as fresh:
        fixture = Path(fresh)
        argv = campaign.argument_vector(binary, engine, workload, coords, fixture / "trial")
        print(json.dumps(argv), file=commands, flush=True)
        result = campaign.native_process(argv, 300)
        oracle["require"](not result.stderr.strip(), result.stderr)
        oracle["require"](len(result.stdout) <= validation.MAX_LINE, "oversized native observation")
        record = validation.checked_json(result.stdout)
        campaign.validate_record(oracle, record, engine, workload, coords, fixture)
        record["allocated_bytes"] = campaign.allocation(fixture)
        return record


def summarize(writer, workload, coords, samples, pairs):
    for engine in ("delta", "consolidated"):
        prior = samples["prior", engine]
        candidate = samples["candidate", engine]
        reference = samples["reference", "reference"]
        common = set.intersection(*(set(sample) for sample in prior + candidate))
        for metric in sorted(common):
            before = [sample[metric] for sample in prior]
            after = [sample[metric] for sample in candidate]
            control = [sample[metric] for sample in reference] if all(metric in sample for sample in reference) else []
            ratios = [new / old for old, new in zip(before, after)] if all(value > 0 for value in before) else []
            refs = [external / new for external, new in zip(control, after)] if control and all(value > 0 for value in after) else []
            writer.writerow((workload, *coords, engine, pairs, metric, statistics.median(before),
                             statistics.median(after), statistics.median(control) if control else None,
                             statistics.median(ratios) if ratios else None, min(ratios) if ratios else None,
                             max(ratios) if ratios else None, statistics.median(refs) if refs else None))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("prior-source", "prior-build", "candidate-build", "scratch", "output"):
        parser.add_argument("--" + name, required=True, type=lambda s: Path(s).resolve())
    parser.add_argument("--only", choices=("analytic", "scale"))
    args = parser.parse_args()
    oracle = runpy.run_path(str(campaign.ORACLE))
    command, sha, require = (oracle[name] for name in ("command", "sha", "require"))
    require(command(("uname", "-s")) == "Darwin" and command(("uname", "-m")) == "arm64", "native Apple arm64 required")
    require(args.prior_source != campaign.ROOT and args.prior_build != args.candidate_build and
            args.scratch.is_dir() and not args.output.exists(), "distinct builds, existing scratch and new output required")
    require(not command(("git", "status", "--porcelain"), args.prior_source), "preceding source is not clean")
    profiles = [profile for profile in PROFILES if not args.only or profile[0] == args.only]
    names = sorted({campaign.binary_for(workload) for workload, _, _ in profiles})
    sources = {"prior": args.prior_source, "candidate": campaign.ROOT}
    builds = {"prior": args.prior_build, "candidate": args.candidate_build}
    arms = {arm: attest(source, builds[arm], oracle, names) for arm, source in sources.items()}
    require(arms["prior"]["revision"] == arms["candidate"]["revision"], "arms have different base revisions")
    require(arms["prior"]["build"] == arms["candidate"]["build"], "native Release configuration differs")
    for name in names:
        require(arms["prior"]["binaries"][name]["linkage"].splitlines()[1:] ==
                arms["candidate"]["binaries"][name]["linkage"].splitlines()[1:], "dynamic dependencies differ")
    manifests = {arm: manifest(source, oracle) for arm, source in sources.items()}
    args.output.mkdir()
    for arm, content in manifests.items():
        path = args.output / f"{arm}-source-sha256.txt"
        path.write_text(content, encoding="utf-8")
        arms[arm]["source_manifest_sha256"] = sha(path)
    environment = {"arms": arms, "profiles": profiles, "macos": command(("sw_vers",)),
                   "host": command(("sysctl", "-n", "hw.model")),
                   "ram_bytes": int(command(("sysctl", "-n", "hw.memsize"))),
                   "compiler": command(("xcrun", "clang++", "--version")),
                   "runner_sha256": sha(Path(__file__)), "campaign_oracle_sha256": sha(campaign.ORACLE),
                   "support_sha256": support_identity(sha), "scratch": str(args.scratch),
                   "volume": command(("df", "-P", str(args.scratch))).splitlines()[-1]}
    (args.output / "environment.json").write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")
    accepted = 0
    reference_identity = {}
    with ((args.output / "commands.jsonl").open("x", encoding="utf-8") as commands,
          gzip.open(args.output / "paired-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
          (args.output / "paired-summary.csv").open("x", newline="", encoding="utf-8") as summary):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("workload", "rows", "columns_or_operations", "engine", "pairs", "metric",
                         "prior_median", "candidate_median", "reference_median", "median_candidate_over_prior",
                         "min_candidate_over_prior", "max_candidate_over_prior", "median_reference_over_candidate"))
        for workload, coords, pairs in profiles:
            samples = {arm_engine: [] for arm_engine in ARMS}
            for repeat in range(pairs):
                shift = repeat % len(ARMS)
                for position, (arm, engine) in enumerate(ARMS[shift:] + ARMS[:shift]):
                    print(f"{workload} {'x'.join(coords)} {repeat + 1}/{pairs} {arm} {engine}", flush=True)
                    binary = builds["prior" if arm == "reference" else arm] / campaign.binary_for(workload)
                    try:
                        record = trial(oracle, binary, engine, workload, coords, args.scratch, commands)
                        metrics = validation.validate_record(oracle, record, workload, coords, engine)
                        if engine == "reference":
                            verify_reference(reference_identity, record, workload, require)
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
        require(manifest(source, oracle) == manifests[arm], f"{arm} sources changed during measurement")
        require(all(sha(builds[arm] / name) == arms[arm]["binaries"][name]["sha256"] for name in names),
                f"{arm} binaries changed during measurement")
        require(all(sha(builds[arm] / name) == arms[arm]["archives"][name] for name in ARCHIVES),
                f"{arm} archives changed during measurement")
    require(support_identity(sha) == environment["support_sha256"] and
            sha(Path(__file__)) == environment["runner_sha256"] and
            sha(campaign.ORACLE) == environment["campaign_oracle_sha256"],
            "runner or oracle changed during measurement")
    (args.output / "outcome.json").write_text(json.dumps({"accepted": accepted, "matched_profiles": len(profiles)},
                                                         indent=2) + "\n", encoding="utf-8")
    print(f"Validated {accepted} observations across {len(profiles)} paired profiles", flush=True)


if __name__ == "__main__":
    main()
