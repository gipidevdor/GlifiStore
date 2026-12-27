#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Render verified mixed-coordinate consolidation observations as readable Markdown."""

import argparse
import csv
import importlib.util
import json
from pathlib import Path


RUNNER = Path(__file__).with_name("mixed-campaign.py")
SPEC = importlib.util.spec_from_file_location("mixed_campaign", RUNNER)
CAMPAIGN = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CAMPAIGN)

METRICS = {
    "consolidate_ns": ("Consolidamento durevole", "ms", 1e6),
    "main_before_bytes": ("File principale prima", "MiB", 2**20),
    "main_after_bytes": ("File principale dopo", "MiB", 2**20),
    "new_main_pages": ("Pagine aggiunte al file principale", "pagine", 1),
    "retained_versions": ("Versioni di riga conservate", "righe", 1),
    "dirty_groups": ("Gruppi interessati dall’append", "gruppi", 1),
    "clean_groups": ("Gruppi precedenti puliti", "gruppi", 1),
    "clean_groups_reused": ("Gruppi con stessi PageRef", "gruppi", 1),
    "write_bytes": ("Scritture attribuite dal sistema", "MiB", 2**20),
    "read_bytes": ("Letture attribuite dal sistema", "MiB", 2**20),
    "cpu_total_ns": ("CPU", "ms", 1e6),
    "current_rss_bytes": ("RSS corrente dopo consolidamento", "MiB", 2**20),
    "peak_rss_bytes": ("Picco RSS fino alla fine del consolidamento", "MiB", 2**20),
    "setup_peak_rss_bytes": ("Picco RSS prima del consolidamento", "MiB", 2**20),
    "peak_rss_growth_bytes": ("Incremento del picco RSS", "MiB", 2**20),
}


def number(value, decimals=2):
    return f"{value:,.{decimals}f}".translate(str.maketrans(",.", ".,"))


def display(metric, value):
    _, unit, scale = METRICS[metric]
    return number(float(value) / scale, 0 if unit in ("pagine", "righe", "gruppi") else 3)


def ratio(value):
    return f"{number(float(value), 3)}×" if value else "—"


def render(directory):
    CAMPAIGN.verify(directory)
    environment = json.loads((directory / "mixed-environment.json").read_text(encoding="utf-8"))
    statistics = {}
    with (directory / "mixed-summary.csv").open(encoding="utf-8", newline="") as source:
        for row in csv.DictReader(source):
            key = int(row["rows"]), row["metric"]
            if key in statistics:
                raise ValueError(f"duplicate incremental summary row {key}")
            statistics[key] = row
    expected = {(rows, metric) for rows in CAMPAIGN.PROFILES for metric in METRICS}
    if set(statistics) != expected:
        raise ValueError("incremental metric inventory differs from the accepted profiles")
    lines = [
        "# Consolidamento incrementale dei gruppi colonnari a coordinate miste",
        "",
        f"{len(CAMPAIGN.PROFILES) * environment['repeats'] * len(CAMPAIGN.ARMS)} osservazioni native "
        f"indipendenti, {environment['repeats']} coppie per profilo, due revisioni GlifiStore Release arm64.",
        "",
        "Il carico parte da un segmento fisico di otto colonne con chiave primaria BIGINT, BOOLEAN "
        "nullable, DATE, DECIMAL(8,2) nullable, TIMESTAMP(3), TIME(0), INTERVAL YEAR TO MONTH e BIGINT "
        "interamente NULL. Si aggiungono 32 righe con una transazione prima del secondo consolidamento. "
        "Le dimensioni finali sono 7.199, 10.000, 100.000 e 1.000.000 righe. Il primo profilo attraversa "
        "la soglia di geometria packed, attivando la ricostruzione completa. I tre profili successivi "
        "ammettono la conservazione dei gruppi immutati. Entrambe le revisioni usano il consolidamento "
        "paginato esplicitamente abilitato e la durabilità ordinaria.",
        "",
        "L'intervallo misurato copre il secondo consolidamento pubblico, dalla preparazione alla "
        "pubblicazione durevole. Caricamento, primo consolidamento, append, verifica del predecessore e "
        "controlli dopo riapertura sono esterni all'intervallo. Il probe osserva tutti i locatori prima "
        "della misura e verifica tutte le celle dopo riapertura con la formula deterministica. Controlla "
        "inoltre ogni identità e versione, il riferimento dell'indice, la revisione logica e i riferimenti "
        "dei gruppi precedenti. Il percorso incrementale mantiene la verifica dei gruppi puliti e "
        "costruisce gli scratch e le immagini dei soli gruppi sporchi.",
        "",
        "[Osservazioni](mixed-raw.jsonl) · [CSV completo](mixed-summary.csv) · "
        "[Ambiente e identità](mixed-environment.json) · [Comandi](mixed-commands.jsonl)",
        "",
        "## Sintesi per profilo",
        "",
        "| Righe | Geometria | Gruppi sporchi | Gruppi puliti riutilizzati | "
        "Consolidamento prima → dopo (ms) | Pagine aggiunte prima → dopo | Scritture prima → dopo (MiB) | "
        "Picco RSS prima → dopo (MiB) | Rapporto appaiato durata |",
        "| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for rows in CAMPAIGN.PROFILES:
        def extract(metric):
            return statistics[rows, metric]
        dirty = extract("dirty_groups")["candidate"]
        reused = extract("clean_groups_reused")["candidate"]
        clean = extract("clean_groups")["candidate"]
        geometry = "Ricostruzione completa" if rows == 7_199 else "Incrementale"
        cells = [f"{rows:,}".replace(",", "."), geometry, dirty, f"{reused}/{clean}"]
        for metric in ("consolidate_ns", "new_main_pages", "write_bytes", "peak_rss_bytes"):
            record = extract(metric)
            cells.append(f"{display(metric, record['prior'])} → {display(metric, record['candidate'])}")
        cells.append(ratio(extract("consolidate_ns")["candidate_over_prior_paired"]))
        lines.append("| " + " | ".join(cells) + " |")
    lines += [
        "",
        "## Risultati completi",
        "",
        "Le celle riportano le mediane per revisione. Il rapporto è la mediana dei rapporti "
        "candidato/precedente delle coppie indipendenti. Il trattino indica un denominatore nullo. "
        "Il picco RSS include la preparazione già completata. L'incremento rispetto alla misura "
        "precedente descrive il nuovo massimo osservato, inclusi gli overhead di processo. I byte "
        "attribuiti dal sistema, il picco di memoria e l'estensione del main sono grandezze distinte. "
        "La misura delle scritture si riferisce al processo e all'intervallo strumentato.",
        "",
    ]
    for rows in CAMPAIGN.PROFILES:
        population = f"{rows:,}".replace(",", ".")
        lines.extend([
            f"### {population} righe × 8 colonne, 32 righe aggiunte",
            "",
            "| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |",
            "| --- | --- | ---: | ---: | ---: |",
        ])
        for metric in METRICS:
            label, unit, _ = METRICS[metric]
            record = statistics[rows, metric]
            lines.append(f"| {label} | {unit} | {display(metric, record['prior'])} | "
                         f"{display(metric, record['candidate'])} | {ratio(record['candidate_over_prior_paired'])} |")
        lines.append("")
    lines.extend([
        "La qualificazione riguarda identità dense, le coordinate esatte e NULL del profilo, "
        "il proprietario verificato e la geometria osservata. L'estensione copre il consolidamento "
        "paginato esplicito. TEXT e REAL colonnari, mutazioni miste con conservazione generalizzata "
        "dei segmenti, consolidamento incrementale a più segmenti e politiche adattive in background "
        "restano punti aperti.",
        "",
    ])
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=Path(__file__).parent)
    args = parser.parse_args()
    (args.directory / "mixed-results.md").write_text(render(args.directory), encoding="utf-8")


if __name__ == "__main__":
    main()
