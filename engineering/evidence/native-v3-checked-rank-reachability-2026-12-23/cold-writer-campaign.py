#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Paired same-mode cold first round and warm prepared-writer controls."""

import argparse
import json
from pathlib import Path
import runpy
import statistics
import subprocess
import tempfile


PROFILES = tuple((rows, 64, clients) for rows in (10_000, 100_000) for clients in (1, 8))
ARMS = ("prior-ordinary", "candidate-ordinary", "prior-group-cow", "candidate-group-cow", "reference")
RATIOS = (("candidate-ordinary", "prior-ordinary"), ("candidate-group-cow", "prior-group-cow"),
          ("candidate-group-cow", "candidate-ordinary"), ("candidate-group-cow", "reference"))


def selected_mode(arm):
    return arm if arm == "reference" else arm.split("-", 1)[1]


def values(record):
    normalized = CONTRACT["point_values"](record)
    prepare = record["prepare_samples_ns"]
    clients = record["participants"]
    normalized.update({
        "cold_prepare_max_ns": max(prepare[:clients]),
        "cold_prepare_median_ns": statistics.median(prepare[:clients]),
        "warm_prepare_p50_ns": CONTRACT["percentile"](prepare[clients:], 0.5),
        "warm_prepare_p95_ns": CONTRACT["percentile"](prepare[clients:], 0.95),
    })
    return normalized


def validate(record, profile, arm):
    return CONTRACT["validate_point"](record, profile, selected_mode(arm))


def summary(records):
    for arm in ("prior-group-cow", "candidate-group-cow"):
        CONTRACT["require"](any(record["generation_after"] - record["generation_before"] < profile[1]
                                 for (profile, _, selected), record in records.items()
                                 if selected == arm and profile[2] == 8),
                            f"the {arm} candidate never exercised grouped publication")
    return CONTRACT["render"](records, PROFILES, ARMS, ("rows", "operations", "participants"),
                              validate, values, RATIOS)


def write_report(records):
    medians = {}
    for profile in PROFILES:
        for arm in ARMS:
            observations = [values(validate(records[(profile, repeat, arm)], profile, arm))
                            for repeat in range(CONTRACT["REPEATS"])]
            medians[(profile, arm)] = {name: CONTRACT["maybe_median"]([row[name] for row in observations])
                                       for name in observations[0]}
    report = ["# Prima preparazione a catalogo freddo e scritture raggruppate", "",
              "Confronto appaiato sulle stesse modalità fisiche, con 5 ripetizioni, 64 aggiornamenti e oracoli",
              "completi sulle celle e sulla riapertura. La prima tornata comprende esattamente il numero di",
              "writer ammessi; la mediana delle tornate successive esclude quella preparazione iniziale.",
              "Il throughput completo comprende la preparazione, la pubblicazione e il checkpoint.", "",
              "| Righe | Writer | Modalità | Preparazione fredda max mediana (ms) | Preparazione calda P50 (µs) | Op/s | RSS picco (MiB) | Generazioni |",
              "| ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: |"]
    for profile in PROFILES:
        for arm in ARMS:
            result = medians[(profile, arm)]
            generations = result["physical_generations"] if result["physical_generations"] != "" else "—"
            report.append(f"| {profile[0]} | {profile[2]} | {arm} | {result['cold_prepare_max_ns']/1e6:.3f} | "
                          f"{result['warm_prepare_p50_ns']/1e3:.3f} | {result['operations_per_second']:.2f} | "
                          f"{result['peak_rss_bytes']/2**20:.3f} | {generations} |")
    report += ["", "Le modalità ordinary e group-cow conservano lo stesso significato in entrambe le versioni.",
               "La latenza di preparazione del riferimento comprende il suo gate di scrittura; la metrica di",
               "throughput completo conserva i confini equivalenti. Lo stato di cache iniziale descrive un",
               "catalogo appena aperto, senza pretendere di svuotare le cache del sistema operativo.",
               "Le osservazioni grezze mantengono tutte le distribuzioni, gli esiti e la telemetria di processo.", ""]
    return "\n".join(report)


def verify(directory, contract):
    environment = json.loads((directory / "cold-writer-environment.json").read_text(encoding="utf-8"))
    CONTRACT["require"](CONTRACT["digest"](contract) == environment["contract"]["sha256"], "contract differs")
    CONTRACT["require"](CONTRACT["digest"](contract.with_name("group_cow_probe.cpp")) ==
                        environment["probe"]["sha256"], "native probe differs")
    CONTRACT["require"](CONTRACT["digest"](Path(__file__)) == environment["runner"]["sha256"], "runner differs")
    records = CONTRACT["read_records"](directory, "cold-writer-raw.jsonl")
    CONTRACT["require"](summary(records) == (directory / "cold-writer-summary.csv").read_text(encoding="utf-8"),
                        "paired statistics replay differs")
    CONTRACT["require"](write_report(records) == (directory / "cold-writer-results.md").read_text(encoding="utf-8"),
                        "human-readable report differs")
    commands = [json.loads(line) for line in (directory / "cold-writer-commands.jsonl").read_text(encoding="utf-8").splitlines()]
    CONTRACT["require"](len(commands) == len(records), "invocation inventory differs")
    found = set()
    for command in commands:
        key = (tuple(command["profile"]), command["repeat"], command["arm"])
        found.add(key)
        profile, _, arm = key
        binary = "prior" if arm.startswith("prior-") else "candidate"
        expected = [environment["binaries"][binary]["path"], selected_mode(arm), *map(str, profile)]
        CONTRACT["require"](command["argv"][:-1] == expected, "invocation coordinates differ")
    CONTRACT["require"](found == set(records), "invocation and result identities differ")
    print(json.dumps({"offline_validation": "verified", "accepted": len(records)}, sort_keys=True))


def run(args):
    binaries = {name: getattr(args, name).resolve(strict=True) for name in ("prior", "candidate")}
    CONTRACT["require"](binaries["prior"] != binaries["candidate"], "distinct exact source executables required")
    contract = args.contract.resolve(strict=True)
    source = contract.with_name("group_cow_probe.cpp").resolve(strict=True)
    command = CONTRACT["command"]
    digest = CONTRACT["digest"]
    identities = {name: {"path": str(binary), "sha256": digest(binary), "linked": command("otool", "-L", str(binary))}
                  for name, binary in binaries.items()}
    environment = {
        "binaries": identities,
        "contract": {"path": str(contract), "sha256": digest(contract)},
        "probe": {"path": str(source), "sha256": digest(source)},
        "runner": {"path": str(Path(__file__).resolve()), "sha256": digest(Path(__file__))},
        "native_architecture": command("uname", "-m"), "os": command("sw_vers"),
        "hardware_model": command("sysctl", "-n", "hw.model"), "processor": command("sysctl", "-n", "machdep.cpu.brand_string"),
        "memory_bytes": int(command("sysctl", "-n", "hw.memsize")),
        "logical_cpus": int(command("sysctl", "-n", "hw.logicalcpu")),
        "compiler": command("xcrun", "clang++", "--version"),
        "profiles": PROFILES, "repeats": CONTRACT["REPEATS"], "arms": ARMS,
    }
    args.output.mkdir()
    (args.output / "cold-writer-environment.json").write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")
    records = {}
    with (args.output / "cold-writer-commands.jsonl").open("w", encoding="utf-8") as commands, \
            (args.output / "cold-writer-raw.jsonl").open("w", encoding="utf-8") as raw:
        for profile in PROFILES:
            for repeat in range(CONTRACT["REPEATS"]):
                rotation = repeat % len(ARMS)
                for arm in ARMS[rotation:] + ARMS[:rotation]:
                    binary = binaries["prior" if arm.startswith("prior-") else "candidate"]
                    with tempfile.TemporaryDirectory(prefix="cold-writer-", dir=args.scratch) as root:
                        argv = [str(binary), selected_mode(arm), *map(str, profile), str(Path(root) / "fixture")]
                        identity = {"profile": profile, "repeat": repeat, "arm": arm}
                        print(json.dumps({**identity, "argv": argv}), file=commands, flush=True)
                        observation = subprocess.run(argv, capture_output=True, text=True, timeout=360, check=True)
                        CONTRACT["require"](not observation.stderr.strip(), "unexpected native probe diagnostic")
                        record = validate(json.loads(observation.stdout), profile, arm)
                        records[(profile, repeat, arm)] = record
                        print(json.dumps({**identity, "record": record}), file=raw, flush=True)
                    print(f"cold writer {profile}, pair {repeat + 1}, {arm}", flush=True)
    CONTRACT["require"](all(digest(binary) == identities[name]["sha256"] for name, binary in binaries.items()),
                        "measured identity changed")
    (args.output / "cold-writer-summary.csv").write_text(summary(records), encoding="utf-8")
    (args.output / "cold-writer-results.md").write_text(write_report(records), encoding="utf-8")
    verify(args.output, contract)


def main():
    global CONTRACT
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="action", required=True)
    measure = actions.add_parser("run")
    inspect = actions.add_parser("verify")
    for action in (measure, inspect):
        action.add_argument("--contract", type=Path, required=True)
        action.add_argument("--output", type=Path, required=True)
    for argument in ("prior", "candidate", "scratch"):
        measure.add_argument(f"--{argument}", type=Path, required=True)
    args = parser.parse_args()
    CONTRACT = runpy.run_path(str(args.contract.resolve(strict=True)))
    if args.action == "run":
        run(args)
    else:
        verify(args.output, args.contract)


if __name__ == "__main__":
    main()
