#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Validate and render the current native V3 scale campaign."""

import argparse
from collections import Counter, defaultdict
import csv
from fractions import Fraction
import gzip
import json
from math import floor, log10
from pathlib import Path
import runpy
from statistics import median

import run_order


ENGINES = {"delta": "V3 delta", "consolidated": "V3 consolidato", "reference": "Riferimento SQL"}
MODES = {"durable": "File durevole", "memory": "Memoria"}
LAYOUTS = {"single": "Tabella singola", "partitioned": "Partizioni indipendenti"}
QUERIES = {
    "count": "COUNT(*)",
    "filtered_sum": "SUM filtrato",
    "grouped_count": "COUNT per gruppo",
    "point": "Lookup per chiave primaria",
    "wide_page": "Intervallo ordinato di 128 righe",
    "equi_join": "Self-join su 16 chiavi",
}
PHASES = ("open", "load", "commit", "checkpoint", "consolidate", "rollback", "reopen")
RATIOS = (("reference", "delta"), ("reference", "consolidated"), ("delta", "consolidated"))


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def integer(value, label, positive=False):
    require(type(value) is int and value >= int(positive), f"misura invalida per {label}")
    return value


def admit_reference(record, previous, oracle):
    mode = record["mode"]
    if mode == "durable":
        identity = oracle["validate_reference"](record)
    else:
        identity = {key: record[key] for key in ("sql_version", "sql_source_id", "compile_options", "settings")}
        settings = identity["settings"]
        require(settings["journal_mode"] == "memory" and settings["synchronous"] == 0
                and settings["fullfsync"] == 0 and settings["checkpoint_fullfsync"] == 0
                and settings["wal_autocheckpoint"] == 0 and settings["variable_limit"] >= 960,
                "impostazioni di memoria del riferimento discordanti")
    require(previous.setdefault(mode, identity) == identity, f"provenienza cambiata in {mode}")
    for key in ("sql_version", "sql_source_id", "compile_options"):
        require(all(peer[key] == identity[key] for peer in previous.values()), f"riferimento cambiato per {key}")


def admit_phases(record):
    active = {"open", "load", "commit", "rollback"}
    if record["mode"] == "durable":
        active.add("reopen")
        if record["engine"] == "reference":
            active.add("checkpoint")
    if record["engine"] == "consolidated":
        active.add("consolidate")
    require(set(record["phases"]) == set(PHASES), "fasi native non riconosciute")
    for name, result in record["phases"].items():
        require((name in active) == (result is not None), f"fase {name} non comparabile")
        if result is not None:
            for metric in ("ns", "rss_bytes", "peak_rss_bytes"):
                integer(result[metric], f"{name} {metric}", positive=True)
            require(result["peak_rss_bytes"] <= record["peak_rss_bytes"], f"picco cumulativo incoerente {name}")


def read_observations(path, oracle, repeats):
    accepted = {}
    outcomes = defaultdict(Counter)
    exceptions = []
    capacities = []
    reference = {}
    expected_results = {}
    seen = set()
    sequence = set()
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", encoding="utf-8") as source:
        for line in source:
            row = oracle["checked_json"](line)
            mode, layout = row["mode"], row["layout"]
            rows, columns = integer(row["rows"], "righe", True), integer(row["columns"], "colonne", True)
            repeat = integer(row["repeat"], "replica", True)
            status, engine = row["status"], row["engine"]
            shape = mode, layout, rows, columns
            ordinal = integer(row["schedule_index"], "posizione processo", True)
            require(mode in MODES and layout in LAYOUTS and engine in ENGINES and ordinal not in sequence,
                    f"coordinate o posizione inattese: {ordinal}")
            require(1 <= rows <= 1_000_000 and 3 <= columns <= 30, "dimensione fuori dal modello di scala")
            sequence.add(ordinal)
            kind = row.get("record", "scale")
            key = shape, repeat, engine
            identity = kind, key
            require(identity not in seen and repeat <= repeats and kind in ("scale", "capacity"),
                    f"replica inattesa o duplicata: {identity}")
            seen.add(identity)
            require(status in ("ok", "limit", "not_admitted"), f"esito sconosciuto: {status}")
            if kind == "scale":
                outcomes[shape][engine, status] += 1
            if status != "ok":
                exceptions.append((kind, key, status, row.get("error") or row.get("limit_reason", "Vedi log")))
                continue
            require(row["exit_code"] == 0 and row["committed_rows"] == rows and row["wal_bytes"] == 0,
                    f"stato pubblicato inatteso: {key}")
            expected_shards = (rows + 32_999) // 33_000 if layout == "partitioned" else 1
            require(type(row["shards"]) is int and row["shards"] == expected_shards, f"numero di owner inatteso: {key}")
            for metric in ("process_wall_ns", "rss_bytes", "peak_rss_bytes"):
                integer(row[metric], metric, positive=True)
            integer(row["main_bytes"], "file principale", positive=mode == "durable")
            admit_phases(row)
            if engine == "reference":
                admit_reference(row, reference, oracle)
            capacity = kind == "capacity"
            if capacity:
                require(shape == ("durable", "single", 1_000_000, 30) and engine != "reference"
                        and row.get("capacity_witness") is True and row.get("rejected_next_row") is True,
                        "testimone di capacità incompleto")
            omitted = row.get("omitted_queries", {})
            require(set(omitted) <= set(QUERIES) and all(omitted.values()), "omissione priva di motivazione")
            workloads = {"count", "point"} if capacity else set(QUERIES) - set(omitted)
            require(row["queries"].keys() == workloads, f"query o motivazione mancanti: {key}")
            expected = None
            if layout == "single":
                coordinate = rows, columns
                if coordinate not in expected_results:
                    expected_results[coordinate] = oracle["exact_oracle"](rows, columns)
                expected = expected_results[coordinate]
            for workload, query in row["queries"].items():
                answer = integer(query["rows"], "righe restituite", True), query["digest"]
                if expected is not None:
                    require(answer == expected[workload], f"oracolo indipendente diverso: {key}, {workload}")
                else:
                    require(expected_results.setdefault((shape, workload), answer) == answer,
                            f"risultato partizionato non concorde: {key}, {workload}")
                integer(query["first_ns"], "prima esecuzione", True)
                require(len(query["warm_samples_ns"]) == 5, "attese cinque ripetizioni a caldo")
                for value in query["warm_samples_ns"]:
                    integer(value, "misura a caldo", True)
            if capacity:
                capacities.append(row)
                continue
            for name, reason in omitted.items():
                exceptions.append((kind, key, "query omessa", f"{QUERIES[name]} · {reason}"))
            accepted[key] = row
    require(accepted, "campagna senza osservazioni complete")
    require(sequence == set(range(1, len(sequence) + 1)), "sequenza dei processi incompleta")
    require(all(sum(count for (engine, _), count in shape.items() if engine == owner) == repeats
                for shape in outcomes.values() for owner in ENGINES), "repliche per scala incomplete")
    return accepted, outcomes, exceptions, capacities, reference


def collect_metrics(observations):
    results = defaultdict(lambda: defaultdict(dict))
    for (shape, repeat, engine), row in observations.items():
        mode = shape[0]

        def put(operation, metric, unit, value):
            results[shape][operation, metric, unit][engine, repeat] = value

        phases = row["phases"]
        readiness = ("open", "load", "commit", "checkpoint", "consolidate")
        put("ready", "elapsed", "ns", sum(phases[name]["ns"] for name in readiness if phases[name] is not None))
        put("process", "wall", "ns", row["process_wall_ns"])
        put("process", "rss_peak", "bytes", row["peak_rss_bytes"])
        put("process", "rss_final", "bytes", row["rss_bytes"])
        if mode == "durable":
            checkpoint = phases["checkpoint"]
            put("durable_commit", "elapsed", "ns", phases["commit"]["ns"] + (checkpoint["ns"] if checkpoint else 0))
            put("disk", "main", "bytes", row["main_bytes"])
            put("disk", "wal", "bytes", row["wal_bytes"])
            if row.get("scratch_allocated_bytes") is not None:
                put("disk", "allocated_scratch", "bytes", integer(row["scratch_allocated_bytes"], "blocchi allocati"))
        for name, phase in phases.items():
            if phase is not None:
                put(name, "elapsed", "ns", phase["ns"])
                put(name, "rss", "bytes", phase["rss_bytes"])
                put(name, "rss_peak", "bytes", phase["peak_rss_bytes"])
        for name, query in row["queries"].items():
            put(name, "first", "ns", query["first_ns"])
            put(name, "warm", "ns", median(query["warm_samples_ns"]))
    return results


def collect_point_metrics(path, results, repeats, library, oracle):
    configuration = set()
    observed = set()
    by_backend = {"glifistore": "delta", "sqlite": "reference"}
    expected_rows = (10_000, 100_000)
    expected_file = library["durable"]
    with gzip.open(path, "rt", encoding="utf-8") as source:
        for line in source:
            record = oracle["checked_json"](line)
            rows = record["rows"]
            require(rows in expected_rows and record["columns"] == 2, "forma inattesa per UPDATE")
            if record["record"] == "configuration":
                require(rows not in configuration and record["samples"] == repeats and record["mode"] == "file"
                        and record["performance_configuration_eligible"] is True
                        and record["point_prepare_includes_begin"] is True and record["point_setup_timed"] is False
                        and record["file_glifistore_point_commit_includes_retirement"] is True
                        and record["file_sqlite_point_checkpoint_timed_separately"] is True,
                        "configurazione UPDATE non comparabile")
                require(record["sqlite_source_id"] == expected_file["sql_source_id"] and
                        record["sqlite_journal_mode"] == expected_file["settings"]["journal_mode"] and
                        all(record["sqlite_pragmas"][name] == expected_file["settings"][name]
                            for name in ("synchronous", "fullfsync", "checkpoint_fullfsync", "wal_autocheckpoint")),
                        "riferimento UPDATE o impostazioni non combaciano")
                configuration.add(rows)
            elif record["record"] == "sample":
                engine, repeat = by_backend[record["backend"]], record["sample"]
                key = rows, engine, repeat
                require(rows in configuration and key not in observed and record["verified"] is True
                        and record["wal_bytes_after_close"] == 0 and 1 <= repeat <= repeats,
                        "campione UPDATE incompleto")
                observed.add(key)
                prepare = integer(record["point_prepare_ns"], "BEGIN e UPDATE", True)
                commit = integer(record["point_commit_ns"], "COMMIT UPDATE", True)
                checkpoint = record["point_checkpoint_ns"]
                retired = integer(record["point_commit_and_checkpoint_ns"], "ritiro WAL dopo UPDATE", True)
                require((checkpoint is None if engine == "delta" else type(checkpoint) is int and checkpoint > 0)
                        and retired == commit + (checkpoint or 0), "checkpoint UPDATE inatteso")
                phases = {"point_update_prepare": prepare, "point_update_commit": commit,
                          "point_update_retired": retired, "point_update_total": prepare + retired}
                if checkpoint is not None:
                    phases["point_update_checkpoint"] = checkpoint
                shape = "durable", "single", rows, 2
                for phase, value in phases.items():
                    results[shape][phase, "elapsed", "ns"][engine, repeat] = value
                for name in ("main_bytes_after_close", "wal_bytes_after_commit", "wal_bytes_after_close"):
                    results[shape]["point_update_disk", name, "bytes"][engine, repeat] = integer(record[name], name)
            else:
                require(record["record"] == "summary", "record UPDATE non riconosciuto")
    require(observed == {(rows, engine, repeat) for rows in expected_rows for engine in by_backend.values()
                         for repeat in range(1, repeats + 1)}, "coppie UPDATE incomplete")


def values(series, engine):
    return {repeat: value for (owner, repeat), value in series.items() if owner == engine}


def ratio(series, left, right, expected_repeats):
    numerator, denominator = values(series, left), values(series, right)
    if numerator.keys() == denominator.keys() == set(range(1, expected_repeats + 1)) and all(denominator.values()):
        return median(Fraction(value, denominator[repeat]) for repeat, value in numerator.items())
    return None


def write_csv(path, results, repeats, point_repeats):
    with path.open("w", encoding="utf-8", newline="") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("mode", "layout", "rows", "columns", "operation", "metric", "unit",
                         *(f"{name}_{stat}" for name in ENGINES for stat in ("n", "median", "min", "max")),
                         *(f"paired_{a}_over_{b}" for a, b in RATIOS)))
        for shape, metrics in sorted(results.items()):
            for (operation, metric, unit), series in sorted(metrics.items()):
                cells = []
                for engine in ENGINES:
                    observations = list(values(series, engine).values())
                    cells.extend((len(observations), median(observations), min(observations), max(observations))
                                 if observations else (0, "", "", ""))
                for a, b in RATIOS:
                    # In durable mode, the reference's bare COMMIT leaves its WAL active.
                    unmatched = operation in ("commit", "point_update_commit") or (
                        operation == "point_update_disk" and metric == "wal_bytes_after_commit")
                    selected_repeats = point_repeats if operation.startswith("point_update_") else repeats
                    result = None if shape[0] == "durable" and unmatched and a == "reference" else (
                        ratio(series, a, b, selected_repeats))
                    cells.append(f"{float(result):.8g}" if result is not None else "")
                writer.writerow((*shape, operation, metric, unit, *cells))


def safe_cell(value):
    return str(value).strip().replace("|", "\\|").replace("\n", " ").replace("<", "&lt;")


def label_shape(shape, number):
    mode, layout, rows, columns = shape
    return f"{number(rows)} × {columns} · {MODES[mode]} · {LAYOUTS[layout]}"


def print_values(series, unit, measure, selected_engines=ENGINES):
    cells = []
    for engine in selected_engines:
        observations = list(values(series, engine).values())
        cells.append(f"**{measure(median(observations), unit)}** "
                     f"[{measure(min(observations), unit)}–{measure(max(observations), unit)}]"
                     if observations else "—")
    return " | ".join(cells)


def metric_table(title, labels, metrics, measure):
    yield f"### {title}"
    yield ""
    yield "| Misura | " + " | ".join(ENGINES.values()) + " |"
    yield "| --- | ---: | ---: | ---: |"
    for name, operation, metric, unit in labels:
        series = metrics.get((operation, metric, unit))
        if series:
            yield f"| {name} | {print_values(series, unit, measure)} |"
    yield ""


def display_ratio(value, number):
    if value is None:
        return "—"
    numeric = float(value)
    digits = max(2, 1 - floor(log10(numeric))) if 0 < numeric < 0.1 else 2
    return f"{number(numeric, digits)}×"


def comparison_lines(metrics, repeats, number):
    keys = (("filtered_sum", "warm", "ns", "SUM filtrato a caldo"),
            ("grouped_count", "warm", "ns", "COUNT per gruppo a caldo"),
            ("wide_page", "warm", "ns", "Intervallo ordinato di 128 righe a caldo"),
            ("durable_commit", "elapsed", "ns", "Commit e ritiro WAL"),
            ("process", "rss_peak", "bytes", "Picco RSS processo"))
    yield "| Misura | Riferimento / delta | Riferimento / consolidato | Delta / consolidato |"
    yield "| --- | ---: | ---: | ---: |"
    for operation, metric, unit, label in keys:
        series = metrics.get((operation, metric, unit), {})
        calculations = [ratio(series, a, b, repeats) for a, b in RATIOS]
        if any(value is not None for value in calculations):
            rendered = " | ".join(display_ratio(value, number) for value in calculations)
            yield f"| {label} | {rendered} |"


def findings(metrics, measure):
    def by_engine(operation, metric, unit):
        series = metrics.get((operation, metric, unit), {})
        return {engine: median(samples.values()) for engine in ENGINES if (samples := values(series, engine))}

    def compare(observations):
        return " / ".join(measure(observations[engine], "ns") for engine in ENGINES)

    ordered_range = by_engine("wide_page", "warm", "ns")
    join_first = by_engine("equi_join", "first", "ns")
    join_warm = by_engine("equi_join", "warm", "ns")
    rollback = by_engine("rollback", "elapsed", "ns")
    consolidation = by_engine("consolidate", "elapsed", "ns")
    filtered_sum = by_engine("filtered_sum", "warm", "ns")
    file_extents = by_engine("disk", "main", "bytes")
    if ordered_range.keys() == ENGINES.keys():
        yield f"- L’intervallo ordinato da 128 righe a caldo richiede **{compare(ordered_range)}** nell’ordine " \
              "delta, consolidato e riferimento. Il lookup di uguaglianza e il self-join sui due intervalli " \
              "ristretti usano carichi distinti."
    if join_first.keys() == join_warm.keys() == ENGINES.keys():
        yield (f"- Il self-join sui due intervalli da 16 chiavi misura **{compare(join_first)}** alla prima "
               f"chiamata e **{compare(join_warm)}** a caldo, nello stesso ordine.")
    if rollback.keys() == ENGINES.keys():
        yield f"- BEGIN, UPDATE puntuale e rollback insieme richiedono **{compare(rollback)}** nello stesso ordine. " \
              "La misura comprende l’esecuzione della modifica oltre all’annullamento."
    if {"delta", "consolidated"} <= filtered_sum.keys() and "consolidated" in consolidation:
        saved = filtered_sum["delta"] - filtered_sum["consolidated"]
        if saved > 0:
            up_front = measure(consolidation["consolidated"], "ns")
            yield f"- Il consolidamento costa **{up_front}** e riduce la mediana del SUM filtrato a caldo " \
                  f"di **{measure(saved, 'ns')}** su questa fixture."
    if {"delta", "consolidated"} <= file_extents.keys():
        delta = measure(file_extents["delta"], "bytes")
        base = measure(file_extents["consolidated"], "bytes")
        yield f"- A parità di righe, la lunghezza logica V3 del file passa da **{delta}** in delta " \
              f"a **{base}** dopo il consolidamento. La reclamazione delle pagine resta fuori da questa prova."


def order_table(path, number, measure):
    samples = defaultdict(dict)
    with path.open(encoding="utf-8") as source:
        for line in source:
            row = json.loads(line)
            if row["phase"] == "seed":
                continue
            size, engine, rotation = row["rows"], row["engine"], row["rotation"]
            require(row["columns"] == run_order.COLUMNS and size in run_order.SIZES and engine in ENGINES
                    and rotation in range(run_order.REPETITIONS) and rotation not in samples[size, engine],
                    "campione di ordinamento inatteso")
            require(row["phase"] == "measure" and len(row["observations"]) == 3
                    and all(query["exact_rows"] == 16 for query in row["observations"]),
                    "oracolo di ordinamento incompleto")
            samples[size, engine][rotation] = row
    yield ""
    yield "## Ordinamento senza indice · 30 colonne"
    yield ""
    yield ("Controllo su file con `ORDER BY score DESC, id ASC`, offset 13, 16 righe materializzate "
           "e un partecipante V3. Tre processi per profilo dopo la preparazione in processi separati. "
           "Il picco RSS include apertura e tre query. La mediana a caldo comprende sei chiamate per profilo.")
    yield ""
    yield "| Righe | Profilo | Prima chiamata | A caldo | Picco RSS |"
    yield "| ---: | --- | ---: | ---: | ---: |"
    for size in run_order.SIZES:
        for engine, label in ENGINES.items():
            trials = samples[size, engine]
            require(len(trials) == run_order.REPETITIONS, "repliche di ordinamento incomplete")
            stats = run_order.summarize(size, engine, list(trials.values()))
            first = measure(stats["first_query_median_ns"], "ns")
            warm = measure(stats["warm_query_median_ns"], "ns")
            peak = measure(stats["process_peak_rss_median_bytes"], "bytes")
            yield f"| {number(size)} | {label} | {first} | {warm} | {peak} |"
    yield ""
    yield "[Campioni ordinamento](order_raw.jsonl) · [Mediane ordinamento](order_summary.json)"


def render_markdown(path, results, outcomes, exceptions, capacities, library, metadata, repeats, oracle, order):
    number, measure = oracle["number"], oracle["measure"]
    durable = [shape for shape in results if shape[:2] == ("durable", "single")]
    focus = max(durable or results, key=lambda shape: (shape[2], shape[3]))
    metrics = results[focus]
    host_values = {key: value.strip() for key, value in (line.split(":", 1)
                   for line in metadata.get("host", "").splitlines() if ":" in line)}
    product_name = host_values.get("ProductName", "macOS")
    host = " ".join(filter(None, (product_name, host_values.get("ProductVersion"), host_values.get("BuildVersion"))))
    commits = metadata.get("git_head")
    version = next(iter(library.values()))["sql_version"] if library else "assente"
    successful = sum(count for shape in outcomes.values() for (_, status), count in shape.items() if status == "ok")
    result_count = sum(sum(shape.values()) for shape in outcomes.values())
    lines = [
        "# GlifiStore V3 e motore SQL di riferimento", "",
        f"Release nativa su {safe_cell(metadata.get('cpu', 'Apple'))} {safe_cell(metadata.get('architecture', 'arm64'))}. "
        f"{safe_cell(host)}. Libreria di riferimento `{safe_cell(version)}`.",
        f"Scala con **{successful}/{result_count} processi riusciti**, {len(outcomes)} forme misurate e fino a "
        f"{number(focus[2])} righe × {focus[3]} colonne nella sezione principale.", "",
        "[Dati grezzi](raw.jsonl.gz) · [Tabella completa](summary.csv) · [Ambiente](environment.json)", "",
        f"## {label_shape(focus, number)}", "",
        "Ogni cella indica **mediana** [minimo–massimo] delle repliche indipendenti. Il trattino indica misura assente.", "",
    ]
    labels = [(name, operation, stat, unit) for name, operation, stat, unit in (
        ("Apertura e schema", "open", "elapsed", "ns"),
        ("Caricamento in transazione", "load", "elapsed", "ns"),
        ("Commit fino al ritiro del WAL", "durable_commit", "elapsed", "ns"),
        ("Checkpoint esplicito", "checkpoint", "elapsed", "ns"),
        ("Consolidamento", "consolidate", "elapsed", "ns"),
        ("Somma delle fasi fino alla lettura", "ready", "elapsed", "ns"),
        ("UPDATE e rollback", "rollback", "elapsed", "ns"),
        ("Chiusura e riapertura", "reopen", "elapsed", "ns"),
        ("Picco RSS del processo", "process", "rss_peak", "bytes"),
        ("RSS istantaneo alla riapertura", "reopen", "rss", "bytes"),
        ("Lunghezza logica del file dati", "disk", "main", "bytes"),
        ("Blocchi allocati nello scratch", "disk", "allocated_scratch", "bytes"),
    )]
    lines.extend(metric_table("Preparazione, durata e risorse", labels, metrics, measure))
    for title, metric in (("Prima chiamata dopo la preparazione", "first"), ("Chiamate successive", "warm")):
        labels = [(name, operation, metric, "ns") for operation, name in QUERIES.items()]
        lines.extend(metric_table(title, labels, metrics, measure))
    lines.extend(["### Rapporti per replica", "",
                  "Ogni rapporto divide la misura del primo profilo per quella del secondo nella stessa replica. "
                  "Ad esempio, `Riferimento / consolidato = 2×` significa che il riferimento ha richiesto il doppio "
                  "del tempo o della memoria. I valori mostrati sono mediane dei rapporti.", ""])
    lines.extend(comparison_lines(metrics, repeats, number))
    observations = list(findings(metrics, measure))
    if observations:
        lines.extend(["", *observations])
    memory_shapes = [shape for shape in results if shape[0] == "memory"]
    if memory_shapes:
        memory_focus = max(memory_shapes, key=lambda shape: (shape[2], shape[3]))
        lines.extend(["", f"## Controllo in memoria · {number(memory_focus[2])} × {memory_focus[3]}", ""])
        memory_labels = (("SUM filtrato a caldo", "filtered_sum", "warm", "ns"),
                         ("COUNT per gruppo a caldo", "grouped_count", "warm", "ns"),
                         ("Picco RSS processo", "process", "rss_peak", "bytes"))
        lines.extend(metric_table("Aggregazioni e memoria residente", memory_labels, results[memory_focus], measure))
    point_shapes = [shape for shape, cohort in results.items() if ("point_update_total", "elapsed", "ns") in cohort]
    if point_shapes:
        lines.extend(["", "## UPDATE puntuale con commit durevole", "",
                      "Controllo a parte con una sola riga modificata e due colonne. Il totale somma, per campione, "
                      "BEGIN, UPDATE e commit fino al ritiro del WAL.", "",
                      "| Righe × colonne | V3 | Riferimento SQL |", "| --- | ---: | ---: |"])
        for shape in sorted(point_shapes):
            points = results[shape]["point_update_total", "elapsed", "ns"]
            lines.append(f"| {number(shape[2])} × 2 | " + print_values(points, "ns", measure, ("delta", "reference")) + " |")
        lines.extend(["", "[Campioni UPDATE](point-updates.jsonl.gz)"])
    if order is not None:
        lines.extend(order_table(order, number, measure))
    lines.extend(["", "## Andamento alla scala maggiore", "",
                  "![Mediane per query a caldo a larghezza massima](latenza.png)", "",
                  "![Picco di processo e RSS alla riapertura](memoria.png)", "",
                  "I grafici riportano mediane per la tabella singola su file alla larghezza massima, con assi logaritmici. "
                  "La matrice CSV contiene le altre larghezze, il controllo in memoria e le misure fase per fase.", "",
                  "## Matrice e ammissione", "",
                  "| Forma | V3 delta | V3 consolidato | Riferimento SQL |", "| --- | ---: | ---: | ---: |"])
    for shape, counts in sorted(outcomes.items()):
        rendered = [f"{counts[owner, 'ok']}/{sum(count for (engine, _), count in counts.items() if engine == owner)}"
                    for owner in ENGINES]
        lines.append(f"| {label_shape(shape, number)} | " + " | ".join(rendered) + " |")
    lines.extend(["", "Le quote V3 della fixture sono 1.000.000 righe per relazione e 30.000.000 celle per catalogo."])
    if capacities:
        names = ", ".join(ENGINES[row["engine"]] for row in capacities)
        lines.append(f"Controlli separati di capacità riusciti per {names}. La riga successiva alla milionesima "
                     "è rifiutata, il conteggio commesso resta 1.000.000 e il risultato puntuale è verificato "
                     "dopo riapertura. I controlli usano un sottoinsieme di query e restano fuori dai tempi comparativi.")
    if exceptions:
        lines.extend(["", "| Forma | Profilo | Replica | Esito | Diagnostica |", "| --- | --- | ---: | --- | --- |"])
        for kind, (shape, repeat, engine), status, reason in exceptions:
            lines.append(f"| {label_shape(shape, number)} · {safe_cell(kind)} | {ENGINES[engine]} | {repeat} | "
                         f"{safe_cell(status)} | {safe_cell(reason)[:260]} |")
    lines.extend(["", "## Perimetro e riproduzione", "",
                  "- Ogni processo usa dati interi deterministici, chiave `INTEGER PRIMARY KEY NOT NULL` e un database nuovo. "
                  "Le tre configurazioni ruotano "
                  "nell’ordine dei processi. Ogni query confronta riga, ordine e valori con l’oracolo. Le letture "
                  "materializzano gli stessi risultati. Il riferimento prepara SQL a ogni chiamata. GlifiStore "
                  "usa le proprie cache secondo il percorso predefinito, con fino a "
                  f"{metadata.get('glifistore_scale_worker_cap', 8)} partecipanti. "
                  "Apertura include la creazione dello schema e caricamento include BEGIN e le INSERT parametrizzate.",
                  "- La prima esecuzione segue la preparazione del database. A caldo, ogni replica contribuisce con "
                  "la mediana delle cinque letture successive. La riapertura è logica e usa la cache filesystem del sistema.",
                  "- Il profilo su file legge `WAL`, `synchronous=FULL`, `fullfsync=ON`, `checkpoint_fullfsync=ON` e "
                  "checkpoint automatico disabilitato dal riferimento. Somma COMMIT e checkpoint `TRUNCATE`. V3 "
                  "completa il ritiro del WAL nel suo intervallo COMMIT. La prova misura questi confini software.",
                  "- Il picco RSS è cumulativo per l’intero processo. L’RSS di fase è istantaneo, con owner aperti. "
                  "La lunghezza logica del file dati e i blocchi fisici allocati nello scratch sono misure separate. "
                  "Le impronte dipendono anche dalla codifica su disco, dalla chiave intera e dal dominio dei valori.",
                  "- Il self-join usa due intervalli da 16 chiavi. La pagina ordinata da 128 righe è un altro carico e segue "
                  "il proprio percorso. Le due serie misurano effetti distinti della crescita della tabella.",
                  "- Il confronto riguarda un processo alla volta e la fixture BIGINT specificata. Concorrenza tra client, "
                  "cache a freddo e perdita fisica di alimentazione richiedono campagne proprie.", ""])
    if commits:
        lines.extend([f"Revisione misurata `{safe_cell(commits)}`.", ""])
    lines.append("[Riproduzione](commands.txt) · [Comandi registrati](commands.jsonl) · "
                 "[Generatore](report.py) · [Script grafici](plots.R) · "
                 "[Test di confronto](comparison-tests.log) · [Impronte](SHA256SUMS)")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("raw", "environment", "oracle", "output"):
        parser.add_argument(f"--{name}", type=Path, required=True)
    parser.add_argument("--point", type=Path)
    parser.add_argument("--order", type=Path)
    args = parser.parse_args()
    oracle = runpy.run_path(str(args.oracle))
    metadata = json.loads(args.environment.read_text(encoding="utf-8"))
    repeats = integer(metadata["process_repeats"], "repliche previste", True)
    observations, outcomes, exceptions, capacities, library = read_observations(args.raw, oracle, repeats)
    results = collect_metrics(observations)
    point_repeats = metadata.get("point_process_repeats", 0)
    if args.point is not None:
        collect_point_metrics(args.point, results, integer(point_repeats, "repliche UPDATE", True), library, oracle)
    args.output.mkdir(parents=True, exist_ok=True)
    write_csv(args.output / "summary.csv", results, repeats, point_repeats)
    render_markdown(args.output / "README.md", results, outcomes, exceptions, capacities,
                    library, metadata, repeats, oracle, args.order)


if __name__ == "__main__":
    main()
