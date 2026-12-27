#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Validate complete native results and render an Italian Markdown benchmark report."""

import argparse
from collections import defaultdict
from contextlib import redirect_stdout
import csv
import hashlib
import io
import json
from pathlib import Path
import runpy


SCALE_LABELS = {
    "open_ns": "Apertura iniziale",
    "load_ns": "Caricamento SQL",
    "commit_and_checkpoint_ns": "Commit e checkpoint",
    "consolidate_ns": "Consolidamento",
    "rollback_ns": "Rollback",
    "reopen_ns": "Riapertura",
    "count_first_ns": "COUNT iniziale",
    "count_repeated_ns": "COUNT ripetuto",
    "filtered_sum_first_ns": "SUM filtrata iniziale",
    "filtered_sum_repeated_ns": "SUM filtrata ripetuta",
    "grouped_count_first_ns": "COUNT per gruppo iniziale",
    "grouped_count_repeated_ns": "COUNT per gruppo ripetuto",
    "point_first_ns": "Ricerca puntuale iniziale",
    "point_repeated_ns": "Ricerca puntuale ripetuta",
    "wide_page_first_ns": "Finestra ordinata iniziale",
    "wide_page_repeated_ns": "Finestra ordinata ripetuta",
    "equi_join_first_ns": "Equi-JOIN iniziale",
    "equi_join_repeated_ns": "Equi-JOIN ripetuta",
    "peak_rss_bytes": "Picco RSS",
    "main_bytes": "File principale",
    "allocated_bytes": "Spazio allocato",
}
WINDOW_LABELS = {
    "live_ns": "Prima finestra sul proprietario vivo",
    "reopen_window_ns": "Prima finestra dopo riapertura",
    "reopen_second_window_ns": "Seconda finestra disgiunta dopo riapertura",
    "live_count_ns": "Primo COUNT dopo finestra sul proprietario vivo",
    "cold_count_ns": "COUNT come prima lettura del nuovo proprietario",
    "reopen_ns": "Apertura per finestre",
    "cold_count_open_ns": "Apertura per COUNT",
    "commit_ns": "Commit",
    "consolidation_ns": "Consolidamento",
    "live_rss_bytes": "RSS dopo finestra viva",
    "live_peak_rss_bytes": "Picco RSS dopo finestra viva",
    "reopen_rss_bytes": "RSS dopo prima finestra riaperta",
    "reopen_peak_rss_bytes": "Picco RSS dopo prima finestra riaperta",
    "reopen_second_rss_bytes": "RSS dopo seconda finestra riaperta",
    "reopen_second_peak_rss_bytes": "Picco RSS dopo seconda finestra riaperta",
    "live_count_rss_bytes": "RSS dopo COUNT vivo",
    "live_count_peak_rss_bytes": "Picco RSS dopo COUNT vivo",
    "cold_count_rss_bytes": "RSS dopo COUNT riaperto",
    "cold_count_peak_rss_bytes": "Picco RSS dopo COUNT riaperto",
    "main_bytes": "File principale",
    "first_window_ns": "Prima finestra",
    "window_ns": "Finestra ordinata",
    "count_ns": "COUNT",
}
JOIN_LABELS = {"join_ns": "JOIN", "open_ns": "Riapertura", "rss_bytes": "RSS", "peak_rss_bytes": "Picco RSS"}
PLANNER_LABELS = {
    "staging_ns": "Staging",
    "plan_ns": "Pianificazione",
    "publish_ns": "Pubblicazione durevole",
    "commit_ns": "Pianificazione + pubblicazione",
    "staging_rss_bytes": "RSS dopo staging",
    "staging_peak_rss_bytes": "Picco RSS dopo staging",
    "plan_rss_bytes": "RSS dopo pianificazione",
    "plan_peak_rss_bytes": "Picco RSS dopo pianificazione",
    "publish_rss_bytes": "RSS dopo pubblicazione",
    "publish_peak_rss_bytes": "Picco RSS dopo pubblicazione",
    "page_count": "Numero di pagine",
    "main_bytes": "File principale",
}
ARM_LABELS = {
    "prior": "Prima", "candidate": "Candidato", "alone": "solo JOIN", "after_window": "dopo finestra",
    "live": "vivo", "reopened": "riaperto", "reopened_first": "prima lettura riaperta",
    "reopened_second": "seconda finestra riaperta", "live_after_window": "vivo dopo finestra",
}
LAYOUTS = {"delta": "Delta", "consolidated": "Consolidato"}
COMPARISONS = {"arm": "Versione", "owner": "Proprietario", "interval": "Intervallo", "preparation": "Preparazione"}


def localized(value, places=2):
    return f"{value:,.{places}f}".replace(",", " ").replace(".", ",").replace(" ", ".")


def numeric(value):
    return float(value) if value != "" else None


def measure(metric, value):
    if value is None:
        return "—"
    if metric.endswith("_ns"):
        for unit, divisor in (("s", 1e9), ("ms", 1e6), ("µs", 1e3), ("ns", 1)):
            if value >= divisor or divisor == 1:
                return f"{localized(value / divisor)} {unit}"
    if metric.endswith("_bytes"):
        for unit, divisor in (("GiB", 2**30), ("MiB", 2**20), ("KiB", 2**10), ("B", 1)):
            if value >= divisor or divisor == 1:
                return f"{localized(value / divisor)} {unit}"
    if metric == "page_count":
        return localized(value, 0)
    raise ValueError(f"missing measurement unit for {metric}")


def ratio(value):
    if value is None:
        return "—"
    if value < 0.001:
        return f"{value:.3e}".replace(".", ",") + "×"
    return localized(value, 3 if value < 100 else 1) + "×"


def paired_text(middle, low, high):
    if middle is None:
        return "—"
    require = (low is not None and high is not None and low <= middle <= high)
    if not require:
        raise ValueError("invalid paired interval")
    text = f"{ratio(middle)} [{ratio(low)} – {ratio(high)}]"
    if high < 1:
        return "**" + text + "** ↓"
    if low > 1:
        return "**" + text + "** ↑"
    if low == high == 1:
        return text + " ="
    return text + " ≈"


def read_table(path):
    with path.open(newline="", encoding="utf-8") as source:
        return list(csv.DictReader(source))


def environment(directory, name):
    return json.loads((directory / f"{name}-environment.json").read_text(encoding="utf-8"))


def manifest(directory, arm):
    candidates = list(directory.glob(f"*{arm}-source-sha256.txt"))
    if len(candidates) != 1:
        raise ValueError(f"ambiguous {arm} source manifest in {directory}")
    return hashlib.sha256(candidates[0].read_bytes()).hexdigest()


def transition(metric, before, after):
    return measure(metric, numeric(before)) + " → " + measure(metric, numeric(after))


def scale_cell(row):
    if row is None:
        return ["—", "—", "—"]
    return [transition(row["metric"], row["prior_median"], row["candidate_median"]),
            paired_text(numeric(row["median_candidate_over_prior"]), numeric(row["min_candidate_over_prior"]),
                        numeric(row["max_candidate_over_prior"])),
            ratio(numeric(row["median_reference_over_candidate"]))]


def markdown_row(values):
    return "| " + " | ".join(str(value) for value in values) + " |"


def render_scale(lines, directory, title):
    rows = read_table(directory / "scale-summary.csv")
    groups = defaultdict(dict)
    for row in rows:
        shape = (int(row["rows"]), int(row["columns"]))
        groups[shape][row["engine"], row["metric"]] = row
    lines.extend((f"## {title}", ""))
    for shape, records in sorted(groups.items()):
        count, width = shape
        pair_counts = {int(row["pairs"]) for row in records.values()}
        if len(pair_counts) != 1:
            raise ValueError("inconsistent shape pair count")
        pairs = pair_counts.pop()
        if {metric for layout, metric in records} - SCALE_LABELS.keys():
            raise ValueError("unlabeled scale metric")
        lines.extend((f"### {localized(count, 0)} righe × {localized(width, 0)} colonne ({pairs} coppie)", "",
                      markdown_row(("Misura", "Delta prima → dopo", "Delta C/P [min–max]", "Delta R/C",
                                    "Consolidato prima → dopo", "Consolidato C/P [min–max]", "Consolidato R/C",
                                    "Riferimento")),
                      markdown_row(("---", "---:", "---:", "---:", "---:", "---:", "---:", "---:"))))
        for metric, label in SCALE_LABELS.items():
            delta = records.get(("delta", metric))
            column = records.get(("consolidated", metric))
            if delta is None and column is None:
                continue
            available = [record for record in (delta, column) if record is not None]
            medians = {record["reference_median"] for record in available}
            if len(medians) != 1:
                raise ValueError("reference medians differ across native layouts")
            reference = measure(metric, numeric(medians.pop()))
            lines.append(markdown_row((label, *scale_cell(delta), *scale_cell(column), reference)))
        lines.append("")
    return rows


def display_arm(arm):
    return " / ".join(ARM_LABELS[value] for value in arm.split("/"))


def render_isolated(lines, directory, kind, labels, title):
    grouped = defaultdict(list)
    for row in read_table(directory / f"{kind}-summary.csv"):
        grouped[row["layout"], row["comparison"], row["denominator"], row["numerator"]].append(row)
    lines.extend((f"## {title}", ""))
    for (layout, comparison, denominator, numerator), records in grouped.items():
        lines.extend((f"### {LAYOUTS[layout]} · {COMPARISONS[comparison]} · {display_arm(denominator)} → {display_arm(numerator)}", "",
                      markdown_row(("Misura", "Prima", "Dopo", "Rapporto appaiato [min–max]", "Coppie")),
                      markdown_row(("---", "---:", "---:", "---:", "---:"))))
        for row in records:
            metric = row["metric"]
            lines.append(markdown_row((labels[metric], measure(metric, numeric(row["denominator_median"])),
                                       measure(metric, numeric(row["numerator_median"])),
                                       paired_text(numeric(row["paired_ratio_median"]), numeric(row["min_ratio"]),
                                                   numeric(row["max_ratio"])), row["pairs"])))
        lines.append("")


def render_planner(lines, directory):
    grouped = defaultdict(list)
    for row in read_table(directory / "planner-summary.csv"):
        grouped[int(row["rows"]), int(row["columns"])].append(row)
    lines.extend(("## Pianificazione privata e pubblicazione durevole", ""))
    for (rows, columns), records in sorted(grouped.items()):
        lines.extend((f"### {localized(rows, 0)} righe × {localized(columns, 0)} colonne", "",
                      markdown_row(("Misura", "Prima", "Dopo", "Rapporto appaiato [min–max]", "Coppie")),
                      markdown_row(("---", "---:", "---:", "---:", "---:"))))
        for row in records:
            metric = row["metric"]
            lines.append(markdown_row((PLANNER_LABELS[metric], measure(metric, numeric(row["prior_median"])),
                                       measure(metric, numeric(row["candidate_median"])),
                                       paired_text(numeric(row["paired_ratio_median"]), numeric(row["min_ratio"]),
                                                   numeric(row["max_ratio"])), row["pairs"])))
        lines.append("")


def render_warm(lines, directory):
    grouped = defaultdict(list)
    for row in read_table(directory / "warm-summary.csv"):
        grouped[int(row["rows"]), int(row["columns"]), row["layout"], row["mode"]].append(row)
    labels = {"rss_bytes": "RSS", "peak_rss_bytes": "Picco RSS", "main_bytes": "File principale"}
    for query, label in (("count", "COUNT"), ("point", "Ricerca puntuale")):
        labels[f"{query}_first_ns"] = label + " iniziale"
        labels[f"{query}_stock_warm_ns"] = label + " mediana delle prime cinque ripetizioni"
        for ordinal in range(1, 6):
            labels[f"{query}_stock_warm_{ordinal}_ns"] = label + f" ripetizione {ordinal}"
        for metric, description in (("median", "mediana"), ("p90", "P90"), ("min", "minimo"), ("max", "massimo")):
            labels[f"{query}_steady_{metric}_ns"] = label + f" {description} delle 31 chiamate aggiuntive"
    lines.extend(("## COUNT e ricerca puntuale ripetuti in isolamento", "",
                  "Fixture canonica viva di 10.000 righe. Il controllo misura le prime sei chiamate "
                  "di ciascuna interrogazione e 31 ulteriori ripetizioni. Il P90 usa il ventottesimo campione "
                  "ordinato delle 31 chiamate aggiuntive di ciascun processo.", ""))
    for (rows, columns, layout, mode), records in grouped.items():
        description = {"stock": "sequenza stock", "point_first": "ricerca puntuale come prima interrogazione"}[mode]
        lines.extend((f"### {localized(rows, 0)} righe × {localized(columns, 0)} colonne · {LAYOUTS[layout]} · {description}", "",
                      markdown_row(("Misura", "Prima", "Dopo", "Rapporto appaiato [min–max]", "Coppie")),
                      markdown_row(("---", "---:", "---:", "---:", "---:"))))
        for row in records:
            metric = row["metric"]
            lines.append(markdown_row((labels[metric], measure(metric, numeric(row["prior_median"])),
                                       measure(metric, numeric(row["candidate_median"])),
                                       paired_text(numeric(row["paired_ratio_median"]), numeric(row["min_ratio"]),
                                                   numeric(row["max_ratio"])), row["pairs"])))
        lines.append("")


def render_boundary(lines, directory):
    grouped = defaultdict(list)
    for row in read_table(directory / "admission-boundary-summary.csv"):
        grouped[int(row["rows"]), int(row["columns"]), int(row["selected_rows"]), row["layout"]].append(row)
    labels = {"live_ns": "Prima finestra ordinata", "commit_ns": "Commit", "consolidation_ns": "Consolidamento",
              "rss_bytes": "RSS", "peak_rss_bytes": "Picco RSS", "main_bytes": "File principale"}
    env = environment(directory, "admission-boundary")
    lines.extend(("## Finestra isolata alla soglia del 25%", "",
                  "La finestra seleziona esattamente un quarto delle righe, dopo il commit e l'eventuale "
                  "consolidamento. È la prima interrogazione sul proprietario vivo. Le misure includono la "
                  "materializzazione dei valori. Gli oracoli verificano ogni cella e l'ordine, le impronte del file "
                  "principale e il WAL ritirato. Il picco RSS riguarda l'intero processo.", ""))
    for rows in env["rows"]:
        start, end = env["intervals"][str(rows)]
        lines.append(f"- {rows} righe, chiavi da {start} a {end - 1}, {end - start} risultati" +
                     (". L'intervallo attraversa il confine del tile di 256 righe." if rows == 512 else "."))
    lines.append("")
    for (rows, columns, selected, layout), records in grouped.items():
        lines.extend((f"### {localized(rows, 0)} righe × {localized(columns, 0)} colonne · "
                      f"{localized(selected, 0)} selezionate · {LAYOUTS[layout]}", "",
                      markdown_row(("Misura", "Prima", "Dopo", "Rapporto appaiato [min–max]", "Coppie")),
                      markdown_row(("---", "---:", "---:", "---:", "---:"))))
        for row in records:
            metric = row["metric"]
            lines.append(markdown_row((labels[metric], measure(metric, numeric(row["prior_median"])),
                                       measure(metric, numeric(row["candidate_median"])),
                                       paired_text(numeric(row["paired_ratio_median"]), numeric(row["min_ratio"]),
                                                   numeric(row["max_ratio"])), row["pairs"])))
        lines.append("")


def label_scale(row):
    return (f"{LAYOUTS[row['engine']]} {localized(int(row['rows']), 0)} × {row['columns']}, "
            f"{SCALE_LABELS[row['metric']]}")


def render_highlights(lines, rows):
    maximum = max((int(row["rows"]), int(row["columns"])) for row in rows)
    large = [row for row in rows if (int(row["rows"]), int(row["columns"])) == maximum]
    timing = [row for row in large if row["metric"].endswith("_ns")]
    wins = [row for row in timing if numeric(row["max_candidate_over_prior"]) < 1]
    regressions = [row for row in timing if numeric(row["min_candidate_over_prior"]) > 1.10]
    reference = [row for row in timing if numeric(row["median_reference_over_candidate"]) is not None]
    lines.extend(("## Sintesi delle misure", "",
                  f"Carico massimo misurato di **{localized(maximum[0], 0)} righe × {maximum[1]} colonne**.", ""))
    for row in sorted(wins, key=lambda row: numeric(row["median_candidate_over_prior"]))[:4]:
        metric = row["metric"]
        factor = 1 / numeric(row["median_candidate_over_prior"])
        lines.append(f"- {label_scale(row)} passa da {measure(metric, numeric(row['prior_median']))} a "
                     f"{measure(metric, numeric(row['candidate_median']))}. Accelerazione appaiata {ratio(factor)} "
                     "e miglioramento in tutte le coppie.")
    for row in sorted(regressions, key=lambda row: numeric(row["median_candidate_over_prior"]), reverse=True)[:3]:
        metric = row["metric"]
        lines.append(f"- {label_scale(row)} passa da {measure(metric, numeric(row['prior_median']))} a "
                     f"{measure(metric, numeric(row['candidate_median']))}. Regressione appaiata "
                     f"{ratio(numeric(row['median_candidate_over_prior']))} con tutti i rapporti superiori a 1,10×.")
    for row in large:
        if row["metric"] in ("peak_rss_bytes", "main_bytes"):
            metric = row["metric"]
            lines.append(f"- {label_scale(row)}: {transition(metric, row['prior_median'], row['candidate_median'])}, "
                         f"riferimento {measure(metric, numeric(row['reference_median']))}, "
                         f"C/P {ratio(numeric(row['median_candidate_over_prior']))}.")
    fastest = [row for row in reference if numeric(row["median_reference_over_candidate"]) > 1]
    slowest = [row for row in reference if numeric(row["median_reference_over_candidate"]) < 1]
    if fastest or slowest:
        lines.extend(("", "### Divari di latenza rispetto al riferimento", ""))
        for row in sorted(fastest, key=lambda row: numeric(row["median_reference_over_candidate"]), reverse=True)[:3]:
            lines.append(f"- {label_scale(row)}: GlifiStore {ratio(numeric(row['median_reference_over_candidate']))} "
                         "più veloce nella mediana appaiata.")
        for row in sorted(slowest, key=lambda row: numeric(row["median_reference_over_candidate"]))[:3]:
            lines.append(f"- {label_scale(row)}: il riferimento è "
                         f"{ratio(1 / numeric(row['median_reference_over_candidate']))} più veloce nella mediana appaiata.")
    lines.append("")


def render_small_highlights(lines, directory):
    rows = read_table(directory / "scale-summary.csv")
    consistent = [row for row in rows if row["metric"].endswith("_ns") and
                  numeric(row["min_candidate_over_prior"]) > 1.10]
    overlap = [row for row in rows if row["metric"].endswith("_ns") and
               numeric(row["median_candidate_over_prior"]) > 1.10 and
               numeric(row["min_candidate_over_prior"]) <= 1 <= numeric(row["max_candidate_over_prior"])]
    if not consistent and not overlap:
        return
    lines.extend(("### Scarti sui carichi di ammissione", ""))
    for label, series in (("Tutte le coppie oltre +10%", consistent), ("Intervallo comprende 1", overlap)):
        for row in sorted(series, key=lambda row: numeric(row["median_candidate_over_prior"]), reverse=True)[:3]:
            lines.append(f"- {label_scale(row)}, {transition(row['metric'], row['prior_median'], row['candidate_median'])}. "
                         f"{label}, C/P {paired_text(numeric(row['median_candidate_over_prior']), numeric(row['min_candidate_over_prior']), numeric(row['max_candidate_over_prior']))}.")
    lines.append("")


def render_window_highlights(lines, directory):
    rows = read_table(directory / "window-summary.csv")
    chosen = ("live_ns", "reopen_window_ns", "reopen_second_window_ns", "live_count_ns", "cold_count_ns")
    lines.extend(("### Finestra e COUNT nei controlli isolati", ""))
    for layout in LAYOUTS:
        for row in rows:
            metric = row["metric"]
            if row["layout"] != layout or row["comparison"] != "arm" or metric not in chosen:
                continue
            lines.append(f"- {LAYOUTS[layout]}, {WINDOW_LABELS[metric].lower()}, "
                         f"{transition(metric, row['denominator_median'], row['numerator_median'])}. "
                         f"C/P {paired_text(numeric(row['paired_ratio_median']), numeric(row['min_ratio']), numeric(row['max_ratio']))}.")
    lines.append("")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scale", type=Path, required=True)
    for name in ("admission", "admission_diagnostic", "boundary", "window", "warm", "join", "planner"):
        parser.add_argument("--" + name.replace("_", "-"), type=Path)
    parser.add_argument("--validator", type=Path, default=Path(__file__).with_name("validate-native-results.py"))
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--validation-log", type=Path)
    args = parser.parse_args()
    validator = runpy.run_path(str(args.validator))
    controls = [("scale", args.scale), ("scale", args.admission), ("boundary", args.boundary),
                ("window", args.window), ("warm", args.warm),
                ("join", args.join), ("planner", args.planner)]
    collected = [(kind, directory) for kind, directory in controls if directory is not None]
    with redirect_stdout(io.StringIO()) as attestation:
        for kind, directory in collected:
            validator[kind](directory)
        validator["consistent_sources"]([directory for _, directory in collected])
        if args.admission_diagnostic:
            print("Diagnostic admission source, separate from the accepted population")
            validator["scale"](args.admission_diagnostic)
            validator["consistent_sources"]([args.admission_diagnostic])
    if args.validation_log:
        args.validation_log.write_text(attestation.getvalue(), encoding="utf-8")

    scale_environment = environment(args.scale, "scale")
    host = " ".join(scale_environment["host"].split())
    observations = sum(pairs * 5 for _, _, pairs, paired in scale_environment["shapes"] if paired)
    lines = ["# Risultati delle misure native V3", "", "## Metodo e lettura delle tabelle", "",
             "Verifica indipendente completata sui dati grezzi, inclusi oracoli esatti, ordine delle coppie, "
             "impronte, dimensioni e ricostruzione delle metriche CSV.", "",
             f"- {scale_environment['cpu']}, {host}, configurazione Release nativa.",
             f"- Scala principale con {observations} osservazioni in processi con fixture nuove, transazioni durevoli "
             "e checkpoint del riferimento. Le letture ripetute aggregano cinque interrogazioni dopo la prima.",
             f"- Sorgente precedente SHA-256 `{manifest(args.scale, 'prior')}`.",
             f"- Sorgente candidato SHA-256 `{manifest(args.scale, 'candidate')}`.",
             "- Tempi di fase in ns convertiti in unità leggibili. Memoria RSS e spazio espresso in unità binarie.",
             "- Prima e dopo sono le mediane delle osservazioni. C/P è la mediana dei singoli rapporti appaiati "
             "candidato/precedente. R/C è la mediana appaiata riferimento/candidato. Per tempi e memoria, "
             "C/P inferiore a 1 indica riduzione e R/C superiore a 1 indica vantaggio di GlifiStore.",
             "- L'intervallo tra parentesi quadre rappresenta minimo e massimo osservati dei rapporti appaiati. "
             "↓ tutte le coppie inferiori a 1, ↑ tutte superiori, ≈ intervallo che comprende 1, = rapporti esattamente pari a 1. "
             "L'intervallo descrive esclusivamente i rapporti osservati nelle coppie misurate.",
             "- Un trattino indica una misura inapplicabile al profilo. Le cifre nelle tabelle sono arrotondate, "
             "i CSV conservano la precisione originale.", ""]
    scale_rows = read_table(args.scale / "scale-summary.csv")
    render_highlights(lines, scale_rows)
    if args.admission:
        render_small_highlights(lines, args.admission)
    if args.window:
        render_window_highlights(lines, args.window)
    render_scale(lines, args.scale, "Scala completa, confronto con il riferimento")
    if args.admission:
        render_scale(lines, args.admission, "Controlli aggiuntivi di ammissione su piccoli carichi")
    if args.admission_diagnostic:
        lines.extend(("## Sorgente del controllo diagnostico", "",
                      f"Sorgente candidato SHA-256 `{manifest(args.admission_diagnostic, 'candidate')}`. "
                      "Le osservazioni seguenti appartengono alla popolazione diagnostica.", ""))
        render_scale(lines, args.admission_diagnostic, "Controllo diagnostico di ammissione")
    if args.boundary:
        render_boundary(lines, args.boundary)
    if args.window:
        env = environment(args.window, "window")
        lines.extend(("## Confini del controllo finestra e COUNT", "",
                      f"{localized(env['rows'], 0)} righe × {env['columns']} colonne, {env['pairs']} coppie per layout. "
                      "Aperture e interrogazioni sono temporizzate separatamente. La memoria di picco segue l'intero processo.", ""))
        if env.get("window_schema") == 2:
            start, end = env["second_interval"]
            lines.append(f"La seconda finestra sul proprietario riaperto seleziona le chiavi da {start} a {end - 1}, "
                         "distinte da quelle della prima. Il COUNT vivo segue la prima finestra. "
                         "Il COUNT dopo una ulteriore riapertura è la prima interrogazione del nuovo proprietario. "
                         "La cache fisica del sistema operativo rimane attiva.")
            lines.append("")
        render_isolated(lines, args.window, "window", WINDOW_LABELS, "Controllo finestra e COUNT")
    if args.warm:
        render_warm(lines, args.warm)
    if args.join:
        env = environment(args.join, "join")
        lines.extend(("## Confini del controllo JOIN", "",
                      f"{localized(env['rows'], 0)} righe × {env['columns']} colonne, {env['pairs']} coppie per layout e preparazione. "
                      "Il JOIN isolato e il JOIN dopo la finestra misurano preparazioni distinte.", ""))
        render_isolated(lines, args.join, "join", JOIN_LABELS, "Controllo JOIN isolato")
    if args.planner:
        render_planner(lines, args.planner)
    args.output.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Validated {len(collected)} accepted controls and rendered {len(lines)} Markdown lines to {args.output}")


if __name__ == "__main__":
    main()
