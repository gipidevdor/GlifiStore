# Diagnostica del caricamento consolidato da 1 GiB

Quattro coppie alternate, stesso profilo nativo Release, sorgenti e confini della matrice ordinaria. La singola coppia ordinaria misura 4,749→7,235 s. Le misure diagnostiche conservano tutti gli esiti e la loro ampiezza.

| Indicatore | Mediana precedente | Mediana candidato | Rapporto appaiato C/P [min, max] |
| --- | ---: | ---: | ---: |
| load_ns (s) | 0.893 | 0.894 | 0.996 [0.991, 1.018] |
| commit_checkpoint_ns (s) | 4.947 | 4.329 | 1.020 [0.677, 1.035] |
| load_wall_ns (s) | 6.958 | 6.304 | 1.015 [0.767, 1.018] |
| scan_wall_ns (s) | 0.406 | 0.381 | 0.942 [0.922, 0.999] |
| cpu_total_ns (s) | 3.425 | 3.453 | 1.009 [1.001, 1.014] |
| disk_write_bytes (MiB) | 4496.375 | 4496.369 | 1.000 [1.000, 1.000] |
| peak_rss_bytes (MiB) | 56.602 | 56.453 | 0.996 [0.981, 0.998] |

Il rapporto appaiato del caricamento completo è 1,015. I tempi di sincronizzazione variano anche con scritture attribuite pressoché identiche nelle coppie (rapporto 0,999999). Il rallentamento della singola coppia ordinaria resta documentato e nelle quattro ripetizioni alternate non ricorre sistematicamente.

[Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/large-diagnostic-raw.jsonl) · [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/large-diagnostic-summary.csv) · [Comandi](large-diagnostic-commands.jsonl) · [Ambiente](large-diagnostic-environment.json).
