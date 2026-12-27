#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Pair checked three-way relational queries on copies of one committed fixture."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import shutil
import statistics
import subprocess
import tempfile


PROFILES = (
    (128, "narrow", 31),
    (128, "nullable", 21),
    (10_000, "narrow", 31),
    (10_000, "medium", 9),
    (10_000, "wide", 7),
    (100_000, "narrow", 31),
    (100_000, "wide", 5),
)
LAYOUTS = ("delta", "consolidated", "reference")
ARMS = (("prior", "delta"), ("candidate", "delta"), ("prior", "consolidated"),
        ("candidate", "consolidated"), ("reference", "reference"))
REPEATS = 5
SIDECARS = ("", ".wal", "-wal", "-shm")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def fixture_paths(path):
    return [Path(str(path) + suffix) for suffix in SIDECARS if Path(str(path) + suffix).is_file()]


def fixture_digests(path):
    return {str(entry)[len(str(path)):]: digest(entry) for entry in fixture_paths(path)}


def checked_record(record, profile, layout):
    rows, name, iterations = profile
    count = min(rows, {"narrow": 32, "nullable": 32, "medium": 512, "wide": 4096}[name])
    require(record["layout"] == layout and record["profile"] == name and record["rows"] == rows,
            "probe workload mismatches its declared profile")
    require(record["first"] == (rows - count) // 2 + 1 and record["matches"] == count and
            record["iterations"] == iterations and record["warmups"] == 2 and
            record["checked_rows"] == (iterations + 3) * count,
            "independent checked row count mismatches profile")
    require(isinstance(record["warm_ns"], list) and len(record["warm_ns"]) == iterations and
            all(type(value) is int and value > 0 for value in record["warm_ns"]),
            "invalid warm duration samples")
    for key in ("open_ns", "cold_ns", "rss_before_bytes", "peak_before_bytes"):
        require(type(record[key]) is int and record[key] > 0, f"invalid {key}")
    process = record["process"]
    require(process["scope"] == "self_process" and process["wall_ns"] >= record["cold_ns"] +
            sum(record["warm_ns"]) and process["peak_rss_bytes"] >= record["peak_before_bytes"] and
            process["peak_rss_bytes"] >= process["current_rss_bytes"] > 0 and
            process["cpu_total_ns"] == process["cpu_user_ns"] + process["cpu_system_ns"],
            "invalid native process measurement boundary")
    for key in ("disk_write_bytes", "disk_read_bytes", "cpu_total_ns"):
        require(type(process[key]) is int and process[key] >= 0, f"invalid process {key}")
    return record


def summarize(records):
    indexed = {}
    for row in records:
        profile = (row["rows"], row["profile"], row["iterations"])
        arm = (row["revision"], row["layout"])
        require(profile in PROFILES and arm in ARMS and type(row["pair"]) is int and
                0 <= row["pair"] < REPEATS, "unadmitted raw arm")
        checked_record(row, profile, arm[1])
        key = (profile, arm, row["pair"])
        require(key not in indexed, "duplicate paired arm")
        indexed[key] = row
    require(len(indexed) == len(PROFILES) * len(ARMS) * REPEATS, "incomplete paired profile inventory")
    result = []
    for profile in PROFILES:
        for arm in ARMS:
            pairs = [indexed[profile, arm, n] for n in range(REPEATS)]
            warm = [statistics.median(row["warm_ns"]) for row in pairs]
            cold = [row["cold_ns"] for row in pairs]
            peak = [row["process"]["peak_rss_bytes"] for row in pairs]
            peak_delta = [row["process"]["peak_rss_bytes"] - row["peak_before_bytes"] for row in pairs]
            prior = [statistics.median(indexed[profile, ("prior", arm[1]), n]["warm_ns"])
                     for n in range(REPEATS)] if arm[0] == "candidate" else warm
            reference = [statistics.median(indexed[profile, ("reference", "reference"), n]["warm_ns"])
                         for n in range(REPEATS)]
            speedup = [a / b for a, b in zip(prior, warm)]
            result.append({
                "rows": profile[0], "profile": profile[1], "revision": arm[0], "layout": arm[1],
                "pairs": REPEATS, "iterations": profile[2], "checked_rows_per_observation": pairs[0]["checked_rows"],
                "warm_median_ns": statistics.median(warm), "warm_min_median_ns": min(warm),
                "warm_max_median_ns": max(warm), "cold_median_ns": statistics.median(cold),
                "open_median_ns": statistics.median(row["open_ns"] for row in pairs),
                "peak_rss_median_bytes": statistics.median(peak),
                "peak_rss_growth_median_bytes": statistics.median(peak_delta),
                "write_bytes_median": statistics.median(row["process"]["disk_write_bytes"] for row in pairs),
                "paired_speedup_median": statistics.median(speedup), "paired_speedup_min": min(speedup),
                "paired_speedup_max": max(speedup),
                "reference_time_over_arm_median": statistics.median(r / s for r, s in zip(reference, warm)),
            })
    return result


def write_outputs(directory, records):
    summary = summarize(records)
    with (directory / "packed-join-summary.csv").open("w", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=list(summary[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(summary)
    return summary



def report(directory, summary):
    environment = json.loads((directory / "packed-join-environment.json").read_text())
    def duration(ns):
        return f"{ns / 1000:.3f}"

    def mib(size):
        return f"{size / (1024 ** 2):.3f}"

    lines = [
        "# JOIN a tre relazioni con intermedi BIGINT nativi",
        "",
        f"Revisione precedente `{environment['prior_source']}`.",
        f"Manifesto candidato misurato `{environment['candidate_source_sha256']}`.",
        "",
        "Le misure utilizzano copie esatte del database preparato e chiuso da un processo separato.",
        "La query restituisce gli identificativi della relazione principale e due fattori delle",
        "dimensioni, con ordinamento per identificativo. Il probe verifica ciascuna cella e",
        "ciascuna etichetta attraverso una formula indipendente. Il profilo `nullable` contiene",
        "un'espressione CASE di controllo che conserva la descrizione nullable del risultato",
        "derivato. Gli altri profili proiettano direttamente colonne BIGINT nonnullable.",
        "",
        "Ogni osservazione misura l'apertura, la prima query, due riscaldamenti verificati",
        "e una serie di chiamate ripetute con gli stessi parametri. Il tempo di esecuzione",
        "termina quando il risultato owning è disponibile. La verifica del risultato avviene",
        "dopo il cronometro. Il picco RSS è quello dell'intero processo di query, che include",
        "l'apertura e la validazione della risposta. Le scritture attribuite comprendono l'intera",
        "sequenza di query e verifiche dopo l'apertura. I file di setup sono esclusi da questo",
        "processo. Ogni profilo contiene cinque serie appaiate con ordine di esecuzione ruotato.",
        "",
        "La mediana dei tempi warm di ciascuna serie precede la mediana delle cinque serie.",
        "Minimo e massimo descrivono la dispersione delle mediane per serie. La velocità relativa",
        "è la mediana dei rapporti appaiati precedente/candidato per la stessa rappresentazione.",
        "Il riferimento usa il proprio adapter con preparazione nativa per ciascuna chiamata.",
        "",
        "[Osservazioni](packed-join-raw.jsonl) · [Tabella numerica](packed-join-summary.csv) ·",
        "[Comandi](packed-join-commands.jsonl) · [Ambiente e digest](packed-join-environment.json)",
        "",
        "| Righe sorgente | Profilo | Revisione | Layout | Apertura µs | Prima query µs | Warm µs, mediana | Min–max µs | Picco RSS MiB | Crescita picco MiB | Scritture MiB | Accelerazione appaiata |",
        "| ---: | --- | --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |",
    ]
    for value in summary:
        warm = duration(value["warm_median_ns"])
        spread = duration(value["warm_min_median_ns"]) + "–" + duration(value["warm_max_median_ns"])
        speedup = f"{value['paired_speedup_median']:.3f}×" if value["revision"] == "candidate" else "—"
        fields = [str(value["rows"]), value["profile"], value["revision"], value["layout"],
                  duration(value["open_median_ns"]), duration(value["cold_median_ns"]), warm, spread,
                  mib(value["peak_rss_median_bytes"]), mib(value["peak_rss_growth_median_bytes"]),
                  mib(value["write_bytes_median"]), speedup]
        lines.append("| " + " | ".join(fields) + " |")
    lines.extend(["", "Le osservazioni delimitano il beneficio del nuovo proprietario fisico e",
                  "dell'esecuzione tipizzata nelle forme ammesse. Il confronto integrato comprende",
                  "anche gli altri cambiamenti della stessa revisione. Il profilo a parametri ripetuti",
                  "mantiene distinti il riutilizzo del range verificato, la prima lettura e l'esecuzione",
                  "su intervalli più ampi. La pianificazione generale e il riordino delle JOIN rimangono",
                  "obblighi separati.", ""])
    (directory / "packed-join-results.md").write_text("\n".join(lines))


def run(args):
    output = args.output.resolve()
    require(not output.exists(), "accepted report location must be new")
    output.mkdir()
    prior, candidate = args.prior.resolve(), args.candidate.resolve()
    commands = []
    records = []
    fixtures = []

    def invoke(command):
        completed = subprocess.run([str(x) for x in command], check=True, text=True, capture_output=True,
                                   timeout=180)
        commands.append({"argv": [str(x) for x in command], "stderr": completed.stderr})
        return json.loads(completed.stdout)

    with tempfile.TemporaryDirectory(prefix="packed-join-fixtures.", dir=args.scratch) as staged:
        folder = Path(staged)
        for rows in sorted({profile[0] for profile in PROFILES}):
            for layout in LAYOUTS:
                path = folder / f"seed-{rows}-{layout}.db"
                result = invoke([prior, "seed", layout, rows, "narrow", 1, path])
                require(result == {"seed_rows": rows}, "seed oracle rejected fixture")
                files = fixture_digests(path)
                require("" in files and (layout == "reference" or ".wal" in files),
                        "required bound main/WAL fixture files are missing")
                fixtures.append({"rows": rows, "layout": layout, "sha256": files})
        for profile_index, profile in enumerate(PROFILES):
            rows, name, iterations = profile
            for pair in range(REPEATS):
                rotate = (profile_index + pair) % len(ARMS)
                arms = ARMS[rotate:] + ARMS[:rotate]
                for revision, layout in arms:
                    seed = folder / f"seed-{rows}-{layout}.db"
                    path = folder / f"trial-{profile_index}-{pair}-{revision}-{layout}.db"
                    original = fixture_digests(seed)
                    for entry in fixture_paths(seed):
                        shutil.copyfile(entry, Path(str(path) + str(entry)[len(str(seed)):]))
                    require(fixture_digests(path) == original, "copied fixture byte identity mismatch")
                    binary = candidate if revision == "candidate" else prior
                    record = checked_record(invoke([binary, "query", layout, rows, name, iterations, path]),
                                            profile, layout)
                    record.update({"revision": revision, "pair": pair, "fixture_sha256": original})
                    records.append(record)
                    require(fixture_digests(seed) == original, "seed owner changed during the query arm")
                    for trial in folder.glob(path.name + "*"):
                        if trial.is_file():
                            trial.unlink()
                print(f"accepted packed JOIN profile {rows}/{name}, pair {pair + 1}/{REPEATS}", flush=True)
    for filename, rows in (("packed-join-raw.jsonl", records), ("packed-join-commands.jsonl", commands)):
        with (output / filename).open("w") as stream:
            for row in rows:
                stream.write(json.dumps(row, sort_keys=True) + "\n")
    environment = {
        "prior_binary_sha256": digest(prior), "candidate_binary_sha256": digest(candidate),
        "prior_source": args.prior_source, "candidate_source_sha256": args.candidate_source,
        "profiles": PROFILES, "repeats": REPEATS, "fixtures": fixtures,
        "host": subprocess.check_output(["sw_vers"], text=True),
        "machine": subprocess.check_output(["sysctl", "-n", "hw.model", "machdep.cpu.brand_string",
                                              "hw.memsize"], text=True),
        "probe_source_sha256": digest(args.probe_source.resolve()),
        "reference_library_sha256": digest(Path("/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib")),
    }
    (output / "packed-join-environment.json").write_text(json.dumps(environment, indent=2) + "\n")
    summary = write_outputs(output, records)
    report(output, summary)
    verify(output)


def verify(directory):
    records = [json.loads(row) for row in (directory / "packed-join-raw.jsonl").read_text().splitlines()]
    actual = summarize(records)
    with (directory / "packed-join-summary.csv").open(newline="") as source:
        stored = list(csv.DictReader(source))
    require(stored == [{key: str(value) for key, value in row.items()} for row in actual],
            "stored summary differs from independent recomputation")
    environment = json.loads((directory / "packed-join-environment.json").read_text())
    fixtures = {(row["rows"], row["layout"]): row["sha256"] for row in environment["fixtures"]}
    for record in records:
        require(record["fixture_sha256"] == fixtures[record["rows"], record["layout"]],
                "raw arm fixture digests differ from recorded seed")
    print(f"{len(records)} packed JOIN observations independently validated", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="mode", required=True)
    execute = sub.add_parser("run")
    for name in ("prior", "candidate", "scratch", "output", "probe-source"):
        execute.add_argument(f"--{name}", type=Path, required=True)
    execute.add_argument("--prior-source", required=True)
    execute.add_argument("--candidate-source", required=True)
    check = sub.add_parser("verify")
    check.add_argument("directory", type=Path)
    args = parser.parse_args()
    if args.mode == "run":
        run(args)
    else:
        verify(args.directory)


if __name__ == "__main__":
    main()
