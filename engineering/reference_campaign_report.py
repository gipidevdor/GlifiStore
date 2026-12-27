#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Render the retained native reference campaign as deterministic Markdown."""

import argparse
import csv
import gzip
import json
import os
import re
import tempfile
from collections import Counter, defaultdict
from decimal import Decimal
from pathlib import Path
from statistics import median


ENGINES = ("delta", "consolidated", "reference")
FAMILIES = {
    "scale": "Scala e persistenza",
    "crud": "Operazioni CRUD durevoli",
    "analytic": "Interrogazioni analitiche",
    "text": "Valori TEXT e accessi per chiave",
    "read": "Client concorrenti, sole letture",
    "mixed": "Client concorrenti, letture e scritture",
    "recovery": "Recupero dopo perdita del processo",
    "large": "Dataset partizionati di grandi dimensioni",
}
GROUPS = ("Durate e throughput", "Distribuzioni di latenza", "Esiti e volumi",
          "Memoria e occupazione", "Telemetria del processo")
LABELS = {
    "open_ns": "Apertura e DDL", "load_ns": "Caricamento SQL", "commit_ns": "Commit",
    "checkpoint_ns": "Checkpoint", "commit_checkpoint_ns": "Commit e checkpoint",
    "consolidate_ns": "Consolidamento", "rollback_ns": "Transazione con rollback",
    "reopen_ns": "Riapertura", "durable_load_ns": "Caricamento durevole",
    "complete_load_ns": "Caricamento con tutte le fasi previste",
    "load_rows_per_second": "Righe caricate", "durable_load_rows_per_second": "Righe durevoli",
    "complete_load_rows_per_second": "Righe, tutte le fasi previste",
    "setup_ns": "Preparazione", "setup_open_ns": "Apertura e schema in preparazione",
    "setup_load_ns": "Caricamento in preparazione", "setup_commit_ns": "Commit in preparazione",
    "wall_ns": "Durata totale del carico", "load_wall_ns": "Durata totale del caricamento",
    "scan_wall_ns": "Durata totale della scansione", "scan_open_ns": "Aperture durante scansione",
    "scan_ns": "Scansione e materializzazione", "verify_ns": "Verifica dei risultati",
    "child_ns": "Preparazione e interruzione del processo figlio",
    "logical_read_bytes_per_second": "Lettura del payload logico",
    "logical_read_with_open_bytes_per_second": "Lettura logica con aperture e verifica",
    "logical_payload_bytes": "Payload logico verificato", "main_bytes": "File principale",
    "allocated_bytes": "Spazio allocato dal filesystem", "wal_bytes": "WAL finale",
    "main_bytes_per_row": "File principale per riga",
    "main_before_reopen_bytes": "File principale prima della riapertura",
    "wal_before_reopen_bytes": "WAL prima della riapertura", "peak_rss_bytes": "Picco RSS",
    "rss_bytes": "RSS corrente", "completed_reads": "Letture completate",
    "completed_writes": "Scritture completate", "read_busy": "Letture con esito busy",
    "write_busy": "Scritture con esito busy", "read_operations_per_second": "Letture completate",
    "write_operations_per_second": "Scritture completate",
    "completed_operations_per_second": "Operazioni completate (totale)",
    "completed_writes_with_checkpoint_per_second": "Scritture completate, checkpoint finale incluso",
    "completed_operations_with_checkpoint_per_second": "Operazioni completate, checkpoint finale incluso",
    "attributed_write_bytes_per_final_main_byte": "Scrittura attribuita per byte del file principale finale",
    "attributed_write_bytes_per_logical_payload_byte": "Scrittura attribuita per byte di payload logico SQL",
    "process_wall_ns": "Intervallo wall della telemetria", "process_cpu_user_ns": "CPU utente",
    "process_cpu_system_ns": "CPU di sistema", "process_cpu_total_ns": "CPU totale",
    "process_cpu_utilization_percent": "Occupazione CPU del processo",
    "process_disk_read_bytes": "Byte letti attribuiti dal sistema",
    "process_disk_write_bytes": "Byte scritti attribuiti dal sistema",
    "process_disk_read_bytes_per_second": "Velocità di lettura attribuita",
    "process_disk_write_bytes_per_second": "Velocità di scrittura attribuita",
    "process_block_input_ops": "Operazioni di input contate dal sistema",
    "process_block_output_ops": "Operazioni di output contate dal sistema",
    "process_block_ops_per_second": "Frequenza operazioni di blocco attribuite",
    "process_page_faults": "Page fault", "process_pageins": "Page-in",
    "process_context_switches": "Cambi di contesto",
    "process_faults_available": "Disponibilità del contatore page fault",
    "process_energy_available": "Disponibilità del contatore energia",
    "process_energy_nj": "Energia attribuita", "process_average_power_watts": "Potenza media attribuita",
    "process_cpu_ns_per_logical_row": "CPU totale per riga logica del carico",
    "process_energy_nj_per_logical_row": "Energia attribuita per riga logica del carico",
    "process_energy_joules_per_logical_gib": "Energia attribuita per GiB di payload logico",
    "process_current_rss_bytes": "RSS corrente a fine telemetria",
    "process_peak_rss_bytes": "Picco RSS del processo a fine telemetria",
}
OPERATIONS = {
    "count": "COUNT(*)", "filtered_sum": "SUM filtrata", "grouped_count": "GROUP BY COUNT",
    "point": "Ricerca puntuale", "wide_page": "Intervallo ordinato di 128 righe",
    "equi_join": "Equi-JOIN", "single_update": "UPDATE singolo", "single_insert": "INSERT singolo",
    "single_delete": "DELETE singolo", "batch_update": "UPDATE batch", "batch_insert": "INSERT batch",
    "batch_delete": "DELETE batch", "full_scan": "Scansione completa",
    "non_indexed_order": "Ordinamento non indicizzato", "grouped_join": "JOIN e aggregazione",
    "three_table_join": "JOIN di tre tabelle", "window_rank": "Funzione finestra di rango",
    "text_point_hit": "Chiave TEXT presente", "text_point_miss": "Chiave TEXT assente",
    "text_range": "Intervallo TEXT", "text_non_indexed_equal": "Uguaglianza TEXT non indicizzata",
    "text_non_indexed_like": "LIKE TEXT non indicizzato", "text_update": "UPDATE TEXT",
    "read": "Lettura completata", "write": "Scrittura completata",
    "read_busy": "Lettura con esito busy", "write_busy": "Scrittura con esito busy",
}
STATISTICS = {"_first_ns": "prima chiamata", "_samples": "numero campioni",
              "_median_ns": "P50", "_p95_ns": "P95", "_p99_ns": "P99",
              "_min_ns": "minimo dei campioni", "_max_ns": "massimo dei campioni"}
STAT_ORDER = {suffix: position for position, suffix in enumerate(STATISTICS)}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def integer(value):
    return f"{value:,}".replace(",", ".")


def number(value, places=2):
    if value == value.to_integral_value():
        return integer(int(value))
    if value and abs(value) < Decimal("0.001"):
        return f"{value:.3g}".replace(".", ",")
    return f"{value:,.{places}f}".replace(",", " ").replace(".", ",").replace(" ", ".")


def escape(text):
    return str(text).replace("|", "\\|").replace("\n", " ").replace("\r", "")


def link(target, output):
    relative = os.path.relpath(target, output.parent).replace(os.sep, "/")
    # The renderer uses ordinary relative document links independent of checkout path.
    return relative.replace(" ", "%20")


def plan_records(environment):
    result = {}
    for workload, coordinates, repeats in environment["plan"]:
        require(workload in FAMILIES and type(repeats) is int and repeats > 0, "invalid plan workload")
        coords = tuple(map(int, coordinates))
        expected = 1 if workload == "large" else (3 if workload in ("read", "mixed", "recovery") else 2)
        require(len(coords) == expected and min(coords) > 0, "invalid plan coordinates")
        profile = workload + "-" + "-".join(map(str, coords))
        require(profile not in result, f"duplicate planned profile {profile}")
        result[profile] = (workload, coords, repeats)
    require(result, "empty campaign plan")
    return result


def derived_measurements(record, workload):
    if workload == "mixed":
        wall, checkpoint, reads, writes = (record[name] for name in
            ("wall_ns", "checkpoint_ns", "completed_reads", "completed_writes"))
        require(all(type(value) is int and value >= 0 for value in (wall, checkpoint, reads, writes))
                and wall > 0, "invalid mixed checkpoint boundary")
        duration = Decimal(wall + checkpoint)
        return {
            "completed_writes_with_checkpoint_per_second": Decimal(writes) * 10**9 / duration,
            "completed_operations_with_checkpoint_per_second": Decimal(reads + writes) * 10**9 / duration,
        }
    if workload not in ("scale", "large"):
        return {}
    rows = record["rows"]
    require(type(rows) is int and rows > 0, "invalid payload row count")
    if workload == "scale":
        columns = record["columns"]
        require(type(columns) is int and columns > 0, "invalid fixed payload column count")
        payload = 8 * rows * columns
    else:
        payload = record["logical_payload_bytes"]
        require(type(payload) is int and payload > 0, "invalid large logical payload")
    process = record["process_metrics"]
    written = process["disk_write_bytes"]
    cpu = process["cpu_total_ns"]
    energy = process["energy_nj"]
    require(all(type(value) is int and value >= 0 for value in (written, cpu)),
            "invalid process counters for normalized metrics")
    result = {
        "attributed_write_bytes_per_logical_payload_byte": Decimal(written) / payload,
        "process_cpu_ns_per_logical_row": Decimal(cpu) / rows,
    }
    if energy is not None:
        require(type(energy) is int and energy >= 0, "invalid energy counter for normalized metrics")
        result["process_energy_nj_per_logical_row"] = Decimal(energy) / rows
        if workload == "large":
            result["process_energy_joules_per_logical_gib"] = Decimal(energy) * 2**30 / (payload * 10**9)
    return result


def load_counts(directory, plan, outcome):
    counts = defaultdict(Counter)
    failed = defaultdict(list)
    derived = defaultdict(list)
    seen = set()
    with gzip.open(directory / "raw.jsonl.gz", "rt", encoding="utf-8") as file:
        for line in file:
            record = json.loads(line)
            profile, engine, pair = record["profile"], record["engine"], record["pair"]
            require(profile in plan and engine in ENGINES and type(pair) is int and
                    1 <= pair <= plan[profile][2], "unadmitted raw observation coordinate")
            key = profile, engine, pair
            require(key not in seen, f"duplicate raw observation {key}")
            seen.add(key)
            status = record["status"]
            require(status in ("ok", "failed"), f"invalid trial status {status}")
            counts[(profile, engine)][status] += 1
            if status == "failed":
                diagnostic = record["diagnostic"]
                require(re.fullmatch(r"failure-\d+\.txt", diagnostic) is not None and
                        (directory / diagnostic).is_file(), "invalid failure diagnostic path")
                failed[profile].append((engine, pair, diagnostic))
            else:
                for metric, value in derived_measurements(record, plan[profile][0]).items():
                    derived[(profile, engine, metric)].append(value)
    accepted = sum(count["ok"] for count in counts.values())
    rejected = sum(count["failed"] for count in counts.values())
    require((accepted, rejected, len(seen), len(plan)) ==
            (outcome["accepted"], outcome["failed"], outcome["observations"], outcome["profiles"]),
            "campaign outcome does not match raw records")
    require(len(seen) == sum(repeats * len(ENGINES) for _, _, repeats in plan.values()),
            "campaign raw records do not cover the planned observations")
    matched = {profile for profile, (_, _, repeats) in plan.items()
               if all(counts[(profile, engine)]["ok"] == repeats for engine in ENGINES)}
    require(len(matched) == outcome["matched_profiles"], "matched-profile count differs from outcome")
    return counts, failed, matched, derived


def load_summary(directory, plan, matched):
    metrics = defaultdict(lambda: defaultdict(dict))
    with (directory / "summary.csv").open(newline="", encoding="utf-8") as file:
        reader = csv.DictReader(file)
        require(reader.fieldnames == ["profile", "engine", "runs", "metric", "median", "min", "max"],
                "unsupported summary columns")
        for row in reader:
            profile, engine, metric = row["profile"], row["engine"], row["metric"]
            require(profile in matched and engine in ENGINES and int(row["runs"]) == plan[profile][2] and
                    re.fullmatch(r"[a-z0-9_]+", metric) is not None and
                    metric not in metrics[profile][engine], f"invalid summary coordinate {profile}/{engine}/{metric}")
            median, low, high = map(Decimal, (row["median"], row["min"], row["max"]))
            require(all(value.is_finite() for value in (median, low, high)) and 0 <= low <= median <= high,
                    f"invalid summary values for {profile}/{engine}/{metric}")
            metrics[profile][engine][metric] = median
    require(set(metrics) == matched and all(set(data) == set(ENGINES) for data in metrics.values()),
            "summary does not contain every matched profile and engine")
    return metrics


def add_derived_metrics(metrics, plan, matched, derived):
    for (profile, engine, metric), samples in derived.items():
        if profile not in matched:
            continue
        if len(samples) != plan[profile][2]:
            require(metric.startswith("process_energy_"), f"incomplete derived metric {metric}")
            continue
        metrics[profile][engine][metric] = median(samples)


def profile_name(workload, coords, ram):
    if workload == "large":
        mib = coords[0]
        label = f"{number(Decimal(mib) / 1024)} GiB" if mib >= 1024 else f"{integer(mib)} MiB"
        capacity = "sopra la RAM fisica" if mib * 1024 * 1024 > ram else "entro la RAM fisica"
        return f"{label} di payload logico ({capacity})"
    if workload == "scale":
        return f"{integer(coords[0])} righe × {integer(coords[1])} colonne"
    if workload in ("read", "mixed"):
        return f"{integer(coords[0])} righe, {integer(coords[2])} partecipanti, {integer(coords[1])} tentativi per client"
    if workload == "recovery":
        return f"{integer(coords[0])} righe"
    return f"{integer(coords[0])} righe, {integer(coords[1])} ripetizioni per operazione"


def operation_label(base):
    for suffix, message in (("_warm", "ripetuta"), ("_execute", "esecuzione"),
                            ("_commit_checkpoint", "commit e checkpoint")):
        if base.endswith(suffix):
            return f"{operation_label(base.removesuffix(suffix))}, {message}"
    return OPERATIONS.get(base, base.replace("_", " "))


def statistic(metric):
    for suffix in STATISTICS:
        if metric.endswith(suffix):
            return metric.removesuffix(suffix), suffix
    return None


def metric_label(metric, workload):
    if workload == "recovery" and metric == "wall_ns":
        return "Durata totale del recupero nel processo padre"
    if metric in LABELS:
        return LABELS[metric]
    if metric.endswith("_service_operations_per_second"):
        base = metric.removesuffix("_service_operations_per_second")
        return f"{operation_label(base)} · frequenza di servizio"
    sample = statistic(metric)
    if sample:
        base, suffix = sample
        return f"{operation_label(base)} · {STATISTICS[suffix]}"
    if metric.endswith("_peak_rss_bytes"):
        phase = metric.removesuffix("_peak_rss_bytes") + "_ns"
        return f"Picco RSS, {LABELS.get(phase, phase.removesuffix('_ns')).lower()}"
    # Emit unknown future metrics rather than silently dropping their measurements.
    return f"`{metric}`"


def metric_group(metric):
    if metric.startswith(("process_", "attributed_write_bytes_per_")):
        return GROUPS[4]
    if "rss_bytes" in metric or metric in ("main_bytes_per_row", "main_bytes", "allocated_bytes", "wal_bytes",
                                           "main_before_reopen_bytes", "wal_before_reopen_bytes"):
        return GROUPS[3]
    if statistic(metric):
        return GROUPS[1]
    if metric.endswith(("_ns", "_per_second")):
        return GROUPS[0]
    return GROUPS[2]


def metric_order(metric):
    sample = statistic(metric)
    if sample:
        base, suffix = sample
        return base, STAT_ORDER[suffix]
    return metric, -1


def unit(metric, values):
    maximum = max(values, default=Decimal(0))
    if metric.endswith("_available"):
        return "0/1", Decimal(1), 0
    if metric == "process_energy_nj":
        return scaled(maximum, (("J", 10**9), ("mJ", 10**6), ("µJ", 10**3), ("nJ", 1)))
    if metric.endswith("_ns"):
        return scaled(maximum, (("s", 10**9), ("ms", 10**6), ("µs", 10**3), ("ns", 1)))
    if metric.endswith(("_bytes", "_bytes_per_second")):
        suffix = "/s" if metric.endswith("_per_second") else ""
        return scaled(maximum, tuple((name + suffix, factor) for name, factor in
                                     (("GiB", 2**30), ("MiB", 2**20), ("KiB", 2**10), ("B", 1))))
    if metric.endswith("_rows_per_second"):
        return "righe/s", Decimal(1), 1
    if metric.endswith("_per_second"):
        return "op/s", Decimal(1), 2
    if metric.endswith("_percent"):
        return "%", Decimal(1), 2
    if metric.endswith("_watts"):
        return "W", Decimal(1), 4
    if metric == "main_bytes_per_row":
        return "B/riga", Decimal(1), 2
    if metric.startswith("attributed_write_bytes_per_"):
        return "×", Decimal(1), 3
    if metric == "process_cpu_ns_per_logical_row":
        return "ns/riga", Decimal(1), 2
    if metric == "process_energy_nj_per_logical_row":
        return "nJ/riga", Decimal(1), 2
    if metric == "process_energy_joules_per_logical_gib":
        return "J/GiB", Decimal(1), 3
    return "unità", Decimal(1), 1


def scaled(maximum, choices):
    for label, factor in choices:
        if maximum >= factor or factor == 1:
            return label, Decimal(factor), 3
    raise ValueError("unit scale has no base")


def ratio(metric, value, reference):
    if (value is None or reference is None or reference == 0 or
            metric.endswith(("_samples", "_available")) or
            metric in {"completed_reads", "completed_writes", "read_busy", "write_busy", "logical_payload_bytes"}):
        return "—"
    return number(value / reference, 3) + "×"


def metric_cells(data, metric):
    values = [data[engine].get(metric) for engine in ENGINES]
    label, factor, places = unit(metric, [value for value in values if value is not None])
    formatted = [number(value / factor, places) if value is not None else "n.d." for value in values]
    relative = [ratio(metric, value, values[-1]) for value in values[:2]]
    return [label, *formatted, *relative]


def metric_table(lines, data, names, workload):
    lines.extend(["| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |",
                  "|---|---|---:|---:|---:|---:|---:|"])
    for metric in sorted(names, key=metric_order):
        lines.append("| " + " | ".join([metric_label(metric, workload), *metric_cells(data, metric)]) + " |")
    lines.append("")


def executive_summary(lines, plan, matched, metrics, environment):
    selections = {}
    for profile, (workload, coords, _) in plan.items():
        if profile not in matched:
            continue
        if workload == "scale" and coords == (1_000_000, 30):
            selections[profile] = ("durable_load_rows_per_second", "complete_load_rows_per_second",
                                   "commit_checkpoint_ns", "count_first_ns", "wide_page_first_ns",
                                   "peak_rss_bytes", "main_bytes",
                                   "attributed_write_bytes_per_logical_payload_byte",
                                   "process_cpu_ns_per_logical_row", "process_energy_nj_per_logical_row")
        elif workload == "read" and coords[2] in (4, 8):
            selections[profile] = ("completed_operations_per_second", "read_p99_ns")
        elif workload == "mixed" and coords[2] in (4, 8):
            selections[profile] = ("completed_writes_with_checkpoint_per_second",
                                   "completed_operations_with_checkpoint_per_second")
    for workload, keys in (
        ("recovery", ("wall_ns",)),
        ("large", ("logical_read_with_open_bytes_per_second", "process_peak_rss_bytes", "main_bytes",
                   "attributed_write_bytes_per_logical_payload_byte",
                   "process_cpu_ns_per_logical_row", "process_energy_nj_per_logical_row",
                   "process_energy_joules_per_logical_gib")),
    ):
        candidates = [profile for profile in plan if profile in matched and plan[profile][0] == workload]
        if candidates:
            selections[max(candidates, key=lambda profile: plan[profile][1])] = keys
    if not selections:
        return
    lines.extend(["## Sintesi dei risultati comparabili", "",
                  "| Profilo | Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |",
                  "|---|---|---|---:|---:|---:|---:|---:|"])
    for profile, keys in selections.items():
        workload, coords, _ = plan[profile]
        name = f"{FAMILIES[workload]} · {profile_name(workload, coords, environment['ram_bytes'])}"
        data = metrics[profile]
        for key in keys:
            if any(key in data[engine] for engine in ENGINES):
                lines.append("| " + " | ".join([name, metric_label(key, workload), *metric_cells(data, key)]) + " |")
    lines.append("")


def overview(lines, plan, counts, matched, failed, environment, directory, output):
    lines.extend(["## Copertura osservata", "",
                  "| Profilo | Dimensione e carico | Delta | Consolidato | Riferimento | Stato |",
                  "|---|---|---:|---:|---:|---|"])
    for profile, (workload, coords, repeats) in plan.items():
        complete = profile in matched
        cells = [f"{counts[(profile, engine)]['ok']}/{repeats}" for engine in ENGINES]
        status = "Completo" if complete else "Parziale"
        if complete and repeats == 1:
            status += " (1 osservazione per motore)"
        lines.append("| " + " | ".join([FAMILIES[workload], profile_name(workload, coords, environment["ram_bytes"]),
                                            *cells, status]) + " |")
    lines.append("")
    if failed:
        lines.extend(["### Osservazioni respinte", ""])
        for profile in plan:
            for engine, pair, diagnostic in failed[profile]:
                lines.append(f"- `{profile}`, `{engine}`, replica {pair}: "
                             f"[diagnostica]({link(directory / diagnostic, output)}).")
        lines.extend(["", "Le osservazioni respinte sono presenti nei grezzi. "
                      "I profili parziali sono esclusi dalle tabelle comparative.", ""])


def render(directory, output):
    environment = json.loads((directory / "environment.json").read_text(encoding="utf-8"))
    outcome = json.loads((directory / "outcome.json").read_text(encoding="utf-8"))
    plan = plan_records(environment)
    counts, failed, matched, derived = load_counts(directory, plan, outcome)
    metrics = load_summary(directory, plan, matched)
    add_derived_metrics(metrics, plan, matched, derived)
    compiler = environment["compiler"].splitlines()[0]
    macos = ", ".join(line.split(":", 1)[-1].strip() for line in environment["macos"].splitlines())
    lines = ["# Campagna nativa comparativa", "",
             f"Host **{escape(environment['host'])}**, {integer(environment['processors'])} processori logici, "
             f"{number(Decimal(environment['ram_bytes']) / 2**30)} GiB di RAM. {escape(macos)}. "
             f"{escape(compiler)}. Build **{escape(environment['build']['CMAKE_BUILD_TYPE'])}**.", "",
             f"Revisione di base del checkout `{escape(environment['git_head'])}`. "
             f"Manifesto dei sorgenti effettivi `{escape(environment['source_manifest_sha256'])}`.", "",
             f"Osservazioni accettate **{integer(outcome['accepted'])}/{integer(outcome['observations'])}**; "
             f"respinte **{integer(outcome['failed'])}**. Profili comparabili completi "
             f"**{integer(outcome['matched_profiles'])}/{integer(outcome['profiles'])}**.", "",
             "[Tabella completa con mediane e intervalli osservati tra processi]"
             f"({link(directory / 'summary.csv', output)}) · "
             f"[Dati grezzi]({link(directory / 'raw.jsonl.gz', output)}) · "
             f"[Ambiente e piano]({link(directory / 'environment.json', output)}) · "
             f"[Esito campagna]({link(directory / 'outcome.json', output)})", "",
             "## Interpretazione degli indicatori", "",
             "- Le tabelle mostrano mediane per profilo delle osservazioni indipendenti accettate. "
             "Le colonne dei rapporti esprimono il valore V3 diviso il valore del riferimento. "
             "Latenze inferiori e throughput superiori sono favorevoli; le risorse e i rapporti di occupazione "
             "richiedono il confronto delle condizioni del carico.",
             "- La frequenza di servizio divide il numero dei campioni per la somma delle rispettive durate. "
             "Nel carico concorrente la frequenza effettiva di completamento usa il tempo wall dei partecipanti "
             "e tiene quindi conto dell'esecuzione simultanea.",
             "- Nel carico misto le frequenze con checkpoint finale incluso sono derivate nel rapporto "
             "dai grezzi per processo, dividendo le scritture completate o la somma di letture e scritture completate "
             "per il tempo wall più il checkpoint finale e calcolando poi la mediana delle repliche. "
             "Il carico offre un insieme finito di tentativi; le frequenze riguardano i completamenti effettivi. "
             "Un mix offerto in regime stazionario con durata e proporzioni fissate richiede un esperimento separato.",
             "- P50, P95 e P99 sono mediane tra processi delle statistiche dei singoli carichi. "
             "Per P95 e P99 si usa il rango più prossimo superiore con almeno 20 e 100 campioni per processo, "
             "rispettivamente. I campioni sono descrittivi del disegno di prova; una singola osservazione "
             "indipendente non stima la variabilità tra processi.",
             "- Il profilo delta e quello consolidato applicano gli stessi oracoli del riferimento; "
             "il consolidamento ha una fase misurata separata. Il throughput completo include questa fase "
             "quando prevista, il checkpoint del riferimento e il commit nativo.",
             "- La telemetria di scala e dataset partizionati copre l'intero ciclo del carico. "
             "La telemetria seriale CRUD, analitica e TEXT e quella concorrente riguarda la fase operativa "
             "dopo preparazione separata; nel recupero comprende esclusivamente il processo padre in riapertura. "
             "I valori di picco RSS riguardano il processo fino al campionamento; l'occupazione CPU può superare "
             "100% con più partecipanti.",
             "- I byte letti e scritti e le operazioni di blocco sono contatori di risorse attribuiti al processo "
             "dal sistema operativo (proxy, distinti dal traffico fisico e dagli IOPS del dispositivo). "
             "Il rapporto tra byte attribuiti in scrittura e dimensione finale del file è un indicatore normalizzato, "
             "distinto dall'amplificazione fisica delle scritture. L'energia e la potenza medie sono attribuzioni "
             "native del processo; `n.d.` indica telemetria o metrica indisponibile.",
             "- Per scala e dataset partizionati il rapporto normalizzato sul payload logico usa al denominatore "
             "otto byte per cella SQL BIGINT nella scala e i byte TEXT verificati nei dataset partizionati. "
             "Il numeratore è il traffico di scrittura attribuito al processo durante l'intera osservazione. "
             "CPU ed energia per riga logica e, per i dataset partizionati, energia per GiB logico, sono derivate "
             "dai grezzi della stessa intera osservazione. I rapporti sono calcolati per replica e poi medianati. "
             "L'amplificazione fisica delle scritture richiede un protocollo a livello dispositivo.",
             "- La preparazione concorrente, il checkpoint finale e la riapertura dopo interruzione sono fasi "
             "esplicite. La prova applica la perdita del processo con cache gestita dal sistema operativo; "
             "la perdita di alimentazione e la cache fisica fredda richiedono protocolli distinti.",
             "- I carichi SQL sono comuni, verificati e limitati alle funzioni ammesse. Il confronto include "
             "operazioni OLTP e analitiche proprie della campagna; punteggi ufficiali standardizzati richiedono "
             "specifiche e protocolli di certificazione ulteriori. BLOB non fa parte del sottoinsieme comune "
             "misurato. Il dataset sopra RAM è attestato soltanto quando il payload logico completamente verificato "
             "supera la capacità fisica indicata dal piano e dal risultato.",
             ""]
    executive_summary(lines, plan, matched, metrics, environment)
    overview(lines, plan, counts, matched, failed, environment, directory, output)
    family = None
    for profile, (workload, coords, repeats) in plan.items():
        if workload != family:
            lines.extend([f"## {FAMILIES[workload]}", ""])
            family = workload
        lines.extend([f"### {profile_name(workload, coords, environment['ram_bytes'])}", ""])
        if profile not in matched:
            lines.extend(["Profilo parziale. Consultare gli esiti e la diagnostica nella copertura osservata.", ""])
            continue
        data = metrics[profile]
        replication = ("Una osservazione indipendente per motore." if repeats == 1 else
                       f"{integer(repeats)} osservazioni indipendenti per motore.")
        lines.extend([replication + " Rapporti non definiti o non pertinenti: —.", ""])
        optional_metrics = {"process_energy_nj", "process_average_power_watts", "process_page_faults"}
        if workload in ("scale", "large"):
            optional_metrics.add("process_energy_nj_per_logical_row")
        if workload == "large":
            optional_metrics.add("process_energy_joules_per_logical_gib")
        names = optional_metrics.union(*(set(engine_metrics) for engine_metrics in data.values()))
        for group in GROUPS:
            group_names = [metric for metric in names if metric_group(metric) == group]
            if not group_names:
                continue
            lines.extend([f"#### {group}", ""])
            metric_table(lines, data, group_names, workload)
    return "\n".join(lines).rstrip() + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("campaign", type=Path, help="directory of completed campaign results")
    parser.add_argument("--output", type=Path, help="output Markdown (default: campaign/results.md)")
    args = parser.parse_args()
    directory = args.campaign.resolve(strict=True)
    output = args.output.absolute() if args.output else directory / "results.md"
    require(not output.is_symlink() and output.parent.is_dir(), "unsafe report output path")
    require(output.suffix.lower() == ".md", "report output must be Markdown")
    markdown = render(directory, output)
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=output.parent,
                                     prefix=".reference-report-", delete=False) as staged:
        temporary = Path(staged.name)
        try:
            staged.write(markdown)
            staged.close()
            temporary.replace(output)
        finally:
            temporary.unlink(missing_ok=True)
    print(output)


if __name__ == "__main__":
    main()
