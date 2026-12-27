#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Render verified incremental column-group observations as readable Markdown."""

import argparse
import csv
import importlib.util
import json
from pathlib import Path


RUNNER = Path(__file__).with_name("incremental-campaign.py")
SPEC = importlib.util.spec_from_file_location("incremental_campaign", RUNNER)
CAMPAIGN = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CAMPAIGN)

METRICS = {
    "consolidate_ns": ("Consolidamento durevole", "ms", 1e6),
    "main_before_bytes": ("File principale prima", "MiB", 2**20),
    "main_after_bytes": ("File principale dopo", "MiB", 2**20),
    "new_main_pages": ("Pagine aggiunte al file principale", "pagine", 1),
    "retained_versions": ("Versioni di riga conservate", "righe", 1),
    "dirty_groups": ("Gruppi da riscrivere", "gruppi", 1),
    "clean_groups": ("Gruppi precedenti riutilizzabili", "gruppi", 1),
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
    environment = json.loads((directory / "incremental-environment.json").read_text(encoding="utf-8"))
    statistics = {}
    with (directory / "incremental-summary.csv").open(encoding="utf-8", newline="") as source:
        for row in csv.DictReader(source):
            key = int(row["rows"]), int(row["updated_groups"]), row["metric"]
            if key in statistics:
                raise ValueError(f"duplicate incremental summary row {key}")
            statistics[key] = row
    expected = {(rows, groups, metric) for rows, groups in CAMPAIGN.PROFILES for metric in METRICS}
    if set(statistics) != expected:
        raise ValueError("incremental metric inventory differs from the accepted profiles")
    lines = [
        "# Consolidamento incrementale di gruppi colonnari V3",
        "",
        f"{len(CAMPAIGN.PROFILES) * environment['repeats'] * len(CAMPAIGN.ARMS)} osservazioni native "
        f"indipendenti, {environment['repeats']} coppie per profilo, due revisioni GlifiStore Release arm64.",
        "",
        "La misura parte da un segmento fisico BIGINT nonnullable di otto colonne, con chiave primaria "
        "e quattro partecipanti massimi per batch. Le transazioni puntuali modificano una riga "
        "per ciascuno di uno o quattro gruppi su prefisso pienamente consolidato. Segue un append "
        "sparso esplicito di 32 righe. Le dimensioni finali sono 10.000, 100.000 e 1.000.000 righe. "
        "Il probe verifica prima della misura i locatori fisici effettivi del predecessore, incluse tutte "
        "le righe overlay e il suffisso, e conserva esattamente il main e il WAL vuoto. Il contratto "
        "di UPDATE puntuale su segmenti del motore precedente ammette il prefisso completamente "
        "consolidato; un UPDATE dopo l'append può demuovere la rappresentazione fisica. "
        "L'append di 32 righe segue il limite ammesso delle mutazioni strutturali sparse.",
        "",
        "Il confronto temporale copre l'intera seconda consolidazione pubblica, inclusa la pubblicazione "
        "durevole. La preparazione iniziale, la cattura del predecessore e gli oracoli sono fuori "
        "dall'intervallo. Tutte le celle vengono confrontate con la formula indipendente dopo riapertura. "
        "Il probe controlla inoltre l'identità delle righe, la versione logica, la radice della chiave "
        "primaria e le coordinate PageRef di ogni gruppo preesistente osservato. Nel candidato ogni "
        "gruppo pulito conserva i propri riferimenti e ogni versione di riga; i gruppi sporchi sono "
        "riscritti. Le due revisioni usano entrambe la modalità di consolidamento paginata esplicitamente "
        "abilitata e la durabilità ordinaria. Il nuovo percorso conserva la scansione di validazione "
        "dei gruppi raggiunti e limita la ricostruzione delle celle ai gruppi sporchi.",
        "",
        "[Osservazioni](incremental-raw.jsonl) · [CSV completo](incremental-summary.csv) · "
        "[Ambiente e identità](incremental-environment.json) · [Comandi](incremental-commands.jsonl)",
        "",
        "## Sintesi per profilo",
        "",
        "| Righe | Gruppi con UPDATE | Gruppi sporchi effettivi | Gruppi puliti riutilizzati | "
        "Consolidamento prima → dopo (ms) | Pagine aggiunte prima → dopo | Scritture prima → dopo (MiB) | "
        "Picco RSS prima → dopo (MiB) | Rapporto appaiato durata |",
        "| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for rows, groups in CAMPAIGN.PROFILES:
        def extract(metric):
            return statistics[rows, groups, metric]
        dirty = extract("dirty_groups")["candidate"]
        reused = extract("clean_groups_reused")["candidate"]
        clean = extract("clean_groups")["candidate"]
        cells = [f"{rows:,}".replace(",", "."), str(groups), dirty, f"{reused}/{clean}"]
        for metric in ("consolidate_ns", "new_main_pages", "write_bytes", "peak_rss_bytes"):
            record = extract(metric)
            cells.append(f"{display(metric, record['prior'])} → {display(metric, record['candidate'])}")
        cells.append(ratio(extract("consolidate_ns")["candidate_over_prior_paired"]))
        lines.append("| " + " | ".join(cells) + " |")
    lines += [
        "",
        "## Risultati completi",
        "",
        "Le celle sono mediane per revisione. Il rapporto è la mediana dei rapporti candidato/precedente "
        "delle coppie indipendenti. Il trattino indica un denominatore nullo. L'RSS di picco include "
        "la preparazione già completata; l'incremento rispetto alla misura precedente descrive "
        "il nuovo massimo osservato, inclusi gli overhead di processo. I byte attribuiti dal sistema "
        "e l'estensione del main sono grandezze distinte. I dati non misurano scritture fisiche del dispositivo.",
        "",
    ]
    for rows, groups in CAMPAIGN.PROFILES:
        population = f"{rows:,}".replace(",", ".")
        overlay_label = "gruppo con UPDATE" if groups == 1 else "gruppi con UPDATE"
        lines.extend([
            f"### {population} righe × 8 colonne, {groups} {overlay_label} e 32 righe aggiunte",
            "",
            "| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |",
            "| --- | --- | ---: | ---: | ---: |",
        ])
        for metric in METRICS:
            label, unit, _ = METRICS[metric]
            row = statistics[rows, groups, metric]
            lines.append(f"| {label} | {unit} | {display(metric, row['prior'])} | "
                         f"{display(metric, row['candidate'])} | {ratio(row['candidate_over_prior_paired'])} |")
        lines.append("")
    lines.extend([
        "Il profilo resta delimitato alle identità dense, ai BIGINT nonnullable, alla geometria "
        "compatibile dei gruppi e all'owner verificato. Altri tipi SQL, identità frammentate, "
        "consolidamento incrementale a più segmenti e politiche adattive in background restano aperti.",
        "",
    ])
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=Path(__file__).parent)
    args = parser.parse_args()
    (args.directory / "incremental-results.md").write_text(render(args.directory), encoding="utf-8")


if __name__ == "__main__":
    main()
