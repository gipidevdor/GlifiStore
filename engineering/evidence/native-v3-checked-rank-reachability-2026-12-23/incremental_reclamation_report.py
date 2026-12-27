#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Render exact paired reclamation records in reader-friendly units."""

import argparse
import csv
import json
from pathlib import Path
import statistics


LABELS = {
    "wall_ns": ("Latenza", "ms", 1e6),
    "cpu_total_ns": ("CPU", "ms", 1e6),
    "disk_read_bytes": ("Letture attribuite", "MiB", 2**20),
    "disk_write_bytes": ("Scritture attribuite", "MiB", 2**20),
    "peak_rss_bytes": ("Picco RSS processo", "MiB", 2**20),
}
PHASES = {"first_metrics": "Primo censimento a freddo", "second_metrics": "Censimento dopo modifica disgiunta"}


def number(value, divisor=1):
    return f"{float(value)/divisor:,.3f}".replace(",", " ").replace(".", ",")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    root = args.directory
    records = [json.loads(line) for line in (root / "reclamation-raw.jsonl").read_text().splitlines()]
    with (root / "reclamation-summary.csv").open(newline="") as source:
        data = list(csv.DictReader(source))
    rows = sorted({int(record["rows"]) for record in records})
    out = ["# Reclamation incrementale per sottografo immutato", "",
           "[CSV completo](reclamation-summary.csv) · [Dati grezzi](reclamation-raw.jsonl) · "
           "[Comandi](reclamation-commands.jsonl) · [Identità probe](reclamation-probe-identity.json)", "",
           "Ogni coppia parte dalla copia byte per byte dello stesso file precedente, con 30 colonne. "
           "Il primo censimento recupera 255 pagine; una successiva INSERT disgiunta da 1 MiB consuma "
           "crediti, quindi il secondo censimento misura il riuso della prova completa di un sottografo. "
           "Tutte le celle e il payload sono verificati dopo riapertura, con file finale e WAL identici. "
           "Le metriche di I/O sono attribuite al processo, e il picco RSS include la storia del processo. "
           "Il riferimento è la stessa operazione sulla revisione precedente.", "",
           f"{len(records)} osservazioni native accettate. Le due fasi temporizzate sono distinte.", "",
           "| Righe | Freddo prima (ms) | Freddo dopo (ms) | Dopo modifica prima (ms) | Dopo modifica dopo (ms) | Pagine recuperate nel secondo censimento |", "| ---: | ---: | ---: | ---: | ---: | ---: |"]
    for count in rows:
        samples = [row for row in data if int(row["rows"]) == count and row["metric"] == "wall_ns"]
        first = next(row for row in samples if row["phase"] == "first_metrics")
        second = next(row for row in samples if row["phase"] == "second_metrics")
        recovered = statistics.median(record["second_reclaimed"] for record in records if record["rows"] == count)
        out.append(f"| {count:,} | {number(first['prior_median'], 1e6)} | {number(first['candidate_median'], 1e6)} | {number(second['prior_median'], 1e6)} | {number(second['candidate_median'], 1e6)} | {recovered:g} |")
    for count in rows:
        for phase in PHASES:
            out.extend(("", f"## {count:,} righe — {PHASES[phase]}", "",
                        "| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |",
                        "| --- | --- | ---: | ---: | ---: |"))
            for row in data:
                if int(row["rows"]) != count or row["phase"] != phase:
                    continue
                label, unit, divisor = LABELS[row["metric"]]
                ratio = row["median_candidate_over_prior"]
                spread = f"{number(ratio)} [{number(row['min_candidate_over_prior'])}; {number(row['max_candidate_over_prior'])}]" if ratio else "—"
                out.append(f"| {label} | {unit} | {number(row['prior_median'], divisor)} | {number(row['candidate_median'], divisor)} | {spread} |")
    (root / "reclamation-results.md").write_text("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
