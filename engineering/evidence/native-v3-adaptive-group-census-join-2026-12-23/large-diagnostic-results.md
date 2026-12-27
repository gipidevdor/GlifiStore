# Diagnostica del caricamento consolidato da 1 GiB

Quattro coppie alternate sullo stesso sorgente e confine nativo Release della matrice ordinaria. La singola coppia ordinaria misura 5,369→7,949 s per il caricamento completo. Le osservazioni aggiuntive conservano tutti gli esiti e la loro ampiezza.

| Indicatore | Mediana precedente | Mediana candidato | Rapporto appaiato C/P [min, max] |
| --- | ---: | ---: | ---: |
| load_ns (s) | 0.889 | 0.882 | 0.992 [0.989, 1.002] |
| commit_checkpoint_ns (s) | 6.098 | 4.699 | 0.993 [0.543, 1.012] |
| load_wall_ns (s) | 7.826 | 6.408 | 0.995 [0.638, 1.006] |
| scan_wall_ns (s) | 0.405 | 0.390 | 0.962 [0.917, 1.008] |
| cpu_total_ns (s) | 3.431 | 3.447 | 1.004 [0.983, 1.012] |
| disk_write_bytes (MiB) | 4496.750 | 4496.750 | 1.000 [1.000, 1.002] |
| peak_rss_bytes (MiB) | 56.570 | 56.469 | 0.998 [0.979, 1.000] |

Il rapporto appaiato del caricamento completo è 0,995 [0,638, 1,006]. Il volume mediano di scrittura attribuito è identico. Il rallentamento della singola coppia ordinaria resta documentato e nelle quattro ripetizioni alternate non ricorre sistematicamente. Lo scostamento tra tempi di sincronizzazione e traffico di scrittura rimane un controllo di variabilità.

[Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/large-diagnostic-raw.jsonl) · [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/large-diagnostic-summary.csv) · [Comandi](large-diagnostic-commands.jsonl) · [Ambiente](large-diagnostic-environment.json).
