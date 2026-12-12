#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Validate the paired native V3 scale campaign and render its report."""

from __future__ import annotations

import argparse
from collections import defaultdict
import csv
from fractions import Fraction
import gzip
import json
from pathlib import Path
from statistics import median


DIRECTORY = Path(__file__).resolve().parent
SHAPES = ((10_000, 30), (100_000, 30), (300_000, 30), (1_000_000, 30),
          (100_000, 10), (1_000_000, 10))
POINT_SHAPES = ((10_000, 2), (100_000, 2))
POINT_PHASES = {
    "point_prepare": "BEGIN e UPDATE",
    "point_commit": "Commit",
    "point_checkpoint": "Checkpoint esplicito",
    "point_commit_and_checkpoint": "Commit fino al ritiro del WAL",
}
ENGINES = ("delta", "consolidated", "reference")
LABELS = ("V3 delta", "V3 consolidato", "Riferimento SQL")
PHASES = {
    "open": "Apertura e creazione schema",
    "load": "Caricamento nella transazione",
    "commit": "Commit",
    "checkpoint": "Checkpoint esplicito",
    "consolidate": "Consolidamento",
    "rollback": "Transazione, UPDATE puntuale e rollback",
    "reopen": "Chiusura e riapertura",
}
QUERIES = {
    "count": "COUNT(*)",
    "filtered_sum": "SUM con filtro",
    "grouped_count": "COUNT per gruppo",
    "point": "Ricerca per PK",
    "wide_page": "Intervallo ordinato di 128 righe",
    "equi_join": "Join per uguaglianza di 16 chiavi",
}
ENCODE_MASK = 2 ** 64 - 1
REPETITIONS = 3
WARM_REPETITIONS = 5


def require(condition, diagnostic):
    if not condition:
        raise ValueError(diagnostic)


def nonnegative_integer(value, label, positive=False):
    require(type(value) is int and value >= int(positive), f"valore numerico invalido per {label}")
    return value


def checked_json(line):
    def reject_constant(value):
        raise ValueError(f"costante JSON invalida {value}")

    def unique_keys(items):
        mapping = {}
        for key, value in items:
            require(key not in mapping, f"chiave JSON duplicata {key}")
            mapping[key] = value
        return mapping

    return json.loads(line, parse_constant=reject_constant, object_pairs_hook=unique_keys)


def row_values(row, columns):
    return [row, row % 997 - 498, row % 8] + [
        (row * (column + 3) + column * 17) % 8191 - 4095
        for column in range(3, columns)
    ]


def digest(values):
    value_hash = 14695981039346656037
    for value in values:
        for byte in (value & ENCODE_MASK).to_bytes(8, "little"):
            value_hash = ((value_hash ^ byte) * 1099511628211) & ENCODE_MASK
    return f"{value_hash:x}"


def exact_oracle(rows, columns):
    """Derive the expected names, row counts and digests independently of process output."""
    point = rows // 2 + 1
    page_start = point - 64
    sum_cycles, sum_tail = divmod(rows, 997)
    positive_tail = max(0, sum_tail - 498)
    filtered_sum = sum_cycles * 498 * 499 // 2 + positive_tail * (positive_tail + 1) // 2
    group_cycles, group_tail = divmod(rows, 8)
    groups = [value for group in range(8)
              for value in (group, group_cycles + int(0 < group <= group_tail))]
    page = [value for row in range(page_start, page_start + 128)
            for value in row_values(row, columns)]
    join = [value for row in range(rows // 2, rows // 2 + 16)
            for value in (row, row % 997 - 498)]
    return {
        "count": (1, digest([rows])),
        "filtered_sum": (1, digest([filtered_sum])),
        "grouped_count": (8, digest(groups)),
        "point": (1, digest(row_values(point, columns))),
        "wide_page": (128, digest(page)),
        "equi_join": (16, digest(join)),
    }


def validate_reference(record):
    settings = record["settings"]
    required = {"journal_mode": "wal", "synchronous": 2, "fullfsync": 1,
                "checkpoint_fullfsync": 1, "wal_autocheckpoint": 0}
    require(all(type(settings.get(key)) is type(value) and settings[key] == value
                for key, value in required.items()), "impostazioni di durabilità inattese")
    require(nonnegative_integer(settings["variable_limit"], "variabili") >= 960,
            "limite variabili inferiore al batch di fixture")
    nonnegative_integer(settings["page_size"], "pagina", positive=True)
    require(type(settings["cache_size"]) is int and type(settings["max_page_count"]) is int,
            "limiti cache/pagine mancanti")
    require(all(isinstance(record[key], str) and record[key] for key in ("sql_version", "sql_source_id")),
            "provenienza del riferimento incompleta")
    require(isinstance(record["compile_options"], list) and record["compile_options"] and
            all(isinstance(item, str) for item in record["compile_options"]),
            "opzioni di compilazione mancanti")
    return {key: record[key] for key in ("sql_version", "sql_source_id", "settings", "compile_options")}


def validate_observations(path):
    observations = {}
    groups = defaultdict(list)
    omissions = {}
    reference = None
    oracle = {shape: exact_oracle(*shape) for shape in SHAPES}
    open_file = gzip.open if path.suffix == ".gz" else open
    with open_file(path, "rt", encoding="utf-8") as source:
        for sequence, line in enumerate(source, 1):
            record = checked_json(line)
            shape = tuple(nonnegative_integer(record[key], key, positive=True)
                          for key in ("rows", "columns"))
            engine = record["engine"]
            repeat = nonnegative_integer(record["repeat"], "replica", positive=True)
            label = f"{shape} {engine}, replica {repeat}"
            require(shape in SHAPES and engine in ENGINES and repeat <= REPETITIONS,
                    f"combinazione inattesa {label}")
            require(record["mode"] == "durable" and record["layout"] == "single" and
                    type(record["shards"]) is int and record["shards"] == 1, f"layout inatteso per {label}")
            require(nonnegative_integer(record["exit_code"], label) == 0 and record["status"] == "ok" and
                    nonnegative_integer(record["committed_rows"], label) == shape[0] and
                    not record.get("capacity_witness"), f"esito incompleto per {label}")
            require(nonnegative_integer(record["schedule_index"], label, positive=True) == sequence,
                    f"sequenza inattesa per {label}")
            key = shape, repeat, engine
            require(key not in observations, f"replica duplicata per {label}")
            if engine == "reference":
                provenance = validate_reference(record)
                if reference is None:
                    reference = provenance
                require(reference == provenance, f"provenienza cambiata per {label}")
            for name in ("process_wall_ns", "peak_rss_bytes", "rss_bytes", "main_bytes"):
                nonnegative_integer(record[name], f"{name} {label}", positive=True)
            if "scratch_allocated_bytes" in record:
                nonnegative_integer(record["scratch_allocated_bytes"], f"file allocati {label}", positive=True)
            require(nonnegative_integer(record["wal_bytes"], label) == 0, f"WAL non vuoto per {label}")
            phases = record["phases"]
            active = {"open", "load", "commit", "rollback", "reopen"}
            if engine == "reference":
                active.add("checkpoint")
            if engine == "consolidated":
                active.add("consolidate")
            require(phases.keys() == PHASES.keys(), f"fasi inattese per {label}")
            for name, phase in phases.items():
                if name in active:
                    for metric in ("ns", "rss_bytes", "peak_rss_bytes"):
                        nonnegative_integer(phase[metric], f"{name} {metric} {label}", positive=True)
                    require(phase["peak_rss_bytes"] <= record["peak_rss_bytes"],
                            f"picco post-fase incoerente per {name} {label}")
                else:
                    require(phase is None, f"fase non applicabile presente per {name} {label}")
            excluded = record.get("omitted_queries", {})
            require(isinstance(excluded, dict) and (not excluded or
                    (shape[0] == 1_000_000 and excluded.keys() == {"equi_join"} and
                     isinstance(excluded["equi_join"], str) and excluded["equi_join"])),
                    f"omissione inattesa per {label}")
            require(omissions.setdefault(shape, excluded) == excluded, f"omissioni discordanti per {label}")
            queries = record["queries"]
            require(queries.keys() == QUERIES.keys() - excluded.keys(), f"query mancanti per {label}")
            for name, query in queries.items():
                actual = nonnegative_integer(query["rows"], f"righe {name} {label}"), query["digest"]
                require(actual == oracle[shape][name], f"oracolo discordante per {name} {label}")
                nonnegative_integer(query["first_ns"], f"prima {name} {label}", positive=True)
                samples = query["warm_samples_ns"]
                require(isinstance(samples, list) and len(samples) == WARM_REPETITIONS,
                        f"repliche a caldo mancanti per {name} {label}")
                for value in samples:
                    nonnegative_integer(value, f"caldo {name} {label}", positive=True)
            observations[key] = record
            groups[shape, repeat].append((sequence, engine))

    expected = {(shape, repeat, engine) for shape in SHAPES
                for repeat in range(1, REPETITIONS + 1) for engine in ENGINES}
    require(observations.keys() == expected, "matrice di osservazioni incompleta")
    for shape in SHAPES:
        occupied = {engine: set() for engine in ENGINES}
        for repeat in range(1, REPETITIONS + 1):
            group = groups[shape, repeat]
            indices = [index for index, _ in group]
            require(indices == list(range(indices[0], indices[0] + len(ENGINES))),
                    f"replica {repeat} non contigua per {shape}")
            for position, (_, engine) in enumerate(group):
                occupied[engine].add(position)
        require(all(positions == {0, 1, 2} for positions in occupied.values()),
                f"ordine dei motori non ruotato per {shape}")
    return observations, omissions, reference


def validate_point_samples(path, reference):
    """Keep the original two-column mutation trials separate from the scale population."""
    observations = {}
    settings_seen = set()
    summaries = {}
    engine_names = {"glifistore": "delta", "sqlite": "reference"}
    summaries_expected = {"point_prepare", "point_commit", "point_commit_and_checkpoint"}
    shape = None
    with gzip.open(path, "rt", encoding="utf-8") as source:
        for line in source:
            record = checked_json(line)
            kind = record["record"]
            if kind == "configuration":
                shape = nonnegative_integer(record["rows"], "righe UPDATE", positive=True), 2
                expected = {"mode": "file", "workload": "point_update", "samples": REPETITIONS,
                            "point_key": 1, "point_value": -496, "glifistore_workers": 1,
                            "performance_configuration_eligible": True, "build_configuration": "Release",
                            "point_prepare_includes_begin": True, "point_setup_timed": False,
                            "file_glifistore_point_commit_includes_retirement": True,
                            "file_sqlite_point_checkpoint_timed_separately": True}
                require(shape in POINT_SHAPES and shape not in settings_seen, "scala UPDATE inattesa")
                require(all(type(record.get(key)) is type(value) and record[key] == value
                            for key, value in expected.items()), "configurazione UPDATE inattesa")
                require(record["sqlite_version"] == reference["sql_version"] and
                        record["sqlite_source_id"] == reference["sql_source_id"] and
                        record["sqlite_journal_mode"] == reference["settings"]["journal_mode"],
                        "versione o journal di riferimento discordanti negli UPDATE")
                require(all(record["sqlite_pragmas"][key] == reference["settings"][key]
                            for key in ("synchronous", "fullfsync", "checkpoint_fullfsync",
                                        "wal_autocheckpoint", "page_size")), "durabilità UPDATE discordante")
                settings_seen.add(shape)
            elif kind == "sample":
                engine = engine_names[record["backend"]]
                repeat = nonnegative_integer(record["sample"], "replica UPDATE", positive=True)
                key = shape, repeat, engine
                require(shape in settings_seen and key not in observations and repeat <= REPETITIONS and
                        record["verified"] is True, "replica UPDATE inattesa")
                for operation in ("point_prepare", "point_commit", "point_commit_and_checkpoint"):
                    nonnegative_integer(record[f"{operation}_ns"], operation, positive=True)
                checkpoint = record["point_checkpoint_ns"]
                if engine == "reference":
                    nonnegative_integer(checkpoint, "checkpoint UPDATE", positive=True)
                else:
                    require(checkpoint is None, "checkpoint V3 separato inatteso")
                require(record["point_commit_ns"] + (checkpoint or 0) == record["point_commit_and_checkpoint_ns"],
                        "somma delle fasi UPDATE incoerente")
                if engine == "reference":
                    nonnegative_integer(record["wal_bytes_after_commit"], "WAL prima del checkpoint", positive=True)
                else:
                    require(nonnegative_integer(record["wal_bytes_after_commit"], "WAL dopo commit V3") == 0,
                            "WAL V3 non vuoto dopo commit")
                require(nonnegative_integer(record["wal_bytes_after_close"], "WAL UPDATE finale") == 0,
                        "WAL UPDATE non vuoto dopo chiusura")
                nonnegative_integer(record["main_bytes_after_close"], "file dopo UPDATE", positive=True)
                observations[key] = record
            elif kind == "summary":
                workload = record["workload"]
                key = shape, workload
                require(shape in settings_seen and key not in summaries and workload in summaries_expected and
                        nonnegative_integer(record["samples"], "repliche UPDATE") == REPETITIONS,
                        "riepilogo UPDATE inatteso")
                summaries[key] = record
            else:
                raise ValueError(f"record UPDATE sconosciuto {kind}")
    expected_samples = {(shape, repeat, engine) for shape in POINT_SHAPES
                        for repeat in range(1, REPETITIONS + 1) for engine in ("delta", "reference")}
    require(settings_seen == set(POINT_SHAPES) and observations.keys() == expected_samples and
            summaries.keys() == {(shape, workload) for shape in POINT_SHAPES for workload in summaries_expected},
            "matrice UPDATE incompleta")
    for (shape, workload), record in summaries.items():
        for technical_prefix, engine in engine_names.items():
            values = [observations[shape, repeat, engine][f"{workload}_ns"]
                      for repeat in range(1, REPETITIONS + 1)]
            expected = (("min", min(values)), ("median", median(values)), ("max", max(values)))
            require(all(record[f"{technical_prefix}_{stat}_ns"] == value for stat, value in expected),
                    f"statistiche native UPDATE discordanti per {workload}")
    return observations


def collect_metrics(observations, point_observations):
    metrics = defaultdict(lambda: defaultdict(dict))

    def put(shape, engine, repeat, operation, metric, unit, value):
        metrics[shape][operation, metric, unit][engine, repeat] = value

    for (shape, repeat, engine), record in observations.items():
        phases = record["phases"]
        ready = sum(phases[name]["ns"] for name in ("open", "load", "commit", "checkpoint", "consolidate")
                    if phases[name] is not None)
        retire = phases["commit"]["ns"] + (phases["checkpoint"]["ns"] if phases["checkpoint"] else 0)
        for operation, name, unit, value in (
            ("process", "wall", "ns", record["process_wall_ns"]),
            ("ready", "elapsed", "ns", ready),
            ("durable_commit", "elapsed", "ns", retire),
            ("process", "rss_peak", "bytes", record["peak_rss_bytes"]),
            ("process", "rss_final", "bytes", record["rss_bytes"]),
            ("disk", "main", "bytes", record["main_bytes"]),
            ("disk", "wal", "bytes", record["wal_bytes"]),
        ):
            put(shape, engine, repeat, operation, name, unit, value)
        for name, phase in phases.items():
            if phase:
                put(shape, engine, repeat, name, "elapsed", "ns", phase["ns"])
                put(shape, engine, repeat, name, "rss", "bytes", phase["rss_bytes"])
                put(shape, engine, repeat, name, "rss_peak", "bytes", phase["peak_rss_bytes"])
        for name, query in record["queries"].items():
            put(shape, engine, repeat, name, "first", "ns", query["first_ns"])
            put(shape, engine, repeat, name, "warm", "ns", median(query["warm_samples_ns"]))
        if "scratch_allocated_bytes" in record:
            put(shape, engine, repeat, "disk", "allocated_scratch_pair", "bytes",
                record["scratch_allocated_bytes"])
    for (shape, repeat, engine), record in point_observations.items():
        for operation in POINT_PHASES:
            if (value := record[f"{operation}_ns"]) is not None:
                put(shape, engine, repeat, operation, "elapsed", "ns", value)
        put(shape, engine, repeat, "point_update_disk", "main_after_close", "bytes",
            record["main_bytes_after_close"])
        put(shape, engine, repeat, "point_update_disk", "wal_after_commit", "bytes",
            record["wal_bytes_after_commit"])
        put(shape, engine, repeat, "point_update_disk", "wal_after_close", "bytes",
            record["wal_bytes_after_close"])
    return metrics


def values_for(series, engine):
    return [series[engine, repeat] for repeat in range(1, REPETITIONS + 1) if (engine, repeat) in series]


def paired_ratio(series, numerator, denominator):
    left = values_for(series, numerator)
    right = values_for(series, denominator)
    if len(left) == len(right) == REPETITIONS and all(right):
        return median(Fraction(a, b) for a, b in zip(left, right))
    return None


def write_csv(path, metrics):
    with path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("rows", "columns", "operation", "metric", "unit",
                         *(f"{engine}_{stat}" for engine in ENGINES for stat in ("n", "median", "min", "max")),
                         "paired_reference_over_delta", "paired_reference_over_consolidated",
                         "paired_delta_over_consolidated"))
        for shape in (*SHAPES, *POINT_SHAPES):
            if shape not in metrics:
                continue
            for (operation, metric, unit), series in sorted(metrics[shape].items()):
                stats = []
                for engine in ENGINES:
                    values = values_for(series, engine)
                    stats.extend((len(values), median(values), min(values), max(values))
                                 if values else (0, "", "", ""))
                ratios = [paired_ratio(series, a, b) for a, b in (
                    ("reference", "delta"), ("reference", "consolidated"), ("delta", "consolidated"))]
                writer.writerow((*shape, operation, metric, unit, *stats,
                                 *(f"{float(value):.8g}" if value is not None else "" for value in ratios)))


def number(value, digits=0):
    return f"{value:,.{digits}f}".translate(str.maketrans(",.", ".,"))


def measure(value, unit):
    scales = ((1_000_000_000, "s"), (1_000_000, "ms"), (1_000, "µs")) if unit == "ns" else (
        (1024 ** 3, "GiB"), (1024 ** 2, "MiB"), (1024, "KiB"))
    for divisor, label in scales:
        if value >= divisor:
            return f"{number(value / divisor, 2)} {label}"
    return f"{number(value)} {'ns' if unit == 'ns' else 'B'}"


def display(values, unit):
    if not values:
        return "—"
    return f"**{measure(median(values), unit)}** [{measure(min(values), unit)}–{measure(max(values), unit)}]"


def shape_label(shape):
    return f"{number(shape[0])} × {shape[1]}"


def cells(series, unit):
    return " | ".join(display(values_for(series, engine), unit) for engine in ENGINES)


def operation_row(name, series, unit):
    return f"| {name} | {cells(series, unit)} |"


def headline(metrics, shape, operation, metric, unit):
    series = metrics[shape][operation, metric, unit]
    medians = [measure(median(values_for(series, engine)), unit) for engine in ENGINES]
    return " | ".join(medians)


def ratio_text(metrics, shape, operation, metric, unit, numerator, denominator):
    ratio = paired_ratio(metrics[shape][operation, metric, unit], numerator, denominator)
    return f"{number(float(ratio), 1)}×"


def render_report(path, metrics, omissions, reference, observations, paths, metadata):
    custom_settings = reference["settings"]
    focus = (1_000_000, 30)
    header = "| Operazione | " + " | ".join(LABELS) + " |"
    divider = "| --- | ---: | ---: | ---: |"
    lines = [
        "# GlifiStore V3 e motore SQL di riferimento",
        "",
        f"La prova confronta tre configurazioni su una singola tabella durevole. "
        f"Le {len(observations)} osservazioni complete coprono {len(SHAPES)} dimensioni, "
        f"tre processi per configurazione e un massimo di 1.000.000 di righe × 30 colonne. "
        "Tutte le query ammesse hanno prodotto i valori attesi.",
        "",
        "## A 1.000.000 di righe × 30 colonne",
        "",
        header, divider,
    ]
    for name, operation, metric, unit in (
        ("Pronto per leggere", "ready", "elapsed", "ns"),
        ("Commit fino al ritiro del WAL", "durable_commit", "elapsed", "ns"),
        ("Consolidamento", "consolidate", "elapsed", "ns"),
        ("Riapertura", "reopen", "elapsed", "ns"),
        ("Picco RSS del processo", "process", "rss_peak", "bytes"),
        ("Dimensione logica del file", "disk", "main", "bytes"),
        *((f"{name} a caldo", key, "warm", "ns") for key, name in QUERIES.items()),
    ):
        series = metrics[focus].get((operation, metric, unit))
        if series:
            lines.append(operation_row(name, series, unit))
    lines += [
        "",
        "Ogni cella indica **mediana** [minimo–massimo]. I trattini indicano una fase "
        "che la configurazione non esegue. Le latenze a caldo usano prima la mediana "
        "delle cinque letture nello stesso processo e poi la mediana delle tre repliche indipendenti.",
        "",
        "## Come leggere i risultati",
        "",
        f"- A 1.000.000 × 30 il consolidato riduce la latenza del SUM filtrato di un fattore "
        f"{ratio_text(metrics, focus, 'filtered_sum', 'warm', 'ns', 'reference', 'consolidated')} "
        f"e del conteggio per gruppo di "
        f"{ratio_text(metrics, focus, 'grouped_count', 'warm', 'ns', 'reference', 'consolidated')} "
        "rispetto al riferimento. Il conteggio senza filtri in GlifiStore può usare "
        "la cardinalità già disponibile del catalogo.",
        f"- Alla stessa dimensione il commit fino al ritiro del WAL costa "
        f"{ratio_text(metrics, focus, 'durable_commit', 'elapsed', 'ns', 'delta', 'reference')} "
        f"il tempo del riferimento in V3 delta. Il picco RSS è "
        f"{ratio_text(metrics, focus, 'process', 'rss_peak', 'bytes', 'delta', 'reference')} "
        f"quello del riferimento in modalità delta e "
        f"{ratio_text(metrics, focus, 'process', 'rss_peak', 'bytes', 'consolidated', 'reference')} "
        "dopo il consolidamento.",
        f"- A 1.000.000 × 10 il profilo delta è pronto per le letture in un tempo "
        f"{ratio_text(metrics, (1_000_000, 10), 'ready', 'elapsed', 'ns', 'reference', 'delta')} "
        "più breve del riferimento. A 30 colonne i tempi di preparazione sono vicini.",
        "- Un UPDATE sul consolidato può ricostruire il delta prima del rollback. La tabella "
        "attribuisce il costo alla sequenza completa di transazione, UPDATE e rollback. "
        "L'apertura V3 carica e verifica il catalogo in RAM.",
        "",
        "## Andamento per dimensione",
        "",
        "| Righe × colonne | Tempo fino alla lettura V3 delta | V3 consolidato | Riferimento SQL "
        "| Picco RSS V3 delta | V3 consolidato | Riferimento SQL |",
        "| --- | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for shape in SHAPES:
        ready = headline(metrics, shape, "ready", "elapsed", "ns")
        peak = headline(metrics, shape, "process", "rss_peak", "bytes")
        lines.append(f"| {shape_label(shape)} | {ready} | {peak} |")
    lines += [
        "",
        "## Metodo e confini delle misure",
        "",
        f"- Release nativa su macOS arm64 e {metadata['cpu']} con "
        f"{measure(metadata['memory_bytes'], 'bytes')} di RAM. "
        f"GlifiStore usa il limite predefinito di {metadata['glifistore_scale_worker_cap']} partecipanti "
        "per batch parallelo. Un processo fresco per replica, "
        "database nuovo, esecuzione seriale del driver e ordine dei motori ruotato. "
        "Il file di ambiente identifica host, compilatore e binario.",
        "- Stesse colonne intere non nulle, chiave intera crescente, INSERT costruiti dalla "
        "stessa stringa a blocchi di 32 righe e una transazione per la tabella. "
        "Il caricamento comprende la generazione dei parametri e le chiamate al motore. "
        "Ogni batch entra per intero in una singola chiamata SQL. "
        "Il riferimento prepara e finalizza le sue istruzioni a ogni chiamata. "
        "GlifiStore usa il percorso SQL e le impostazioni del motore del binario misurato.",
        f"- Il riferimento è la libreria **{reference['sql_version']}** con WAL, synchronous FULL, "
        "fullfsync e checkpoint_fullfsync attivi. "
        f"Le sue pagine misurano {number(custom_settings['page_size'])} byte e il checkpoint "
        "automatico è disabilitato. GlifiStore sincronizza il commit con il pager V3 "
        "e ritira il WAL durante lo stesso commit. "
        "La tabella separa l'analogo intervallo del riferimento in commit e checkpoint esplicito.",
        "- Il tempo fino alla lettura somma per replica apertura e schema, caricamento, commit "
        "e l'eventuale checkpoint o consolidamento. Le tre configurazioni producono la stessa "
        "tabella logica. Il consolidamento V3 registra il prefisso necessario per ricostruire "
        "i dati colonnari alla riapertura. Il file mantiene pagine di righe.",
        "- La prima query è la prima esecuzione del relativo caso su una connessione già "
        "caricata. Le successive usano la stessa connessione. Riapertura significa chiudere "
        "e aprire nuovamente il file nello stesso processo. Le letture di verifica successive "
        "alla riapertura sono misurate solo nel tempo complessivo del processo. La cache del "
        "filesystem resta affidata al sistema operativo.",
        "- Il picco RSS è il massimo cumulativo dell'intero processo, comprese preparazione, "
        "query, rollback e riapertura. I campioni RSS delle fasi sono istantanei. "
        "Il valore misura la memoria residente del processo. La cache del filesystem "
        "non ripartita al processo richiede una misura separata. "
        "Le dimensioni del file sono lunghezze logiche e il WAL è misurato a stato pulito. "
        "KiB, MiB e GiB usano divisori binari.",
        "- La prova riguarda chiavi e valori interi, una tabella e una sola transazione di "
        "caricamento. I risultati non qualificano latenza su workload concorrenti, "
        "commit puntuali ripetuti o comportamento in caso di perdita di alimentazione.",
        "",
    ]
    excluded = [shape_label(shape) for shape, queries in omissions.items() if queries]
    if excluded:
        lines += [
            "## Limite osservato",
            "",
            f"Il join su due intervalli derivati è escluso da tutte e tre le configurazioni per "
            f"{' e '.join(excluded)}. A queste dimensioni un'esecuzione di controllo "
            "GlifiStore raggiunge il budget di lavoro della singola istruzione. "
            "Le altre cinque query sono state eseguite e verificate. [Log di ammissione](admission.log)",
            "",
        ]
    if POINT_SHAPES[0] in metrics:
        lines += [
            "## UPDATE puntuale su file",
            "",
            "Prova separata a due colonne intere con tre coppie per scala, nuove basi per ogni misura "
            "e ordine alternato. Usa V3 delta con un solo partecipante. Ogni esecuzione "
            "cambia il valore di una chiave e verifica tutte le righe dopo la riapertura. "
            "La preparazione misura BEGIN e UPDATE. Il caricamento iniziale e le verifiche "
            "restano fuori dal cronometro. Il riferimento misura il checkpoint esplicito "
            "separatamente. Il banco di prova esegue entrambe le configurazioni nello stesso "
            "processo e quindi non riporta picchi RSS per motore.",
            "",
            "| Righe × colonne | Fase | V3 delta | Riferimento SQL |",
            "| --- | --- | ---: | ---: |",
        ]
        for shape in POINT_SHAPES:
            for operation, label in POINT_PHASES.items():
                series = metrics[shape][operation, "elapsed", "ns"]
                measurements = [display(values_for(series, engine), "ns") for engine in ("delta", "reference")]
                lines.append(f"| {shape_label(shape)} | {label} | {' | '.join(measurements)} |")
        lines += ["", f"[Osservazioni UPDATE]({paths.points.name})", ""]
    lines += [
        "## Risultati completi per configurazione",
        "",
        "Il CSV include anche RSS e picco cumulativo a ogni fine fase, blocchi allocati "
        "dai file temporanei al termine della replica, tempo complessivo del processo e "
        "rapporti appaiati per replica. Nei rapporti riferimento/V3 o "
        "delta/consolidato, un valore sopra 1 indica un costo più basso al denominatore.",
        "",
    ]
    phase_display = (
        ("Processo completo", "process", "wall", "ns"),
        ("Pronto per leggere", "ready", "elapsed", "ns"),
        ("Commit fino al ritiro del WAL", "durable_commit", "elapsed", "ns"),
        *((label, key, "elapsed", "ns") for key, label in PHASES.items()),
        *((f"{label}, prima esecuzione", key, "first", "ns") for key, label in QUERIES.items()),
        *((f"{label}, a caldo", key, "warm", "ns") for key, label in QUERIES.items()),
        ("Picco RSS del processo", "process", "rss_peak", "bytes"),
        ("RSS dopo la riapertura e le verifiche finali", "process", "rss_final", "bytes"),
        ("File principale", "disk", "main", "bytes"),
        ("WAL a stato pulito", "disk", "wal", "bytes"),
    )
    for shape in SHAPES:
        lines += [f"### {shape_label(shape)}", "", header, divider]
        for label, operation, metric, unit in phase_display:
            if series := metrics[shape].get((operation, metric, unit)):
                lines.append(operation_row(label, series, unit))
        lines.append("")
    lines += [
        "## Dati e riproduzione",
        "",
        f"[Osservazioni native]({paths.input.name}) · [Statistiche complete]({paths.summary.name}) · "
        f"[Ambiente e provenienza]({paths.environment.name})",
        "",
        "[Comandi](commands.txt) · [Configurazione della build](build-configuration.txt) · "
        "[Test della comparazione](comparison-tests.log)",
        "",
        "[Hash dei sorgenti](SOURCE_SHA256SUMS) · "
        "[Hash degli input dei binari](BINARY_INPUT_SHA256SUMS) · [Hash dei risultati](SHA256SUMS)",
        "",
        "Il generatore verifica il numero di righe, i digest deterministici attesi e la rotazione "
        "del disegno sperimentale prima di pubblicare le statistiche.",
        "",
        "```sh",
        "python3 report.py",
        "```",
        "",
    ]
    path.write_text("\n".join(lines), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, default=DIRECTORY / "raw.jsonl.gz")
    parser.add_argument("--environment", type=Path, default=DIRECTORY / "environment.json")
    parser.add_argument("--points", type=Path, default=DIRECTORY / "point-updates.jsonl.gz")
    parser.add_argument("--report", type=Path, default=DIRECTORY / "README.md")
    parser.add_argument("--summary", type=Path, default=DIRECTORY / "summary.csv")
    args = parser.parse_args()
    require(len({path.resolve() for path in (args.input, args.environment, args.points,
                                            args.report, args.summary)}) == 5,
            "input, ambiente e destinazioni devono essere distinti")
    metadata = checked_json(args.environment.read_text(encoding="utf-8"))
    require(metadata["architecture"] == "arm64" and metadata["process_repeats"] == REPETITIONS and
            nonnegative_integer(metadata["scale_process_count"], "processi") ==
            len(SHAPES) * len(ENGINES) * REPETITIONS, "provenienza dell'ambiente inattesa")
    observations, omissions, reference = validate_observations(args.input)
    points = validate_point_samples(args.points, reference) if args.points.exists() else {}
    metrics = collect_metrics(observations, points)
    write_csv(args.summary, metrics)
    render_report(args.report, metrics, omissions, reference, observations, args, metadata)


if __name__ == "__main__":
    try:
        main()
    except (OSError, KeyError, TypeError, ValueError) as error:
        raise SystemExit(f"Rapporto V3 rifiutato. {error}") from error
