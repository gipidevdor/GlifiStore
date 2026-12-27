# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Render complete dedicated timing tables using the verified summary CSVs."""

import argparse
import csv
import itertools
import json
from pathlib import Path


PROFILE_GROUPS = (
    ("durable", "Piccoli commit durevoli", "Transazioni puntuali, checkpoint finale incluso. Il prefisso trattenuto è opzionale. Le conferme successive utilizzano un WAL sincronizzato e pagine home installate."),
    ("prepared", "Transazioni preparate sullo stesso snapshot", "Quattro preparazioni per gruppo, pubblicazione in ordine fisso, ripetizione delle transazioni respinte fino a ottenere gli stessi effetti. Il confronto misura le due revisioni GlifiStore."),
    ("bulk", "Commit di estensioni fresche", "Il nuovo intento sigillato è opzionale e viene ammesso solo nella geometria grande verificata. I due profili minori controllano il fallback. Il caricamento e il commit hanno intervalli separati."),
    ("typed", "Consolidamento di dieci tipi esatti", "Ogni braccio verifica tutte le celle dopo riapertura, con NULL e scala DECIMAL. Il precedente consolidamento misto conserva le righe. Le misure si riferiscono a cinque coppie per profilo."),
)


LABELS = {
    "prior": "V3 prima", "ordinary": "V3 dopo", "retained": "Prefisso trattenuto",
    "intent": "Intento sigillato", "reference": "Riferimento",
    "prior_delta": "Delta prima", "prior_consolidated": "Consolidato prima",
    "candidate_delta": "Delta dopo", "candidate_consolidated": "Consolidato dopo",
    "retained_over_prior_paired": "Trattenuto/prima", "retained_over_ordinary_paired": "Trattenuto/dopo",
    "intent_over_prior_paired": "Intento/prima", "intent_over_ordinary_paired": "Intento/dopo",
    "candidate_over_prior_paired": "Dopo/prima",
    "candidate_delta_over_prior_paired": "Delta dopo/prima",
    "candidate_consolidated_over_prior_paired": "Consolidato dopo/prima",
}

METRICS = {
    "ack_p50_ns": "Conferma P50", "ack_p95_ns": "Conferma P95", "ack_p99_ns": "Conferma P99",
    "prepare_p50_ns": "Preparazione P50", "prepare_ns": "Preparazione", "total_ns": "Durata totale",
    "operations_per_second": "Operazioni completate", "checkpoint_ns": "Checkpoint finale",
    "reopen_ns": "Riapertura", "write_bytes": "Byte scritti attribuiti dal sistema",
    "read_bytes": "Byte letti attribuiti dal sistema", "peak_rss_bytes": "Picco RSS",
    "main_bytes": "File principale", "wal_before_checkpoint_bytes": "WAL prima del checkpoint",
    "conflicts": "Conflitti", "first_attempt_successes": "Successi al primo tentativo",
    "first_commit_ns": "Commit al primo tentativo", "retry_ns": "Ripetizione",
    "load_ns": "Caricamento", "commit_ns": "Commit", "durable_ns": "Commit e checkpoint",
    "durable_rows_per_second": "Righe durevoli", "commit_write_bytes": "Scrittura attribuita durante commit",
    "commit_read_bytes": "Lettura attribuita durante commit", "commit_cpu_ns": "CPU durante commit",
    "consolidate_ns": "Consolidamento", "main_before_bytes": "File prima del consolidamento",
    "main_after_bytes": "File dopo il consolidamento", "consolidate_write_bytes": "Scritture del consolidamento",
    "count_first_ns": "COUNT prima chiamata", "range_first_ns": "Intervallo prima chiamata",
    "point_first_ns": "Lookup prima chiamata", "count_warm_median_ns": "COUNT caldo P50",
    "range_warm_median_ns": "Intervallo caldo P50", "point_warm_median_ns": "Lookup caldo P50",
}


def number(value, decimals=3):
    return f"{value:,.{decimals}f}".translate(str.maketrans(",.", ".,"))


def scale_for(metric):
    if metric.endswith("_ns"):
        return (1e3, "µs") if metric.startswith(("point_", "reopen_", "prepare_p50")) else (1e6, "ms")
    if metric.endswith("_bytes"):
        return 2 ** 20, "MiB"
    if metric.endswith("_per_second"):
        return 1, "righe/s" if metric.startswith("durable_rows") else "op/s"
    return 1, "unità"


def summary(directory, name, title, explanation):
    path = directory / f"{name}-summary.csv"
    with path.open(encoding="utf-8", newline="") as source:
        reader = csv.DictReader(source)
        coordinates = reader.fieldnames[:2]
        fields = reader.fieldnames[3:]
        records = list(reader)
    yield f"### {title}\n\n{explanation}\n\n[CSV verificato]({path.name}) · [Osservazioni grezze]({name}-raw.jsonl)\n"
    for key, group in itertools.groupby(records, lambda row: tuple(row[column] for column in coordinates)):
        dimension = "colonne" if coordinates[1] == "columns" else "operazioni"
        yield f"#### {int(key[0]):,} righe × {key[1]} {dimension}\n".replace(",", ".")
        yield "| Indicatore | Unità | " + " | ".join(LABELS[field] for field in fields) + " |"
        yield "| --- | --- | " + " | ".join("---:" for _ in fields) + " |"
        for row in group:
            metric = row["metric"]
            scale, unit = scale_for(metric)
            result = [METRICS[metric], unit]
            for field in fields:
                value = row[field]
                if not value:
                    result.append("—")
                elif field.endswith("_paired"):
                    result.append(f"{number(float(value))}×")
                else:
                    result.append(number(float(value) / scale, 0 if unit == "unità" else 3))
            yield "| " + " | ".join(result) + " |"
        yield ""


def protocol(directory):
    data = json.loads((directory / "durable-protocol-witness.json").read_text(encoding="utf-8"))
    yield "### Verifica delle richieste I/O del protocollo\n"
    yield ("Le quattro esecuzioni native con fault engine verificano tutte le celle e registrano le richieste "
           "effettive di trasferimento e sincronizzazione. W indica il WAL e M il file principale. "
           "I byte richiesti non sono una misura di traffico fisico o di scritture attribuite dal sistema. "
           "[Testimone completo](durable-protocol-witness.json).\n")
    yield "| Righe × colonne | Percorso | Pagine fresche | WAL (B) | File principale (B) | Privato (B) | Sync |"
    yield "| --- | --- | ---: | ---: | ---: | ---: | --- |"
    for record in data["records"]:
        _, rows, columns, mode = record["profile"]
        witness = record["protocol_witness"]
        values = [f"{rows} × {columns}", mode, record["geometry"]["fresh_frames"],
                  witness["wal_write_bytes"], witness["main_write_bytes"], witness["private_write_bytes"],
                  witness["sync_order"]]
        yield "| " + " | ".join(map(str, values)) + " |"
    yield ""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    print("\n## Campagne specifiche di durabilità e layout\n")
    print("Le tabelle riportano le mediane dei bracci e i rapporti appaiati verificati. Ogni durata è convertita dalle osservazioni in nanosecondi. I rapporti mantengono la direzione candidato/precedente. I checkpoint su WAL già vuoto possono avere durata nulla o vicina alla risoluzione del timer; i rapporti su questi intervalli descrivono il confronto delle durate osservate.\n")
    for name, title, explanation in PROFILE_GROUPS:
        print("\n".join(summary(args.directory, name, title, explanation)))
    print("\n".join(protocol(args.directory)))


if __name__ == "__main__":
    main()
