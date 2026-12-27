# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Render the native scale comparison from its accepted JSONL observations."""

from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
import csv
from html import escape
import json
from pathlib import Path
from statistics import median


ENGINES = {
    'delta': 'GlifiStore senza consolidamento',
    'consolidated': 'GlifiStore con consolidamento',
    'reference': 'Motore SQL di riferimento',
}
LAYOUTS = {'single': 'Relazione singola', 'partitioned': 'Partizioni indipendenti'}
MODES = {'memory': 'Memoria', 'durable': 'File durevole'}
PHASES = {
    'open': 'Apertura e preparazione',
    'load': 'Caricamento',
    'commit': 'Commit',
    'checkpoint': 'Checkpoint',
    'consolidate': 'Consolidamento',
    'reopen': 'Chiusura e riapertura',
    'rollback': 'UPDATE e rollback',
}
QUERIES = {
    'count': 'Conteggio',
    'filtered_sum': 'Somma filtrata',
    'grouped_count': 'Conteggio per gruppo',
    'point': 'Ricerca per chiave',
    'wide_page': 'Pagina di righe complete',
    'equi_join': 'JOIN su uguaglianza',
}
OPERATIONS = {
    'process': 'Processo completo',
    'ready': 'Somma delle fasi fino alla lettura',
    'durable_commit': 'Commit e ritiro WAL',
    'file': 'Occupazione su disco',
    'admission': 'Righe caricate prima del limite',
    **PHASES,
    **QUERIES,
}
MEASURES = {
    'elapsed': 'Tempo',
    'first': 'Prima esecuzione',
    'warm': 'Esecuzioni successive',
    'rss': 'RSS a fine fase',
    'rss_final': 'RSS finale con i database aperti',
    'peak': 'Picco RSS cumulativo',
    'main': 'File principale',
    'wal': 'WAL',
    'accepted': 'Righe accettate nella transazione',
    'committed': 'Righe confermate',
}
REASONS = {
    'row_limit': 'Limite di righe',
    'cell_limit': 'Limite di celle',
    'row_and_cell_limit': 'Limiti di righe e di celle',
}


@dataclass(frozen=True, order=True)
class Shape:
    layout: str
    mode: str
    rows: int
    columns: int

    def display_order(self):
        return self.layout != 'single', self.mode != 'memory', self.columns, self.rows


@dataclass(frozen=True)
class Series:
    count: int
    low: int | float
    middle: int | float
    high: int | float


def collect(path):
    populations = defaultdict(lambda: defaultdict(list))
    samples = defaultdict(lambda: defaultdict(dict))
    seen = set()
    with path.open(encoding='utf-8') as stream:
        for line in stream:
            record = json.loads(line)
            shape = Shape(*(record[key] for key in ('layout', 'mode', 'rows', 'columns')))
            engine = record['engine']
            repeat = record.get('repeat')
            key = shape, engine, repeat
            if engine not in ENGINES or key in seen:
                raise ValueError(f'unknown or duplicate observation {key!r}')
            seen.add(key)
            populations[shape][engine].append(record)
            if record['status'] == 'not_admitted':
                continue
            scope = {'ok': 'success', 'limit': 'rejection'}[record['status']]

            def put(operation, metric, unit, value):
                if value is not None:
                    if type(value) not in (int, float) or value < 0:
                        raise ValueError(f'invalid {operation} {metric} in {key!r}')
                    samples[shape, scope, operation, metric, unit][engine][repeat] = value

            put('process', 'elapsed', 'ns', record.get('process_wall_ns'))
            put('process', 'peak', 'bytes', record.get('peak_rss_bytes'))
            put('process', 'rss_final', 'bytes', record.get('rss_bytes'))
            if shape.mode == 'durable' and scope == 'success':
                put('file', 'main', 'bytes', record.get('main_bytes'))
                put('file', 'wal', 'bytes', record.get('wal_bytes'))
            if scope == 'rejection':
                put('admission', 'accepted', 'rows', record.get('accepted_before_rejection'))
                put('admission', 'committed', 'rows', record.get('committed_rows'))
            phases = record.get('phases', {})
            for name, phase in phases.items():
                if phase is not None:
                    put(name, 'elapsed', 'ns', phase.get('ns'))
                    put(name, 'rss', 'bytes', phase.get('rss_bytes'))
                    put(name, 'peak', 'bytes', phase.get('peak_rss_bytes'))
            if scope == 'success':
                required = ['open', 'load', 'commit']
                if shape.mode == 'durable' and engine == 'reference':
                    required.append('checkpoint')
                if engine == 'consolidated':
                    required.append('consolidate')
                if all(phases.get(phase) is not None for phase in required):
                    put('ready', 'elapsed', 'ns', sum(phases[phase]['ns'] for phase in required))
                    if shape.mode == 'durable':
                        checkpoint = phases.get('checkpoint')
                        elapsed = phases['commit']['ns'] + (checkpoint['ns'] if checkpoint else 0)
                        put('durable_commit', 'elapsed', 'ns', elapsed)
                for name, query in record.get('queries', {}).items():
                    if query is None:
                        continue
                    put(name, 'first', 'ns', query.get('first_ns'))
                    if warm := query.get('warm_samples_ns'):
                        put(name, 'warm', 'ns', median(warm))
    return populations, samples


def summarize(per_engine):
    return {engine: Series(len(values), min(values.values()), median(values.values()), max(values.values()))
            for engine, values in per_engine.items()}


def matched_ratio(per_engine, numerator, denominator):
    left = per_engine.get(numerator, {})
    right = per_engine.get(denominator, {})
    if not left or left.keys() != right.keys() or 0 in right.values():
        return ''
    return median(left[repeat] / right[repeat] for repeat in left)


def write_summary(path, samples):
    with path.open('w', newline='', encoding='utf-8') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(('layout', 'mode', 'rows', 'columns', 'scope', 'operation', 'metric', 'unit',
                         *(f'{engine}_{stat}' for engine in ENGINES for stat in ('n', 'min', 'median', 'max')),
                         'paired_delta_over_consolidated', 'paired_reference_over_delta',
                         'paired_reference_over_consolidated'))
        for (shape, scope, operation, metric, unit), values in sorted(samples.items()):
            summary = summarize(values)
            stats = [value for engine in ENGINES for value in (
                (summary[engine].count, summary[engine].low, summary[engine].middle, summary[engine].high)
                if engine in summary else (0, '', '', ''))]
            ratios = (matched_ratio(values, *pair) for pair in (
                ('delta', 'consolidated'), ('reference', 'delta'), ('reference', 'consolidated')))
            writer.writerow((shape.layout, shape.mode, shape.rows, shape.columns, scope, operation, metric, unit,
                             *stats, *(f'{value:.6g}' if value != '' else '' for value in ratios)))


def number(value, digits=0):
    return f'{value:,.{digits}f}'.translate(str.maketrans(',.', '.,'))


def measurement(value, unit):
    if unit == 'ns':
        for divisor, suffix in ((1_000_000_000, 's'), (1_000_000, 'ms'), (1_000, 'µs')):
            if value >= divisor:
                return f'{number(value / divisor, 2)} {suffix}'
        return f'{number(value)} ns'
    if unit == 'bytes':
        if value >= 1024 * 1024:
            return f'{number(value / (1024 * 1024), 2)} MiB'
        if value >= 1024:
            return f'{number(value / 1024, 2)} KiB'
        return f'{number(value)} B'
    return number(value)


def size(shape):
    return f'{number(shape.rows)} × {number(shape.columns)}'


def row_attributes(shape, **extra):
    dimensions = dict(layout=shape.layout, mode=shape.mode, rows=shape.rows, columns=shape.columns, **extra)
    return ' '.join(f'data-{key}="{escape(str(value), quote=True)}"' for key, value in dimensions.items())


def status_cell(records):
    counts = Counter(record['status'] for record in records)
    pieces = []
    if count := counts['ok']:
        label = 'esecuzione' if count == 1 else 'esecuzioni'
        pieces.append(f'<span class="tag ok">{count} {label}</span>')
    if count := counts['limit']:
        label = 'rifiuto misurato' if count == 1 else 'rifiuti misurati'
        pieces.append(f'<span class="tag limit">{count} {label}</span>')
    if counts['not_admitted']:
        pieces.append('<span class="tag inferred">Fuori quota</span>')
    reasons = {str(record['limit_reason']) for record in records if record.get('limit_reason')}
    if reasons:
        description = ', '.join(REASONS.get(reason, reason) for reason in sorted(reasons))
        pieces.append(f'<small>{escape(description)}</small>')
    shard_counts = {record['shards'] for record in records if type(record.get('shards')) is int and record['shards'] > 1}
    if shard_counts:
        pieces.append(f'<small>{" / ".join(map(str, sorted(shard_counts)))} partizioni</small>')
    return ' '.join(pieces) or '—'


def status_table(populations):
    for shape in sorted(populations, key=Shape.display_order):
        records = populations[shape]
        cells = ''.join(f'<td>{status_cell(records.get(engine, []))}</td>' for engine in ENGINES)
        yield (f'<tr {row_attributes(shape)}><th scope="row">{size(shape)}</th>'
               f'<td>{LAYOUTS[shape.layout]} · {MODES[shape.mode]}</td>{cells}</tr>')


def result_cell(series, unit):
    if not series:
        return '—'
    measure = measurement(series.middle, unit)
    spread = f'{measurement(series.low, unit)}–{measurement(series.high, unit)}' if series.count > 1 else '1 replica'
    return f'<strong>{measure}</strong><small>{spread}</small>'


def results_table(samples):
    ranks = {operation: index for index, operation in enumerate(OPERATIONS)}

    def order(item):
        shape, scope, operation, metric, unit = item[0]
        return shape.display_order(), scope == 'rejection', ranks.get(operation, len(ranks)), metric, unit

    for (shape, scope, operation, metric, unit), values in sorted(samples.items(), key=order):
        statistics = summarize(values)
        cells = ''.join(f'<td>{result_cell(statistics.get(engine), unit)}</td>' for engine in ENGINES)
        label = ('Rollback dopo il rifiuto' if operation == 'rollback' and scope == 'rejection'
                 else escape(OPERATIONS.get(operation, operation)))
        measure = MEASURES[metric]
        guard = '<small>Rifiuto misurato</small>' if scope == 'rejection' else ''
        identity = row_attributes(shape, operation=operation)
        yield (f'<tr {identity}><th scope="row">{size(shape)}</th>'
               f'<td>{LAYOUTS[shape.layout]} · {MODES[shape.mode]}</td>'
               f'<td>{label}<small>{measure}</small>{guard}</td>{cells}</tr>')


def highlight_shapes(populations):
    for layout in LAYOUTS:
        for mode in MODES:
            eligible = (shape for shape, records in populations.items()
                        if shape.layout == layout and shape.mode == mode
                        and all(any(run['status'] == 'ok' for run in records.get(backend, []))
                                for backend in ENGINES))
            if shape := max(eligible, key=lambda item: (item.columns, item.rows), default=None):
                yield shape


def highlight(populations, samples):
    for shape in highlight_shapes(populations):
        parts = []
        for operation, metric, unit, label in (
            ('process', 'peak', 'bytes', 'Picco RSS del processo'),
            ('filtered_sum', 'warm', 'ns', 'Somma filtrata a caldo'),
        ):
            values = summarize(samples.get((shape, 'success', operation, metric, unit), {}))
            maximum = max((series.middle for series in values.values()), default=0)
            if len(values) != len(ENGINES) or not maximum:
                continue
            rows = []
            for engine, name in ENGINES.items():
                value = values[engine].middle
                width = value * 100 / maximum
                rows.append(f'<dt>{name}</dt><dd><span class="track" aria-hidden="true">'
                            f'<span class="bar {engine}" style="width:{width:.3f}%"></span></span>'
                            f'<strong>{measurement(value, unit)}</strong></dd>')
            parts.append(f'<h4>{label}</h4><dl class="bars">{"".join(rows)}</dl>')
        if parts:
            consolidation = samples.get((shape, 'success', 'consolidate', 'elapsed', 'ns'), {}).get('consolidated')
            cost = measurement(median(consolidation.values()), 'ns') if consolidation else ''
            if cost:
                parts.append(f'<p class="consolidation">Tempo di consolidamento <strong>{cost}</strong></p>')
            yield (f'<article class="card"><h3>{size(shape)}<small>{LAYOUTS[shape.layout]} · '
                   f'{MODES[shape.mode]}</small></h3>{"".join(parts)}</article>')


def option_list(values, label):
    return f'<option value="">{label}</option>' + ''.join(
        f'<option value="{escape(str(value), quote=True)}">{escape(text)}</option>' for value, text in values.items())


def environment_rows(metadata):
    os_values = dict(line.split(':', 1) for line in metadata.get('sw_vers', '').splitlines() if ':' in line)
    platform = ' '.join(value.strip() for value in (
        os_values.get('ProductName', ''), os_values.get('ProductVersion', ''),
        metadata.get('architecture', ''), metadata.get('cpu', ''),
    ) if value.strip())
    ram = metadata.get('memory_bytes')
    reference = metadata.get('first_native_record_by_engine', {}).get('reference', {})
    fields = {
        'Piattaforma': platform,
        'Memoria del sistema': f'{number(ram / (1024 ** 3), 1)} GiB' if ram else None,
        'Libreria di riferimento': reference.get('sql_version'),
        'Inizio misure (UTC)': metadata.get('recorded_at_utc'),
    }
    return ''.join(f'<dt>{key}</dt><dd>{escape(str(value))}</dd>' for key, value in fields.items() if value)


STYLE = '''
:root {
  color-scheme: light;
  --text: #14243a;
  --sub: #42566c;
  --line: #d6e1eb;
  --paper: #fff;
  --bg: #f4f7fb;
  --teal: #007f78;
  --blue: #284bd8;
  --gold: #ab6005;
}
* { box-sizing: border-box; }
body {
  margin: 0;
  background: var(--bg);
  color: var(--text);
  font: 16px/1.53 system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
}
a { color: #183bad; text-underline-offset: .18em; }
a:focus-visible, select:focus-visible, .scroll:focus-visible {
  outline: 2px solid #536aee;
  outline-offset: 3px;
}
header {
  background: #102743;
  color: #fff;
  padding: 3rem max(1.25rem, calc((100vw - 1200px) / 2)) 2.45rem;
  border-bottom: 5px solid #1cb2a4;
}
header p { max-width: 64ch; color: #d5e5f4; margin-bottom: 0; }
header a { color: #c4edff; }
h1 {
  font-size: clamp(2rem, 4vw, 3.55rem);
  line-height: 1.04;
  letter-spacing: -.045em;
  margin: 0 0 .85rem;
}
nav {
  display: flex;
  flex-wrap: wrap;
  gap: .45rem 1.3rem;
  margin-top: 1.3rem;
}
main { max-width: 1240px; margin: 0 auto; padding: 1.6rem 1.25rem 3rem; }
section { margin-bottom: 2.55rem; scroll-margin-top: 1rem; }
h2 { font-size: 1.65rem; letter-spacing: -.025em; margin: .2rem 0 .5rem; }
h3, h4 { margin: 0; }
h3 { font-size: 1.34rem; line-height: 1.3; }
h3 small { font-weight: 550; font-size: .81rem; margin-top: .25rem; }
h4 { font-size: .92rem; margin: 1.1rem 0 .45rem; }
p { margin: .5rem 0 .75rem; max-width: 80ch; }
small {
  display: block;
  color: var(--sub);
  font-size: .79rem;
  line-height: 1.35;
  margin-top: .21rem;
}
.grid {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: .9rem;
}
.card {
  padding: 1.05rem 1.15rem;
  border: 1px solid var(--line);
  border-radius: .7rem;
  background: var(--paper);
}
.bars { margin: 0; }
.bars dt { font-size: .83rem; color: var(--sub); margin-top: .35rem; }
.bars dd {
  display: grid;
  grid-template-columns: 1fr minmax(5.5em, auto);
  align-items: center;
  gap: .6em;
  margin: 0;
  font-size: .83rem;
  font-variant-numeric: tabular-nums;
}
.consolidation { color: var(--sub); margin: 1rem 0 0; font-size: .86rem; }
.consolidation strong { color: var(--text); white-space: nowrap; }
.track { background: #e8eef5; height: .48rem; border-radius: .2rem; }
.bar { height: 100%; display: block; border-radius: inherit; }
.bar.delta { background: var(--teal); }
.bar.consolidated { background: var(--blue); }
.bar.reference { background: var(--gold); }
.controls {
  display: flex;
  align-items: end;
  flex-wrap: wrap;
  gap: .55rem .85rem;
  margin: .9rem 0;
}
.controls[hidden] { display: none; }
.controls label { font-size: .83rem; font-weight: 650; }
.controls select {
  display: block;
  margin-top: .3rem;
  max-width: 100%;
  padding: .4rem;
  border: 1px solid #9db0c0;
  border-radius: .35rem;
  background: #fff;
  color: inherit;
  font: inherit;
}
.scroll {
  overflow: auto;
  background: var(--paper);
  border: 1px solid var(--line);
  border-radius: .6rem;
}
table {
  border-collapse: collapse;
  font-variant-numeric: tabular-nums;
  width: 100%;
  font-size: .87rem;
  line-height: 1.35;
}
th, td {
  text-align: left;
  padding: .63rem .66rem;
  border-bottom: 1px solid var(--line);
  vertical-align: top;
}
thead th { background: #eaf1f8; font-weight: 700; vertical-align: bottom; }
tbody th { white-space: nowrap; }
tbody tr:nth-child(even) { background: #f8fafc; }
tbody tr:last-child > * { border-bottom: 0; }
.wide { min-width: 800px; }
.status { min-width: 650px; }
.tag {
  display: inline-block;
  font-size: .77rem;
  line-height: 1.3;
  font-weight: 700;
  padding: .2rem .45rem;
  border-radius: .25rem;
}
.tag.ok { color: #005a51; background: #e1f4ec; }
.tag.limit { color: #843d00; background: #fff0d9; }
.tag.inferred { color: #354e68; background: #e7edf5; }
dl.meta {
  display: grid;
  grid-template-columns: max-content 1fr;
  gap: .32rem .75rem;
  font-size: .92rem;
  max-width: 85ch;
}
.meta dt { font-weight: 650; }
.meta dd { margin: 0; overflow-wrap: anywhere; }
.sub { color: var(--sub); }
@media (max-width: 700px) {
  .grid { grid-template-columns: 1fr; }
  dl.meta { grid-template-columns: 1fr; }
}
@media print {
  body, main, header { background: #fff; color: #152239; }
  header { padding: 1rem 0; }
  header p, header a { color: inherit; }
  main { max-width: 100%; padding: 0; }
  .controls, nav { display: none; }
  table.wide, table.status { min-width: 0; }
  tr[hidden] { display: table-row !important; }
  .scroll { overflow: visible; }
  .card { break-inside: avoid; }
  thead { display: table-header-group; }
}
'''


SCRIPT = '''
  const form = document.getElementById('filters');
  const rows = [...document.querySelectorAll('#observations tbody tr')];
  const counter = document.getElementById('visible');
  function filter() {
    const active = [...form.elements].filter(control => control.value);
    let visible = 0;
    for (const row of rows) {
      row.hidden = !active.every(control => row.dataset[control.name] === control.value);
      if (!row.hidden) visible += 1;
    }
    counter.textContent = `${visible.toLocaleString('it-IT')} di ${rows.length.toLocaleString('it-IT')} misure`;
  }
  form.addEventListener('change', filter);
  form.hidden = false;
  filter();
'''


def write_html(path, populations, samples, metadata):
    headers = ''.join(f'<th scope="col">{label}</th>' for label in ENGINES.values())
    capacities = '\n'.join(status_table(populations))
    results = '\n'.join(results_table(samples))
    highlights = '\n'.join(highlight(populations, samples))
    layout_options = option_list(LAYOUTS, 'Tutte')
    mode_options = option_list(MODES, 'Tutte')
    operations = {key: OPERATIONS.get(key, key) for key in dict.fromkeys(group[2] for group in samples)}
    work_options = option_list(operations, 'Tutte')
    row_options = option_list({shape: number(shape) for shape in sorted({s.rows for s in populations})}, 'Tutte')
    col_options = option_list({shape: number(shape) for shape in sorted({s.columns for s in populations})}, 'Tutte')
    provenance = environment_rows(metadata)
    largest = max(populations, key=lambda shape: (shape.rows, shape.columns))
    trial_count = sum(run['status'] != 'not_admitted' for group in populations.values()
                      for records in group.values() for run in records)
    path.write_text(f'''<!doctype html>
<!-- SPDX-FileCopyrightText: 2026 GlifiStore contributors -->
<!-- SPDX-License-Identifier: BSD-3-Clause -->
<html lang="it">
<head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>GlifiStore · Confronto di scala</title><style>{STYLE}</style></head>
<body><header><h1>GlifiStore · Confronto di scala</h1>
<p>Tempi e memoria residente con e senza consolidamento, in memoria e su file, fino a {number(largest.rows)} righe e {number(largest.columns)} colonne nelle configurazioni rilevate. Confronto nativo con il motore SQL di riferimento.</p>
<nav aria-label="Sezioni del rapporto"><a href="#sintesi">Sintesi</a><a href="#capacita">Capacità</a>
<a href="#observations">Misure complete</a><a href="#metodo">Metodo e dati</a></nav></header>
<main>
<section id="sintesi"><h2>Confronto al massimo comune</h2>
<p class="sub">Massima larghezza misurata con successo da tutti e tre i metodi, poi massimo numero di righe. Le barre condividono la scala all’interno di ogni metrica e scheda.</p>
<div class="grid">{highlights}</div></section>
<section id="capacita"><h2>Capacità per scaglione</h2>
<p>Per una relazione singola, le quote del motore limitano GlifiStore a 100.000 righe e 1.000.000 di celle. A 30 colonne questo dà 33.333 righe. Le prove a limite misurato terminano con un errore controllato. Le altre combinazioni fuori quota hanno un esito desunto dai limiti.</p>
<div class="scroll" tabindex="0"><table class="status" aria-label="Esito per dimensionalità e motore">
<thead><tr><th scope="col">Righe × colonne</th><th scope="col">Configurazione</th>{headers}</tr></thead>
<tbody>{capacities}</tbody></table></div></section>
<section id="observations"><h2>Tempi e memoria</h2>
<p>Ogni cella mostra la mediana delle repliche di processo e l’intervallo minimo–massimo osservato. Per le query a caldo ogni replica contribuisce con la propria mediana. Un trattino indica una misura assente.</p>
<form class="controls" id="filters" hidden aria-label="Filtri delle misure">
<label>Organizzazione<select name="layout">{layout_options}</select></label>
<label>Supporto<select name="mode">{mode_options}</select></label>
<label>Righe<select name="rows">{row_options}</select></label>
<label>Colonne<select name="columns">{col_options}</select></label>
<label>Operazione<select name="operation">{work_options}</select></label>
</form><p id="visible" class="sub" aria-live="polite"></p>
<div class="scroll" tabindex="0"><table class="wide" aria-label="Misure complete per scaglione, configurazione e operazione">
<thead><tr><th scope="col">Righe × colonne</th><th scope="col">Configurazione</th>
<th scope="col">Operazione e metrica</th>{headers}</tr></thead>
<tbody>{results}</tbody></table></div></section>
<section id="metodo"><h2>Metodo e dati</h2>
<p>{number(trial_count)} repliche in processi isolati. I picchi RSS sono cumulativi. Il picco di processo è letto dopo il rilascio dei database e prima dell’emissione dei dati. L’RSS finale istantaneo è campionato con i database aperti, dopo la riapertura nelle prove su file. Il tempo del processo comprende l’avvio e la chiusura. I tentativi interrotti dal limite hanno misure dedicate.</p>
<p>La somma delle fasi fino alla lettura conta apertura, caricamento e commit, più checkpoint e consolidamento dove previsti. Su file, il confronto di commit e ritiro del WAL somma commit e checkpoint del riferimento. GlifiStore include il ritiro del WAL nel suo intervallo di commit.</p>
<p>Le query materializzano i risultati in entrambi i motori. Il riferimento prepara l’istruzione SQL per ogni chiamata. GlifiStore può riutilizzare la sintassi già analizzata dal proprio percorso predefinito. La prima esecuzione di ogni query segue la preparazione del database.</p>
<p>Le partizioni usano database indipendenti con gli stessi confini per tutti i motori. Il tempo delle query partizionate comprende la combinazione applicativa ove prevista. La pagina attraversa il primo confine di partizione e il test di JOIN opera sulla prima partizione. La fase di riapertura include chiusura e apertura con cache del sistema operativo già attiva. Il test di rollback include apertura della transazione e modifica di una riga.</p>
<dl class="meta">{provenance}</dl>
<p><a href="summary.csv">Statistiche complete in CSV</a> · <a href="raw.jsonl">Repliche grezze in JSONL</a> · <a href="environment.json">Ambiente e versioni</a> · <a href="README.md">Dettagli e riproduzione</a></p>
</section></main><script>{SCRIPT}</script></body></html>
''', encoding='utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('campaign', type=Path, nargs='?', default=Path(__file__).parent)
    arguments = parser.parse_args()
    populations, samples = collect(arguments.campaign / 'raw.jsonl')
    metadata = json.loads((arguments.campaign / 'environment.json').read_text(encoding='utf-8'))
    if not populations or not samples:
        raise ValueError('missing accepted observations')
    write_summary(arguments.campaign / 'summary.csv', samples)
    write_html(arguments.campaign / 'rapporto.html', populations, samples, metadata)


if __name__ == '__main__':
    main()
