# Qualificazione appaiata V3 di commit, concorrenza strutturale, indici e interrogazioni

765 osservazioni native accettate. La matrice generale comprende 355 osservazioni indipendenti in 25 profili completi. Le misure mirate comprendono 72 bulk, 96 mutazioni miste, 54 indici composti, 180 JOIN e proiezioni e 8 osservazioni diagnostiche da 1 GiB.
Revisione di base `88e0d233f87a8a6aced32d72fda8927cdc5b089a`. Manifesto candidato `86eb584f362e50c4515c1c225589b4af52970d489d2eab086289659bf08392ba`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Risultati delle ottimizzazioni mirate

| Operazione e confine | Precedente | Candidato | Riferimento |
| --- | ---: | ---: | ---: |
| Bulk 1M × 30, commit e checkpoint (ms) | 693,71 | 555,31 | 144,82 |
| Bulk 1M × 30, scritture durante commit e checkpoint (MiB) | 547,19 | 368,62 | 123,47 |
| Bulk 1M × 30, picco RSS (MiB) | 14,03 | 14,02 | 9,67 |
| 100k, otto writer, UPDATE/DELETE al secondo incluso checkpoint | 127,22 | 451,02 | 235,36 |
| Stesso profilo con mutazioni indipendenti interposte | 88,49 | 246,09 | 192,64 |
| 100k, primo miss composto su owner di costruzione (µs) | 5.542,08 | 142,83 | 24,50 |
| 100k, UPDATE composto, commit e checkpoint (ms) | 46,82 | 17,15 | 10,87 |
| 100k, DELETE composto, commit e checkpoint (ms) | 53,35 | 14,45 | 10,01 |
| 100k, file dopo mutazioni composte (MiB) | 17,06 | 8,75 | 2,88 |
| 100k, JOIN selettivo consolidato warm (µs) | 13.622,67 | 82,92 | 30,79 |
| 100k, JOIN selettivo a due lane consolidato warm (µs) | 8.483,50 | 62,21 | 29,88 |
| 100k, proiezione ordinata consolidata warm (µs) | 9.030,58 | 43,79 | 14,67 |

Le misure bulk distinguono la preferenza automatica, il percorso ordinario forzato e il COW esplicito. La concorrenza mirata usa storie limitate con group commit abilitato. Il riferimento, il percorso SQL ordinario e il profilo group-deferred conservano i rispettivi confini di preparazione e durabilità. La matrice generale riporta le prestazioni ordinarie, incluse le regressioni osservate e i limiti residui.

[Bulk completo](bulk-consumption-results.md) · [Concorrenza strutturale](erasure-results.md) · [Indice composto riaperto](pair-results.md) · [Indice composto su owner di costruzione](pair-canonical-results.md) · [JOIN e proiezioni](join-pipeline-results.md) · [Diagnostica da 1 GiB](large-diagnostic-results.md).

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 448.213,60 → 451.656,84 | 1.001× [0.976, 1.028] | 364.307,47 → 369.211,38 | 1.009× [1.006, 1.117] | 370.829,75 |
| Lettura completata · P50 | µs | 18,417 → 18,146 | 0.985× [0.982, 1.003] | 25,104 → 25 | 0.992× [0.991, 0.996] | 14,896 |
| Lettura completata · P99 | µs | 63,833 → 56 | 0.940× [0.844, 0.958] | 93,875 → 92,250 | 0.972× [0.840, 1.034] | 82,750 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 709,74 → 701,01 | 0.997× [0.970, 1.003] | 738,80 → 741,16 | 1.003× [0.995, 1.108] | 620,85 |
| Picco RSS del processo a fine telemetria | MiB | 11,141 → 11,188 | 1.004× [1.001, 1.006] | 12,562 → 12,453 | 0.989× [0.988, 0.994] | 8,250 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 86,12 → 88,50 | 1.028× [0.957, 1.076] | 87,76 → 85,41 | 0.973× [0.901, 1.093] | 249,51 |
| Operazioni completate, checkpoint finale incluso | op/s | 688,94 → 708,02 | 1.028× [0.957, 1.076] | 702,05 → 683,31 | 0.973× [0.901, 1.093] | 1.996,07 |
| Letture completate | op/s | 602,82 → 619,52 | 1.028× [0.957, 1.076] | 614,30 → 597,90 | 0.973× [0.901, 1.093] | 1.795,97 |
| Scrittura completata · P95 | ms | 13,012 → 13,002 | 1.001× [0.808, 1.071] | 12,948 → 12,974 | 1.002× [0.722, 1.161] | 4,037 |
| Lettura completata · P99 | µs | 302,583 → 329,334 | 0.892× [0.878, 1.184] | 447 → 414,708 | 0.899× [0.815, 0.981] | 149,500 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 10,09 → 10,04 | 0.884× [0.879, 1.018] | 10,99 → 9,73 | 0.861× [0.837, 1.370] | 8,60 |
| Picco RSS del processo a fine telemetria | MiB | 10,969 → 11,016 | 1.004× [1.003, 1.009] | 12,156 → 12,016 | 0.985× [0.983, 1.005] | 7,766 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 348.886,9 → 352.933,0 | 1.012× [0.998, 1.024] | 348.338,7 → 356.266,4 | 1.023× [0.966, 1.063] | 313.287,9 |
| Commit e checkpoint | ms | 575,955 → 519,775 | 0.907× [0.851, 0.922] | 580,548 → 511,906 | 0.881× [0.867, 0.884] | 115,588 |
| Righe durevoli | righe/s | 290.510,8 → 298.140,8 | 1.026× [1.011, 1.048] | 289.744,5 → 301.172,4 | 1.039× [0.994, 1.074] | 302.340,9 |
| Righe, tutte le fasi previste | righe/s | 290.510,8 → 298.140,8 | 1.026× [1.011, 1.048] | 215.824,5 → 225.580,8 | 1.045× [1.007, 1.065] | 302.340,9 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,500 → 240,516 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,374 | 0.807× [0.804, 0.819] | 5,632 → 4,580 | 0.813× [0.803, 0.813] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 15,203 → 14,938 | 0.979× [0.976, 0.991] | 15,766 → 15,391 | 0.975× [0.971, 0.987] | 11,859 |
| Riapertura | ms | 0,390 → 0,391 | 1.007× [0.780, 1.009] | 0,382 → 0,373 | 0.977× [0.925, 0.984] | 1,046 |
| SUM filtrata · prima chiamata | ms | 83,683 → 82,585 | 0.989× [0.931, 1.028] | 79,809 → 80,684 | 1.015× [1.011, 1.031] | 59,149 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 188,500 → 120,667 | 0.640× [0.584, 0.668] | 382,875 → 287,875 | 0.752× [0.676, 0.793] | 169,958 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,333 → 2,625 | 1.125× [1.000, 1.161] | 4,750 → 2,458 | 0.488× [0.447, 1.167] | 21,583 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 10,293 → 9,545 | 0.909× [0.846, 0.994] | 12,349 → 12,030 | 0.982× [0.894, 0.996] | 11,228 |
| Ordinamento non indicizzato · P50 | ms | 22,740 → 22,310 | 0.977× [0.962, 0.986] | 25,057 → 24,776 | 1.000× [0.980, 1.001] | 33,507 |
| JOIN e aggregazione · P50 | ms | 20,519 → 20,176 | 0.979× [0.967, 0.997] | 22,467 → 22,977 | 1.036× [1.005, 1.038] | 23,672 |
| JOIN di tre tabelle · P50 | µs | 85,625 → 74,709 | 0.866× [0.770, 0.890] | 106,375 → 107,625 | 1.003× [0.924, 1.213] | 48,959 |
| Funzione finestra di rango · P50 | µs | 96,208 → 97,375 | 1.050× [1.010, 1.091] | 129,834 → 125,292 | 0.961× [0.955, 1.122] | 139,375 |
| Picco RSS del processo a fine telemetria | MiB | 37,375 → 28,891 | 0.773× [0.773, 0.999] | 29,188 → 29,219 | 0.998× [0.776, 1.004] | 26,516 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 4,656 → 4,422 | 0.950× [0.950, 0.950] | 4,749 → 7,235 | 1.524× [1.524, 1.524] | 6,688 |
| Durata totale della scansione | ms | 395,419 → 348,195 | 0.881× [0.881, 0.881] | 389,376 → 433,494 | 1.113× [1.113, 1.113] | 411,356 |
| Lettura logica con aperture e verifica | GiB/s | 2,529 → 2,872 | 1.136× [1.136, 1.136] | 2,568 → 2,307 | 0.898× [0.898, 0.898] | 2,431 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,133 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 56,547 → 56,500 | 0.999× [0.999, 0.999] | 57,062 → 56,500 | 0.990× [0.990, 0.990] | 45,750 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,747 → 2,727 | 0.993× [0.993, 0.993] | 2,731 → 2,744 | 1.005× [1.005, 1.005] | 7,251 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,875 |
| Operazioni completate (totale) | op/s | 140.082,08 → 140.110,83 | 0.997× [0.993, 1.138] | 80.367,30 → 79.690,77 | 0.988× [0.981, 0.997] | 250.949,64 |
| Letture completate | op/s | 140.082,08 → 140.110,83 | 0.997× [0.993, 1.138] | 80.367,30 → 79.690,77 | 0.988× [0.981, 0.997] | 250.949,64 |
| Lettura completata · frequenza di servizio | op/s | 144.320,07 → 144.445,72 | 0.996× [0.995, 1.141] | 81.767,48 → 81.140,04 | 0.988× [0.981, 0.998] | 265.859,12 |
| Preparazione | ms | 28,346 → 24,622 | 0.825× [0.761, 1.063] | 43,255 → 43,685 | 1.028× [0.925, 1.142] | 18,882 |
| Durata totale del carico | ms | 1,828 → 1,827 | 1.003× [0.879, 1.007] | 3,185 → 3,212 | 1.012× [1.003, 1.020] | 1,020 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 11,416 → 11,354 | 0.989× [0.938, 1.000] | 19,646 → 20,375 | 1.006× [0.985, 1.037] | 3,666 |
| Lettura completata · P95 | µs | 14,084 → 14,042 | 0.997× [0.797, 1.078] | 26,333 → 26,792 | 1.024× [1.017, 1.042] | 4,125 |
| Lettura completata · P99 | µs | 20,834 → 19,708 | 0.937× [0.915, 1.068] | 38,792 → 39,333 | 1.027× [0.962, 1.041] | 6,292 |
| Lettura completata · minimo dei campioni | µs | 0,917 → 0,875 | 0.954× [0.700, 1.095] | 0,916 → 0,958 | 1.046× [1.046, 1.047] | 3,500 |
| Lettura completata · massimo dei campioni | µs | 36,709 → 36,334 | 0.990× [0.853, 1.029] | 72 → 78,750 | 1.094× [1.012, 1.104] | 14,292 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Scritture completate | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 1,906 → 1,906 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 1,906 → 1,906 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,531 → 9,578 | 1.008× [1.003, 1.010] | 10,016 → 9,984 | 0.997× [0.994, 0.998] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1077 → 1,1202 | 1.007× [1.005, 364.664] | 1,0661 → 1,0959 | 1.037× [0.988, 1.040] | 1,3818 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2 → 2 | 1.000× [1.000, 2.000] | 2 → 2 | 1.000× [0.500, 1.000] | 1 |
| CPU di sistema | µs | 406 → 399 | 1.005× [0.714, 1.030] | 334 → 356 | 1.066× [1.054, 1.081] | 316 |
| CPU totale | ms | 1,858 → 1,852 | 1.006× [0.878, 1.007] | 3,207 → 3,246 | 1.013× [1.001, 1.024] | 1,043 |
| CPU utente | ms | 1,452 → 1,453 | 1.000× [0.930, 1.007] | 2,878 → 2,903 | 1.009× [0.993, 1.017] | 0,725 |
| Occupazione CPU del processo | % | 101,59 → 101,47 | 0.999× [0.999, 1.003] | 100,68 → 101,05 | 1.000× [0.998, 1.004] | 102,25 |
| RSS corrente a fine telemetria | MiB | 9,453 → 9,500 | 1.008× [1.003, 1.010] | 9,906 → 9,875 | 0.997× [0.994, 0.998] | 6,844 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 2,024 → 2,049 | 1.012× [1.010, 320.403] | 3,345 → 3,523 | 1.053× [0.991, 1.058] | 1,414 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 15 → 17 | 1.200× [0.889, 1.308] | 25 → 24 | 0.960× [0.960, 1.042] | 4 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,531 → 9,578 | 1.008× [1.003, 1.010] | 10,016 → 9,984 | 0.997× [0.994, 0.998] | 6,875 |
| Intervallo wall della telemetria | ms | 1,828 → 1,827 | 1.003× [0.879, 1.007] | 3,185 → 3,212 | 1.012× [1.003, 1.020] | 1,020 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,500 |
| Operazioni completate (totale) | op/s | 249.811,91 → 244.722,34 | 0.981× [0.970, 1.000] | 152.280,84 → 152.026,54 | 0.999× [0.981, 1.005] | 309.388,93 |
| Letture completate | op/s | 249.811,91 → 244.722,34 | 0.981× [0.970, 1.000] | 152.280,84 → 152.026,54 | 0.999× [0.981, 1.005] | 309.388,93 |
| Lettura completata · frequenza di servizio | op/s | 129.024,32 → 125.833,03 | 0.981× [0.973, 1.004] | 78.182,51 → 77.223,87 | 0.990× [0.970, 1.003] | 167.635,10 |
| Preparazione | ms | 27,195 → 26,581 | 0.956× [0.929, 1.134] | 44,472 → 45,417 | 0.971× [0.952, 1.036] | 18,599 |
| Durata totale del carico | ms | 2,050 → 2,092 | 1.020× [1.000, 1.031] | 3,362 → 3,368 | 1.001× [0.995, 1.019] | 1,655 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 12,417 → 12,520 | 1.013× [1.003, 1.053] | 21,854 → 21,479 | 0.980× [0.975, 1.009] | 4,250 |
| Lettura completata · P95 | µs | 15,833 → 15,750 | 0.997× [0.924, 1.099] | 26,250 → 26,709 | 1.036× [0.982, 1.051] | 13,375 |
| Lettura completata · P99 | µs | 23,916 → 25,167 | 1.052× [0.993, 1.164] | 40,541 → 43,083 | 1.070× [1.063, 1.145] | 16,875 |
| Lettura completata · minimo dei campioni | µs | 0,958 → 0,958 | 0.958× [0.957, 1.046] | 0,916 → 0,958 | 1.046× [1.045, 1.047] | 2,209 |
| Lettura completata · massimo dei campioni | µs | 77,041 → 80,291 | 1.041× [0.957, 1.061] | 112,292 → 107,792 | 0.971× [0.950, 1.004] | 35,833 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Scritture completate | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 1,906 → 1,906 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 1,906 → 1,906 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,781 → 9,812 | 1.003× [1.000, 1.010] | 10,312 → 10,312 | 1.000× [0.995, 1.000] | 7,062 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 2,0591 → 1,9968 | 0.970× [0.954, 0.987] | 2,0595 → 1,9476 | 1.030× [0.489, 1.884] | 1,9715 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 5 → 4 | 0.800× [0.667, 1.200] | 5 → 6 | 1.200× [1.200, 1.500] | 131 |
| CPU di sistema | ms | 1,026 → 1,049 | 1.006× [1.006, 1.040] | 0,684 → 0,755 | 1.095× [0.992, 1.181] | 1,135 |
| CPU totale | ms | 4,089 → 4,184 | 1.018× [0.995, 1.034] | 6,668 → 6,766 | 1.011× [1.002, 1.029] | 2,964 |
| CPU utente | ms | 3,063 → 3,131 | 1.022× [0.992, 1.032] | 5,993 → 6,011 | 1.003× [0.993, 1.021] | 1,829 |
| Occupazione CPU del processo | % | 200,85 → 199,98 | 0.999× [0.995, 1.003] | 198,59 → 200,61 | 1.009× [1.006, 1.010] | 180,50 |
| RSS corrente a fine telemetria | MiB | 9,594 → 9,625 | 1.003× [1.000, 1.010] | 10,094 → 10,094 | 1.000× [0.995, 1.000] | 7,016 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,254 → 4,178 | 0.983× [0.970, 1.006] | 6,968 → 6,546 | 1.025× [0.498, 1.886] | 3,276 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 30 → 31 | 1.000× [1.000, 1.033] | 44 → 43 | 0.956× [0.932, 1.000] | 11 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,781 → 9,812 | 1.003× [1.000, 1.010] | 10,312 → 10,312 | 1.000× [0.995, 1.000] | 7,062 |
| Intervallo wall della telemetria | ms | 2,050 → 2,092 | 1.020× [1.000, 1.031] | 3,362 → 3,368 | 1.001× [0.995, 1.019] | 1,655 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 13,917 |
| Operazioni completate (totale) | op/s | 427.148,63 → 424.815,36 | 0.967× [0.688, 1.000] | 273.626,03 → 276.750,55 | 1.033× [0.758, 1.041] | 431.241,24 |
| Letture completate | op/s | 427.148,63 → 424.815,36 | 0.967× [0.688, 1.000] | 273.626,03 → 276.750,55 | 1.033× [0.758, 1.041] | 431.241,24 |
| Lettura completata · frequenza di servizio | op/s | 112.316,70 → 111.645,75 | 0.978× [0.789, 1.012] | 72.327,37 → 72.157,80 | 1.013× [0.858, 1.023] | 115.468,69 |
| Preparazione | ms | 29,307 → 27,108 | 0.932× [0.841, 0.956] | 44,232 → 43,773 | 0.974× [0.969, 1.052] | 18,357 |
| Durata totale del carico | ms | 2,397 → 2,410 | 1.034× [1.000, 1.454] | 3,742 → 3,700 | 0.968× [0.961, 1.319] | 2,375 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 13,625 → 13,541 | 0.994× [0.867, 1.002] | 22,166 → 22,020 | 0.993× [0.988, 1.007] | 7,042 |
| Lettura completata · P95 | µs | 18,167 → 18,250 | 1.023× [0.915, 1.493] | 28,125 → 28,542 | 0.984× [0.964, 1.464] | 20,083 |
| Lettura completata · P99 | µs | 30,417 → 31,542 | 1.037× [1.034, 1.333] | 63,292 → 64 | 1.013× [0.923, 1.041] | 27,292 |
| Lettura completata · minimo dei campioni | µs | 1,042 → 0,916 | 0.846× [0.840, 1.001] | 0,958 → 0,958 | 1.000× [0.956, 1.000] | 2,416 |
| Lettura completata · massimo dei campioni | µs | 91,959 → 92,417 | 1.005× [0.821, 1.622] | 125,458 → 135,875 | 1.071× [1.019, 1.488] | 48,375 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Scritture completate | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 1,906 → 1,906 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 1,906 → 1,906 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,156 → 10,219 | 1.006× [1.006, 1.008] | 11,031 → 10,953 | 0.993× [0.989, 1.001] | 7,453 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,8725 → 3,8433 | 0.974× [0.687, 0.996] | 3,9946 → 4,0270 | 1.019× [0.808, 1.023] | 3,3952 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 35 → 47 | 1.741× [0.743, 3.422] | 22 → 32 | 1.455× [0.727, 11.412] | 603 |
| CPU di sistema | ms | 2,420 → 2,544 | 1.052× [1.009, 1.368] | 1,697 → 1,721 | 1.014× [0.945, 1.512] | 3,355 |
| CPU totale | ms | 9,292 → 9,317 | 1.017× [0.990, 1.233] | 14,349 → 14,358 | 0.988× [0.974, 1.115] | 7,548 |
| CPU utente | ms | 6,872 → 6,773 | 1.004× [0.983, 1.182] | 12,649 → 12,637 | 0.993× [0.969, 1.064] | 4,213 |
| Occupazione CPU del processo | % | 393,32 → 383,59 | 0.983× [0.848, 0.990] | 385,44 → 388,05 | 1.007× [0.845, 1.028] | 315,56 |
| RSS corrente a fine telemetria | MiB | 9,750 → 9,812 | 1.006× [1.006, 1.008] | 10,594 → 10,516 | 0.993× [0.988, 1.001] | 7,391 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,284 → 9,264 | 0.998× [0.996, 1.008] | 14,949 → 14,900 | 0.986× [0.982, 1.065] | 8,108 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 55 → 52 | 0.947× [0.927, 1.020] | 86 → 84 | 0.966× [0.942, 1.012] | 23 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,156 → 10,219 | 1.006× [1.006, 1.008] | 11,031 → 10,953 | 0.993× [0.989, 1.001] | 7,453 |
| Intervallo wall della telemetria | ms | 2,397 → 2,410 | 1.034× [1.000, 1.454] | 3,742 → 3,700 | 0.968× [0.961, 1.319] | 2,375 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,833 |
| Operazioni completate (totale) | op/s | 448.213,60 → 451.656,84 | 1.001× [0.976, 1.028] | 364.307,47 → 369.211,38 | 1.009× [1.006, 1.117] | 370.829,75 |
| Letture completate | op/s | 448.213,60 → 451.656,84 | 1.001× [0.976, 1.028] | 364.307,47 → 369.211,38 | 1.009× [1.006, 1.117] | 370.829,75 |
| Lettura completata · frequenza di servizio | op/s | 58.732,80 → 58.889,63 | 1.010× [0.997, 1.031] | 47.962,52 → 48.639,65 | 1.016× [1.014, 1.082] | 49.080,99 |
| Preparazione | ms | 26,577 → 28,418 | 1.058× [0.952, 1.129] | 41,604 → 43,515 | 1.051× [1.001, 1.122] | 18,091 |
| Durata totale del carico | ms | 4,569 → 4,534 | 0.999× [0.973, 1.024] | 5,622 → 5,547 | 0.991× [0.895, 0.994] | 5,523 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 18,417 → 18,146 | 0.985× [0.982, 1.003] | 25,104 → 25 | 0.992× [0.991, 0.996] | 14,896 |
| Lettura completata · P95 | µs | 39,917 → 40,375 | 0.990× [0.972, 1.015] | 48,250 → 47,750 | 0.990× [0.904, 1.003] | 56,833 |
| Lettura completata · P99 | µs | 63,833 → 56 | 0.940× [0.844, 0.958] | 93,875 → 92,250 | 0.972× [0.840, 1.034] | 82,750 |
| Lettura completata · minimo dei campioni | µs | 1 → 1 | 0.958× [0.896, 1.044] | 1,041 → 1 | 1.044× [0.920, 1.081] | 2,250 |
| Lettura completata · massimo dei campioni | µs | 176,417 → 192,208 | 1.090× [1.058, 1.098] | 233,541 → 237,291 | 1.016× [0.576, 1.064] | 130,333 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Scritture completate | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 1,906 → 1,906 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 1,906 → 1,906 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 11,141 → 11,188 | 1.004× [1.001, 1.006] | 12,562 → 12,453 | 0.989× [0.988, 0.994] | 8,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,3553 → 4,3719 | 1.000× [0.984, 1.013] | 4,9879 → 4,9995 | 1.002× [1.001, 1.064] | 3,3074 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 851 → 804 | 0.979× [0.914, 1.052] | 469 → 457 | 1.017× [0.793, 1.117] | 1.777 |
| CPU di sistema | ms | 12,471 → 12,272 | 0.976× [0.962, 1.000] | 8,675 → 8,912 | 1.024× [0.978, 1.027] | 22,125 |
| CPU totale | ms | 32,413 → 32,262 | 0.993× [0.970, 1.002] | 41,423 → 41,076 | 0.992× [0.986, 0.997] | 34,180 |
| CPU utente | ms | 19,907 → 19,803 | 1.004× [0.975, 1.004] | 32,713 → 32,164 | 0.989× [0.982, 0.990] | 12,253 |
| Occupazione CPU del processo | % | 709,74 → 701,01 | 0.997× [0.970, 1.003] | 738,80 → 741,16 | 1.003× [0.995, 1.108] | 620,85 |
| RSS corrente a fine telemetria | MiB | 10,297 → 10,344 | 1.005× [1.002, 1.006] | 11,688 → 11,578 | 0.988× [0.987, 0.993] | 8,094 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,901 → 19,856 | 1.007× [0.973, 1.012] | 28,081 → 27,828 | 0.992× [0.952, 0.995] | 18,263 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 114 → 113 | 0.983× [0.965, 1.085] | 179 → 178 | 0.994× [0.973, 0.994] | 47 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,141 → 11,188 | 1.004× [1.001, 1.006] | 12,562 → 12,453 | 0.989× [0.988, 0.994] | 8,250 |
| Intervallo wall della telemetria | ms | 4,569 → 4,534 | 0.999× [0.973, 1.024] | 5,622 → 5,547 | 0.991× [0.895, 0.994] | 5,523 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,302 |
| Operazioni completate (totale) | op/s | 178,49 → 177,52 | 1.006× [0.979, 1.058] | 172,20 → 174,99 | 1.016× [0.997, 1.036] | 512,88 |
| Operazioni completate, checkpoint finale incluso | op/s | 178,49 → 177,52 | 1.006× [0.979, 1.058] | 172,20 → 174,99 | 1.016× [0.997, 1.036] | 499,39 |
| Scritture completate, checkpoint finale incluso | op/s | 89,24 → 88,76 | 1.006× [0.979, 1.058] | 86,10 → 87,49 | 1.016× [0.997, 1.036] | 249,70 |
| Letture completate | op/s | 89,24 → 88,76 | 1.006× [0.979, 1.058] | 86,10 → 87,49 | 1.016× [0.997, 1.036] | 256,44 |
| Lettura completata · frequenza di servizio | op/s | 55.591,65 → 51.223,77 | 0.921× [0.904, 1.071] | 39.217,61 → 41.341,32 | 1.092× [1.054, 1.324] | 179.107,15 |
| Preparazione | ms | 27,832 → 29,032 | 1.043× [0.963, 1.062] | 46,394 → 44,840 | 0.945× [0.945, 1.010] | 19,774 |
| Durata totale del carico | ms | 358,573 → 360,523 | 0.994× [0.945, 1.022] | 371,655 → 365,740 | 0.984× [0.966, 1.003] | 124,786 |
| Scritture completate | op/s | 89,24 → 88,76 | 1.006× [0.979, 1.058] | 86,10 → 87,49 | 1.016× [0.997, 1.036] | 256,44 |
| Scrittura completata · frequenza di servizio | op/s | 89,26 → 88,77 | 1.006× [0.978, 1.058] | 86,12 → 87,51 | 1.016× [0.997, 1.036] | 256,52 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 12,062 → 12,021 | 1.012× [0.997, 1.203] | 22,021 → 21,812 | 0.982× [0.732, 0.991] | 4,167 |
| Lettura completata · P95 | µs | 84,542 → 78,167 | 0.875× [0.451, 1.004] | 121,792 → 107,333 | 0.881× [0.656, 0.900] | 11,583 |
| Lettura completata · minimo dei campioni | µs | 1,042 → 1,083 | 1.039× [1.000, 1.260] | 1 → 1,041 | 1.000× [0.735, 1.041] | 3,791 |
| Lettura completata · massimo dei campioni | µs | 253,417 → 264 | 1.013× [0.890, 1.102] | 273,125 → 255,958 | 0.812× [0.763, 0.937] | 32,250 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,010 → 11,006 | 1.000× [0.926, 1.003] | 11,981 → 11,033 | 0.921× [0.920, 0.959] | 3,972 |
| Scrittura completata · P95 | ms | 12,972 → 12,897 | 0.997× [0.994, 1.003] | 12,020 → 12,932 | 1.002× [1.000, 1.076] | 4,049 |
| Scrittura completata · minimo dei campioni | ms | 10,020 → 10,018 | 0.925× [0.904, 1.000] | 10,986 → 10,054 | 0.961× [0.910, 1.042] | 3,051 |
| Scrittura completata · massimo dei campioni | ms | 14,024 → 13,035 | 0.920× [0.768, 1.574] | 12,036 → 13,022 | 1.005× [1.001, 1.171] | 7,661 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scritture completate | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 4,906 → 4,906 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 4,906 → 4,906 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,172 → 10,219 | 1.006× [0.979, 1.009] | 10,578 → 10,500 | 0.994× [0.991, 1.004] | 7,016 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0285 → 0,0265 | 0.908× [0.578, 2.537] | 0,0164 → 0,0220 | 1.483× [1.213, 2.001] | 0,0162 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 437 → 435 | 0.998× [0.995, 1.002] | 436 → 431 | 0.989× [0.989, 0.993] | 138 |
| CPU di sistema | ms | 16,012 → 15,434 | 1.124× [0.663, 1.239] | 20,463 → 16,488 | 0.815× [0.719, 0.941] | 5,161 |
| CPU totale | ms | 24,497 → 24,155 | 1.125× [0.650, 1.261] | 32,001 → 25,843 | 0.822× [0.719, 0.935] | 6,004 |
| CPU utente | ms | 8,485 → 8,721 | 1.126× [0.629, 1.302] | 11,538 → 9,355 | 0.832× [0.719, 0.924] | 0,843 |
| Occupazione CPU del processo | % | 6,83 → 6,59 | 1.101× [0.688, 1.269] | 8,73 → 7,09 | 0.835× [0.745, 0.932] | 4,78 |
| RSS corrente a fine telemetria | MiB | 10 → 10,047 | 1.006× [0.978, 1.009] | 10,406 → 10,328 | 0.994× [0.991, 1.005] | 6,969 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,898 → 12,829 | 1.006× [0.979, 1.058] | 12,444 → 12,646 | 1.016× [0.997, 1.036] | 3,537 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 10,229 → 9,718 | 0.928× [0.575, 2.398] | 6,023 → 8,030 | 1.460× [1.216, 1.933] | 2,041 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 62 → 61 | 1.017× [0.730, 1.032] | 65 → 62 | 0.938× [0.925, 1.319] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,172 → 10,219 | 1.006× [0.979, 1.009] | 10,578 → 10,500 | 0.994× [0.991, 1.004] | 7,016 |
| Intervallo wall della telemetria | ms | 358,573 → 360,523 | 0.994× [0.945, 1.022] | 371,655 → 365,740 | 0.984× [0.966, 1.003] | 124,786 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,286 |
| Operazioni completate (totale) | op/s | 354,06 → 352,89 | 0.997× [0.936, 1.061] | 364,09 → 362,03 | 0.994× [0.945, 1.055] | 1.037,65 |
| Operazioni completate, checkpoint finale incluso | op/s | 354,06 → 352,89 | 0.997× [0.936, 1.061] | 364,09 → 362,03 | 0.994× [0.945, 1.055] | 1.010,73 |
| Scritture completate, checkpoint finale incluso | op/s | 88,51 → 88,22 | 0.997× [0.936, 1.061] | 91,02 → 90,51 | 0.994× [0.945, 1.055] | 252,68 |
| Letture completate | op/s | 265,54 → 264,67 | 0.997× [0.936, 1.061] | 273,07 → 271,52 | 0.994× [0.945, 1.055] | 778,24 |
| Lettura completata · frequenza di servizio | op/s | 52.860,90 → 53.151,32 | 1.005× [0.992, 1.047] | 33.243,94 → 37.459,73 | 1.114× [1.055, 1.450] | 88.595,21 |
| Preparazione | ms | 27,592 → 29,214 | 1.059× [0.853, 1.108] | 50,531 → 48,404 | 0.958× [0.951, 0.980] | 20,556 |
| Durata totale del carico | ms | 361,525 → 362,716 | 1.003× [0.942, 1.068] | 351,562 → 353,564 | 1.006× [0.948, 1.058] | 123,355 |
| Scritture completate | op/s | 88,51 → 88,22 | 0.997× [0.936, 1.061] | 91,02 → 90,51 | 0.994× [0.945, 1.055] | 259,41 |
| Scrittura completata · frequenza di servizio | op/s | 88,54 → 88,25 | 0.997× [0.936, 1.061] | 91,05 → 90,53 | 0.994× [0.945, 1.055] | 259,61 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 13,834 → 13,541 | 0.979× [0.837, 1.031] | 25,916 → 22,333 | 0.857× [0.732, 1.002] | 7,812 |
| Lettura completata · P95 | µs | 86,958 → 88,667 | 1.020× [0.963, 1.052] | 142,750 → 124,417 | 0.860× [0.725, 1.026] | 33,667 |
| Lettura completata · minimo dei campioni | µs | 1,083 → 1 | 0.923× [0.857, 1.001] | 1,042 → 1,083 | 1.000× [0.788, 1.039] | 2,833 |
| Lettura completata · massimo dei campioni | µs | 234,834 → 229,333 | 0.971× [0.956, 0.984] | 325,083 → 300,375 | 0.942× [0.671, 1.004] | 52,292 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,032 → 11,000 | 0.997× [0.965, 1.098] | 11,018 → 11,016 | 1.000× [0.992, 1.008] | 3,978 |
| Scrittura completata · P95 | ms | 12,911 → 12,028 | 0.999× [0.800, 1.003] | 12,021 → 13,002 | 1.082× [0.922, 1.083] | 4,081 |
| Scrittura completata · minimo dei campioni | ms | 9,096 → 9,953 | 1.094× [0.994, 1.101] | 8,968 → 9,098 | 1.013× [0.995, 1.103] | 2,954 |
| Scrittura completata · massimo dei campioni | ms | 15,143 → 12,122 | 0.795× [0.709, 1.444] | 12,934 → 13,017 | 1.009× [0.860, 1.046] | 8,177 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Scritture completate | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 4,906 → 4,906 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 4,906 → 4,906 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,359 → 10,359 | 1.000× [0.995, 1.009] | 11,016 → 10,891 | 0.993× [0.982, 1.000] | 7,266 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0205 → 0,0159 | 0.760× [0.487, 1.135] | 0,0183 → 0,0240 | 1.653× [0.799, 1.837] | 0,0208 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 444 → 439 | 0.989× [0.976, 1.030] | 446 → 444 | 0.993× [0.980, 1.014] | 194 |
| CPU di sistema | ms | 20,913 → 21,457 | 1.026× [0.928, 1.497] | 21,808 → 19,474 | 0.848× [0.667, 1.168] | 6,281 |
| CPU totale | ms | 33,424 → 33,438 | 1.000× [0.972, 1.514] | 34,971 → 31,235 | 0.842× [0.679, 1.144] | 7,552 |
| CPU utente | ms | 12,214 → 12,459 | 1.068× [0.958, 1.543] | 13,163 → 11,761 | 0.832× [0.701, 1.106] | 1,271 |
| Occupazione CPU del processo | % | 9,25 → 9,22 | 1.032× [0.997, 1.417] | 9,95 → 9,06 | 0.888× [0.676, 1.081] | 5,89 |
| RSS corrente a fine telemetria | MiB | 10,156 → 10,156 | 1.000× [0.995, 1.009] | 10,812 → 10,688 | 0.993× [0.981, 1.000] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,793 → 12,751 | 0.997× [0.936, 1.061] | 13,156 → 13,081 | 0.994× [0.945, 1.055] | 3,578 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,479 → 5,955 | 0.716× [0.520, 1.139] | 6,439 → 8,256 | 1.567× [0.845, 1.847] | 2,560 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 83 → 80 | 0.952× [0.928, 1.114] | 103 → 96 | 0.961× [0.906, 1.000] | 11 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,359 → 10,359 | 1.000× [0.995, 1.009] | 11,016 → 10,891 | 0.993× [0.982, 1.000] | 7,266 |
| Intervallo wall della telemetria | ms | 361,525 → 362,716 | 1.003× [0.942, 1.068] | 351,562 → 353,564 | 1.006× [0.948, 1.058] | 123,355 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,158 |
| Operazioni completate (totale) | op/s | 688,94 → 708,02 | 1.028× [0.957, 1.076] | 702,05 → 683,31 | 0.973× [0.901, 1.093] | 2.052,53 |
| Operazioni completate, checkpoint finale incluso | op/s | 688,94 → 708,02 | 1.028× [0.957, 1.076] | 702,05 → 683,31 | 0.973× [0.901, 1.093] | 1.996,07 |
| Scritture completate, checkpoint finale incluso | op/s | 86,12 → 88,50 | 1.028× [0.957, 1.076] | 87,76 → 85,41 | 0.973× [0.901, 1.093] | 249,51 |
| Letture completate | op/s | 602,82 → 619,52 | 1.028× [0.957, 1.076] | 614,30 → 597,90 | 0.973× [0.901, 1.093] | 1.795,97 |
| Lettura completata · frequenza di servizio | op/s | 28.143,47 → 28.883,36 | 0.992× [0.850, 1.057] | 22.592,53 → 23.890,35 | 1.093× [0.940, 1.218] | 41.107,78 |
| Preparazione | ms | 30,033 → 27,901 | 0.942× [0.929, 0.988] | 45,722 → 45,540 | 1.001× [0.924, 1.013] | 20,484 |
| Durata totale del carico | ms | 371,584 → 361,570 | 0.973× [0.929, 1.045] | 364,644 → 374,647 | 1.027× [0.915, 1.110] | 124,724 |
| Scritture completate | op/s | 86,12 → 88,50 | 1.028× [0.957, 1.076] | 87,76 → 85,41 | 0.973× [0.901, 1.093] | 256,57 |
| Scrittura completata · frequenza di servizio | op/s | 86,15 → 88,54 | 1.028× [0.957, 1.076] | 87,79 → 85,45 | 0.973× [0.901, 1.093] | 256,83 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 21,646 → 20,584 | 0.993× [0.923, 1.172] | 27,228 → 24,792 | 0.895× [0.853, 1.036] | 14,604 |
| Lettura completata · P95 | µs | 126 → 124,708 | 1.150× [0.944, 1.241] | 191,625 → 162,292 | 0.841× [0.740, 1.444] | 72,542 |
| Lettura completata · P99 | µs | 302,583 → 329,334 | 0.892× [0.878, 1.184] | 447 → 414,708 | 0.899× [0.815, 0.981] | 149,500 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 1,291 | 1.033× [0.919, 1.076] | 1,416 → 1,125 | 0.794× [0.764, 1.000] | 2,750 |
| Lettura completata · massimo dei campioni | µs | 331,750 → 344,375 | 1.039× [0.907, 1.074] | 508,416 → 496,875 | 0.802× [0.732, 1.355] | 202,417 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,933 → 11,019 | 0.923× [0.921, 1.004] | 11,093 → 11,040 | 0.995× [0.987, 1.093] | 3,984 |
| Scrittura completata · P95 | ms | 13,012 → 13,002 | 1.001× [0.808, 1.071] | 12,948 → 12,974 | 1.002× [0.722, 1.161] | 4,037 |
| Scrittura completata · minimo dei campioni | ms | 9,059 → 9,978 | 1.098× [0.995, 1.104] | 9,104 → 9,866 | 1.065× [0.990, 1.088] | 3,012 |
| Scrittura completata · massimo dei campioni | ms | 15,014 → 13,116 | 0.874× [0.699, 1.382] | 12,975 → 18,259 | 1.410× [0.734, 1.841] | 7,846 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Scritture completate | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 4,906 → 4,906 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 4,906 → 4,906 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,969 → 11,016 | 1.004× [1.003, 1.009] | 12,156 → 12,016 | 0.985× [0.983, 1.005] | 7,766 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0288 → 0,0260 | 1.140× [0.827, 1.191] | 0,0276 → 0,0295 | 1.295× [0.629, 1.297] | 0,0349 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 578 → 565 | 0.988× [0.938, 1.035] | 554 → 550 | 1.013× [0.935, 1.096] | 349 |
| CPU di sistema | ms | 23,568 → 22,624 | 0.840× [0.769, 1.055] | 24,359 → 21,862 | 0.897× [0.754, 1.611] | 8,254 |
| CPU totale | ms | 36,723 → 36,292 | 0.860× [0.817, 1.063] | 41,230 → 36,454 | 0.884× [0.766, 1.521] | 10,726 |
| CPU utente | ms | 13,155 → 13,668 | 0.902× [0.897, 1.078] | 16,329 → 14,592 | 0.865× [0.786, 1.390] | 2,407 |
| Occupazione CPU del processo | % | 10,09 → 10,04 | 0.884× [0.879, 1.018] | 10,99 → 9,73 | 0.861× [0.837, 1.370] | 8,60 |
| RSS corrente a fine telemetria | MiB | 10,391 → 10,422 | 1.003× [1.003, 1.011] | 11,609 → 11,406 | 0.983× [0.978, 1.003] | 7,578 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,447 → 12,791 | 1.028× [0.957, 1.076] | 12,684 → 12,345 | 0.973× [0.901, 1.093] | 3,539 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 10,120 → 9,396 | 1.059× [0.864, 1.159] | 10,682 → 11,064 | 1.187× [0.699, 1.331] | 4,352 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 126 → 129 | 1.008× [0.963, 1.049] | 178 → 170 | 0.955× [0.908, 1.034] | 20 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,969 → 11,016 | 1.004× [1.003, 1.009] | 12,156 → 12,016 | 0.985× [0.983, 1.005] | 7,766 |
| Intervallo wall della telemetria | ms | 371,584 → 361,570 | 0.973× [0.929, 1.045] | 364,644 → 374,647 | 1.027× [0.915, 1.110] | 124,724 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,587 |
| Operazioni completate (totale) | op/s | 170,37 → 174,66 | 1.025× [1.000, 1.049] | 169,23 → 174,68 | 1.020× [0.998, 1.033] | 526,05 |
| Operazioni completate, checkpoint finale incluso | op/s | 170,37 → 174,66 | 1.025× [1.000, 1.049] | 169,23 → 174,68 | 1.020× [0.998, 1.033] | 521,58 |
| Scritture completate, checkpoint finale incluso | op/s | 85,18 → 87,33 | 1.025× [1.000, 1.049] | 84,61 → 87,34 | 1.020× [0.998, 1.033] | 260,79 |
| Letture completate | op/s | 85,18 → 87,33 | 1.025× [1.000, 1.049] | 84,61 → 87,34 | 1.020× [0.998, 1.033] | 263,03 |
| Lettura completata · frequenza di servizio | op/s | 91.510,41 → 93.430,79 | 1.021× [0.904, 1.339] | 57.896,81 → 51.763,37 | 0.914× [0.844, 1.064] | 233.844,20 |
| Preparazione | ms | 24,311 → 23,399 | 0.963× [0.910, 1.020] | 37,975 → 36,254 | 0.984× [0.955, 0.998] | 14,772 |
| Durata totale del carico | s | 1,503 → 1,466 | 0.975× [0.953, 1.000] | 1,513 → 1,466 | 0.980× [0.968, 1.002] | 0,487 |
| Scritture completate | op/s | 85,18 → 87,33 | 1.025× [1.000, 1.049] | 84,61 → 87,34 | 1.020× [0.998, 1.033] | 263,03 |
| Scrittura completata · frequenza di servizio | op/s | 85,19 → 87,33 | 1.025× [1.000, 1.049] | 84,62 → 87,35 | 1.020× [0.998, 1.033] | 263,08 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 12,396 → 13,396 | 1.081× [0.809, 1.187] | 23 → 25,334 | 1.109× [0.846, 1.137] | 3,750 |
| Lettura completata · P95 | µs | 21,875 → 17,291 | 0.792× [0.790, 1.119] | 29,583 → 35,958 | 1.100× [0.963, 1.232] | 5,958 |
| Lettura completata · P99 | µs | 87,750 → 99,167 | 1.182× [0.422, 1.185] | 106,292 → 109,500 | 1.030× [1.017, 1.218] | 11,541 |
| Lettura completata · minimo dei campioni | µs | 1,292 → 1,041 | 0.806× [0.611, 1.242] | 1,291 → 1,083 | 0.839× [0.722, 1.162] | 3,583 |
| Lettura completata · massimo dei campioni | µs | 251,416 → 245 | 0.892× [0.732, 1.018] | 301,291 → 313,084 | 1.039× [0.994, 1.127] | 32,625 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 11,939 → 11,094 | 0.930× [0.926, 0.999] | 11,909 → 11,073 | 0.929× [0.926, 1.017] | 3,958 |
| Scrittura completata · P95 | ms | 13,003 → 12,947 | 0.996× [0.991, 1.005] | 12,930 → 12,970 | 0.998× [0.869, 1.070] | 4,035 |
| Scrittura completata · P99 | ms | 13,032 → 13,092 | 1.005× [0.989, 1.140] | 13,013 → 14,167 | 1.011× [0.871, 1.089] | 5,001 |
| Scrittura completata · minimo dei campioni | ms | 9,317 → 9,815 | 0.994× [0.856, 1.083] | 9,915 → 9,933 | 1.004× [0.996, 1.004] | 2,946 |
| Scrittura completata · massimo dei campioni | ms | 14,002 → 15,045 | 0.928× [0.797, 1.369] | 18,056 → 19,024 | 1.054× [0.994, 1.113] | 7,655 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scritture completate | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 13,141 → 12,422 | 0.945× [0.938, 0.986] | 13,266 → 13,359 | 0.993× [0.959, 1.014] | 0,020 |
| File principale | MiB | 12,266 → 12,266 | 1.000× [1.000, 1.000] | 12,484 → 12,484 | 1.000× [1.000, 1.000] | 0,020 |
| Picco RSS | MiB | 8,922 → 8,953 | 1.005× [0.995, 1.007] | 9,328 → 9,281 | 0.995× [0.982, 0.995] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,508 → 1,508 | 1.000× [1.000, 1.000] | 1,482 → 1,482 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0137 → 0,0170 | 1.141× [1.058, 1.868] | 0,0127 → 0,0165 | 1.212× [0.806, 2.217] | 0,0107 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.755 → 1.758 | 1.007× [0.989, 1.007] | 1.783 → 1.733 | 0.983× [0.971, 0.998] | 562 |
| CPU di sistema | ms | 80,898 → 77,537 | 0.995× [0.779, 1.025] | 86,456 → 80,329 | 0.978× [0.775, 1.007] | 25,877 |
| CPU totale | ms | 127,278 → 122,631 | 0.999× [0.773, 1.000] | 131,205 → 127,204 | 0.978× [0.775, 1.003] | 28,964 |
| CPU utente | ms | 46,296 → 44,047 | 0.951× [0.760, 1.009] | 47,863 → 44,540 | 0.979× [0.776, 0.995] | 3,240 |
| Occupazione CPU del processo | % | 8,42 → 8,37 | 0.999× [0.811, 1.026] | 8,73 → 8,69 | 0.998× [0.800, 1.001] | 5,95 |
| RSS corrente a fine telemetria | MiB | 8,750 → 8,781 | 1.005× [0.995, 1.007] | 9,156 → 9,109 | 0.995× [0.981, 0.995] | 6,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 12,312 → 12,622 | 1.025× [1.000, 1.049] | 12,229 → 12,623 | 1.020× [0.998, 1.033] | 3,604 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 20,586 → 25,487 | 1.141× [1.032, 1.781] | 18,891 → 25,009 | 1.188× [0.808, 2.147] | 5,193 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 67 → 67 | 1.000× [0.928, 1.061] | 69 → 71 | 0.986× [0.957, 1.340] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,922 → 8,953 | 1.005× [0.995, 1.007] | 9,328 → 9,281 | 0.995× [0.982, 0.995] | 6,859 |
| Intervallo wall della telemetria | s | 1,503 → 1,466 | 0.975× [0.953, 1.000] | 1,513 → 1,466 | 0.980× [0.968, 1.002] | 0,487 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 12,650 → 11,729 | 1.000× [0.927, 1.052] | 12,771 → 12,716 | 0.989× [0.938, 0.996] | 8,522 |
| Commit | ms | 12,650 → 11,729 | 1.000× [0.927, 1.052] | 12,771 → 12,716 | 0.989× [0.938, 0.996] | 4,489 |
| Caricamento con tutte le fasi previste | ms | 14,144 → 13,149 | 1.001× [0.930, 1.066] | 27,129 → 25,112 | 0.926× [0.874, 0.960] | 9,027 |
| Righe, tutte le fasi previste | righe/s | 70.701,1 → 76.052,1 | 0.999× [0.938, 1.076] | 36.860,6 → 39.821,9 | 1.080× [1.041, 1.145] | 110.782,9 |
| Consolidamento | ms | — | — | 12,889 → 11,008 | 0.854× [0.806, 0.921] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 345.829,30 → 318.329,41 | 0.920× [0.605, 1.110] | 348.845,32 → 366.999,41 | 1.052× [0.974, 1.075] | 261.437,91 |
| Caricamento durevole | ms | 14,144 → 13,149 | 1.001× [0.930, 1.066] | 14,240 → 14,104 | 0.990× [0.936, 0.996] | 9,027 |
| Righe durevoli | righe/s | 70.701,1 → 76.052,1 | 0.999× [0.938, 1.076] | 70.222,5 → 70.901,2 | 1.010× [1.004, 1.068] | 110.782,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 45.231,68 → 30.204,18 | 0.668× [0.549, 0.905] | 46.620,05 → 41.508,24 | 1.148× [0.818, 1.383] | 51.926,47 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 270.899,93 → 350.827,95 | 0.985× [0.716, 1.397] | 342.864,98 → 320.020,48 | 0.933× [0.744, 1.398] | 28.929,49 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 219.770,56 → 167.830,29 | 0.760× [0.438, 0.764] | 181.002,03 → 184.046,82 | 0.959× [0.865, 1.017] | 7.371,90 |
| Caricamento SQL | ms | 1,494 → 1,434 | 1.003× [0.951, 1.136] | 1,470 → 1,435 | 0.944× [0.925, 1.059] | 0,507 |
| Righe caricate | righe/s | 669.344,0 → 697.248,4 | 0.997× [0.880, 1.052] | 680.407,3 → 697.005,5 | 1.059× [0.945, 1.082] | 1.973.196,1 |
| Apertura e DDL | ms | 20,505 → 20,384 | 0.992× [0.963, 1.002] | 21,034 → 20,232 | 0.962× [0.960, 1.047] | 9,294 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 370.370,37 → 377.415,46 | 1.008× [0.524, 1.019] | 481.881,26 → 375.009,38 | 0.778× [0.685, 1.067] | 202.355,42 |
| Riapertura | µs | 223,084 → 306,333 | 1.373× [1.044, 2.127] | 223,750 → 255,167 | 1.106× [1.028, 1.140] | 657,291 |
| Transazione con rollback | µs | 40,083 → 65 | 1.622× [1.010, 1.951] | 36,625 → 41,791 | 1.052× [0.959, 1.141] | 16,041 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 79.416,76 → 86.955,01 | 0.956× [0.642, 1.158] | 75.901,33 → 70.964,26 | 1.142× [0.856, 1.198] | 34.843,45 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 67,042 → 84,333 | 1.258× [0.997, 1.490] | 67,875 → 66,833 | 1.175× [0.979, 1.364] | 14,791 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,167 → 1,208 | 1.074× [1.000, 1.676] | 1,333 → 1,083 | 0.812× [0.777, 1.039] | 3,500 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,083 → 1 | 0.923× [0.834, 1.534] | 1 → 0,958 | 0.958× [0.812, 0.999] | 3,125 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 9,625 → 9,083 | 0.944× [0.922, 1.259] | 8,250 → 9,208 | 1.010× [0.980, 1.157] | 5,333 |
| Equi-JOIN · prima chiamata | µs | 81,959 → 82,542 | 1.089× [0.821, 1.360] | 74,292 → 80,416 | 1.082× [0.850, 1.165] | 36,417 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 15,750 → 21,291 | 1.374× [1.352, 2.228] | 17,291 → 20,458 | 0.945× [0.759, 1.306] | 16,458 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,417 → 13,250 | 1.003× [0.969, 2.139] | 14,583 → 17,250 | 1.010× [0.888, 1.186] | 15,500 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 40,334 → 87,583 | 1.578× [0.919, 2.184] | 43,917 → 37,167 | 0.742× [0.551, 1.042] | 25,917 |
| SUM filtrata · prima chiamata | µs | 113,333 → 118,625 | 1.047× [0.992, 1.616] | 135,250 → 148,375 | 1.002× [0.804, 1.121] | 43,917 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 2,083 → 1,667 | 0.870× [0.780, 1.491] | 2 → 1,959 | 0.875× [0.811, 1.204] | 34,292 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,708 → 1,584 | 0.975× [0.927, 1.556] | 1,708 → 1,958 | 0.975× [0.839, 1.206] | 33,667 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,750 → 7,500 | 1.125× [0.719, 1.236] | 7,125 → 8,458 | 1.230× [0.612, 1.281] | 36,167 |
| GROUP BY COUNT · prima chiamata | µs | 212,375 → 210,334 | 0.990× [0.967, 1.404] | 237,625 → 264,125 | 1.017× [0.845, 1.112] | 154,833 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 3,125 → 6,792 | 2.264× [1.760, 3.085] | 3,750 → 4,083 | 1.089× [0.988, 1.165] | 133,709 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 2,958 → 3,334 | 1.127× [1.119, 1.735] | 2,875 → 3,166 | 1.045× [0.845, 1.101] | 131,125 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 10,459 → 8,917 | 0.991× [0.793, 1.853] | 10,041 → 10,958 | 0.954× [0.851, 1.146] | 141 |
| Ricerca puntuale · prima chiamata | µs | 43,583 → 46,125 | 1.093× [1.058, 2.020] | 72,375 → 82,042 | 1.129× [0.985, 1.134] | 9,125 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,667 → 1,416 | 0.940× [0.849, 1.892] | 1,458 → 1,583 | 1.000× [0.844, 1.344] | 4,708 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,333 → 1,250 | 1.000× [0.906, 2.154] | 1,250 → 1,375 | 0.934× [0.815, 1.100] | 4,209 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,833 → 4,916 | 1.036× [1.017, 1.788] | 4,709 → 5,458 | 1.106× [1.102, 1.180] | 6,042 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 70,750 → 57,584 | 0.822× [0.782, 1.530] | 103,875 → 110,375 | 0.884× [0.789, 1.105] | 43,125 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 11,750 → 12,375 | 1.057× [0.979, 1.952] | 12,084 → 13,750 | 0.811× [0.793, 1.241] | 28,375 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 9,667 → 8,708 | 0.952× [0.901, 1.876] | 9,500 → 9,583 | 1.039× [0.874, 1.063] | 26,541 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 17,791 → 15,791 | 1.181× [0.766, 1.248] | 18,791 → 19,250 | 0.819× [0.805, 1.108] | 33,208 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 544 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 8,047 → 8,062 | 1.002× [1.002, 1.008] | 8,062 → 8,078 | 1.002× [0.985, 1.012] | 6,672 |
| Picco RSS, consolidamento | MiB | — | — | 8,250 → 8,219 | 1.000× [0.983, 1.008] | — |
| Picco RSS, caricamento sql | MiB | 7,500 → 7,453 | 0.996× [0.994, 1.000] | 7,547 → 7,484 | 0.982× [0.981, 1.006] | 6,672 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 544 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 557,06 → 557,06 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,547 → 6,562 | 1.002× [1.000, 1.002] | 6,547 → 6,562 | 1.002× [1.002, 1.005] | 6,547 |
| Picco RSS | MiB | 8,906 → 8,953 | 1.009× [1.005, 1.011] | 9,156 → 9,156 | 1.000× [0.997, 1.010] | 6,922 |
| Picco RSS, riapertura | MiB | 8,906 → 8,953 | 1.009× [1.005, 1.011] | 9,156 → 9,141 | 0.998× [0.997, 1.010] | 6,922 |
| Picco RSS, transazione con rollback | MiB | 8,891 → 8,922 | 1.004× [1.004, 1.009] | 9,156 → 9,125 | 0.997× [0.995, 1.000] | 6,922 |
| RSS corrente | MiB | 8,906 → 8,953 | 1.009× [1.005, 1.011] | 9,156 → 9,156 | 1.000× [0.997, 1.010] | 6,922 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,475 → 1,475 | 1.000× [1.000, 1.000] | 1,500 → 1,500 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 20,139 → 20,139 | 1.000× [1.000, 1.000] | 34,816 → 34,816 | 1.000× [1.000, 1.000] | 6,144 |
| Potenza media attribuita | W | 0,2605 → 0,2777 | 1.020× [0.295, 1.124] | 0,2205 → 0,2293 | 1.040× [1.026, 1.997] | 0,4903 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 34 → 34 | 1.029× [1.000, 1.031] | 48 → 48 | 1.021× [0.979, 1.042] | 22 |
| CPU totale per riga logica del carico | ns/riga | 5.371 → 5.634 | 1.049× [0.992, 1.336] | 6.809 → 6.913 | 1.015× [0.862, 1.031] | 4.705 |
| CPU di sistema | ms | 3,475 → 3,669 | 1.058× [1.005, 1.321] | 4,329 → 4,408 | 1.016× [0.816, 1.018] | 2,371 |
| CPU totale | ms | 5,371 → 5,634 | 1.049× [0.992, 1.336] | 6,809 → 6,913 | 1.015× [0.862, 1.031] | 4,705 |
| CPU utente | ms | 1,904 → 1,965 | 1.032× [0.966, 1.378] | 2,480 → 2,505 | 1.010× [0.958, 1.058] | 2,334 |
| Occupazione CPU del processo | % | 15,41 → 16,10 | 1.077× [0.990, 1.279] | 13,88 → 14,85 | 1.070× [0.915, 1.073] | 22,54 |
| RSS corrente a fine telemetria | MiB | 8,906 → 8,953 | 1.009× [1.005, 1.011] | 9,156 → 9,156 | 1.000× [0.997, 1.010] | 6,906 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 472 → 472 | 1.000× [1.000, 1.000] | 816 → 816 | 1.000× [1.000, 1.000] | 144 |
| Velocità di scrittura attribuita | MiB/s | 12,836 → 13,173 | 0.998× [0.958, 1.026] | 16,069 → 16,986 | 1.057× [1.038, 1.062] | 6,794 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,355 → 9,653 | 1.022× [0.308, 1.095] | 10,934 → 10,757 | 0.989× [0.984, 1.881] | 10,077 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.355,23 → 9.652,76 | 1.022× [0.308, 1.095] | 10.933,66 → 10.757,42 | 0.989× [0.984, 1.881] | 10.077,36 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 224 → 229 | 1.032× [1.022, 1.036] | 240 → 242 | 1.008× [1.000, 1.033] | 102 |
| Page-in | unità | 1 → 2 | 2.000× [2.000, 2.000] | 1 → 2 | 2.000× [2.000, 2.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,906 → 8,953 | 1.009× [1.005, 1.011] | 9,156 → 9,156 | 1.000× [0.997, 1.010] | 6,922 |
| Intervallo wall della telemetria | ms | 35,911 → 34,990 | 1.002× [0.974, 1.044] | 49,590 → 46,915 | 0.946× [0.942, 0.963] | 20,697 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 15,737 → 14,989 | 0.889× [0.839, 1.127] | 14,801 → 15,685 | 0.969× [0.953, 1.133] | 8,060 |
| Commit | ms | 15,737 → 14,989 | 0.889× [0.839, 1.127] | 14,801 → 15,685 | 0.969× [0.953, 1.133] | 3,263 |
| Caricamento con tutte le fasi previste | ms | 19,293 → 18,353 | 0.900× [0.862, 1.104] | 35,269 → 36,276 | 1.004× [0.970, 1.088] | 12,822 |
| Righe, tutte le fasi previste | righe/s | 518.314,9 → 544.871,3 | 1.112× [0.906, 1.160] | 283.535,1 → 275.665,9 | 0.996× [0.919, 1.031] | 779.879,1 |
| Consolidamento | ms | — | — | 16,931 → 17,062 | 1.054× [0.952, 1.063] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 405.449,24 → 428.632,66 | 1.036× [0.980, 1.115] | 404.007,76 → 406.801,72 | 1.013× [0.990, 1.065] | 216.985,64 |
| Caricamento durevole | ms | 19,293 → 18,353 | 0.900× [0.862, 1.104] | 18,313 → 19,214 | 0.986× [0.963, 1.112] | 12,822 |
| Righe durevoli | righe/s | 518.314,9 → 544.871,3 | 1.112× [0.906, 1.160] | 546.066,4 → 520.453,9 | 1.014× [0.899, 1.039] | 779.879,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 47.505,04 → 51.523,55 | 1.104× [1.039, 1.144] | 53.787,15 → 50.612,41 | 0.938× [0.925, 1.052] | 52.654,86 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 360.334,39 → 356.099,99 | 1.060× [0.901, 1.119] | 320.000 → 350.852,57 | 1.079× [1.041, 1.096] | 3.341,32 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 244.403,17 → 212.008,14 | 0.867× [0.768, 0.900] | 208.333,33 → 199.664,56 | 0.955× [0.826, 1.023] | 785,58 |
| Caricamento SQL | ms | 3,488 → 3,364 | 0.981× [0.945, 1.009] | 3,512 → 3,548 | 1.028× [1.010, 1.058] | 4,763 |
| Righe caricate | righe/s | 2.867.041,5 → 2.973.056,4 | 1.019× [0.991, 1.059] | 2.847.380,4 → 2.818.655,3 | 0.973× [0.946, 0.990] | 2.099.663,9 |
| Apertura e DDL | ms | 20,757 → 20,286 | 0.977× [0.899, 0.988] | 20,261 → 20,930 | 1.021× [1.013, 1.099] | 10,250 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 409.567,50 → 502.058,44 | 1.065× [0.965, 1.351] | 369.248,95 → 491.738,79 | 1.185× [0.997, 1.332] | 229.895,63 |
| Riapertura | µs | 221,375 → 218,541 | 0.953× [0.951, 1.045] | 220,916 → 230,167 | 1.057× [1.024, 1.080] | 654,083 |
| Transazione con rollback | µs | 38,458 → 35,167 | 0.957× [0.851, 1.024] | 39,208 → 37,667 | 0.961× [0.894, 1.066] | 33,041 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 94.713,11 → 96.696,84 | 1.033× [0.956, 1.047] | 85.350,45 → 93.603,16 | 1.097× [1.035, 1.115] | 32.617,70 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 64,500 → 58,833 | 1.017× [0.863, 1.066] | 61,542 → 62,917 | 1.022× [0.949, 1.301] | 16,375 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,041 → 1,041 | 0.893× [0.881, 1.000] | 1 → 1,042 | 1.042× [0.893, 1.084] | 4,292 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,916 → 0,875 | 0.955× [0.954, 0.955] | 0,917 → 0,875 | 0.954× [0.912, 0.954] | 4,083 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,084 → 7,542 | 0.958× [0.901, 1.051] | 8,208 → 8,041 | 0.980× [0.919, 1.038] | 5,834 |
| Equi-JOIN · prima chiamata | µs | 74,167 → 58,708 | 0.918× [0.728, 0.974] | 65,958 → 70,458 | 1.068× [0.804, 1.190] | 35,667 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,709 → 16,875 | 0.960× [0.877, 1.098] | 16,500 → 18,250 | 1.090× [0.909, 1.303] | 17,666 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14,167 → 13,209 | 0.937× [0.901, 0.976] | 13,167 → 14,042 | 1.066× [0.984, 1.069] | 15,625 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 34,459 → 31 | 0.900× [0.843, 0.979] | 31,791 → 31,750 | 1.001× [0.959, 1.011] | 26,375 |
| SUM filtrata · prima chiamata | µs | 695,833 → 676,500 | 0.974× [0.916, 1.011] | 816,417 → 814,834 | 1.002× [0.914, 1.069] | 309,542 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,708 | 0.953× [0.891, 1.025] | 1,791 → 1,792 | 0.956× [0.929, 1.001] | 297,667 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,584 → 1,541 | 0.973× [0.950, 0.973] | 1,541 → 1,584 | 1.001× [0.946, 1.083] | 296,041 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,959 → 7,167 | 0.928× [0.869, 1.252] | 8,542 → 7,417 | 0.868× [0.843, 1.006] | 303,250 |
| GROUP BY COUNT · prima chiamata | ms | 1,653 → 1,644 | 0.994× [0.976, 1.019] | 1,760 → 1,786 | 1.023× [1.004, 1.030] | 1,345 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.185× [1.100, 1.300] | 0,004 → 0,004 | 1.161× [1.105, 1.212] | 1,273 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.031× [0.984, 1.045] | 0,003 → 0,003 | 1.014× [0.971, 1.113] | 1,267 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,008 | 0.986× [0.976, 1.391] | 0,009 → 0,009 | 0.968× [0.930, 1.411] | 1,278 |
| Ricerca puntuale · prima chiamata | µs | 42,083 → 36,375 | 1.013× [0.805, 1.119] | 68,500 → 75,750 | 1.110× [0.863, 1.176] | 9,833 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,500 → 1,375 | 0.920× [0.917, 1.069] | 1,625 → 1,334 | 0.800× [0.785, 0.897] | 4,125 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,166 → 1,208 | 1.036× [1.001, 1.036] | 1,291 → 1,125 | 0.879× [0.840, 0.964] | 3,917 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,459 → 4,625 | 0.974× [0.963, 1.056] | 4,833 → 5,250 | 1.009× [0.746, 1.135] | 5,375 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 68,625 → 55,416 | 0.808× [0.732, 0.918] | 102,333 → 89,541 | 0.822× [0.799, 1.022] | 42,167 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 9 → 10,292 | 0.969× [0.931, 1.165] | 10,541 → 9,208 | 0.874× [0.848, 0.960] | 30,125 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 7,916 → 8,083 | 0.985× [0.958, 1.048] | 8,375 → 8,417 | 1.010× [0.930, 1.036] | 27 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 14,834 → 14,541 | 0.963× [0.861, 1.009] | 16,500 → 15,167 | 0.904× [0.869, 0.973] | 33,167 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,953 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 9,328 → 9,312 | 0.998× [0.993, 1.000] | 9,328 → 9,391 | 1.007× [1.002, 1.008] | 6,797 |
| Picco RSS, consolidamento | MiB | — | — | 9,531 → 9,625 | 1.010× [1.002, 1.013] | — |
| Picco RSS, caricamento sql | MiB | 7,594 → 7,562 | 0.994× [0.992, 0.998] | 7,594 → 7,594 | 1.000× [0.994, 1.000] | 6,797 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,953 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 204,80 → 204,80 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,547 → 6,578 | 1.005× [1.002, 1.005] | 6,547 → 6,578 | 1.002× [1.002, 1.005] | 6,547 |
| Picco RSS | MiB | 10,219 → 10,188 | 0.995× [0.994, 0.997] | 10,469 → 10,500 | 1.003× [1.001, 1.004] | 7,344 |
| Picco RSS, riapertura | MiB | 10,219 → 10,188 | 0.995× [0.995, 0.997] | 10,469 → 10,500 | 1.003× [1.001, 1.004] | 7,266 |
| Picco RSS, transazione con rollback | MiB | 10,203 → 10,156 | 0.994× [0.994, 0.997] | 10,469 → 10,484 | 1.001× [1.000, 1.003] | 7,250 |
| RSS corrente | MiB | 10,219 → 10,188 | 0.995× [0.994, 0.997] | 10,469 → 10,500 | 1.003× [1.001, 1.004] | 7,344 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,421 → 2,421 | 1.000× [1.000, 1.000] | 2,484 → 2,484 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,411 → 10,411 | 1.000× [1.000, 1.000] | 21,197 → 21,197 | 1.000× [1.000, 1.000] | 1,502 |
| Potenza media attribuita | W | 0,3607 → 0,3724 | 1.061× [0.962, 1.099] | 0,3846 → 0,3801 | 0.960× [0.944, 1.020] | 0,8434 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 35 → 35 | 1.000× [0.946, 1.000] | 51 → 54 | 1.038× [1.000, 1.080] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.227,50 → 1.165,30 | 0.975× [0.938, 0.996] | 1.771,20 → 1.826 | 1.011× [1.010, 1.043] | 1.787,10 |
| CPU di sistema | ms | 5,012 → 4,600 | 0.969× [0.899, 1.007] | 6,881 → 7,286 | 1.019× [1.002, 1.086] | 2,885 |
| CPU totale | ms | 12,275 → 11,653 | 0.975× [0.938, 0.996] | 17,712 → 18,260 | 1.011× [1.010, 1.043] | 17,871 |
| CPU utente | ms | 7,262 → 7,053 | 0.979× [0.965, 0.988] | 10,811 → 10,974 | 1.015× [1.006, 1.016] | 15,049 |
| Occupazione CPU del processo | % | 28,37 → 27,74 | 1.037× [0.960, 1.055] | 29,97 → 30,13 | 0.985× [0.975, 1.024] | 52,66 |
| RSS corrente a fine telemetria | MiB | 10,219 → 10,188 | 0.995× [0.994, 0.997] | 10,469 → 10,500 | 1.003× [1.001, 1.004] | 7,328 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,383 → 2,383 | 1.000× [1.000, 1.000] | 4,852 → 4,852 | 1.000× [1.000, 1.000] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 54,749 → 56,727 | 1.082× [0.963, 1.106] | 81,411 → 80,044 | 0.966× [0.944, 1.012] | 10,129 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,771 → 15,642 | 0.994× [0.981, 0.998] | 23,038 → 23,041 | 1.000× [0.994, 1.008] | 28,625 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.577,09 → 1.564,24 | 0.994× [0.981, 0.998] | 2.303,77 → 2.304,07 | 1.000× [0.994, 1.008] | 2.862,53 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 308 → 308 | 0.997× [0.994, 1.000] | 324 → 328 | 1.012× [1.009, 1.015] | 129 |
| Page-in | unità | 1 → 2 | 2.000× [2.000, 2.000] | 1 → 2 | 2.000× [2.000, 2.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 10,219 → 10,188 | 0.995× [0.994, 0.997] | 10,469 → 10,500 | 1.003× [1.001, 1.004] | 7,344 |
| Intervallo wall della telemetria | ms | 43,522 → 42,005 | 0.925× [0.904, 1.038] | 59,594 → 60,611 | 1.035× [0.988, 1.059] | 33,939 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 19,059 → 19,016 | 0.998× [0.982, 1.084] | 19,086 → 18,430 | 0.962× [0.929, 1.045] | 11,363 |
| Commit | ms | 19,059 → 19,016 | 0.998× [0.982, 1.084] | 19,086 → 18,430 | 0.962× [0.929, 1.045] | 5,356 |
| Caricamento con tutte le fasi previste | ms | 49,956 → 49,701 | 0.995× [0.980, 1.024] | 73,840 → 74,906 | 1.014× [0.961, 1.029] | 41,068 |
| Righe, tutte le fasi previste | righe/s | 200.177,7 → 201.204,9 | 1.005× [0.976, 1.021] | 135.427,6 → 133.500,9 | 0.986× [0.972, 1.041] | 243.501,1 |
| Consolidamento | ms | — | — | 23,951 → 24,092 | 1.006× [1.003, 1.043] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 530.954,66 → 526.315,79 | 0.974× [0.962, 1.040] | 550.539,53 → 552.913,86 | 1.028× [0.902, 1.032] | 75.423,88 |
| Caricamento durevole | ms | 49,956 → 49,701 | 0.995× [0.980, 1.024] | 49,889 → 49,870 | 1.019× [0.941, 1.021] | 41,068 |
| Righe durevoli | righe/s | 200.177,7 → 201.204,9 | 1.005× [0.976, 1.021] | 200.445,3 → 200.521,0 | 0.982× [0.979, 1.062] | 243.501,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 54.471,57 → 52.678,16 | 0.921× [0.902, 0.984] | 54.620,93 → 52.747,07 | 0.951× [0.936, 1.016] | 56.023,04 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 340.901,34 → 354.007,36 | 1.070× [1.030, 1.147] | 318.329,41 → 349.846,07 | 1.160× [0.886, 1.242] | 3.145,07 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 245.410,82 → 197.036,57 | 0.842× [0.759, 0.865] | 235.748,97 → 194.167,22 | 0.825× [0.821, 0.833] | 766,29 |
| Caricamento SQL | ms | 30,897 → 30,667 | 0.992× [0.978, 0.993] | 30,732 → 30,600 | 1.007× [0.949, 1.054] | 29,828 |
| Righe caricate | righe/s | 323.656,9 → 326.079,0 | 1.009× [1.007, 1.022] | 325.395,0 → 326.800,1 | 0.993× [0.949, 1.054] | 335.255,9 |
| Apertura e DDL | ms | 21,553 → 21,017 | 0.975× [0.907, 1.180] | 21,189 → 19,461 | 0.896× [0.882, 1.143] | 9,643 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 276.502,79 → 285.046,46 | 0.997× [0.935, 1.216] | 273.358,48 → 287.059,36 | 1.151× [0.956, 1.164] | 46.188,95 |
| Riapertura | µs | 245,042 → 251,333 | 0.995× [0.961, 1.066] | 236,833 → 230,708 | 0.974× [0.932, 1.133] | 722,208 |
| Transazione con rollback | µs | 47,583 → 43,958 | 0.984× [0.924, 1.048] | 44,791 → 42,958 | 0.959× [0.867, 1.073] | 16,167 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.291,38 → 29.484,09 | 1.066× [1.024, 1.080] | 27.867,73 → 29.454,73 | 0.999× [0.988, 1.058] | 7.291,73 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 80,958 → 69,792 | 0.993× [0.862, 1.057] | 74,167 → 73,250 | 0.971× [0.843, 1.140] | 26,958 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,125 → 1,083 | 0.963× [0.929, 1.040] | 1,083 → 1,125 | 1.078× [0.962, 1.125] | 12,958 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1 → 0,917 | 0.916× [0.847, 1.000] | 0,958 → 0,959 | 1.088× [1.001, 1.096] | 11,875 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,875 → 5,041 | 1.034× [1.008, 1.086] | 4,708 → 4,459 | 0.947× [0.939, 1.104] | 14,833 |
| Equi-JOIN · prima chiamata | µs | 74,750 → 57,375 | 0.994× [0.687, 1.001] | 75,708 → 74,958 | 1.003× [0.804, 1.179] | 40 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,625 → 16,125 | 1.142× [1.071, 1.300] | 14,709 → 15,959 | 1.071× [1.028, 1.179] | 16,625 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,125 → 13,667 | 1.041× [1.022, 1.160] | 12,958 → 13,666 | 1.065× [0.997, 1.167] | 15,583 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 33,708 → 30,750 | 0.958× [0.910, 1.014] | 34,500 → 31,750 | 0.949× [0.838, 1.015] | 20,750 |
| SUM filtrata · prima chiamata | µs | 783,708 → 728,792 | 0.988× [0.926, 0.997] | 779,041 → 778,583 | 1.005× [0.948, 1.029] | 330,083 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,958 → 1,750 | 0.894× [0.837, 1.000] | 1,708 → 1,750 | 1.025× [1.024, 1.105] | 317,209 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,583 → 1,625 | 1.000× [0.921, 1.053] | 1,583 → 1,583 | 1.027× [0.999, 1.117] | 315,708 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,250 → 6,916 | 0.966× [0.926, 0.982] | 8,708 → 6,917 | 0.732× [0.672, 1.163] | 322,125 |
| GROUP BY COUNT · prima chiamata | ms | 1,723 → 1,750 | 1.026× [1.002, 1.027] | 1,745 → 1,760 | 1.005× [0.996, 1.016] | 1,353 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.100× [1.096, 1.206] | 0,003 → 0,004 | 1.444× [1.186, 1.517] | 1,304 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.032× [0.985, 1.113] | 0,003 → 0,003 | 1.061× [1.015, 1.075] | 1,297 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 → 0,009 | 1.030× [0.995, 1.328] | 0,008 → 0,008 | 1.020× [1.010, 1.069] | 1,315 |
| Ricerca puntuale · prima chiamata | µs | 44,333 → 40,125 | 1.084× [0.736, 1.145] | 102,167 → 108,667 | 1.019× [0.942, 1.152] | 34,417 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,834 → 2,625 | 0.970× [0.900, 0.982] | 2,750 → 2,541 | 0.924× [0.600, 0.983] | 21,125 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,208 → 2,292 | 1.038× [0.961, 1.038] | 2,083 → 2,084 | 1.000× [0.909, 1.020] | 19,041 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,791 → 6,250 | 1.031× [0.867, 1.057] | 6,458 → 6,375 | 0.960× [0.715, 1.226] | 26,667 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 157,875 → 98,750 | 0.615× [0.568, 0.673] | 262,042 → 199,125 | 0.751× [0.685, 0.854] | 165,042 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 34,167 → 32,250 | 0.960× [0.892, 0.967] | 33,459 → 32,417 | 0.974× [0.950, 1.012] | 138,292 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 32,166 → 31,583 | 0.982× [0.981, 0.990] | 31,375 → 31,542 | 1.011× [0.967, 1.024] | 133,416 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 46,750 → 38,833 | 0.843× [0.831, 0.917] | 46,417 → 41,458 | 0.964× [0.893, 0.974] | 142,291 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 11,562 → 11,609 | 1.004× [1.000, 1.008] | 11,578 → 11,609 | 1.004× [1.000, 1.005] | 8 |
| Picco RSS, consolidamento | MiB | — | — | 13,047 → 13,062 | 1.001× [0.996, 1.005] | — |
| Picco RSS, caricamento sql | MiB | 8,172 → 8,203 | 1.004× [1.000, 1.008] | 8,172 → 8,219 | 1.006× [1.004, 1.008] | 8 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 280,17 → 280,17 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,594 → 6,578 | 0.998× [0.998, 1.000] | 6,578 → 6,594 | 1.000× [0.998, 1.005] | 6,547 |
| Picco RSS | MiB | 12,656 → 12,453 | 0.985× [0.984, 0.986] | 14,266 → 14,156 | 0.993× [0.991, 0.998] | 8,672 |
| Picco RSS, riapertura | MiB | 12,656 → 12,453 | 0.985× [0.983, 0.986] | 14,250 → 14,156 | 0.992× [0.992, 0.998] | 8,578 |
| Picco RSS, transazione con rollback | MiB | 12,641 → 12,422 | 0.984× [0.983, 0.985] | 14,250 → 14,141 | 0.992× [0.990, 0.999] | 8,562 |
| RSS corrente | MiB | 12,656 → 12,453 | 0.985× [0.984, 0.986] | 14,266 → 14,156 | 0.993× [0.991, 0.998] | 8,672 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,925 → 3,925 | 1.000× [1.000, 1.000] | 4,114 → 4,114 | 1.000× [1.000, 1.000] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,492 → 2,492 | 1.000× [1.000, 1.000] | 4,803 → 4,803 | 1.000× [1.000, 1.000] | 0,828 |
| Potenza media attribuita | W | 0,7850 → 0,7758 | 0.990× [0.959, 1.033] | 0,7072 → 0,7003 | 0.991× [0.950, 1.019] | 1,0593 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 40 → 41 | 1.051× [0.976, 1.075] | 60 → 61 | 1.033× [1.000, 1.034] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.209,10 → 4.121,40 | 0.982× [0.979, 0.993] | 5.314,60 → 5.336,50 | 1.030× [0.954, 1.037] | 4.779 |
| CPU di sistema | ms | 8,072 → 7,663 | 0.988× [0.946, 1.016] | 12,540 → 12,712 | 1.004× [0.897, 1.182] | 6,405 |
| CPU totale | ms | 42,091 → 41,214 | 0.982× [0.979, 0.993] | 53,146 → 53,365 | 1.030× [0.954, 1.037] | 47,790 |
| CPU utente | ms | 33,990 → 33,551 | 0.987× [0.975, 0.994] | 40,487 → 40,303 | 0.997× [0.972, 1.039] | 41,313 |
| Occupazione CPU del processo | % | 56,43 → 55,59 | 0.985× [0.942, 1.023] | 53,43 → 54,30 | 1.007× [0.986, 1.047] | 75,11 |
| RSS corrente a fine telemetria | MiB | 12,656 → 12,453 | 0.985× [0.984, 0.986] | 14,266 → 14,156 | 0.993× [0.991, 0.998] | 8,656 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,703 → 5,703 | 1.000× [1.000, 1.000] | 10,992 → 10,992 | 1.000× [1.000, 1.000] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 78,088 → 77,472 | 0.992× [0.962, 1.041] | 109,814 → 111,548 | 1.016× [0.951, 1.056] | 29,826 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 57,333 → 57,140 | 0.997× [0.992, 0.998] | 70,825 → 70,799 | 0.999× [0.939, 1.003] | 67,287 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.733,30 → 5.714,04 | 0.997× [0.992, 0.998] | 7.082,54 → 7.079,95 | 0.999× [0.939, 1.003] | 6.728,67 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 464 → 453 | 0.978× [0.976, 0.981] | 567 → 563 | 0.993× [0.989, 1.002] | 214 |
| Page-in | unità | 1 → 2 | 2.000× [2.000, 2.000] | 1 → 2 | 2.000× [2.000, 2.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 12,656 → 12,453 | 0.985× [0.984, 0.986] | 14,266 → 14,156 | 0.993× [0.991, 0.998] | 8,672 |
| Intervallo wall della telemetria | ms | 73,035 → 73,616 | 1.008× [0.961, 1.039] | 100,098 → 98,542 | 0.984× [0.947, 1.051] | 63,520 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 76,353 → 73,079 | 0.957× [0.870, 0.985] | 75,358 → 68,684 | 0.965× [0.784, 1.000] | 30,868 |
| Commit | ms | 76,353 → 73,079 | 0.957× [0.870, 0.985] | 75,358 → 68,684 | 0.965× [0.784, 1.000] | 8,782 |
| Caricamento con tutte le fasi previste | ms | 369,164 → 356,390 | 0.965× [0.955, 0.984] | 509,748 → 483,165 | 0.948× [0.923, 0.990] | 352,489 |
| Righe, tutte le fasi previste | righe/s | 270.882,4 → 280.591,2 | 1.036× [1.016, 1.047] | 196.175,4 → 206.968,8 | 1.055× [1.010, 1.084] | 283.696,4 |
| Consolidamento | ms | — | — | 129,873 → 126,744 | 0.976× [0.887, 1.010] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 508.491,81 → 512.820,51 | 0.964× [0.929, 1.009] | 540.540,54 → 528.652,99 | 0.991× [0.828, 1.049] | 516,24 |
| Caricamento durevole | ms | 369,164 → 356,390 | 0.965× [0.955, 0.984] | 379,875 → 358,018 | 0.938× [0.935, 0.983] | 352,489 |
| Righe durevoli | righe/s | 270.882,4 → 280.591,2 | 1.036× [1.016, 1.047] | 263.244,6 → 279.315,2 | 1.066× [1.017, 1.069] | 283.696,4 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 56.338,03 → 47.561,97 | 0.911× [0.819, 0.991] | 54.348,42 → 52.654,86 | 1.004× [0.905, 1.013] | 52.470,30 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 189.272,06 → 226.418,51 | 1.257× [0.881, 1.263] | 171.667,93 → 201.005,03 | 1.017× [1.012, 1.615] | 191,27 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 173.919,09 → 169.474,29 | 1.048× [0.726, 1.126] | 218.188,17 → 169.721,66 | 0.789× [0.723, 0.923] | 50,95 |
| Caricamento SQL | ms | 292,019 → 284,468 | 0.977× [0.968, 0.984] | 297,792 → 287,737 | 0.984× [0.919, 0.987] | 319,920 |
| Righe caricate | righe/s | 342.443,5 → 351.533,9 | 1.023× [1.016, 1.034] | 335.805,4 → 347.539,4 | 1.016× [1.013, 1.088] | 312.578,1 |
| Apertura e DDL | ms | 22,853 → 22,307 | 0.957× [0.827, 1.080] | 22,511 → 22,405 | 0.981× [0.929, 1.001] | 10,090 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 243.914,34 → 327.890,35 | 1.344× [1.099, 1.510] | 293.410,01 → 272.108,84 | 0.967× [0.764, 1.231] | 46.332,33 |
| Riapertura | µs | 294,875 → 291,334 | 0.940× [0.929, 1.026] | 281,042 → 264,084 | 0.940× [0.867, 1.017] | 857,042 |
| Transazione con rollback | µs | 68,458 → 60,625 | 0.935× [0.755, 0.984] | 61,458 → 54,042 | 0.814× [0.785, 0.923] | 25,500 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 28.103,15 → 29.041,40 | 1.033× [1.026, 1.106] | 27.835,77 → 28.797,86 | 1.061× [1.035, 1.079] | 7.176,20 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,109 → 0,108 | 0.859× [0.780, 1.293] | 0,112 → 0,081 | 0.711× [0.699, 1.182] | 2,474 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.964× [0.931, 1.125] | 0,001 → 0,001 | 1.083× [0.900, 1.292] | 1,931 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000958 | 1.042× [0.920, 1.045] | 0,000958 → 0,000958 | 0.999× [0.919, 1.044] | 1,888 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 1.055× [1.041, 1.062] | 0,005 → 0,005 | 0.973× [0.959, 1.269] | 1,987 |
| Equi-JOIN · prima chiamata | µs | 79,750 → 72,500 | 0.929× [0.900, 0.932] | 77,667 → 64,416 | 0.856× [0.752, 0.859] | 41,625 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,750 → 16,084 | 1.060× [0.921, 1.514] | 14,292 → 15,250 | 1.017× [0.834, 1.304] | 17,334 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,083 → 13,959 | 1.067× [0.978, 1.114] | 13,291 → 13,541 | 0.985× [0.962, 1.086] | 15,625 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 29,334 → 33,708 | 1.149× [1.000, 1.250] | 31,916 → 31,083 | 1.005× [0.950, 1.215] | 25,125 |
| SUM filtrata · prima chiamata | ms | 8,485 → 8,326 | 0.981× [0.912, 1.003] | 8,011 → 7,438 | 0.928× [0.919, 0.969] | 5,264 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.784× [0.769, 1.170] | 0,002 → 0,002 | 0.854× [0.757, 1.046] | 5,225 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,001 | 0.947× [0.921, 1.029] | 0,002 → 0,002 | 0.978× [0.927, 1.052] | 5,201 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,015 → 0,014 | 0.914× [0.796, 0.931] | 0,018 → 0,016 | 0.931× [0.540, 1.169] | 5,265 |
| GROUP BY COUNT · prima chiamata | ms | 8,850 → 8,974 | 1.009× [0.932, 1.020] | 8,264 → 7,675 | 0.931× [0.883, 0.955] | 20,443 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.012× [0.931, 1.278] | 0,003 → 0,004 | 1.227× [1.171, 1.300] | 19,607 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.886× [0.883, 1.015] | 0,003 → 0,003 | 1.139× [1.032, 1.258] | 19,465 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,011 → 0,011 | 0.955× [0.898, 1.517] | 0,010 → 0,012 | 1.015× [0.880, 1.359] | 19,898 |
| Ricerca puntuale · prima chiamata | µs | 56,666 → 57,292 | 1.050× [0.991, 1.078] | 120,167 → 107,917 | 0.883× [0.879, 0.921] | 50,500 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,750 → 2,292 | 0.848× [0.809, 0.947] | 2,333 → 2,500 | 1.054× [0.496, 1.222] | 21,875 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,250 → 2,125 | 0.926× [0.867, 1.000] | 2,208 → 2,208 | 0.924× [0.855, 1.079] | 18,417 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 7,542 → 6,083 | 0.867× [0.718, 0.880] | 6,958 → 6,292 | 0.904× [0.815, 0.988] | 25,458 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 165 → 119,625 | 0.725× [0.646, 0.736] | 275,417 → 192,916 | 0.700× [0.606, 0.706] | 173,667 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 35,334 → 32,583 | 0.920× [0.901, 0.939] | 35,417 → 32,750 | 0.925× [0.919, 1.012] | 135,958 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,792 → 31,542 | 0.996× [0.968, 1.009] | 31,584 → 32,416 | 1.009× [1.005, 1.037] | 132,666 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 41,500 → 40,792 | 0.983× [0.862, 1.009] | 48,792 → 42,042 | 0.862× [0.788, 0.899] | 144,208 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 13,969 → 14,016 | 1.003× [1.000, 1.007] | 14 → 14 | 1.000× [0.994, 1.003] | 9,344 |
| Picco RSS, consolidamento | MiB | — | — | 14,734 → 14,734 | 1.002× [0.995, 1.004] | — |
| Picco RSS, caricamento sql | MiB | 8,172 → 8,219 | 1.006× [1.002, 1.008] | 8,188 → 8,203 | 1.000× [0.996, 1.004] | 9,344 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 252,64 → 252,64 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,578 → 6,562 | 0.998× [0.995, 1.002] | 6,578 → 6,594 | 1.002× [1.002, 1.007] | 6,547 |
| Picco RSS | MiB | 15,062 → 14,938 | 0.992× [0.992, 1.000] | 15,922 → 15,797 | 0.994× [0.980, 0.994] | 11,672 |
| Picco RSS, riapertura | MiB | 15,062 → 14,922 | 0.992× [0.991, 1.000] | 15,891 → 15,797 | 0.994× [0.980, 0.996] | 11,672 |
| Picco RSS, transazione con rollback | MiB | 15,047 → 14,875 | 0.991× [0.989, 0.997] | 15,875 → 15,766 | 0.993× [0.980, 0.997] | 11,625 |
| RSS corrente | MiB | 15,062 → 14,938 | 0.992× [0.992, 1.000] | 15,922 → 15,797 | 0.994× [0.980, 0.994] | 11,672 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,123 → 5,123 | 1.000× [1.000, 1.000] | 5,315 → 5,315 | 1.000× [1.000, 1.000] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,896 → 2,896 | 1.000× [1.000, 1.000] | 5,594 → 5,594 | 1.000× [1.000, 1.000] | 0,885 |
| Potenza media attribuita | W | 1,2487 → 1,2763 | 1.022× [0.999, 1.043] | 1,1685 → 1,2256 | 1.049× [1.006, 1.065] | 1,2844 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 57 → 57 | 1.018× [0.934, 1.018] | 129 → 129 | 1.000× [0.935, 1.016] | 32 |
| CPU totale per riga logica del carico | ns/riga | 3.744,10 → 3.623,58 | 0.965× [0.951, 0.988] | 4.857,73 → 4.696,49 | 0.967× [0.920, 0.993] | 5.098,24 |
| CPU di sistema | ms | 59,765 → 55,349 | 0.925× [0.782, 1.036] | 108,550 → 92,253 | 0.881× [0.838, 0.995] | 79,919 |
| CPU totale | ms | 374,410 → 362,358 | 0.965× [0.951, 0.988] | 485,773 → 469,649 | 0.967× [0.920, 0.993] | 509,824 |
| CPU utente | ms | 315,073 → 307,295 | 0.979× [0.972, 0.984] | 384,935 → 374,006 | 0.991× [0.943, 0.993] | 428,936 |
| Occupazione CPU del processo | % | 90,87 → 90,74 | 0.999× [0.998, 1.007] | 89,51 → 89,87 | 1.004× [0.996, 1.021] | 96,39 |
| RSS corrente a fine telemetria | MiB | 15,062 → 14,938 | 0.992× [0.992, 1.000] | 15,922 → 15,797 | 0.994× [0.980, 0.994] | 11,656 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,285 → 66,285 | 1.000× [1.000, 1.000] | 128,047 → 128,047 | 1.000× [1.000, 1.000] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 160,379 → 165,996 | 1.035× [1.010, 1.058] | 232,321 → 245,461 | 1.057× [1.011, 1.082] | 38,234 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 516,507 → 509,645 | 0.988× [0.986, 0.990] | 644,015 → 637,076 | 0.993× [0.984, 0.996] | 679,659 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.165,07 → 5.096,45 | 0.988× [0.986, 0.990] | 6.440,15 → 6.370,76 | 0.993× [0.984, 0.996] | 6.796,59 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 618 → 612 | 0.990× [0.990, 1.003] | 673 → 667 | 0.994× [0.973, 0.994] | 406 |
| Page-in | unità | 1 → 2 | 2.000× [2.000, 2.000] | 1 → 2 | 2.000× [2.000, 2.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 15,062 → 14,938 | 0.992× [0.992, 1.000] | 15,922 → 15,797 | 0.994× [0.980, 0.994] | 11,672 |
| Intervallo wall della telemetria | ms | 413,304 → 399,318 | 0.966× [0.945, 0.990] | 551,163 → 521,659 | 0.946× [0.924, 0.989] | 529,529 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 575,955 → 519,775 | 0.907× [0.851, 0.922] | 580,548 → 511,906 | 0.881× [0.867, 0.884] | 115,588 |
| Commit | ms | 575,955 → 519,775 | 0.907× [0.851, 0.922] | 580,548 → 511,906 | 0.881× [0.867, 0.884] | 9,092 |
| Caricamento con tutte le fasi previste | s | 3,442 → 3,354 | 0.975× [0.954, 0.989] | 4,633 → 4,433 | 0.957× [0.939, 0.993] | 3,308 |
| Righe, tutte le fasi previste | righe/s | 290.510,8 → 298.140,8 | 1.026× [1.011, 1.048] | 215.824,5 → 225.580,8 | 1.045× [1.007, 1.065] | 302.340,9 |
| Consolidamento | s | — | — | 1,172 → 1,118 | 0.954× [0.941, 0.964] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 547.885,16 → 512.978,35 | 0.936× [0.917, 0.939] | 528.597,10 → 550.418,32 | 1.000× [0.988, 1.046] | 42,44 |
| Caricamento durevole | s | 3,442 → 3,354 | 0.975× [0.954, 0.989] | 3,451 → 3,320 | 0.962× [0.931, 1.006] | 3,308 |
| Righe durevoli | righe/s | 290.510,8 → 298.140,8 | 1.026× [1.011, 1.048] | 289.744,5 → 301.172,4 | 1.039× [0.994, 1.074] | 302.340,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 48.701,14 → 52.747,62 | 1.092× [0.948, 1.216] | 53.907,19 → 52.678,16 | 0.977× [0.880, 1.037] | 52.493,99 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 116.281,77 → 112.780,26 | 0.970× [0.847, 1.103] | 115.829,22 → 144.059,01 | 1.031× [1.020, 1.575] | 17,09 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 114.288,33 → 98.118,09 | 0.917× [0.751, 0.962] | 107.240,91 → 104.164,50 | 0.971× [0.892, 1.152] | 4,75 |
| Caricamento SQL | s | 2,866 → 2,833 | 0.989× [0.976, 1.002] | 2,871 → 2,807 | 0.978× [0.941, 1.035] | 3,192 |
| Righe caricate | righe/s | 348.886,9 → 352.933,0 | 1.012× [0.998, 1.024] | 348.338,7 → 356.266,4 | 1.023× [0.966, 1.063] | 313.287,9 |
| Apertura e DDL | ms | 22,463 → 24,419 | 1.078× [0.975, 1.087] | 22,347 → 26,409 | 1.182× [1.005, 1.827] | 12,862 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 284.333,24 → 253.151,74 | 0.890× [0.807, 1.048] | 202.708,18 → 255.323,49 | 1.216× [0.845, 1.651] | 45.592,57 |
| Riapertura | ms | 0,390 → 0,391 | 1.007× [0.780, 1.009] | 0,382 → 0,373 | 0.977× [0.925, 0.984] | 1,046 |
| Transazione con rollback | µs | 75 → 71,208 | 0.934× [0.768, 0.994] | 74,333 → 72,250 | 0.956× [0.841, 1.022] | 24,916 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.933,12 → 29.062,67 | 1.061× [1.035, 1.097] | 28.564,74 → 27.855,31 | 1.008× [0.975, 1.016] | 7.307,73 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,106 → 0,118 | 1.079× [1.031, 1.114] | 0,114 → 0,106 | 0.929× [0.898, 1.004] | 24,750 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.960× [0.889, 1.078] | 0,001 → 0,001 | 0.923× [0.920, 0.928] | 23,803 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000917 | 0.958× [0.916, 1.048] | 0,000917 → 0,000916 | 0.999× [0.955, 1.044] | 23,505 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 1.123× [1.106, 1.155] | 0,005 → 0,005 | 1.039× [0.959, 1.044] | 23,986 |
| Equi-JOIN · prima chiamata | µs | 87,958 → 71,500 | 0.805× [0.712, 0.858] | 76,667 → 78,750 | 1.009× [0.980, 1.027] | 38,792 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16 → 16 | 1.164× [0.653, 1.167] | 15,375 → 15 | 1.118× [0.867, 1.154] | 18,916 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,875 → 13,125 | 1.019× [0.984, 1.051] | 13,042 → 12,917 | 0.990× [0.966, 1.026] | 15,834 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 33,500 → 31,250 | 0.933× [0.721, 1.089] | 30,833 → 32,708 | 1.067× [0.974, 1.192] | 21,875 |
| SUM filtrata · prima chiamata | ms | 83,683 → 82,585 | 0.989× [0.931, 1.028] | 79,809 → 80,684 | 1.015× [1.011, 1.031] | 59,149 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.067× [1.024, 1.133] | 0,002 → 0,002 | 0.929× [0.520, 1.000] | 58,726 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 0.973× [0.948, 1.111] | 0,002 → 0,002 | 0.900× [0.720, 0.975] | 56,482 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,035 → 0,030 | 0.875× [0.835, 1.222] | 0,035 → 0,028 | 0.969× [0.725, 0.998] | 60,522 |
| GROUP BY COUNT · prima chiamata | ms | 93,786 → 91,331 | 0.957× [0.893, 1.011] | 85,844 → 85,361 | 1.000× [0.977, 1.058] | 213,037 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,004 | 1.250× [1.171, 1.429] | 0,004 → 0,004 | 1.023× [0.901, 1.055] | 211,908 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.048× [1.015, 1.077] | 0,003 → 0,003 | 1.029× [0.923, 1.108] | 206,503 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,032 → 0,028 | 0.844× [0.818, 1.270] | 0,030 → 0,027 | 0.933× [0.768, 1.198] | 213,812 |
| Ricerca puntuale · prima chiamata | µs | 81,750 → 80,083 | 0.980× [0.823, 0.992] | 152,042 → 159,083 | 1.051× [0.970, 1.063] | 86,291 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,333 → 2,625 | 1.125× [1.000, 1.161] | 4,750 → 2,458 | 0.488× [0.447, 1.167] | 21,583 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,125 | 1.042× [0.944, 1.080] | 2,208 → 2,041 | 0.877× [0.868, 0.979] | 18,417 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 8,167 → 7,250 | 0.926× [0.888, 0.931] | 7,250 → 7,042 | 0.937× [0.633, 0.977] | 24,209 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 188,500 → 120,667 | 0.640× [0.584, 0.668] | 382,875 → 287,875 | 0.752× [0.676, 0.793] | 169,958 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 35,542 → 32,083 | 0.902× [0.894, 0.932] | 32,708 → 34,042 | 1.006× [1.005, 1.116] | 136,625 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,416 → 31,709 | 1.004× [1.000, 1.019] | 32,125 → 32,125 | 1.004× [1.000, 1.006] | 132,208 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 42,625 → 41,042 | 0.950× [0.780, 0.983] | 43,833 → 40,833 | 0.965× [0.932, 0.965] | 143,708 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 256,109 → 256,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 14,094 → 14,031 | 0.999× [0.987, 1.004] | 14,062 → 13,984 | 0.994× [0.990, 1.004] | 9,531 |
| Picco RSS, consolidamento | MiB | — | — | 14,391 → 14,312 | 0.995× [0.987, 1.003] | — |
| Picco RSS, caricamento sql | MiB | 8,203 → 8,234 | 1.008× [0.985, 1.011] | 8,188 → 8,156 | 0.996× [0.996, 1.011] | 9,531 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,500 → 240,516 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 136,12 → 136,12 | 1.000× [1.000, 1.000] | 252,18 → 252,20 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,562 → 6,594 | 1.002× [1.000, 1.005] | 6,594 → 6,609 | 1.002× [1.002, 1.007] | 6,562 |
| Picco RSS | MiB | 15,203 → 14,938 | 0.979× [0.976, 0.991] | 15,766 → 15,391 | 0.975× [0.971, 0.987] | 11,859 |
| Picco RSS, riapertura | MiB | 15,203 → 14,938 | 0.980× [0.976, 0.991] | 15,766 → 15,391 | 0.975× [0.971, 0.986] | 11,859 |
| Picco RSS, transazione con rollback | MiB | 15,188 → 14,922 | 0.979× [0.975, 0.991] | 15,766 → 15,375 | 0.975× [0.970, 0.986] | 11,859 |
| RSS corrente | MiB | 15,203 → 14,938 | 0.979× [0.976, 0.991] | 15,766 → 15,391 | 0.975× [0.971, 0.987] | 11,703 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,186 → 4,185 | 0.807× [0.804, 0.819] | 5,360 → 4,358 | 0.813× [0.803, 0.813] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,374 | 0.807× [0.804, 0.819] | 5,632 → 4,580 | 0.813× [0.803, 0.813] | 0,881 |
| Potenza media attribuita | W | 1,3681 → 1,3871 | 1.015× [1.003, 1.030] | 1,2955 → 1,3235 | 1.022× [0.991, 1.034] | 1,3072 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 124 → 111 | 0.871× [0.638, 1.093] | 635 → 152 | 0.243× [0.233, 0.245] | 84 |
| CPU totale per riga logica del carico | ns/riga | 3.603,52 → 3.504,84 | 0.973× [0.952, 0.992] | 4.740,61 → 4.572,44 | 0.965× [0.947, 1.001] | 5.076,18 |
| CPU di sistema | ms | 496,988 → 446,965 | 0.899× [0.802, 0.964] | 993,183 → 900,713 | 0.907× [0.819, 0.921] | 737,349 |
| CPU totale | s | 3,604 → 3,505 | 0.973× [0.952, 0.992] | 4,741 → 4,572 | 0.965× [0.947, 1.001] | 5,076 |
| CPU utente | s | 3,107 → 3,058 | 0.984× [0.979, 0.996] | 3,728 → 3,669 | 0.983× [0.976, 1.026] | 4,339 |
| Occupazione CPU del processo | % | 98,32 → 98,18 | 0.999× [0.998, 1.002] | 97,68 → 98,28 | 1.006× [1.002, 1.007] | 99,39 |
| RSS corrente a fine telemetria | MiB | 15,203 → 14,938 | 0.979× [0.976, 0.991] | 15,766 → 15,391 | 0.975× [0.971, 0.987] | 11,688 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,657 → 0,531 | 0.807× [0.804, 0.819] | 1,259 → 1,024 | 0.813× [0.803, 0.813] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 183,497 → 151,563 | 0.826× [0.815, 0.858] | 265,552 → 225,308 | 0.848× [0.808, 0.860] | 39,514 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 5,019 → 4,958 | 0.988× [0.983, 0.993] | 6,289 → 6,157 | 0.979× [0.978, 0.986] | 6,674 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.019,28 → 4.957,78 | 0.988× [0.983, 0.993] | 6.288,65 → 6.157,33 | 0.979× [0.978, 0.986] | 6.674,41 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 627 → 612 | 0.970× [0.967, 0.989] | 663 → 641 | 0.965× [0.959, 0.983] | 418 |
| Page-in | unità | 1 → 2 | 2.000× [2.000, 2.000] | 1 → 2 | 2.000× [2.000, 2.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 15,203 → 14,938 | 0.979× [0.976, 0.991] | 15,766 → 15,391 | 0.975× [0.971, 0.987] | 11,859 |
| Intervallo wall della telemetria | s | 3,669 → 3,571 | 0.973× [0.954, 0.990] | 4,854 → 4,652 | 0.958× [0.946, 0.994] | 5,105 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 81,57 → 80,14 | 0.999× [0.982, 1.037] | 82,98 → 82,21 | 0.981× [0.968, 1.009] | 87,37 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.192,21 → 1.136,70 | 0.953× [0.905, 1.241] | 1.162,73 → 1.096,16 | 0.993× [0.930, 0.998] | 51.581,86 |
| DELETE batch · frequenza di servizio | op/s | 76,36 → 74,61 | 0.996× [0.977, 1.049] | 77,45 → 76,50 | 0.982× [0.966, 1.008] | 87,21 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 93,90 → 93,80 | 0.987× [0.967, 1.020] | 95,65 → 94,61 | 1.005× [0.981, 1.030] | 86,77 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.563,53 → 3.475,03 | 0.988× [0.938, 1.284] | 3.409,90 → 3.432,81 | 1.007× [0.907, 1.063] | 18.099,80 |
| INSERT batch · frequenza di servizio | op/s | 91,48 → 91,28 | 0.994× [0.966, 1.019] | 93,04 → 92,19 | 1.005× [0.979, 1.031] | 86,34 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 78,87 → 80,69 | 1.016× [0.984, 1.023] | 79,38 → 78,96 | 0.992× [0.980, 1.011] | 90,53 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 652,34 → 651,80 | 0.995× [0.969, 1.078] | 663,62 → 676,79 | 1.023× [0.942, 1.041] | 31.559,00 |
| UPDATE batch · frequenza di servizio | op/s | 70,59 → 71,80 | 1.014× [0.993, 1.017] | 71,00 → 70,71 | 0.987× [0.986, 1.012] | 90,25 |
| Consolidamento | ms | 0 → 0 | — | 12,005 → 11,809 | 0.982× [0.921, 1.271] | 0 |
| Commit in preparazione | ms | 11,429 → 12,372 | 0.925× [0.857, 1.178] | 13,416 → 12,994 | 1.011× [0.955, 1.066] | 8,548 |
| Caricamento in preparazione | ms | 1,735 → 1,715 | 0.985× [0.910, 1.001] | 1,504 → 1,504 | 0.909× [0.865, 1.146] | 0,520 |
| Preparazione | ms | 35,561 → 36,121 | 1.016× [0.974, 1.052] | 49,666 → 48,668 | 0.971× [0.942, 1.052] | 19,611 |
| Apertura e schema in preparazione | ms | 21,064 → 22,173 | 1.053× [0.992, 1.063] | 22,968 → 22,016 | 0.937× [0.915, 0.981] | 10,537 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 93,68 → 94,90 | 1.016× [0.975, 1.033] | 96,47 → 93,76 | 0.971× [0.963, 1.016] | 85,07 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 24.978,69 → 24.263,74 | 0.971× [0.911, 1.540] | 19.007,65 → 18.419,04 | 0.989× [0.865, 1.041] | 93.526,30 |
| DELETE singolo · frequenza di servizio | op/s | 93,34 → 94,53 | 1.015× [0.975, 1.035] | 95,97 → 93,26 | 0.970× [0.963, 1.016] | 84,98 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 94,38 → 92,59 | 1.006× [0.975, 1.021] | 95,29 → 92,38 | 0.996× [0.967, 1.019] | 86,73 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 18.054,34 → 17.331,42 | 0.982× [0.923, 1.773] | 17.510,35 → 16.472,90 | 0.945× [0.889, 0.984] | 76.178,11 |
| INSERT singolo · frequenza di servizio | op/s | 93,90 → 92,10 | 1.010× [0.975, 1.021] | 94,77 → 91,88 | 0.995× [0.967, 1.018] | 86,62 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 90,66 → 91,52 | 1.012× [1.010, 1.024] | 93,62 → 91,32 | 0.982× [0.967, 0.992] | 89,06 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 12.695,12 → 12.060,48 | 0.975× [0.944, 1.565] | 12.546,34 → 11.145,72 | 0.888× [0.863, 1.009] | 59.756,54 |
| UPDATE singolo · frequenza di servizio | op/s | 90,01 → 90,83 | 1.012× [1.009, 1.028] | 92,92 → 90,62 | 0.982× [0.966, 0.991] | 88,91 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 12,844 → 13,213 | 0.996× [0.947, 1.030] | 12,904 → 12,855 | 1.029× [0.991, 1.034] | 11,797 |
| DELETE batch · P95 | ms | 15,501 → 15,807 | 1.017× [0.997, 1.020] | 15,453 → 15,238 | 0.986× [0.969, 1.016] | 11,991 |
| DELETE batch · P99 | ms | 17,333 → 18,226 | 1.006× [0.958, 1.106] | 16,457 → 16,141 | 0.981× [0.948, 1.032] | 12,529 |
| DELETE batch · minimo dei campioni | ms | 10,677 → 10,756 | 1.008× [0.950, 1.009] | 9,802 → 10,847 | 1.068× [1.015, 1.233] | 9,941 |
| DELETE batch · massimo dei campioni | ms | 18,733 → 20,532 | 1.027× [0.984, 1.170] | 16,906 → 16,425 | 1.010× [0.949, 1.053] | 15,143 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 12,065 → 12,397 | 1.000× [0.960, 1.028] | 11,986 → 12,074 | 1.016× [0.991, 1.042] | 11,772 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,999 → 14,314 | 1.010× [0.975, 1.023] | 13,940 → 14,062 | 1.009× [0.974, 1.018] | 11,979 |
| DELETE batch, commit e checkpoint · P99 | ms | 15,829 → 17,637 | 1.048× [0.955, 1.180] | 14,949 → 14,632 | 0.979× [0.952, 1.032] | 12,486 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,073 → 10,037 | 0.996× [0.952, 1.013] | 9,058 → 10,099 | 1.091× [1.017, 1.242] | 9,927 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 17,460 → 19,775 | 1.064× [0.985, 1.181] | 15,388 → 14,887 | 0.996× [0.949, 1.009] | 15,117 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | µs | 745,250 → 749,124 | 1.005× [0.823, 1.046] | 747,104 → 759,417 | 1.015× [0.956, 1.033] | 20,604 |
| DELETE batch, esecuzione · P95 | ms | 1,510 → 1,511 | 1.000× [0.954, 1.010] | 1,506 → 1,520 | 1.009× [0.997, 1.017] | 0,024 |
| DELETE batch, esecuzione · P99 | ms | 1,538 → 1,522 | 0.998× [0.930, 1.002] | 1,525 → 1,526 | 1.001× [0.994, 1.012] | 0,026 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 576,542 → 575,333 | 0.999× [0.988, 1.001] | 578,292 → 576,375 | 0.997× [0.993, 0.998] | 6,500 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,543 → 1,539 | 0.999× [0.791, 1.008] | 1,527 → 1,537 | 1.014× [0.985, 1.033] | 0,039 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 11,042 → 10,785 | 1.005× [0.966, 1.018] | 10,718 → 10,742 | 0.990× [0.963, 1.027] | 11,908 |
| INSERT batch · P95 | ms | 12,295 → 12,120 | 0.979× [0.938, 1.033] | 11,943 → 12,116 | 1.011× [0.964, 1.044] | 11,986 |
| INSERT batch · P99 | ms | 12,809 → 12,628 | 0.975× [0.923, 1.003] | 12,742 → 12,926 | 0.999× [0.994, 1.029] | 12,074 |
| INSERT batch · minimo dei campioni | ms | 8,797 → 8,783 | 1.014× [0.981, 1.035] | 8,042 → 8,465 | 1.053× [1.045, 1.075] | 9,824 |
| INSERT batch · massimo dei campioni | ms | 13,059 → 17,444 | 1.220× [1.004, 1.474] | 13,078 → 13,821 | 1.042× [0.841, 1.124] | 12,596 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,637 → 10,564 | 1.020× [0.977, 1.025] | 10,458 → 10,461 | 0.990× [0.961, 1.027] | 11,844 |
| INSERT batch, commit e checkpoint · P95 | ms | 11,921 → 11,732 | 0.983× [0.951, 1.020] | 11,731 → 11,852 | 1.008× [0.977, 1.038] | 11,957 |
| INSERT batch, commit e checkpoint · P99 | ms | 12,475 → 12,216 | 0.978× [0.941, 0.987] | 12,443 → 12,640 | 1.004× [0.994, 1.018] | 12,012 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 8,553 → 8,485 | 1.016× [0.965, 1.041] | 7,716 → 8,125 | 1.053× [1.046, 1.068] | 9,767 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,772 → 17,156 | 1.242× [0.983, 1.477] | 12,789 → 13,459 | 1.039× [0.832, 1.129] | 12,530 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | µs | 259,938 → 258,021 | 0.997× [0.717, 1.063] | 275,208 → 280,770 | 1.000× [0.976, 1.096] | 58,771 |
| INSERT batch, esecuzione · P95 | µs | 545,917 → 549,416 | 1.008× [0.914, 1.321] | 552,833 → 425,542 | 0.770× [0.633, 1.604] | 69,375 |
| INSERT batch, esecuzione · P99 | µs | 562,083 → 567,833 | 0.995× [0.881, 1.020] | 568,167 → 566,541 | 0.995× [0.982, 1.019] | 73,917 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 205,458 → 203,584 | 0.991× [0.982, 1.003] | 205,125 → 203,959 | 0.997× [0.988, 0.997] | 20,542 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 562,875 → 575 | 1.030× [0.876, 1.046] | 575,625 → 577,875 | 1.003× [0.998, 1.050] | 74,250 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 13,851 → 13,618 | 0.989× [0.976, 1.002] | 13,616 → 13,971 | 1.021× [1.011, 1.026] | 11,011 |
| UPDATE batch · P95 | ms | 16,578 → 16,245 | 0.991× [0.980, 1.046] | 16,817 → 16,488 | 1.015× [0.949, 1.025] | 11,968 |
| UPDATE batch · P99 | ms | 17,359 → 17,255 | 1.003× [0.990, 1.025] | 19,330 → 17,278 | 0.939× [0.871, 1.037] | 12,023 |
| UPDATE batch · minimo dei campioni | ms | 11,874 → 11,782 | 1.004× [0.969, 1.022] | 11,892 → 11,702 | 0.980× [0.973, 1.002] | 10,814 |
| UPDATE batch · massimo dei campioni | ms | 17,921 → 18,686 | 1.043× [1.016, 1.073] | 19,640 → 18,224 | 0.928× [0.842, 0.941] | 12,109 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,571 → 12,254 | 0.983× [0.975, 1.012] | 12,344 → 12,429 | 1.007× [0.994, 1.028] | 10,976 |
| UPDATE batch, commit e checkpoint · P95 | ms | 14,247 → 14,024 | 0.985× [0.972, 1.050] | 14,484 → 14,336 | 1.029× [0.952, 1.033] | 11,933 |
| UPDATE batch, commit e checkpoint · P99 | ms | 15,015 → 14,958 | 1.002× [0.991, 1.029] | 18,166 → 14,961 | 0.871× [0.810, 1.043] | 11,994 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 10,903 → 10,847 | 1.003× [0.965, 1.023] | 10,939 → 10,656 | 0.983× [0.953, 0.988] | 10,768 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 15,571 → 16,349 | 1.050× [1.019, 1.082] | 18,459 → 17,158 | 0.930× [0.823, 0.938] | 12,079 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,246 → 1,239 | 1.017× [0.763, 1.042] | 1,246 → 1,245 | 0.999× [0.995, 1.104] | 0,033 |
| UPDATE batch, esecuzione · P95 | ms | 2,343 → 2,336 | 0.994× [0.981, 0.997] | 2,348 → 2,338 | 0.993× [0.991, 1.008] | 0,041 |
| UPDATE batch, esecuzione · P99 | ms | 2,351 → 2,352 | 0.996× [0.972, 1.000] | 2,353 → 2,360 | 1.010× [0.993, 1.012] | 0,047 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 893,791 → 897,375 | 1.001× [0.991, 1.004] | 897,791 → 894,166 | 0.994× [0.992, 0.998] | 10,250 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,351 → 2,364 | 0.999× [0.979, 1.005] | 2,364 → 2,383 | 1.002× [0.995, 1.017] | 0,060 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 10,863 → 10,808 | 0.995× [0.933, 1.078] | 10,781 → 10,855 | 1.007× [0.939, 1.085] | 11,924 |
| DELETE singolo · P95 | ms | 11,875 → 11,961 | 0.999× [0.864, 1.014] | 11,842 → 11,948 | 1.011× [0.997, 1.015] | 12,058 |
| DELETE singolo · P99 | ms | 12,752 → 12,801 | 0.932× [0.870, 1.073] | 12,869 → 15,020 | 1.167× [0.983, 1.489] | 14,994 |
| DELETE singolo · minimo dei campioni | ms | 8,833 → 8,857 | 1.000× [0.891, 1.285] | 8,864 → 8,850 | 0.998× [0.895, 1.278] | 10,908 |
| DELETE singolo · massimo dei campioni | ms | 12,815 → 12,806 | 0.995× [0.868, 1.072] | 14,001 → 17,824 | 1.273× [0.902, 1.446] | 18,945 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,825 → 10,769 | 0.994× [0.934, 1.080] | 10,742 → 10,795 | 1.005× [0.939, 1.084] | 11,911 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,835 → 11,935 | 0.997× [0.867, 1.013] | 11,788 → 11,875 | 1.013× [0.994, 1.015] | 12,051 |
| DELETE singolo, commit e checkpoint · P99 | ms | 12,693 → 12,741 | 0.933× [0.871, 1.073] | 12,703 → 14,853 | 1.159× [1.069, 1.489] | 14,979 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,806 → 8,821 | 0.999× [0.889, 1.287] | 8,831 → 8,821 | 0.999× [0.894, 1.279] | 10,892 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 12,757 → 12,747 | 0.994× [0.869, 1.071] | 12,821 → 17,793 | 1.388× [0.904, 1.563] | 18,930 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | µs | 31,729 → 33,646 | 1.060× [0.487, 1.137] | 32,188 → 35,062 | 1.054× [1.033, 1.089] | 11,312 |
| DELETE singolo, esecuzione · P95 | µs | 60,833 → 61,583 | 1.001× [0.683, 1.031] | 64,875 → 67,875 | 1.046× [1.039, 1.057] | 13,917 |
| DELETE singolo, esecuzione · P99 | µs | 63,583 → 64,625 | 0.970× [0.693, 1.053] | 73,750 → 76,750 | 1.046× [1.028, 1.131] | 15,292 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 21,833 → 21,791 | 0.979× [0.946, 1.029] | 21,666 → 21,625 | 0.998× [0.983, 1.002] | 3,458 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,073 → 0,068 | 0.927× [0.648, 1.233] | 1,242 → 1,322 | 0.902× [0.760, 1.429] | 0,018 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 10,544 → 10,855 | 1.002× [0.990, 1.032] | 10,506 → 10,788 | 0.994× [0.970, 1.037] | 11,748 |
| INSERT singolo · P95 | ms | 12,087 → 12,215 | 0.961× [0.959, 1.027] | 11,865 → 12,112 | 0.992× [0.975, 1.053] | 12,012 |
| INSERT singolo · P99 | ms | 12,926 → 12,605 | 0.974× [0.933, 0.992] | 12,610 → 12,716 | 1.014× [1.007, 1.039] | 13,730 |
| INSERT singolo · minimo dei campioni | ms | 8,681 → 8,707 | 1.003× [1.002, 1.009] | 8,727 → 8,839 | 1.013× [0.984, 1.039] | 10,818 |
| INSERT singolo · massimo dei campioni | ms | 14,268 → 13,267 | 0.957× [0.738, 1.029] | 13,252 → 18,656 | 1.408× [1.089, 1.473] | 17,975 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,497 → 10,782 | 1.008× [0.988, 1.030] | 10,442 → 10,693 | 0.993× [0.967, 1.035] | 11,732 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,036 → 12,182 | 0.964× [0.960, 1.032] | 11,781 → 12,062 | 0.991× [0.978, 1.055] | 12,003 |
| INSERT singolo, commit e checkpoint · P99 | ms | 12,868 → 12,552 | 0.975× [0.937, 0.992] | 12,526 → 12,648 | 1.010× [1.010, 1.038] | 13,711 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,640 → 8,667 | 1.003× [1.003, 1.009] | 8,667 → 8,791 | 1.014× [0.984, 1.033] | 10,802 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 14,097 → 13,138 | 0.966× [0.733, 1.025] | 13,096 → 18,534 | 1.415× [1.085, 1.481] | 17,960 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | µs | 50,208 → 51,020 | 1.000× [0.465, 1.073] | 48,500 → 51,292 | 1.058× [0.984, 1.122] | 13,500 |
| INSERT singolo, esecuzione · P95 | µs | 94,375 → 92,750 | 0.953× [0.584, 1.071] | 91,750 → 100,250 | 1.093× [0.967, 1.171] | 18,125 |
| INSERT singolo, esecuzione · P99 | µs | 99,667 → 104,500 | 1.048× [0.806, 1.105] | 110,625 → 120,459 | 1.089× [0.796, 1.355] | 19,667 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 29,500 → 29,375 | 0.989× [0.980, 1.006] | 29,666 → 29,125 | 0.999× [0.956, 1.007] | 4,208 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 105,542 → 127,791 | 1.208× [0.674, 1.373] | 144,792 → 140,750 | 0.919× [0.775, 1.517] | 21,125 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 11,036 → 10,926 | 0.992× [0.990, 0.994] | 10,668 → 10,903 | 1.022× [0.996, 1.036] | 11,063 |
| UPDATE singolo · P95 | ms | 12,026 → 12,026 | 0.971× [0.965, 1.000] | 11,864 → 12,361 | 1.052× [1.004, 1.059] | 12,050 |
| UPDATE singolo · P99 | ms | 13,376 → 12,827 | 0.906× [0.859, 1.107] | 12,410 → 13,756 | 1.108× [1.063, 1.172] | 14,934 |
| UPDATE singolo · minimo dei campioni | ms | 9,632 → 9,612 | 0.982× [0.953, 1.102] | 9,584 → 9,611 | 1.003× [1.000, 1.006] | 10,154 |
| UPDATE singolo · massimo dei campioni | ms | 19,273 → 12,904 | 0.746× [0.325, 0.964] | 12,756 → 18,491 | 1.424× [1.090, 1.450] | 17,730 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,969 → 10,845 | 0.990× [0.989, 0.995] | 10,558 → 10,823 | 1.025× [0.996, 1.032] | 11,049 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 11,972 → 11,953 | 0.971× [0.970, 0.998] | 11,783 → 12,290 | 1.053× [1.011, 1.058] | 12,042 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 13,237 → 12,627 | 0.905× [0.851, 1.109] | 12,354 → 13,598 | 1.101× [1.058, 1.172] | 14,916 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,559 → 9,552 | 0.985× [0.953, 1.100] | 9,519 → 9,548 | 1.003× [1.001, 1.008] | 10,138 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 19,202 → 12,773 | 0.741× [0.325, 0.962] | 12,703 → 18,413 | 1.436× [1.085, 1.450] | 17,709 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | µs | 75,646 → 76,562 | 0.988× [0.553, 1.056] | 75,458 → 78,250 | 1.037× [0.995, 1.066] | 16,417 |
| UPDATE singolo, esecuzione · P95 | µs | 140,875 → 147,709 | 1.049× [0.777, 1.202] | 146,625 → 155,250 | 1.059× [0.971, 1.358] | 25,291 |
| UPDATE singolo, esecuzione · P99 | µs | 157,959 → 150,125 | 0.950× [0.734, 0.975] | 152,792 → 175,959 | 1.152× [0.997, 1.294] | 29,125 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 53,167 → 52,166 | 0.978× [0.934, 1.002] | 52,125 → 52,750 | 1.018× [0.973, 1.034] | 5,583 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 162,708 → 154,417 | 0.949× [0.913, 0.973] | 180,542 → 177,792 | 0.985× [0.841, 1.317] | 39,500 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,391 → 80,516 | 0.996× [0.995, 1.007] | 80,688 → 80,812 | 1.000× [0.997, 1.006] | 0,020 |
| File principale | MiB | 66,125 → 66,125 | 1.000× [1.000, 1.000] | 66,422 → 66,422 | 1.000× [1.000, 1.000] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,431 → 1,431 | 1.000× [1.000, 1.000] | 1,427 → 1,427 | 1.000× [1.000, 1.000] | 600,800 |
| Potenza media attribuita | W | 0,0664 → 0,0619 | 0.918× [0.898, 1.223] | 0,0662 → 0,0630 | 1.017× [0.896, 1.019] | 0,0061 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 8.232 → 8.225 | 0.995× [0.991, 1.026] | 8.077 → 8.049 | 0.997× [0.997, 1.003] | 7.952 |
| CPU di sistema | ms | 620,940 → 645,007 | 1.039× [0.693, 1.060] | 634,464 → 671,750 | 1.059× [1.034, 1.091] | 313,388 |
| CPU totale | s | 1,452 → 1,493 | 1.029× [0.782, 1.052] | 1,465 → 1,518 | 1.028× [1.013, 1.071] | 0,357 |
| CPU utente | ms | 830,800 → 846,209 | 1.021× [0.868, 1.047] | 826,971 → 846,407 | 1.005× [0.996, 1.057] | 44,009 |
| Occupazione CPU del processo | % | 19,66 → 19,96 | 1.016× [0.811, 1.061] | 19,52 → 20,27 | 1.022× [1.011, 1.039] | 5,08 |
| RSS corrente a fine telemetria | MiB | 10,062 → 10,156 | 1.011× [1.009, 1.012] | 10,297 → 10,344 | 1.014× [1.002, 1.014] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 94,602 → 94,602 | 1.000× [1.000, 1.000] | 94,770 → 94,770 | 1.000× [1.000, 1.000] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 12,633 → 12,646 | 1.008× [0.987, 1.038] | 12,842 → 12,642 | 0.984× [0.969, 1.009] | 1,685 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 490,400 → 459,910 | 0.929× [0.891, 1.178] | 488,349 → 469,698 | 1.007× [0.924, 1.036] | 42,973 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 132 → 136 | 1.038× [1.000, 1.054] | 134 → 132 | 1.048× [0.950, 1.052] | 34 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,062 → 10,156 | 1.011× [1.009, 1.012] | 10,297 → 10,344 | 1.014× [1.002, 1.014] | 7,172 |
| Intervallo wall della telemetria | s | 7,488 → 7,481 | 0.992× [0.964, 1.013] | 7,380 → 7,496 | 1.016× [0.991, 1.032] | 6,965 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 84,75 → 85,75 | 1.032× [1.012, 1.048] | 81,55 → 80,68 | 1.001× [0.922, 1.008] | 84,04 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.227,51 → 1.361,86 | 1.006× [0.935, 1.189] | 1.247,79 → 1.280,98 | 1.034× [0.965, 1.039] | 45.875,87 |
| DELETE batch · frequenza di servizio | op/s | 79,38 → 80,67 | 1.041× [1.011, 1.041] | 76,83 → 75,34 | 0.999× [0.928, 1.010] | 83,89 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 99,31 → 99,68 | 1.015× [0.974, 1.038] | 94,92 → 96,96 | 1.000× [0.971, 1.031] | 85,07 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.751,61 → 3.726,53 | 0.993× [0.959, 1.109] | 3.675,06 → 3.777,09 | 1.007× [0.970, 1.055] | 16.453,57 |
| INSERT batch · frequenza di servizio | op/s | 96,74 → 97,35 | 1.015× [0.977, 1.036] | 92,53 → 94,53 | 1.001× [0.971, 1.030] | 84,64 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 80,56 → 83,04 | 1.024× [1.018, 1.031] | 80,13 → 80,68 | 1.014× [0.947, 1.052] | 85,20 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 827,48 → 790,57 | 0.962× [0.955, 1.011] | 790,18 → 771,80 | 0.973× [0.951, 1.116] | 28.088,27 |
| UPDATE batch · frequenza di servizio | op/s | 73,12 → 74,87 | 1.017× [1.017, 1.024] | 72,93 → 73,27 | 1.008× [0.949, 1.057] | 84,93 |
| Consolidamento | ms | 0 → 0 | — | 17,908 → 17,063 | 1.006× [0.953, 1.134] | 0 |
| Commit in preparazione | ms | 14,626 → 16,248 | 1.107× [1.005, 1.163] | 15,819 → 15,617 | 0.982× [0.957, 1.022] | 9,182 |
| Caricamento in preparazione | ms | 3,756 → 3,667 | 0.976× [0.929, 1.135] | 3,856 → 4,153 | 1.086× [0.902, 1.130] | 4,795 |
| Preparazione | ms | 40,224 → 40,196 | 1.006× [0.999, 1.011] | 58,711 → 61,351 | 1.040× [0.985, 1.045] | 23,603 |
| Apertura e schema in preparazione | ms | 21,842 → 20,799 | 0.928× [0.915, 1.000] | 20,851 → 23,069 | 1.016× [1.001, 1.134] | 9,524 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 94,81 → 98,77 | 1.004× [0.984, 1.061] | 89,33 → 93,23 | 1.044× [0.947, 1.054] | 84,57 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 28.075,10 → 26.385,19 | 0.955× [0.871, 1.032] | 2.896,14 → 2.839,60 | 0.959× [0.899, 1.110] | 82.121,36 |
| DELETE singolo · frequenza di servizio | op/s | 94,47 → 98,40 | 1.004× [0.984, 1.061] | 86,63 → 90,58 | 1.046× [0.946, 1.051] | 84,48 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 97,96 → 100,54 | 1.017× [1.015, 1.036] | 96,04 → 94,61 | 0.985× [0.945, 1.033] | 82,78 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 19.814,28 → 20.696,76 | 0.918× [0.914, 1.101] | 20.895,02 → 19.786,48 | 1.026× [0.947, 1.198] | 69.970,93 |
| INSERT singolo · frequenza di servizio | op/s | 97,53 → 100,06 | 1.017× [1.015, 1.035] | 95,61 → 94,21 | 0.985× [0.945, 1.034] | 82,67 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 92,18 → 95,01 | 1.044× [1.021, 1.062] | 90,55 → 92,29 | 1.019× [1.017, 1.025] | 85,05 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 12.444,58 → 12.894,20 | 1.012× [0.994, 1.036] | 11.831,12 → 13.250,89 | 1.128× [1.050, 1.190] | 44.473,40 |
| UPDATE singolo · frequenza di servizio | op/s | 91,49 → 94,31 | 1.043× [1.021, 1.061] | 89,91 → 91,65 | 1.019× [1.018, 1.026] | 84,88 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 12,329 → 12,330 | 0.972× [0.967, 1.000] | 12,787 → 13,198 | 1.024× [1.012, 1.087] | 11,946 |
| DELETE batch · P95 | ms | 14,654 → 13,784 | 0.941× [0.941, 0.996] | 14,845 → 15,022 | 1.010× [0.997, 1.086] | 12,066 |
| DELETE batch · minimo dei campioni | ms | 10,830 → 10,766 | 0.951× [0.917, 1.024] | 11,022 → 11,604 | 1.017× [1.013, 1.085] | 10,013 |
| DELETE batch · massimo dei campioni | ms | 14,843 → 14,414 | 0.952× [0.947, 0.971] | 15,364 → 16,554 | 1.058× [0.972, 1.123] | 14,881 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 11,739 → 11,714 | 0.967× [0.957, 0.998] | 12,084 → 12,473 | 1.030× [1.007, 1.075] | 11,921 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,165 → 13,002 | 0.989× [0.957, 0.990] | 13,760 → 14,297 | 1.020× [1.005, 1.096] | 12,053 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,141 → 10,091 | 0.945× [0.919, 1.039] | 10,415 → 10,735 | 1.020× [0.999, 1.084] | 9,997 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 13,317 → 13,189 | 0.978× [0.946, 0.998] | 14,045 → 15,182 | 1.063× [1.009, 1.185] | 14,866 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | µs | 718,229 → 683,666 | 0.952× [0.949, 1.004] | 742,271 → 688,896 | 0.928× [0.902, 1.036] | 21,334 |
| DELETE batch, esecuzione · P95 | ms | 1,472 → 0,873 | 0.975× [0.577, 1.033] | 1,495 → 1,478 | 1.019× [0.736, 1.634] | 0,027 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 585,416 → 590,375 | 1.008× [0.996, 1.015] | 581,083 → 583,125 | 0.999× [0.985, 1.007] | 10,834 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,525 → 1,544 | 1.021× [0.952, 1.047] | 1,534 → 1,522 | 0.989× [0.951, 1.027] | 0,030 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 10,395 → 10,245 | 0.986× [0.968, 1.019] | 10,852 → 10,487 | 0.960× [0.956, 1.036] | 11,935 |
| INSERT batch · P95 | ms | 11,610 → 11,734 | 0.990× [0.910, 1.040] | 12,140 → 11,899 | 0.991× [0.969, 0.995] | 11,992 |
| INSERT batch · minimo dei campioni | ms | 8,919 → 9,024 | 1.012× [1.008, 1.027] | 8,877 → 9,104 | 1.028× [0.993, 1.084] | 10,901 |
| INSERT batch · massimo dei campioni | ms | 11,695 → 11,919 | 0.982× [0.918, 1.039] | 12,661 → 12,126 | 0.994× [0.944, 1.007] | 13,642 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,121 → 10,027 | 0.991× [0.962, 1.024] | 10,533 → 10,156 | 0.964× [0.948, 1.036] | 11,871 |
| INSERT batch, commit e checkpoint · P95 | ms | 11,273 → 11,393 | 0.984× [0.902, 1.050] | 11,848 → 11,598 | 0.988× [0.962, 0.999] | 11,928 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 8,661 → 8,789 | 1.015× [1.003, 1.029] | 8,630 → 8,846 | 1.029× [0.998, 1.080] | 10,835 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 11,410 → 11,673 | 0.972× [0.916, 1.045] | 12,108 → 11,871 | 0.997× [0.962, 1.010] | 13,580 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | µs | 245,479 → 255,333 | 1.006× [0.960, 1.150] | 262,458 → 249,208 | 0.950× [0.910, 1.029] | 60,084 |
| INSERT batch, esecuzione · P95 | µs | 335,500 → 303,208 | 0.909× [0.847, 1.068] | 343,375 → 323 | 0.850× [0.846, 1.664] | 72,958 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 211,750 → 207,375 | 0.986× [0.978, 1.012] | 206,500 → 205,250 | 1.008× [0.962, 1.018] | 29,625 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 405,583 → 359,416 | 1.032× [0.558, 1.061] | 392,083 → 556,042 | 1.007× [0.849, 1.603] | 76,375 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 13,402 → 12,883 | 0.970× [0.958, 1.000] | 13,477 → 13,432 | 0.991× [0.944, 1.063] | 11,937 |
| UPDATE batch · P95 | ms | 15,425 → 14,326 | 0.959× [0.929, 0.959] | 15,485 → 16,101 | 1.003× [0.962, 1.077] | 12,013 |
| UPDATE batch · minimo dei campioni | ms | 12,002 → 12,411 | 1.047× [1.003, 1.080] | 12,368 → 12,355 | 0.969× [0.914, 1.028] | 10,892 |
| UPDATE batch · massimo dei campioni | ms | 16,123 → 15,256 | 1.006× [0.930, 1.017] | 16,217 → 16,258 | 0.998× [0.953, 1.113] | 15,883 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,345 → 11,866 | 0.967× [0.961, 0.974] | 12,546 → 12,267 | 0.964× [0.950, 1.075] | 11,890 |
| UPDATE batch, commit e checkpoint · P95 | ms | 13,737 → 12,954 | 0.940× [0.929, 0.963] | 13,872 → 13,791 | 0.981× [0.937, 1.094] | 11,981 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 11,085 → 11,248 | 1.037× [0.985, 1.092] | 11,125 → 11,108 | 0.949× [0.946, 1.017] | 10,851 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 13,804 → 13,075 | 0.946× [0.923, 1.008] | 14,576 → 13,927 | 0.952× [0.931, 1.132] | 15,815 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 1,070 → 1,157 | 1.078× [1.041, 1.081] | 1,161 → 1,100 | 0.951× [0.947, 0.993] | 0,033 |
| UPDATE batch, esecuzione · P95 | ms | 1,797 → 2,304 | 1.000× [1.000, 1.282] | 2,311 → 2,309 | 0.999× [0.987, 1.125] | 0,047 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 905,208 → 891,917 | 0.985× [0.977, 1.006] | 894,958 → 895,833 | 0.998× [0.996, 1.004] | 25,167 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,318 → 2,322 | 1.001× [0.999, 1.022] | 2,344 → 2,330 | 0.989× [0.985, 1.001] | 0,059 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 10,405 → 9,969 | 0.954× [0.923, 1.008] | 10,889 → 10,842 | 0.995× [0.989, 1.091] | 11,954 |
| DELETE singolo · P95 | ms | 11,810 → 10,969 | 1.001× [0.919, 1.002] | 16,736 → 11,926 | 0.713× [0.705, 0.926] | 12,040 |
| DELETE singolo · minimo dei campioni | ms | 8,896 → 8,916 | 1.001× [1.000, 1.008] | 8,851 → 8,989 | 1.107× [1.014, 1.277] | 10,946 |
| DELETE singolo · massimo dei campioni | ms | 11,910 → 11,736 | 0.985× [0.689, 1.426] | 21,232 → 21,016 | 0.990× [0.959, 1.055] | 12,262 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,360 → 9,937 | 0.956× [0.923, 1.005] | 10,860 → 10,811 | 0.994× [0.989, 1.091] | 11,941 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,750 → 10,944 | 1.003× [0.921, 1.004] | 14,958 → 11,868 | 0.791× [0.737, 0.926] | 12,026 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,859 → 8,888 | 1.002× [1.001, 1.009] | 8,802 → 8,956 | 1.108× [1.013, 1.278] | 10,930 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 11,880 → 11,660 | 0.981× [0.688, 1.426] | 16,645 → 14,736 | 0.915× [0.885, 1.034] | 12,249 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | µs | 31,021 → 30,667 | 1.012× [0.989, 1.015] | 31,292 → 30,771 | 0.976× [0.758, 1.238] | 11,500 |
| DELETE singolo, esecuzione · P95 | µs | 58,708 → 64,334 | 1.092× [0.995, 1.107] | 59,667 → 61,125 | 1.010× [0.729, 1.040] | 16,875 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 21,916 → 22,417 | 1.023× [0.952, 1.038] | 21,667 → 22,542 | 1.025× [1.002, 1.040] | 5,708 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,059 → 0,072 | 1.122× [0.998, 1.290] | 6,042 → 6,311 | 1.081× [0.899, 1.106] | 0,018 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 10,256 → 10,024 | 0.977× [0.956, 0.990] | 10,169 → 10,559 | 1.047× [0.913, 1.068] | 11,962 |
| INSERT singolo · P95 | ms | 11,074 → 10,991 | 0.993× [0.959, 1.017] | 12,262 → 11,764 | 0.972× [0.885, 1.053] | 11,997 |
| INSERT singolo · minimo dei campioni | ms | 8,871 → 8,976 | 1.021× [0.979, 1.149] | 8,805 → 8,900 | 1.042× [1.011, 1.277] | 9,998 |
| INSERT singolo · massimo dei campioni | ms | 11,286 → 11,170 | 1.008× [0.942, 1.054] | 12,306 → 12,259 | 0.998× [0.984, 1.414] | 15,964 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,223 → 9,981 | 0.976× [0.959, 0.990] | 10,127 → 10,482 | 1.047× [0.912, 1.065] | 11,946 |
| INSERT singolo, commit e checkpoint · P95 | ms | 11,033 → 10,946 | 0.992× [0.956, 1.009] | 12,229 → 11,656 | 0.971× [0.883, 1.046] | 11,981 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,824 → 8,931 | 1.022× [0.979, 1.150] | 8,753 → 8,851 | 1.049× [1.011, 1.278] | 9,982 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 11,241 → 11,135 | 1.008× [0.938, 1.054] | 12,258 → 12,220 | 0.997× [0.988, 1.422] | 15,940 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | µs | 46,208 → 44,604 | 0.965× [0.893, 1.042] | 44,646 → 43,854 | 0.934× [0.778, 1.040] | 14,166 |
| INSERT singolo, esecuzione · P95 | µs | 74,500 → 87,125 | 1.370× [0.825, 1.570] | 85,750 → 90,417 | 1.054× [0.820, 1.510] | 18,625 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 30,583 → 30,666 | 1.019× [0.974, 1.097] | 29,041 → 29,166 | 1.001× [0.973, 1.049] | 6,833 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 86,792 → 108,625 | 1.369× [0.989, 1.589] | 88,792 → 92,792 | 0.944× [0.726, 1.245] | 21,833 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 10,865 → 10,517 | 0.953× [0.941, 0.968] | 10,782 → 10,820 | 0.995× [0.979, 1.012] | 11,966 |
| UPDATE singolo · P95 | ms | 11,645 → 11,493 | 0.973× [0.916, 1.000] | 12,494 → 11,784 | 0.939× [0.924, 0.984] | 12,025 |
| UPDATE singolo · minimo dei campioni | ms | 9,661 → 9,772 | 1.002× [0.971, 1.055] | 10,018 → 9,873 | 0.966× [0.898, 0.999] | 10,893 |
| UPDATE singolo · massimo dei campioni | ms | 12,036 → 11,725 | 0.963× [0.933, 0.984] | 12,522 → 12,375 | 0.992× [0.688, 0.995] | 12,860 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,776 → 10,447 | 0.955× [0.940, 0.970] | 10,701 → 10,740 | 0.992× [0.978, 1.015] | 11,940 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 11,566 → 11,437 | 0.972× [0.920, 1.000] | 12,439 → 11,709 | 0.940× [0.923, 0.983] | 11,984 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,582 → 9,696 | 0.998× [0.978, 1.055] | 9,939 → 9,802 | 0.969× [0.895, 0.999] | 10,871 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 11,964 → 11,600 | 0.962× [0.933, 0.984] | 12,463 → 12,317 | 0.991× [0.686, 1.002] | 12,839 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | µs | 75,417 → 72,833 | 0.982× [0.966, 0.987] | 77,271 → 72,166 | 0.907× [0.799, 0.993] | 20,374 |
| UPDATE singolo, esecuzione · P95 | µs | 105 → 115,250 | 0.974× [0.849, 1.098] | 147,916 → 95,166 | 0.643× [0.602, 0.697] | 47,584 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 54,458 → 54,875 | 0.979× [0.970, 1.045] | 53,917 → 54,333 | 1.008× [0.977, 1.050] | 10,959 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 145,208 → 124,125 | 0.855× [0.809, 1.034] | 155,958 → 153,750 | 0.957× [0.913, 1.013] | 49,666 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 14,312 → 14,438 | 1.015× [0.947, 1.023] | 16,344 → 16,609 | 1.016× [1.008, 1.042] | 0,133 |
| File principale | MiB | 14,141 → 14,141 | 1.000× [1.000, 1.000] | 15,859 → 15,859 | 1.000× [1.000, 1.000] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,345 → 1,345 | 1.000× [1.000, 1.000] | 1,332 → 1,332 | 1.000× [1.000, 1.000] | 26,088 |
| Potenza media attribuita | W | 0,1123 → 0,1209 | 1.077× [0.938, 1.077] | 0,1160 → 0,1183 | 0.989× [0.930, 1.155] | 0,0056 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.601 → 1.605 | 1.006× [0.974, 1.006] | 1.609 → 1.603 | 0.998× [0.987, 0.999] | 1.539 |
| CPU di sistema | ms | 98,754 → 95,933 | 0.975× [0.971, 1.076] | 108,593 → 100,624 | 0.912× [0.815, 1.015] | 66,216 |
| CPU totale | ms | 349,621 → 341,303 | 0.976× [0.974, 1.028] | 381,669 → 357,641 | 0.934× [0.934, 1.006] | 79,705 |
| CPU utente | ms | 250,867 → 245,370 | 0.978× [0.973, 1.008] | 263,736 → 257,400 | 0.990× [0.943, 1.002] | 13,489 |
| Occupazione CPU del processo | % | 22,93 → 23,07 | 1.006× [0.993, 1.046] | 23,83 → 22,83 | 0.960× [0.958, 0.968] | 5,57 |
| RSS corrente a fine telemetria | MiB | 12,188 → 12,312 | 1.010× [0.994, 1.012] | 12,469 → 12,562 | 1.013× [0.991, 1.014] | 8,703 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 19,023 → 19,023 | 1.000× [1.000, 1.000] | 21,125 → 21,125 | 1.000× [1.000, 1.000] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 12,472 → 12,715 | 1.019× [1.017, 1.031] | 13,195 → 13,384 | 1.026× [0.962, 1.027] | 2,420 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 171,203 → 178,854 | 1.045× [0.922, 1.056] | 188,480 → 184,637 | 0.967× [0.963, 1.127] | 7,751 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 185 → 188 | 1.016× [0.935, 1.044] | 190 → 190 | 1.021× [0.921, 1.033] | 124 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 12,188 → 12,312 | 1.010× [0.994, 1.012] | 12,469 → 12,562 | 1.013× [0.991, 1.014] | 8,703 |
| Intervallo wall della telemetria | s | 1,525 → 1,496 | 0.981× [0.970, 0.983] | 1,601 → 1,578 | 0.975× [0.973, 1.039] | 1,432 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 86,42 → 86,42 | 0.960× [0.940, 1.073] | 86,94 → 81,87 | 0.828× [0.774, 1.014] | 97,03 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.630,95 → 1.640,91 | 1.008× [1.006, 1.008] | 1.636,29 → 1.638,00 | 0.998× [0.994, 1.009] | 95.489,70 |
| DELETE batch · frequenza di servizio | op/s | 82,08 → 82,09 | 0.963× [0.943, 1.070] | 82,55 → 77,97 | 0.837× [0.783, 1.013] | 96,92 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 96,57 → 90,80 | 0.949× [0.921, 0.992] | 93,65 → 93,06 | 0.994× [0.905, 1.076] | 102,48 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 4.497,76 → 4.475,38 | 0.996× [0.982, 0.999] | 4.426,95 → 4.425,05 | 1.001× [0.996, 1.012] | 25.559,11 |
| INSERT batch · frequenza di servizio | op/s | 94,53 → 89,00 | 0.950× [0.922, 0.992] | 91,70 → 91,13 | 0.994× [0.907, 1.075] | 101,99 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 83,59 → 82,48 | 0.991× [0.978, 1.037] | 89,85 → 85,50 | 0.902× [0.884, 0.993] | 97,66 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.083,37 → 1.080,11 | 0.997× [0.993, 1.003] | 1.076,09 → 1.072,71 | 0.997× [0.995, 1.013] | 46.843,53 |
| UPDATE batch · frequenza di servizio | op/s | 77,59 → 76,63 | 0.991× [0.979, 1.035] | 82,92 → 79,24 | 0.909× [0.892, 0.995] | 97,30 |
| Consolidamento | ms | 0 → 0 | — | 64,575 → 71,932 | 1.115× [1.049, 1.157] | 0 |
| Commit in preparazione | ms | 49,776 → 50,133 | 0.990× [0.956, 1.012] | 45,673 → 50,305 | 1.101× [1.061, 1.148] | 13,268 |
| Caricamento in preparazione | ms | 21,272 → 21,432 | 1.014× [0.991, 1.019] | 20,555 → 21,442 | 1.043× [1.028, 1.049] | 48,627 |
| Preparazione | ms | 90,941 → 91,578 | 0.997× [0.953, 1.008] | 149,356 → 163,516 | 1.106× [1.057, 1.110] | 71,634 |
| Apertura e schema in preparazione | ms | 20,330 → 20,077 | 0.992× [0.910, 0.993] | 19,487 → 21,158 | 1.089× [1.010, 1.100] | 9,620 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 98,06 → 97,67 | 1.001× [0.938, 1.028] | 45,42 → 41,73 | 0.919× [0.875, 0.985] | 83,46 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 38.257,01 → 36.772,37 | 0.920× [0.904, 0.997] | 66,50 → 69,32 | 1.021× [1.004, 1.052] | 109.421,16 |
| DELETE singolo · frequenza di servizio | op/s | 97,82 → 97,41 | 1.001× [0.938, 1.028] | 26,88 → 26,05 | 0.969× [0.925, 0.999] | 83,40 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 97,30 → 98,40 | 1.011× [0.962, 1.130] | 92,19 → 92,85 | 1.007× [0.800, 1.185] | 85,88 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 26.344,68 → 26.451,06 | 1.022× [1.004, 1.023] | 23.460,41 → 26.335,19 | 1.154× [0.944, 1.201] | 162.884,14 |
| INSERT singolo · frequenza di servizio | op/s | 96,94 → 98,04 | 1.011× [0.962, 1.129] | 91,88 → 92,52 | 1.007× [0.801, 1.185] | 85,83 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 89,96 → 91,71 | 1.019× [0.850, 1.019] | 87,33 → 89,42 | 1.090× [0.872, 1.130] | 86,37 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 10.922,28 → 11.114,53 | 1.018× [0.987, 1.196] | 11.036,19 → 9.608,95 | 0.871× [0.846, 1.193] | 97.030,86 |
| UPDATE singolo · frequenza di servizio | op/s | 89,20 → 90,91 | 1.019× [0.852, 1.019] | 86,65 → 88,60 | 1.088× [0.872, 1.131] | 86,28 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 11,950 → 11,975 | 1.016× [0.940, 1.019] | 12,721 → 12,862 | 1.078× [0.999, 1.099] | 11,976 |
| DELETE batch · minimo dei campioni | ms | 11,848 → 11,835 | 1.010× [0.999, 1.083] | 10,838 → 11,980 | 1.105× [1.016, 1.404] | 6,992 |
| DELETE batch · massimo dei campioni | ms | 12,716 → 12,790 | 1.080× [0.875, 1.087] | 12,783 → 13,666 | 1.141× [0.951, 1.620] | 11,985 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 11,341 → 11,366 | 1.017× [0.937, 1.022] | 12,110 → 12,252 | 1.082× [0.999, 1.105] | 11,967 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 11,228 → 11,226 | 1.011× [1.000, 1.088] | 10,228 → 11,362 | 1.111× [1.017, 1.439] | 6,977 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 12,098 → 12,178 | 1.085× [0.869, 1.093] | 12,170 → 13,051 | 1.147× [0.949, 1.651] | 11,976 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | µs | 609,583 → 609,584 | 0.996× [0.991, 1.000] | 610,875 → 609 | 1.002× [0.997, 1.004] | 9,250 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 609,292 → 608,416 | 0.998× [0.997, 0.999] | 607 → 606,834 | 1.002× [0.999, 1.006] | 7,833 |
| DELETE batch, esecuzione · massimo dei campioni | µs | 619,958 → 610,250 | 0.984× [0.983, 0.986] | 613,125 → 616,166 | 1.005× [0.974, 1.008] | 13,125 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 10,707 → 11,017 | 1.013× [1.012, 1.098] | 10,969 → 10,958 | 0.993× [0.931, 1.068] | 11,957 |
| INSERT batch · minimo dei campioni | ms | 9,931 → 10,794 | 1.078× [1.000, 1.125] | 9,928 → 10,046 | 1.072× [0.854, 1.175] | 5,510 |
| INSERT batch · massimo dei campioni | ms | 11,340 → 11,751 | 1.036× [1.011, 1.070] | 11,817 → 11,841 | 1.002× [0.963, 1.078] | 11,978 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,491 → 10,788 | 1.012× [1.012, 1.099] | 10,740 → 10,733 | 0.994× [0.929, 1.070] | 11,933 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 9,712 → 10,570 | 1.079× [1.000, 1.128] | 9,705 → 9,819 | 1.074× [0.851, 1.182] | 5,430 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 11,109 → 11,530 | 1.038× [1.012, 1.071] | 11,590 → 11,616 | 1.001× [0.962, 1.079] | 11,952 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | µs | 218,916 → 223,916 | 1.014× [0.990, 1.023] | 226,750 → 224,792 | 0.995× [0.984, 1.002] | 24,208 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 215,875 → 219,084 | 1.015× [0.994, 1.037] | 218,583 → 221,209 | 1.021× [0.985, 1.022] | 21,625 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 230,250 → 228,166 | 0.988× [0.987, 1.025] | 230,583 → 230,458 | 0.977× [0.951, 1.044] | 72,583 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 12,812 → 12,890 | 0.990× [0.965, 1.006] | 12,546 → 12,538 | 0.999× [0.939, 1.088] | 10,011 |
| UPDATE batch · minimo dei campioni | ms | 12,680 → 12,236 | 0.994× [0.941, 1.009] | 10,960 → 12,068 | 1.171× [1.003, 1.697] | 8,868 |
| UPDATE batch · massimo dei campioni | ms | 13,725 → 13,880 | 1.011× [0.991, 1.078] | 13,235 → 13,644 | 1.019× [1.012, 1.053] | 11,957 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 11,883 → 11,966 | 0.989× [0.963, 1.007] | 11,584 → 11,629 | 1.004× [0.934, 1.095] | 9,974 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 11,752 → 11,292 | 0.994× [0.936, 1.007] | 10,032 → 11,121 | 1.183× [1.002, 1.812] | 8,805 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 12,795 → 12,949 | 1.012× [0.990, 1.084] | 12,290 → 12,723 | 1.021× [1.014, 1.059] | 11,944 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | µs | 922,084 → 927,042 | 1.002× [0.994, 1.005] | 927,583 → 921,875 | 0.991× [0.989, 0.994] | 16,417 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 919,041 → 921,250 | 1.002× [0.998, 1.004] | 916,417 → 916,208 | 1.000× [0.985, 1.005] | 12,292 |
| UPDATE batch, esecuzione · massimo dei campioni | µs | 928 → 929,208 | 1.001× [0.998, 1.014] | 944,417 → 956,750 | 1.015× [0.984, 1.022] | 36,416 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 9,952 → 9,989 | 0.998× [0.921, 1.089] | 10,798 → 10,911 | 1.006× [0.997, 1.087] | 11,992 |
| DELETE singolo · minimo dei campioni | ms | 9,870 → 9,969 | 1.003× [1.003, 1.021] | 9,976 → 9,995 | 1.005× [0.902, 1.406] | 11,918 |
| DELETE singolo · massimo dei campioni | ms | 10,871 → 10,840 | 0.997× [0.996, 1.087] | 91,273 → 94,170 | 1.039× [1.011, 1.056] | 12,066 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 9,929 → 9,966 | 0.998× [0.922, 1.088] | 10,773 → 10,889 | 1.006× [0.997, 1.088] | 11,988 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 9,838 → 9,941 | 1.002× [1.002, 1.021] | 9,953 → 9,972 | 1.005× [0.902, 1.409] | 11,899 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 10,848 → 10,810 | 0.996× [0.996, 1.088] | 46,212 → 51,087 | 1.113× [1.040, 1.129] | 12,060 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | µs | 25,333 → 28 | 1.105× [0.992, 1.240] | 25,084 → 23,500 | 0.919× [0.907, 0.951] | 4,667 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 23,125 → 23,333 | 1.009× [0.984, 1.067] | 22,958 → 22,167 | 0.966× [0.904, 0.978] | 4,209 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,031 → 0,032 | 1.073× [0.934, 1.194] | 45,057 → 43,235 | 0.979× [0.950, 0.997] | 0,018 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 10,828 → 10,627 | 0.981× [0.864, 1.062] | 10,793 → 10,945 | 1.010× [0.936, 1.054] | 11,907 |
| INSERT singolo · minimo dei campioni | ms | 9,807 → 9,395 | 1.002× [0.866, 1.055] | 9,924 → 9,941 | 1.003× [0.684, 1.860] | 11,052 |
| INSERT singolo · massimo dei campioni | ms | 11,214 → 10,978 | 0.986× [0.923, 1.004] | 11,816 → 11,445 | 0.969× [0.891, 1.133] | 11,970 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,796 → 10,586 | 0.981× [0.865, 1.063] | 10,761 → 10,913 | 1.010× [0.934, 1.056] | 11,902 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,767 → 9,349 | 1.001× [0.865, 1.054] | 9,885 → 9,907 | 1.003× [0.683, 1.869] | 11,043 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 11,165 → 10,946 | 0.987× [0.923, 1.004] | 11,774 → 11,398 | 0.968× [0.894, 1.132] | 11,963 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | µs | 33,375 → 35,250 | 1.070× [0.837, 1.164] | 36,625 → 34,083 | 1.015× [0.792, 1.017] | 5,417 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 32,291 → 32,250 | 0.992× [0.972, 1.031] | 32,209 → 31,125 | 0.939× [0.930, 1.043] | 5,250 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 48,583 → 46,125 | 0.949× [0.819, 1.104] | 51,375 → 46,250 | 0.888× [0.692, 1.109] | 7,541 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 10,898 → 11,272 | 1.011× [0.975, 1.034] | 11,008 → 11,129 | 1.000× [0.948, 1.047] | 11,725 |
| UPDATE singolo · minimo dei campioni | ms | 10,827 → 10,208 | 0.941× [0.922, 0.962] | 10,629 → 10,252 | 0.964× [0.909, 1.363] | 11,040 |
| UPDATE singolo · massimo dei campioni | ms | 11,884 → 11,518 | 1.046× [0.969, 1.499] | 12,985 → 12,482 | 0.858× [0.760, 1.141] | 12,018 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,791 → 11,107 | 1.006× [0.984, 1.029] | 10,953 → 11,074 | 1.000× [0.934, 1.046] | 11,711 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 10,736 → 10,147 | 0.945× [0.912, 0.962] | 10,567 → 10,197 | 0.965× [0.910, 1.364] | 11,028 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 11,820 → 11,457 | 1.047× [0.969, 1.513] | 12,832 → 12,289 | 0.864× [0.759, 1.140] | 12,010 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | µs | 61,167 → 57,375 | 0.938× [0.935, 0.950] | 62,125 → 62,625 | 0.966× [0.904, 1.149] | 8,375 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 57,208 → 56,083 | 1.023× [0.938, 1.058] | 55,292 → 54,458 | 0.988× [0.951, 1.004] | 7,417 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 158,667 → 156,459 | 0.986× [0.759, 1.022] | 160,875 → 193,625 | 1.204× [0.793, 1.334] | 13,917 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 9,766 → 9,766 | 1.000× [1.000, 1.000] | 25,828 → 25,828 | 1.000× [1.000, 1.000] | 1,195 |
| File principale | MiB | 9,766 → 9,766 | 1.000× [1.000, 1.000] | 25,828 → 25,828 | 1.000× [1.000, 1.000] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,317 → 0,317 | 1.000× [1.000, 1.000] | 1,183 → 1,183 | 1.000× [1.000, 1.000] | 0,399 |
| Potenza media attribuita | W | 0,7456 → 0,6988 | 0.920× [0.908, 0.951] | 0,8340 → 0,7867 | 0.954× [0.916, 0.973] | 0,0425 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 236 → 236 | 0.996× [0.967, 1.017] | 290 → 289 | 0.997× [0.983, 1.017] | 222 |
| CPU di sistema | ms | 19,676 → 19,085 | 0.925× [0.924, 1.028] | 33,302 → 37,270 | 1.129× [1.030, 1.130] | 7,107 |
| CPU totale | ms | 178,663 → 174,446 | 0.976× [0.974, 0.981] | 255,196 → 257,293 | 1.008× [0.990, 1.016] | 25,019 |
| CPU utente | ms | 158,551 → 155,361 | 0.981× [0.975, 0.982] | 221,192 → 219,706 | 0.990× [0.983, 0.999] | 17,955 |
| Occupazione CPU del processo | % | 49,09 → 48,84 | 0.971× [0.966, 1.004] | 57,15 → 56,92 | 0.992× [0.940, 1.000] | 11,63 |
| RSS corrente a fine telemetria | MiB | 25,781 → 25,953 | 1.007× [1.003, 1.009] | 26,047 → 26,125 | 1.003× [1.001, 1.007] | 23,641 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,098 → 3,098 | 1.000× [1.000, 1.000] | 30,551 → 30,551 | 1.000× [1.000, 1.000] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 8,533 → 8,632 | 0.990× [0.990, 1.030] | 68,171 → 67,359 | 0.984× [0.925, 1.010] | 2,216 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 270,448 → 249,577 | 0.923× [0.917, 0.930] | 360,463 → 356,200 | 0.989× [0.944, 0.990] | 9,093 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 796 → 804 | 1.010× [1.001, 1.018] | 795 → 797 | 1.004× [0.989, 1.006] | 993 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,781 → 25,953 | 1.007× [1.003, 1.009] | 26,047 → 26,125 | 1.003× [1.001, 1.007] | 23,641 |
| Intervallo wall della telemetria | ms | 363,031 → 358,849 | 1.010× [0.971, 1.010] | 448,151 → 453,549 | 1.017× [0.990, 1.081] | 215,074 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 5,882 |
| Preparazione e interruzione del processo figlio | ms | 42,177 → 38,768 | 0.919× [0.914, 1.010] | 49,567 → 53,700 | 1.025× [1.005, 1.115] | 27,666 |
| Riapertura | µs | 277,291 → 279,375 | 1.009× [0.999, 1.022] | 278,542 → 298,542 | 1.072× [0.984, 1.159] | 577 |
| Preparazione | ms | 42,177 → 38,768 | 0.919× [0.914, 1.010] | 49,567 → 53,700 | 1.025× [1.005, 1.115] | 27,666 |
| Verifica dei risultati | µs | 277,542 → 281,625 | 1.001× [0.991, 1.029] | 350,416 → 345,416 | 1.020× [0.985, 1.043] | 179,709 |
| Durata totale del recupero nel processo padre | ms | 0,574 → 0,580 | 1.010× [1.009, 1.020] | 0,643 → 0,663 | 1.025× [1.004, 1.098] | 6,885 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 6,938 → 7 | 1.011× [1.009, 1.011] | 7,156 → 7,219 | 1.009× [1.009, 1.009] | 6,719 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,1430 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 12 |
| CPU di sistema | µs | 322 → 327 | 1.016× [0.992, 1.022] | 349 → 370 | 1.051× [1.024, 1.120] | 775 |
| CPU totale | ms | 0,583 → 0,588 | 1.010× [1.009, 1.016] | 0,652 → 0,673 | 1.027× [1.005, 1.103] | 1,096 |
| CPU utente | µs | 258 → 260 | 1.008× [1.000, 1.037] | 303 → 303 | 1.000× [0.984, 1.083] | 324 |
| Occupazione CPU del processo | % | 101,53 → 101,20 | 0.999× [0.996, 1.000] | 101,32 → 101,44 | 1.003× [1.001, 1.004] | 15,92 |
| RSS corrente a fine telemetria | MiB | 6,938 → 7 | 1.011× [1.009, 1.011] | 7,156 → 7,219 | 1.009× [1.009, 1.009] | 6,703 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 2,269 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 9,078 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 0 → 0 | — | 0 → 0 | — | 989,273 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 96 → 99 | 1.031× [1.031, 1.041] | 111 → 114 | 1.018× [1.018, 1.027] | 85 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,938 → 7 | 1.011× [1.009, 1.011] | 7,156 → 7,219 | 1.009× [1.009, 1.009] | 6,719 |
| Intervallo wall della telemetria | ms | 0,574 → 0,580 | 1.010× [1.009, 1.020] | 0,643 → 0,663 | 1.025× [1.004, 1.098] | 6,885 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 6,455 |
| Preparazione e interruzione del processo figlio | ms | 47,375 → 48,930 | 0.995× [0.893, 1.047] | 64,294 → 66,375 | 1.032× [0.964, 1.051] | 28,460 |
| Riapertura | µs | 274,125 → 275,333 | 1.014× [0.985, 1.036] | 278,959 → 283,375 | 1.010× [0.985, 1.020] | 567,125 |
| Preparazione | ms | 47,375 → 48,930 | 0.995× [0.893, 1.047] | 64,294 → 66,375 | 1.032× [0.964, 1.051] | 28,460 |
| Verifica dei risultati | ms | 1,784 → 1,659 | 0.957× [0.928, 1.039] | 1,948 → 1,954 | 0.998× [0.965, 1.007] | 1,650 |
| Durata totale del recupero nel processo padre | ms | 2,070 → 1,945 | 0.966× [0.936, 1.035] | 2,241 → 2,250 | 0.999× [0.967, 1.010] | 8,915 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,328 → 8,391 | 1.008× [1.008, 1.011] | 8,562 → 8,609 | 1.005× [1.005, 1.011] | 8,203 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,3270 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 537 → 518 | 0.975× [0.856, 1.015] | 597 → 602 | 1.008× [0.935, 1.042] | 981 |
| CPU totale | ms | 2,078 → 1,953 | 0.967× [0.936, 1.035] | 2,250 → 2,260 | 0.999× [0.967, 1.010] | 2,548 |
| CPU utente | ms | 1,482 → 1,465 | 0.968× [0.951, 1.054] | 1,653 → 1,645 | 0.995× [0.979, 0.998] | 1,573 |
| Occupazione CPU del processo | % | 100,42 → 100,42 | 1.000× [1.000, 1.001] | 100,40 → 100,43 | 1.000× [1.000, 1.001] | 28,38 |
| RSS corrente a fine telemetria | MiB | 8,328 → 8,391 | 1.008× [1.008, 1.011] | 8,562 → 8,609 | 1.005× [1.005, 1.011] | 8,172 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,753 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 7,011 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0 → 0 | — | 0 → 0 | — | 2,915 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 186 → 188 | 1.011× [1.011, 1.022] | 200 → 202 | 1.010× [1.005, 1.020] | 180 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,328 → 8,391 | 1.008× [1.008, 1.011] | 8,562 → 8,609 | 1.005× [1.005, 1.011] | 8,203 |
| Intervallo wall della telemetria | ms | 2,070 → 1,945 | 0.966× [0.936, 1.035] | 2,241 → 2,250 | 0.999× [0.967, 1.010] | 8,915 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,923 → 11,011 | 1.005× [0.845, 1.010] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.133,29 → 8.971,80 | 0.982× [0.970, 0.994] | 6.612,66 → 6.728,91 | 1.013× [1.003, 1.024] | 8.953,39 |
| JOIN e aggregazione · frequenza di servizio | op/s | 7.049,70 → 7.301,83 | 1.027× [1.015, 1.036] | 5.814,59 → 5.873,42 | 1.011× [0.990, 1.012] | 5.323,04 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.986,39 → 4.892,16 | 0.976× [0.966, 0.985] | 4.170,10 → 4.092,81 | 0.991× [0.981, 1.013] | 4.528,43 |
| Commit in preparazione | ms | 8,762 → 10,638 | 1.004× [0.999, 1.340] | 10,449 → 11,494 | 1.100× [0.833, 1.189] | 8,531 |
| Caricamento in preparazione | ms | 1,517 → 1,514 | 0.998× [0.966, 1.061] | 1,565 → 1,498 | 0.928× [0.888, 1.143] | 0,530 |
| Preparazione | ms | 53,697 → 54,101 | 0.999× [0.987, 1.066] | 64,930 → 66,192 | 0.996× [0.965, 1.036] | 26,547 |
| Apertura e schema in preparazione | ms | 42,128 → 42,643 | 0.996× [0.984, 1.013] | 41,321 → 41,414 | 1.003× [0.990, 1.020] | 17,476 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 21.962,91 → 23.808,28 | 1.085× [1.053, 1.092] | 13.588,09 → 15.050,78 | 1.108× [1.100, 1.130] | 47.918,88 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.295,39 → 12.202,91 | 0.991× [0.990, 0.992] | 9.364,76 → 9.050,97 | 0.966× [0.964, 0.968] | 10.540,41 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 104,542 → 105,500 | 1.011× [0.993, 1.033] | 145,396 → 143,500 | 0.989× [0.975, 1.012] | 109,521 |
| Scansione completa · P95 | µs | 109,834 → 112,125 | 1.013× [0.998, 1.052] | 154,042 → 150,667 | 0.978× [0.976, 0.989] | 116,750 |
| Scansione completa · minimo dei campioni | µs | 103,250 → 103,333 | 1.003× [1.001, 1.029] | 144,125 → 139,708 | 0.967× [0.966, 1.002] | 107,958 |
| Scansione completa · massimo dei campioni | µs | 195,250 → 209,083 | 1.071× [1.063, 1.074] | 255,041 → 253,541 | 0.994× [0.875, 1.084] | 145,875 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 130,770 → 128,812 | 0.970× [0.959, 0.991] | 163,312 → 163,146 | 0.995× [0.976, 1.015] | 184,730 |
| JOIN e aggregazione · P95 | µs | 146,833 → 139,958 | 0.951× [0.934, 0.962] | 179,667 → 175,750 | 0.969× [0.962, 1.002] | 199,542 |
| JOIN e aggregazione · minimo dei campioni | µs | 129,167 → 127,417 | 0.981× [0.962, 0.995] | 160,625 → 159,083 | 0.990× [0.970, 1.006] | 183 |
| JOIN e aggregazione · massimo dei campioni | µs | 260,250 → 266,375 | 0.986× [0.964, 1.034] | 311,250 → 326,667 | 1.016× [0.993, 1.107] | 221,250 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 195,708 → 199,792 | 1.021× [1.015, 1.040] | 235,792 → 241,042 | 1.012× [0.988, 1.022] | 218,375 |
| Ordinamento non indicizzato · P95 | µs | 216,666 → 222,375 | 1.036× [1.012, 1.039] | 256,792 → 256,583 | 1.007× [0.982, 1.022] | 225,750 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 193,375 → 198,500 | 1.024× [1.014, 1.052] | 234,125 → 236,458 | 1.001× [0.992, 1.010] | 215,708 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 245,334 → 247,042 | 0.995× [0.994, 1.054] | 281,125 → 293,916 | 1.006× [0.993, 1.045] | 258,958 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 42,354 → 38,604 | 0.920× [0.899, 0.958] | 68,104 → 59,812 | 0.887× [0.872, 0.888] | 18,708 |
| JOIN di tre tabelle · P95 | µs | 50,333 → 48,375 | 0.891× [0.765, 1.035] | 82,416 → 75,292 | 0.897× [0.874, 0.920] | 28,791 |
| JOIN di tre tabelle · minimo dei campioni | µs | 35,875 → 33,708 | 0.936× [0.913, 0.945] | 62,750 → 55,333 | 0.882× [0.878, 0.882] | 18,209 |
| JOIN di tre tabelle · massimo dei campioni | µs | 109,291 → 113,625 | 0.980× [0.876, 1.075] | 162,833 → 161 | 0.982× [0.956, 1.080] | 41,833 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 78,250 → 79,479 | 1.016× [1.015, 1.018] | 103,938 → 107,646 | 1.036× [1.029, 1.046] | 90,646 |
| Funzione finestra di rango · P95 | µs | 88,583 → 88,625 | 1.000× [0.975, 1.011] | 115,417 → 115,959 | 1.023× [1.004, 1.034] | 106,875 |
| Funzione finestra di rango · minimo dei campioni | µs | 76,750 → 78,542 | 1.018× [1.017, 1.023] | 102,958 → 106,542 | 1.035× [1.033, 1.047] | 88,959 |
| Funzione finestra di rango · massimo dei campioni | µs | 108,458 → 109,833 | 1.017× [0.897, 1.081] | 129,541 → 136,667 | 1.037× [1.011, 1.087] | 130,209 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,562 → 0,562 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 0,027 |
| File principale | MiB | 0,562 → 0,562 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 0,027 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1111 → 1,1174 | 1.007× [1.006, 1.019] | 0,8331 → 0,8307 | 1.008× [0.992, 1.037] | 0,9680 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,810 → 0,771 | 0.969× [0.951, 0.972] | 1,437 → 1,438 | 0.975× [0.948, 1.010] | 0,264 |
| CPU totale | ms | 12,835 → 12,812 | 0.998× [0.988, 1.002] | 16,032 → 16,065 | 0.997× [0.980, 1.003] | 14,030 |
| CPU utente | ms | 11,893 → 11,955 | 1.001× [0.989, 1.005] | 14,575 → 14,613 | 0.995× [0.983, 1.006] | 13,795 |
| Occupazione CPU del processo | % | 100,07 → 100,07 | 1.000× [1.000, 1.000] | 100,07 → 100,06 | 1.000× [0.999, 1.000] | 100,06 |
| RSS corrente a fine telemetria | MiB | 9,719 → 9,703 | 0.997× [0.992, 1.013] | 10,031 → 10,031 | 1.000× [0.998, 1.021] | 7,203 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,251 → 14,306 | 1.007× [1.004, 1.008] | 13,347 → 13,337 | 1.004× [0.995, 1.016] | 13,574 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 83 → 79 | 0.952× [0.919, 1.127] | 90 → 88 | 0.978× [0.978, 1.211] | 34 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,719 → 9,703 | 0.997× [0.992, 1.013] | 10,031 → 10,031 | 1.000× [0.998, 1.021] | 7,203 |
| Intervallo wall della telemetria | ms | 12,826 → 12,802 | 0.998× [0.988, 1.002] | 16,021 → 16,056 | 0.997× [0.980, 1.003] | 14,023 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 16,893 → 17,059 | 1.009× [0.955, 1.177] | 0 |
| Scansione completa · frequenza di servizio | op/s | 999,74 → 1.018,96 | 1.019× [0.987, 1.040] | 803,13 → 807,57 | 1.016× [1.004, 1.019] | 936,87 |
| JOIN e aggregazione · frequenza di servizio | op/s | 379,81 → 370,70 | 0.999× [0.926, 1.003] | 344,39 → 338,81 | 0.984× [0.965, 1.006] | 540,05 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 373,19 → 369,97 | 1.011× [0.981, 1.015] | 342,00 → 338,99 | 0.999× [0.983, 1.002] | 410,68 |
| Commit in preparazione | ms | 14,806 → 14,732 | 0.941× [0.926, 1.218] | 16,698 → 17,626 | 1.064× [0.932, 1.362] | 8,319 |
| Caricamento in preparazione | ms | 3,689 → 3,603 | 0.969× [0.953, 1.039] | 3,627 → 3,676 | 1.014× [0.991, 1.060] | 4,745 |
| Preparazione | ms | 60,039 → 59,455 | 0.990× [0.945, 1.030] | 76,860 → 79,289 | 1.070× [0.954, 1.092] | 30,378 |
| Apertura e schema in preparazione | ms | 42,568 → 41,126 | 0.946× [0.919, 1.066] | 39,806 → 41,316 | 1.028× [0.938, 1.075] | 15,126 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 17.584,08 → 15.585,61 | 1.025× [0.796, 1.106] | 11.178,40 → 11.837,21 | 1.030× [0.991, 1.131] | 40.583,39 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.829,93 → 11.082,22 | 0.975× [0.900, 0.987] | 8.872,05 → 8.445,87 | 0.944× [0.942, 0.952] | 10.001,60 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,964 → 0,946 | 0.981× [0.980, 1.005] | 1,223 → 1,205 | 0.983× [0.983, 0.995] | 1,049 |
| Scansione completa · minimo dei campioni | ms | 0,954 → 0,934 | 0.974× [0.974, 0.981] | 1,206 → 1,184 | 0.988× [0.982, 0.991] | 1,038 |
| Scansione completa · massimo dei campioni | ms | 1,246 → 1,152 | 0.982× [0.859, 1.044] | 1,561 → 1,501 | 0.962× [0.939, 1.064] | 1,212 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 2,631 → 2,680 | 1.005× [1.001, 1.019] | 2,882 → 2,919 | 1.013× [0.999, 1.032] | 1,846 |
| JOIN e aggregazione · minimo dei campioni | ms | 2,578 → 2,592 | 0.994× [0.988, 1.007] | 2,862 → 2,886 | 1.009× [1.003, 1.022] | 1,828 |
| JOIN e aggregazione · massimo dei campioni | ms | 2,800 → 2,844 | 1.009× [0.966, 1.347] | 3,056 → 3,106 | 1.016× [0.951, 1.041] | 1,887 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,682 → 2,699 | 0.986× [0.984, 1.034] | 2,896 → 2,953 | 1.004× [0.998, 1.036] | 2,420 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,607 → 2,602 | 0.994× [0.979, 1.006] | 2,829 → 2,842 | 1.007× [0.991, 1.008] | 2,403 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,798 → 2,802 | 1.014× [0.986, 1.016] | 3,087 → 3,053 | 0.992× [0.989, 0.992] | 2,520 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 48,916 → 50,959 | 0.930× [0.928, 1.155] | 78,770 → 72,938 | 0.948× [0.887, 1.005] | 21,208 |
| JOIN di tre tabelle · minimo dei campioni | µs | 43,333 → 40,959 | 0.945× [0.914, 0.997] | 72,667 → 64,250 | 0.891× [0.874, 0.944] | 17,166 |
| JOIN di tre tabelle · massimo dei campioni | µs | 108,542 → 112,375 | 1.035× [0.875, 1.243] | 158,292 → 173,250 | 1.088× [0.967, 1.128] | 41,500 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 81,625 → 88,834 | 1.027× [1.022, 1.121] | 109,250 → 115,271 | 1.055× [1.055, 1.066] | 94,292 |
| Funzione finestra di rango · minimo dei campioni | µs | 79,458 → 83,917 | 1.048× [1.022, 1.097] | 105,250 → 109,750 | 1.043× [1.006, 1.063] | 90,541 |
| Funzione finestra di rango · massimo dei campioni | µs | 99 → 105,792 | 1.048× [1.041, 1.090] | 127,667 → 135,667 | 1.104× [1.048, 1.205] | 130,041 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,234 → 1,234 | 1.000× [1.000, 1.000] | 2,422 → 2,422 | 1.000× [1.000, 1.000] | 0,129 |
| File principale | MiB | 1,234 → 1,234 | 1.000× [1.000, 1.000] | 2,422 → 2,422 | 1.000× [1.000, 1.000] | 0,129 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,620 → 1,620 | 1.000× [1.000, 1.000] | 0,826 → 0,826 | 1.000× [1.000, 1.000] | 0 |
| Potenza media attribuita | W | 1,4190 → 1,4024 | 1.001× [0.970, 1.007] | 1,3524 → 1,3542 | 1.001× [0.982, 1.011] | 1,1700 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [0.889, 1.562] | 16 → 16 | 1.000× [1.000, 1.000] | 0 |
| CPU di sistema | ms | 10,506 → 11,179 | 1.001× [0.997, 1.081] | 12,074 → 12,387 | 1.022× [1.021, 1.085] | 0,342 |
| CPU totale | ms | 55,941 → 56,526 | 0.990× [0.988, 1.026] | 62,786 → 62,815 | 1.000× [0.994, 1.022] | 48,602 |
| CPU utente | ms | 45,439 → 45,347 | 0.988× [0.984, 1.013] | 50,712 → 50,475 | 0.995× [0.987, 1.008] | 48,236 |
| Occupazione CPU del processo | % | 98,83 → 98,80 | 0.998× [0.985, 1.000] | 98,91 → 98,94 | 1.000× [1.000, 1.001] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,719 → 11,750 | 1.004× [1.003, 1.008] | 12 → 12,094 | 1.007× [0.997, 1.009] | 9,406 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 35,385 → 34,965 | 1.010× [0.960, 1.011] | 31,512 → 31,501 | 1.000× [0.979, 1.007] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 80,444 → 80,220 | 0.997× [0.991, 1.010] | 85,834 → 85,980 | 1.003× [1.002, 1.004] | 56,851 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 131 → 127 | 0.977× [0.962, 1.024] | 133 → 130 | 0.977× [0.922, 1.063] | 167 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,719 → 11,750 | 1.004× [1.003, 1.008] | 12 → 12,094 | 1.007× [0.997, 1.009] | 9,406 |
| Intervallo wall della telemetria | ms | 56,521 → 57,200 | 0.990× [0.989, 1.041] | 63,469 → 63,490 | 1.000× [0.993, 1.022] | 48,592 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 70,156 → 73,214 | 1.026× [0.963, 1.108] | 0 |
| Scansione completa · frequenza di servizio | op/s | 97,34 → 100,98 | 1.048× [1.023, 1.106] | 78,04 → 80,51 | 1.022× [1.013, 1.068] | 85,60 |
| JOIN e aggregazione · frequenza di servizio | op/s | 48,83 → 49,45 | 1.014× [1.002, 1.026] | 44,26 → 43,31 | 0.976× [0.971, 0.993] | 42,43 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 44,02 → 44,45 | 1.019× [1.008, 1.031] | 39,86 → 40,13 | 1.007× [1.000, 1.007] | 29,60 |
| Commit in preparazione | ms | 50,370 → 48,868 | 0.984× [0.970, 1.002] | 51,901 → 52,698 | 1.015× [1.006, 1.015] | 12,494 |
| Caricamento in preparazione | ms | 21,395 → 21,534 | 1.017× [0.983, 1.020] | 21,743 → 22,211 | 1.022× [0.986, 1.026] | 48,932 |
| Preparazione | ms | 108,596 → 110,126 | 0.991× [0.966, 1.014] | 185,232 → 186,093 | 1.003× [1.002, 1.018] | 77,153 |
| Apertura e schema in preparazione | ms | 39,248 → 40,262 | 0.987× [0.936, 1.026] | 41,010 → 42,706 | 0.935× [0.918, 1.044] | 16,361 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 9.253,29 → 10.198,25 | 1.102× [1.100, 1.186] | 7.480,53 → 7.230,36 | 0.974× [0.882, 1.045] | 20.565,41 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.040,43 → 9.948,86 | 0.958× [0.935, 0.992] | 7.762,81 → 7.735,29 | 0.997× [0.907, 1.005] | 7.493,74 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 10,293 → 9,545 | 0.909× [0.846, 0.994] | 12,349 → 12,030 | 0.982× [0.894, 0.996] | 11,228 |
| Scansione completa · minimo dei campioni | ms | 9,775 → 9,325 | 0.962× [0.909, 0.964] | 12,141 → 11,765 | 0.994× [0.964, 1.008] | 11,054 |
| Scansione completa · massimo dei campioni | ms | 11,256 → 10,840 | 0.974× [0.957, 0.993] | 13,950 → 13,429 | 0.963× [0.951, 0.963] | 12,705 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 20,519 → 20,176 | 0.979× [0.967, 0.997] | 22,467 → 22,977 | 1.036× [1.005, 1.038] | 23,672 |
| JOIN e aggregazione · minimo dei campioni | ms | 19,761 → 19,845 | 1.000× [0.977, 1.004] | 22,132 → 22,870 | 1.014× [1.000, 1.038] | 23,454 |
| JOIN e aggregazione · massimo dei campioni | ms | 20,552 → 20,467 | 0.987× [0.969, 0.996] | 23,038 → 23,424 | 1.017× [1.017, 1.021] | 23,680 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 22,740 → 22,310 | 0.977× [0.962, 0.986] | 25,057 → 24,776 | 1.000× [0.980, 1.001] | 33,507 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,306 → 22,244 | 0.992× [0.984, 1.002] | 24,188 → 24,719 | 1.009× [0.998, 1.023] | 33,400 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 23,065 → 22,626 | 0.974× [0.946, 1.005] | 25,801 → 25,262 | 0.979× [0.972, 1.001] | 34,431 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 85,625 → 74,709 | 0.866× [0.770, 0.890] | 106,375 → 107,625 | 1.003× [0.924, 1.213] | 48,959 |
| JOIN di tre tabelle · minimo dei campioni | µs | 79,042 → 69,625 | 0.881× [0.806, 1.011] | 95,250 → 90 | 0.945× [0.793, 1.319] | 43,625 |
| JOIN di tre tabelle · massimo dei campioni | µs | 156,375 → 137,792 | 0.907× [0.881, 0.929] | 202,708 → 204,500 | 1.063× [1.009, 1.085] | 53,292 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 96,208 → 97,375 | 1.050× [1.010, 1.091] | 129,834 → 125,292 | 0.961× [0.955, 1.122] | 139,375 |
| Funzione finestra di rango · minimo dei campioni | µs | 92,417 → 95,833 | 1.028× [1.020, 1.107] | 119,458 → 122,583 | 1.024× [1.023, 1.090] | 116,458 |
| Funzione finestra di rango · massimo dei campioni | µs | 108,709 → 108,375 | 1.021× [0.997, 1.053] | 137,208 → 140,666 | 1.025× [1.007, 1.096] | 145,084 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 8,047 → 8,047 | 1.000× [1.000, 1.000] | 16,766 → 16,766 | 1.000× [1.000, 1.000] | 1,199 |
| File principale | MiB | 8,047 → 8,047 | 1.000× [1.000, 1.000] | 16,766 → 16,766 | 1.000× [1.000, 1.000] | 1,199 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,123 → 1,123 | 1.000× [1.000, 1.000] | 0,539 → 0,539 | 1.000× [1.000, 1.000] | 3,987 |
| Potenza media attribuita | W | 1,4070 → 1,4242 | 1.012× [1.001, 1.026] | 1,3431 → 1,3424 | 0.995× [0.989, 1.006] | 1,3745 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 12 → 12 | 1.000× [0.619, 1.000] | 16 → 16 | 1.333× [0.750, 1.625] | 8 |
| CPU di sistema | ms | 26,340 → 24,741 | 0.880× [0.841, 0.986] | 30,101 → 31,679 | 1.045× [0.935, 1.090] | 12,405 |
| CPU totale | ms | 185,780 → 183,088 | 0.969× [0.955, 0.995] | 208,273 → 207,976 | 1.010× [0.985, 1.010] | 233,399 |
| CPU utente | ms | 159,440 → 158,347 | 0.984× [0.975, 0.997] | 177,286 → 176,297 | 0.996× [0.994, 1.004] | 220,994 |
| Occupazione CPU del processo | % | 99,02 → 99,05 | 1.000× [1.000, 1.000] | 99,05 → 99,08 | 1.000× [1.000, 1.000] | 99,41 |
| RSS corrente a fine telemetria | MiB | 36,297 → 28,891 | 0.796× [0.795, 0.999] | 29,188 → 29,219 | 0.998× [0.796, 1.004] | 26,516 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 48,130 → 48,884 | 1.032× [1.005, 1.048] | 42,966 → 43,044 | 0.991× [0.990, 1.016] | 20,365 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 266,003 → 263,000 | 0.981× [0.979, 0.996] | 282,447 → 281,769 | 0.999× [0.991, 1.004] | 323,439 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.712 → 983 | 0.574× [0.574, 0.998] | 978 → 979 | 1.000× [0.570, 1.001] | 1.174 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 37,375 → 28,891 | 0.773× [0.773, 0.999] | 29,188 → 29,219 | 0.998× [0.776, 1.004] | 26,516 |
| Intervallo wall della telemetria | ms | 187,724 → 184,827 | 0.969× [0.955, 0.995] | 210,288 → 209,905 | 1.009× [0.985, 1.010] | 234,776 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,737 → 10,840 | 1.019× [0.828, 1.210] | 0 |
| Commit in preparazione | ms | 12,109 → 13,272 | 1.096× [0.904, 1.950] | 13,722 → 14,042 | 1.000× [0.812, 1.136] | 8,591 |
| Caricamento in preparazione | ms | 1,992 → 1,933 | 0.971× [0.753, 1.357] | 1,870 → 2,088 | 1.023× [0.838, 1.116] | 1,477 |
| Preparazione | ms | 35,325 → 35,970 | 1.018× [0.923, 2.296] | 45,713 → 47,264 | 1.050× [0.942, 1.088] | 20,656 |
| Apertura e schema in preparazione | ms | 21,224 → 20,765 | 0.978× [0.956, 2.831] | 19,841 → 21,644 | 1.096× [0.958, 1.168] | 10,419 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 9.565,26 → 9.539,26 | 1.001× [0.961, 1.045] | 9.408,99 → 9.094,98 | 0.994× [0.942, 0.998] | 16.362,16 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 5.396,28 → 5.517,56 | 1.029× [0.987, 1.061] | 5.331,89 → 5.198,89 | 0.995× [0.975, 1.049] | 8.351,55 |
| Chiave TEXT presente · frequenza di servizio | op/s | 57.144,20 → 56.156,02 | 0.996× [0.958, 1.029] | 56.350,06 → 54.056,42 | 1.000× [0.959, 1.025] | 154.499,09 |
| Chiave TEXT assente · frequenza di servizio | op/s | 325.555,81 → 306.937,71 | 1.008× [0.841, 1.179] | 291.259,03 → 264.845,24 | 0.981× [0.872, 1.015] | 217.846,41 |
| Intervallo TEXT · frequenza di servizio | op/s | 23.267,76 → 22.879,15 | 1.002× [0.957, 1.038] | 22.693,76 → 22.287,84 | 0.982× [0.982, 1.003] | 58.855,10 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 132,51 → 113,45 | 0.869× [0.676, 0.938] | 119,21 → 113,09 | 0.953× [0.949, 1.089] | 103,38 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 417,91 → 408,50 | 0.937× [0.849, 1.146] | 420,96 → 442,56 | 1.051× [0.905, 1.110] | 60.339,58 |
| UPDATE TEXT · frequenza di servizio | op/s | 100,60 → 90,23 | 0.864× [0.725, 0.979] | 91,80 → 90,09 | 0.981× [0.974, 1.052] | 103,19 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 103,791 → 103,812 | 1.000× [0.996, 1.008] | 103,229 → 103,917 | 1.007× [1.004, 1.038] | 58,458 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 108,458 → 106,667 | 0.981× [0.738, 1.150] | 120,959 → 126,084 | 1.002× [0.996, 1.042] | 72,833 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 116,708 → 110,291 | 0.936× [0.750, 1.361] | 122,500 → 151 | 1.043× [0.957, 1.233] | 85 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 102,666 → 102,708 | 1.001× [0.997, 1.005] | 102,084 → 102,916 | 1.008× [1.005, 1.042] | 53,416 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 119 → 119,042 | 0.976× [0.708, 1.384] | 136,333 → 162,417 | 1.016× [0.996, 1.228] | 98,375 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 183,646 → 178,646 | 0.972× [0.971, 0.989] | 182,666 → 182,084 | 0.997× [0.950, 1.015] | 112,604 |
| LIKE TEXT non indicizzato · P95 | µs | 192,125 → 186,750 | 0.967× [0.719, 1.154] | 220 → 224,417 | 0.996× [0.957, 1.020] | 144,792 |
| LIKE TEXT non indicizzato · P99 | µs | 201,583 → 197,459 | 0.980× [0.705, 1.371] | 224,583 → 274,333 | 1.006× [0.960, 1.268] | 168,792 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 181,667 → 176,875 | 0.973× [0.973, 0.987] | 180,750 → 180,375 | 0.998× [0.952, 1.023] | 109,083 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 260,792 → 222,750 | 1.022× [0.744, 1.281] | 260,292 → 317,708 | 1.004× [0.975, 1.237] | 187,125 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 16,083 → 15,958 | 0.995× [0.983, 1.003] | 16,083 → 15,875 | 0.995× [0.984, 0.997] | 5,667 |
| Chiave TEXT presente · P95 | µs | 19,041 → 21 | 1.177× [0.733, 1.180] | 19,416 → 22,792 | 0.990× [0.980, 1.182] | 8,458 |
| Chiave TEXT presente · P99 | µs | 27,584 → 27,334 | 1.019× [0.944, 1.094] | 30,041 → 27,583 | 0.998× [0.792, 1.376] | 12,209 |
| Chiave TEXT presente · minimo dei campioni | µs | 15,750 → 15,584 | 0.989× [0.989, 1.005] | 15,708 → 15,666 | 1.000× [0.989, 1.005] | 5,291 |
| Chiave TEXT presente · massimo dei campioni | µs | 123,666 → 161,667 | 1.132× [1.093, 1.313] | 132,958 → 162,542 | 1.074× [0.835, 1.324] | 37,541 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 1,417 → 1,416 | 0.972× [0.941, 1.000] | 1,416 → 1,375 | 0.971× [0.944, 0.985] | 4,167 |
| Chiave TEXT assente · P95 | µs | 1,667 → 1,584 | 0.900× [0.745, 1.105] | 1,875 → 2 | 1.000× [0.742, 1.067] | 5,542 |
| Chiave TEXT assente · P99 | µs | 3,041 → 2,334 | 0.768× [0.509, 1.482] | 2,708 → 3,083 | 0.981× [0.649, 2.308] | 10,584 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,333 → 1,250 | 0.968× [0.938, 1.000] | 1,291 → 1,291 | 1.000× [0.999, 1.000] | 4,041 |
| Chiave TEXT assente · massimo dei campioni | µs | 165,541 → 183,791 | 1.053× [0.787, 1.326] | 198,875 → 230,208 | 1.065× [1.033, 1.226] | 13,791 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 40,208 → 40,063 | 0.996× [0.989, 1.017] | 40,125 → 40,083 | 0.994× [0.988, 1.015] | 16,125 |
| Intervallo TEXT · P95 | µs | 50,375 → 51,291 | 0.993× [0.836, 1.182] | 54,334 → 61,833 | 0.989× [0.948, 1.138] | 21,667 |
| Intervallo TEXT · P99 | µs | 52,875 → 53,375 | 0.983× [0.706, 1.254] | 59,959 → 67,917 | 0.946× [0.941, 1.133] | 29,209 |
| Intervallo TEXT · minimo dei campioni | µs | 38,875 → 39,209 | 1.009× [0.992, 1.012] | 39,125 → 39,208 | 1.002× [0.993, 1.007] | 14,958 |
| Intervallo TEXT · massimo dei campioni | µs | 64,375 → 64 | 1.020× [0.721, 1.335] | 77,583 → 91,291 | 1.059× [1.054, 1.177] | 32,459 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 9,784 → 11,350 | 1.130× [1.061, 1.412] | 10,892 → 11,231 | 1.022× [0.935, 1.031] | 10,999 |
| UPDATE TEXT · P95 | ms | 14,007 → 14,918 | 1.065× [0.979, 1.292] | 14,629 → 14,809 | 1.009× [0.986, 1.012] | 11,992 |
| UPDATE TEXT · P99 | ms | 14,921 → 15,660 | 1.002× [0.984, 1.304] | 16,694 → 15,031 | 0.941× [0.893, 1.051] | 12,242 |
| UPDATE TEXT · minimo dei campioni | ms | 5,999 → 6,524 | 1.359× [0.897, 1.814] | 6,555 → 6,389 | 0.975× [0.800, 0.990] | 3,483 |
| UPDATE TEXT · massimo dei campioni | ms | 16,798 → 17,921 | 1.038× [0.954, 1.706] | 17,746 → 17,658 | 0.993× [0.946, 1.391] | 12,596 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 7,365 → 9,252 | 1.139× [1.122, 1.511] | 8,301 → 9,029 | 1.039× [0.928, 1.088] | 10,979 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 11,606 → 12,455 | 1.095× [1.035, 1.098] | 12,315 → 12,360 | 1.010× [0.963, 1.063] | 11,974 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 12,765 → 13,053 | 1.023× [1.022, 1.091] | 13,099 → 12,998 | 1.001× [0.970, 1.095] | 12,217 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 4,205 → 4,411 | 1.301× [1.004, 2.251] | 4,334 → 4,313 | 0.995× [0.655, 1.008] | 3,471 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 13,710 → 15,287 | 1.115× [0.959, 1.733] | 13,120 → 13,138 | 1.001× [0.753, 1.467] | 12,580 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,431 → 2,348 | 0.971× [0.852, 1.113] | 2,320 → 2,247 | 0.943× [0.917, 1.085] | 0,017 |
| UPDATE TEXT, esecuzione · P95 | ms | 3,177 → 3,661 | 1.260× [0.712, 1.397] | 3,931 → 3,230 | 1.035× [0.757, 1.141] | 0,025 |
| UPDATE TEXT, esecuzione · P99 | ms | 3,639 → 3,893 | 1.170× [0.840, 1.409] | 4,832 → 4,818 | 0.902× [0.756, 1.094] | 0,036 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,399 → 1,407 | 1.004× [0.987, 1.035] | 1,411 → 1,408 | 0.989× [0.988, 1.000] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 3,845 → 5,059 | 1.281× [1.015, 1.354] | 5,192 → 5,245 | 0.972× [0.750, 1.039] | 0,053 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,438 → 10,438 | 1.000× [0.971, 1.075] | 10,641 → 10,359 | 0.974× [0.942, 0.991] | 0,207 |
| File principale | MiB | 9,844 → 9,844 | 1.000× [1.000, 1.000] | 10,141 → 10,141 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,056 → 3,056 | 1.000× [1.000, 1.000] | 3,012 → 3,012 | 1.000× [1.000, 1.000] | 14,057 |
| Potenza media attribuita | W | 0,1603 → 0,1538 | 0.826× [0.704, 1.145] | 0,1521 → 0,1661 | 1.034× [0.884, 1.136] | 0,0400 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.420 → 1.423 | 1.000× [0.998, 1.008] | 1.437 → 1.431 | 0.999× [0.992, 1.008] | 1.247 |
| CPU di sistema | ms | 172,582 → 174,702 | 1.021× [0.871, 1.171] | 170,285 → 164,704 | 0.967× [0.883, 1.113] | 48,329 |
| CPU totale | ms | 364,603 → 370,038 | 1.038× [0.887, 1.138] | 364,033 → 350,052 | 0.962× [0.908, 1.089] | 82,142 |
| CPU utente | ms | 192,021 → 195,336 | 1.053× [0.902, 1.109] | 195,769 → 185,348 | 0.957× [0.931, 1.069] | 32,539 |
| Occupazione CPU del processo | % | 32,79 → 28,55 | 0.871× [0.764, 0.989] | 32,94 → 29,68 | 0.938× [0.893, 1.144] | 8,21 |
| RSS corrente a fine telemetria | MiB | 10,078 → 10,141 | 1.009× [0.998, 1.009] | 10,109 → 10,266 | 1.017× [1.011, 1.017] | 7,781 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 30,078 → 30,078 | 1.000× [1.000, 1.000] | 30,547 → 30,547 | 1.000× [1.000, 1.000] | 2,910 |
| Velocità di scrittura attribuita | MiB/s | 28,732 → 25,922 | 0.870× [0.736, 0.982] | 26,782 → 26,336 | 0.983× [0.975, 1.050] | 2,908 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 176,456 → 188,416 | 1.122× [0.809, 1.166] | 177,490 → 188,170 | 1.060× [0.842, 1.155] | 40,280 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 90 → 103 | 1.148× [1.132, 1.189] | 93 → 107 | 1.126× [1.065, 1.211] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,078 → 10,141 | 1.009× [0.998, 1.009] | 10,109 → 10,266 | 1.017× [1.011, 1.017] | 7,781 |
| Intervallo wall della telemetria | s | 1,047 → 1,160 | 1.150× [1.019, 1.359] | 1,141 → 1,160 | 1.017× [0.952, 1.025] | 1,001 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,520 → 11,278 | 0.913× [0.815, 0.979] | 0 |
| Commit in preparazione | ms | 26,223 → 25,702 | 1.016× [0.911, 1.043] | 24,611 → 25,395 | 1.033× [0.981, 1.044] | 15,732 |
| Caricamento in preparazione | ms | 12,906 → 11,973 | 0.950× [0.928, 0.967] | 12,011 → 12,053 | 1.006× [0.958, 1.011] | 11,282 |
| Preparazione | ms | 60,031 → 58,985 | 0.954× [0.950, 1.011] | 70,163 → 67,492 | 0.980× [0.956, 1.089] | 36,068 |
| Apertura e schema in preparazione | ms | 21,039 → 21,310 | 1.011× [0.869, 1.030] | 21,825 → 21,428 | 0.982× [0.820, 1.409] | 9,166 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 1.053,03 → 1.045,35 | 0.993× [0.991, 0.997] | 1.054,62 → 1.052,47 | 0.996× [0.993, 0.998] | 2.008,72 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 579,60 → 572,29 | 0.996× [0.987, 0.999] | 574,34 → 582,35 | 1.014× [1.010, 1.022] | 1.024,23 |
| Chiave TEXT presente · frequenza di servizio | op/s | 32.568,78 → 31.963,69 | 0.975× [0.912, 1.029] | 33.886,53 → 32.980,71 | 0.963× [0.962, 1.045] | 117.416,37 |
| Chiave TEXT assente · frequenza di servizio | op/s | 15.111,90 → 15.054,58 | 0.996× [0.968, 1.070] | 14.692,83 → 15.240,01 | 1.037× [1.026, 1.162] | 210.526,32 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.277,84 → 21.579,84 | 0.982× [0.931, 0.990] | 22.295,45 → 22.231,41 | 0.992× [0.992, 1.015] | 55.083,67 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 83,46 → 82,30 | 1.008× [0.863, 1.033] | 78,63 → 79,96 | 1.017× [0.959, 1.070] | 85,19 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 92,03 → 93,87 | 1.020× [1.004, 1.055] | 92,22 → 92,25 | 1.005× [0.999, 1.009] | 103.717,23 |
| UPDATE TEXT · frequenza di servizio | op/s | 43,77 → 43,96 | 1.014× [0.926, 1.044] | 42,35 → 42,93 | 1.011× [0.981, 1.037] | 85,12 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 946,812 → 948,667 | 1.002× [0.997, 1.014] | 943,520 → 948,729 | 1.005× [1.004, 1.011] | 500,917 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 961 → 967,083 | 1.001× [0.999, 1.029] | 964,625 → 965,208 | 1.001× [0.983, 1.010] | 512,041 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 939,542 → 944,917 | 1.005× [1.000, 1.014] | 936,917 → 944 | 1.008× [1.002, 1.011] | 451,541 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 0,981 → 0,981 | 1.016× [0.966, 1.132] | 1,007 → 0,990 | 0.981× [0.956, 0.983] | 0,603 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 1,711 → 1,733 | 1.004× [0.998, 1.013] | 1,730 → 1,711 | 0.989× [0.978, 0.992] | 0,968 |
| LIKE TEXT non indicizzato · P95 | ms | 1,772 → 1,810 | 1.021× [1.000, 1.048] | 1,777 → 1,739 | 0.976× [0.968, 0.984] | 1,002 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 1,697 → 1,723 | 1.006× [1.005, 1.015] | 1,713 → 1,695 | 0.988× [0.984, 0.994] | 0,949 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 1,866 → 1,855 | 0.985× [0.984, 0.994] | 1,888 → 1,834 | 0.971× [0.939, 0.994] | 1,070 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 24,938 → 25,375 | 1.005× [1.003, 1.018] | 24,938 → 25,438 | 0.984× [0.957, 1.044] | 7,292 |
| Chiave TEXT presente · P95 | µs | 31,125 → 37,250 | 1.231× [1.040, 1.405] | 29,541 → 31,208 | 1.061× [0.856, 1.138] | 10,584 |
| Chiave TEXT presente · minimo dei campioni | µs | 16,750 → 16,792 | 1.005× [0.971, 1.025] | 17,250 → 16,375 | 0.944× [0.860, 0.985] | 6,833 |
| Chiave TEXT presente · massimo dei campioni | µs | 145 → 146,625 | 1.106× [0.839, 1.212] | 121,250 → 131,458 | 1.097× [1.067, 1.211] | 25,250 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 1,730 → 1,708 | 0.988× [0.988, 1.000] | 1,646 → 1,604 | 0.987× [0.951, 1.000] | 4,521 |
| Chiave TEXT assente · P95 | µs | 8,208 → 7,625 | 0.894× [0.779, 1.270] | 7,875 → 7,292 | 0.971× [0.781, 1.037] | 5,625 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,583 → 1,542 | 0.974× [0.920, 1.027] | 1,500 → 1,459 | 0.973× [0.946, 1.001] | 4,291 |
| Chiave TEXT assente · massimo dei campioni | ms | 1,279 → 1,283 | 1.003× [0.933, 1.034] | 1,323 → 1,274 | 0.963× [0.858, 0.975] | 0,008 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 42,062 → 43,687 | 1.041× [1.002, 1.053] | 41,438 → 41,917 | 1.011× [1.003, 1.013] | 17,396 |
| Intervallo TEXT · P95 | µs | 59 → 59,875 | 1.015× [1.012, 1.235] | 58,875 → 59,167 | 0.998× [0.993, 1.011] | 20,208 |
| Intervallo TEXT · minimo dei campioni | µs | 27,041 → 27,667 | 1.023× [0.879, 1.043] | 26,750 → 27,125 | 1.014× [1.011, 1.033] | 15,250 |
| Intervallo TEXT · massimo dei campioni | µs | 72,583 → 70,500 | 0.952× [0.907, 1.275] | 74,084 → 71,709 | 0.981× [0.833, 0.993] | 26,500 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 22,891 → 22,924 | 0.999× [0.997, 1.010] | 22,951 → 22,881 | 0.997× [0.990, 1.006] | 11,891 |
| UPDATE TEXT · P95 | ms | 23,890 → 23,884 | 0.996× [0.861, 1.258] | 26,725 → 23,886 | 0.997× [0.807, 1.030] | 12,975 |
| UPDATE TEXT · minimo dei campioni | ms | 20,995 → 20,946 | 0.996× [0.953, 1.089] | 20,933 → 21,846 | 1.040× [1.004, 1.055] | 10,099 |
| UPDATE TEXT · massimo dei campioni | ms | 23,915 → 23,915 | 0.995× [0.860, 1.368] | 35,674 → 35,892 | 1.010× [0.959, 1.078] | 15,824 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 12,017 → 12,163 | 1.008× [1.003, 1.038] | 12,098 → 12,017 | 0.993× [0.967, 1.025] | 11,879 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 13,057 → 13,237 | 0.992× [0.826, 1.499] | 15,710 → 13,118 | 0.989× [0.692, 1.060] | 12,966 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 9,963 → 10,398 | 1.008× [0.972, 1.188] | 10,074 → 11,087 | 1.101× [1.013, 1.144] | 10,090 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 13,174 → 13,647 | 1.007× [0.810, 1.697] | 24,657 → 24,879 | 1.015× [0.954, 1.129] | 15,810 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,872 → 10,687 | 0.977× [0.976, 0.998] | 10,860 → 10,826 | 0.997× [0.991, 0.997] | 0,008 |
| UPDATE TEXT, esecuzione · P95 | ms | 11,009 → 10,909 | 0.991× [0.958, 1.005] | 11,072 → 10,959 | 0.990× [0.989, 1.003] | 0,015 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,711 → 10,411 | 0.972× [0.957, 0.978] | 10,610 → 10,620 | 1.001× [0.972, 1.027] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 11,143 → 10,926 | 0.984× [0.699, 0.992] | 11,183 → 10,996 | 0.981× [0.973, 1.004] | 0,016 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,500 → 4,500 | 1.000× [1.000, 1.000] | 6,953 → 6,953 | 1.000× [1.000, 1.000] | 1,926 |
| File principale | MiB | 4,500 → 4,500 | 1.000× [1.000, 1.000] | 6,953 → 6,953 | 1.000× [1.000, 1.000] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,571 → 8,571 | 1.000× [1.000, 1.001] | 6,253 → 6,253 | 1.000× [1.000, 1.000] | 0,284 |
| Potenza media attribuita | W | 0,7267 → 0,7170 | 1.003× [0.928, 1.018] | 0,7256 → 0,7316 | 1.008× [0.970, 1.026] | 0,2052 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 347 → 347 | 0.988× [0.956, 1.000] | 352 → 353 | 1.000× [0.997, 1.003] | 248 |
| CPU di sistema | ms | 63,868 → 62,529 | 0.965× [0.948, 1.023] | 66,342 → 67,349 | 1.010× [0.997, 1.035] | 5,399 |
| CPU totale | ms | 300,831 → 296,930 | 0.987× [0.976, 1.002] | 310,802 → 310,589 | 0.994× [0.990, 0.999] | 49,183 |
| CPU utente | ms | 237,134 → 235,319 | 0.993× [0.984, 0.996] | 245,668 → 243,240 | 0.990× [0.985, 0.994] | 43,784 |
| Occupazione CPU del processo | % | 56,93 → 56,21 | 0.998× [0.937, 1.012] | 57,24 → 57,55 | 1.005× [0.976, 1.032] | 17,74 |
| RSS corrente a fine telemetria | MiB | 18,469 → 18,406 | 0.997× [0.996, 0.997] | 18,594 → 18,594 | 1.000× [0.993, 1.006] | 12,719 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 38,570 → 38,570 | 1.000× [1.000, 1.001] | 43,480 → 43,480 | 1.000× [1.000, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 72,992 → 73,133 | 1.011× [0.935, 1.037] | 79,820 → 80,956 | 1.011× [0.985, 1.032] | 1,959 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 383,996 → 380,501 | 0.992× [0.983, 0.992] | 395,173 → 392,791 | 0.994× [0.984, 0.997] | 57,217 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 235 → 235 | 1.000× [0.996, 1.004] | 241 → 239 | 1.004× [0.926, 1.021] | 209 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,469 → 18,406 | 0.997× [0.996, 0.997] | 18,594 → 18,594 | 1.000× [0.993, 1.006] | 12,719 |
| Intervallo wall della telemetria | ms | 528,416 → 527,401 | 0.989× [0.965, 1.070] | 544,731 → 537,091 | 0.989× [0.969, 1.015] | 279,120 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 93,712 → 72,947 | 0.778× [0.778, 0.778] | 79,060 → 94,445 | 1.195× [1.195, 1.195] | 98,824 |
| Consolidamento | ms | 0 → 0 | — | 13,428 → 11,355 | 0.846× [0.846, 0.846] | 0 |
| Caricamento SQL | ms | 32,894 → 27,376 | 0.832× [0.832, 0.832] | 24,593 → 29,223 | 1.188× [1.188, 1.188] | 105,671 |
| Durata totale del caricamento | ms | 149,421 → 121,594 | 0.814× [0.814, 0.814] | 135,780 → 155,265 | 1.144× [1.144, 1.144] | 214,350 |
| Lettura del payload logico | GiB/s | 2,421 → 3,061 | 1.264× [1.264, 1.264] | 2,454 → 2,471 | 1.007× [1.007, 1.007] | 2,333 |
| Lettura logica con aperture e verifica | GiB/s | 1,923 → 2,472 | 1.285× [1.285, 1.285] | 1,938 → 1,962 | 1.013× [1.013, 1.013] | 1,829 |
| Scansione e materializzazione | ms | 12,907 → 10,207 | 0.791× [0.791, 0.791] | 12,734 → 12,647 | 0.993× [0.993, 0.993] | 13,394 |
| Aperture durante scansione | µs | 334,708 → 273,333 | 0.817× [0.817, 0.817] | 285,459 → 281,291 | 0.985× [0.985, 0.985] | 607,500 |
| Durata totale della scansione | ms | 16,248 → 12,641 | 0.778× [0.778, 0.778] | 16,126 → 15,924 | 0.988× [0.988, 0.988] | 17,083 |
| Preparazione | ms | 22,702 → 21,196 | 0.934× [0.934, 0.934] | 18,625 → 20,170 | 1.083× [1.083, 1.083] | 9,361 |
| Verifica dei risultati | ms | 2,927 → 2,113 | 0.722× [0.722, 0.722] | 3,026 → 2,910 | 0.961× [0.961, 0.961] | 2,617 |
| Durata totale del carico | ms | 165,669 → 134,235 | 0.810× [0.810, 0.810] | 151,905 → 171,190 | 1.127× [1.127, 1.127] | 231,433 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | MiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 36,219 → 36,219 | 1.000× [1.000, 1.000] | 36,266 → 36,266 | 1.000× [1.000, 1.000] | 32,133 |
| File principale | MiB | 36,219 → 36,219 | 1.000× [1.000, 1.000] | 36,266 → 36,266 | 1.000× [1.000, 1.000] | 32,133 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,875 → 3,875 | 1.000× [1.000, 1.000] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Potenza media attribuita | W | 0,4689 → 0,6591 | 1.406× [1.406, 1.406] | 0,5748 → 0,5297 | 0.922× [0.922, 0.922] | 1,0130 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 53 → 51 | 0.962× [0.962, 0.962] | 65 → 69 | 1.062× [1.062, 1.062] | 33 |
| CPU totale per riga logica del carico | ns/riga | 491.140,62 → 362.378,91 | 0.738× [0.738, 0.738] | 400.613,28 → 467.605,47 | 1.167× [1.167, 1.167] | 734.945,31 |
| CPU di sistema | ms | 81,743 → 52,024 | 0.636× [0.636, 0.636] | 61,537 → 76,945 | 1.250× [1.250, 1.250] | 164,343 |
| CPU totale | ms | 125,732 → 92,769 | 0.738× [0.738, 0.738] | 102,557 → 119,707 | 1.167× [1.167, 1.167] | 188,146 |
| CPU utente | ms | 43,989 → 40,745 | 0.926× [0.926, 0.926] | 41,020 → 42,762 | 1.042× [1.042, 1.042] | 23,803 |
| Occupazione CPU del processo | % | 75,89 → 69,11 | 0.911× [0.911, 0.911] | 67,51 → 69,93 | 1.036× [1.036, 1.036] | 81,30 |
| RSS corrente a fine telemetria | MiB | 56,578 → 55,719 | 0.985× [0.985, 0.985] | 55,734 → 55,734 | 1.000× [1.000, 1.000] | 45,312 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 140,430 → 140,430 | 1.000× [1.000, 1.000] | 140,512 → 140,512 | 1.000× [1.000, 1.000] | 65,133 |
| Velocità di scrittura attribuita | GiB/s | 0,828 → 1,022 | 1.234× [1.234, 1.234] | 0,903 → 0,802 | 0.887× [0.887, 0.887] | 0,275 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,486 → 2,831 | 1.139× [1.139, 1.139] | 2,794 → 2,902 | 1.039× [1.039, 1.039] | 7,502 |
| Energia attribuita | mJ | 77,678 → 88,477 | 1.139× [1.139, 1.139] | 87,309 → 90,682 | 1.039× [1.039, 1.039] | 234,438 |
| Energia attribuita per riga logica del carico | nJ/riga | 303.429,09 → 345.611,61 | 1.139× [1.139, 1.139] | 341.049,41 → 354.227,45 | 1.039× [1.039, 1.039] | 915.771,65 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.275 → 3.220 | 0.983× [0.983, 0.983] | 3.221 → 3.222 | 1.000× [1.000, 1.000] | 2.564 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 56,578 → 55,719 | 0.985× [0.985, 0.985] | 55,734 → 55,734 | 1.000× [1.000, 1.000] | 45,328 |
| Intervallo wall della telemetria | ms | 165,669 → 134,235 | 0.810× [0.810, 0.810] | 151,905 → 171,190 | 1.127× [1.127, 1.127] | 231,433 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 3,070 → 2,881 | 0.939× [0.939, 0.939] | 2,812 → 5,226 | 1.858× [1.858, 1.858] | 3,072 |
| Consolidamento | ms | 0 → 0 | — | 374,177 → 426,821 | 1.141× [1.141, 1.141] | 0 |
| Caricamento SQL | s | 0,904 → 0,895 | 0.990× [0.990, 0.990] | 0,884 → 0,888 | 1.004× [1.004, 1.004] | 3,290 |
| Durata totale del caricamento | s | 4,656 → 4,422 | 0.950× [0.950, 0.950] | 4,749 → 7,235 | 1.524× [1.524, 1.524] | 6,688 |
| Lettura del payload logico | GiB/s | 3,306 → 3,780 | 1.143× [1.143, 1.143] | 3,368 → 3,058 | 0.908× [0.908, 0.908] | 3,281 |
| Lettura logica con aperture e verifica | GiB/s | 2,529 → 2,872 | 1.136× [1.136, 1.136] | 2,568 → 2,307 | 0.898× [0.898, 0.898] | 2,431 |
| Scansione e materializzazione | ms | 302,437 → 264,547 | 0.875× [0.875, 0.875] | 296,941 → 326,979 | 1.101× [1.101, 1.101] | 304,813 |
| Aperture durante scansione | ms | 8,851 → 8,010 | 0.905× [0.905, 0.905] | 8,819 → 10,187 | 1.155× [1.155, 1.155] | 16,195 |
| Durata totale della scansione | ms | 395,419 → 348,195 | 0.881× [0.881, 0.881] | 389,376 → 433,494 | 1.113× [1.113, 1.113] | 411,356 |
| Preparazione | ms | 680,353 → 643,780 | 0.946× [0.946, 0.946] | 676,127 → 691,884 | 1.023× [1.023, 1.023] | 309,826 |
| Verifica dei risultati | ms | 81,824 → 73,825 | 0.902× [0.902, 0.902] | 81,384 → 93,721 | 1.152× [1.152, 1.152] | 78,150 |
| Durata totale del carico | s | 5,052 → 4,771 | 0.944× [0.944, 0.944] | 5,138 → 7,668 | 1.492× [1.492, 1.492] | 7,099 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | GiB | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,133 | 1.000× [1.000, 1.000] | 1,004 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,133 | 1.000× [1.000, 1.000] | 1,004 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,875 → 3,875 | 1.000× [1.000, 1.000] | 2,026 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Potenza media attribuita | W | 0,5437 → 0,5717 | 1.051× [1.051, 1.051] | 0,5314 → 0,3579 | 0.673× [0.673, 0.673] | 1,0214 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.643 → 1.658 | 1.009× [1.009, 1.009] | 2.052 → 2.090 | 1.019× [1.019, 1.019] | 975 |
| CPU totale per riga logica del carico | ns/riga | 432.630,00 → 423.773,68 | 0.980× [0.980, 0.980] | 418.440,55 → 423.418,82 | 1.012× [1.012, 1.012] | 701.693,24 |
| CPU di sistema | s | 2,208 → 2,153 | 0.975× [0.975, 0.975] | 2,102 → 2,121 | 1.009× [1.009, 1.009] | 5,031 |
| CPU totale | s | 3,544 → 3,472 | 0.980× [0.980, 0.980] | 3,428 → 3,469 | 1.012× [1.012, 1.012] | 5,748 |
| CPU utente | s | 1,336 → 1,319 | 0.987× [0.987, 0.987] | 1,326 → 1,348 | 1.017× [1.017, 1.017] | 0,717 |
| Occupazione CPU del processo | % | 70,16 → 72,77 | 1.037× [1.037, 1.037] | 66,71 → 45,23 | 0.678× [0.678, 0.678] | 80,97 |
| RSS corrente a fine telemetria | MiB | 56,547 → 56,500 | 0.999× [0.999, 0.999] | 57,062 → 56,500 | 0.990× [0.990, 0.990] | 45,734 |
| Byte letti attribuiti dal sistema | KiB | 176 → 0 | 0.000× [0.000, 0.000] | 0 → 0 | — | 48 |
| Velocità di lettura attribuita | KiB/s | 34,841 → 0 | 0.000× [0.000, 0.000] | 0 → 0 | — | 6,761 |
| Byte scritti attribuiti dal sistema | GiB | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 889,583 → 941,983 | 1.059× [1.059, 1.059] | 875,107 → 586,348 | 0.670× [0.670, 0.670] | 293,516 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,747 → 2,727 | 0.993× [0.993, 0.993] | 2,731 → 2,744 | 1.005× [1.005, 1.005] | 7,251 |
| Energia attribuita | J | 2,747 → 2,727 | 0.993× [0.993, 0.993] | 2,731 → 2,744 | 1.005× [1.005, 1.005] | 7,251 |
| Energia attribuita per riga logica del carico | nJ/riga | 335.267,18 → 332.910,88 | 0.993× [0.993, 0.993] | 333.319,56 → 334.991,39 | 1.005× [1.005, 1.005] | 885.145,79 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.273 → 3.271 | 0.999× [0.999, 0.999] | 3.306 → 3.270 | 0.989× [0.989, 0.989] | 2.873 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 7 |
| Picco RSS del processo a fine telemetria | MiB | 56,547 → 56,500 | 0.999× [0.999, 0.999] | 57,062 → 56,500 | 0.990× [0.990, 0.990] | 45,750 |
| Intervallo wall della telemetria | s | 5,052 → 4,771 | 0.944× [0.944, 0.944] | 5,138 → 7,668 | 1.492× [1.492, 1.492] | 7,099 |

## Campagne mirate complete

### Bulk staged-owner release and automatic large COW

Matched single-writer transactions on 30 nonnullable integer columns. Each source and option
has three fresh-process observations at each of 10,000, 100,000, 400,000 and 1,000,000 rows.
All cells are checked after the explicit checkpoint and reopen. The external reference uses
its existing matched durable WAL setup. The prior and candidate default, and both explicit COW
options, are measured in matched pairs. The candidate forced-ordinary control disables automatic COW.
Times and memory are medians, with acknowledgement and checkpoint shown independently.
The complete durable interval includes both operations and their intervening extent check.
RSS is the process high-water mark at the end of the timed interval, including setup; verification
and reopen occur afterward. Requested retirement remains part of the complete durable cost.

| Rows | Arm | Load (ms) | Acknowledgement (ms) | Checkpoint (ms) | Durable (ms) | Total (ms) | Reopen (ms) |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 10,000 | prior-default | 30.490 | 22.685 | 0.001 | 22.691 | 53.526 | 0.221 |
| 10,000 | candidate-default | 31.156 | 24.054 | 0.001 | 24.058 | 54.587 | 0.216 |
| 10,000 | candidate-ordinary | 31.275 | 21.631 | 0.000 | 21.635 | 52.616 | 0.217 |
| 10,000 | prior-cow | 31.086 | 22.613 | 0.001 | 22.618 | 53.741 | 0.207 |
| 10,000 | candidate-cow | 30.818 | 21.826 | 0.001 | 21.834 | 52.660 | 0.207 |
| 10,000 | reference | 29.770 | 10.407 | 6.045 | 16.457 | 46.227 | 0.502 |
| 100,000 | prior-default | 285.454 | 83.748 | 0.001 | 83.773 | 369.681 | 0.299 |
| 100,000 | candidate-default | 286.906 | 72.221 | 0.001 | 72.237 | 359.191 | 0.235 |
| 100,000 | candidate-ordinary | 285.936 | 87.366 | 0.001 | 87.386 | 373.336 | 0.296 |
| 100,000 | prior-cow | 283.633 | 77.548 | 0.001 | 77.567 | 361.443 | 0.256 |
| 100,000 | candidate-cow | 285.355 | 75.151 | 0.001 | 75.178 | 360.309 | 0.286 |
| 100,000 | reference | 328.250 | 8.878 | 25.107 | 34.120 | 366.177 | 0.534 |
| 400,000 | prior-default | 1,134.350 | 274.721 | 0.001 | 274.743 | 1,396.619 | 0.324 |
| 400,000 | candidate-default | 1,146.708 | 227.142 | 0.001 | 227.171 | 1,370.031 | 0.262 |
| 400,000 | candidate-ordinary | 1,142.033 | 259.473 | 0.001 | 259.507 | 1,395.389 | 0.289 |
| 400,000 | prior-cow | 1,128.716 | 245.508 | 0.001 | 245.533 | 1,380.065 | 0.297 |
| 400,000 | candidate-cow | 1,135.622 | 247.385 | 0.001 | 247.409 | 1,379.938 | 0.313 |
| 400,000 | reference | 1,326.709 | 9.474 | 63.795 | 72.312 | 1,398.027 | 0.656 |
| 1,000,000 | prior-default | 2,803.213 | 693.677 | 0.003 | 693.712 | 3,502.325 | 0.318 |
| 1,000,000 | candidate-default | 2,856.124 | 555.284 | 0.001 | 555.306 | 3,421.665 | 0.304 |
| 1,000,000 | candidate-ordinary | 2,919.035 | 654.510 | 0.002 | 654.531 | 3,553.733 | 0.296 |
| 1,000,000 | prior-cow | 2,805.688 | 559.012 | 0.001 | 559.044 | 3,364.418 | 0.328 |
| 1,000,000 | candidate-cow | 2,865.151 | 574.252 | 0.001 | 574.286 | 3,445.590 | 0.298 |
| 1,000,000 | reference | 3,329.117 | 9.538 | 135.250 | 144.821 | 3,477.656 | 0.662 |

| Rows | Arm | Peak RSS (MiB) | Retained WAL (bytes) | Process-attributed durable interval writes (MiB) | Main file (MiB) |
| ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | prior-default | 11.516 | 0 | 5.512 | 1.453 |
| 10,000 | candidate-default | 11.578 | 0 | 5.512 | 1.453 |
| 10,000 | candidate-ordinary | 11.531 | 0 | 5.512 | 1.453 |
| 10,000 | prior-cow | 11.609 | 0 | 4.168 | 1.453 |
| 10,000 | candidate-cow | 11.562 | 0 | 4.168 | 1.453 |
| 10,000 | reference | 8.078 | 968,232 | 1.848 | 0.918 |
| 100,000 | prior-default | 13.953 | 0 | 52.902 | 16.344 |
| 100,000 | candidate-default | 13.938 | 0 | 52.902 | 16.344 |
| 100,000 | candidate-ordinary | 13.953 | 0 | 52.902 | 16.344 |
| 100,000 | prior-cow | 13.875 | 0 | 36.645 | 16.344 |
| 100,000 | candidate-cow | 13.953 | 0 | 36.645 | 16.344 |
| 100,000 | reference | 9.375 | 11,840,912 | 14.520 | 11.227 |
| 400,000 | prior-default | 14.016 | 0 | 220.312 | 70.359 |
| 400,000 | candidate-default | 14.062 | 0 | 149.957 | 70.359 |
| 400,000 | candidate-ordinary | 14.094 | 0 | 220.312 | 70.359 |
| 400,000 | prior-cow | 13.953 | 0 | 149.957 | 70.359 |
| 400,000 | candidate-cow | 14.031 | 0 | 149.957 | 70.359 |
| 400,000 | reference | 9.469 | 50,564,792 | 56.188 | 47.941 |
| 1,000,000 | prior-default | 14.031 | 0 | 547.191 | 178.422 |
| 1,000,000 | candidate-default | 14.016 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-ordinary | 14.031 | 0 | 547.191 | 178.422 |
| 1,000,000 | prior-cow | 13.922 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-cow | 14.047 | 0 | 368.617 | 178.422 |
| 1,000,000 | reference | 9.672 | 128,008,432 | 123.469 | 121.367 |

| Rows | Candidate arm | Paired acknowledgement ratio | Paired durable ratio | Paired peak RSS ratio | Paired commit write ratio |
| ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | candidate-default | 1.083 | 1.083 | 1.007 | 1.000 |
| 10,000 | candidate-ordinary | 0.940 | 0.940 | 1.001 | 1.000 |
| 10,000 | candidate-cow | 0.965 | 0.965 | 0.995 | 1.000 |
| 100,000 | candidate-default | 0.862 | 0.862 | 0.999 | 1.000 |
| 100,000 | candidate-ordinary | 1.007 | 1.007 | 0.999 | 1.000 |
| 100,000 | candidate-cow | 0.980 | 0.980 | 1.005 | 1.000 |
| 400,000 | candidate-default | 0.831 | 0.831 | 1.001 | 0.681 |
| 400,000 | candidate-ordinary | 0.944 | 0.945 | 1.008 | 1.000 |
| 400,000 | candidate-cow | 0.998 | 0.998 | 1.008 | 1.000 |
| 1,000,000 | candidate-default | 0.798 | 0.798 | 1.002 | 0.674 |
| 1,000,000 | candidate-ordinary | 0.944 | 0.944 | 1.007 | 1.000 |
| 1,000,000 | candidate-cow | 1.027 | 1.027 | 1.009 | 1.000 |

Ratios are medians of repetition-matched candidate divided by prior observations.
Raw observations, exact commands, executable identities and native environment are retained.
The candidate forced ordinary is paired with the prior default. Native metadata policy and storage
bytes are qualified separately by the native fault witness. Physical media
durability qualification is independent of these local performance observations.

### Pubblicazione raggruppata di UPDATE e DELETE sulla stessa tabella

Una tabella di tre BIGINT, 32 mutazioni alternate DELETE e UPDATE su intervalli disgiunti di sei chiavi (tre presenti e tre assenti), 3 ripetizioni appaiate.
La tabella riporta le mediane delle osservazioni e dei quantili calcolati per ripetizione.
I retry sono serializzati e misurati dopo il completamento di tutti i primi tentativi.
I writer alternano DELETE e UPDATE. Lo scenario stale inserisce e cancella una riga indipendente
dopo ogni tornata di preparazione, prima del commit. Il riferimento usa il proprio gate di scrittura
seriale; le mutazioni e gli oracoli restano equivalenti. Le misure iniziano su catalogo riaperto e
comprendono la preparazione, le mutazioni strutturali, l'acknowledgement e il checkpoint finale.
Il profilo group-deferred abilita anche COW per il fallback fuori dalla finestra del redo differito.
RSS di picco del processo fino al checkpoint, inclusa la costruzione del fixture; la verifica completa
della tabella avviene fuori dal tempo misurato e viene ripetuta dopo riapertura.

| Righe | Writer | Scenario | Profilo | Submission→ack P50 (ms) | Commit P95 (ms) | Mutazioni/s prima del checkpoint | Mutazioni/s completi | Checkpoint (ms) | RSS picco (MiB) | Conflitti | Generazioni principali | WAL pre-checkpoint (KiB) |
| ---: | ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10000 | 1 | steady | prior-group-cow | 11.606 | 15.060 | 81.75 | 81.74 | 0.002 | 10.45 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-cow | 11.842 | 13.585 | 79.37 | 79.35 | 0.001 | 10.48 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-deferred | 4.752 | 15.937 | 167.23 | 158.20 | 11.796 | 10.47 | 0 | 32 | 320.00 |
| 10000 | 1 | steady | reference | 3.993 | 4.022 | 247.89 | 239.91 | 4.307 | 7.03 | 0 | — | 132.80 |
| 10000 | 1 | stale | prior-group-cow | 12.000 | 13.902 | 28.13 | 28.13 | 0.002 | 10.69 | 16 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-cow | 12.072 | 13.968 | 27.86 | 27.86 | 0.002 | 10.75 | 0 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-deferred | 6.003 | 16.826 | 49.04 | 48.31 | 9.823 | 10.72 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | reference | 3.935 | 4.016 | 85.99 | 84.99 | 4.328 | 7.03 | 0 | — | 390.30 |
| 10000 | 8 | steady | prior-group-cow | 30.203 | 47.715 | 122.48 | 122.45 | 0.002 | 11.33 | 12 | 20 | 0.00 |
| 10000 | 8 | steady | candidate-group-cow | 12.837 | 16.165 | 521.25 | 521.18 | 0.001 | 10.77 | 0 | 4 | 0.00 |
| 10000 | 8 | steady | candidate-group-deferred | 6.002 | 7.757 | 992.12 | 743.29 | 10.747 | 10.84 | 0 | 4 | 464.00 |
| 10000 | 8 | steady | reference | 29.923 | 4.000 | 257.28 | 249.53 | 3.864 | 7.78 | 0 | — | 132.80 |
| 10000 | 8 | stale | prior-group-cow | 16.185 | 48.058 | 89.05 | 89.03 | 0.002 | 11.48 | 16 | 20 | 0.00 |
| 10000 | 8 | stale | candidate-group-cow | 16.013 | 17.030 | 194.24 | 194.23 | 0.001 | 11.34 | 0 | 4 | 0.00 |
| 10000 | 8 | stale | candidate-group-deferred | 8.807 | 9.044 | 353.10 | 312.71 | 10.715 | 11.02 | 0 | 4 | 368.00 |
| 10000 | 8 | stale | reference | 31.927 | 4.122 | 195.45 | 190.96 | 4.413 | 7.81 | 0 | — | 164.99 |
| 100000 | 1 | steady | prior-group-cow | 11.799 | 13.514 | 78.53 | 78.52 | 0.002 | 14.50 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-cow | 11.912 | 15.495 | 75.00 | 74.98 | 0.002 | 14.61 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-deferred | 4.768 | 15.845 | 155.40 | 147.54 | 11.852 | 14.39 | 0 | 32 | 320.00 |
| 100000 | 1 | steady | reference | 3.875 | 4.176 | 267.75 | 258.64 | 4.192 | 8.78 | 0 | — | 128.78 |
| 100000 | 1 | stale | prior-group-cow | 11.902 | 13.087 | 28.44 | 28.44 | 0.002 | 14.83 | 16 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-cow | 11.195 | 12.907 | 28.60 | 28.60 | 0.001 | 14.86 | 0 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-deferred | 4.973 | 15.977 | 55.39 | 54.47 | 10.925 | 14.89 | 0 | 32 | 224.00 |
| 100000 | 1 | stale | reference | 3.973 | 4.030 | 85.82 | 84.35 | 6.507 | 8.81 | 0 | — | 394.33 |
| 100000 | 8 | steady | prior-group-cow | 28.866 | 44.871 | 127.23 | 127.22 | 0.001 | 15.27 | 12 | 20 | 0.00 |
| 100000 | 8 | steady | candidate-group-cow | 12.094 | 14.494 | 419.89 | 419.83 | 0.001 | 15.03 | 0 | 4 | 0.00 |
| 100000 | 8 | steady | candidate-group-deferred | 5.992 | 16.091 | 505.93 | 451.02 | 7.692 | 14.92 | 0 | 4 | 208.00 |
| 100000 | 8 | steady | reference | 31.939 | 4.023 | 242.16 | 235.36 | 3.818 | 9.52 | 0 | — | 128.78 |
| 100000 | 8 | stale | prior-group-cow | 15.938 | 45.011 | 88.50 | 88.49 | 0.001 | 15.73 | 16 | 20 | 0.00 |
| 100000 | 8 | stale | candidate-group-cow | 15.098 | 16.059 | 180.47 | 180.44 | 0.000 | 15.28 | 0 | 4 | 0.00 |
| 100000 | 8 | stale | candidate-group-deferred | 8.126 | 18.975 | 270.45 | 246.09 | 11.730 | 15.23 | 0 | 4 | 288.00 |
| 100000 | 8 | stale | reference | 31.980 | 4.022 | 197.31 | 192.64 | 3.900 | 9.50 | 0 | — | 160.97 |

Le generazioni delle mutazioni principali escludono le due mutazioni strutturali di ogni tornata stale. Il throughput
delle sole mutazioni principali comprende comunque quelle mutazioni; la tabella CSV riporta anche il throughput di
tutte le mutazioni. Le latenze per commit del riferimento e di GlifiStore hanno confini distinti
perché il riferimento esegue il proprio BEGIN/mutazione dentro l'attesa serializzata di submission.
Il rapporto appaiato usa ogni osservazione con la stessa coordinata e ripetizione.

### Checked BIGINT-pair index refinement, reopen profile

27 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these three scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

The original reopen profile issues no query after acknowledgement until the owner closes and reopens.

#### 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 12.0973 | 12.9880 | 11.6757 | 1.0706 | 1.1124 |
| reopen_ms | 0.2841 | 0.2387 | 0.4544 | 0.8284 | 0.5496 |
| hit_us | 17.0420 | 16.8545 | 5.8545 | 0.9804 | 2.8539 |
| miss_ms | 0.0022 | 0.0022 | 0.0051 | 0.9533 | 0.4129 |
| first_miss_ms | 0.1158 | 0.0936 | 0.0054 | 0.7853 | 17.4110 |
| later_miss_us | 1.7500 | 1.7920 | 4.9170 | 0.9766 | 0.3476 |
| update_prepare_ms | 1.8940 | 1.8067 | 0.0161 | 0.9929 | 121.5465 |
| update_durable_ms | 16.3456 | 16.1418 | 12.0454 | 0.9875 | 1.4089 |
| delete_prepare_ms | 1.5936 | 1.3680 | 0.0188 | 0.8500 | 75.4361 |
| delete_durable_ms | 11.4074 | 10.6500 | 11.9950 | 0.9344 | 0.8793 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5625 | 0.5000 | 0.0391 | 0.8889 | 12.8000 |
| peak_rss_mib | 8.6094 | 8.7188 | 7.0938 | 1.0145 | 1.2291 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.9258 | 0.8125 | 0.2070 | 0.8776 | 3.9245 |

#### 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 21.2760 | 19.1846 | 17.3822 | 0.8990 | 1.1004 |
| reopen_ms | 0.2004 | 0.2016 | 0.4258 | 0.9952 | 0.4684 |
| hit_us | 16.3130 | 15.3750 | 6.8335 | 0.9462 | 2.2847 |
| miss_ms | 0.0019 | 0.0020 | 0.0051 | 1.0558 | 0.4153 |
| first_miss_ms | 0.6058 | 0.5674 | 0.0054 | 0.9367 | 104.7055 |
| later_miss_us | 1.5420 | 1.6250 | 4.8750 | 0.9728 | 0.3333 |
| update_prepare_ms | 11.4363 | 11.6345 | 0.0162 | 1.0102 | 719.6476 |
| update_durable_ms | 17.9950 | 16.0587 | 10.1000 | 0.8924 | 1.5689 |
| delete_prepare_ms | 7.6673 | 7.9991 | 0.0140 | 1.0433 | 580.1257 |
| delete_durable_ms | 15.4250 | 10.4750 | 9.8822 | 0.6956 | 1.1032 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 2.0625 | 1.2500 | 0.2617 | 0.6061 | 4.7761 |
| peak_rss_mib | 10.5000 | 10.5625 | 7.4375 | 1.0060 | 1.4202 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 5.5312 | 3.7969 | 0.6367 | 0.6864 | 5.9632 |

#### 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 96.5202 | 97.2741 | 76.6282 | 1.0174 | 1.2659 |
| reopen_ms | 0.2480 | 0.2812 | 0.4820 | 0.9798 | 0.5835 |
| hit_us | 15.4580 | 15.2915 | 6.9375 | 0.9892 | 2.2252 |
| miss_ms | 0.0025 | 0.0035 | 0.0051 | 1.5887 | 0.6747 |
| first_miss_ms | 5.8245 | 5.7302 | 0.0080 | 0.9928 | 710.3794 |
| later_miss_us | 1.6250 | 1.8750 | 4.9580 | 1.1538 | 0.3782 |
| update_prepare_ms | 112.1852 | 110.2528 | 0.0208 | 0.9828 | 5,291.9627 |
| update_durable_ms | 46.8188 | 17.1505 | 10.8651 | 0.3506 | 1.5777 |
| delete_prepare_ms | 70.1688 | 70.2041 | 0.0157 | 1.0047 | 4,481.3051 |
| delete_durable_ms | 53.3534 | 14.4504 | 10.0118 | 0.2730 | 1.2832 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 17.0625 | 8.7500 | 2.8750 | 0.5128 | 3.0435 |
| peak_rss_mib | 14.3750 | 14.3750 | 9.5469 | 0.9989 | 1.5041 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 65.7695 | 41.0352 | 5.9141 | 0.6239 | 6.9386 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).

### Checked BIGINT-pair index refinement, canonical profile

27 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these three scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

This separate profile executes one first negative query immediately after the acknowledged seed, before closing its owner. The entire subsequent reopen and mutation sequence remains verified. Values must be compared within this profile because that extra query can warm persisted pages.

#### 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 193.5830 | 123.8750 | 16.9580 | 0.6433 | 7.3441 |
| load_ms | 12.9541 | 12.0156 | 12.2151 | 0.9320 | 0.9883 |
| reopen_ms | 0.2078 | 0.2071 | 0.4274 | 1.0070 | 0.4845 |
| hit_us | 14.5415 | 14.6250 | 5.7085 | 1.0043 | 2.5620 |
| miss_ms | 0.0017 | 0.0019 | 0.0050 | 1.1409 | 0.3800 |
| first_miss_ms | 0.0638 | 0.0828 | 0.0052 | 1.2979 | 15.7699 |
| later_miss_us | 1.4580 | 1.5420 | 4.9170 | 1.0882 | 0.3136 |
| update_prepare_ms | 1.5906 | 1.5925 | 0.0160 | 1.0152 | 101.1953 |
| update_durable_ms | 15.3448 | 15.3919 | 10.1668 | 1.0031 | 1.5139 |
| delete_prepare_ms | 1.1847 | 1.2440 | 0.0105 | 1.0298 | 118.5543 |
| delete_durable_ms | 11.7561 | 11.6596 | 11.1899 | 0.9917 | 1.0590 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5625 | 0.5000 | 0.0391 | 0.8889 | 12.8000 |
| peak_rss_mib | 8.6094 | 8.7031 | 7.0469 | 1.0109 | 1.2350 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.9258 | 0.8125 | 0.2070 | 0.8776 | 3.9245 |

#### 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 702.3750 | 112.7920 | 16.6670 | 0.1600 | 6.6374 |
| load_ms | 23.1380 | 21.2597 | 17.4947 | 0.9177 | 1.2152 |
| reopen_ms | 0.2095 | 0.2148 | 0.4353 | 1.0220 | 0.4804 |
| hit_us | 14.9375 | 15.3330 | 6.9375 | 1.0265 | 2.1262 |
| miss_ms | 0.0018 | 0.0019 | 0.0051 | 1.0709 | 0.3765 |
| first_miss_ms | 0.5306 | 0.6000 | 0.0055 | 1.1337 | 108.7045 |
| later_miss_us | 1.5830 | 1.5840 | 5.1250 | 1.0006 | 0.3091 |
| update_prepare_ms | 11.4550 | 12.2949 | 0.0143 | 1.0585 | 838.7508 |
| update_durable_ms | 18.4612 | 17.0153 | 9.9109 | 0.8892 | 1.7168 |
| delete_prepare_ms | 7.9372 | 8.4338 | 0.0140 | 1.0676 | 605.2649 |
| delete_durable_ms | 15.7859 | 11.5695 | 11.0060 | 0.7500 | 1.0456 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 2.0625 | 1.2500 | 0.2617 | 0.6061 | 4.7761 |
| peak_rss_mib | 10.5469 | 10.5312 | 7.4375 | 1.0000 | 1.4160 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 5.5312 | 3.7969 | 0.6367 | 0.6864 | 5.9632 |

#### 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 5,542.0830 | 142.8330 | 24.5000 | 0.0262 | 5.8299 |
| load_ms | 96.0189 | 107.4703 | 76.7419 | 1.1206 | 1.3891 |
| reopen_ms | 0.2475 | 0.2630 | 0.4875 | 1.0956 | 0.5395 |
| hit_us | 15.5420 | 15.7915 | 7.1040 | 1.0080 | 2.2229 |
| miss_ms | 0.0023 | 0.0024 | 0.0053 | 1.0266 | 0.4621 |
| first_miss_ms | 5.2755 | 5.8230 | 0.0087 | 1.0784 | 668.6906 |
| later_miss_us | 1.6250 | 1.8750 | 5.0830 | 1.1538 | 0.3689 |
| update_prepare_ms | 111.6453 | 121.8267 | 0.0200 | 1.0912 | 6,103.8483 |
| update_durable_ms | 48.1153 | 16.0326 | 11.8614 | 0.3553 | 1.3517 |
| delete_prepare_ms | 70.0334 | 78.6645 | 0.0160 | 1.1116 | 4,929.4737 |
| delete_durable_ms | 53.7522 | 13.6822 | 10.8957 | 0.2235 | 1.2053 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 17.0625 | 8.7500 | 2.8750 | 0.5128 | 3.0435 |
| peak_rss_mib | 14.3906 | 14.3750 | 9.5312 | 1.0000 | 1.5082 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 65.7695 | 41.0352 | 5.9141 | 0.6239 | 6.9386 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-canonical-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-canonical-summary.csv) · [Commands](pair-canonical-commands.jsonl) · [Environment](pair-canonical-environment.json).

### Checked projected dense ranges and independent JOIN pipelines

Three paired fresh read processes for each shape and arm. Fixture setup runs in separate processes.
Each read checks every ordered emitted BIGINT pair against its independent formula.
The first query is the first call on a newly opened owner; the host page cache is not cleared.
Warm latency is the median of seven calls per process, then the median of three process observations.
The narrow window returns 32 rows at varying input coordinates. The broad window returns every source row.
The original broad and narrow shape joins a six-lane derived source to two two-lane dimensions.
The projected JOIN control requires only its original id and bucket lanes. The direct ordered projection selects id and v2.
Peak RSS is measured within the read subprocess. I/O includes query scratch and other attributed writes.
Ratios are medians of the three paired ratios; lower latency, RSS and I/O ratios indicate smaller cost.

| Source rows | Shape | Indicator | Prior delta | Candidate delta | Reference | Candidate consolidated | Prior consolidated | Delta ratio | Consolidated ratio |
| ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1000 | narrow | cold_ms | 0.344958 | 0.350792 | 0.07375 | 0.469417 | 0.517208 | 1.01691 | 0.903488 |
| 1000 | narrow | warm_ms | 0.043834 | 0.038541 | 0.03025 | 0.082291 | 0.196416 | 0.879249 | 0.418963 |
| 1000 | narrow | reopen_ms | 0.232625 | 0.255625 | 0.727875 | 0.256333 | 0.237333 | 1.09887 | 1.03354 |
| 1000 | narrow | peak_rss_mib | 7.39062 | 7.3125 | 6.53125 | 7.57812 | 7.60938 | 0.989429 | 0.995918 |
| 1000 | narrow | current_rss_mib | 7.39062 | 7.3125 | 6.53125 | 7.57812 | 7.60938 | 0.989429 | 0.995918 |
| 1000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | broad | cold_ms | 1.50746 | 1.51179 | 0.414584 | 1.6555 | 1.57696 | 0.963999 | 1.01229 |
| 1000 | broad | warm_ms | 1.06812 | 1.04854 | 0.310292 | 1.15792 | 1.14962 | 0.998303 | 1.0063 |
| 1000 | broad | reopen_ms | 0.310583 | 0.323458 | 0.798084 | 0.308959 | 0.300666 | 1.09284 | 1.01982 |
| 1000 | broad | peak_rss_mib | 8.28125 | 8.34375 | 6.70312 | 8.48438 | 8.54688 | 1.00188 | 0.996344 |
| 1000 | broad | current_rss_mib | 8.28125 | 8.34375 | 6.70312 | 8.48438 | 8.54688 | 1.00188 | 0.996344 |
| 1000 | broad | disk_write_mib | 0.5 | 0.5 | 0 | 0.5 | 0.5 | 1 | 1 |
| 1000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | cold_ms | 0.366083 | 0.373083 | 0.086709 | 0.505209 | 0.517542 | 1.00148 | 0.967468 |
| 1000 | narrow_projected_join | warm_ms | 0.04 | 0.036583 | 0.02575 | 0.063542 | 0.136334 | 0.914575 | 0.468819 |
| 1000 | narrow_projected_join | reopen_ms | 0.27275 | 0.276208 | 0.829958 | 0.283208 | 0.276834 | 1.00092 | 1.02302 |
| 1000 | narrow_projected_join | peak_rss_mib | 7.3125 | 7.3125 | 6.53125 | 7.5625 | 7.51562 | 1.00214 | 1.00624 |
| 1000 | narrow_projected_join | current_rss_mib | 7.3125 | 7.3125 | 6.53125 | 7.5625 | 7.51562 | 1.00214 | 1.00624 |
| 1000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | cold_ms | 0.201833 | 0.207459 | 0.038625 | 0.270834 | 0.261625 | 0.966561 | 1.06152 |
| 1000 | narrow_ordered_projection | warm_ms | 0.080167 | 0.079875 | 0.013042 | 0.041041 | 0.120125 | 0.996358 | 0.343439 |
| 1000 | narrow_ordered_projection | reopen_ms | 0.22775 | 0.238834 | 0.721291 | 0.251375 | 0.247084 | 1.04596 | 1.02993 |
| 1000 | narrow_ordered_projection | peak_rss_mib | 6.82812 | 6.875 | 6.48438 | 7 | 6.95312 | 1.00915 | 1.00674 |
| 1000 | narrow_ordered_projection | current_rss_mib | 6.82812 | 6.875 | 6.48438 | 7 | 6.95312 | 1.00915 | 1.00674 |
| 1000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | cold_ms | 0.964083 | 0.939542 | 0.077208 | 1.3625 | 1.76021 | 0.984096 | 0.762444 |
| 10000 | narrow | warm_ms | 0.045167 | 0.039208 | 0.031 | 0.082042 | 1.39329 | 0.868067 | 0.0587255 |
| 10000 | narrow | reopen_ms | 0.249333 | 0.286625 | 0.743666 | 0.266333 | 0.238083 | 1.06183 | 1.08719 |
| 10000 | narrow | peak_rss_mib | 7.39062 | 7.39062 | 6.5625 | 7.64062 | 7.5625 | 0.995789 | 1.01033 |
| 10000 | narrow | current_rss_mib | 7.39062 | 7.39062 | 6.5625 | 7.64062 | 7.5625 | 0.995789 | 1.01033 |
| 10000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | broad | cold_ms | 10.9889 | 10.4362 | 3.28296 | 11.6329 | 11.6072 | 0.986619 | 1.00383 |
| 10000 | broad | warm_ms | 9.86296 | 9.77112 | 2.90396 | 10.3019 | 10.6267 | 0.974489 | 0.970799 |
| 10000 | broad | reopen_ms | 0.291875 | 0.315375 | 0.789042 | 0.353334 | 0.314209 | 1.08351 | 1.14441 |
| 10000 | broad | peak_rss_mib | 9.45312 | 9.42188 | 8.1875 | 9.65625 | 9.65625 | 0.995041 | 1 |
| 10000 | broad | current_rss_mib | 9.45312 | 9.42188 | 8.1875 | 9.65625 | 9.65625 | 0.995041 | 1 |
| 10000 | broad | disk_write_mib | 10.2812 | 10.2812 | 0 | 10.2812 | 10.2812 | 1 | 1 |
| 10000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | cold_ms | 0.982042 | 1.04592 | 0.081542 | 1.37888 | 1.281 | 0.970801 | 1.01155 |
| 10000 | narrow_projected_join | warm_ms | 0.039625 | 0.037417 | 0.029833 | 0.059541 | 0.895167 | 0.929539 | 0.0667375 |
| 10000 | narrow_projected_join | reopen_ms | 0.275666 | 0.283 | 0.8055 | 0.283375 | 0.254375 | 1.0198 | 1.114 |
| 10000 | narrow_projected_join | peak_rss_mib | 7.29688 | 7.34375 | 6.51562 | 7.5625 | 7.4375 | 1.00429 | 1.01681 |
| 10000 | narrow_projected_join | current_rss_mib | 7.29688 | 7.34375 | 6.51562 | 7.5625 | 7.4375 | 1.00429 | 1.01681 |
| 10000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | cold_ms | 0.875625 | 0.919084 | 0.04525 | 1.24867 | 1.24342 | 1.01331 | 1.01622 |
| 10000 | narrow_ordered_projection | warm_ms | 0.64125 | 0.649958 | 0.017333 | 0.041 | 0.935417 | 1.0101 | 0.043726 |
| 10000 | narrow_ordered_projection | reopen_ms | 0.245625 | 0.264834 | 0.8095 | 0.274625 | 0.274125 | 1.07632 | 1.04346 |
| 10000 | narrow_ordered_projection | peak_rss_mib | 6.79688 | 6.84375 | 6.5 | 7.01562 | 6.92188 | 1.0069 | 1.01354 |
| 10000 | narrow_ordered_projection | current_rss_mib | 6.79688 | 6.84375 | 6.5 | 7.01562 | 6.92188 | 1.0069 | 1.01354 |
| 10000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | cold_ms | 7.56238 | 7.63325 | 0.094083 | 11.1 | 15.4621 | 1.01691 | 0.719484 |
| 100000 | narrow | warm_ms | 0.045083 | 0.041917 | 0.030791 | 0.082917 | 13.6227 | 0.926966 | 0.00608669 |
| 100000 | narrow | reopen_ms | 0.283792 | 0.287375 | 0.8155 | 0.309583 | 0.294459 | 1.05445 | 1.03254 |
| 100000 | narrow | peak_rss_mib | 7.34375 | 7.35938 | 6.54688 | 7.60938 | 7.59375 | 1.00213 | 1 |
| 100000 | narrow | current_rss_mib | 7.34375 | 7.35938 | 6.54688 | 7.60938 | 7.59375 | 1.00213 | 1 |
| 100000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | broad | cold_ms | 90.0337 | 89.2532 | 33.438 | 95.6372 | 92.1227 | 0.991331 | 1.03815 |
| 100000 | broad | warm_ms | 84.5312 | 83.7009 | 30.1099 | 88.8086 | 92.0441 | 1.00155 | 0.966952 |
| 100000 | broad | reopen_ms | 0.34925 | 0.371208 | 0.81475 | 0.371625 | 0.311959 | 1.07015 | 1.197 |
| 100000 | broad | peak_rss_mib | 18.4688 | 18.4688 | 20.3906 | 18.6875 | 18.6719 | 1 | 1.00084 |
| 100000 | broad | current_rss_mib | 18.4688 | 18.4688 | 20.3906 | 18.6875 | 18.6719 | 1 | 1.00084 |
| 100000 | broad | disk_write_mib | 105.312 | 105.312 | 0 | 105.312 | 105.312 | 1 | 1 |
| 100000 | broad | disk_read_mib | 0.00390625 | 0.00390625 | 0 | 0 | 0.0078125 | — | 0 |
| 100000 | narrow_projected_join | cold_ms | 7.54104 | 7.51092 | 0.09275 | 10.4076 | 10.4529 | 0.990436 | 0.995667 |
| 100000 | narrow_projected_join | warm_ms | 0.04325 | 0.03875 | 0.029875 | 0.062208 | 8.4835 | 0.895954 | 0.00733282 |
| 100000 | narrow_projected_join | reopen_ms | 0.279333 | 0.301334 | 0.856584 | 0.301875 | 0.284542 | 1.02566 | 1.06092 |
| 100000 | narrow_projected_join | peak_rss_mib | 7.34375 | 7.32812 | 6.54688 | 7.54688 | 7.51562 | 0.997872 | 1 |
| 100000 | narrow_projected_join | current_rss_mib | 7.34375 | 7.32812 | 6.54688 | 7.54688 | 7.51562 | 0.997872 | 1 |
| 100000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | cold_ms | 6.87842 | 6.98496 | 0.04425 | 9.91929 | 9.96412 | 1.01141 | 1.01 |
| 100000 | narrow_ordered_projection | warm_ms | 6.38896 | 6.30783 | 0.014667 | 0.043792 | 9.03058 | 0.987302 | 0.00484231 |
| 100000 | narrow_ordered_projection | reopen_ms | 0.244709 | 0.248583 | 0.709584 | 0.261666 | 0.256375 | 1.01738 | 1.02064 |
| 100000 | narrow_ordered_projection | peak_rss_mib | 6.8125 | 6.84375 | 6.5 | 7.0625 | 6.9375 | 1.00459 | 1.01573 |
| 100000 | narrow_ordered_projection | current_rss_mib | 6.8125 | 6.84375 | 6.5 | 7.0625 | 6.9375 | 1.00459 | 1.01573 |
| 100000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |

### Diagnostica del caricamento consolidato da 1 GiB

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
