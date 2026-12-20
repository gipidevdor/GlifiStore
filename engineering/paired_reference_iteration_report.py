#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Render the validated paired analytical qualification without changing its observations."""

import argparse
import csv
import sys
from collections import defaultdict
from pathlib import Path

sys.dont_write_bytecode = True
import validate_reference_campaign as validation


ANALYTIC = {
    "full_scan_median_ns": "Scansione completa",
    "non_indexed_order_median_ns": "Ordinamento non indicizzato",
    "grouped_join_median_ns": "JOIN con aggregazione",
    "three_table_join_median_ns": "JOIN a tre relazioni",
    "window_rank_median_ns": "ROW_NUMBER con finestra",
}
ANALYTIC_DETAIL = {
    "setup_open_ns": "Apertura per caricamento", "setup_load_ns": "Caricamento SQL",
    "setup_commit_ns": "Commit e checkpoint", "consolidate_ns": "Consolidamento",
    "setup_ns": "Preparazione completa",
    "full_scan_service_operations_per_second": "Scansioni al secondo",
    "non_indexed_order_service_operations_per_second": "Ordinamenti al secondo",
    "grouped_join_service_operations_per_second": "JOIN aggregati al secondo",
    "three_table_join_service_operations_per_second": "JOIN a tre relazioni al secondo",
    "window_rank_service_operations_per_second": "Ranking al secondo",
}
SCALE = {
    "load_ns": "Caricamento SQL", "commit_checkpoint_ns": "Commit e checkpoint",
    "consolidate_ns": "Consolidamento", "open_ns": "Apertura", "reopen_ns": "Riapertura",
    "load_rows_per_second": "Righe caricate al secondo",
    "durable_load_rows_per_second": "Righe durevoli al secondo prima del consolidamento",
    "complete_load_rows_per_second": "Righe al secondo con tutte le fasi",
    "rollback_ns": "Rollback", "count_first_ns": "COUNT iniziale", "count_warm_median_ns": "COUNT ripetuto",
    "filtered_sum_first_ns": "SUM iniziale", "filtered_sum_warm_median_ns": "SUM ripetuta",
    "grouped_count_first_ns": "GROUP BY iniziale", "grouped_count_warm_median_ns": "GROUP BY ripetuto",
    "point_first_ns": "Ricerca puntuale iniziale", "point_warm_median_ns": "Ricerca puntuale ripetuta",
    "wide_page_first_ns": "Intervallo iniziale", "wide_page_warm_median_ns": "Intervallo ripetuto",
    "equi_join_first_ns": "JOIN iniziale dopo intervallo", "equi_join_warm_median_ns": "JOIN ripetuto",
}
RESOURCES = {
    "process_peak_rss_bytes": "Picco RSS processo", "process_current_rss_bytes": "RSS finale",
    "main_bytes": "File principale", "allocated_bytes": "Spazio allocato",
    "process_wall_ns": "Tempo totale processo",
    "process_cpu_total_ns": "CPU totale attribuita", "process_disk_read_bytes": "Letture attribuite",
    "process_disk_write_bytes": "Scritture attribuite", "process_energy_nj": "Energia attribuita",
}


def unit(metric):
    if metric.endswith("_operations_per_second"):
        return 1, "op/s"
    if metric.endswith("_rows_per_second"):
        return 1, "righe/s"
    if metric.endswith("_nj"):
        return 1e9, "J"
    if metric.endswith("_ns"):
        return 1e6, "ms"
    if metric.endswith("_bytes"):
        return 1024 ** 2, "MiB"
    return 1, ""


def number(value, divisor):
    return f"{float(value) / divisor:,.3f}" if value else "—"


def ratio(row):
    if not row["median_candidate_over_prior"]:
        return "—"
    def display(value):
        numeric = float(value)
        return f"{numeric:.4g}" if 0 < numeric < 0.01 else f"{numeric:.3f}"
    return (f'{display(row["median_candidate_over_prior"])}× '
            f'[{display(row["min_candidate_over_prior"])}, {display(row["max_candidate_over_prior"])}]')


def table(groups, metrics):
    lines = ["| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |",
             "| --- | --- | ---: | ---: | ---: | ---: | ---: |"]
    for metric, label in metrics.items():
        group = groups.get(metric)
        if not group:
            continue
        delta, consolidated = group.get("delta"), group.get("consolidated")
        divisor, name = unit(metric)
        def transition(row):
            return (f'{number(row["prior_median"], divisor)} → {number(row["candidate_median"], divisor)}') if row else "—"
        ref = delta or consolidated
        lines.append(f"| {label} | {name} | {transition(delta)} | {ratio(delta) if delta else '—'} | "
                     f"{transition(consolidated)} | {ratio(consolidated) if consolidated else '—'} | "
                     f'{number(ref["reference_median"], divisor)} |')
    return lines


def rank_owner_table(directory):
    summary = validation.regular(directory / "rank-owner-summary.csv")
    outcome = validation.read_json(directory / "outcome.json")
    validation.require(summary.stat().st_size <= validation.MAX_LINE, "oversized rank owner summary")
    lines = ["## Ranking per proprietario e riapertura", "",
             f'{outcome["accepted"]} osservazioni indipendenti e {outcome["verified_rank_queries"]} query verificate integralmente.',
             "Ogni prova prepara la stessa relazione, esegue il primo ranking sul proprietario appena pubblicato, "
             "chiude e riapre il file, poi esegue la prima lettura e tre ripetizioni. "
             "I picchi RSS comprendono la vita del processo sino alla lettura. La cache fisica resta gestita dal sistema operativo.",
             "", "[Riepiloghi](rank-owner/rank-owner-summary.csv) · [Dati grezzi](rank-owner/rank-owner-raw.jsonl) · "
             "[Ambiente](rank-owner/environment.json) · [Esito](rank-owner/outcome.json)", "",
             "| Righe | Layout | Fase | Prima (ms) | Dopo (ms) | C/P [min, max] | Picco RSS prima → dopo (MiB) |",
             "| ---: | --- | --- | ---: | ---: | ---: | ---: |"]
    with summary.open(newline="", encoding="utf-8") as source:
        observations = defaultdict(dict)
        for row in csv.DictReader(source, strict=True):
            coordinate = (row["rows"], row["engine"], row["stage"])
            validation.require(row["metric"] not in observations[coordinate], "duplicate rank owner summary row")
            observations[coordinate][row["metric"]] = row
    stages = {"initial_live": "Primo sul file appena pubblicato", "reopened_first": "Prima dopo riapertura",
              "reopened_repeat": "Ripetuta dopo riapertura"}
    for (rows, engine, stage), metrics in observations.items():
        latency, rss = metrics["ns"], metrics["peak_after_bytes"]
        lines.append(f'| {rows} | {engine} | {stages[stage]} | {number(latency["prior_median"], 1e6)} | '
                     f'{number(latency["candidate_median"], 1e6)} | {ratio(latency)} | '
                     f'{number(rss["prior_median"], 1024 ** 2)} → {number(rss["candidate_median"], 1024 ** 2)} |')
    return lines + [""]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    env = validation.read_json(output / "environment.json")
    outcome = validation.read_json(output / "outcome.json")
    groups = defaultdict(lambda: defaultdict(dict))
    summary = validation.regular(output / "paired-summary.csv")
    validation.require(summary.stat().st_size <= validation.MAX_LINE, "oversized paired summary")
    with summary.open(newline="", encoding="utf-8") as source:
        for row in csv.DictReader(source, strict=True):
            profile = (row["workload"], row["rows"], row["columns_or_operations"])
            metric = groups[profile][row["metric"]]
            validation.require(row["engine"] not in metric, "duplicate paired summary row")
            metric[row["engine"]] = row
    lines = ["# Qualificazione nativa appaiata degli operatori analitici", "",
             f'Osservazioni accettate **{outcome["accepted"]}** in **{outcome["matched_profiles"]}** profili completi.',
             f'Revisione di base `{env["arms"]["prior"]["revision"]}`. '
             f'Manifesto candidato `{env["arms"]["candidate"]["source_manifest_sha256"]}`.', "",
             "[Tabella completa](paired-summary.csv) · [Dati grezzi](paired-raw.jsonl.gz) · [Ambiente](environment.json) · [Esito](outcome.json)", "",
             "Le fasi analitiche mantengono le query e la sequenza della campagna precedente. "
             "I rapporti C/P sono mediane dei rapporti delle singole coppie candidato/prior, con intervallo osservato. "
             "La colonna riferimento mostra la mediana delle osservazioni indipendenti. "
             "Per tempi, memoria ed energia un rapporto C/P inferiore a 1 indica una riduzione. "
             "Per le operazioni al secondo un rapporto superiore a 1 indica un incremento. "
             "L'energia e il traffico I/O sono attribuzioni del processo.", ""]
    large = groups.get(("analytic", "100000", "3"))
    if large:
        lines.extend(["## Sintesi analitica, 100.000 righe", ""])
        lines.extend(table(large, ANALYTIC | RESOURCES))
    lines.extend(["", "## Risultati per profilo", ""])
    for workload, coords, pairs in env["profiles"]:
        title = f"{coords[0]} righe × {coords[1]} colonne" if workload == "scale" else f"{coords[0]} righe, {coords[1]} ripetizioni analitiche"
        lines.extend([f"### {title} ({pairs} coppie)", ""])
        lines.extend(table(groups[(workload, *coords)],
                           (SCALE if workload == "scale" else ANALYTIC | ANALYTIC_DETAIL) | RESOURCES))
        lines.append("")
    if (output / "rank-owner").is_dir():
        lines.extend(rank_owner_table(output / "rank-owner"))
    (output / "results.md").write_text("\n".join(lines).rstrip() + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
