#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Render complete dedicated publication summaries after independent replay."""

import argparse
import csv
from itertools import groupby
from pathlib import Path

from group_cow_campaign import verify

LABELS = {
    "prior": "V3 prima",
    "ordinary": "V3 ordinario",
    "cow": "COW",
    "group": "Group commit",
    "group-cow": "Group + COW",
    "intent": "Intento sigillato",
    "reference": "Riferimento",
    "ordinary_over_prior_paired": "Ordinario/prima",
    "cow_over_ordinary_paired": "COW/ordinario",
    "group_over_ordinary_paired": "Group/ordinario",
    "group_cow_over_ordinary_paired": "Group+COW/ordinario",
    "group_cow_over_prior_paired": "Group+COW/prima",
    "group_cow_over_reference_paired": "Group+COW/riferimento",
    "cow_over_prior_paired": "COW/prima",
    "cow_over_intent_paired": "COW/intento",
    "cow_over_reference_paired": "COW/riferimento",
}

METRICS = {
    "total_ns": "Durata totale",
    "operations_per_second": "Operazioni durevoli",
    "conflicts": "Conflitti e ripetizioni",
    "physical_generations": "Generazioni fisiche",
    "logical_updates_per_generation": "Modifiche logiche per generazione",
    "checkpoint_ns": "Checkpoint finale",
    "main_bytes": "Estensione principale",
    "wal_before_checkpoint_bytes": "WAL prima del checkpoint",
    "reopen_ns": "Riapertura",
    "peak_rss_bytes": "Picco RSS",
    "current_rss_bytes": "RSS alla fine del carico",
    "write_bytes": "Scritture attribuite",
    "read_bytes": "Letture attribuite",
    "cpu_total_ns": "CPU attribuita",
    "energy_nj": "Energia attribuita",
    "load_ns": "Caricamento",
    "commit_ns": "Commit",
    "durable_ns": "Commit e checkpoint",
    "durable_rows_per_second": "Righe durevoli",
    "commit_write_bytes": "Scritture attribuite durante il commit",
    "commit_read_bytes": "Letture attribuite durante il commit",
    "commit_cpu_ns": "CPU attribuita durante il commit",
}

for interval, label in (("prepare", "Preparazione"), ("commit", "Conferma dal commit"),
                        ("submission", "Conferma dalla sottomissione"), ("operation", "Durata per operazione")):
    for quantile in ("p50", "p95", "p99"):
        METRICS[f"{interval}_{quantile}_ns"] = f"{label} {quantile.upper()}"


def number(value, decimals=3):
    return f"{value:,.{decimals}f}".translate(str.maketrans(",.", ".,"))


def scale(metric):
    if metric == "wal_before_checkpoint_bytes":
        return 1, "B", 0
    if metric.endswith("_bytes"):
        return 2 ** 20, "MiB", 3
    if metric == "reopen_ns":
        return 1e3, "µs", 3
    if metric.endswith("_ns"):
        return 1e6, "ms", 3
    if metric.endswith("_nj"):
        return 1e6, "mJ", 3
    if metric == "durable_rows_per_second":
        return 1, "righe/s", 2
    if metric == "operations_per_second":
        return 1, "op/s", 2
    if metric == "logical_updates_per_generation":
        return 1, "op/generazione", 3
    return 1, "unità", 0


def display(metric, field, value):
    if value == "":
        return "—"
    if field.endswith("_paired"):
        return number(float(value)) + "×"
    divisor, _, decimals = scale(metric)
    return number(float(value) / divisor, decimals)


def section(directory, prefix, coordinate_count, title, explanation):
    with (directory / f"{prefix}-summary.csv").open(encoding="utf-8", newline="") as source:
        reader = csv.DictReader(source)
        coordinates = reader.fieldnames[:coordinate_count]
        fields = reader.fieldnames[coordinate_count + 1:]
        rows = list(reader)
    yield f"## {title}\n"
    yield explanation + "\n"
    yield f"[CSV verificato]({prefix}-summary.csv) · [Osservazioni grezze]({prefix}-raw.jsonl)\n"
    for profile, group in groupby(rows, lambda row: tuple(row[column] for column in coordinates)):
        row_count = number(int(profile[0]), 0)
        if prefix == "group":
            heading = f"{row_count} righe, {profile[1]} aggiornamenti, {profile[2]} partecipanti"
        else:
            heading = f"{row_count} righe × {profile[1]} colonne"
        yield f"### {heading}\n"
        yield "| Indicatore | Unità | " + " | ".join(LABELS[field] for field in fields) + " |"
        yield "| --- | --- | " + " | ".join("---:" for _ in fields) + " |"
        for row in group:
            metric = row["metric"]
            yield "| " + " | ".join([METRICS[metric], scale(metric)[1],
                                        *(display(metric, field, row[field]) for field in fields)]) + " |"
        yield ""


def render(directory):
    verify(directory)
    parts = ["# Pubblicazione durevole COW e group commit", "",
             "315 osservazioni indipendenti accettate. Le tabelle riportano le mediane dei bracci "
             "e la mediana dei rapporti delle osservazioni appaiate. Le latenze per chiamata sono "
             "quantili nearest-rank per osservazione, seguiti dalla mediana delle cinque ripetizioni. "
             "I rapporti mantengono la direzione candidato/precedente dichiarata nelle intestazioni. "
             "I campioni con denominatore zero o indicatore non disponibile non producono un rapporto.", "",
             "[Identità delle build e ambiente](group-cow-environment.json) · [Comandi eseguiti](group-cow-commands.jsonl)", ""]
    parts.extend(section(directory, "group", 3, "Pubblicazioni concorrenti su chiavi disgiunte",
                         "Ciascun giro avvia i client nativi sullo stesso snapshot e li sincronizza prima della "
                         "conferma. Il motore di riferimento usa connessioni durevoli indipendenti e un gate "
                         "di ammissione al singolo writer, in modo da evitare replay dovuti a busy. La "
                         "preparazione del riferimento comprende l'attesa del gate. La latenza dalla "
                         "sottomissione include questa attesa e la maturazione del commit, mentre la misura "
                         "dal commit riguarda la sola chiamata di conferma. Il tempo completo include il "
                         "checkpoint finale. La differenza fra generazioni native prima e dopo riapertura "
                         "misura il raggruppamento effettivamente ottenuto. Le righe di ogni profilo "
                         "sono verificate integralmente prima della chiusura e dopo la riapertura."))
    parts.extend(section(directory, "cow-bulk", 2, "Caricamento durevole con protocollo COW",
                         "Stesso input SQL, stessa cardinalità e stessi valori della campagna precedente. "
                         "L'intervallo commit e checkpoint comprende la pubblicazione, la verifica della "
                         "dimensione WAL intermedia e il checkpoint esplicito. La verifica dopo la riapertura "
                         "controlla ogni cella con il cursore nativo e con finestre SQL ordinate del riferimento. "
                         "La telemetria di I/O esprime i byte attribuiti dal sistema operativo al processo; "
                         "il testimone separato delle richieste software documenta il layout e l'ordine delle sincronizzazioni."))
    return "\n".join(parts) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=Path(__file__).parent)
    args = parser.parse_args()
    (args.directory / "group-cow-results.md").write_text(render(args.directory), encoding="utf-8")


if __name__ == "__main__":
    main()
