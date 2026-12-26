# Diagnostica del caricamento consolidato da 1 GiB

Quattro coppie alternate, stesso profilo nativo Release, sorgenti e confini della matrice ordinaria. La singola coppia ordinaria misura 4,835→7,701 s. Le misure diagnostiche conservano tutti gli esiti e la loro ampiezza.

| Indicatore | Mediana precedente | Mediana candidato | Rapporto appaiato C/P [min, max] |
| --- | ---: | ---: | ---: |
| load_ns (s) | 0.897 | 0.903 | 1.006 [0.970, 1.013] |
| commit_checkpoint_ns (s) | 5.808 | 5.290 | 1.048 [0.768, 1.206] |
| load_wall_ns (s) | 7.793 | 6.995 | 0.997 [0.794, 1.079] |
| scan_wall_ns (s) | 0.404 | 0.411 | 1.008 [0.977, 1.059] |
| cpu_total_ns (s) | 3.464 | 3.528 | 1.018 [0.984, 1.038] |
| disk_write_bytes (MiB) | 4496.375 | 4496.750 | 1.000 [1.000, 1.000] |
| peak_rss_bytes (MiB) | 56.469 | 56.625 | 1.003 [0.986, 1.022] |

Il rapporto appaiato del caricamento completo è 0,997 [0,794, 1,079]. Il volume di scrittura attribuito rimane sostanzialmente identico. Il rallentamento della singola coppia ordinaria resta documentato; nelle quattro ripetizioni alternate non ricorre sistematicamente. Lo scostamento tra tempi di sincronizzazione e traffico di scrittura merita ulteriore studio.

[Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/large-diagnostic-raw.jsonl) · [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/large-diagnostic-summary.csv) · [Comandi](large-diagnostic-commands.jsonl) · [Ambiente](large-diagnostic-environment.json).
