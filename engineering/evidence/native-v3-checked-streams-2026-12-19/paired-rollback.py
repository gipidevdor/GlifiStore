#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Isolate cached-point rollback before and after the stock JOIN on a primed native owner."""

import argparse
import csv
from datetime import datetime
import gzip
import json
from pathlib import Path
import runpy
from statistics import median
import subprocess
import sys
from tempfile import TemporaryDirectory


ARMS = ("prior", "candidate")
LAYOUTS = ("delta", "consolidated")
MODES = ("before_join", "after_join")
ORDER = (("prior", "before_join"), ("candidate", "before_join"),
         ("candidate", "after_join"), ("prior", "after_join"))
ROWS, COLUMNS = 100_000, 30
SUPPORT = "engineering/evidence/native-v3-inline-text-2026-12-15/paired-text.py"
REOPEN = "engineering/evidence/native-v3-wal-apply-2026-12-15/paired-reopen.py"


def stock_fixture(args, oracle):
    relative = Path("benchmarks/reference_scale.cpp")
    prior = args.prior_source / relative
    candidate = args.candidate_source / relative
    oracle["require"](prior.read_bytes() == candidate.read_bytes(), "stock fixture differs between arms")
    stock = prior.read_text(encoding="utf-8")
    entry = "int main(int argc, char** argv) try {"
    oracle["require"](stock.count(entry) == 1, "stock entry point no longer matches")
    return prior, stock.replace(entry, "int run_stock_scale(int argc, char** argv) try {")


def link(args, arm, temporary, fixture, support, oracle):
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    root = args.prior_source if arm == "prior" else args.candidate_source
    build = getattr(args, arm + "_build")
    release = oracle["check_release"](root, build / "glifistore_reference_scale")
    directory = temporary / arm
    directory.mkdir()
    source = directory / "rollback-control.cpp"
    source.write_bytes(args.probe.read_bytes())
    (directory / "stock-fixture.inc").write_text(fixture, encoding="utf-8")
    binary = directory / "rollback-control"
    adapter = (sys.executable, "-B", str(args.repo / support["ADAPTER"]), str(build), str(source), str(binary))
    subprocess.run(adapter, check=True, timeout=120)
    argv = json.loads(source.with_suffix(".build-argv.json").read_text(encoding="utf-8"))
    require("-O3" in argv and "-DNDEBUG" in argv and "-std=c++23" in argv, "unexpected probe flags")
    require(not any("GLIFISTORE_VFS_FAULT_TESTING" in flag for flag in argv), "unexpected fault testing")
    require(all(argv.count(str(build / name)) == 1 for name in support["ARCHIVES"]), "different archives")
    require(command(("lipo", "-archs", str(binary))) == "arm64", "non-native probe")
    support["write_json"](args.output / f"{arm}-link-argv.json", argv)
    manifest_path = args.output / f"{arm}-source-sha256.txt"
    manifest_path.write_text(support["source_manifest"](root, command, digest), encoding="utf-8")
    return binary, {
        "source": str(root),
        "revision": command(("git", "rev-parse", "HEAD"), root),
        "source_manifest_sha256": digest(manifest_path),
        "release": release,
        "compile_commands_sha256": digest(build / "compile_commands.json"),
        "archives": {name: digest(build / name) for name in support["ARCHIVES"]},
        "binary": oracle["binary_manifest"](binary),
    }


def seed(binary, layout, directory, commands, oracle):
    argv = (str(binary), layout, "durable", "single", str(ROWS), str(COLUMNS), str(directory / "trial"))
    print(json.dumps(argv), file=commands, flush=True)
    process = subprocess.run(argv, capture_output=True, text=True, timeout=360)
    require = oracle["require"]
    require(process.returncode == 0 and not process.stderr.strip(),
            f"seed status {process.returncode}\n{process.stdout}\n{process.stderr}")
    record = oracle["checked_json"](process.stdout)
    oracle["validate_scale"](record, layout, "durable", ROWS, COLUMNS, False, directory)
    require(record["status"] == "ok" and not record.get("paged_consolidation", False),
            "seed does not match the admitted stock scale profile")
    return record, directory / "trial-0.db"


def observe(binary, layout, mode, database, commands, oracle):
    argv = (str(binary), str(database), layout, mode)
    print(json.dumps(argv), file=commands, flush=True)
    process = subprocess.run(argv, capture_output=True, text=True, timeout=180)
    require, number = (oracle[key] for key in ("require", "number"))
    require(process.returncode == 0 and not process.stderr.strip(),
            f"probe status {process.returncode}\n{process.stdout}\n{process.stderr}")
    record = oracle["checked_json"](process.stdout)
    expected = oracle["exact_oracle"](ROWS, COLUMNS)
    require(record["oracle"] == "stock_point_window_join_rollback_exact" and record["mode"] == mode,
            "probe mode or cell oracle differs")
    require(record["point_digest"] == expected["point"][1] and record["window_digest"] == expected["wide_page"][1],
            "point or window digest differs from independent oracle")
    require(record["join_digest"] == (expected["equi_join"][1] if mode == "after_join" else "0"),
            "join digest differs from independent oracle")
    for key in ("accounting_ns", "window_ns", "rollback_first_ns"):
        number(record[key], key, 1)
    number(record["join_ns"], "join_ns", int(mode == "after_join"))
    samples = record["rollback_warm_samples_ns"]
    require(len(samples) == 16, "expected exactly sixteen warm rollback samples")
    record["rollback_warm_ns"] = median(number(sample, "rollback warm sample", 1) for sample in samples)
    return record


def summarize(writer, layout, pairs, records):
    comparisons = tuple(("arm", ("prior", mode), ("candidate", mode)) for mode in MODES) + tuple(
        ("preparation", (arm, "before_join"), (arm, "after_join")) for arm in ARMS)
    for kind, baseline, candidate in comparisons:
        for name in ("rollback_first_ns", "rollback_warm_ns", "accounting_ns", "window_ns"):
            before, after = ([record[name] for record in records[profile]] for profile in (baseline, candidate))
            ratios = [b / a for a, b in zip(before, after)]
            writer.writerow((layout, kind, "/".join(baseline), "/".join(candidate), pairs, name,
                             median(before), median(after), median(ratios), min(ratios), max(ratios)))


def collect(args, binaries, prior_scale, directory, support, oracle, reopen):
    with (
        (args.output / "rollback-commands.jsonl").open("x", encoding="utf-8") as commands,
        gzip.open(args.output / "rollback-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "rollback-summary.csv").open("x", encoding="utf-8") as summary,
    ):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("layout", "comparison", "denominator", "numerator", "pairs", "metric",
                         "denominator_median", "numerator_median", "paired_ratio_median", "min_ratio", "max_ratio"))
        for layout in LAYOUTS:
            fixture = directory / layout
            fixture.mkdir()
            seed_record, database = seed(prior_scale, layout, fixture, commands, oracle)
            original = reopen["contents"](database, oracle)
            support["write_json"](args.output / f"{layout}-seed.json", {"stock": seed_record, "files": original})
            records = {profile: [] for profile in ORDER}
            for pair in range(1, args.pairs + 1):
                order = ORDER if pair % 2 else ORDER[::-1]
                for position, (arm, mode) in enumerate(order):
                    print(f"{layout}: {arm} {mode}, pair {pair}/{args.pairs}", flush=True)
                    before = reopen["contents"](database, oracle)
                    oracle["require"](before == original, "seed changed before observation")
                    record = observe(binaries[arm], layout, mode, database, commands, oracle)
                    after = reopen["contents"](database, oracle)
                    oracle["require"](after == original, "rollback changed the main or WAL bytes")
                    records[arm, mode].append(record)
                    print(json.dumps(record | {"layout": layout, "arm": arm, "pair": pair, "position": position,
                                               "files_before": before, "files_after": after},
                                     sort_keys=True, allow_nan=False), file=raw, flush=True)
            summarize(writer, layout, args.pairs, records)
            summary.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_source", "candidate_source", "prior_build", "candidate_build", "scratch", "output", "probe"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    parser.add_argument("--pairs", type=int, choices=(3, 5), default=5)
    args = parser.parse_args()
    support = runpy.run_path(str(args.repo / SUPPORT))
    reopen = runpy.run_path(str(args.repo / REOPEN))
    helper = args.repo / support["HELPER"]
    oracle = runpy.run_path(str(helper))
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    require(command(("uname", "-m")) == "arm64" and command(("uname", "-s")) == "Darwin", "non-native host")
    require(args.prior_source != args.candidate_source and args.prior_build != args.candidate_build and args.scratch.is_dir(),
            "need distinct source and Release trees, and an existing scratch parent")
    require(not command(("git", "status", "--porcelain"), args.prior_source), "baseline source differs from HEAD")
    prior_scale = args.prior_build / "glifistore_reference_scale"
    seed_fingerprint = oracle["binary_manifest"](prior_scale)
    source, fixture = stock_fixture(args, oracle)
    inputs = {"runner": Path(__file__), "probe": args.probe, "stock_fixture": source,
              "scale_oracle": helper, "adapter": args.repo / support["ADAPTER"],
              "support": args.repo / SUPPORT, "reopen": args.repo / REOPEN}
    input_sha = {name: digest(path) for name, path in inputs.items()}
    args.output.mkdir()
    fixture_path = args.output / "stock-fixture.inc"
    fixture_path.write_text(fixture, encoding="utf-8")
    with TemporaryDirectory(prefix="rollback-control-", dir=args.scratch) as fresh:
        directory = Path(fresh)
        binaries, arms = {}, {}
        for arm in ARMS:
            binaries[arm], arms[arm] = link(args, arm, directory, fixture, support, oracle)
        old, new = (arms[arm] for arm in ARMS)
        require(old["revision"] == new["revision"] and old["release"] == new["release"],
                "Release configurations or base revisions differ")
        require(old["binary"]["linkage"].splitlines()[1:] == new["binary"]["linkage"].splitlines()[1:],
                "probe linkage differs")
        environment = {
            "started": datetime.now().astimezone().isoformat(),
            "host": command(("sw_vers",)),
            "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")),
            "rows": ROWS, "columns": COLUMNS, "pairs": args.pairs, "layouts": LAYOUTS,
            "modes": MODES, "arms": arms, "seed_binary": seed_fingerprint, "input_sha256": input_sha,
            "generated_fixture_sha256": digest(fixture_path),
            "boundary": "seventeen stock BEGIN/UPDATE/rollback intervals per owner; rejected duplicate CREATE warms exact accounting, six point and six window calls prime read state, optional six JOIN calls outside timer; exact postrollback point each iteration",
            "file_cache": "same preseeded fixture hashed before and after each trial; no OS cache flush",
        }
        provenance = args.output / "rollback-environment.json"
        support["write_json"](provenance, environment)
        collect(args, binaries, prior_scale, directory, support, oracle, reopen)
        for arm in ARMS:
            build = getattr(args, arm + "_build")
            info = arms[arm]
            require(info["binary"] == oracle["binary_manifest"](binaries[arm]), "probe changed during measurement")
            require(info["archives"] == {name: digest(build / name) for name in support["ARCHIVES"]}, "archives changed")
            require(info["compile_commands_sha256"] == digest(build / "compile_commands.json"), "compiler commands changed")
            require(info["source_manifest_sha256"] == digest(args.output / f"{arm}-source-sha256.txt"), "manifest changed")
            require(support["source_manifest"](Path(info["source"]), command, digest) ==
                    (args.output / f"{arm}-source-sha256.txt").read_text(encoding="utf-8"), "source changed")
        require(seed_fingerprint == oracle["binary_manifest"](prior_scale), "seed executable changed")
        require(input_sha == {name: digest(path) for name, path in inputs.items()}, "collection inputs changed")
        environment["finished"] = datetime.now().astimezone().isoformat()
        support["write_json"](provenance, environment)


if __name__ == "__main__":
    main()
