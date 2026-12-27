# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record serial paired keyed DELETE observations with an independent fixture digest."""

import argparse
import csv
from hashlib import sha256
import json
from pathlib import Path
from statistics import median
import subprocess


POSITIONS = ("first", "middle", "last", "miss")
ORDERS = (
    ("before", "after", "reference"),
    ("after", "reference", "before"),
    ("reference", "before", "after"),
    ("before", "reference", "after"),
    ("reference", "after", "before"),
    ("after", "before", "reference"),
)
DURABILITY = {"synchronous": 2, "fullfsync": 1, "checkpoint_fullfsync": 1, "wal_autocheckpoint": 0}
METRICS = (
    "prepare_ns", "commit_ns", "checkpoint_ns", "commit_and_checkpoint_ns", "total_ns",
    "wal_bytes_after_commit", "main_bytes_after_close", "peak_before_verification_bytes", "peak_rss_bytes",
)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def fixture_for(mode, rows, position, layout, sql_temperature):
    physical_key = dict(first=1, middle=(rows + 1) // 2, last=rows, miss=rows + 1)[position]
    indirect = layout == "indirect"
    affected = int(position != "miss")
    key = rows + 1 - physical_key if affected and indirect else physical_key
    digest = 0xcbf29ce484222325
    mask = (1 << 64) - 1
    prime = 1099511628211
    for survivor in range(1, rows + 1):
        if survivor != key:
            original = rows + 1 - survivor if indirect else survivor
            value = original % 997 - 498
            digest = ((digest ^ survivor) * prime) & mask
            digest = ((digest ^ (value & mask)) * prime) & mask
    return dict(record="fixture", workload="keyed_delete", mode=mode, rows=rows,
                position=position, layout=layout, sql_temperature=sql_temperature,
                warmup_executions=3 if sql_temperature == "warm" else 0,
                point_key=key, affected_rows=affected,
                surviving_rows=rows - affected, live_digest=digest,
                reopen_digest=digest if mode == "file" else None)


def check_configuration(config, backend, mode, args):
    require(config.get("record") == "configuration" and config.get("build_configuration") == "Release"
            and config.get("architecture") == "arm64" and config.get("native_workers") == 1
            and config.get("native_paged_rows") is False,
            f"unexpected Release configuration: {config!r}")
    expected = args.after_configure_revision if backend == "after" else args.before_configure_revision
    require(config.get("configure_revision") == expected, f"unexpected configured revision: {config!r}")
    if backend != "reference":
        return
    require(config.get("reference_version") == config.get("reference_header_version") == args.reference_version
            and config.get("reference_source_id") and config.get("reference_auxiliary_workers") == 0,
            f"unexpected reference configuration: {config!r}")
    if mode == "file":
        require(config.get("journal") == "wal"
                and all(config["pragmas"].get(key) == value for key, value in DURABILITY.items()),
                f"unexpected reference durability: {config!r}")
    else:
        require(config.get("journal") == "memory", f"unexpected reference memory journal: {config!r}")


def observe(args, backend, order, pair, expected_fixture):
    mode, rows, position, layout = (expected_fixture[key] for key in ("mode", "rows", "position", "layout"))
    engine = "sqlite" if backend == "reference" else "glifistore"
    binary = args.after if backend == "after" else args.before
    command = [str(binary), engine, mode, str(rows), position, layout, str(args.scratch)]
    if expected_fixture["sql_temperature"] == "warm":
        command.append("--warm")
    result = subprocess.run(command, capture_output=True, text=True, timeout=180, check=False)
    require(result.returncode == 0 and not result.stderr,
            f"failed probe {command!r}:\n{result.stderr}\n{result.stdout}")
    config, fixture, sample = map(json.loads, result.stdout.splitlines())
    check_configuration(config, backend, mode, args)
    require(all(fixture.get(key) == value for key, value in expected_fixture.items()),
            f"fixture failed exact verification: {fixture!r}")
    require(sample.get("record") == "sample" and sample.get("backend") == engine
            and sample.get("sample") == 1 and sample.get("verified") is True,
            f"invalid sample: {sample!r}")
    measured = {key: sample[f"point_{key}"] for key in
                ("prepare_ns", "commit_ns", "checkpoint_ns", "commit_and_checkpoint_ns")}
    for key in ("wal_bytes_after_commit", "main_bytes_after_close"):
        measured[key] = sample[key]
    for key in ("peak_before_verification_bytes", "peak_rss_bytes"):
        measured[key] = fixture[key]
    require(all(type(measured[key]) is int and measured[key] > 0 for key in
                ("prepare_ns", "commit_ns", "commit_and_checkpoint_ns", "peak_before_verification_bytes",
                 "peak_rss_bytes"))
            and measured["peak_rss_bytes"] >= measured["peak_before_verification_bytes"],
            f"invalid mutation time or process peak: {measured!r}")
    require(type(measured["main_bytes_after_close"]) is int and measured["main_bytes_after_close"] >= 0
            and bool(measured["main_bytes_after_close"]) == (mode == "file")
            and sample.get("wal_bytes_after_close") == 0, f"invalid final extents: {sample!r}")
    checkpoint = measured["checkpoint_ns"]
    wal = measured["wal_bytes_after_commit"]
    if mode == "file" and backend == "reference":
        require(type(checkpoint) is int and checkpoint > 0 and type(wal) is int and wal >= 0
                and (expected_fixture["affected_rows"] == 0 or wal > 0), f"invalid reference WAL: {sample!r}")
    else:
        require(checkpoint is None and (wal == 0 if mode == "file" else wal is None),
                f"unexpected checkpoint or WAL extent: {sample!r}")
    require(measured["commit_and_checkpoint_ns"] == measured["commit_ns"] + (checkpoint or 0),
            f"invalid retirement-inclusive time: {sample!r}")
    measured["total_ns"] = measured["prepare_ns"] + measured["commit_and_checkpoint_ns"]
    require(not any(args.scratch.iterdir()), f"probe left entries in {args.scratch}")
    return dict(pair=pair, backend=backend, order=order, command=command, configuration=config,
                fixture=fixture, measurements=measured, sample=sample)


def get_ratios(values, denominator):
    return median(value / comparison for value, comparison in zip(values, denominator))


def summarize(writer, pairs, fixture):
    dims = tuple(fixture[key] for key in ("mode", "rows", "position", "layout", "sql_temperature"))
    for metric in METRICS:
        values = {backend: [pair[backend]["measurements"][metric] for pair in pairs] for backend in ORDERS[0]}
        for backend, samples in values.items():
            if samples[0] is None:
                require(all(value is None for value in samples), f"inconsistent metric: {metric}")
                continue
            before, after = values["before"], values["after"]
            over_before = get_ratios(samples, before) if all(value for value in before) else None
            over_after = get_ratios(samples, after) if all(value for value in after) else None
            writer.writerow((*dims, metric, backend, len(samples), min(samples), median(samples), max(samples),
                             over_before, over_after))


def populations(args):
    modes = args.mode or ("memory", "file")
    sizes = args.rows or (1_000, 100_000)
    positions = args.position or POSITIONS
    for mode in dict.fromkeys(modes):
        for rows in dict.fromkeys(sizes):
            for layout in ("ordered", "indirect") if mode == "memory" and args.indirect else ("ordered",):
                for position in dict.fromkeys(positions):
                    yield mode, rows, position, layout, "cold"
    if args.warm:
        require("memory" in modes and 100_000 in sizes, "warm requires the ordered 100000-row memory fixture")
        for position in dict.fromkeys(positions):
            yield "memory", 100_000, position, "ordered", "warm"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, choices=range(1, 10), default=9)
    parser.add_argument("--mode", choices=("memory", "file"), action="append")
    parser.add_argument("--rows", type=int, choices=(1000, 100000), action="append")
    parser.add_argument("--position", choices=POSITIONS, action="append")
    parser.add_argument("--indirect", action="store_true")
    parser.add_argument("--warm", action="store_true", help="add the four warmed 100000-row memory cases")
    parser.add_argument("--reference-version", default="3.54.1")
    parser.add_argument("--before-configure-revision", default="unknown")
    parser.add_argument("--after-configure-revision", default="unknown")
    args = parser.parse_args()
    for name in ("before", "after", "scratch", "output"):
        setattr(args, name, getattr(args, name).resolve(strict=True))
    require(args.before.is_file() and args.after.is_file() and args.before != args.after
            and args.scratch.is_dir() and not any(args.scratch.iterdir())
            and args.output.is_dir() and args.scratch != args.output,
            "expected two adapters, an empty fixture directory and a separate output directory")
    fixtures = tuple(populations(args))
    with (args.output / "binary-identity.json").open("x", encoding="utf-8") as identities:
        json.dump({name: dict(path=str(getattr(args, name)), sha256=sha256(getattr(args, name).read_bytes()).hexdigest())
                   for name in ("before", "after")}, identities, indent=2)
        identities.write("\n")
    with (args.output / "paired.jsonl").open("x", encoding="utf-8") as raw, \
            (args.output / "summary.csv").open("x", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("mode", "rows", "position", "layout", "sql_temperature", "metric", "backend",
                         "samples", "min", "median", "max", "median_paired_over_before",
                         "median_paired_over_after"))
        for mode, rows, position, layout, sql_temperature in fixtures:
            expected_fixture = fixture_for(mode, rows, position, layout, sql_temperature)
            pairs = []
            for index in range(args.pairs):
                order = ORDERS[index % len(ORDERS)]
                pair = {backend: observe(args, backend, order, index + 1, expected_fixture) for backend in order}
                pairs.append(pair)
                for backend in order:
                    print(json.dumps(pair[backend]), file=raw)
                raw.flush()
            summarize(writer, pairs, expected_fixture)
            stream.flush()
            print(f"{mode}/{rows}/{layout}/{sql_temperature}/{position}: {len(pairs)} verified triples", flush=True)


if __name__ == "__main__":
    main()
