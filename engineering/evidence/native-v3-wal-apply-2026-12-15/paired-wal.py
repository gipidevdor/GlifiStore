#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Collect paired durable V3 commit phases from the same native stock fixture."""

import argparse
import csv
from datetime import datetime
import gzip
import json
from pathlib import Path
import runpy
import subprocess
from statistics import median
from tempfile import TemporaryDirectory


PRIOR = "engineering/evidence/native-v3-binding-reuse-2026-12-15/candidate-source-sha256.txt"
SUPPORT = "engineering/evidence/native-v3-inline-text-2026-12-15/paired-text.py"
ARMS = ("prior", "candidate")
SHAPES = (("delta", 1_000, 3, 5), ("delta", 100_000, 30, 5), ("consolidated", 100_000, 30, 5))


def durable_trial(args, oracle, binary, engine, rows, columns, commands):
    require, number = (oracle[name] for name in ("require", "number"))
    with TemporaryDirectory(prefix="native-wal-", dir=args.scratch) as fresh:
        fixture = Path(fresh)
        argv = [str(binary), engine, "durable", "single", str(rows), str(columns), str(fixture / "trial")]
        paged = engine == "consolidated"
        if paged:
            argv.append("--paged-consolidation")
        print(json.dumps(argv), file=commands, flush=True)
        process = subprocess.run(argv, capture_output=True, text=True, timeout=360)
        require(process.returncode == 0 and not process.stderr.strip(),
                f"{argv!r}: status {process.returncode}\n{process.stdout}\n{process.stderr}")
        trial = oracle["checked_json"](process.stdout)
        oracle["validate_scale"](trial, engine, "durable", rows, columns, False, fixture)
        require(trial["status"] == "ok", "unexpected durable commit limit")
        require(trial.get("paged_consolidation", False) is paged, "wrong placement profile")
        if paged:
            require(trial["consolidation_worker_mode"] == "automatic", "wrong worker admission")
        trial["scratch_allocated_bytes"] = number(oracle["allocation"](fixture), "allocated bytes", 1)
        return trial


def metrics(trial):
    result = {key: trial[key] for key in ("rss_bytes", "peak_rss_bytes", "main_bytes", "scratch_allocated_bytes")}
    for name in ("open", "load", "commit", "consolidate", "rollback", "reopen"):
        phase = trial["phases"][name]
        if phase is not None:
            result[f"{name}_ns"] = phase["ns"]
            result[f"{name}_peak_rss_bytes"] = phase["peak_rss_bytes"]
    return result


def collect(args, binaries, oracle):
    with (
        (args.output / "wal-commands.jsonl").open("x", encoding="utf-8") as commands,
        gzip.open(args.output / "wal-raw.jsonl.gz", "xt", encoding="utf-8") as raw,
        (args.output / "wal-summary.csv").open("x", encoding="utf-8") as summary,
    ):
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("engine", "rows", "columns", "pairs", "metric", "prior_median",
                         "candidate_median", "paired_candidate_over_prior", "min_paired_ratio", "max_paired_ratio"))
        for engine, rows, columns, pairs in SHAPES:
            observations = {arm: [] for arm in ARMS}
            for repeat in range(1, pairs + 1):
                order = ARMS if repeat % 2 else ARMS[::-1]
                for arm in order:
                    print(f"{engine} {rows} × {columns} pair {repeat}/{pairs} {arm}", flush=True)
                    trial = durable_trial(args, oracle, binaries[arm], engine, rows, columns, commands)
                    observations[arm].append(metrics(trial))
                    record = trial | {"arm": arm, "repeat": repeat, "pair_order": order}
                    print(json.dumps(record, sort_keys=True, allow_nan=False, separators=(",", ":")),
                          file=raw, flush=True)
            for name in observations["prior"][0]:
                prior, current = ([sample[name] for sample in observations[arm]] for arm in ARMS)
                ratios = [after / before for before, after in zip(prior, current)]
                writer.writerow((engine, rows, columns, pairs, name, median(prior), median(current), median(ratios),
                                 min(ratios), max(ratios)))
            summary.flush()


def attest(arm, build, binary, support, oracle):
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    root = Path(command(("git", "rev-parse", "--show-toplevel"), build)).resolve()
    release = oracle["check_release"](root, binary)
    require(command(("lipo", "-archs", str(binary))) == "arm64", f"{arm} binary is not native arm64")
    archive_digests = {name: digest(build / name) for name in support["ARCHIVES"]}
    manifest = support["source_manifest"](root, command, digest)
    return {
        "source": str(root),
        "revision": command(("git", "rev-parse", "HEAD"), root),
        "release": release,
        "archive_sha256": archive_digests,
        "binary": oracle["binary_manifest"](binary),
    }, manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "prior_build", "candidate_build", "scratch", "output"):
        parser.add_argument("--" + name.replace("_", "-"), required=True, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    support = runpy.run_path(str(args.repo / SUPPORT))
    helper = args.repo / support["HELPER"]
    oracle = runpy.run_path(str(helper))
    command, digest, require = (oracle[name] for name in ("command", "sha", "require"))
    require(command(("uname", "-m")) == "arm64" and command(("uname", "-s")) == "Darwin",
            "the paired run requires native Apple arm64")
    require(args.prior_build != args.candidate_build and args.scratch.is_dir(),
            "need two distinct Release trees and an existing scratch parent")
    builds = {arm: getattr(args, arm + "_build") for arm in ARMS}
    binaries = {arm: builds[arm] / "glifistore_reference_scale" for arm in ARMS}
    identities = {arm: attest(arm, builds[arm], binaries[arm], support, oracle) for arm in ARMS}
    arms = {arm: identities[arm][0] for arm in ARMS}
    require(arms["prior"]["source"] != arms["candidate"]["source"], "Release builds share a source")
    require(arms["prior"]["release"] == arms["candidate"]["release"], "paired Release flags differ")
    require(arms["prior"]["binary"]["linkage"].splitlines()[1:] ==
            arms["candidate"]["binary"]["linkage"].splitlines()[1:], "binary dynamic linkage differs")

    args.output.mkdir()
    prior_manifest = args.repo / PRIOR
    require(identities["prior"][1] == prior_manifest.read_text(encoding="utf-8"),
            "the concrete prior tree differs from the accepted binding source")
    for arm in ARMS:
        manifest = args.output / f"{arm}-source-sha256.txt"
        manifest.write_text(identities[arm][1], encoding="utf-8")
    inputs = {"runner": Path(__file__), "scale_oracle": helper, "support": args.repo / SUPPORT,
              "prior_manifest": prior_manifest}
    environment = {
        "started": datetime.now().astimezone().isoformat(),
        "host": command(("sw_vers",)),
        "cpu": command(("sysctl", "-n", "machdep.cpu.brand_string")),
        "memory_bytes": int(command(("sysctl", "-n", "hw.memsize"))),
        "toolchain": command((arms["prior"]["release"]["CMAKE_CXX_COMPILER"], "--version")),
        "shapes": SHAPES,
        "mode": "durable",
        "layout": "single",
        "arms": arms,
        "input_sha256": {name: digest(path) for name, path in inputs.items()},
    }
    output = args.output / "wal-environment.json"
    support["write_json"](output, environment)
    collect(args, binaries, oracle)
    for arm in ARMS:
        require(attest(arm, builds[arm], binaries[arm], support, oracle) == identities[arm],
                f"{arm} binary, archives or source changed during collection")
    require(environment["input_sha256"] == {name: digest(path) for name, path in inputs.items()},
            "the collection inputs changed")
    environment["finished"] = datetime.now().astimezone().isoformat()
    support["write_json"](output, environment)


if __name__ == "__main__":
    main()
