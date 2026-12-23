#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Paired bounded mixed primary predicate writer waves on one durable table."""

import argparse
import csv
import hashlib
import io
import json
import math
from pathlib import Path
import platform
import statistics
import subprocess
import tempfile


PROFILES = tuple((rows, 32, writers, shape) for rows in (10_000, 100_000)
                 for writers in (1, 2, 4, 8) for shape in ("steady", "stale"))
ARMS = ("prior-ordinary", "candidate-automatic", "candidate-ordinary", "candidate-explicit", "reference")
REPEATS = 3
RATIOS = (("candidate-automatic", "prior-ordinary"),
          ("candidate-automatic", "candidate-ordinary"),
          ("candidate-explicit", "candidate-automatic"),
          ("candidate-automatic", "reference"))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    checksum = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            checksum.update(chunk)
    return checksum.hexdigest()


def command(*argv):
    return subprocess.check_output(argv, text=True, timeout=30).strip()


def selected_mode(arm):
    return arm if arm == "reference" else arm.split("-", 1)[1]


def validate(record, profile, arm):
    rows, updates, writers, shape = profile
    stale = shape == "stale"
    structural = 2 * updates // writers if stale else 0
    mode = selected_mode(arm)
    require(record["mode"] == mode and record["rows"] == rows and record["operations"] == updates and
            record["participants"] == writers and record["stale"] == stale and record["oracle"] == "verified",
            "probe workload or oracle differs")
    for key in ("prepare_samples_ns", "commit_samples_ns", "submission_samples_ns", "operation_samples_ns"):
        require(len(record[key]) == updates and all(isinstance(value, int) and value > 0 for value in record[key]),
                f"invalid measured distribution {key}")
    for commit, submitted, operation in zip(record["commit_samples_ns"], record["submission_samples_ns"],
                                            record["operation_samples_ns"]):
        require(operation >= submitted >= commit, "per-operation boundaries differ")
    require(len(record["membership_samples_ns"]) == updates // writers and
            all(isinstance(value, int) and value >= 0 for value in record["membership_samples_ns"]),
            "membership timing distribution differs")
    require(0 < record["acknowledgement_ns"] <= record["total_ns"] and
            0 < record["checkpoint_ns"] <= record["total_ns"] - record["acknowledgement_ns"] and
            record["reopen_ns"] > 0 and record["main_bytes"] > 0 and
            record["wal_before_checkpoint_bytes"] >= 0 and 0 <= record["conflicts"] <= updates,
            "invalid time, extent or retry bound")
    if arm == "reference":
        require(record["generation_before"] is None and record["generation_after"] is None and
                record["conflicts"] == 0, "reference must not report native generations or hidden retry")
    else:
        generation = record["generation_after"] - record["generation_before"] - structural
        require(updates // writers <= generation <= updates, "native physical generation bound differs")
        if writers == 1 or mode == "ordinary":
            require(generation == updates, "ordinary or singleton native commits must each publish once")
        if arm.startswith("candidate-"):
            require(record["conflicts"] == 0, "candidate admitted disjoint predicate rebase conflicted")
    metrics = record["process_metrics"]
    require(metrics["scope"] == "self_process" and metrics["wall_ns"] == record["total_ns"] and
            0 < metrics["current_rss_bytes"] <= metrics["peak_rss_bytes"] and metrics["disk_write_bytes"] >= 0,
            "invalid native process metrics")
    return record


def percentile(values, proportion):
    return sorted(values)[math.ceil(len(values) * proportion) - 1]


def measures(record, profile):
    _, updates, writers, shape = profile
    structural = 2 * updates // writers if shape == "stale" else 0
    metrics = record["process_metrics"]
    physical = (None if record["generation_after"] is None else
                record["generation_after"] - record["generation_before"])
    result = {
        "ack_ns": record["acknowledgement_ns"], "total_ns": record["total_ns"],
        "ack_updates_per_s": updates * 1e9 / record["acknowledgement_ns"],
        "durable_updates_per_s": updates * 1e9 / record["total_ns"],
        "durable_all_mutations_per_s": (updates + structural) * 1e9 / record["total_ns"],
        "checkpoint_ns": record["checkpoint_ns"], "reopen_ns": record["reopen_ns"],
        "membership_ns": sum(record["membership_samples_ns"]),
        "wal_before_checkpoint_bytes": record["wal_before_checkpoint_bytes"],
        "main_bytes": record["main_bytes"], "conflicts": record["conflicts"],
        "physical_generations": physical,
        "update_generations": None if physical is None else physical - structural,
        "peak_rss_bytes": metrics["peak_rss_bytes"], "current_rss_bytes": metrics["current_rss_bytes"],
        "disk_write_bytes": metrics["disk_write_bytes"], "disk_read_bytes": metrics["disk_read_bytes"],
    }
    for metric in ("prepare", "commit", "submission", "operation"):
        for suffix, q in (("p50", 0.50), ("p95", 0.95), ("p99", 0.99)):
            result[f"{metric}_{suffix}_ns"] = percentile(record[f"{metric}_samples_ns"], q)
    return result


def get_observations(records):
    observations = {}
    for profile in PROFILES:
        for arm in ARMS:
            samples = [measures(validate(records[(profile, repeat, arm)], profile, arm), profile)
                       for repeat in range(REPEATS)]
            observations[(profile, arm)] = {key: statistics.median([sample[key] for sample in samples])
                                             if samples[0][key] is not None else None for key in samples[0]}
    return observations


def summary(records):
    medians = get_observations(records)
    output = io.StringIO(newline="")
    first = next(iter(medians.values()))
    writer = csv.DictWriter(output, fieldnames=["rows_per_table", "updates", "writers", "membership", "arm", *first],
                            lineterminator="\n")
    writer.writeheader()
    for (profile, arm), result in medians.items():
        writer.writerow(dict(zip(("rows_per_table", "updates", "writers", "membership"), profile)) |
                        {"arm": arm} | result)
    return output.getvalue()


def ratios(records):
    output = io.StringIO(newline="")
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(["rows_per_table", "updates", "writers", "membership", "numerator", "denominator",
                     "paired_ack_throughput_ratio", "paired_full_throughput_ratio", "paired_peak_rss_ratio",
                     "paired_commit_p99_ratio", "paired_operation_p99_ratio", "paired_write_ratio"])
    for profile in PROFILES:
        for numerator, denominator in RATIOS:
            comparisons = []
            for repeat in range(REPEATS):
                a = measures(records[(profile, repeat, numerator)], profile)
                b = measures(records[(profile, repeat, denominator)], profile)
                comparisons.append([a[key] / b[key] for key in ("ack_updates_per_s", "durable_updates_per_s",
                                                               "peak_rss_bytes", "commit_p99_ns", "operation_p99_ns",
                                                               "disk_write_bytes")])
            writer.writerow([*profile, numerator, denominator, *map(statistics.median, zip(*comparisons))])
    return output.getvalue()


def report(records):
    medians = get_observations(records)
    text = ["# Pubblicazione raggruppata di UPDATE e DELETE sulla stessa tabella", "",
            "Una tabella di tre BIGINT, 32 mutazioni alternate DELETE e UPDATE su intervalli disgiunti di sei chiavi (tre presenti e tre assenti), 3 ripetizioni appaiate.",
            "La tabella riporta le mediane delle osservazioni e dei quantili calcolati per ripetizione.",
            "I retry sono serializzati e misurati dopo il completamento di tutti i primi tentativi.",
            "I writer alternano DELETE e UPDATE. Lo scenario stale inserisce e cancella una riga indipendente",
            "dopo ogni tornata di preparazione, prima del commit. Il riferimento usa il proprio gate di scrittura",
            "seriale; le mutazioni e gli oracoli restano equivalenti. Le misure iniziano su catalogo riaperto e",
            "comprendono la preparazione, le mutazioni strutturali, l'acknowledgement e il checkpoint finale.",
            "I profili native mantengono il default durevole dei piccoli checkpoint. Automatico, individuale ed esplicito selezionano la sola ammissione del gruppo.",
            "RSS di picco del processo fino al checkpoint, inclusa la costruzione del fixture; la verifica completa",
            "della tabella avviene fuori dal tempo misurato e viene ripetuta dopo riapertura.", "",
            "| Righe | Writer | Scenario | Profilo | Submission→ack P50 (ms) | Commit P95 (ms) | Mutazioni/s prima del checkpoint | Mutazioni/s completi | Checkpoint (ms) | RSS picco (MiB) | Conflitti | Generazioni principali | WAL pre-checkpoint (KiB) |",
            "| ---: | ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |"]
    for (profile, arm), result in medians.items():
        physical = "—" if result["update_generations"] is None else f'{result["update_generations"]:g}'
        text.append(f"| {profile[0]} | {profile[2]} | {profile[3]} | {arm} | "
                    f'{result["submission_p50_ns"]/1e6:.3f} | {result["commit_p95_ns"]/1e6:.3f} | '
                    f'{result["ack_updates_per_s"]:.2f} | {result["durable_updates_per_s"]:.2f} | '
                    f'{result["checkpoint_ns"]/1e6:.3f} | {result["peak_rss_bytes"]/2**20:.2f} | '
                    f'{result["conflicts"]:g} | {physical} | {result["wal_before_checkpoint_bytes"]/1024:.2f} |')
    text += ["", "Le generazioni delle mutazioni principali escludono le due mutazioni strutturali di ogni tornata stale. Il throughput",
             "delle sole mutazioni principali comprende comunque quelle mutazioni; la tabella CSV riporta anche il throughput di",
             "tutte le mutazioni. Le latenze per commit del riferimento e di GlifiStore hanno confini distinti",
             "perché il riferimento esegue il proprio BEGIN/mutazione dentro l'attesa serializzata di submission.",
             "Il rapporto appaiato usa ogni osservazione con la stessa coordinata e ripetizione.", ""]
    return "\n".join(text)


def record_key(entry):
    return tuple(entry["profile"]), entry["repeat"], entry["arm"]


def check_inventory(records, commands):
    expected = {(profile, repeat, arm) for profile in PROFILES for repeat in range(REPEATS) for arm in ARMS}
    require(set(records) == expected and len(commands) == len(expected) and
            {record_key(command) for command in commands} == expected, "paired observation inventory differs")
    for profile, repeat, arm in expected:
        validate(records[(profile, repeat, arm)], profile, arm)
    for arm in ("candidate-automatic", "candidate-explicit"):
        require(any(records[(profile, repeat, arm)]["generation_after"] -
                    records[(profile, repeat, arm)]["generation_before"] < profile[1]
                    for profile in PROFILES if profile[2] == 8 and profile[3] == "steady"
                    for repeat in range(REPEATS)), f"{arm} never reached grouped publication")
    require(any(record["wal_before_checkpoint_bytes"] > 0 for key, record in records.items()
                if key[2] == "candidate-automatic"), "deferred mode never retained an acknowledged prefix")


def verify(directory, probe):
    environment = json.loads((directory / "adaptive-group-environment.json").read_text())
    require(environment["runner_sha256"] == digest(Path(__file__)) and
            environment["probe_sha256"] == digest(probe), "source digest changed")
    require(tuple(map(tuple, environment["profiles"])) == PROFILES and
            tuple(environment["arms"]) == ARMS and environment["repeats"] == REPEATS,
            "campaign coordinate contract differs")
    entries = [json.loads(line) for line in (directory / "adaptive-group-raw.jsonl").read_text().splitlines()]
    records = {record_key(entry): entry["result"] for entry in entries}
    require(len(entries) == len(records), "duplicate raw observation")
    commands = [json.loads(line) for line in (directory / "adaptive-group-commands.jsonl").read_text().splitlines()]
    check_inventory(records, commands)
    for entry in commands:
        profile, _, arm = record_key(entry)
        binary = "prior" if arm.startswith("prior-") else "candidate"
        require(entry["argv"][:-1] == [environment["binaries"][binary]["path"], selected_mode(arm),
                                        *map(str, profile)] and
                entry["binary_sha256"] == environment["binaries"][binary]["sha256"], "command identity differs")
    for filename, render in (("adaptive-group-summary.csv", summary), ("adaptive-group-ratios.csv", ratios),
                             ("adaptive-group-results.md", report)):
        require((directory / filename).read_text() == render(records), f"{filename} replay differs")
    print(f"verified {len(records)} observations, all cells, paired inventory and statistics replay", flush=True)


def run(args):
    prior = args.prior.resolve(strict=True)
    candidate = args.candidate.resolve(strict=True)
    binaries = {"prior": prior, "candidate": candidate}
    args.output.mkdir()
    environment = {
        "runner_sha256": digest(Path(__file__)), "probe_sha256": digest(args.probe),
        "binaries": {name: {"path": str(binary), "sha256": digest(binary), "dependencies": command("otool", "-L", str(binary))}
                     for name, binary in binaries.items()},
        "system": platform.uname()._asdict(), "os": command("sw_vers"),
        "cpu": command("sysctl", "-n", "machdep.cpu.brand_string"),
        "memory_bytes": int(command("sysctl", "-n", "hw.memsize")),
        "compiler": command("xcrun", "clang++", "--version"),
        "reference_version": command("/opt/homebrew/opt/sqlite/bin/sqlite3", "--version"),
        "profiles": PROFILES, "repeats": REPEATS, "arms": ARMS,
    }
    (args.output / "adaptive-group-environment.json").write_text(json.dumps(environment, indent=2) + "\n")
    records = {}
    commands = []
    with (args.output / "adaptive-group-raw.jsonl").open("w") as raw, \
            (args.output / "adaptive-group-commands.jsonl").open("w") as invocations:
        for profile in PROFILES:
            for repeat in range(REPEATS):
                rotation = repeat % len(ARMS)
                for arm in ARMS[rotation:] + ARMS[:rotation]:
                    binary = "prior" if arm.startswith("prior-") else "candidate"
                    with tempfile.TemporaryDirectory(prefix="adaptive-group-", dir=args.scratch) as root:
                        argv = [str(binaries[binary]), selected_mode(arm), *map(str, profile), str(Path(root) / "fixture")]
                        invocation = {"profile": profile, "repeat": repeat, "arm": arm, "argv": argv,
                                      "binary_sha256": environment["binaries"][binary]["sha256"]}
                        commands.append(invocation)
                        invocations.write(json.dumps(invocation) + "\n")
                        invocations.flush()
                        completed = subprocess.run(argv, capture_output=True, text=True, timeout=180, check=False)
                        require(completed.returncode == 0,
                                f"{profile} {arm} failed ({completed.returncode}): {completed.stderr.strip()}")
                        require(not completed.stderr, "unexpected native probe stderr")
                        result = validate(json.loads(completed.stdout), profile, arm)
                        records[(profile, repeat, arm)] = result
                        raw.write(json.dumps({"profile": profile, "repeat": repeat, "arm": arm, "result": result}) + "\n")
                        raw.flush()
                        print(f"{len(records)} {profile} repeat={repeat} {arm} conflicts={result['conflicts']}", flush=True)
    check_inventory(records, commands)
    for name, binary in binaries.items():
        require(digest(binary) == environment["binaries"][name]["sha256"], "linked binary changed during measurement")
    for filename, render in (("adaptive-group-summary.csv", summary), ("adaptive-group-ratios.csv", ratios),
                             ("adaptive-group-results.md", report)):
        (args.output / filename).write_text(render(records))
    verify(args.output, args.probe)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("run", "verify"))
    parser.add_argument("--probe", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--prior", type=Path)
    parser.add_argument("--candidate", type=Path)
    parser.add_argument("--scratch", type=Path)
    args = parser.parse_args()
    if args.action == "run":
        require(args.prior and args.candidate and args.scratch, "run requires both binary identities and scratch")
        run(args)
    else:
        verify(args.output, args.probe)


if __name__ == "__main__":
    main()
