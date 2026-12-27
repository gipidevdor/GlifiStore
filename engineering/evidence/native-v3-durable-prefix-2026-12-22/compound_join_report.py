#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Render the complete validated compound JOIN campaign without changing its observations."""

import argparse
import csv
from pathlib import Path
import sys

sys.dont_write_bytecode = True
from compound_join_campaign import ARMS, PROFILES, verify


ARM_LABELS = ("Delta prima", "Delta dopo", "Consolidato prima", "Consolidato dopo", "Riferimento")
METRICS = (
    ("first_query_ns", "Prima chiamata", "duration"),
    ("warm_query_p50_ns", "Query calda P50", "duration"),
    ("warm_query_p95_ns", "Query calda P95", "duration"),
    ("query_sum_ns", "Somma delle durate delle query", "duration"),
    ("result_rows_per_second", "Righe restituite/s", "rate"),
    ("setup_ns", "Preparazione durevole e chiusura", "duration"),
    ("reopen_ns", "Riapertura", "duration"),
    ("total_ns", "Ciclo di query compreso oracolo", "duration"),
    ("cpu_total_ns", "CPU del processo nel ciclo di query", "duration"),
    ("before_peak_rss_bytes", "Picco RSS prima delle query", "memory"),
    ("peak_rss_bytes", "Picco RSS fino alla fine delle query", "memory"),
    ("disk_read_bytes", "Byte letti attribuiti al processo", "memory"),
    ("disk_write_bytes", "Byte scritti attribuiti al processo", "memory"),
)


def number(value, decimals=0):
    return f"{value:,.{decimals}f}".translate(str.maketrans(",.", ".,"))


def display(value, unit):
    value = float(value)
    if unit == "duration":
        if value < 1_000_000:
            return f"{number(value / 1_000, 2)} µs"
        return f"{number(value / 1_000_000, 3)} ms"
    if unit == "memory":
        return f"{number(value / 1_048_576, 3)} MiB"
    return number(value)


def table_row(cells):
    return "| " + " | ".join(str(cell) for cell in cells) + " |"


def render(directory):
    verify(directory)
    rows = {}
    with (directory / "compound-summary.csv").open(newline="", encoding="utf-8") as source:
        for row in csv.DictReader(source):
            key = row["profile"], row["metric"]
            if key in rows:
                raise ValueError(f"duplicate summary metric {key}")
            rows[key] = row
    expected = {(profile[0], metric[0]) for profile in PROFILES for metric in METRICS}
    if set(rows) != expected:
        raise ValueError("compound report metric inventory differs from the accepted profiles")

    text = [
        "# Qualificazione delle JOIN relazionali su chiavi composte",
        "",
        "Otto profili con cinque osservazioni indipendenti per ciascun braccio "
        "delta e consolidato, precedente e candidato, e per il motore SQL di riferimento. "
        "Ogni query misurata restituisce sei celle ordinate per ogni coppia corrispondente "
        "e soddisfa l'oracolo indipendente completo di coppie e valori. I descrittori "
        "nativi vengono verificati dopo la misura per accertare la rappresentazione fisica.",
        "",
        "La prima query segue la riapertura del database durevole. La popolazione "
        "dei campioni caldi esclude la prima query. Ogni latenza misura la chiamata "
        "pubblica di query, inclusi binding, letture delle sorgenti, JOIN, ordinamento "
        "richiesto e materializzazione. Le misure di processo nel ciclo comprendono "
        "la verifica indipendente dopo ogni chiamata. Il picco RSS include la preparazione "
        "e la riapertura, con una misura separata del picco precedente al ciclo.",
        "",
        "Il piccolo profilo USING raggiunge la soglia di ammissione inline. Il piccolo "
        "profilo ON usa il comparatore ordinario. I profili USING/NATURAL inline e paginati "
        "esercitano tuple di interi con segno ripetute e sorgenti promosse. Il profilo "
        "ON selettivo si avvicina al limite del lavoro logico delle coppie nell'algoritmo ordinario. "
        "Il profilo ON skew presenta tuple destre ripetute. Le verifiche native di "
        "fallimento SQL avvengono fuori dagli intervalli misurati e comprendono errori "
        "di proiezione e precedenza del limite di lavoro ON. Il motore di riferimento "
        "adotta il proprio contratto per il limite di lavoro e la divisione.",
        "",
        "[CSV completo](compound-summary.csv) · [Dati grezzi](compound-raw.jsonl) · "
        "[Ambiente](compound-environment.json) · [Comandi](compound-commands.jsonl)",
        "",
        "## Mediana delle query calde",
        "",
        table_row(("Profilo", "Sinistra × destra", "Coppie", *ARM_LABELS, "Speedup delta", "Speedup consolidato")),
        table_row(("---", "---:", "---:", *("---:" for _ in ARMS), "---:", "---:")),
    ]
    for profile in PROFILES:
        name, _, left, right, _, _, _ = profile
        row = rows[name, "warm_query_p50_ns"]
        delta = float(row["candidate_delta_over_prior_paired"])
        consolidated = float(row["candidate_consolidated_over_prior_paired"])
        if delta <= 0 or consolidated <= 0:
            raise ValueError("invalid paired query latency ratio")
        text.append(table_row((name, f"{number(left)} × {number(right)}", number(int(row["matches"])),
                               *(display(row[arm], "duration") for arm in ARMS),
                               f"{number(1 / delta, 3)}×", f"{number(1 / consolidated, 3)}×")))
    text += [
        "",
        "Lo speedup è l'inverso della mediana dei cinque rapporti appaiati candidato/precedente "
        "delle mediane calde. Valori superiori a uno indicano una riduzione della latenza.",
        "",
        "## Picco della memoria residente fino alla fine delle query",
        "",
        table_row(("Profilo", *ARM_LABELS)),
        table_row(("---", *("---:" for _ in ARMS))),
    ]
    for profile in PROFILES:
        name = profile[0]
        row = rows[name, "peak_rss_bytes"]
        text.append(table_row((name, *(display(row[arm], "memory") for arm in ARMS))))
    text += [
        "",
        "## Risultati completi per profilo",
        "",
        "Il rapporto candidato/precedente è la mediana dei rapporti delle singole "
        "osservazioni appaiate. Un trattino indica un rapporto indisponibile per un "
        "denominatore nullo. Il throughput usa la somma degli intervalli delle chiamate "
        "pubbliche di query. Un rapporto superiore a uno indica un aumento del throughput.",
        "",
    ]
    for profile in PROFILES:
        name, _, left, right, _, repetitions, _ = profile
        matches = int(rows[name, "first_query_ns"]["matches"])
        text += [
            f"### {name} · {number(left)} × {number(right)} righe sorgente · {number(matches)} coppie risultanti",
            "",
            f"{repetitions} campioni di query in ogni osservazione accettata.",
            "",
            table_row(("Indicatore", *ARM_LABELS, "Delta dopo/prima", "Consolidato dopo/prima")),
            table_row(("---", *("---:" for _ in ARMS), "---:", "---:")),
        ]
        for metric, label, unit in METRICS:
            row = rows[name, metric]
            ratios = []
            for layout in ("delta", "consolidated"):
                ratio = row[f"candidate_{layout}_over_prior_paired"]
                ratios.append(f"{number(float(ratio), 3)}×" if ratio else "—")
            text.append(table_row((label, *(display(row[arm], unit) for arm in ARMS), *ratios)))
        text.append("")
    return "\n".join(text) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=Path(__file__).parent)
    args = parser.parse_args()
    report = render(args.directory)
    (args.directory / "compound-results.md").write_text(report, encoding="utf-8")


if __name__ == "__main__":
    main()
