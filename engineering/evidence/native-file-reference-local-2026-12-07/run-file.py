#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run only file-backed comparisons, one timed process at a time."""

import argparse
import csv
from importlib.util import module_from_spec, spec_from_file_location
from itertools import permutations, product
import json
import os
from pathlib import Path
from statistics import median
import subprocess
import sys
from tempfile import TemporaryDirectory

VERSION = "3.54.1"
SOURCE_ID = "2026-10-16 14:45:20 555e07ef33f69a0957d24d8e555b702464a131d6f1607f4c3c1e4551e8e6ca76"
STATS = ("min", "median", "max")
DURABILITY = {"synchronous": 2, "fullfsync": 1, "checkpoint_fullfsync": 1, "wal_autocheckpoint": 0}
SMALL_AND_LARGE = (1_000, 100_000)


def load(path):
    spec = spec_from_file_location(path.stem, path)
    driver = module_from_spec(spec)
    spec.loader.exec_module(driver)
    return driver


def run(*command, extra=None, **options):
    return subprocess.run(command, env={**os.environ, **(extra or {})},
                          timeout=300, check=True, text=True, **options)


def checked_file_configuration(config, args, size, width, page_bytes):
    assert config["configure_revision"] == args.revision, config
    assert config["configure_dirty_state"] == "false" and config["build_configuration"] == "Release", config
    assert config["performance_configuration_eligible"] and not config["instrumented"], config
    assert config["sqlite_version"] == config["sqlite_header_version"] == VERSION, config
    assert (config["mode"], config["rows"], config["samples"]) == ("file", size, width), config
    assert config["glifistore_workers"] == 1, config
    pragmas = config["sqlite_pragmas"]
    assert config["sqlite_journal_mode"] == "wal" and pragmas["page_size"] == page_bytes, config
    assert all(pragmas[name] == value for name, value in DURABILITY.items()), config


def stock(args):
    driver = load(args.drivers / "stock/run-stock.py")
    cohorts = [(4096, n) for n in (1_000, 10_000, 50_000, 100_000)] + [(16_384, 100_000)]
    with (args.output / "raw.jsonl").open("x") as raw, (args.output / "summary.csv").open("x") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("reference_page_bytes", "rows", "mode", "workload", "metric", "pairs",
                         *(f"{name}_{stat}" for name, stat in product(("native", "reference", "ratio"), STATS))))
        for (page_bytes, rows), workload in product(cohorts, ("bulk", "point-update")):
            executable = (args.binary / "glifistore_sqlite_comparison" if page_bytes == 4096
                          else args.tools / "page-size-comparison")
            command = [executable, "--rows", str(rows), "--samples", "9", "--mode", "file",
                       "--directory", args.scratch]
            if workload == "point-update":
                command.extend(("--workload", workload))
            result = run(*command, extra={"GLIFISTORE_AUDIT_REFERENCE_PAGE_BYTES": str(page_bytes)},
                         capture_output=True)
            assert not result.stderr, result.stderr
            config, *records = map(json.loads, result.stdout.splitlines())
            checked_file_configuration(config, args, rows, 9, page_bytes)
            assert config["batch_rows"] == 128, config
            print(result.stdout, end="", file=raw, flush=True)
            observations = [item for item in records if item["record"] == "sample"]
            assert len(observations) == 18, records
            writer.writerows((page_bytes, *row) for row in driver.summarize(observations, 9, rows, "file", workload))
            stream.flush()
            assert not any(args.scratch.iterdir())
            print(f"stock {page_bytes} {rows} {workload}: 9 verified pairs", flush=True)


def reads(args):
    run(sys.executable, args.drivers / "reads/run.py", args.tools / "warm-reads", args.scratch,
        args.output, "--pairs", "7", "--population", "file-1000", "--population", "file-100000",
        "--reference-version", VERSION)


def writes(args):
    driver = load(args.drivers / "writes/run-writes.py")
    driver.HERE = args.tools
    driver.MATRIX = {key: (name, ("file",), rows) for key, (name, _, rows) in driver.MATRIX.items()}

    def execute(command):
        return run(*command, capture_output=True)

    driver.execute = execute
    driver.run_pairs(argparse.Namespace(scratch=args.scratch, output=args.output, pairs=7,
                                        configure_revision=args.revision, reference_version=VERSION),
                     driver.MATRIX)


def lifecycle(args):
    fields = ("create_prepare_ns", "create_commit_ns", "create_checkpoint_ns", "create_total_ns",
              "mixed_prepare_ns", "rollback_ns", "mixed_rollback_total_ns")
    with (args.output / "raw.jsonl").open("x") as raw, (args.output / "summary.csv").open("x") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("rows", "metric", "pairs",
                         *(f"{name}_{stat}" for name, stat in product(("native", "reference", "ratio"), STATS))))
        for rows in SMALL_AND_LARGE:
            result = run(args.tools / "lifecycle-check", "--mode", "file", "--rows", str(rows),
                         "--samples", "9", "--directory", args.scratch, capture_output=True)
            assert not result.stderr, result.stderr
            config, *samples = map(json.loads, result.stdout.splitlines())
            checked_file_configuration(config, args, rows, 9, 4096)
            assert len(samples) == 18 and all(row["record"] == "lifecycle_sample" and row["verified"]
                                              for row in samples), samples
            groups = [[row for row in samples if row["backend"] == name] for name in ("glifistore", "sqlite")]
            assert all([row["sample"] for row in group] == list(range(1, 10)) for group in groups)
            for field in fields:
                left, right = ([row[field] for row in group] for group in groups)
                assert min(left + right) >= 0
                paired = [r / l for l, r in zip(left, right) if l > 0] if field != "create_commit_ns" else []
                stats = [function(values) if values else "" for values in (left, right, paired)
                         for function in (min, median, max)]
                writer.writerow((rows, field, 9, *stats))
            print(result.stdout, end="", file=raw, flush=True)
            assert not any(args.scratch.iterdir())
            print(f"lifecycle {rows}: 9 verified pairs", flush=True)


def text_keys(args):
    root = args.evidence / "native-text-primary-local-2026-12-06"
    driver = load(root / "run-campaign.py")
    paths = []
    probes = {"reads": "reads/text-reads", "writes": "writes/text-key-writes", "lifecycle": "lifecycle/lifecycle"}
    for phase, probe in probes.items():
        executable = args.tools / probe
        path = args.output / f"{phase}.jsonl"
        paths.append(path)
        with path.open("x") as raw:
            for rows, shape in product(SMALL_AND_LARGE, driver.SHAPES):
                with TemporaryDirectory(dir=args.scratch) as name:
                    cohort = Path(name)
                    fixtures = driver.prepare_lifecycle(executable, shape, rows, cohort) if phase == "lifecycle" else {}
                    for pair, order in enumerate(driver.arm_orders(phase, rows, 8, False), 1):
                        for arm in order:
                            if phase == "lifecycle":
                                result = driver.lifecycle_observation(executable, arm, shape, rows, fixtures[arm])
                            else:
                                with TemporaryDirectory(dir=cohort) as process_dir:
                                    observe = driver.read_observation if phase == "reads" else driver.write_observation
                                    result = observe(executable, arm, "file", shape, rows, Path(process_dir))
                                if phase == "writes" and arm == "reference":
                                    assert result["reference_version"] == VERSION, result
                                    assert result["reference_source_id"] == SOURCE_ID, result
                            print(json.dumps(dict(phase=phase, mode="file", shape=shape, rows=rows, pair=pair,
                                                  arm=arm, order=order, observation=result)), file=raw, flush=True)
                print(f"text {phase} {shape} {rows}: 8 verified pairs", flush=True)
    summary = load(root / "summarize.py")
    summary.summarize(summary.observations(paths), args.output / "summary.csv")


def scale(args):
    driver = load(args.evidence / "native-matched-reference-local-2026-12-06/run-scale.py")
    full_queries = driver.QUERIES
    with (args.output / "raw.jsonl").open("x") as raw, (args.output / "summary.csv").open("x") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("mode", "rows", "columns", "metric", "unit", "engine", "samples", *STATS,
                         "paired_reference_over_engine_median"))
        shapes = ((100_000, 3), (100_000, 30), (500_000, 3), (1_000_000, 3))
        for rows, columns in shapes:
            reduced = rows == 1_000_000
            executable = (args.tools / "scale-limit" / "reference-scale" if reduced
                          else args.binary / "glifistore_reference_scale")
            driver.QUERIES = full_queries - {"equi_join"} if reduced else full_queries
            probe = argparse.Namespace(binary=executable, reference_version=VERSION)
            trials = []
            for repeat, order in enumerate(permutations(driver.ENGINES), 1):
                with TemporaryDirectory(dir=args.scratch) as name:
                    results = {engine: driver.observe(probe, Path(name), "durable", rows, columns, engine, repeat,
                                                       order) for engine in order}
                    assert results["reference"]["sql_source_id"] == SOURCE_ID, results
                    for query in driver.QUERIES:
                        signatures = {(entry["queries"][query]["digest"], entry["queries"][query]["rows"])
                                      for entry in results.values()}
                        assert len(signatures) == 1, (rows, columns, query, signatures)
                    for entry in results.values():
                        print(json.dumps(entry), file=raw, flush=True)
                    trials.append(results)
            driver.summarize(writer, ("durable", rows, columns), trials)
            stream.flush()
            print(f"scale {rows} x {columns}: 6 verified triples", flush=True)


def main():
    phases = {"stock": stock, "reads": reads, "writes": writes, "lifecycle": lifecycle,
              "text-keys": text_keys, "scale": scale}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("work", type=Path)
    parser.add_argument("--only", choices=phases)
    args = parser.parse_args()
    args.source = args.source.resolve(strict=True)
    args.work = args.work.resolve(strict=True)
    args.revision = (args.work / "revision").read_text().strip()
    args.binary, args.tools, args.scratch = (args.work / name for name in ("release", "tools", "data"))
    args.evidence = args.source / "engineering/evidence"
    args.drivers = args.evidence / "native-reference-comparison-local-2026-12-05"
    assert not any(args.scratch.iterdir())
    sys.dont_write_bytecode = True
    for name in ((args.only,) if args.only else phases):
        args.output = args.work / "results" / name
        args.output.mkdir()
        phases[name](args)
        assert not any(args.scratch.iterdir())


if __name__ == "__main__":
    main()
