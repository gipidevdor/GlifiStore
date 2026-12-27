#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Paired native bulk staging and automatic COW measurements with offline recount."""

import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

PROFILES = ((10_000, 30), (100_000, 30), (400_000, 30), (1_000_000, 30))
ARMS = (
    ("prior-default", "prior", "bulk-default"),
    ("candidate-default", "candidate", "bulk-default"),
    ("candidate-ordinary", "candidate", "bulk-ordinary"),
    ("prior-cow", "prior", "bulk-cow"),
    ("candidate-cow", "candidate", "bulk-cow"),
    ("reference", "candidate", "bulk-reference"),
)
REPEATS = 3
FIELDS = (
    "rows", "columns", "arm", "samples", "load_ms", "ack_ms", "checkpoint_ms",
    "durable_ms", "total_ms", "reopen_ms", "peak_rss_mib", "post_commit_wal_bytes",
    "commit_write_mib", "main_file_mib", "paired_ack_ratio_to_prior",
    "paired_durable_ratio_to_prior", "paired_peak_rss_ratio_to_prior",
    "paired_commit_write_ratio_to_prior",
)


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def digest(path):
    checksum = hashlib.sha256()
    with Path(path).open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            checksum.update(chunk)
    return checksum.hexdigest()


def valid_integer(value, minimum=0):
    return type(value) is int and value >= minimum


def metrics(record, wall):
    require(record["scope"] == "self_process" and record["wall_ns"] == wall and
            valid_integer(wall, 1), "process measurement boundary differs")
    require(valid_integer(record["current_rss_bytes"], 1) and
            valid_integer(record["peak_rss_bytes"], record["current_rss_bytes"]), "invalid RSS observation")
    for key in ("disk_write_bytes", "disk_read_bytes", "cpu_total_ns", "block_input_ops", "block_output_ops"):
        require(valid_integer(record[key]), f"invalid process counter {key}")


def validate(sample):
    arm, repeat = sample["arm"], sample["repeat"]
    record = sample["record"]
    modes = {name: mode for name, _, mode in ARMS}
    profile = (record["rows"], record["columns"])
    require(profile in PROFILES and arm in modes and 0 <= repeat < REPEATS, "unexpected measured profile")
    require(record["mode"] == modes[arm] and record["oracle"] == "all-cells-verified",
            "mode or all-cell reopen oracle differs")
    for key in ("load_ns", "commit_ns", "durable_ns", "total_ns", "reopen_ns", "main_bytes"):
        require(valid_integer(record[key], 1), f"invalid observation {key}")
    for key in ("checkpoint_ns", "wal_before_checkpoint_bytes"):
        require(valid_integer(record[key]), f"invalid observation {key}")
    require(record["commit_ns"] + record["checkpoint_ns"] <= record["durable_ns"] and
            record["load_ns"] + record["durable_ns"] <= record["total_ns"], "incompatible measurement phases")
    metrics(record["process_metrics"], record["total_ns"])
    metrics(record["commit_metrics"], record["durable_ns"])
    wal = record["wal_before_checkpoint_bytes"]
    if arm == "reference":
        require(wal > 0 and record["checkpoint_ns"] > 0, "reference WAL is missing")
    else:
        require(wal == 0, "native immediate-retirement mode retained WAL bytes")
    return profile, arm, repeat


def observations(samples):
    by_key = {}
    for sample in samples:
        key = validate(sample)
        require(key not in by_key, "duplicate paired observation")
        by_key[key] = sample["record"]
    expected = {(profile, arm, repeat) for profile in PROFILES for arm, _, _ in ARMS for repeat in range(REPEATS)}
    require(set(by_key) == expected, "paired profile matrix differs")
    return by_key


def summarize(samples):
    records = observations(samples)
    output = io.StringIO(newline="")
    writer = csv.DictWriter(output, fieldnames=FIELDS, lineterminator="\n")
    writer.writeheader()
    for profile in PROFILES:
        for arm, _, _ in ARMS:
            runs = [records[profile, arm, repeat] for repeat in range(REPEATS)]
            def median(key, scale=1):
                return statistics.median(run[key] for run in runs) / scale
            def resource(boundary, key):
                return statistics.median(run[boundary][key] for run in runs) / (1024 * 1024)
            row = dict(rows=profile[0], columns=profile[1], arm=arm, samples=REPEATS,
                       load_ms=median("load_ns", 1e6), ack_ms=median("commit_ns", 1e6),
                       checkpoint_ms=median("checkpoint_ns", 1e6), durable_ms=median("durable_ns", 1e6),
                       total_ms=median("total_ns", 1e6), reopen_ms=median("reopen_ns", 1e6),
                       peak_rss_mib=resource("process_metrics", "peak_rss_bytes"),
                       post_commit_wal_bytes=median("wal_before_checkpoint_bytes"),
                       commit_write_mib=resource("commit_metrics", "disk_write_bytes"),
                       main_file_mib=median("main_bytes", 1024 * 1024))
            if arm.startswith("candidate-"):
                prior = "prior-cow" if arm == "candidate-cow" else "prior-default"
                base = [records[profile, prior, repeat] for repeat in range(REPEATS)]
                row.update(
                    paired_ack_ratio_to_prior=statistics.median(c["commit_ns"] / p["commit_ns"] for c, p in zip(runs, base)),
                    paired_durable_ratio_to_prior=statistics.median(c["durable_ns"] / p["durable_ns"] for c, p in zip(runs, base)),
                    paired_peak_rss_ratio_to_prior=statistics.median(
                        c["process_metrics"]["peak_rss_bytes"] / p["process_metrics"]["peak_rss_bytes"]
                        for c, p in zip(runs, base)),
                    paired_commit_write_ratio_to_prior=statistics.median(
                        c["commit_metrics"]["disk_write_bytes"] / p["commit_metrics"]["disk_write_bytes"]
                        for c, p in zip(runs, base)),
                )
            writer.writerow({name: f"{value:.9f}" if isinstance(value, float) else value for name, value in row.items()})
    return output.getvalue()


def report(summary):
    rows = list(csv.DictReader(io.StringIO(summary)))
    lines = [
        "# Bulk staged-owner release and automatic large COW", "",
        "Matched single-writer transactions on 30 nonnullable integer columns. Each source and option",
        "has three fresh-process observations at each of 10,000, 100,000, 400,000 and 1,000,000 rows.",
        "All cells are checked after the explicit checkpoint and reopen. The external reference uses",
        "its existing matched durable WAL setup. The prior and candidate default, and both explicit COW",
        "options, are measured in matched pairs. The candidate forced-ordinary control disables automatic COW.",
        "Times and memory are medians, with acknowledgement and checkpoint shown independently.",
        "The complete durable interval includes both operations and their intervening extent check.",
        "RSS is the process high-water mark at the end of the timed interval, including setup; verification",
        "and reopen occur afterward. Requested retirement remains part of the complete durable cost.", "",
        "| Rows | Arm | Load (ms) | Acknowledgement (ms) | Checkpoint (ms) | Durable (ms) | Total (ms) | Reopen (ms) |",
        "| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    def fmt(row, field):
        return f"{float(row[field]):,.3f}"
    for row in rows:
        fields = [fmt(row, key) for key in ("load_ms", "ack_ms", "checkpoint_ms", "durable_ms", "total_ms", "reopen_ms")]
        lines.append("| " + " | ".join([f"{int(row['rows']):,}", row['arm'], *fields]) + " |")
    lines += ["", "| Rows | Arm | Peak RSS (MiB) | Retained WAL (bytes) | Process-attributed durable interval writes (MiB) | Main file (MiB) |",
              "| ---: | --- | ---: | ---: | ---: | ---: |"]
    for row in rows:
        fields = [fmt(row, "peak_rss_mib"), f"{int(float(row['post_commit_wal_bytes'])):,}",
                  fmt(row, "commit_write_mib"), fmt(row, "main_file_mib")]
        lines.append("| " + " | ".join([f"{int(row['rows']):,}", row['arm'], *fields]) + " |")
    lines += ["", "| Rows | Candidate arm | Paired acknowledgement ratio | Paired durable ratio | Paired peak RSS ratio | Paired commit write ratio |",
              "| ---: | --- | ---: | ---: | ---: | ---: |"]
    for row in rows:
        if row["arm"].startswith("candidate-"):
            fields = [fmt(row, key) for key in ("paired_ack_ratio_to_prior", "paired_durable_ratio_to_prior", "paired_peak_rss_ratio_to_prior", "paired_commit_write_ratio_to_prior")]
            lines.append("| " + " | ".join([f"{int(row['rows']):,}", row['arm'], *fields]) + " |")
    lines += ["", "Ratios are medians of repetition-matched candidate divided by prior observations.",
              "Raw observations, exact commands, executable identities and native environment are retained.",
              "The candidate forced ordinary is paired with the prior default. Native metadata policy and storage",
              "bytes are qualified separately by the native fault witness. Physical media",
              "durability qualification is independent of these local performance observations.", ""]
    return "\n".join(lines)


def command(*args):
    return subprocess.check_output(args, text=True).strip()


def run(args):
    destination = args.output.resolve()
    destination.mkdir(parents=True, exist_ok=False)
    binaries = {"prior": args.prior.resolve(), "candidate": args.candidate.resolve()}
    environment = dict(profiles=PROFILES, arms=ARMS, repeats=REPEATS,
                       prior_sha256=digest(binaries["prior"]), candidate_sha256=digest(binaries["candidate"]),
                       prior_path=str(binaries["prior"]), candidate_path=str(binaries["candidate"]),
                       probe_source_sha256=digest(Path(__file__).with_name("bulk-consumption-probe.cpp")),
                       runner_sha256=digest(Path(__file__)),
                       machine=command("uname", "-m"), os_build=command("sw_vers", "-buildVersion"),
                       os_version=command("sw_vers", "-productVersion"),
                       hardware=command("sysctl", "-n", "hw.model"),
                       cpu=command("sysctl", "-n", "machdep.cpu.brand_string"),
                       reference=command("/opt/homebrew/opt/sqlite/bin/sqlite3", "--version"),
                       schedule="cyclic permutation by profile and repetition; one process at a time")
    (destination / "bulk-consumption-environment.json").write_text(json.dumps(environment, indent=2) + "\n")
    samples = []
    with (destination / "bulk-consumption-raw.jsonl").open("w") as raw, \
         (destination / "bulk-consumption-commands.jsonl").open("w") as commands:
        for index, profile in enumerate(PROFILES):
            for repeat in range(REPEATS):
                turn = (index + repeat) % len(ARMS)
                for arm, source, mode in ARMS[turn:] + ARMS[:turn]:
                    with tempfile.TemporaryDirectory(prefix="bulk-consumption-fixture-", dir=args.scratch) as root:
                        argv = [str(binaries[source]), mode, *(str(value) for value in profile), str(Path(root) / "fixture")]
                        result = subprocess.run(argv, capture_output=True, text=True, timeout=180, check=True)
                        require(not result.stderr, f"unexpected diagnostics for {arm}: {result.stderr}")
                        sample = dict(arm=arm, repeat=repeat, record=json.loads(result.stdout))
                        validate(sample)
                        commands.write(json.dumps(dict(profile=profile, arm=arm, repeat=repeat, argv=argv)) + "\n")
                        commands.flush()
                        raw.write(json.dumps(sample, sort_keys=True) + "\n")
                        raw.flush()
                        samples.append(sample)
                    print(f"Accepted {profile[0]}x{profile[1]} {arm} repeat {repeat+1}", flush=True)
    require(all(digest(binary) == environment[f"{source}_sha256"] for source, binary in binaries.items()),
            "benchmark executable bytes changed during campaign")
    summary = summarize(samples)
    (destination / "bulk-consumption-summary.csv").write_text(summary)
    (destination / "bulk-consumption-results.md").write_text(report(summary))
    print(f"Accepted {len(samples)} observations", flush=True)


def verify(destination):
    records = [json.loads(line) for line in (destination / "bulk-consumption-raw.jsonl").read_text().splitlines()]
    environment = json.loads((destination / "bulk-consumption-environment.json").read_text())
    commands = [json.loads(line) for line in (destination / "bulk-consumption-commands.jsonl").read_text().splitlines()]
    require(tuple(map(tuple, environment["profiles"])) == PROFILES and
            tuple(map(tuple, environment["arms"])) == ARMS and environment["repeats"] == REPEATS,
            "campaign environment profile declaration differs")
    require(environment["probe_source_sha256"] == digest(Path(__file__).with_name("bulk-consumption-probe.cpp")) and
            environment["runner_sha256"] == digest(Path(__file__)), "retained reproduction sources differ")
    require(len(records) == len(commands), "command inventory differs from raw observations")
    modes = {arm: (source, mode) for arm, source, mode in ARMS}
    for observation, invocation in zip(records, commands):
        profile, arm, repeat = validate(observation)
        source, mode = modes[arm]
        require(tuple(invocation["profile"]) == profile and invocation["arm"] == arm and
                invocation["repeat"] == repeat and
                invocation["argv"][:4] == [environment[f"{source}_path"], mode, *map(str, profile)] and
                len(invocation["argv"]) == 5, "saved native command differs from its observation")
    actual = summarize(records)
    expected = (destination / "bulk-consumption-summary.csv").read_text()
    require(actual == expected, "offline summary replay differs")
    require(report(actual) == (destination / "bulk-consumption-results.md").read_text(),
            "offline report replay differs")
    print(f"Verified {len(records)} observations and {len(PROFILES) * len(ARMS)} summaries")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    execute = sub.add_parser("run")
    for name in ("prior", "candidate", "scratch", "output"):
        execute.add_argument(f"--{name}", type=Path, required=True)
    check = sub.add_parser("verify")
    check.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.action == "run":
        run(args)
    else:
        verify(args.output)


if __name__ == "__main__":
    main()
