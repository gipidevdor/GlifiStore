#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Render the verified paired system measurements and their complete metric inventory."""

import argparse
import csv
import sys
from collections import defaultdict
from decimal import Decimal
from pathlib import Path

sys.dont_write_bytecode = True
import paired_reference_iteration_report as paired_report
import paired_system_campaign as system_campaign
import reference_campaign_report as report
import validate_reference_campaign as validation


TABLE = ("| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |",
         "| --- | --- | ---: | ---: | ---: | ---: | ---: |")
HIGHLIGHTS = {
    "read": ("read_operations_per_second", "read_median_ns", "read_p99_ns", "read_busy",
             "process_cpu_utilization_percent", "process_peak_rss_bytes"),
    "mixed": ("completed_writes_with_checkpoint_per_second", "completed_operations_with_checkpoint_per_second",
              "read_operations_per_second", "write_p95_ns", "read_p99_ns", "write_busy",
              "process_cpu_utilization_percent", "process_peak_rss_bytes"),
    "scale": ("load_rows_per_second", "commit_checkpoint_ns", "durable_load_rows_per_second", "complete_load_rows_per_second",
              "main_bytes", "attributed_write_bytes_per_logical_payload_byte", "process_peak_rss_bytes", "reopen_ns",
              "filtered_sum_first_ns", "wide_page_first_ns", "point_warm_median_ns"),
    "analytic": ("full_scan_median_ns", "non_indexed_order_median_ns", "grouped_join_median_ns",
                 "three_table_join_median_ns", "window_rank_median_ns", "process_peak_rss_bytes"),
    "large": ("load_wall_ns", "scan_wall_ns", "logical_read_with_open_bytes_per_second", "main_bytes",
              "attributed_write_bytes_per_logical_payload_byte", "process_peak_rss_bytes", "process_energy_joules_per_logical_gib"),
}


def load_summary(path):
    require = validation.require
    summary = validation.regular(path)
    require(summary.stat().st_size <= validation.MAX_LINE, "oversized paired system summary")
    groups = defaultdict(lambda: defaultdict(dict))
    with summary.open(newline="", encoding="utf-8") as source:
        reader = csv.DictReader(source, strict=True)
        require(tuple(reader.fieldnames) == system_campaign.HEADER, "system summary header differs")
        for row in reader:
            coords = tuple(int(row[key]) for key in ("first_coordinate", "second_coordinate", "third_coordinate") if row[key])
            profile = (row["workload"], coords)
            metrics = groups[profile][row["metric"]]
            require(row["engine"] in ("delta", "consolidated") and row["engine"] not in metrics,
                    "duplicate or unknown summary arm")
            metrics[row["engine"]] = row
    return groups


def table(workload, metrics, names):
    lines = list(TABLE)
    for metric in names:
        group = metrics.get(metric)
        if not group:
            continue
        values = [Decimal(row[field]) for row in group.values()
                  for field in ("prior_median", "candidate_median", "reference_median") if row[field]]
        unit, factor, places = report.unit(metric, values)
        def display(value):
            return report.number(Decimal(value) / factor, places) if value else "—"
        def columns(engine):
            if engine not in group:
                return ("—", "—")
            row = group[engine]
            return (f'{display(row["prior_median"])} → {display(row["candidate_median"])}', paired_report.ratio(row))
        ref = next(iter(group.values()))
        delta, consolidated = columns("delta"), columns("consolidated")
        lines.append(f'| {report.metric_label(metric, workload)} | {unit} | {delta[0]} | {delta[1]} | '
                     f'{consolidated[0]} | {consolidated[1]} | {display(ref["reference_median"])} |')
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    root = args.output.resolve()
    env = validation.read_json(root / "environment.json")
    outcome = validation.read_json(root / "outcome.json")
    groups = load_summary(root / "paired-summary.csv")
    profiles = [(workload, tuple(map(int, coords)), repeats) for workload, coords, repeats in env["profiles"]]
    validation.require(set(groups) == {(workload, coords) for workload, coords, _ in profiles}, "report profile inventory differs")
    lines = ["# Qualificazione appaiata di concorrenza, commit e letture V3", "",
             f'{outcome["accepted"]} osservazioni indipendenti accettate in {outcome["matched_profiles"]} profili completi.',
             f'Revisione di base `{env["arms"]["prior"]["revision"]}`. '
             f'Manifesto candidato `{env["arms"]["candidate"]["source_manifest_sha256"]}`.', "",
             "[Tabella CSV completa](paired-summary.csv) · [Dati grezzi](paired-raw.jsonl.gz) · "
             "[Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)", "",
             "Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, "
             "confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la "
             "mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. "
             "Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 "
             "indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. "
             "P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, "
             "e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.", "",
             "## Sintesi dei divari prioritari", ""]
    for family, metrics in HIGHLIGHTS.items():
        eligible = [(workload, coords) for workload, coords, _ in profiles if workload == family]
        if not eligible:
            continue
        chosen = max(eligible, key=lambda entry: (entry[1][2], entry[1][0]) if family in ("read", "mixed")
                     else entry[1])
        workload, coords = chosen
        lines.extend([f"### {report.FAMILIES[workload]} — {report.profile_name(workload, coords, env['ram_bytes'])}", ""])
        lines.extend(table(workload, groups[chosen], metrics))
        lines.append("")
    lines.extend(["## Risultati completi per profilo", ""])
    for workload, coords, repeats in profiles:
        members = groups[workload, coords]
        lines.extend([f"### {report.FAMILIES[workload]} — {report.profile_name(workload, coords, env['ram_bytes'])} ({repeats} coppie)", ""])
        for metric_group in report.GROUPS:
            names = sorted((metric for metric in members if report.metric_group(metric) == metric_group), key=report.metric_order)
            if names:
                lines.extend([f"#### {metric_group}", ""])
                lines.extend(table(workload, members, names))
                lines.append("")
    (root / "results.md").write_text("\n".join(lines).rstrip() + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
