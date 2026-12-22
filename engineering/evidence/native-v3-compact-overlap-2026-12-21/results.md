# Qualificazione appaiata di concorrenza, commit e letture V3

355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `30ca77d2ab483967a78c1526266ab0fe849c64bd`. Manifesto candidato `e771c3ada4279a97b31f55ea8b410950427aedecebc758875d97dc97cd4a9620`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

I risultati originali appartengono al commit pubblicato `07b0ef413875d81167f2eb060b1f56134d8b42a4` e coincidono con la revisione sorgente locale `c10331cd26c2d4dcdd9d8b63ac368c1a7a302d6f`. I link identificano gli oggetti originali. Il [record della campagna](README.md) riporta i comandi `git show` per il recupero locale.

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 295.212,53 → 304.907,46 | 1.038× [0.988, 1.073] | 255.992,00 → 275.202,57 | 1.075× [1.025, 1.164] | 361.909,39 |
| Lettura completata · P50 | µs | 35,958 → 33,083 | 0.923× [0.911, 0.931] | 42,750 → 39,062 | 0.915× [0.901, 0.919] | 14,584 |
| Lettura completata · P99 | µs | 70,542 → 74,959 | 1.063× [0.838, 1.105] | 78,750 → 96,959 | 1.284× [0.782, 1.307] | 82,833 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 735,71 → 721,16 | 1.002× [0.950, 1.014] | 748,19 → 742,32 | 0.992× [0.991, 1.076] | 614,64 |
| Picco RSS del processo a fine telemetria | MiB | 10,781 → 10,438 | 0.967× [0.965, 0.970] | 13,797 → 12,391 | 0.897× [0.896, 0.910] | 8,188 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 62,06 → 60,90 | 0.981× [0.973, 1.005] | 59,49 → 61,49 | 1.034× [0.991, 1.042] | 248,31 |
| Operazioni completate, checkpoint finale incluso | op/s | 496,46 → 487,20 | 0.981× [0.973, 1.005] | 475,89 → 491,94 | 1.034× [0.991, 1.042] | 1.986,44 |
| Letture completate | op/s | 434,40 → 426,30 | 0.981× [0.973, 1.005] | 416,40 → 430,44 | 1.034× [0.991, 1.042] | 1.796,69 |
| Scrittura completata · P95 | ms | 17,036 → 18,038 | 1.061× [0.855, 1.175] | 17,058 → 19,943 | 1.104× [1.057, 1.169] | 4,027 |
| Lettura completata · P99 | ms | 91,750 → 0,393 | 0.004287× [0.003389, 0.009506] | 67,618 → 0,635 | 0.009386× [0.005538, 0.009774] | 0,134 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 11,82 → 8,64 | 0.712× [0.605, 0.922] | 13,98 → 9,44 | 0.661× [0.647, 0.675] | 8,63 |
| Picco RSS del processo a fine telemetria | MiB | 11,234 → 10,484 | 0.933× [0.926, 0.936] | 13,906 → 12,297 | 0.883× [0.881, 0.889] | 7,750 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 341.868,1 → 350.244,4 | 1.026× [1.020, 1.051] | 346.162,0 → 349.031,0 | 1.008× [0.999, 1.016] | 309.808,8 |
| Commit e checkpoint | ms | 902,535 → 665,607 | 0.766× [0.710, 0.778] | 913,105 → 670,399 | 0.734× [0.689, 0.754] | 108,295 |
| Righe durevoli | righe/s | 258.872,4 → 284.398,6 | 1.099× [1.069, 1.100] | 262.382,0 → 282.620,1 | 1.076× [1.067, 1.090] | 299.717,0 |
| Righe, tutte le fasi previste | righe/s | 258.872,4 → 284.398,6 | 1.099× [1.069, 1.100] | 175.995,9 → 202.033,0 | 1.149× [1.134, 1.158] | 299.717,0 |
| File principale | MiB | 354,984 → 193,188 | 0.544× [0.544, 0.544] | 743,922 → 323,125 | 0.434× [0.434, 0.434] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,894 → 3,775 | 0.641× [0.640, 0.641] | 12,232 → 6,718 | 0.549× [0.549, 0.551] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 14,656 → 14,625 | 0.998× [0.988, 1.000] | 15,438 → 15,344 | 0.993× [0.987, 0.997] | 11,938 |
| Riapertura | ms | 5,374 → 6,000 | 1.145× [0.556, 1.580] | 4,911 → 5,144 | 1.048× [0.924, 1.622] | 0,968 |
| SUM filtrata · prima chiamata | ms | 161,705 → 100,030 | 0.619× [0.572, 0.685] | 102,912 → 79,804 | 0.747× [0.730, 0.781] | 59,516 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 198,750 → 196,917 | 0.978× [0.930, 1.047] | 649,333 → 392,625 | 0.586× [0.538, 0.615] | 169,167 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,250 → 2,458 | 1.113× [0.800, 1.222] | 2,542 → 3,208 | 1.033× [0.843, 1.426] | 21,375 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 17,948 → 10,614 | 0.603× [0.566, 0.627] | 19,553 → 13,197 | 0.675× [0.648, 0.751] | 10,969 |
| Ordinamento non indicizzato · P50 | ms | 34,618 → 23,437 | 0.680× [0.664, 0.690] | 35,279 → 25,452 | 0.721× [0.680, 0.743] | 33,856 |
| JOIN e aggregazione · P50 | ms | 62,401 → 28,266 | 0.453× [0.449, 0.474] | 64,490 → 30,355 | 0.469× [0.468, 0.472] | 23,701 |
| JOIN di tre tabelle · P50 | µs | 123,416 → 114,042 | 0.924× [0.911, 0.953] | 214,333 → 202,250 | 0.924× [0.888, 0.994] | 45,583 |
| Funzione finestra di rango · P50 | µs | 101,625 → 90,042 | 0.886× [0.858, 0.907] | 133,583 → 124,292 | 0.931× [0.905, 0.945] | 129,167 |
| Picco RSS del processo a fine telemetria | MiB | 36,781 → 36,844 | 1.002× [1.002, 1.298] | 37,125 → 37,234 | 1.003× [1.002, 1.300] | 26,516 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 4,991 → 5,220 | 1.046× [1.046, 1.046] | 15,632 → 15,689 | 1.004× [1.004, 1.004] | 6,724 |
| Durata totale della scansione | s | 1,280 → 1,633 | 1.275× [1.275, 1.275] | 1,868 → 1,834 | 0.982× [0.982, 0.982] | 0,407 |
| Lettura logica con aperture e verifica | GiB/s | 0,781 → 0,613 | 0.784× [0.784, 0.784] | 0,535 → 0,545 | 1.018× [1.018, 1.018] | 2,458 |
| File principale | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 2,510 → 2,510 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,767 → 5,767 | 1.000× [1.000, 1.000] | 10,521 → 10,520 | 1.000× [1.000, 1.000] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 54,234 → 54,250 | 1.000× [1.000, 1.000] | 54,297 → 54,281 | 1.000× [1.000, 1.000] | 45,625 |
| Energia attribuita per GiB di payload logico | J/GiB | 3,418 → 3,419 | 1.000× [1.000, 1.000] | 6,141 → 6,106 | 0.994× [0.994, 0.994] | 7,152 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 12,708 |
| Operazioni completate (totale) | op/s | 63.834,43 → 73.109,77 | 1.130× [1.125, 1.149] | 48.537,33 → 53.690,80 | 1.108× [1.096, 1.120] | 249.806,79 |
| Letture completate | op/s | 63.834,43 → 73.109,77 | 1.130× [1.125, 1.149] | 48.537,33 → 53.690,80 | 1.108× [1.096, 1.120] | 249.806,79 |
| Lettura completata · frequenza di servizio | op/s | 64.782,90 → 74.341,28 | 1.134× [1.124, 1.150] | 49.020,63 → 54.270,30 | 1.110× [1.097, 1.118] | 264.406,81 |
| Preparazione | ms | 33,816 → 33,314 | 0.985× [0.939, 1.112] | 59,261 → 55,867 | 0.943× [0.933, 0.949] | 19,600 |
| Durata totale del carico | ms | 4,010 → 3,502 | 0.885× [0.871, 0.889] | 5,274 → 4,768 | 0.902× [0.893, 0.912] | 1,025 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 22,166 → 20,126 | 0.908× [0.901, 0.944] | 26,500 → 24,146 | 0.911× [0.851, 0.944] | 3,666 |
| Lettura completata · P95 | µs | 30,875 → 27,417 | 0.888× [0.851, 0.964] | 42,792 → 36,500 | 0.855× [0.832, 0.864] | 4,083 |
| Lettura completata · P99 | µs | 32,542 → 31,833 | 0.985× [0.927, 1.132] | 54,458 → 51,209 | 0.945× [0.913, 0.968] | 6,833 |
| Lettura completata · minimo dei campioni | µs | 0,875 → 0,833 | 0.952× [0.952, 1.000] | 0,916 → 0,875 | 0.955× [0.955, 1.000] | 3,500 |
| Lettura completata · massimo dei campioni | µs | 45,833 → 46,375 | 0.997× [0.942, 1.014] | 57,750 → 73,833 | 1.283× [1.224, 1.294] | 15,042 |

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
| Spazio allocato dal filesystem | MiB | 1,344 → 1,062 | 0.791× [0.791, 0.791] | 3,047 → 2,266 | 0.744× [0.744, 0.744] | 0,121 |
| File principale | MiB | 1,344 → 1,062 | 0.791× [0.791, 0.791] | 3,047 → 2,266 | 0.744× [0.744, 0.744] | 0,121 |
| Picco RSS | MiB | 9,641 → 9,188 | 0.953× [0.944, 0.962] | 11,688 → 10,281 | 0.882× [0.875, 0.882] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,2786 → 1,2994 | 1.011× [0.988, 1.025] | 1,2361 → 1,2500 | 1.011× [0.981, 1.051] | 1,3819 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1 → 2 | 2.000× [1.000, 2.000] | 2 → 2 | 1.000× [0.500, 2.000] | 1 |
| CPU di sistema | µs | 540 → 538 | 1.002× [0.908, 1.265] | 466 → 446 | 0.928× [0.919, 0.957] | 325 |
| CPU totale | ms | 4,058 → 3,524 | 0.885× [0.867, 0.888] | 5,311 → 4,808 | 0.900× [0.897, 0.914] | 1,045 |
| CPU utente | ms | 3,481 → 2,986 | 0.861× [0.831, 0.867] | 4,845 → 4,335 | 0.895× [0.894, 0.914] | 0,727 |
| Occupazione CPU del processo | % | 100,79 → 100,67 | 0.999× [0.996, 0.999] | 100,48 → 100,66 | 1.002× [0.998, 1.005] | 102,64 |
| RSS corrente a fine telemetria | MiB | 9,547 → 9,094 | 0.953× [0.943, 0.962] | 11,594 → 10,188 | 0.881× [0.874, 0.881] | 6,828 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,128 → 4,578 | 0.893× [0.878, 0.895] | 6,470 → 5,968 | 0.923× [0.885, 0.939] | 1,414 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 17 → 14 | 0.778× [0.765, 1.364] | 12 → 21 | 1.692× [1.500, 1.909] | 3 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,641 → 9,188 | 0.953× [0.944, 0.962] | 11,688 → 10,281 | 0.882× [0.875, 0.882] | 6,859 |
| Intervallo wall della telemetria | ms | 4,010 → 3,502 | 0.885× [0.871, 0.889] | 5,274 → 4,768 | 0.902× [0.893, 0.912] | 1,025 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 10,333 |
| Operazioni completate (totale) | op/s | 119.564,49 → 133.880,99 | 1.120× [1.120, 1.186] | 92.985,24 → 104.087,09 | 1.099× [1.096, 1.139] | 332.440,55 |
| Letture completate | op/s | 119.564,49 → 133.880,99 | 1.120× [1.120, 1.186] | 92.985,24 → 104.087,09 | 1.099× [1.096, 1.139] | 332.440,55 |
| Lettura completata · frequenza di servizio | op/s | 61.050,51 → 68.237,43 | 1.118× [1.117, 1.183] | 47.422,79 → 52.792,31 | 1.097× [1.090, 1.125] | 177.696,03 |
| Preparazione | ms | 34,348 → 33,205 | 0.967× [0.916, 1.207] | 55,345 → 54,873 | 0.991× [0.947, 1.045] | 18,160 |
| Durata totale del carico | ms | 4,282 → 3,824 | 0.893× [0.843, 0.893] | 5,506 → 4,919 | 0.910× [0.878, 0.912] | 1,540 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 29,688 → 26,542 | 0.885× [0.881, 0.915] | 38,166 → 34,334 | 0.897× [0.896, 0.900] | 4,230 |
| Lettura completata · P95 | µs | 31,875 → 28,500 | 0.894× [0.889, 0.897] | 43,250 → 36,875 | 0.854× [0.830, 0.867] | 11,833 |
| Lettura completata · P99 | µs | 33,834 → 36,375 | 0.921× [0.356, 1.105] | 52,208 → 50,417 | 0.964× [0.945, 0.987] | 17,042 |
| Lettura completata · minimo dei campioni | µs | 0,875 → 0,916 | 1.047× [0.909, 1.095] | 0,916 → 0,875 | 0.955× [0.908, 1.000] | 2,292 |
| Lettura completata · massimo dei campioni | µs | 97,875 → 89,458 | 0.891× [0.720, 0.914] | 135,792 → 119,417 | 0.880× [0.879, 0.913] | 32,791 |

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
| Spazio allocato dal filesystem | MiB | 1,344 → 1,062 | 0.791× [0.791, 0.791] | 3,047 → 2,266 | 0.744× [0.744, 0.744] | 0,121 |
| File principale | MiB | 1,344 → 1,062 | 0.791× [0.791, 0.791] | 3,047 → 2,266 | 0.744× [0.744, 0.744] | 0,121 |
| Picco RSS | MiB | 9,797 → 9,359 | 0.955× [0.948, 0.960] | 11,906 → 10,531 | 0.886× [0.882, 0.890] | 7,047 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 2,4221 → 2,4267 | 1.001× [0.899, 1.007] | 2,3697 → 2,3955 | 1.009× [1.008, 1.011] | 2,0156 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 4 → 5 | 1.000× [0.500, 1.500] | 4 → 4 | 1.000× [0.800, 1.333] | 121 |
| CPU di sistema | ms | 1,439 → 1,455 | 0.981× [0.862, 1.011] | 1,038 → 1,031 | 1.049× [0.955, 1.090] | 0,997 |
| CPU totale | ms | 8,508 → 7,620 | 0.896× [0.871, 0.896] | 10,914 → 9,814 | 0.914× [0.890, 0.919] | 2,851 |
| CPU utente | ms | 7,111 → 6,246 | 0.873× [0.873, 0.879] | 9,876 → 8,783 | 0.896× [0.883, 0.906] | 1,854 |
| Occupazione CPU del processo | % | 198,68 → 199,47 | 1.004× [1.003, 1.033] | 198,14 → 199,14 | 1.008× [1.005, 1.014] | 185,11 |
| RSS corrente a fine telemetria | MiB | 9,594 → 9,156 | 0.954× [0.947, 0.959] | 11,703 → 10,328 | 0.884× [0.880, 0.888] | 7,016 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 10,364 → 9,280 | 0.894× [0.758, 0.899] | 12,956 → 11,862 | 0.918× [0.888, 0.919] | 3,090 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 23 → 22 | 0.957× [0.957, 1.143] | 28 → 36 | 1.250× [1.161, 1.423] | 8 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,797 → 9,359 | 0.955× [0.948, 0.960] | 11,906 → 10,531 | 0.886× [0.882, 0.890] | 7,047 |
| Intervallo wall della telemetria | ms | 4,282 → 3,824 | 0.893× [0.843, 0.893] | 5,506 → 4,919 | 0.910× [0.878, 0.912] | 1,540 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 10,125 |
| Operazioni completate (totale) | op/s | 225.828,42 → 250.560,70 | 1.110× [1.078, 1.110] | 179.917,42 → 194.416,52 | 1.081× [1.055, 1.127] | 422.188,13 |
| Letture completate | op/s | 225.828,42 → 250.560,70 | 1.110× [1.078, 1.110] | 179.917,42 → 194.416,52 | 1.081× [1.055, 1.127] | 422.188,13 |
| Lettura completata · frequenza di servizio | op/s | 57.763,23 → 64.418,64 | 1.115× [1.085, 1.124] | 45.900,95 → 50.570,07 | 1.102× [1.059, 1.122] | 113.331,80 |
| Preparazione | ms | 31,703 → 31,803 | 1.003× [0.976, 1.037] | 57,120 → 54,813 | 0.990× [0.948, 1.018] | 17,913 |
| Durata totale del carico | ms | 4,534 → 4,087 | 0.901× [0.901, 0.928] | 5,692 → 5,267 | 0.925× [0.887, 0.948] | 2,425 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 30,958 → 27,292 | 0.883× [0.878, 0.886] | 39,042 → 35,000 | 0.895× [0.893, 0.896] | 6,917 |
| Lettura completata · P95 | µs | 32,750 → 29,459 | 0.900× [0.872, 0.905] | 44,167 → 39,083 | 0.885× [0.836, 0.957] | 20,292 |
| Lettura completata · P99 | µs | 37,750 → 40,125 | 1.065× [1.015, 1.088] | 54,875 → 75,958 | 1.408× [1.354, 1.411] | 28,417 |
| Lettura completata · minimo dei campioni | µs | 0,959 → 0,917 | 0.999× [0.916, 1.048] | 0,916 → 0,917 | 1.046× [0.875, 1.048] | 2,417 |
| Lettura completata · massimo dei campioni | µs | 104,667 → 95,208 | 0.887× [0.843, 0.971] | 153,166 → 135,083 | 0.882× [0.628, 0.958] | 38,416 |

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
| Spazio allocato dal filesystem | MiB | 1,344 → 1,062 | 0.791× [0.791, 0.791] | 3,047 → 2,266 | 0.744× [0.744, 0.744] | 0,121 |
| File principale | MiB | 1,344 → 1,062 | 0.791× [0.791, 0.791] | 3,047 → 2,266 | 0.744× [0.744, 0.744] | 0,121 |
| Picco RSS | MiB | 10,062 → 9,688 | 0.960× [0.960, 0.966] | 12,531 → 11,172 | 0.890× [0.890, 0.892] | 7,391 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,7744 → 4,7564 | 0.996× [0.991, 1.006] | 4,6939 → 4,6711 | 0.993× [0.965, 1.020] | 3,3558 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 17 → 20 | 1.176× [0.394, 1.692] | 17 → 19 | 1.118× [0.737, 3.083] | 619 |
| CPU di sistema | ms | 3,236 → 3,303 | 1.021× [1.006, 1.028] | 2,391 → 2,478 | 1.023× [1.022, 1.120] | 3,486 |
| CPU totale | ms | 17,940 → 16,111 | 0.898× [0.892, 0.921] | 22,490 → 20,469 | 0.910× [0.900, 0.939] | 7,682 |
| CPU utente | ms | 14,706 → 12,790 | 0.869× [0.867, 0.899] | 20,065 → 17,991 | 0.897× [0.886, 0.918] | 4,196 |
| Occupazione CPU del processo | % | 397,03 → 392,87 | 0.993× [0.990, 0.996] | 392,28 → 388,90 | 0.991× [0.983, 1.015] | 316,72 |
| RSS corrente a fine telemetria | MiB | 9,641 → 9,266 | 0.958× [0.958, 0.964] | 12,109 → 10,750 | 0.887× [0.886, 0.888] | 7,328 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 21,437 → 19,439 | 0.907× [0.898, 0.919] | 26,780 → 24,344 | 0.915× [0.905, 0.919] | 8,139 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 41 → 43 | 1.070× [1.049, 1.079] | 62 → 76 | 1.169× [1.161, 1.226] | 21 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,062 → 9,688 | 0.960× [0.960, 0.966] | 12,531 → 11,172 | 0.890× [0.890, 0.892] | 7,391 |
| Intervallo wall della telemetria | ms | 4,534 → 4,087 | 0.901× [0.901, 0.928] | 5,692 → 5,267 | 0.925× [0.887, 0.948] | 2,425 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 13,250 |
| Operazioni completate (totale) | op/s | 295.212,53 → 304.907,46 | 1.038× [0.988, 1.073] | 255.992,00 → 275.202,57 | 1.075× [1.025, 1.164] | 361.909,39 |
| Letture completate | op/s | 295.212,53 → 304.907,46 | 1.038× [0.988, 1.073] | 255.992,00 → 275.202,57 | 1.075× [1.025, 1.164] | 361.909,39 |
| Lettura completata · frequenza di servizio | op/s | 39.695,60 → 40.608,82 | 1.023× [1.008, 1.081] | 33.657,09 → 36.346,42 | 1.080× [1.025, 1.108] | 47.707,76 |
| Preparazione | ms | 31,826 → 29,957 | 0.943× [0.941, 0.978] | 57,780 → 56,769 | 0.994× [0.937, 1.046] | 20,036 |
| Durata totale del carico | ms | 6,937 → 6,717 | 0.964× [0.932, 1.012] | 8,000 → 7,442 | 0.930× [0.859, 0.975] | 5,659 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 35,958 → 33,083 | 0.923× [0.911, 0.931] | 42,750 → 39,062 | 0.915× [0.901, 0.919] | 14,584 |
| Lettura completata · P95 | µs | 54,333 → 53,500 | 1.006× [0.884, 1.033] | 64,958 → 61,917 | 0.953× [0.913, 1.013] | 58,541 |
| Lettura completata · P99 | µs | 70,542 → 74,959 | 1.063× [0.838, 1.105] | 78,750 → 96,959 | 1.284× [0.782, 1.307] | 82,833 |
| Lettura completata · minimo dei campioni | µs | 1,084 → 0,958 | 0.884× [0.807, 1.092] | 1 → 1 | 1.000× [0.862, 1.044] | 2,208 |
| Lettura completata · massimo dei campioni | µs | 213,583 → 193,250 | 0.905× [0.741, 1.141] | 249,250 → 250,875 | 0.986× [0.940, 1.079] | 142,792 |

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
| Spazio allocato dal filesystem | MiB | 1,344 → 1,062 | 0.791× [0.791, 0.791] | 3,047 → 2,266 | 0.744× [0.744, 0.744] | 0,121 |
| File principale | MiB | 1,344 → 1,062 | 0.791× [0.791, 0.791] | 3,047 → 2,266 | 0.744× [0.744, 0.744] | 0,121 |
| Picco RSS | MiB | 10,781 → 10,438 | 0.967× [0.965, 0.970] | 13,797 → 12,391 | 0.897× [0.896, 0.910] | 8,188 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 5,5088 → 5,3762 | 0.988× [0.926, 0.995] | 5,7794 → 5,7228 | 0.990× [0.969, 1.052] | 3,2540 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 614 → 717 | 1.164× [1.039, 1.355] | 473 → 548 | 1.155× [1.034, 1.317] | 1.768 |
| CPU di sistema | ms | 13,576 → 14,881 | 1.096× [1.032, 1.135] | 10,754 → 11,327 | 1.053× [1.029, 1.139] | 22,733 |
| CPU totale | ms | 49,968 → 48,083 | 0.962× [0.934, 0.977] | 59,330 → 55,242 | 0.925× [0.923, 0.966] | 34,720 |
| CPU utente | ms | 36,392 → 33,202 | 0.912× [0.896, 0.919] | 48,453 → 43,915 | 0.902× [0.894, 0.929] | 11,987 |
| Occupazione CPU del processo | % | 735,71 → 721,16 | 1.002× [0.950, 1.014] | 748,19 → 742,32 | 0.992× [0.991, 1.076] | 614,64 |
| RSS corrente a fine telemetria | MiB | 9,938 → 9,578 | 0.964× [0.962, 0.965] | 12,938 → 11,531 | 0.890× [0.889, 0.904] | 8,078 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 38,179 → 35,804 | 0.938× [0.927, 0.952] | 46,237 → 42,588 | 0.921× [0.904, 0.945] | 18,414 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 84 → 86 | 1.024× [0.988, 1.108] | 136 → 151 | 1.110× [1.074, 1.127] | 45 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,781 → 10,438 | 0.967× [0.965, 0.970] | 13,797 → 12,391 | 0.897× [0.896, 0.910] | 8,188 |
| Intervallo wall della telemetria | ms | 6,937 → 6,717 | 0.964× [0.932, 1.012] | 8,000 → 7,442 | 0.930× [0.859, 0.975] | 5,659 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,221 |
| Operazioni completate (totale) | op/s | 125,23 → 125,13 | 0.989× [0.973, 1.003] | 124,61 → 123,68 | 0.987× [0.985, 1.009] | 517,06 |
| Operazioni completate, checkpoint finale incluso | op/s | 125,23 → 125,13 | 0.989× [0.973, 1.003] | 124,61 → 123,68 | 0.987× [0.985, 1.009] | 501,05 |
| Scritture completate, checkpoint finale incluso | op/s | 62,62 → 62,57 | 0.989× [0.973, 1.003] | 62,31 → 61,84 | 0.987× [0.985, 1.009] | 250,53 |
| Letture completate | op/s | 62,62 → 62,57 | 0.989× [0.973, 1.003] | 62,31 → 61,84 | 0.987× [0.985, 1.009] | 258,53 |
| Lettura completata · frequenza di servizio | op/s | 62,62 → 35.529,22 | 567.362× [506.781, 664.650] | 62,31 → 29.539,53 | 475.689× [470.458, 481.098] | 184.748,97 |
| Preparazione | ms | 33,528 → 33,743 | 0.994× [0.976, 1.059] | 60,655 → 61,239 | 1.047× [1.005, 1.106] | 20,206 |
| Durata totale del carico | ms | 511,051 → 511,458 | 1.011× [0.997, 1.028] | 513,592 → 517,480 | 1.013× [0.992, 1.015] | 123,776 |
| Scritture completate | op/s | 62,62 → 62,57 | 0.989× [0.973, 1.003] | 62,31 → 61,84 | 0.987× [0.985, 1.009] | 258,53 |
| Scrittura completata · frequenza di servizio | op/s | 62,71 → 62,58 | 0.988× [0.971, 1.002] | 62,38 → 61,85 | 0.985× [0.981, 1.007] | 258,69 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 34,042 → 27,688 | 0.741× [0.479, 0.855] | 161,604 → 39,334 | 0.243× [0.00261, 0.384] | 4,083 |
| Lettura completata · P95 | ms | 97,966 → 0,069 | 0.0006638× [0.0006467, 0.0007013] | 63,965 → 0,089 | 0.001378× [0.000763, 0.001953] | 0,011 |
| Lettura completata · minimo dei campioni | µs | 1,375 → 1,292 | 0.940× [0.827, 0.944] | 3,333 → 1,125 | 0.338× [0.314, 0.714] | 3,750 |
| Lettura completata · massimo dei campioni | ms | 175,953 → 0,323 | 0.001836× [0.001235, 0.002586] | 160,181 → 0,321 | 0.002003× [0.0007154, 0.003886] | 0,031 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 15,986 → 16,000 | 1.001× [1.001, 1.062] | 15,992 → 16,007 | 1.002× [1.001, 1.060] | 3,967 |
| Scrittura completata · P95 | ms | 17,960 → 16,990 | 0.999× [0.946, 1.007] | 18,081 → 17,847 | 0.954× [0.950, 1.057] | 4,047 |
| Scrittura completata · minimo dei campioni | ms | 13,967 → 14,013 | 1.003× [1.003, 1.035] | 14,081 → 14,164 | 1.007× [0.865, 1.025] | 2,999 |
| Scrittura completata · massimo dei campioni | ms | 19,996 → 18,046 | 1.003× [0.850, 1.242] | 18,833 → 18,016 | 0.999× [0.957, 1.000] | 8,475 |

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
| Spazio allocato dal filesystem | MiB | 4,750 → 4,078 | 0.859× [0.856, 0.882] | 6,312 → 5,266 | 0.834× [0.808, 0.845] | 0,121 |
| File principale | MiB | 4,750 → 4,078 | 0.859× [0.856, 0.882] | 6,312 → 5,266 | 0.834× [0.808, 0.845] | 0,121 |
| Picco RSS | MiB | 10,219 → 9,719 | 0.944× [0.943, 0.960] | 12,312 → 10,766 | 0.878× [0.858, 0.885] | 6,938 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,711 → 1,992 | 1.165× [1.134, 1.169] | 1,287 → 1,543 | 1.199× [1.184, 1.237] | 3,645 |
| Potenza media attribuita | W | 0,0120 → 0,0130 | 0.699× [0.503, 1.334] | 0,0169 → 0,0100 | 0.636× [0.457, 1.089] | 0,0133 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 638 → 565 | 0.903× [0.855, 0.958] | 675 → 576 | 0.849× [0.848, 0.965] | 140 |
| CPU di sistema | ms | 25,476 → 23,653 | 0.934× [0.928, 1.242] | 24,616 → 26,929 | 1.060× [0.951, 1.117] | 5,230 |
| CPU totale | ms | 40,505 → 36,180 | 0.927× [0.889, 1.226] | 40,818 → 41,823 | 1.005× [0.972, 1.105] | 6,200 |
| CPU utente | ms | 15,029 → 12,968 | 0.914× [0.822, 1.200] | 15,023 → 14,910 | 1.014× [0.920, 1.084] | 0,983 |
| Occupazione CPU del processo | % | 7,93 → 7,16 | 0.930× [0.865, 1.213] | 8,01 → 7,93 | 0.990× [0.981, 1.091] | 5,01 |
| RSS corrente a fine telemetria | MiB | 10 → 9,562 | 0.949× [0.948, 0.964] | 12,125 → 10,609 | 0.883× [0.863, 0.885] | 6,891 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 15,899 → 15,886 | 0.989× [0.973, 1.003] | 15,820 → 15,701 | 0.987× [0.985, 1.009] | 3,566 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 6,147 → 6,565 | 0.697× [0.509, 1.372] | 8,672 → 5,185 | 0.631× [0.463, 1.106] | 1,642 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 52 → 49 | 1.096× [0.831, 1.128] | 45 → 55 | 1.222× [1.094, 1.225] | 3 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,219 → 9,719 | 0.944× [0.943, 0.960] | 12,312 → 10,766 | 0.878× [0.858, 0.885] | 6,938 |
| Intervallo wall della telemetria | ms | 511,051 → 511,458 | 1.011× [0.997, 1.028] | 513,592 → 517,480 | 1.013× [0.992, 1.015] | 123,776 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,373 |
| Operazioni completate (totale) | op/s | 240,37 → 248,77 | 1.016× [1.000, 1.054] | 245,70 → 245,91 | 1.010× [0.976, 1.017] | 997,46 |
| Operazioni completate, checkpoint finale incluso | op/s | 240,37 → 248,77 | 1.016× [1.000, 1.054] | 245,70 → 245,91 | 1.010× [0.976, 1.017] | 971,92 |
| Scritture completate, checkpoint finale incluso | op/s | 60,09 → 62,19 | 1.016× [1.000, 1.054] | 61,43 → 61,48 | 1.010× [0.976, 1.017] | 242,98 |
| Letture completate | op/s | 180,28 → 186,58 | 1.016× [1.000, 1.054] | 184,28 → 184,43 | 1.010× [0.976, 1.017] | 748,10 |
| Lettura completata · frequenza di servizio | op/s | 60,11 → 31.832,49 | 519.919× [453.941, 540.126] | 61,43 → 25.248,45 | 402.355× [398.189, 511.799] | 83.131,71 |
| Preparazione | ms | 35,312 → 34,022 | 0.971× [0.938, 1.017] | 60,439 → 58,943 | 0.975× [0.881, 0.975] | 23,145 |
| Durata totale del carico | ms | 532,511 → 514,522 | 0.984× [0.949, 1.000] | 520,959 → 520,514 | 0.990× [0.983, 1.024] | 128,326 |
| Scritture completate | op/s | 60,09 → 62,19 | 1.016× [1.000, 1.054] | 61,43 → 61,48 | 1.010× [0.976, 1.017] | 249,37 |
| Scrittura completata · frequenza di servizio | op/s | 60,22 → 62,20 | 1.014× [0.998, 1.052] | 61,49 → 61,49 | 1.008× [0.975, 1.014] | 249,52 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 89,708 → 32,166 | 0.317× [0.163, 0.373] | 401,375 → 40,771 | 0.102× [0.002197, 0.379] | 9,188 |
| Lettura completata · P95 | ms | 70,016 → 0,085 | 0.001219× [0.001207, 0.002413] | 63,068 → 0,169 | 0.002639× [0.001266, 0.002711] | 0,029 |
| Lettura completata · minimo dei campioni | µs | 3,542 → 1,250 | 0.370× [0.294, 0.400] | 3,500 → 1,125 | 0.321× [0.318, 0.889] | 2,917 |
| Lettura completata · massimo dei campioni | ms | 134,618 → 0,437 | 0.003444× [0.002595, 0.005007] | 77,279 → 0,476 | 0.005507× [0.00373, 0.006163] | 0,058 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 16,487 → 15,996 | 0.999× [0.939, 1.031] | 16,006 → 15,980 | 0.999× [0.995, 1.001] | 3,976 |
| Scrittura completata · P95 | ms | 19,004 → 17,023 | 0.950× [0.896, 1.050] | 17,921 → 17,879 | 1.054× [0.813, 1.227] | 4,903 |
| Scrittura completata · minimo dei campioni | ms | 13,994 → 13,982 | 0.996× [0.937, 1.057] | 14,969 → 14,103 | 0.939× [0.877, 1.074] | 3,031 |
| Scrittura completata · massimo dei campioni | ms | 21,064 → 21,910 | 1.092× [0.718, 1.092] | 19,055 → 17,996 | 1.059× [0.817, 1.205] | 8,391 |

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
| Spazio allocato dal filesystem | MiB | 4,797 → 4,078 | 0.850× [0.847, 0.861] | 6,422 → 5,266 | 0.820× [0.810, 0.824] | 0,121 |
| File principale | MiB | 4,797 → 4,078 | 0.850× [0.847, 0.861] | 6,422 → 5,266 | 0.820× [0.810, 0.824] | 0,121 |
| Picco RSS | MiB | 10,609 → 9,875 | 0.925× [0.922, 0.938] | 12,906 → 11,219 | 0.868× [0.867, 0.875] | 7,219 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,694 → 1,992 | 1.176× [1.161, 1.180] | 1,265 → 1,543 | 1.220× [1.214, 1.234] | 3,645 |
| Potenza media attribuita | W | 0,0106 → 0,0164 | 1.724× [0.866, 2.395] | 0,0146 → 0,0203 | 1.085× [0.950, 2.171] | 0,0207 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 782 → 585 | 0.735× [0.716, 0.795] | 809 → 583 | 0.764× [0.698, 0.765] | 211 |
| CPU di sistema | ms | 29,292 → 25,508 | 0.814× [0.632, 0.876] | 29,389 → 22,687 | 0.771× [0.728, 0.911] | 6,585 |
| CPU totale | ms | 51,515 → 40,126 | 0.714× [0.575, 0.847] | 51,619 → 35,955 | 0.710× [0.658, 0.843] | 8,280 |
| CPU utente | ms | 22,223 → 13,861 | 0.579× [0.501, 0.805] | 22,230 → 13,268 | 0.625× [0.570, 0.752] | 1,431 |
| Occupazione CPU del processo | % | 9,85 → 7,81 | 0.752× [0.585, 0.847] | 9,82 → 6,83 | 0.693× [0.670, 0.851] | 6,35 |
| RSS corrente a fine telemetria | MiB | 10,141 → 9,656 | 0.949× [0.937, 0.952] | 12,453 → 11,031 | 0.885× [0.885, 0.892] | 7,141 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 15,258 → 15,791 | 1.016× [1.000, 1.054] | 15,596 → 15,610 | 1.010× [0.976, 1.017] | 3,440 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,537 → 8,324 | 1.636× [0.865, 2.357] | 7,672 → 10,837 | 1.111× [0.940, 2.135] | 2,693 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 73 → 62 | 0.886× [0.808, 0.919] | 86 → 93 | 1.081× [1.023, 1.093] | 9 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,609 → 9,875 | 0.925× [0.922, 0.938] | 12,906 → 11,219 | 0.868× [0.867, 0.875] | 7,219 |
| Intervallo wall della telemetria | ms | 532,511 → 514,522 | 0.984× [0.949, 1.000] | 520,959 → 520,514 | 0.990× [0.983, 1.024] | 128,326 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,194 |
| Operazioni completate (totale) | op/s | 496,46 → 487,20 | 0.981× [0.973, 1.005] | 475,89 → 491,94 | 1.034× [0.991, 1.042] | 2.053,36 |
| Operazioni completate, checkpoint finale incluso | op/s | 496,46 → 487,20 | 0.981× [0.973, 1.005] | 475,89 → 491,94 | 1.034× [0.991, 1.042] | 1.986,44 |
| Scritture completate, checkpoint finale incluso | op/s | 62,06 → 60,90 | 0.981× [0.973, 1.005] | 59,49 → 61,49 | 1.034× [0.991, 1.042] | 248,31 |
| Letture completate | op/s | 434,40 → 426,30 | 0.981× [0.973, 1.005] | 416,40 → 430,44 | 1.034× [0.991, 1.042] | 1.796,69 |
| Lettura completata · frequenza di servizio | op/s | 63,45 → 21.126,25 | 309.900× [243.661, 344.573] | 59,59 → 18.435,20 | 309.367× [306.611, 316.932] | 42.796,34 |
| Preparazione | ms | 34,881 → 34,040 | 0.972× [0.966, 0.988] | 59,495 → 58,278 | 0.975× [0.955, 1.007] | 21,599 |
| Durata totale del carico | ms | 515,652 → 525,456 | 1.019× [0.995, 1.028] | 537,945 → 520,392 | 0.967× [0.960, 1.009] | 124,674 |
| Scritture completate | op/s | 62,06 → 60,90 | 0.981× [0.973, 1.005] | 59,49 → 61,49 | 1.034× [0.991, 1.042] | 256,67 |
| Scrittura completata · frequenza di servizio | op/s | 62,21 → 60,92 | 0.979× [0.969, 1.004] | 59,79 → 61,51 | 1.031× [0.987, 1.037] | 256,93 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | ms | 0,087 → 0,038 | 0.427× [0.002262, 0.489] | 16,029 → 0,045 | 0.002822× [0.002308, 0.358] | 0,014 |
| Lettura completata · P95 | ms | 61,980 → 0,157 | 0.003693× [0.002449, 0.003871] | 49,502 → 0,174 | 0.003512× [0.002814, 0.004256] | 0,077 |
| Lettura completata · P99 | ms | 91,750 → 0,393 | 0.004287× [0.003389, 0.009506] | 67,618 → 0,635 | 0.009386× [0.005538, 0.009774] | 0,134 |
| Lettura completata · minimo dei campioni | µs | 3,625 → 1,375 | 0.379× [0.318, 0.634] | 3,500 → 1,375 | 0.393× [0.289, 0.437] | 2,750 |
| Lettura completata · massimo dei campioni | ms | 91,907 → 0,524 | 0.005704× [0.004363, 0.009504] | 79,313 → 0,678 | 0.008549× [0.006108, 0.009713] | 0,154 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 16,003 → 16,005 | 1.001× [1.000, 1.004] | 16,984 → 16,002 | 0.942× [0.942, 1.059] | 3,977 |
| Scrittura completata · P95 | ms | 17,036 → 18,038 | 1.061× [0.855, 1.175] | 17,058 → 19,943 | 1.104× [1.057, 1.169] | 4,027 |
| Scrittura completata · minimo dei campioni | ms | 14,974 → 14,076 | 0.940× [0.868, 1.068] | 15,944 → 14,038 | 0.880× [0.815, 0.990] | 3,021 |
| Scrittura completata · massimo dei campioni | ms | 17,052 → 21,972 | 1.289× [0.787, 1.346] | 18,026 → 22,929 | 1.104× [0.991, 1.272] | 7,691 |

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
| Spazio allocato dal filesystem | MiB | 4,766 → 4,078 | 0.856× [0.850, 0.870] | 6,469 → 5,266 | 0.814× [0.810, 0.820] | 0,121 |
| File principale | MiB | 4,766 → 4,078 | 0.856× [0.850, 0.870] | 6,469 → 5,266 | 0.814× [0.810, 0.820] | 0,121 |
| Picco RSS | MiB | 11,234 → 10,484 | 0.933× [0.926, 0.936] | 13,906 → 12,297 | 0.883× [0.881, 0.889] | 7,750 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,705 → 1,992 | 1.169× [1.149, 1.176] | 1,256 → 1,543 | 1.228× [1.220, 1.234] | 3,645 |
| Potenza media attribuita | W | 0,0166 → 0,0196 | 1.021× [0.534, 1.298] | 0,0194 → 0,0204 | 1.052× [0.869, 1.430] | 0,0340 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.138 → 721 | 0.630× [0.580, 0.780] | 1.198 → 676 | 0.564× [0.556, 0.636] | 336 |
| CPU di sistema | ms | 32,802 → 26,873 | 0.819× [0.659, 1.018] | 38,814 → 29,520 | 0.726× [0.704, 0.768] | 8,190 |
| CPU totale | ms | 60,948 → 44,880 | 0.725× [0.602, 0.948] | 75,021 → 50,221 | 0.635× [0.626, 0.681] | 10,632 |
| CPU utente | ms | 28,146 → 18,158 | 0.616× [0.535, 0.861] | 36,439 → 20,701 | 0.540× [0.539, 0.587] | 2,442 |
| Occupazione CPU del processo | % | 11,82 → 8,64 | 0.712× [0.605, 0.922] | 13,98 → 9,44 | 0.661× [0.647, 0.675] | 8,63 |
| RSS corrente a fine telemetria | MiB | 10,375 → 9,875 | 0.955× [0.948, 0.956] | 13,016 → 11,688 | 0.898× [0.897, 0.904] | 7,594 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 15,757 → 15,463 | 0.981× [0.973, 1.005] | 15,104 → 15,613 | 1.034× [0.991, 1.042] | 3,540 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 8,939 → 10,276 | 1.016× [0.549, 1.322] | 10,431 → 10,618 | 1.018× [0.877, 1.372] | 4,121 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 112 → 113 | 1.018× [0.947, 1.076] | 146 → 164 | 1.144× [1.095, 1.147] | 18 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,234 → 10,484 | 0.933× [0.926, 0.936] | 13,906 → 12,297 | 0.883× [0.881, 0.889] | 7,750 |
| Intervallo wall della telemetria | ms | 515,652 → 525,456 | 1.019× [0.995, 1.028] | 537,945 → 520,392 | 0.967× [0.960, 1.009] | 124,674 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,181 |
| Operazioni completate (totale) | op/s | 118,91 → 120,06 | 1.010× [0.987, 1.036] | 119,00 → 119,38 | 1.003× [1.003, 1.007] | 535,29 |
| Operazioni completate, checkpoint finale incluso | op/s | 118,91 → 120,06 | 1.010× [0.987, 1.036] | 119,00 → 119,38 | 1.003× [1.003, 1.007] | 530,49 |
| Scritture completate, checkpoint finale incluso | op/s | 59,45 → 60,03 | 1.010× [0.987, 1.036] | 59,50 → 59,69 | 1.003× [1.003, 1.007] | 265,25 |
| Letture completate | op/s | 59,45 → 60,03 | 1.010× [0.987, 1.036] | 59,50 → 59,69 | 1.003× [1.003, 1.007] | 267,64 |
| Lettura completata · frequenza di servizio | op/s | 59,46 → 66.381,50 | 1097.172× [876.892, 1123.746] | 59,50 → 47.582,85 | 792.003× [648.681, 828.998] | 173.080,80 |
| Preparazione | ms | 25,696 → 26,533 | 0.991× [0.986, 1.043] | 45,362 → 45,660 | 0.984× [0.954, 1.008] | 13,644 |
| Durata totale del carico | s | 2,153 → 2,132 | 0.990× [0.965, 1.014] | 2,151 → 2,144 | 0.997× [0.993, 0.997] | 0,478 |
| Scritture completate | op/s | 59,45 → 60,03 | 1.010× [0.987, 1.036] | 59,50 → 59,69 | 1.003× [1.003, 1.007] | 267,64 |
| Scrittura completata · frequenza di servizio | op/s | 59,60 → 60,03 | 1.007× [0.984, 1.034] | 59,69 → 59,69 | 1.000× [0.999, 1.006] | 267,68 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 62,458 → 19,646 | 0.318× [0.315, 0.326] | 82,708 → 28,479 | 0.403× [0.344, 0.704] | 5,166 |
| Lettura completata · P95 | ms | 17,012 → 0,028 | 0.001688× [0.0002368, 0.002364] | 15,931 → 0,040 | 0.003217× [0.001842, 0.212] | 0,008 |
| Lettura completata · P99 | ms | 353,106 → 0,052 | 0.0002526× [0.0001458, 0.0002895] | 417,944 → 0,088 | 0.0002118× [0.0001788, 0.0002759] | 0,014 |
| Lettura completata · minimo dei campioni | µs | 3,333 → 0,875 | 0.266× [0.256, 0.375] | 3,334 → 1,125 | 0.325× [0.275, 1.035] | 4,834 |
| Lettura completata · massimo dei campioni | s | 1,288 → 0,000254 | 0.000217× [0.000177, 0.000479] | 1,018 → 0,000304 | 0.0002981× [0.0001939, 0.0003792] | 0,0000354 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 16,992 → 16,990 | 1.000× [0.942, 1.051] | 16,989 → 16,987 | 1.000× [1.000, 1.002] | 3,959 |
| Scrittura completata · P95 | ms | 17,055 → 17,034 | 0.999× [0.948, 1.000] | 17,036 → 17,055 | 1.001× [0.983, 1.001] | 4,024 |
| Scrittura completata · P99 | ms | 20,992 → 17,061 | 0.851× [0.776, 0.947] | 19,003 → 19,107 | 1.046× [1.005, 1.109] | 4,995 |
| Scrittura completata · minimo dei campioni | ms | 14,090 → 13,051 | 0.926× [0.870, 0.984] | 14,957 → 14,052 | 0.991× [0.936, 1.080] | 2,891 |
| Scrittura completata · massimo dei campioni | ms | 23,701 → 17,999 | 0.782× [0.721, 0.958] | 24,001 → 23,756 | 0.961× [0.955, 0.990] | 7,627 |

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
| Spazio allocato dal filesystem | MiB | 14,656 → 12,906 | 0.881× [0.856, 0.888] | 14,844 → 12,984 | 0.875× [0.870, 0.879] | 0,020 |
| File principale | MiB | 14,141 → 12,281 | 0.869× [0.866, 0.871] | 14,469 → 12,547 | 0.867× [0.865, 0.896] | 0,020 |
| Picco RSS | MiB | 8,594 → 8,453 | 0.982× [0.967, 0.985] | 9,062 → 8,984 | 0.998× [0.990, 1.029] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,298 → 2,646 | 1.151× [1.148, 1.155] | 2,246 → 2,590 | 1.153× [1.116, 1.156] | 89,800 |
| Potenza media attribuita | W | 0,0077 → 0,0095 | 0.937× [0.881, 1.698] | 0,0090 → 0,0114 | 1.040× [0.976, 1.678] | 0,0131 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2.396 → 2.285 | 0.954× [0.925, 0.967] | 2.428 → 2.296 | 0.930× [0.924, 0.946] | 563 |
| CPU di sistema | ms | 98,072 → 92,031 | 0.952× [0.938, 0.973] | 92,656 → 88,979 | 0.925× [0.877, 1.027] | 25,337 |
| CPU totale | ms | 163,523 → 147,470 | 0.942× [0.892, 0.948] | 155,773 → 143,976 | 0.895× [0.850, 0.976] | 28,824 |
| CPU utente | ms | 65,451 → 56,322 | 0.907× [0.822, 0.927] | 63,117 → 54,997 | 0.845× [0.809, 0.902] | 3,405 |
| Occupazione CPU del processo | % | 7,55 → 6,98 | 0.929× [0.924, 0.957] | 7,22 → 6,71 | 0.901× [0.853, 0.979] | 5,99 |
| RSS corrente a fine telemetria | MiB | 8,391 → 8,297 | 0.991× [0.972, 0.991] | 8,812 → 8,828 | 1.004× [0.995, 1.041] | 6,828 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 32,500 → 32,500 | 1.000× [1.000, 1.000] | 32,500 → 32,500 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 15,096 → 15,242 | 1.010× [0.987, 1.036] | 15,107 → 15,155 | 1.003× [1.003, 1.007] | 3,667 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 16,473 → 20,305 | 0.928× [0.893, 1.638] | 19,385 → 24,382 | 1.033× [0.973, 1.673] | 6,293 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 61 → 59 | 0.967× [0.789, 0.967] | 55 → 61 | 1.105× [0.927, 1.356] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,594 → 8,453 | 0.982× [0.967, 0.985] | 9,062 → 8,984 | 0.998× [0.990, 1.029] | 6,875 |
| Intervallo wall della telemetria | s | 2,153 → 2,132 | 0.990× [0.965, 1.014] | 2,151 → 2,144 | 0.997× [0.993, 0.997] | 0,478 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 16,528 → 16,323 | 0.984× [0.951, 1.199] | 14,541 → 16,169 | 1.112× [0.935, 1.124] | 7,618 |
| Commit | ms | 16,528 → 16,323 | 0.984× [0.951, 1.199] | 14,541 → 16,169 | 1.112× [0.935, 1.124] | 4,467 |
| Caricamento con tutte le fasi previste | ms | 17,301 → 17,060 | 0.986× [0.942, 1.193] | 34,318 → 35,126 | 1.050× [1.000, 1.096] | 8,129 |
| Righe, tutte le fasi previste | righe/s | 57.801,4 → 58.616,1 | 1.014× [0.838, 1.062] | 29.139,4 → 28.469,0 | 0.953× [0.913, 1.000] | 123.018,9 |
| Consolidamento | ms | — | — | 17,986 → 18,811 | 1.057× [0.996, 1.068] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 335.210,51 → 279.049,00 | 0.778× [0.777, 1.571] | 318.288,88 → 195.129,57 | 0.613× [0.468, 1.070] | 230.765,68 |
| Caricamento durevole | ms | 17,301 → 17,060 | 0.986× [0.942, 1.193] | 15,437 → 17,083 | 1.115× [0.940, 1.126] | 8,129 |
| Righe durevoli | righe/s | 57.801,4 → 58.616,1 | 1.014× [0.838, 1.062] | 64.779,8 → 58.538,4 | 0.897× [0.888, 1.064] | 123.018,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 39.011,91 → 42.002,34 | 1.077× [0.815, 1.455] | 40.322,26 → 36.297,64 | 0.925× [0.856, 1.010] | 46.711,07 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 221.818,02 → 285.013,97 | 1.235× [0.924, 1.513] | 234.367,68 → 275.224,31 | 1.174× [1.014, 2.134] | 24.870,55 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 184.897,57 → 206.902,26 | 0.921× [0.821, 1.232] | 195.748,35 → 157.079,58 | 0.802× [0.799, 0.833] | 6.662,96 |
| Caricamento SQL | µs | 811,458 → 792,167 | 1.026× [0.776, 1.081] | 889,084 → 915,875 | 1.160× [1.030, 1.166] | 510,833 |
| Righe caricate | righe/s | 1.232.349,7 → 1.262.360,1 | 0.975× [0.925, 1.289] | 1.124.753,1 → 1.091.852,1 | 0.862× [0.858, 0.971] | 1.957.586,9 |
| Apertura e DDL | ms | 24,729 → 24,014 | 0.970× [0.880, 1.021] | 25,305 → 26,146 | 1.033× [0.819, 1.088] | 9,513 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 365.817,97 → 483.980,25 | 1.323× [1.178, 1.817] | 409.601,05 → 478.057,18 | 1.252× [0.951, 1.267] | 197.371,02 |
| Riapertura | ms | 3,750 → 3,982 | 1.096× [0.991, 1.350] | 3,927 → 3,755 | 1.030× [0.956, 1.395] | 0,743 |
| Transazione con rollback | µs | 45,208 → 42,791 | 1.048× [0.574, 1.121] | 51,541 → 47,334 | 0.952× [0.855, 1.028] | 16,125 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 73.755,02 → 75.329,57 | 1.021× [0.832, 1.144] | 72.158,40 → 81.245,33 | 1.153× [0.834, 1.311] | 29.261,16 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 70,083 → 79,584 | 1.158× [0.596, 1.178] | 65,584 → 113,833 | 1.748× [1.058, 1.869] | 17,041 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,208 → 1,500 | 1.242× [0.738, 1.321] | 1,459 → 1,208 | 0.843× [0.674, 0.999] | 3,959 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,042 → 1,083 | 1.040× [0.656, 1.080] | 1,125 → 1,042 | 0.925× [0.736, 1.036] | 3,708 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 9,167 → 9,167 | 1.000× [0.675, 1.624] | 10,125 → 16,583 | 1.638× [1.258, 2.822] | 5,792 |
| Equi-JOIN · prima chiamata | µs | 75,375 → 78,083 | 1.081× [0.631, 1.174] | 68,834 → 77,708 | 1.094× [0.979, 1.129] | 43,417 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 23,583 → 21,042 | 0.892× [0.733, 1.228] | 22,334 → 25 | 1.105× [0.976, 1.315] | 21,375 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 15,500 → 15,583 | 1.005× [0.706, 1.432] | 16,708 → 17,708 | 1.055× [0.920, 1.158] | 18,209 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 37,750 → 41,959 | 1.167× [0.666, 1.185] | 44,875 → 40,083 | 0.893× [0.817, 1.016] | 24,583 |
| SUM filtrata · prima chiamata | µs | 139,542 → 117 | 0.889× [0.573, 0.948] | 191,500 → 167,333 | 0.770× [0.623, 1.085] | 50 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 2,250 → 2,083 | 0.815× [0.562, 1.220] | 2,125 → 1,875 | 0.918× [0.750, 1.039] | 39,583 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,958 → 1,750 | 0.894× [0.750, 1.303] | 1,875 → 1,833 | 0.954× [0.880, 1.067] | 39,125 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 10,417 → 7,375 | 0.736× [0.485, 0.740] | 11,709 → 10,167 | 0.872× [0.247, 1.032] | 42,208 |
| GROUP BY COUNT · prima chiamata | µs | 258 → 237,125 | 0.970× [0.675, 1.095] | 282,708 → 275,125 | 0.894× [0.815, 0.973] | 175,625 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 3,958 → 3,625 | 1.074× [0.821, 1.700] | 3,792 → 4,083 | 1.167× [0.968, 1.407] | 147,792 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 3,250 → 3,166 | 1.013× [0.725, 1.134] | 3,417 → 3,333 | 0.975× [0.898, 1.189] | 145,958 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 11,041 → 8,750 | 1.047× [0.732, 1.100] | 9,334 → 11,416 | 1.223× [1.196, 1.284] | 158,375 |
| Ricerca puntuale · prima chiamata | µs | 65,375 → 55,125 | 0.843× [0.544, 0.906] | 128,667 → 93,167 | 0.733× [0.724, 0.896] | 9,708 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,542 → 1,417 | 0.920× [0.725, 0.999] | 1,625 → 1,375 | 0.820× [0.786, 1.156] | 4,792 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,291 → 1,250 | 0.968× [0.702, 1.103] | 1,333 → 1,250 | 0.938× [0.725, 1.200] | 4,584 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 7 → 4,541 | 0.750× [0.432, 0.901] | 6,083 → 4,625 | 0.787× [0.692, 0.941] | 6,166 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 80,458 → 83,334 | 1.036× [0.620, 1.122] | 116,708 → 130,500 | 1.096× [0.916, 1.179] | 42,333 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 12,292 → 10,792 | 0.878× [0.790, 1.018] | 12,459 → 12,750 | 1.023× [0.827, 1.627] | 34,417 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 10,167 → 10,084 | 0.992× [0.794, 1.180] | 10,166 → 9,667 | 0.848× [0.834, 1.059] | 29,625 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 20,916 → 20,375 | 1.101× [0.974, 1.152] | 20,959 → 17,459 | 0.757× [0.754, 1.032] | 39,292 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 352 → 336 | 0.955× [0.955, 0.955] | 656 → 608 | 0.927× [0.927, 0.927] | 20 |
| Picco RSS, commit | MiB | 7,484 → 7,484 | 1.000× [0.992, 1.004] | 7,516 → 7,500 | 0.998× [0.998, 1.004] | 6,641 |
| Picco RSS, consolidamento | MiB | — | — | 7,875 → 7,875 | 1.000× [0.998, 1.062] | — |
| Picco RSS, caricamento sql | MiB | 6,969 → 6,984 | 1.002× [0.989, 1.007] | 6,984 → 7 | 1.000× [1.000, 1.004] | 6,641 |
| File principale | KiB | 352 → 336 | 0.955× [0.955, 0.955] | 656 → 608 | 0.927× [0.927, 0.927] | 20 |
| File principale per riga | B/riga | 360,45 → 344,06 | 0.955× [0.955, 0.955] | 671,74 → 622,59 | 0.927× [0.927, 0.927] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,422 → 6,438 | 1.002× [1.002, 1.002] | 6,422 → 6,438 | 1.002× [1.002, 1.002] | 6,516 |
| Picco RSS | MiB | 8,422 → 8,391 | 0.996× [0.996, 1.004] | 8,938 → 8,938 | 1.000× [0.996, 1.035] | 6,906 |
| Picco RSS, riapertura | MiB | 8,422 → 8,391 | 0.996× [0.996, 1.002] | 8,938 → 8,938 | 1.000× [0.996, 1.035] | 6,906 |
| Picco RSS, transazione con rollback | MiB | 8,391 → 8,359 | 0.996× [0.994, 1.000] | 8,875 → 8,828 | 0.996× [0.991, 1.046] | 6,906 |
| RSS corrente | MiB | 8,422 → 8,391 | 0.996× [0.996, 1.004] | 8,938 → 8,938 | 1.000× [0.996, 1.035] | 6,891 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,216 → 2,226 | 1.005× [1.005, 1.005] | 2,274 → 2,296 | 1.010× [1.010, 1.010] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 33,280 → 31,915 | 0.959× [0.959, 0.959] | 63,659 → 59,563 | 0.936× [0.936, 0.936] | 6,144 |
| Potenza media attribuita | W | 0,2137 → 0,2114 | 0.990× [0.930, 1.170] | 0,1758 → 0,1680 | 0.918× [0.849, 0.955] | 0,4632 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 45 → 44 | 0.957× [0.956, 0.978] | 65 → 65 | 1.000× [0.971, 1.016] | 22 |
| CPU totale per riga logica del carico | ns/riga | 5.118 → 5.078 | 1.013× [0.766, 1.032] | 8.051 → 8.460 | 1.113× [1.022, 1.122] | 5.067 |
| CPU di sistema | ms | 3,286 → 3,324 | 1.012× [0.797, 1.052] | 5,262 → 5,468 | 1.120× [1.039, 1.134] | 2,473 |
| CPU totale | ms | 5,118 → 5,078 | 1.013× [0.766, 1.032] | 8,051 → 8,460 | 1.113× [1.022, 1.122] | 5,067 |
| CPU utente | ms | 1,846 → 1,754 | 0.996× [0.710, 1.016] | 2,730 → 2,992 | 1.073× [0.992, 1.125] | 2,605 |
| Occupazione CPU del processo | % | 11,45 → 10,98 | 0.960× [0.839, 1.011] | 11,85 → 12,54 | 1.028× [1.010, 1.174] | 24,51 |
| RSS corrente a fine telemetria | MiB | 8,422 → 8,391 | 0.996× [0.996, 1.004] | 8,938 → 8,938 | 1.000× [0.996, 1.035] | 6,875 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 0,762 → 0,730 | 0.959× [0.959, 0.959] | 1,457 → 1,363 | 0.936× [0.936, 0.936] | 0,141 |
| Velocità di scrittura attribuita | MiB/s | 16,505 → 15,791 | 0.957× [0.892, 1.050] | 21,857 → 20,203 | 0.924× [0.865, 0.979] | 6,891 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,655 → 9,780 | 0.999× [0.992, 1.068] | 11,717 → 11,200 | 0.919× [0.877, 0.967] | 9,576 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.655,35 → 9.780,29 | 0.999× [0.992, 1.068] | 11.717,39 → 11.199,93 | 0.919× [0.877, 0.967] | 9.576,43 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 194 → 192 | 0.990× [0.990, 1.010] | 227 → 227 | 1.000× [0.991, 1.087] | 101 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,422 → 8,391 | 0.996× [0.996, 1.004] | 8,938 → 8,938 | 1.000× [0.996, 1.035] | 6,906 |
| Intervallo wall della telemetria | ms | 46,150 → 46,259 | 1.002× [0.913, 1.075] | 66,661 → 67,479 | 1.012× [0.955, 1.082] | 20,406 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 20,405 → 19,553 | 0.928× [0.909, 0.999] | 19,948 → 19,465 | 0.957× [0.929, 1.051] | 9,206 |
| Commit | ms | 20,405 → 19,553 | 0.928× [0.909, 0.999] | 19,948 → 19,465 | 0.957× [0.929, 1.051] | 4,178 |
| Caricamento con tutte le fasi previste | ms | 23,284 → 22,335 | 0.919× [0.919, 1.000] | 49,226 → 47,274 | 0.941× [0.903, 1.000] | 13,994 |
| Righe, tutte le fasi previste | righe/s | 429.480,2 → 447.737,0 | 1.088× [1.000, 1.088] | 203.143,1 → 211.531,3 | 1.062× [1.000, 1.108] | 714.568,6 |
| Consolidamento | ms | — | — | 26,003 → 24,997 | 0.925× [0.888, 0.961] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 416.666,67 → 312.500 | 0.802× [0.365, 0.818] | 303.011,94 → 305.343,51 | 1.025× [0.961, 1.043] | 214.665,98 |
| Caricamento durevole | ms | 23,284 → 22,335 | 0.919× [0.919, 1.000] | 23,164 → 22,261 | 0.961× [0.919, 1.045] | 13,994 |
| Righe durevoli | righe/s | 429.480,2 → 447.737,0 | 1.088× [1.000, 1.088] | 431.708,2 → 449.224,5 | 1.041× [0.957, 1.088] | 714.568,6 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.272,98 → 44.843,05 | 0.963× [0.865, 1.010] | 52.747,62 → 51.173,41 | 0.972× [0.915, 1.106] | 46.638,75 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 264.886,63 → 244.917,95 | 0.908× [0.880, 1.240] | 297.778,57 → 319.182,89 | 1.060× [0.851, 1.192] | 3.349,99 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 153.247,31 → 204.432,09 | 1.334× [0.894, 1.627] | 178.839,69 → 189.875,82 | 0.999× [0.943, 1.155] | 783,66 |
| Caricamento SQL | ms | 2,925 → 2,838 | 0.993× [0.860, 1.002] | 2,834 → 2,819 | 0.986× [0.856, 1.002] | 4,756 |
| Righe caricate | righe/s | 3.418.803,4 → 3.523.711,2 | 1.007× [0.998, 1.162] | 3.528.633,8 → 3.546.832,6 | 1.014× [0.998, 1.168] | 2.102.662,5 |
| Apertura e DDL | ms | 23,404 → 25,192 | 1.047× [0.963, 1.076] | 25,238 → 25,925 | 1.027× [1.002, 1.035] | 10,238 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 506.380,39 → 430.033,54 | 0.803× [0.712, 1.108] | 397.361,52 → 530.954,66 | 1.354× [0.789, 1.407] | 223.054,96 |
| Riapertura | ms | 4,436 → 4,630 | 1.040× [0.960, 1.088] | 3,985 → 4,543 | 1.121× [0.855, 1.506] | 0,650 |
| Transazione con rollback | µs | 42,125 → 40,250 | 0.910× [0.865, 1.208] | 39,375 → 37,875 | 0.962× [0.910, 1.025] | 33,917 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 86.206,90 → 82.702,04 | 0.959× [0.911, 1.019] | 85.287,85 → 88.754,77 | 1.055× [1.041, 1.101] | 31.948,68 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 69,667 → 72,041 | 1.043× [1.019, 1.151] | 68,042 → 75,541 | 1.026× [1.021, 1.133] | 15,084 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1 → 1,292 | 1.292× [1.240, 1.583] | 1,291 → 1,250 | 0.968× [0.933, 1.032] | 4,375 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,917 → 1,042 | 1.087× [1.000, 1.334] | 1 → 0,958 | 0.912× [0.886, 0.958] | 4,041 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 7,834 → 8,292 | 0.989× [0.948, 2.053] | 8,417 → 8,500 | 1.025× [1.005, 1.215] | 6,125 |
| Equi-JOIN · prima chiamata | µs | 68,916 → 77,208 | 1.075× [1.051, 1.163] | 70,334 → 74,542 | 1.121× [1.046, 1.156] | 37,541 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,958 → 19,292 | 1.121× [1.023, 1.202] | 18,583 → 17,542 | 0.989× [0.840, 1.025] | 18,583 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,417 → 13,750 | 1.025× [0.991, 1.142] | 13,584 → 13,584 | 0.994× [0.978, 1.041] | 15,708 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,750 → 34,084 | 1.074× [0.925, 1.212] | 28,125 → 31,583 | 1.183× [1.052, 1.302] | 29,834 |
| SUM filtrata · prima chiamata | ms | 0,934 → 0,712 | 0.762× [0.759, 0.877] | 1,104 → 0,798 | 0.724× [0.706, 0.733] | 0,310 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,834 → 2 | 1.091× [1.043, 1.268] | 1,666 → 1,666 | 1.000× [0.830, 1.077] | 298,084 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,500 → 1,625 | 1.027× [0.972, 1.313] | 1,500 → 1,500 | 0.999× [0.973, 1.027] | 297,334 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 9,417 → 10,083 | 1.076× [0.682, 1.173] | 9,833 → 8,708 | 0.924× [0.803, 1.290] | 300 |
| GROUP BY COUNT · prima chiamata | ms | 1,787 → 1,705 | 0.955× [0.949, 1.104] | 1,944 → 1,742 | 0.912× [0.868, 0.919] | 1,366 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 → 0,004 | 0.750× [0.483, 1.900] | 0,003 → 0,004 | 1.114× [0.763, 1.151] | 1,276 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.984× [0.918, 1.147] | 0,003 → 0,003 | 1.015× [0.872, 1.062] | 1,270 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,011 → 0,008 | 0.755× [0.569, 1.021] | 0,012 → 0,011 | 0.950× [0.842, 0.993] | 1,282 |
| Ricerca puntuale · prima chiamata | µs | 59,167 → 53,125 | 0.898× [0.845, 1.067] | 102,125 → 78,125 | 0.739× [0.643, 0.799] | 9,416 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,209 → 1,209 | 1.075× [0.967, 1.344] | 1,375 → 1,250 | 0.882× [0.879, 1.107] | 4,167 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,083 → 1,084 | 1.000× [0.897, 1.270] | 1,166 → 1,084 | 0.966× [0.930, 1.000] | 4,042 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,041 → 5,583 | 1.108× [0.855, 1.439] | 4,583 → 4,541 | 0.991× [0.862, 1.543] | 5,541 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 71,750 → 72,625 | 1.005× [0.970, 1.038] | 104,291 → 104,583 | 0.990× [0.941, 1.078] | 40,375 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 9,542 → 11,584 | 1.205× [1.122, 1.214] | 10,875 → 10,834 | 0.923× [0.897, 1.048] | 31,042 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,375 → 8,792 | 1.050× [1.015, 1.273] | 8,750 → 8,625 | 0.995× [0.986, 1.010] | 26,792 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 17,583 → 16,666 | 0.872× [0.745, 0.955] | 18,542 → 15,292 | 0.841× [0.825, 0.861] | 37,250 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,406 → 1,125 | 0.800× [0.800, 0.800] | 3,094 → 2,312 | 0.747× [0.747, 0.747] | 0,121 |
| Picco RSS, commit | MiB | 9,234 → 8,828 | 0.959× [0.956, 0.959] | 9,250 → 8,859 | 0.959× [0.954, 0.959] | 6,781 |
| Picco RSS, consolidamento | MiB | — | — | 11,156 → 9,797 | 0.878× [0.877, 0.878] | — |
| Picco RSS, caricamento sql | MiB | 7,062 → 7,078 | 1.002× [1.000, 1.007] | 7,016 → 7,094 | 1.011× [1.004, 1.011] | 6,781 |
| File principale | MiB | 1,406 → 1,125 | 0.800× [0.800, 0.800] | 3,094 → 2,312 | 0.747× [0.747, 0.747] | 0,121 |
| File principale per riga | B/riga | 147,46 → 117,96 | 0.800× [0.800, 0.800] | 324,40 → 242,48 | 0.747× [0.747, 0.747] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,422 → 6,438 | 1.002× [1.002, 1.002] | 6,422 → 6,438 | 1.002× [1.002, 1.002] | 6,531 |
| Picco RSS | MiB | 10,156 → 9,750 | 0.963× [0.958, 0.963] | 12,281 → 10,719 | 0.874× [0.873, 0.877] | 7,391 |
| Picco RSS, riapertura | MiB | 10,156 → 9,750 | 0.963× [0.958, 0.963] | 12,203 → 10,719 | 0.878× [0.878, 0.880] | 7,312 |
| Picco RSS, transazione con rollback | MiB | 10,125 → 9,719 | 0.962× [0.958, 0.963] | 12,156 → 10,672 | 0.878× [0.877, 0.880] | 7,281 |
| RSS corrente | MiB | 10,156 → 9,750 | 0.963× [0.958, 0.963] | 12,281 → 10,719 | 0.874× [0.873, 0.877] | 7,391 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,372 → 2,465 | 1.039× [1.039, 1.039] | 2,347 → 2,465 | 1.050× [1.050, 1.050] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 14,575 → 12,117 | 0.831× [0.831, 0.831] | 31,727 → 24,900 | 0.785× [0.785, 0.785] | 1,502 |
| Potenza media attribuita | W | 0,3593 → 0,3434 | 0.993× [0.956, 1.013] | 0,3680 → 0,3625 | 0.968× [0.960, 1.062] | 0,8184 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 48 → 48 | 1.000× [0.979, 1.021] | 71 → 70 | 0.986× [0.986, 1.056] | 24 |
| CPU totale per riga logica del carico | ns/riga | 1.271,30 → 1.205,40 | 0.947× [0.940, 0.954] | 2.139 → 1.974,60 | 0.922× [0.878, 0.927] | 1.803,40 |
| CPU di sistema | ms | 5,111 → 4,861 | 0.938× [0.934, 0.992] | 8,429 → 7,893 | 0.939× [0.896, 0.947] | 2,875 |
| CPU totale | ms | 12,713 → 12,054 | 0.947× [0.940, 0.954] | 21,390 → 19,746 | 0.922× [0.878, 0.927] | 18,034 |
| CPU utente | ms | 7,629 → 7,151 | 0.941× [0.929, 0.956] | 12,961 → 11,849 | 0.912× [0.867, 0.914] | 15,171 |
| Occupazione CPU del processo | % | 23,01 → 21,88 | 0.958× [0.925, 0.999] | 26,51 → 24,61 | 0.935× [0.928, 0.940] | 51,53 |
| RSS corrente a fine telemetria | MiB | 10,156 → 9,750 | 0.963× [0.958, 0.963] | 12,281 → 10,719 | 0.874× [0.873, 0.877] | 7,375 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,336 → 2,773 | 0.831× [0.831, 0.831] | 7,262 → 5,699 | 0.785× [0.785, 0.785] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 60,743 → 49,434 | 0.847× [0.806, 0.877] | 87,700 → 70,726 | 0.796× [0.786, 0.840] | 9,767 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,733 → 19,299 | 0.974× [0.960, 0.985] | 30,469 → 29,217 | 0.959× [0.954, 0.992] | 28,802 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.973,31 → 1.929,91 | 0.974× [0.960, 0.985] | 3.046,88 → 2.921,72 | 0.959× [0.954, 0.992] | 2.880,24 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 305 → 279 | 0.921× [0.911, 0.922] | 441 → 341 | 0.776× [0.773, 0.780] | 133 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 10,156 → 9,750 | 0.963× [0.958, 0.963] | 12,281 → 10,719 | 0.874× [0.873, 0.877] | 7,391 |
| Intervallo wall della telemetria | ms | 54,919 → 56,104 | 0.981× [0.948, 1.031] | 82,802 → 80,581 | 0.986× [0.934, 0.999] | 35,195 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 25,444 → 22,807 | 0.896× [0.840, 0.952] | 25,131 → 23,054 | 0.948× [0.901, 0.976] | 11,434 |
| Commit | ms | 25,444 → 22,807 | 0.896× [0.840, 0.952] | 25,131 → 23,054 | 0.948× [0.901, 0.976] | 6,273 |
| Caricamento con tutte le fasi previste | ms | 55,775 → 53,779 | 0.964× [0.931, 0.977] | 91,879 → 83,904 | 0.913× [0.892, 0.968] | 41,088 |
| Righe, tutte le fasi previste | righe/s | 179.290,3 → 185.946,3 | 1.037× [1.024, 1.075] | 108.838,9 → 119.184,0 | 1.095× [1.033, 1.121] | 243.379,1 |
| Consolidamento | ms | — | — | 36,004 → 30,064 | 0.811× [0.808, 0.917] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 568.698,82 → 422.618,54 | 0.831× [0.728, 0.990] | 431.704,37 → 412.405,15 | 0.986× [0.921, 1.000] | 77.319,19 |
| Caricamento durevole | ms | 55,775 → 53,779 | 0.964× [0.931, 0.977] | 54,800 → 53,821 | 0.982× [0.945, 1.001] | 41,088 |
| Righe durevoli | righe/s | 179.290,3 → 185.946,3 | 1.037× [1.024, 1.075] | 182.481,9 → 185.800,6 | 1.018× [0.999, 1.058] | 243.379,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 53.214,70 → 47.021,65 | 0.893× [0.812, 0.913] | 52.424,64 → 53.667,65 | 0.978× [0.938, 1.073] | 51.969,65 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 291.953,75 → 269.658,07 | 0.930× [0.903, 0.991] | 310.867,94 → 340.924,59 | 1.109× [0.856, 1.134] | 3.140,95 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 246.426,81 → 240.015,36 | 0.963× [0.958, 1.043] | 264.914,70 → 189.566,27 | 0.705× [0.671, 0.887] | 765,41 |
| Caricamento SQL | ms | 30,332 → 30,372 | 1.012× [0.998, 1.021] | 30,123 → 30,063 | 1.012× [0.982, 1.021] | 29,760 |
| Righe caricate | righe/s | 329.686,2 → 329.247,9 | 0.989× [0.979, 1.002] | 331.973,2 → 332.638,9 | 0.988× [0.979, 1.018] | 336.017,7 |
| Apertura e DDL | ms | 25,303 → 25,582 | 1.017× [1.004, 1.045] | 25,874 → 24,832 | 0.937× [0.928, 0.986] | 10,323 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 335.188,04 → 285.030,21 | 0.891× [0.801, 0.986] | 275.862,07 → 205.482,27 | 0.810× [0.679, 0.931] | 46.638,31 |
| Riapertura | ms | 4,527 → 4,547 | 1.005× [0.782, 1.360] | 4,760 → 3,803 | 0.866× [0.736, 0.958] | 0,734 |
| Transazione con rollback | µs | 51,334 → 47,250 | 0.921× [0.812, 0.994] | 49,542 → 46,417 | 0.937× [0.825, 1.016] | 16,792 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.366,07 → 27.384,96 | 1.026× [0.940, 1.047] | 22.396,52 → 25.586,31 | 1.093× [0.936, 1.231] | 7.235,45 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 85,625 → 84,125 | 0.983× [0.963, 1.024] | 94,459 → 81,792 | 0.875× [0.852, 1.088] | 29,666 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,125 → 1,416 | 1.075× [1.030, 1.417] | 1,291 → 1,375 | 1.063× [1.001, 1.222] | 12,625 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,958 → 1 | 1.044× [0.963, 1.199] | 0,958 → 1,084 | 1.132× [0.963, 1.420] | 11,708 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,667 → 5,041 | 1.008× [0.982, 1.125] | 4,833 → 4,875 | 1.026× [0.959, 1.045] | 14,708 |
| Equi-JOIN · prima chiamata | µs | 68,083 → 77,875 | 1.144× [1.057, 1.172] | 68,292 → 74,416 | 1.124× [1.057, 1.359] | 38,375 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,708 → 17,500 | 1.190× [0.873, 1.312] | 17,333 → 16 | 0.950× [0.850, 1.094] | 20,042 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,375 → 13,709 | 1.025× [0.984, 1.070] | 13,250 → 13,458 | 1.006× [1.003, 1.032] | 15,542 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 28,125 → 35,500 | 1.188× [1.111, 1.393] | 29,500 → 32,667 | 1.213× [0.966, 1.258] | 21,625 |
| SUM filtrata · prima chiamata | ms | 1,465 → 0,924 | 0.628× [0.621, 0.637] | 1,014 → 0,770 | 0.760× [0.739, 0.800] | 0,334 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,875 → 1,625 | 0.956× [0.867, 1.000] | 1,625 → 1,667 | 1.000× [1.000, 1.052] | 318,041 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,459 → 1,583 | 1.056× [0.971, 1.188] | 1,459 → 1,583 | 1.055× [1.029, 1.086] | 317,167 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 9,375 → 9,500 | 1.078× [0.987, 1.157] | 9,250 → 8 | 0.829× [0.790, 1.299] | 319,250 |
| GROUP BY COUNT · prima chiamata | ms | 2,343 → 1,852 | 0.794× [0.778, 0.795] | 1,894 → 1,724 | 0.911× [0.890, 0.911] | 1,360 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.091× [1.045, 1.283] | 0,003 → 0,004 | 1.584× [1.014, 2.060] | 1,308 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.080× [1.016, 1.150] | 0,003 → 0,003 | 1.161× [1.031, 1.417] | 1,294 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,008 | 0.849× [0.754, 1.044] | 0,008 → 0,009 | 1.162× [1.066, 1.311] | 1,320 |
| Ricerca puntuale · prima chiamata | µs | 61,334 → 53,458 | 0.872× [0.805, 0.885] | 248,750 → 111,209 | 0.449× [0.442, 0.474] | 38,500 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,250 → 2,500 | 1.091× [0.944, 1.167] | 2,458 → 3,500 | 1.424× [1.226, 1.594] | 21,541 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2 → 2,042 | 1.021× [0.979, 1.061] | 2,042 → 2,166 | 1.061× [1.000, 1.083] | 18,875 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,875 → 6,042 | 1.028× [0.960, 1.093] | 8,167 → 9,541 | 1.168× [0.770, 1.585] | 23,792 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 175,416 → 178,500 | 1.013× [0.988, 1.065] | 421,750 → 263,583 | 0.656× [0.611, 0.689] | 174,875 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,500 → 33,041 | 0.988× [0.960, 1.081] | 33,792 → 33,084 | 1.000× [0.952, 1.037] | 137,792 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,500 → 32,208 | 1.005× [0.997, 1.024] | 31,750 → 32 | 1.008× [0.993, 1.015] | 132,250 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 52,750 → 51,708 | 0.960× [0.937, 1.113] | 85,166 → 60,791 | 0.714× [0.599, 1.293] | 144,791 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 3,781 → 2,156 | 0.570× [0.570, 0.570] | 8 → 3,594 | 0.449× [0.449, 0.449] | 0,895 |
| Picco RSS, commit | MiB | 16,719 → 11,547 | 0.690× [0.689, 0.693] | 16,719 → 11,484 | 0.687× [0.686, 0.688] | 7,984 |
| Picco RSS, consolidamento | MiB | — | — | 17,297 → 13,297 | 0.767× [0.766, 0.769] | — |
| Picco RSS, caricamento sql | MiB | 7,547 → 7,484 | 0.994× [0.988, 0.996] | 7,547 → 7,453 | 0.988× [0.986, 0.988] | 7,984 |
| File principale | MiB | 3,781 → 2,156 | 0.570× [0.570, 0.570] | 8 → 3,594 | 0.449× [0.449, 0.449] | 0,895 |
| File principale per riga | B/riga | 396,49 → 226,10 | 0.570× [0.570, 0.570] | 838,86 → 376,83 | 0.449× [0.449, 0.449] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,469 → 6,469 | 1.000× [0.998, 1.002] | 6,469 → 6,469 | 1.000× [1.000, 1.005] | 6,531 |
| Picco RSS | MiB | 17,906 → 12,766 | 0.713× [0.712, 0.715] | 18,984 → 14,688 | 0.774× [0.770, 0.777] | 8,812 |
| Picco RSS, riapertura | MiB | 17,906 → 12,766 | 0.714× [0.712, 0.715] | 18,984 → 14,672 | 0.773× [0.770, 0.776] | 8,719 |
| Picco RSS, transazione con rollback | MiB | 17,875 → 12,734 | 0.714× [0.712, 0.714] | 18,969 → 14,656 | 0.773× [0.769, 0.775] | 8,703 |
| RSS corrente | MiB | 17,906 → 12,766 | 0.713× [0.712, 0.715] | 18,984 → 14,688 | 0.774× [0.770, 0.777] | 8,812 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,753 → 3,319 | 1.205× [1.205, 1.205] | 3,215 → 3,590 | 1.117× [1.117, 1.117] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,548 → 3,127 | 0.687× [0.687, 0.687] | 11,238 → 5,637 | 0.502× [0.502, 0.502] | 0,828 |
| Potenza media attribuita | W | 0,6958 → 0,6925 | 0.995× [0.958, 1.038] | 0,6483 → 0,6600 | 1.018× [0.996, 1.051] | 1,0520 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 53 → 52 | 0.981× [0.944, 1.000] | 89 → 78 | 0.886× [0.768, 0.888] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.536,10 → 4.247,80 | 0.940× [0.927, 0.944] | 6.224,80 → 5.540,20 | 0.890× [0.876, 0.951] | 4.790,30 |
| CPU di sistema | ms | 10,117 → 8,233 | 0.811× [0.804, 0.814] | 18,461 → 13,404 | 0.735× [0.724, 0.869] | 6,513 |
| CPU totale | ms | 45,361 → 42,478 | 0.940× [0.927, 0.944] | 62,248 → 55,402 | 0.890× [0.876, 0.951] | 47,903 |
| CPU utente | ms | 35,499 → 34,210 | 0.979× [0.960, 0.981] | 43,890 → 41,998 | 0.955× [0.939, 0.979] | 41,334 |
| Occupazione CPU del processo | % | 49,79 → 48,66 | 0.977× [0.928, 1.002] | 49,03 → 47,63 | 0.985× [0.963, 0.998] | 74,62 |
| RSS corrente a fine telemetria | MiB | 17,906 → 12,766 | 0.713× [0.712, 0.715] | 18,984 → 14,688 | 0.774× [0.770, 0.777] | 8,797 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 10,410 → 7,156 | 0.687× [0.687, 0.687] | 25,723 → 12,902 | 0.502× [0.502, 0.502] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 114,265 → 81,338 | 0.712× [0.688, 0.733] | 202,589 → 109,940 | 0.543× [0.527, 0.564] | 29,623 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 63,393 → 60,956 | 0.961× [0.957, 0.974] | 82,314 → 77,575 | 0.941× [0.935, 0.948] | 67,406 |
| Energia attribuita per riga logica del carico | nJ/riga | 6.339,34 → 6.095,59 | 0.961× [0.957, 0.974] | 8.231,37 → 7.757,50 | 0.941× [0.935, 0.948] | 6.740,56 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 801 → 472 | 0.590× [0.588, 0.591] | 870 → 595 | 0.684× [0.680, 0.688] | 224 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 17,906 → 12,766 | 0.713× [0.712, 0.715] | 18,984 → 14,688 | 0.774× [0.770, 0.777] | 8,812 |
| Intervallo wall della telemetria | ms | 91,105 → 87,981 | 0.966× [0.938, 0.999] | 126,970 → 117,358 | 0.924× [0.890, 0.952] | 63,954 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 112,338 → 87,826 | 0.782× [0.725, 0.853] | 110,904 → 87,469 | 0.782× [0.781, 0.979] | 30,050 |
| Commit | ms | 112,338 → 87,826 | 0.782× [0.725, 0.853] | 110,904 → 87,469 | 0.782× [0.781, 0.979] | 8,821 |
| Caricamento con tutte le fasi previste | ms | 405,252 → 379,730 | 0.937× [0.869, 0.957] | 613,647 → 546,025 | 0.890× [0.850, 0.939] | 350,379 |
| Righe, tutte le fasi previste | righe/s | 246.760,3 → 263.344,8 | 1.067× [1.045, 1.150] | 162.960,1 → 183.141,8 | 1.124× [1.064, 1.176] | 285.405,1 |
| Consolidamento | ms | — | — | 205,844 → 160,662 | 0.781× [0.769, 0.786] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 485.814,22 → 427.058,42 | 0.852× [0.798, 0.900] | 510.673,07 → 447.747,83 | 0.866× [0.831, 0.918] | 514,83 |
| Caricamento durevole | ms | 405,252 → 379,730 | 0.937× [0.869, 0.957] | 407,803 → 385,363 | 0.945× [0.890, 1.020] | 350,379 |
| Righe durevoli | righe/s | 246.760,3 → 263.344,8 | 1.067× [1.045, 1.150] | 245.216,5 → 259.495,7 | 1.058× [0.981, 1.124] | 285.405,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 53.405,11 → 49.504,46 | 0.927× [0.880, 0.930] | 53.811,47 → 51.347,35 | 0.985× [0.954, 1.340] | 51.812,93 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 110.397,21 → 153.458,97 | 1.435× [1.238, 1.549] | 153.252,01 → 175.951,02 | 1.174× [1.148, 1.291] | 191,59 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 134.077,01 → 173.154,18 | 1.291× [1.237, 1.324] | 173.406,40 → 227.283,06 | 1.336× [1.054, 1.360] | 51,65 |
| Caricamento SQL | ms | 293,120 → 291,905 | 0.996× [0.925, 0.997] | 302,909 → 297,894 | 1.007× [0.929, 1.032] | 318,611 |
| Righe caricate | righe/s | 341.156,7 → 342.577,5 | 1.004× [1.003, 1.081] | 330.131,8 → 335.689,6 | 0.993× [0.969, 1.076] | 313.862,2 |
| Apertura e DDL | ms | 25,956 → 27,202 | 1.048× [1.013, 1.050] | 25,914 → 25,047 | 0.925× [0.917, 1.013] | 10,059 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 317.460,32 → 268.456,38 | 0.846× [0.807, 1.384] | 260.294,65 → 317.500,64 | 1.220× [0.679, 1.241] | 48.038,58 |
| Riapertura | ms | 5,312 → 4,766 | 0.870× [0.729, 1.062] | 5,059 → 4,524 | 1.002× [0.654, 1.588] | 0,806 |
| Transazione con rollback | µs | 63,250 → 60,125 | 0.956× [0.884, 0.982] | 63,542 → 57,458 | 0.904× [0.859, 0.992] | 25,625 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.112,47 → 26.672,64 | 0.984× [0.935, 1.116] | 26.484,03 → 29.154,69 | 1.101× [1.099, 1.107] | 7.007,72 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,115 → 0,117 | 1.016× [0.996, 1.081] | 0,111 → 0,111 | 0.974× [0.934, 1.019] | 2,501 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.390× [1.281, 1.458] | 0,001 → 0,001 | 1.167× [1.035, 2.773] | 1,938 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000916 → 0,000958 | 1.101× [1.046, 1.182] | 0,000959 → 0,001 | 1.040× [0.909, 1.043] | 1,892 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 → 0,005 | 0.847× [0.758, 1.008] | 0,005 → 0,005 | 0.923× [0.875, 0.993] | 2,002 |
| Equi-JOIN · prima chiamata | µs | 70,916 → 78 | 1.095× [1.061, 1.126] | 70,542 → 75,959 | 1.081× [0.959, 1.092] | 42,500 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,209 → 18,042 | 1.087× [1.059, 1.251] | 16,833 → 16,667 | 1.093× [0.913, 1.109] | 18,417 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,208 → 13,500 | 1.019× [1.010, 1.035] | 13,209 → 13,458 | 1.019× [1.000, 1.022] | 15,375 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 26,333 → 33,791 | 1.279× [1.069, 1.291] | 29,208 → 30,167 | 1.033× [0.559, 1.046] | 25,667 |
| SUM filtrata · prima chiamata | ms | 16,178 → 9,977 | 0.617× [0.607, 0.617] | 11,055 → 8,109 | 0.733× [0.692, 0.772] | 5,217 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.940× [0.913, 0.999] | 0,002 → 0,002 | 0.978× [0.955, 1.000] | 5,213 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 1.000× [0.948, 1.029] | 0,002 → 0,002 | 1.000× [0.999, 1.083] | 5,201 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,035 → 0,020 | 0.566× [0.479, 0.835] | 0,025 → 0,021 | 0.786× [0.729, 0.837] | 5,250 |
| GROUP BY COUNT · prima chiamata | ms | 15,686 → 10,234 | 0.656× [0.643, 0.656] | 11,227 → 8,029 | 0.706× [0.704, 0.752] | 20,145 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 → 0,003 | 0.932× [0.829, 0.945] | 0,004 → 0,003 | 0.778× [0.747, 1.088] | 19,252 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.986× [0.904, 1.000] | 0,003 → 0,003 | 0.942× [0.838, 1.048] | 19,189 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,020 → 0,013 | 0.626× [0.625, 0.869] | 0,013 → 0,010 | 0.777× [0.732, 0.858] | 19,672 |
| Ricerca puntuale · prima chiamata | µs | 80,458 → 61 | 0.810× [0.740, 0.814] | 283,625 → 122,375 | 0.430× [0.427, 0.432] | 50,500 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,209 → 2,541 | 1.150× [0.867, 1.251] | 2,458 → 2,208 | 0.854× [0.847, 1.130] | 20 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,125 → 2 | 1.000× [0.889, 1.021] | 2,208 → 2,041 | 0.924× [0.821, 1.060] | 18,625 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,792 → 6,542 | 1.000× [0.862, 1.043] | 6,959 → 6,916 | 0.994× [0.894, 1.529] | 23,667 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 190,792 → 194,125 | 1.017× [0.895, 1.230] | 442,417 → 270,625 | 0.612× [0.608, 0.613] | 173,833 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,541 → 35,333 | 1.093× [0.969, 1.152] | 34,667 → 32,041 | 0.922× [0.853, 0.975] | 144,500 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,625 → 31,875 | 1.021× [0.963, 1.026] | 32,250 → 31,666 | 0.982× [0.978, 0.987] | 136,291 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 53,292 → 50,959 | 0.956× [0.722, 1.047] | 51,584 → 39,708 | 0.770× [0.753, 0.918] | 148,916 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 35,672 → 19,516 | 0.547× [0.547, 0.547] | 74,719 → 32,609 | 0.436× [0.436, 0.436] | 8,969 |
| Picco RSS, commit | MiB | 13,344 → 13,266 | 0.995× [0.994, 0.995] | 13,359 → 13,281 | 0.995× [0.986, 0.999] | 9,359 |
| Picco RSS, consolidamento | MiB | — | — | 13,594 → 14,094 | 1.037× [1.029, 1.044] | — |
| Picco RSS, caricamento sql | MiB | 7,562 → 7,484 | 0.990× [0.990, 0.996] | 7,562 → 7,500 | 0.992× [0.978, 1.004] | 9,359 |
| File principale | MiB | 35,672 → 19,516 | 0.547× [0.547, 0.547] | 74,719 → 32,609 | 0.436× [0.436, 0.436] | 8,969 |
| File principale per riga | B/riga | 374,05 → 204,64 | 0.547× [0.547, 0.547] | 783,48 → 341,93 | 0.436× [0.436, 0.436] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,469 → 6,469 | 1.000× [1.000, 1.000] | 6,469 → 6,453 | 0.998× [0.995, 1.000] | 6,547 |
| Picco RSS | MiB | 14,516 → 14,500 | 0.999× [0.987, 0.999] | 15,328 → 15,297 | 0.998× [0.991, 1.014] | 11,719 |
| Picco RSS, riapertura | MiB | 14,516 → 14,500 | 0.999× [0.987, 0.999] | 15,328 → 15,297 | 0.998× [0.991, 1.014] | 11,719 |
| Picco RSS, transazione con rollback | MiB | 14,484 → 14,484 | 1.000× [0.986, 1.000] | 15,312 → 15,281 | 0.998× [0.992, 1.014] | 11,672 |
| RSS corrente | MiB | 14,516 → 14,500 | 0.999× [0.987, 0.999] | 15,328 → 15,297 | 0.998× [0.991, 1.014] | 11,719 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,780 → 4,432 | 1.173× [1.173, 1.173] | 3,753 → 4,727 | 1.260× [1.260, 1.260] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,891 → 3,779 | 0.642× [0.642, 0.642] | 12,253 → 6,735 | 0.550× [0.550, 0.550] | 0,885 |
| Potenza media attribuita | W | 1,1426 → 1,1901 | 1.042× [1.019, 1.091] | 1,0622 → 1,1209 | 1.055× [1.017, 1.100] | 1,2860 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 65 → 65 | 0.985× [0.942, 1.145] | 261 → 151 | 0.581× [0.537, 0.678] | 32 |
| CPU totale per riga logica del carico | ns/riga | 4.242,15 → 3.850,54 | 0.908× [0.850, 0.911] | 5.929,96 → 5.232,97 | 0.882× [0.847, 0.943] | 5.059,69 |
| CPU di sistema | ms | 94,624 → 69,112 | 0.740× [0.689, 0.741] | 177,909 → 120,813 | 0.692× [0.675, 0.828] | 78,927 |
| CPU totale | ms | 424,215 → 385,054 | 0.908× [0.850, 0.911] | 592,996 → 523,297 | 0.882× [0.847, 0.943] | 505,969 |
| CPU utente | ms | 330,942 → 315,942 | 0.955× [0.893, 0.960] | 425,112 → 400,160 | 0.964× [0.918, 0.983] | 427,042 |
| Occupazione CPU del processo | % | 89,95 → 88,51 | 0.984× [0.976, 0.989] | 88,07 → 88,17 | 0.998× [0.995, 1.016] | 96,63 |
| RSS corrente a fine telemetria | MiB | 14,516 → 14,500 | 0.999× [0.987, 0.999] | 15,328 → 15,297 | 0.998× [0.991, 1.014] | 11,703 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 8 → 0 | — | 0 |
| Velocità di lettura attribuita | KiB/s | 0 → 0 | — | 11,707 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 134,836 → 86,500 | 0.642× [0.642, 0.642] | 280,441 → 154,160 | 0.550× [0.550, 0.550] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 284,603 → 198,979 | 0.699× [0.688, 0.743] | 416,524 → 258,118 | 0.620× [0.592, 0.648] | 38,534 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 543,026 → 516,462 | 0.951× [0.942, 0.956] | 714,144 → 669,467 | 0.936× [0.934, 0.944] | 675,669 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.430,26 → 5.164,62 | 0.951× [0.942, 0.956] | 7.141,44 → 6.694,67 | 0.936× [0.934, 0.944] | 6.756,69 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 584 → 583 | 0.998× [0.980, 0.998] | 636 → 634 | 0.997× [0.986, 1.022] | 410 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,516 → 14,500 | 0.999× [0.987, 0.999] | 15,328 → 15,297 | 0.998× [0.991, 1.014] | 11,719 |
| Intervallo wall della telemetria | ms | 473,768 → 434,719 | 0.918× [0.864, 0.933] | 673,290 → 597,247 | 0.887× [0.849, 0.928] | 525,411 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 902,535 → 665,607 | 0.766× [0.710, 0.778] | 913,105 → 670,399 | 0.734× [0.689, 0.754] | 108,295 |
| Commit | ms | 902,535 → 665,607 | 0.766× [0.710, 0.778] | 913,105 → 670,399 | 0.734× [0.689, 0.754] | 8,917 |
| Caricamento con tutte le fasi previste | s | 3,863 → 3,516 | 0.910× [0.909, 0.935] | 5,682 → 4,950 | 0.870× [0.864, 0.882] | 3,336 |
| Righe, tutte le fasi previste | righe/s | 258.872,4 → 284.398,6 | 1.099× [1.069, 1.100] | 175.995,9 → 202.033,0 | 1.149× [1.134, 1.158] | 299.717,0 |
| Consolidamento | s | — | — | 1,874 → 1,435 | 0.771× [0.734, 0.772] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 465.116,28 → 413.804,52 | 0.908× [0.876, 0.970] | 387.056,82 → 289.871,88 | 0.882× [0.715, 0.994] | 42,44 |
| Caricamento durevole | s | 3,863 → 3,516 | 0.910× [0.909, 0.935] | 3,811 → 3,538 | 0.929× [0.918, 0.937] | 3,336 |
| Righe durevoli | righe/s | 258.872,4 → 284.398,6 | 1.099× [1.069, 1.100] | 262.382,0 → 282.620,1 | 1.076× [1.067, 1.090] | 299.717,0 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 52.151,24 → 47.318,91 | 0.939× [0.896, 0.993] | 53.120,29 → 51.480,05 | 0.969× [0.949, 0.980] | 54.249,94 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 108.495,17 → 108.594,14 | 0.973× [0.918, 1.004] | 111.520,02 → 116.049,67 | 1.199× [0.869, 1.270] | 17,03 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 121.329,77 → 113.633,78 | 0.942× [0.833, 1.070] | 99.011,86 → 120.606,89 | 1.065× [1.011, 1.350] | 4,75 |
| Caricamento SQL | s | 2,925 → 2,855 | 0.975× [0.952, 0.980] | 2,889 → 2,865 | 0.992× [0.984, 1.001] | 3,228 |
| Righe caricate | righe/s | 341.868,1 → 350.244,4 | 1.026× [1.020, 1.051] | 346.162,0 → 349.031,0 | 1.008× [0.999, 1.016] | 309.808,8 |
| Apertura e DDL | ms | 26,512 → 26,421 | 1.013× [0.997, 1.054] | 24,796 → 24,784 | 1.000× [0.972, 1.084] | 10,828 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 320.020,48 → 214.675,20 | 0.635× [0.530, 1.459] | 235.294,12 → 179.642,87 | 0.763× [0.619, 0.801] | 46.620,48 |
| Riapertura | ms | 5,374 → 6,000 | 1.145× [0.556, 1.580] | 4,911 → 5,144 | 1.048× [0.924, 1.622] | 0,968 |
| Transazione con rollback | µs | 69,916 → 69,417 | 0.993× [0.938, 1.029] | 74,875 → 69,208 | 0.937× [0.797, 0.965] | 23,542 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.373,67 → 26.696,57 | 0.981× [0.959, 1.112] | 26.461,05 → 25.434,42 | 0.961× [0.916, 1.078] | 7.317,95 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,090 → 0,125 | 1.266× [1.059, 1.451] | 0,120 → 0,123 | 1.021× [1.020, 1.030] | 24,273 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.206× [1.033, 1.222] | 0,001 → 0,001 | 1.094× [1.093, 1.306] | 23,561 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000958 → 0,000959 | 1.046× [0.959, 1.088] | 0,000917 → 0,001 | 1.045× [1.042, 1.143] | 23,492 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 1.051× [0.857, 1.168] | 0,007 → 0,009 | 1.090× [1.063, 1.319] | 23,622 |
| Equi-JOIN · prima chiamata | µs | 76,125 → 81,625 | 1.106× [1.016, 1.125] | 75,208 → 78,917 | 1.014× [0.963, 1.066] | 38,041 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,583 → 18,208 | 1.045× [0.989, 1.103] | 17,459 → 15,834 | 0.921× [0.907, 0.960] | 16,958 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,958 → 13,333 | 1.023× [0.964, 1.085] | 13,125 → 13,208 | 1.003× [0.981, 1.052] | 15,333 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,208 → 34,458 | 1.124× [1.104, 1.252] | 30,958 → 36,500 | 1.179× [0.996, 1.401] | 22,208 |
| SUM filtrata · prima chiamata | ms | 161,705 → 100,030 | 0.619× [0.572, 0.685] | 102,912 → 79,804 | 0.747× [0.730, 0.781] | 59,516 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.891× [0.386, 0.909] | 0,002 → 0,002 | 0.980× [0.951, 1.023] | 59,571 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,001 | 0.948× [0.946, 1.000] | 0,001 → 0,002 | 1.059× [1.000, 1.060] | 56,605 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,031 → 0,036 | 1.181× [0.875, 1.324] | 0,038 → 0,035 | 0.856× [0.753, 1.160] | 60,073 |
| GROUP BY COUNT · prima chiamata | ms | 167,054 → 108,838 | 0.645× [0.613, 0.698] | 108,399 → 82,401 | 0.753× [0.686, 0.761] | 211,555 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.074× [0.943, 1.146] | 0,003 → 0,003 | 1.072× [0.926, 1.716] | 210,554 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.065× [0.883, 1.158] | 0,003 → 0,003 | 1.032× [0.863, 1.077] | 209,498 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,026 → 0,027 | 1.017× [0.877, 1.221] | 0,030 → 0,029 | 0.921× [0.844, 0.954] | 211,018 |
| Ricerca puntuale · prima chiamata | µs | 102,083 → 95,709 | 0.938× [0.815, 0.957] | 311,959 → 159,208 | 0.506× [0.489, 0.546] | 76,750 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,250 → 2,458 | 1.113× [0.800, 1.222] | 2,542 → 3,208 | 1.033× [0.843, 1.426] | 21,375 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,125 | 1.020× [0.884, 1.041] | 2,084 → 2,042 | 1.000× [0.979, 1.019] | 19,250 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,125 → 10 | 1.727× [0.699, 2.667] | 7,500 → 13,042 | 1.854× [1.505, 1.863] | 23,333 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 198,750 → 196,917 | 0.978× [0.930, 1.047] | 649,333 → 392,625 | 0.586× [0.538, 0.615] | 169,167 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,625 → 33,333 | 1.035× [0.947, 1.072] | 33,625 → 32,542 | 0.981× [0.957, 1.052] | 135,709 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,875 → 31,875 | 0.987× [0.972, 1.000] | 32,292 → 31,500 | 0.975× [0.964, 1.018] | 132,125 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 54,667 → 54,416 | 0.995× [0.722, 1.112] | 53,917 → 57,208 | 1.062× [0.924, 1.317] | 147,625 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 368,109 → 208,109 | 0.565× [0.565, 0.565] | 752,109 → 336,109 | 0.447× [0.447, 0.447] | 96,062 |
| Picco RSS, commit | MiB | 13,469 → 13,312 | 0.993× [0.986, 0.995] | 13,422 → 13,359 | 0.993× [0.992, 1.006] | 9,516 |
| Picco RSS, consolidamento | MiB | — | — | 13,641 → 13,734 | 1.002× [1.002, 1.014] | — |
| Picco RSS, caricamento sql | MiB | 7,641 → 7,484 | 0.984× [0.975, 0.992] | 7,562 → 7,516 | 0.988× [0.984, 1.010] | 9,516 |
| File principale | MiB | 354,984 → 193,188 | 0.544× [0.544, 0.544] | 743,922 → 323,125 | 0.434× [0.434, 0.434] | 89,723 |
| File principale per riga | B/riga | 372,23 → 202,57 | 0.544× [0.544, 0.544] | 780,06 → 338,82 | 0.434× [0.434, 0.434] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,469 → 6,453 | 1.000× [0.998, 1.002] | 6,469 → 6,469 | 1.000× [0.998, 1.000] | 6,531 |
| Picco RSS | MiB | 14,656 → 14,625 | 0.998× [0.988, 1.000] | 15,438 → 15,344 | 0.993× [0.987, 0.997] | 11,938 |
| Picco RSS, riapertura | MiB | 14,656 → 14,625 | 0.998× [0.988, 1.000] | 15,422 → 15,344 | 0.993× [0.987, 0.997] | 11,938 |
| Picco RSS, transazione con rollback | MiB | 14,625 → 14,594 | 0.998× [0.989, 1.001] | 15,406 → 15,312 | 0.993× [0.988, 0.995] | 11,938 |
| RSS corrente | MiB | 14,656 → 14,625 | 0.998× [0.988, 1.000] | 15,438 → 15,344 | 0.993× [0.987, 0.997] | 11,797 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,800 → 4,473 | 1.177× [1.176, 1.177] | 3,763 → 4,758 | 1.264× [1.264, 1.268] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,894 → 3,775 | 0.641× [0.640, 0.641] | 12,232 → 6,718 | 0.549× [0.549, 0.551] | 0,881 |
| Potenza media attribuita | W | 1,2426 → 1,3311 | 1.071× [1.032, 1.076] | 1,1700 → 1,2658 | 1.082× [1.062, 1.088] | 1,2990 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 203 → 120 | 0.724× [0.313, 1.081] | 1.766 → 723 | 0.386× [0.384, 0.471] | 85 |
| CPU totale per riga logica del carico | ns/riga | 4.155,31 → 3.705,28 | 0.892× [0.883, 0.911] | 5.779,61 → 5.039,84 | 0.871× [0.869, 0.883] | 5.107,36 |
| CPU di sistema | s | 0,822 → 0,600 | 0.740× [0.713, 0.796] | 1,662 → 1,138 | 0.689× [0.655, 0.690] | 0,732 |
| CPU totale | s | 4,155 → 3,705 | 0.892× [0.883, 0.911] | 5,780 → 5,040 | 0.871× [0.869, 0.883] | 5,107 |
| CPU utente | s | 3,333 → 3,119 | 0.936× [0.918, 0.937] | 4,091 → 3,911 | 0.958× [0.944, 0.961] | 4,369 |
| Occupazione CPU del processo | % | 98,37 → 98,04 | 0.996× [0.995, 1.011] | 96,52 → 97,56 | 1.008× [1.007, 1.014] | 99,42 |
| RSS corrente a fine telemetria | MiB | 14,656 → 14,625 | 0.998× [0.988, 1.000] | 15,438 → 15,344 | 0.993× [0.987, 0.997] | 11,781 |
| Byte letti attribuiti dal sistema | KiB | 8 → 0 | 0.000× [0.000, 0.000] | 24 → 0 | 0.000× [0.000, 0.000] | 0 |
| Velocità di lettura attribuita | KiB/s | 1,939 → 0 | 0.000× [0.000, 0.000] | 4,008 → 0 | 0.000× [0.000, 0.000] | 0 |
| Byte scritti attribuiti dal sistema | GiB | 1,317 → 0,844 | 0.641× [0.640, 0.641] | 2,734 → 1,501 | 0.549× [0.549, 0.551] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 315,720 → 228,855 | 0.723× [0.700, 0.726] | 467,540 → 297,637 | 0.637× [0.627, 0.641] | 39,226 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 5,323 → 5,041 | 0.948× [0.944, 0.950] | 7,024 → 6,537 | 0.930× [0.930, 0.939] | 6,670 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.323,12 → 5.041,12 | 0.948× [0.944, 0.950] | 7.024,50 → 6.537,43 | 0.930× [0.930, 0.939] | 6.669,98 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 593 → 591 | 0.997× [0.981, 1.000] | 643 → 637 | 0.989× [0.980, 0.995] | 427 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,656 → 14,625 | 0.998× [0.988, 1.000] | 15,438 → 15,344 | 0.993× [0.987, 0.997] | 11,938 |
| Intervallo wall della telemetria | s | 4,273 → 3,776 | 0.886× [0.882, 0.915] | 5,988 → 5,166 | 0.863× [0.859, 0.876] | 5,136 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 60,69 → 64,01 | 0.983× [0.974, 1.055] | 113,10 → 66,00 | 0.982× [0.536, 1.077] | 91,42 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 548,32 → 562,37 | 0.992× [0.846, 1.101] | 627,70 → 542,34 | 0.994× [0.831, 1.044] | 46.515,20 |
| DELETE batch · frequenza di servizio | op/s | 54,24 → 57,46 | 0.984× [0.960, 1.059] | 96,39 → 58,57 | 0.991× [0.566, 1.067] | 91,23 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 60,01 → 62,74 | 0.994× [0.988, 1.046] | 105,91 → 63,00 | 1.003× [0.561, 1.070] | 90,59 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 676,30 → 675,96 | 0.927× [0.920, 1.041] | 817,13 → 737,43 | 0.996× [0.902, 1.020] | 16.365,28 |
| INSERT batch · frequenza di servizio | op/s | 54,93 → 57,41 | 0.986× [0.982, 1.045] | 93,75 → 57,44 | 1.005× [0.587, 1.063] | 90,08 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 62,37 → 62,14 | 0.996× [0.925, 1.000] | 102,37 → 64,39 | 0.966× [0.583, 1.098] | 84,92 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 514,57 → 496,23 | 0.964× [0.950, 0.970] | 567,26 → 517,96 | 0.996× [0.877, 1.085] | 28.154,79 |
| UPDATE batch · frequenza di servizio | op/s | 55,63 → 55,22 | 0.993× [0.929, 0.996] | 86,72 → 57,27 | 0.971× [0.614, 1.096] | 84,65 |
| Consolidamento | ms | 0 → 0 | — | 17,088 → 17,979 | 1.054× [0.951, 1.054] | 0 |
| Commit in preparazione | ms | 15,297 → 15,288 | 0.710× [0.505, 0.999] | 15,256 → 16,134 | 1.059× [0.947, 1.127] | 8,588 |
| Caricamento in preparazione | ms | 1,052 → 1,053 | 1.001× [0.994, 1.020] | 0,839 → 0,878 | 1.088× [0.896, 1.114] | 0,512 |
| Preparazione | ms | 43,251 → 40,988 | 0.869× [0.860, 0.948] | 56,892 → 62,015 | 1.072× [1.070, 1.090] | 19,567 |
| Apertura e schema in preparazione | ms | 25,932 → 24,888 | 1.010× [0.916, 1.096] | 23,091 → 27,003 | 1.169× [1.092, 1.182] | 10,474 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 63,79 → 65,77 | 1.034× [0.990, 1.068] | 104,38 → 68,51 | 0.815× [0.599, 1.060] | 90,79 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 604,25 → 571,88 | 0.979× [0.893, 1.012] | 648,37 → 597,37 | 0.962× [0.863, 1.097] | 83.769,35 |
| DELETE singolo · frequenza di servizio | op/s | 57,70 → 58,99 | 1.032× [0.980, 1.055] | 89,91 → 61,46 | 0.834× [0.626, 1.063] | 90,68 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 64,08 → 67,02 | 1.048× [0.973, 1.145] | 106,78 → 68,26 | 0.923× [0.585, 1.082] | 89,48 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 779,50 → 787,95 | 0.942× [0.827, 1.011] | 810,14 → 762,32 | 0.941× [0.861, 1.045] | 69.162,22 |
| INSERT singolo · frequenza di servizio | op/s | 59,12 → 61,76 | 1.045× [0.960, 1.118] | 94,34 → 62,76 | 0.915× [0.612, 1.079] | 89,35 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 64,66 → 65,95 | 1.020× [0.994, 1.088] | 116,97 → 69,24 | 0.740× [0.546, 1.067] | 83,70 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 780,24 → 765,48 | 0.946× [0.791, 1.063] | 798,88 → 774,57 | 0.983× [0.970, 1.097] | 57.591,38 |
| UPDATE singolo · frequenza di servizio | op/s | 59,33 → 60,72 | 1.023× [0.975, 1.069] | 102,10 → 63,49 | 0.767× [0.579, 1.070] | 83,57 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 18,602 → 17,695 | 1.048× [0.951, 1.053] | 9,597 → 17,732 | 0.994× [0.989, 2.051] | 10,943 |
| DELETE batch · P95 | ms | 20,610 → 19,655 | 0.954× [0.943, 1.048] | 18,520 → 19,661 | 0.953× [0.885, 1.303] | 12,044 |
| DELETE batch · P99 | ms | 21,509 → 20,674 | 0.982× [0.961, 1.037] | 21,565 → 20,680 | 0.955× [0.872, 0.997] | 15,836 |
| DELETE batch · minimo dei campioni | ms | 13,794 → 9,879 | 1.007× [0.716, 1.017] | 7,348 → 8,740 | 0.974× [0.627, 1.946] | 7,949 |
| DELETE batch · massimo dei campioni | ms | 21,550 → 23,903 | 1.108× [1.050, 1.194] | 21,577 → 21,620 | 1.005× [0.824, 1.005] | 18,214 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 16,553 → 15,714 | 1.028× [0.949, 1.043] | 7,993 → 15,706 | 1.010× [0.958, 2.195] | 10,920 |
| DELETE batch, commit e checkpoint · P95 | ms | 17,825 → 17,494 | 0.981× [0.945, 1.059] | 15,720 → 17,513 | 0.964× [0.925, 1.216] | 12,021 |
| DELETE batch, commit e checkpoint · P99 | ms | 18,530 → 18,342 | 1.059× [0.990, 1.060] | 18,647 → 18,071 | 0.955× [0.851, 1.005] | 15,805 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 12,561 → 8,587 | 1.015× [0.684, 1.026] | 6,097 → 7,590 | 0.984× [0.606, 2.078] | 7,928 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 18,585 → 22,467 | 1.198× [1.061, 1.241] | 18,752 → 18,876 | 1.013× [0.808, 1.077] | 18,192 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | ms | 1,433 → 1,418 | 0.996× [0.849, 1.638] | 1,442 → 1,415 | 0.987× [0.981, 1.043] | 0,020 |
| DELETE batch, esecuzione · P95 | ms | 2,854 → 2,775 | 0.990× [0.949, 1.008] | 2,800 → 2,781 | 0.960× [0.822, 1.069] | 0,025 |
| DELETE batch, esecuzione · P99 | ms | 2,865 → 2,808 | 0.976× [0.930, 1.065] | 2,896 → 2,820 | 0.974× [0.969, 0.974] | 0,031 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 1,064 → 1,086 | 0.996× [0.974, 1.048] | 1,142 → 1,077 | 0.944× [0.944, 0.958] | 0,011 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 2,889 → 2,906 | 0.970× [0.958, 1.117] | 2,917 → 2,846 | 0.963× [0.938, 0.976] | 0,034 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 18,002 → 17,046 | 1.007× [0.947, 1.047] | 9,807 → 17,807 | 0.973× [0.955, 1.831] | 11,003 |
| INSERT batch · P95 | ms | 19,922 → 19,840 | 0.996× [0.987, 1.012] | 16,908 → 19,814 | 0.973× [0.955, 1.180] | 12,832 |
| INSERT batch · P99 | ms | 20,844 → 20,868 | 1.001× [0.951, 1.044] | 18,759 → 20,693 | 1.101× [0.937, 1.103] | 15,916 |
| INSERT batch · minimo dei campioni | ms | 15,002 → 7,872 | 1.014× [0.496, 1.040] | 7,100 → 10,659 | 1.012× [0.675, 1.944] | 7,886 |
| INSERT batch · massimo dei campioni | ms | 23,746 → 25,034 | 1.054× [1.049, 1.070] | 19,109 → 20,811 | 1.052× [1.007, 1.089] | 16,793 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 16,716 → 15,861 | 1.024× [0.949, 1.041] | 8,453 → 16,072 | 0.985× [0.956, 1.995] | 10,941 |
| INSERT batch, commit e checkpoint · P95 | ms | 18,208 → 17,878 | 0.982× [0.982, 1.051] | 15,807 → 17,728 | 0.966× [0.953, 1.161] | 12,757 |
| INSERT batch, commit e checkpoint · P99 | ms | 18,649 → 18,750 | 1.004× [0.918, 1.005] | 17,454 → 18,605 | 1.066× [0.941, 1.160] | 15,845 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 14,216 → 6,991 | 0.979× [0.478, 1.049] | 6,101 → 9,094 | 1.019× [0.624, 2.090] | 7,804 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 21,582 → 23,221 | 1.045× [1.034, 1.076] | 17,964 → 19,160 | 1.035× [1.021, 1.067] | 16,701 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | ms | 1,194 → 1,236 | 1.001× [0.960, 1.271] | 1,128 → 1,148 | 1.017× [0.972, 1.047] | 0,058 |
| INSERT batch, esecuzione · P95 | ms | 2,224 → 2,120 | 1.003× [0.953, 1.568] | 2,165 → 2,154 | 0.991× [0.947, 0.999] | 0,076 |
| INSERT batch, esecuzione · P99 | ms | 2,333 → 2,166 | 0.964× [0.929, 0.972] | 2,253 → 2,182 | 0.969× [0.932, 0.992] | 0,086 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 810,333 → 838,167 | 1.001× [0.976, 1.034] | 885,917 → 858 | 0.992× [0.926, 1.042] | 37,167 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 2,429 → 2,319 | 1.025× [0.884, 1.033] | 2,305 → 2,255 | 0.979× [0.972, 0.996] | 0,094 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 17,734 → 17,817 | 1.030× [1.005, 1.073] | 9,535 → 17,667 | 1.031× [0.945, 1.966] | 11,915 |
| UPDATE batch · P95 | ms | 20,501 → 20,520 | 1.001× [1.001, 1.006] | 20,362 → 20,504 | 1.005× [0.960, 1.044] | 12,035 |
| UPDATE batch · P99 | ms | 21,334 → 22,401 | 1.051× [1.050, 1.087] | 21,399 → 21,372 | 1.000× [0.956, 1.055] | 13,908 |
| UPDATE batch · minimo dei campioni | ms | 13,800 → 9,944 | 0.933× [0.721, 1.032] | 7,494 → 10,472 | 0.996× [0.663, 2.066] | 8,905 |
| UPDATE batch · massimo dei campioni | ms | 22,287 → 25,433 | 1.057× [0.962, 1.249] | 22,290 → 24,459 | 0.998× [0.989, 1.097] | 15,921 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 15,746 → 16,018 | 1.017× [1.002, 1.101] | 8,123 → 15,711 | 1.014× [0.929, 2.067] | 11,881 |
| UPDATE batch, commit e checkpoint · P95 | ms | 17,837 → 18,173 | 1.010× [1.000, 1.019] | 17,624 → 17,851 | 1.010× [0.960, 1.057] | 12,002 |
| UPDATE batch, commit e checkpoint · P99 | ms | 18,680 → 19,793 | 1.062× [1.027, 1.094] | 18,669 → 18,765 | 1.005× [0.970, 1.065] | 13,877 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 12,430 → 7,865 | 0.939× [0.633, 1.041] | 6,124 → 8,882 | 1.001× [0.628, 2.158] | 8,862 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 19,543 → 22,786 | 1.116× [0.961, 1.352] | 19,347 → 22,904 | 0.999× [0.975, 1.184] | 15,868 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,636 → 1,979 | 1.089× [1.040, 1.210] | 1,410 → 1,593 | 0.988× [0.787, 1.389] | 0,032 |
| UPDATE batch, esecuzione · P95 | ms | 2,753 → 2,685 | 0.989× [0.975, 0.995] | 2,739 → 2,719 | 0.992× [0.964, 0.995] | 0,049 |
| UPDATE batch, esecuzione · P99 | ms | 2,785 → 2,732 | 0.981× [0.975, 0.994] | 2,839 → 2,730 | 0.959× [0.937, 0.992] | 0,056 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 1,127 → 1,146 | 1.008× [0.973, 1.016] | 1,118 → 1,083 | 0.968× [0.948, 1.077] | 0,020 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,855 → 2,836 | 0.994× [0.970, 1.018] | 2,942 → 2,753 | 0.937× [0.928, 0.987] | 0,058 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 17,096 → 16,945 | 0.967× [0.957, 1.045] | 10,132 → 16,950 | 1.295× [0.999, 1.762] | 10,970 |
| DELETE singolo · P95 | ms | 18,796 → 18,809 | 1.016× [1.001, 1.051] | 16,756 → 18,806 | 1.012× [0.998, 1.179] | 11,908 |
| DELETE singolo · P99 | ms | 19,673 → 19,752 | 1.059× [0.864, 1.066] | 18,117 → 19,821 | 1.104× [1.001, 1.110] | 15,971 |
| DELETE singolo · minimo dei campioni | ms | 13,976 → 9,915 | 0.776× [0.642, 0.994] | 6,404 → 7,875 | 1.006× [0.564, 2.479] | 8,874 |
| DELETE singolo · massimo dei campioni | ms | 19,725 → 21,836 | 1.087× [1.078, 1.107] | 23,792 → 23,642 | 0.995× [0.994, 1.100] | 16,699 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 15,641 → 15,482 | 0.990× [0.945, 1.012] | 8,807 → 15,501 | 1.344× [1.005, 1.799] | 10,956 |
| DELETE singolo, commit e checkpoint · P95 | ms | 16,728 → 16,781 | 1.003× [0.970, 1.057] | 15,024 → 16,606 | 1.066× [0.992, 1.116] | 11,888 |
| DELETE singolo, commit e checkpoint · P99 | ms | 17,665 → 17,643 | 1.019× [0.872, 1.061] | 17,016 → 17,537 | 1.041× [1.009, 1.060] | 15,951 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 12,854 → 8,487 | 0.747× [0.648, 1.003] | 5,344 → 6,642 | 1.011× [0.521, 2.719] | 8,862 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 17,947 → 19,411 | 1.082× [1.030, 1.137] | 21,183 → 21,408 | 1.011× [0.955, 1.040] | 16,678 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | ms | 1,398 → 1,569 | 1.093× [1.044, 1.468] | 1,258 → 1,369 | 1.008× [0.793, 1.363] | 0,011 |
| DELETE singolo, esecuzione · P95 | ms | 2,421 → 2,400 | 1.004× [0.953, 1.015] | 2,468 → 2,361 | 0.970× [0.951, 0.988] | 0,017 |
| DELETE singolo, esecuzione · P99 | ms | 2,545 → 2,483 | 0.993× [0.908, 1.028] | 2,565 → 2,384 | 0.952× [0.929, 0.964] | 0,019 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 935,541 → 948,042 | 1.013× [0.982, 1.029] | 996,041 → 993 | 0.980× [0.951, 0.997] | 5,667 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 2,638 → 2,485 | 1.020× [0.909, 1.035] | 2,661 → 2,572 | 0.970× [0.965, 1.015] | 0,022 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 16,816 → 15,942 | 0.948× [0.900, 1.049] | 9,568 → 16,490 | 1.049× [0.979, 1.765] | 11,024 |
| INSERT singolo · P95 | ms | 18,591 → 17,685 | 0.951× [0.886, 1.056] | 17,568 → 17,893 | 1.071× [0.948, 1.119] | 13,041 |
| INSERT singolo · P99 | ms | 19,468 → 18,585 | 0.985× [0.955, 1.042] | 18,575 → 18,820 | 1.121× [0.853, 1.336] | 15,973 |
| INSERT singolo · minimo dei campioni | ms | 12,852 → 7,880 | 0.996× [0.531, 1.077] | 6,271 → 10,740 | 1.008× [0.683, 2.400] | 7,874 |
| INSERT singolo · massimo dei campioni | ms | 21,941 → 18,615 | 0.952× [0.789, 0.987] | 19,634 → 20,989 | 1.007× [0.930, 1.368] | 16,002 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 15,662 → 14,905 | 0.951× [0.881, 1.014] | 8,340 → 15,019 | 1.088× [0.955, 1.896] | 11,009 |
| INSERT singolo, commit e checkpoint · P95 | ms | 16,808 → 16,233 | 0.966× [0.890, 1.037] | 15,539 → 16,668 | 1.093× [0.973, 1.142] | 13,021 |
| INSERT singolo, commit e checkpoint · P99 | ms | 17,215 → 16,840 | 0.978× [0.920, 0.991] | 17,140 → 17,013 | 1.120× [0.845, 1.361] | 15,952 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 11,643 → 6,843 | 1.008× [0.494, 1.080] | 5,338 → 9,708 | 1.006× [0.680, 2.618] | 7,860 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 20,985 → 16,854 | 0.921× [0.796, 0.933] | 17,498 → 18,870 | 1.012× [0.917, 1.358] | 15,985 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | ms | 1,088 → 1,063 | 0.994× [0.966, 1.461] | 1,085 → 1,090 | 1.004× [0.951, 1.051] | 0,014 |
| INSERT singolo, esecuzione · P95 | ms | 2,122 → 2,060 | 0.991× [0.962, 1.031] | 2,089 → 2,077 | 0.995× [0.919, 0.995] | 0,020 |
| INSERT singolo, esecuzione · P99 | ms | 2,292 → 2,103 | 1.005× [0.900, 1.044] | 2,161 → 2,118 | 0.982× [0.888, 0.993] | 0,026 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 775,041 → 815,709 | 1.043× [0.983, 1.052] | 830,500 → 808,916 | 0.978× [0.956, 0.983] | 6,667 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 2,390 → 2,204 | 0.982× [0.918, 1.019] | 2,175 → 2,150 | 0.986× [0.892, 0.988] | 0,029 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 16,718 → 16,659 | 0.996× [0.881, 1.033] | 8,812 → 16,623 | 1.404× [0.996, 1.901] | 11,914 |
| UPDATE singolo · P95 | ms | 18,399 → 17,789 | 0.967× [0.936, 1.053] | 15,335 → 18,354 | 1.197× [1.006, 1.203] | 12,021 |
| UPDATE singolo · P99 | ms | 19,181 → 18,523 | 0.966× [0.931, 1.051] | 17,489 → 18,537 | 1.057× [0.959, 1.105] | 14,906 |
| UPDATE singolo · minimo dei campioni | ms | 13,312 → 9,742 | 0.940× [0.732, 1.136] | 6,277 → 8,955 | 1.026× [0.655, 2.178] | 9,277 |
| UPDATE singolo · massimo dei campioni | ms | 19,278 → 19,446 | 1.009× [0.961, 1.041] | 18,341 → 19,413 | 1.053× [0.922, 1.058] | 16,893 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 15,506 → 15,423 | 0.995× [0.868, 0.999] | 7,487 → 15,441 | 1.579× [0.998, 2.091] | 11,897 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 16,661 → 16,611 | 0.997× [0.907, 1.042] | 13,762 → 16,618 | 1.169× [0.994, 1.218] | 12,003 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 16,959 → 16,708 | 0.985× [0.909, 1.070] | 16,034 → 16,865 | 1.069× [0.996, 1.075] | 14,873 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 12,118 → 8,597 | 0.942× [0.709, 1.036] | 5,243 → 7,825 | 1.009× [0.618, 2.421] | 9,259 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 17,077 → 17,219 | 0.999× [0.949, 1.008] | 16,208 → 17,227 | 1.074× [0.929, 1.081] | 16,845 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | ms | 1,176 → 1,167 | 0.993× [0.964, 1.327] | 1,195 → 1,155 | 0.971× [0.951, 0.974] | 0,016 |
| UPDATE singolo, esecuzione · P95 | ms | 2,335 → 2,263 | 0.999× [0.945, 1.413] | 2,249 → 2,250 | 1.001× [0.952, 1.128] | 0,025 |
| UPDATE singolo, esecuzione · P99 | ms | 2,399 → 2,332 | 1.021× [0.926, 1.036] | 2,365 → 2,334 | 0.987× [0.974, 0.999] | 0,032 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 176,291 → 142,042 | 1.027× [0.749, 1.058] | 195,250 → 215,709 | 1.133× [0.934, 1.246] | 10,125 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 2,507 → 2,537 | 1.012× [0.895, 2.121] | 2,427 → 2,395 | 0.979× [0.978, 0.987] | 0,033 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 112,438 → 96,359 | 0.855× [0.854, 0.863] | 112,719 → 96,672 | 0.858× [0.856, 0.861] | 0,020 |
| File principale | MiB | 100,344 → 94,078 | 0.938× [0.938, 0.938] | 100,938 → 94,594 | 0.937× [0.937, 0.937] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,599 → 2,639 | 1.015× [1.015, 1.016] | 2,589 → 2,630 | 1.016× [1.016, 1.016] | 600,800 |
| Potenza media attribuita | W | 0,0456 → 0,0390 | 0.888× [0.762, 1.005] | 0,0737 → 0,0402 | 0.848× [0.542, 1.011] | 0,0043 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 11.416 → 11.394 | 0.999× [0.998, 1.084] | 11.357 → 11.420 | 1.000× [0.996, 1.007] | 7.452 |
| CPU di sistema | s | 1,057 → 1,054 | 1.052× [0.989, 1.151] | 0,930 → 1,069 | 1.017× [0.965, 1.156] | 0,311 |
| CPU totale | s | 1,959 → 1,935 | 1.030× [0.970, 1.111] | 1,726 → 1,931 | 1.010× [0.952, 1.119] | 0,360 |
| CPU utente | ms | 902,468 → 880,590 | 1.003× [0.948, 1.064] | 798,434 → 858,956 | 1.001× [0.936, 1.076] | 48,238 |
| Occupazione CPU del processo | % | 18,57 → 19,40 | 1.049× [1.002, 1.083] | 26,36 → 19,27 | 0.924× [0.674, 1.023] | 5,26 |
| RSS corrente a fine telemetria | MiB | 9,734 → 9,641 | 0.989× [0.981, 0.997] | 10,188 → 9,969 | 0.979× [0.973, 0.997] | 7,109 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 260,770 → 248,289 | 0.952× [0.952, 0.952] | 261,320 → 248,809 | 0.952× [0.952, 0.952] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 24,266 → 23,884 | 0.970× [0.928, 0.984] | 39,908 → 24,556 | 0.871× [0.574, 1.023] | 1,716 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 481,416 → 405,747 | 0.872× [0.782, 0.972] | 448,730 → 415,804 | 0.927× [0.900, 0.940] | 29,347 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 145 → 132 | 0.904× [0.876, 0.972] | 144 → 131 | 0.897× [0.694, 1.029] | 32 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,734 → 9,641 | 0.989× [0.981, 0.997] | 10,188 → 9,969 | 0.979× [0.973, 0.997] | 7,109 |
| Intervallo wall della telemetria | s | 10,746 → 10,396 | 0.981× [0.967, 1.026] | 6,548 → 10,132 | 1.093× [0.931, 1.660] | 6,840 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 49,07 → 48,85 | 1.006× [0.988, 1.010] | 49,58 → 48,44 | 0.972× [0.964, 0.990] | 82,47 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 138,85 → 146,11 | 1.052× [1.027, 1.076] | 139,08 → 144,01 | 1.026× [1.024, 1.052] | 47.813,49 |
| DELETE batch · frequenza di servizio | op/s | 36,31 → 36,73 | 1.021× [0.998, 1.024] | 36,65 → 36,17 | 0.986× [0.986, 0.999] | 82,32 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 48,88 → 48,30 | 0.993× [0.965, 1.010] | 49,34 → 48,74 | 0.993× [0.927, 1.012] | 84,99 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 229,68 → 244,02 | 1.062× [1.047, 1.084] | 231,04 → 242,35 | 1.050× [1.028, 1.052] | 16.734,67 |
| INSERT batch · frequenza di servizio | op/s | 40,34 → 40,34 | 1.008× [0.978, 1.019] | 40,66 → 40,58 | 0.999× [0.947, 1.019] | 84,57 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 49,57 → 49,77 | 0.994× [0.970, 1.007] | 49,89 → 48,08 | 0.968× [0.920, 0.969] | 83,59 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 140,14 → 146,26 | 1.044× [1.023, 1.071] | 140,24 → 143,90 | 1.024× [1.013, 1.058] | 27.932,92 |
| UPDATE batch · frequenza di servizio | op/s | 36,62 → 37,17 | 1.014× [0.983, 1.016] | 36,80 → 36,04 | 0.980× [0.953, 0.982] | 83,35 |
| Consolidamento | ms | 0 → 0 | — | 25,901 → 24,308 | 0.965× [0.936, 0.970] | 0 |
| Commit in preparazione | ms | 20,281 → 20,399 | 1.006× [0.914, 1.107] | 19,435 → 20,379 | 1.048× [0.997, 1.103] | 8,285 |
| Caricamento in preparazione | ms | 2,978 → 2,893 | 0.958× [0.924, 0.972] | 2,856 → 2,883 | 1.010× [1.002, 1.011] | 4,736 |
| Preparazione | ms | 49,706 → 48,936 | 1.005× [0.924, 1.111] | 70,718 → 72,829 | 1.030× [1.029, 1.050] | 23,960 |
| Apertura e schema in preparazione | ms | 24,834 → 25,690 | 1.009× [0.932, 1.135] | 22,464 → 25,252 | 1.103× [1.081, 1.176] | 9,136 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 61,96 → 63,73 | 1.029× [0.979, 1.039] | 60,82 → 61,23 | 1.003× [0.982, 1.007] | 84,51 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 178,77 → 189,70 | 1.056× [1.049, 1.080] | 180,84 → 187,86 | 1.034× [1.033, 1.053] | 81.632,99 |
| DELETE singolo · frequenza di servizio | op/s | 46,01 → 47,70 | 1.041× [0.998, 1.042] | 45,49 → 46,11 | 1.013× [0.995, 1.015] | 84,41 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 61,20 → 61,02 | 0.980× [0.953, 1.014] | 60,28 → 58,33 | 0.999× [0.945, 1.003] | 84,24 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 236,26 → 246,38 | 1.054× [1.036, 1.071] | 238,36 → 250,68 | 1.053× [1.047, 1.055] | 75.141,08 |
| INSERT singolo · frequenza di servizio | op/s | 48,68 → 48,90 | 0.991× [0.976, 1.022] | 48,08 → 47,34 | 1.009× [0.964, 1.013] | 84,14 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 62,97 → 62,50 | 0.993× [0.949, 1.033] | 63,35 → 62,34 | 0.990× [0.977, 0.992] | 84,76 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 195,66 → 204,09 | 1.042× [1.041, 1.061] | 195,87 → 203,98 | 1.041× [1.037, 1.045] | 43.557,14 |
| UPDATE singolo · frequenza di servizio | op/s | 47,66 → 47,85 | 1.004× [0.974, 1.035] | 47,82 → 47,75 | 1.001× [0.992, 1.004] | 84,57 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 27,613 → 27,339 | 0.987× [0.975, 1.024] | 27,255 → 27,352 | 1.000× [0.979, 1.007] | 11,962 |
| DELETE batch · P95 | ms | 29,064 → 28,302 | 0.974× [0.972, 0.975] | 29,010 → 29,267 | 1.009× [1.008, 1.010] | 12,008 |
| DELETE batch · minimo dei campioni | ms | 25,112 → 24,451 | 1.004× [0.888, 1.018] | 23,018 → 25,396 | 1.100× [1.008, 1.103] | 10,940 |
| DELETE batch · massimo dei campioni | ms | 29,278 → 28,370 | 0.966× [0.808, 0.976] | 29,106 → 30,208 | 1.038× [1.037, 1.199] | 18,597 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 20,400 → 20,603 | 1.001× [0.990, 1.042] | 20,090 → 20,443 | 1.013× [0.991, 1.023] | 11,939 |
| DELETE batch, commit e checkpoint · P95 | ms | 21,919 → 21,431 | 0.979× [0.978, 0.985] | 21,872 → 22,232 | 1.017× [1.016, 1.022] | 11,987 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 17,873 → 17,854 | 1.024× [0.870, 1.065] | 15,809 → 18,621 | 1.178× [1.031, 1.179] | 10,930 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 21,977 → 21,506 | 0.978× [0.778, 0.979] | 21,887 → 23,088 | 1.047× [1.046, 1.289] | 18,575 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | ms | 7,203 → 6,825 | 0.948× [0.930, 0.977] | 7,179 → 6,981 | 0.977× [0.944, 0.982] | 0,022 |
| DELETE batch, esecuzione · P95 | ms | 7,310 → 6,995 | 0.952× [0.938, 0.967] | 7,284 → 7,070 | 0.979× [0.967, 0.989] | 0,026 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 7,035 → 6,743 | 0.958× [0.924, 0.969] | 7,085 → 6,718 | 0.960× [0.940, 0.961] | 0,009 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 7,375 → 7,196 | 0.970× [0.915, 0.993] | 7,376 → 7,293 | 0.989× [0.978, 1.072] | 0,027 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 24,945 → 24,901 | 0.998× [0.959, 1.003] | 24,875 → 24,943 | 1.000× [0.981, 1.040] | 11,935 |
| INSERT batch · P95 | ms | 25,948 → 25,932 | 0.998× [0.997, 1.003] | 25,894 → 25,958 | 1.002× [1.001, 1.006] | 11,978 |
| INSERT batch · minimo dei campioni | ms | 22,850 → 21,901 | 0.996× [0.951, 1.002] | 20,886 → 21,875 | 1.050× [0.956, 1.087] | 10,795 |
| INSERT batch · massimo dei campioni | ms | 27,674 → 25,994 | 0.938× [0.935, 1.034] | 27,972 → 27,968 | 1.000× [0.895, 1.315] | 11,990 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 20,567 → 20,848 | 1.014× [0.968, 1.015] | 20,543 → 20,824 | 1.009× [0.987, 1.056] | 11,875 |
| INSERT batch, commit e checkpoint · P95 | ms | 21,605 → 21,833 | 1.010× [1.007, 1.016] | 21,565 → 21,847 | 1.010× [1.010, 1.015] | 11,919 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 18,626 → 17,751 | 1.007× [0.949, 1.008] | 16,581 → 17,854 | 1.077× [0.969, 1.123] | 10,734 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 21,851 → 21,935 | 1.004× [0.938, 1.037] | 23,649 → 22,236 | 0.940× [0.883, 1.387] | 11,926 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | ms | 4,344 → 4,094 | 0.942× [0.934, 0.952] | 4,325 → 4,126 | 0.953× [0.952, 0.955] | 0,060 |
| INSERT batch, esecuzione · P95 | ms | 4,398 → 4,172 | 0.945× [0.944, 0.955] | 4,411 → 4,184 | 0.951× [0.948, 0.959] | 0,072 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 4,224 → 4,013 | 0.963× [0.930, 0.963] | 4,262 → 4,057 | 0.952× [0.926, 0.956] | 0,025 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 4,442 → 4,386 | 0.937× [0.738, 0.992] | 4,447 → 4,264 | 0.972× [0.941, 1.276] | 0,074 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 27,292 → 27,471 | 1.008× [1.006, 1.035] | 27,297 → 27,497 | 1.007× [0.975, 1.011] | 11,983 |
| UPDATE batch · P95 | ms | 28,429 → 29,327 | 1.040× [0.981, 1.064] | 29,221 → 28,550 | 1.008× [0.977, 1.012] | 12,096 |
| UPDATE batch · minimo dei campioni | ms | 24,353 → 24,522 | 1.006× [0.973, 1.010] | 24,339 → 25,419 | 1.022× [1.008, 1.087] | 11,127 |
| UPDATE batch · massimo dei campioni | ms | 29,224 → 29,502 | 1.000× [0.978, 1.055] | 29,229 → 35,331 | 1.247× [0.862, 1.890] | 12,525 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 20,267 → 20,609 | 1.027× [1.012, 1.048] | 20,158 → 20,496 | 1.017× [0.991, 1.027] | 11,946 |
| UPDATE batch, commit e checkpoint · P95 | ms | 21,147 → 22,202 | 1.058× [0.995, 1.086] | 22,044 → 21,754 | 1.023× [0.980, 1.037] | 12,064 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 17,240 → 17,755 | 1.024× [0.970, 1.035] | 17,175 → 18,325 | 1.068× [1.013, 1.132] | 11,090 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 21,735 → 22,712 | 1.080× [0.990, 1.081] | 22,048 → 28,416 | 1.338× [0.831, 2.134] | 12,473 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 7,134 → 6,782 | 0.951× [0.936, 0.979] | 7,143 → 6,903 | 0.972× [0.938, 0.989] | 0,035 |
| UPDATE batch, esecuzione · P95 | ms | 7,307 → 7,124 | 0.971× [0.965, 0.989] | 7,217 → 7,165 | 0.993× [0.937, 1.002] | 0,043 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 6,993 → 6,696 | 0.960× [0.938, 0.971] | 7,031 → 6,673 | 0.947× [0.936, 0.966] | 0,031 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 7,497 → 7,602 | 0.999× [0.862, 1.026] | 7,239 → 7,290 | 1.011× [1.000, 1.095] | 0,046 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 21,916 → 20,950 | 0.956× [0.955, 1.001] | 21,942 → 21,861 | 0.997× [0.996, 1.022] | 11,958 |
| DELETE singolo · P95 | ms | 22,946 → 21,977 | 0.958× [0.956, 1.000] | 22,968 → 22,961 | 1.000× [0.996, 1.119] | 12,958 |
| DELETE singolo · minimo dei campioni | ms | 20,016 → 19,100 | 0.948× [0.914, 0.981] | 18,936 → 19,911 | 1.057× [0.952, 1.110] | 10,910 |
| DELETE singolo · massimo dei campioni | ms | 22,955 → 22,925 | 0.999× [0.923, 1.306] | 26,064 → 26,089 | 1.086× [0.995, 1.087] | 12,976 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 16,372 → 15,802 | 0.969× [0.954, 1.016] | 16,437 → 16,456 | 1.012× [1.001, 1.043] | 11,942 |
| DELETE singolo, commit e checkpoint · P95 | ms | 17,373 → 16,781 | 0.964× [0.963, 0.999] | 17,447 → 17,574 | 1.007× [0.976, 1.163] | 12,944 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 14,513 → 13,800 | 0.953× [0.893, 1.000] | 13,465 → 14,505 | 1.103× [0.960, 1.160] | 10,893 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 17,446 → 17,468 | 1.001× [0.960, 1.414] | 20,347 → 20,666 | 1.104× [1.010, 1.132] | 12,962 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | ms | 5,524 → 5,246 | 0.954× [0.930, 0.956] | 5,519 → 5,281 | 0.963× [0.945, 0.968] | 0,012 |
| DELETE singolo, esecuzione · P95 | ms | 5,661 → 5,601 | 0.980× [0.955, 1.019] | 5,677 → 5,480 | 0.978× [0.950, 0.988] | 0,015 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 5,428 → 5,097 | 0.938× [0.934, 0.939] | 5,443 → 5,148 | 0.946× [0.935, 0.952] | 0,008 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 6,315 → 5,877 | 0.910× [0.814, 0.931] | 5,743 → 5,898 | 1.022× [0.967, 1.038] | 0,020 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 20,648 → 20,309 | 1.013× [0.956, 1.026] | 20,646 → 20,360 | 0.986× [0.964, 1.051] | 11,986 |
| INSERT singolo · P95 | ms | 21,174 → 21,514 | 1.005× [0.973, 1.057] | 21,544 → 22,315 | 0.993× [0.871, 1.053] | 12,030 |
| INSERT singolo · minimo dei campioni | ms | 18,141 → 18,361 | 1.011× [0.962, 1.061] | 18,251 → 19,285 | 1.057× [0.959, 1.063] | 10,891 |
| INSERT singolo · massimo dei campioni | ms | 22,119 → 22,662 | 1.025× [0.985, 1.293] | 24,961 → 25,311 | 1.014× [0.924, 1.055] | 12,067 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 16,260 → 16,344 | 1.034× [0.959, 1.056] | 16,413 → 16,387 | 0.998× [0.969, 1.071] | 11,971 |
| INSERT singolo, commit e checkpoint · P95 | ms | 17,029 → 17,388 | 1.015× [0.971, 1.039] | 17,351 → 18,363 | 1.000× [0.868, 1.076] | 12,013 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 13,960 → 14,427 | 1.027× [0.970, 1.097] | 14,094 → 15,279 | 1.084× [0.961, 1.096] | 10,884 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 17,189 → 18,617 | 1.088× [1.037, 1.367] | 20,402 → 21,151 | 1.037× [0.922, 1.079] | 12,059 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | ms | 4,207 → 4,005 | 0.952× [0.946, 0.963] | 4,179 → 3,966 | 0.950× [0.949, 0.950] | 0,014 |
| INSERT singolo, esecuzione · P95 | ms | 4,407 → 4,355 | 1.016× [0.933, 1.026] | 4,268 → 4,134 | 0.973× [0.946, 0.976] | 0,017 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 4,138 → 3,932 | 0.950× [0.941, 0.961] | 4,119 → 3,908 | 0.947× [0.947, 0.964] | 0,007 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 4,803 → 4,613 | 0.886× [0.745, 0.961] | 4,468 → 4,171 | 0.934× [0.911, 0.950] | 0,020 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 21,108 → 21,371 | 1.012× [0.935, 1.018] | 21,122 → 21,364 | 1.013× [1.011, 1.013] | 11,950 |
| UPDATE singolo · P95 | ms | 22,141 → 22,455 | 1.014× [0.973, 1.021] | 23,046 → 22,440 | 0.978× [0.971, 1.013] | 11,994 |
| UPDATE singolo · minimo dei campioni | ms | 16,548 → 16,654 | 1.001× [0.996, 1.009] | 15,647 → 16,459 | 1.052× [1.001, 1.112] | 9,051 |
| UPDATE singolo · massimo dei campioni | ms | 22,999 → 22,478 | 1.015× [0.938, 1.197] | 23,085 → 22,585 | 1.019× [0.973, 1.181] | 12,321 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 15,763 → 16,281 | 1.036× [0.935, 1.037] | 15,748 → 16,217 | 1.030× [1.028, 1.032] | 11,930 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 16,807 → 17,226 | 1.021× [0.972, 1.048] | 17,666 → 17,221 | 0.986× [0.975, 1.027] | 11,976 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 14,136 → 13,185 | 0.903× [0.902, 1.011] | 13,717 → 13,148 | 0.958× [0.854, 1.121] | 9,036 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 17,535 → 17,270 | 1.024× [0.942, 1.280] | 17,675 → 17,448 | 1.039× [0.976, 1.243] | 12,296 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | ms | 5,356 → 5,110 | 0.955× [0.944, 0.962] | 5,364 → 5,123 | 0.958× [0.955, 0.966] | 0,021 |
| UPDATE singolo, esecuzione · P95 | ms | 5,507 → 5,241 | 0.952× [0.943, 0.960] | 5,429 → 5,282 | 0.973× [0.955, 0.975] | 0,050 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 121 → 125,791 | 1.053× [0.538, 1.060] | 154,833 → 157,417 | 1.044× [0.972, 1.050] | 8,250 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 5,544 → 5,251 | 0.943× [0.941, 0.958] | 5,496 → 5,329 | 0.953× [0.950, 0.984] | 0,052 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 96,656 → 80,422 | 0.832× [0.831, 0.832] | 96,969 → 80,344 | 0.830× [0.829, 0.835] | 0,133 |
| File principale | MiB | 84,844 → 67,688 | 0.798× [0.798, 0.798] | 89,281 → 70,844 | 0.793× [0.793, 0.793] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,745 → 2,942 | 1.072× [1.072, 1.072] | 2,670 → 2,867 | 1.074× [1.074, 1.076] | 26,088 |
| Potenza media attribuita | W | 0,4551 → 0,4415 | 0.965× [0.962, 0.974] | 0,4605 → 0,4416 | 0.950× [0.948, 0.968] | 0,0055 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2.631 → 2.589 | 0.986× [0.973, 0.987] | 2.628 → 2.581 | 0.982× [0.979, 0.987] | 1.510 |
| CPU di sistema | ms | 275,940 → 262,306 | 0.951× [0.939, 0.959] | 275,851 → 262,715 | 0.955× [0.943, 0.964] | 61,717 |
| CPU totale | s | 1,052 → 0,988 | 0.941× [0.923, 0.943] | 1,057 → 1,001 | 0.950× [0.942, 0.952] | 0,074 |
| CPU utente | ms | 777,023 → 726,166 | 0.935× [0.917, 0.940] | 778,151 → 739,201 | 0.951× [0.935, 0.953] | 13,329 |
| Occupazione CPU del processo | % | 35,45 → 33,69 | 0.956× [0.937, 0.957] | 35,48 → 33,70 | 0.942× [0.939, 0.957] | 5,13 |
| RSS corrente a fine telemetria | MiB | 11,797 → 11,266 | 0.960× [0.812, 0.961] | 15,375 → 13,344 | 0.867× [0.865, 0.873] | 8,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 232,898 → 199,148 | 0.855× [0.855, 0.855] | 238,406 → 203,094 | 0.852× [0.852, 0.854] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 78,471 → 68,109 | 0.868× [0.867, 0.870] | 80,056 → 68,340 | 0.853× [0.841, 0.858] | 2,402 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,355 → 1,286 | 0.949× [0.948, 0.961] | 1,370 → 1,312 | 0.961× [0.948, 0.962] | 0,008 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 164 → 158 | 0.994× [0.527, 0.994] | 265 → 225 | 0.845× [0.840, 0.867] | 124 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,797 → 11,266 | 0.960× [0.812, 0.961] | 15,375 → 13,344 | 0.867× [0.865, 0.873] | 8,672 |
| Intervallo wall della telemetria | s | 2,968 → 2,924 | 0.985× [0.983, 0.986] | 2,978 → 2,972 | 1.001× [0.993, 1.013] | 1,443 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 11,57 → 14,43 | 1.263× [1.046, 1.264] | 11,75 → 12,32 | 1.063× [1.025, 1.063] | 83,62 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 14,91 → 16,06 | 1.077× [1.077, 1.093] | 15,18 → 16,07 | 1.060× [1.028, 1.076] | 95.238,10 |
| DELETE batch · frequenza di servizio | op/s | 6,52 → 7,57 | 1.164× [1.060, 1.183] | 6,63 → 6,97 | 1.045× [1.040, 1.069] | 83,54 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 11,30 → 17,08 | 1.240× [1.098, 2.764] | 11,60 → 12,26 | 1.025× [1.008, 1.057] | 83,57 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 27,23 → 29,14 | 1.071× [1.045, 1.071] | 27,56 → 28,92 | 1.044× [1.035, 1.074] | 32.243,50 |
| INSERT batch · frequenza di servizio | op/s | 8,01 → 10,77 | 1.177× [1.090, 2.104] | 8,20 → 8,61 | 1.039× [1.021, 1.050] | 83,35 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 11,55 → 17,52 | 1.264× [1.065, 1.537] | 11,85 → 12,13 | 1.040× [1.024, 1.044] | 83,83 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 14,96 → 16,18 | 1.080× [1.075, 1.082] | 15,20 → 16,20 | 1.066× [1.053, 1.074] | 31.537,45 |
| UPDATE batch · frequenza di servizio | op/s | 6,54 → 8,41 | 1.167× [1.070, 1.300] | 6,66 → 6,94 | 1.048× [1.042, 1.056] | 83,60 |
| Consolidamento | ms | 0 → 0 | — | 132,812 → 109,241 | 0.823× [0.787, 0.854] | 0 |
| Commit in preparazione | ms | 84,447 → 56,873 | 0.903× [0.673, 0.995] | 78,676 → 79,579 | 1.011× [0.910, 1.069] | 14,155 |
| Caricamento in preparazione | ms | 20,362 → 20,585 | 1.005× [0.960, 1.025] | 20,383 → 20,542 | 1.006× [1.001, 1.030] | 48,456 |
| Preparazione | ms | 131,679 → 101,497 | 0.906× [0.771, 1.015] | 260,631 → 239,237 | 0.918× [0.892, 0.978] | 73,037 |
| Apertura e schema in preparazione | ms | 26,396 → 23,851 | 0.932× [0.839, 1.074] | 28,757 → 29,356 | 1.021× [0.901, 1.642] | 10,351 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 51,05 → 57,80 | 1.083× [1.010, 1.467] | 24,39 → 24,94 | 1.033× [0.981, 1.087] | 83,86 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 20,63 → 22,08 | 1.067× [1.061, 1.070] | 20,43 → 22,20 | 1.085× [1.065, 1.088] | 105.266,85 |
| DELETE singolo · frequenza di servizio | op/s | 14,88 → 15,98 | 1.074× [1.046, 1.164] | 11,12 → 11,75 | 1.061× [1.036, 1.074] | 83,79 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 46,05 → 61,30 | 1.275× [1.135, 1.417] | 21,04 → 23,64 | 1.120× [1.108, 1.178] | 83,11 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 27,53 → 29,40 | 1.078× [1.047, 1.078] | 27,24 → 28,77 | 1.056× [1.054, 1.058] | 173.080,25 |
| INSERT singolo · frequenza di servizio | op/s | 17,23 → 19,87 | 1.127× [1.097, 1.184] | 11,86 → 12,98 | 1.092× [1.081, 1.123] | 83,06 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 44,15 → 60,67 | 1.262× [1.111, 1.391] | 46,76 → 51,39 | 1.099× [1.042, 1.119] | 81,75 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 30,99 → 32,68 | 1.055× [1.033, 1.064] | 30,95 → 32,90 | 1.061× [1.052, 1.082] | 104.347,83 |
| UPDATE singolo · frequenza di servizio | op/s | 18,21 → 20,97 | 1.112× [1.084, 1.171] | 18,74 → 20,19 | 1.070× [1.054, 1.097] | 81,68 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 152,469 → 122,282 | 0.917× [0.782, 0.960] | 150,585 → 143,583 | 0.953× [0.941, 0.959] | 11,957 |
| DELETE batch · minimo dei campioni | ms | 151,519 → 118,435 | 0.874× [0.781, 0.934] | 149,940 → 140,604 | 0.943× [0.938, 0.950] | 11,873 |
| DELETE batch · massimo dei campioni | ms | 156,432 → 146,654 | 0.937× [0.796, 0.968] | 152,296 → 143,687 | 0.969× [0.924, 0.988] | 12,044 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 84,801 → 58,566 | 0.900× [0.691, 0.969] | 84,622 → 81,256 | 0.964× [0.949, 0.977] | 11,946 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 83,872 → 56,309 | 0.813× [0.667, 0.956] | 82,289 → 79,270 | 0.950× [0.946, 0.983] | 11,863 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 89,707 → 84,618 | 0.943× [0.695, 0.994] | 87,222 → 81,435 | 0.902× [0.896, 1.011] | 12,027 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | ms | 66,996 → 62,173 | 0.928× [0.925, 0.928] | 66,113 → 62,264 | 0.944× [0.929, 0.953] | 0,009 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 66,724 → 61,847 | 0.926× [0.918, 0.931] | 64,652 → 61,439 | 0.953× [0.943, 0.960] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 67,646 → 63,691 | 0.925× [0.891, 0.942] | 67,166 → 62,846 | 0.936× [0.900, 1.019] | 0,015 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 123,955 → 92,857 | 0.845× [0.737, 0.934] | 120,040 → 116,683 | 0.972× [0.940, 0.979] | 11,991 |
| INSERT batch · minimo dei campioni | ms | 119,854 → 91,871 | 0.925× [0.742, 0.949] | 119,948 → 114,962 | 0.958× [0.947, 0.960] | 11,588 |
| INSERT batch · massimo dei campioni | ms | 130,717 → 93,904 | 0.773× [0.280, 0.894] | 126,002 → 116,751 | 0.949× [0.927, 1.051] | 12,032 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 87,625 → 58,236 | 0.797× [0.643, 0.927] | 84,227 → 81,954 | 0.971× [0.938, 0.996] | 11,959 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 83,704 → 57,613 | 0.924× [0.653, 0.949] | 83,111 → 80,638 | 0.960× [0.951, 0.985] | 11,541 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 94,177 → 59,816 | 0.712× [0.194, 0.884] | 90,192 → 82,066 | 0.949× [0.910, 1.087] | 12,004 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | ms | 36,637 → 34,087 | 0.927× [0.925, 0.956] | 36,205 → 34,617 | 0.947× [0.940, 0.967] | 0,027 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 36,149 → 33,635 | 0.932× [0.928, 0.959] | 36,154 → 34,125 | 0.940× [0.930, 0.963] | 0,023 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 37,300 → 35,244 | 0.947× [0.943, 0.957] | 36,491 → 34,808 | 0.969× [0.923, 0.985] | 0,042 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 153,407 → 119,012 | 0.831× [0.770, 0.934] | 151,922 → 142,911 | 0.941× [0.939, 0.949] | 11,972 |
| UPDATE batch · minimo dei campioni | ms | 150,919 → 117,628 | 0.935× [0.779, 0.937] | 146,311 → 139,799 | 0.960× [0.955, 0.961] | 11,918 |
| UPDATE batch · massimo dei campioni | ms | 153,607 → 120,777 | 0.817× [0.758, 0.934] | 153,796 → 148,135 | 0.954× [0.943, 0.983] | 11,996 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 86,733 → 57,388 | 0.733× [0.655, 0.941] | 84,485 → 81,738 | 0.952× [0.950, 0.967] | 11,935 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 84,003 → 56,345 | 0.930× [0.671, 0.939] | 81,350 → 78,490 | 0.975× [0.965, 0.987] | 11,905 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 87,803 → 58,809 | 0.743× [0.628, 0.937] | 87,556 → 84,389 | 0.959× [0.939, 0.997] | 11,949 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | ms | 66,883 → 61,674 | 0.923× [0.920, 0.927] | 65,630 → 61,308 | 0.942× [0.930, 0.950] | 0,038 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 66,088 → 61,283 | 0.929× [0.919, 0.931] | 65,427 → 60,871 | 0.930× [0.928, 0.942] | 0,012 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 66,916 → 62,525 | 0.931× [0.925, 0.934] | 66,238 → 62,679 | 0.936× [0.929, 0.968] | 0,046 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 66,842 → 62,920 | 0.940× [0.938, 0.957] | 66,911 → 63,964 | 0.942× [0.924, 0.956] | 11,965 |
| DELETE singolo · minimo dei campioni | ms | 66,609 → 61,926 | 0.928× [0.908, 0.955] | 65,874 → 61,934 | 0.938× [0.923, 0.954] | 11,817 |
| DELETE singolo · massimo dei campioni | ms | 67,986 → 62,930 | 0.926× [0.758, 0.957] | 136,943 → 129,491 | 0.946× [0.941, 0.974] | 12,020 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 18,621 → 17,097 | 0.918× [0.912, 0.996] | 18,603 → 19,450 | 0.995× [0.907, 1.068] | 11,961 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 18,446 → 16,996 | 0.921× [0.824, 0.978] | 17,802 → 18,028 | 0.980× [0.837, 1.013] | 11,800 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 20,275 → 17,811 | 0.931× [0.496, 0.995] | 85,627 → 82,222 | 0.948× [0.944, 1.026] | 12,014 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | ms | 48,334 → 45,108 | 0.941× [0.933, 0.947] | 48,172 → 44,832 | 0.933× [0.895, 0.952] | 0,006 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 48,111 → 44,930 | 0.935× [0.931, 0.945] | 47,430 → 44,514 | 0.931× [0.922, 0.940] | 0,004 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 48,789 → 45,833 | 0.939× [0.930, 0.941] | 50,773 → 47,269 | 0.933× [0.888, 0.948] | 0,018 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 54,668 → 50,359 | 0.923× [0.921, 0.944] | 57,600 → 52,663 | 0.929× [0.858, 0.973] | 12,009 |
| INSERT singolo · minimo dei campioni | ms | 54,455 → 48,462 | 0.924× [0.890, 0.936] | 53,105 → 52,413 | 0.984× [0.963, 0.987] | 11,963 |
| INSERT singolo · massimo dei campioni | ms | 68,211 → 52,153 | 0.800× [0.725, 0.924] | 141,722 → 125,328 | 0.884× [0.869, 0.886] | 12,081 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 18,511 → 16,576 | 0.895× [0.838, 0.952] | 22,149 → 18,710 | 0.845× [0.775, 0.980] | 12,000 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 18,397 → 14,246 | 0.932× [0.754, 0.948] | 17,938 → 18,284 | 1.019× [0.999, 1.022] | 11,956 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 31,941 → 18,485 | 0.599× [0.517, 0.991] | 102,519 → 89,478 | 0.863× [0.836, 0.881] | 12,074 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | ms | 36,157 → 33,783 | 0.934× [0.923, 0.942] | 35,618 → 34,333 | 0.967× [0.911, 0.977] | 0,006 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 35,432 → 33,667 | 0.938× [0.934, 0.955] | 35,429 → 33,735 | 0.969× [0.947, 0.971] | 0,005 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 37,376 → 34,583 | 0.921× [0.915, 0.967] | 38,339 → 35,744 | 0.932× [0.894, 0.962] | 0,006 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 65,689 → 62,809 | 0.948× [0.935, 0.988] | 66,539 → 62,878 | 0.945× [0.941, 0.946] | 11,982 |
| UPDATE singolo · minimo dei campioni | ms | 24,623 → 16,053 | 0.788× [0.624, 1.044] | 26,893 → 21,854 | 0.815× [0.813, 0.940] | 11,953 |
| UPDATE singolo · massimo dei campioni | ms | 76,443 → 65,570 | 0.861× [0.766, 0.968] | 66,798 → 64,004 | 0.958× [0.919, 0.971] | 12,795 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 18,849 → 16,924 | 0.844× [0.811, 1.026] | 18,960 → 18,550 | 0.987× [0.946, 1.007] | 11,974 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 18,006 → 15,019 | 0.834× [0.798, 0.995] | 18,506 → 17,957 | 0.955× [0.939, 0.970] | 11,944 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 28,006 → 18,966 | 0.725× [0.539, 0.912] | 26,688 → 21,653 | 0.813× [0.811, 0.933] | 12,782 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | ms | 47,681 → 45,738 | 0.967× [0.930, 0.974] | 47,680 → 44,673 | 0.941× [0.924, 0.944] | 0,008 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 157,834 → 162,208 | 0.965× [0.955, 1.028] | 201,208 → 199,125 | 0.975× [0.968, 1.057] | 8,084 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 48,878 → 45,959 | 0.949× [0.930, 0.962] | 48,528 → 45,978 | 0.957× [0.909, 0.961] | 0,013 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 128,250 → 96,875 | 0.755× [0.754, 0.757] | 174,562 → 130,188 | 0.746× [0.746, 0.765] | 1,195 |
| File principale | MiB | 120,062 → 91,266 | 0.760× [0.760, 0.760] | 162,484 → 120,938 | 0.744× [0.744, 0.744] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,375 → 3,674 | 1.088× [1.088, 1.088] | 2,987 → 3,248 | 1.087× [1.051, 1.087] | 0,399 |
| Potenza media attribuita | W | 0,8931 → 1,0284 | 1.101× [1.020, 1.261] | 0,8947 → 0,8956 | 1.003× [1.001, 1.009] | 0,0450 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 868 → 758 | 0.873× [0.856, 0.878] | 1.043 → 879 | 0.845× [0.841, 0.847] | 225 |
| CPU di sistema | ms | 279,306 → 234,010 | 0.836× [0.803, 0.854] | 307,179 → 264,812 | 0.862× [0.847, 0.897] | 7,572 |
| CPU totale | s | 1,413 → 1,275 | 0.907× [0.903, 0.908] | 1,487 → 1,356 | 0.912× [0.912, 0.917] | 0,028 |
| CPU utente | s | 1,123 → 1,039 | 0.924× [0.922, 0.929] | 1,176 → 1,093 | 0.929× [0.916, 0.931] | 0,020 |
| Occupazione CPU del processo | % | 69,18 → 77,54 | 1.064× [0.990, 1.216] | 69,51 → 67,92 | 0.980× [0.977, 0.981] | 11,75 |
| RSS corrente a fine telemetria | MiB | 25,672 → 25,547 | 0.995× [0.994, 0.997] | 25,875 → 25,750 | 0.996× [0.992, 1.001] | 23,641 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 405,234 → 335,285 | 0.827× [0.827, 0.827] | 485,391 → 392,805 | 0.809× [0.782, 0.809] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 200,626 → 202,602 | 0.975× [0.901, 1.110] | 226,838 → 196,746 | 0.867× [0.837, 0.870] | 1,979 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,807 → 1,688 | 0.936× [0.934, 0.940] | 1,917 → 1,800 | 0.937× [0.934, 0.939] | 0,010 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 821 → 810 | 0.987× [0.984, 0.990] | 810 → 802 | 0.991× [0.988, 0.991] | 993 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,672 → 25,547 | 0.995× [0.994, 0.997] | 25,875 → 25,750 | 0.996× [0.992, 1.001] | 23,641 |
| Intervallo wall della telemetria | s | 2,020 → 1,655 | 0.848× [0.745, 0.918] | 2,140 → 1,997 | 0.933× [0.931, 0.935] | 0,241 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,531 |
| Preparazione e interruzione del processo figlio | ms | 51,572 → 51,669 | 0.980× [0.915, 1.053] | 72,192 → 72,576 | 0.999× [0.967, 1.038] | 27,944 |
| Riapertura | ms | 4,507 → 4,390 | 0.974× [0.896, 1.010] | 4,428 → 4,583 | 1.035× [1.012, 1.141] | 0,581 |
| Preparazione | ms | 51,572 → 51,669 | 0.980× [0.915, 1.053] | 72,192 → 72,576 | 0.999× [0.967, 1.038] | 27,944 |
| Verifica dei risultati | µs | 378,292 → 268,416 | 0.812× [0.682, 0.953] | 427,625 → 452,292 | 0.913× [0.869, 1.278] | 187,542 |
| Durata totale del recupero nel processo padre | ms | 4,858 → 4,677 | 0.963× [0.882, 1.006] | 4,821 → 5,062 | 1.022× [1.001, 1.160] | 9,556 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 400 → 384 | 0.960× [0.960, 0.960] | 704 → 656 | 0.932× [0.932, 0.932] | 20 |
| File principale prima della riapertura | KiB | 400 → 384 | 0.960× [0.960, 0.960] | 704 → 656 | 0.932× [0.932, 0.932] | 20 |
| File principale | KiB | 400 → 384 | 0.960× [0.960, 0.960] | 704 → 656 | 0.932× [0.932, 0.932] | 20 |
| Picco RSS | MiB | 6,766 → 6,734 | 0.995× [0.995, 0.998] | 6,906 → 6,922 | 1.005× [1.002, 1.005] | 6,719 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0,0380 → 0,0421 | 1.079× [0.987, 1.294] | 0,0381 → 0,0403 | 0.991× [0.595, 2.581] | 0,1021 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 4 → 5 | 1.250× [1.000, 1.250] | 3 → 3 | 1.000× [0.800, 1.000] | 11 |
| CPU di sistema | µs | 363 → 349 | 1.023× [0.912, 1.099] | 396 → 479 | 0.982× [0.952, 1.210] | 774 |
| CPU totale | ms | 0,720 → 0,601 | 0.919× [0.803, 1.025] | 0,787 → 0,918 | 0.954× [0.928, 1.217] | 1,096 |
| CPU utente | µs | 357 → 252 | 0.805× [0.694, 0.950] | 391 → 397 | 0.957× [0.875, 1.225] | 324 |
| Occupazione CPU del processo | % | 13,46 → 12,85 | 0.954× [0.911, 1.019] | 16,72 → 17,54 | 0.934× [0.927, 1.049] | 11,47 |
| RSS corrente a fine telemetria | MiB | 6,766 → 6,734 | 0.995× [0.995, 0.998] | 6,906 → 6,922 | 1.005× [1.002, 1.005] | 6,703 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,635 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 6,540 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 175,842 → 200,584 | 1.039× [0.993, 1.141] | 179,224 → 194,637 | 0.992× [0.608, 2.994] | 981,188 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 85 → 83 | 0.976× [0.976, 0.988] | 94 → 95 | 1.022× [1.011, 1.032] | 85 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,766 → 6,734 | 0.995× [0.995, 0.998] | 6,906 → 6,922 | 1.005× [1.002, 1.005] | 6,719 |
| Intervallo wall della telemetria | ms | 4,858 → 4,677 | 0.963× [0.882, 1.006] | 4,821 → 5,062 | 1.022× [1.001, 1.160] | 9,556 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,148 |
| Preparazione e interruzione del processo figlio | ms | 62,746 → 61,216 | 0.856× [0.771, 0.976] | 90,017 → 85,996 | 0.950× [0.929, 0.957] | 34,005 |
| Riapertura | ms | 4,416 → 4,621 | 1.001× [0.634, 1.047] | 4,340 → 4,612 | 1.069× [0.941, 1.083] | 0,571 |
| Preparazione | ms | 62,746 → 61,216 | 0.856× [0.771, 0.976] | 90,017 → 85,996 | 0.950× [0.929, 0.957] | 34,005 |
| Verifica dei risultati | ms | 2,332 → 1,686 | 0.710× [0.704, 0.728] | 2,511 → 1,923 | 0.768× [0.747, 0.785] | 1,630 |
| Durata totale del recupero nel processo padre | ms | 6,823 → 6,326 | 0.910× [0.661, 0.927] | 6,863 → 6,527 | 0.951× [0.890, 0.966] | 10,615 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,172 | 0.806× [0.806, 0.806] | 3,141 → 2,359 | 0.751× [0.751, 0.751] | 0,121 |
| File principale prima della riapertura | MiB | 1,453 → 1,172 | 0.806× [0.806, 0.806] | 3,141 → 2,359 | 0.751× [0.751, 0.751] | 0,121 |
| File principale | MiB | 1,453 → 1,172 | 0.806× [0.806, 0.806] | 3,141 → 2,359 | 0.751× [0.751, 0.751] | 0,121 |
| Picco RSS | MiB | 8,141 → 8,125 | 0.998× [0.996, 0.998] | 8,297 → 8,312 | 1.002× [1.000, 1.002] | 8,219 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0,0298 → 0,0320 | 1.125× [1.064, 1.459] | 0,0291 → 0,0303 | 1.041× [1.030, 1.121] | 0,2743 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 4 → 3 | 0.750× [0.600, 1.000] | 4 → 3 | 0.800× [0.750, 1.000] | 11 |
| CPU di sistema | µs | 613 → 558 | 0.951× [0.890, 0.951] | 707 → 624 | 0.884× [0.813, 0.973] | 886 |
| CPU totale | ms | 2,668 → 1,996 | 0.747× [0.732, 0.754] | 2,838 → 2,244 | 0.797× [0.771, 0.813] | 2,481 |
| CPU utente | ms | 2,068 → 1,429 | 0.691× [0.685, 0.695] | 2,121 → 1,620 | 0.765× [0.757, 0.768] | 1,569 |
| Occupazione CPU del processo | % | 39,18 → 31,81 | 0.829× [0.790, 1.130] | 41,35 → 34,42 | 0.826× [0.811, 0.914] | 23,49 |
| RSS corrente a fine telemetria | MiB | 8,141 → 8,125 | 0.998× [0.996, 0.998] | 8,297 → 8,312 | 1.002× [1.000, 1.002] | 8,188 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,472 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 5,888 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0,202 → 0,201 | 0.987× [0.964, 1.024] | 0,198 → 0,198 | 0.997× [0.980, 1.005] | 2,897 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 173 → 172 | 0.994× [0.994, 0.994] | 183 → 184 | 1.005× [1.000, 1.005] | 180 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,141 → 8,125 | 0.998× [0.996, 0.998] | 8,297 → 8,312 | 1.002× [1.000, 1.002] | 8,219 |
| Intervallo wall della telemetria | ms | 6,823 → 6,326 | 0.910× [0.661, 0.927] | 6,863 → 6,527 | 0.951× [0.890, 0.966] | 10,615 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 20,033 → 19,991 | 1.002× [0.904, 1.050] | 0 |
| Scansione completa · frequenza di servizio | op/s | 5.708,58 → 9.073,55 | 1.553× [1.550, 1.626] | 4.923,53 → 6.606,56 | 1.331× [1.295, 1.350] | 8.871,80 |
| JOIN e aggregazione · frequenza di servizio | op/s | 2.680,85 → 4.760,82 | 1.750× [1.719, 1.791] | 2.294,44 → 3.679,99 | 1.604× [1.593, 1.624] | 5.294,10 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 3.751,55 → 4.952,89 | 1.321× [1.286, 1.327] | 3.348,49 → 3.933,27 | 1.176× [1.135, 1.212] | 4.570,78 |
| Commit in preparazione | ms | 17,507 → 18,421 | 1.060× [0.991, 1.581] | 18,552 → 17,612 | 0.957× [0.942, 1.002] | 8,628 |
| Caricamento in preparazione | ms | 1,556 → 1,557 | 0.999× [0.991, 1.007] | 1,501 → 1,529 | 1.019× [0.981, 1.022] | 0,526 |
| Preparazione | ms | 79,196 → 78,492 | 0.991× [0.982, 1.601] | 99,112 → 101,260 | 1.010× [0.998, 1.040] | 27,431 |
| Apertura e schema in preparazione | ms | 59,890 → 58,629 | 0.979× [0.971, 1.632] | 58,631 → 62,121 | 1.052× [1.012, 1.065] | 18,278 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 13.345,21 → 13.975,02 | 1.046× [1.041, 1.060] | 6.662,13 → 6.876,09 | 1.032× [1.028, 1.033] | 48.617,32 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.906,26 → 12.759,18 | 1.066× [1.060, 1.084] | 8.760,72 → 9.159,44 | 1.046× [1.038, 1.054] | 10.657,66 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 170,271 → 105,125 | 0.630× [0.613, 0.645] | 190,916 → 140,792 | 0.743× [0.731, 0.745] | 110,292 |
| Scansione completa · P95 | µs | 181,625 → 114,041 | 0.602× [0.600, 0.650] | 227,917 → 166,750 | 0.732× [0.693, 0.735] | 116,459 |
| Scansione completa · minimo dei campioni | µs | 167,208 → 103,125 | 0.634× [0.608, 0.636] | 187,042 → 138,167 | 0.738× [0.736, 0.739] | 109,167 |
| Scansione completa · massimo dei campioni | µs | 270,958 → 197,167 | 0.763× [0.677, 0.763] | 352,791 → 288,209 | 0.821× [0.780, 0.992] | 146,458 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 363,104 → 202,250 | 0.566× [0.554, 0.567] | 415,188 → 254,958 | 0.613× [0.607, 0.621] | 186,834 |
| JOIN e aggregazione · P95 | µs | 381,208 → 217,458 | 0.568× [0.568, 0.570] | 507,708 → 312,208 | 0.614× [0.610, 0.635] | 193,125 |
| JOIN e aggregazione · minimo dei campioni | µs | 357,166 → 199,042 | 0.562× [0.547, 0.567] | 411,459 → 249,917 | 0.606× [0.605, 0.613] | 184,208 |
| JOIN e aggregazione · massimo dei campioni | µs | 521,584 → 329,708 | 0.639× [0.594, 0.776] | 658,959 → 439,875 | 0.663× [0.657, 0.722] | 220,083 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 260,729 → 197,167 | 0.756× [0.743, 0.775] | 287,625 → 241,146 | 0.838× [0.811, 0.853] | 216,416 |
| Ordinamento non indicizzato · P95 | µs | 281,292 → 217,084 | 0.760× [0.759, 0.786] | 350,375 → 296,542 | 0.850× [0.820, 0.910] | 229,167 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 258,333 → 194,959 | 0.757× [0.755, 0.771] | 278,708 → 236,125 | 0.851× [0.819, 0.858] | 212,458 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 309,500 → 253,333 | 0.823× [0.780, 0.828] | 380,708 → 333,625 | 0.876× [0.844, 0.954] | 261,958 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 69,730 → 66,375 | 0.958× [0.944, 0.972] | 138,354 → 134,500 | 0.975× [0.965, 0.977] | 18,604 |
| JOIN di tre tabelle · P95 | µs | 83,375 → 80,750 | 0.962× [0.935, 0.996] | 180,750 → 175,625 | 0.961× [0.953, 0.985] | 26,708 |
| JOIN di tre tabelle · minimo dei campioni | µs | 66,875 → 61,625 | 0.919× [0.918, 0.934] | 134,167 → 129,166 | 0.961× [0.958, 0.967] | 18,084 |
| JOIN di tre tabelle · massimo dei campioni | µs | 143,750 → 146,834 | 1.007× [0.921, 1.065] | 261,041 → 252,416 | 0.946× [0.904, 0.997] | 41,750 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 81,646 → 76,500 | 0.938× [0.928, 0.940] | 109,063 → 103,083 | 0.953× [0.942, 0.954] | 90,521 |
| Funzione finestra di rango · P95 | µs | 90,333 → 84,334 | 0.904× [0.796, 0.993] | 135,292 → 124,833 | 0.911× [0.908, 1.030] | 109,584 |
| Funzione finestra di rango · minimo dei campioni | µs | 80,625 → 75,333 | 0.934× [0.928, 0.951] | 107,709 → 101,791 | 0.950× [0.940, 0.951] | 89,458 |
| Funzione finestra di rango · massimo dei campioni | µs | 106,166 → 101,333 | 0.926× [0.925, 0.988] | 155,375 → 146,625 | 0.966× [0.940, 0.977] | 133,625 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,594 → 0,578 | 0.974× [0.974, 0.974] | 1,141 → 1,094 | 0.959× [0.959, 0.959] | 0,027 |
| File principale | MiB | 0,594 → 0,578 | 0.974× [0.974, 0.974] | 1,141 → 1,094 | 0.959× [0.959, 0.959] | 0,027 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,3837 → 0,9793 | 0.696× [0.681, 0.714] | 1,0205 → 0,5981 | 0.586× [0.551, 1.275] | 0,9872 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 1,140 → 1,026 | 0.900× [0.885, 0.903] | 2,067 → 1,927 | 0.938× [0.932, 0.964] | 0,234 |
| CPU totale | ms | 20,665 → 14,620 | 0.716× [0.702, 0.722] | 25,265 → 19,854 | 0.781× [0.778, 0.802] | 13,891 |
| CPU utente | ms | 19,408 → 13,594 | 0.705× [0.691, 0.712] | 23,198 → 17,930 | 0.767× [0.764, 0.787] | 13,646 |
| Occupazione CPU del processo | % | 100,04 → 100,05 | 1.000× [1.000, 1.000] | 100,04 → 100,05 | 1.000× [1.000, 1.000] | 100,05 |
| RSS corrente a fine telemetria | MiB | 9,250 → 9,234 | 0.998× [0.995, 1.002] | 9,969 → 9,844 | 0.986× [0.978, 0.987] | 7,203 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 28,581 → 14,274 | 0.499× [0.491, 0.502] | 25,774 → 11,783 | 0.456× [0.442, 0.995] | 13,706 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 88 → 86 | 0.966× [0.956, 1.023] | 87 → 80 | 0.920× [0.870, 0.943] | 35 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,250 → 9,234 | 0.998× [0.995, 1.002] | 9,969 → 9,844 | 0.986× [0.978, 0.987] | 7,203 |
| Intervallo wall della telemetria | ms | 20,655 → 14,609 | 0.716× [0.702, 0.722] | 25,256 → 19,844 | 0.781× [0.778, 0.802] | 13,883 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 27,044 → 27,024 | 0.999× [0.965, 1.032] | 0 |
| Scansione completa · frequenza di servizio | op/s | 591,34 → 995,43 | 1.672× [1.633, 1.706] | 553,21 → 819,97 | 1.479× [1.474, 1.558] | 888,21 |
| JOIN e aggregazione · frequenza di servizio | op/s | 159,70 → 287,92 | 1.808× [1.748, 1.809] | 153,10 → 272,08 | 1.777× [1.769, 1.804] | 547,09 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 300,13 → 370,03 | 1.231× [1.226, 1.246] | 287,40 → 340,91 | 1.186× [1.166, 1.246] | 409,42 |
| Commit in preparazione | ms | 23,732 → 21,663 | 0.908× [0.880, 0.913] | 23,646 → 21,731 | 0.919× [0.913, 0.958] | 9,288 |
| Caricamento in preparazione | ms | 3,678 → 3,648 | 0.992× [0.984, 1.037] | 3,663 → 3,625 | 1.000× [0.988, 1.011] | 4,786 |
| Preparazione | ms | 86,276 → 86,275 | 0.995× [0.987, 1.008] | 113,786 → 113,294 | 1.001× [0.976, 1.001] | 33,878 |
| Apertura e schema in preparazione | ms | 58,497 → 60,982 | 1.044× [1.015, 1.047] | 59,431 → 60,601 | 1.018× [1.004, 1.020] | 19,820 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 10.925,23 → 11.391,27 | 1.045× [1.000, 1.060] | 6.105,71 → 6.279,23 | 1.028× [1.008, 1.037] | 40.217,58 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.965,18 → 11.876,06 | 1.079× [1.071, 1.089] | 8.400,04 → 8.838,56 | 1.061× [1.052, 1.063] | 9.830,53 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 1,663 → 0,965 | 0.580× [0.578, 0.600] | 1,769 → 1,186 | 0.674× [0.636, 0.677] | 1,094 |
| Scansione completa · minimo dei campioni | ms | 1,577 → 0,956 | 0.604× [0.599, 0.612] | 1,720 → 1,161 | 0.681× [0.641, 0.684] | 1,072 |
| Scansione completa · massimo dei campioni | ms | 1,981 → 1,272 | 0.657× [0.586, 0.662] | 2,137 → 1,456 | 0.680× [0.660, 0.687] | 1,355 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 6,225 → 3,460 | 0.554× [0.552, 0.580] | 6,493 → 3,634 | 0.560× [0.557, 0.560] | 1,830 |
| JOIN e aggregazione · minimo dei campioni | ms | 6,158 → 3,415 | 0.550× [0.549, 0.555] | 6,445 → 3,594 | 0.558× [0.549, 0.561] | 1,808 |
| JOIN e aggregazione · massimo dei campioni | ms | 6,520 → 3,594 | 0.555× [0.550, 0.575] | 6,749 → 3,878 | 0.580× [0.551, 0.580] | 1,858 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 3,356 → 2,702 | 0.805× [0.800, 0.816] | 3,481 → 2,933 | 0.843× [0.801, 0.857] | 2,424 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 3,220 → 2,600 | 0.812× [0.800, 0.819] | 3,325 → 2,866 | 0.864× [0.805, 0.868] | 2,398 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 3,445 → 2,804 | 0.809× [0.805, 0.819] | 3,633 → 3,029 | 0.827× [0.789, 0.839] | 2,564 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 81,730 → 77,583 | 0.949× [0.939, 1.002] | 155,062 → 150,792 | 0.964× [0.962, 1.024] | 21,000 |
| JOIN di tre tabelle · minimo dei campioni | µs | 64,166 → 61,750 | 0.962× [0.950, 0.976] | 132,959 → 133,791 | 0.987× [0.930, 1.021] | 16,875 |
| JOIN di tre tabelle · massimo dei campioni | µs | 155,416 → 151,917 | 1.013× [0.914, 1.070] | 233,333 → 228,041 | 0.977× [0.959, 1.019] | 40,042 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 89,146 → 82,188 | 0.922× [0.921, 0.936] | 117,604 → 111,021 | 0.947× [0.934, 0.950] | 95,396 |
| Funzione finestra di rango · minimo dei campioni | µs | 85,459 → 79,792 | 0.933× [0.921, 0.952] | 111,875 → 106,167 | 0.952× [0.943, 0.979] | 92,833 |
| Funzione finestra di rango · massimo dei campioni | µs | 104,250 → 94,166 | 0.903× [0.885, 0.923] | 136,791 → 127,916 | 0.936× [0.897, 0.939] | 135,292 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,656 → 1,375 | 0.830× [0.830, 0.830] | 3,594 → 2,812 | 0.783× [0.783, 0.783] | 0,129 |
| File principale | MiB | 1,656 → 1,375 | 0.830× [0.830, 0.830] | 3,594 → 2,812 | 0.783× [0.783, 0.783] | 0,129 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,113 → 2,545 | 1.205× [1.205, 1.205] | 0,974 → 1,244 | 1.278× [1.278, 1.278] | 0 |
| Potenza media attribuita | W | 1,3893 → 1,3952 | 1.004× [0.991, 1.007] | 1,3746 → 1,3524 | 0.986× [0.984, 0.995] | 1,1354 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [0.941, 1.000] | 17 → 16 | 0.941× [0.889, 1.000] | 0 |
| CPU di sistema | ms | 14,757 → 11,359 | 0.771× [0.768, 0.786] | 15,907 → 12,161 | 0.766× [0.747, 0.771] | 0,493 |
| CPU totale | ms | 95,555 → 62,674 | 0.658× [0.652, 0.668] | 100,909 → 68,935 | 0.677× [0.674, 0.687] | 49,085 |
| CPU utente | ms | 80,728 → 51,315 | 0.637× [0.631, 0.647] | 84,857 → 56,759 | 0.664× [0.656, 0.672] | 48,568 |
| Occupazione CPU del processo | % | 98,93 → 98,51 | 0.996× [0.996, 0.996] | 98,96 → 98,65 | 0.997× [0.996, 0.997] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,984 → 11,219 | 0.935× [0.931, 0.952] | 14,156 → 13,172 | 0.925× [0.919, 0.936] | 9,281 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,500 → 3,500 | 1.000× [1.000, 1.000] | 3,500 → 3,500 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 36,237 → 55,012 | 1.513× [1.491, 1.528] | 34,325 → 50,095 | 1.472× [1.449, 1.480] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 134,190 → 88,851 | 0.663× [0.659, 0.665] | 140,386 → 94,348 | 0.672× [0.670, 0.679] | 55,727 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 150 → 127 | 0.836× [0.827, 0.946] | 141 → 135 | 0.925× [0.915, 1.007] | 161 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,984 → 11,219 | 0.935× [0.931, 0.952] | 14,156 → 13,172 | 0.925× [0.919, 0.936] | 9,281 |
| Intervallo wall della telemetria | ms | 96,588 → 63,623 | 0.661× [0.655, 0.671] | 101,966 → 69,867 | 0.679× [0.676, 0.690] | 49,078 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 102,542 → 91,201 | 0.890× [0.855, 0.896] | 0 |
| Scansione completa · frequenza di servizio | op/s | 56,03 → 96,18 | 1.672× [1.664, 1.729] | 51,86 → 76,27 | 1.470× [1.415, 1.542] | 86,86 |
| JOIN e aggregazione · frequenza di servizio | op/s | 16,03 → 35,27 | 2.201× [2.133, 2.225] | 15,54 → 33,01 | 2.134× [2.125, 2.142] | 42,36 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 28,85 → 43,01 | 1.481× [1.469, 1.493] | 27,86 → 39,27 | 1.410× [1.367, 1.473] | 29,61 |
| Commit in preparazione | ms | 61,149 → 58,909 | 0.970× [0.533, 1.003] | 60,460 → 58,487 | 0.973× [0.948, 0.983] | 12,687 |
| Caricamento in preparazione | ms | 21,743 → 21,891 | 0.999× [0.964, 1.007] | 21,674 → 21,935 | 1.012× [0.985, 1.026] | 48,437 |
| Preparazione | ms | 135,018 → 136,332 | 1.010× [0.713, 1.032] | 240,547 → 227,332 | 0.948× [0.934, 0.952] | 79,789 |
| Apertura e schema in preparazione | ms | 54,540 → 54,926 | 1.018× [0.907, 1.142] | 53,369 → 55,423 | 1.014× [1.001, 1.038] | 18,480 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 7.057,46 → 7.430,34 | 1.053× [1.047, 1.076] | 4.296,20 → 4.588,62 | 1.092× [1.034, 1.148] | 22.570,48 |
| Funzione finestra di rango · frequenza di servizio | op/s | 9.689,14 → 10.838,46 | 1.107× [1.091, 1.129] | 7.420,40 → 7.976,98 | 1.076× [1.072, 1.088] | 7.881,77 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 17,948 → 10,614 | 0.603× [0.566, 0.627] | 19,553 → 13,197 | 0.675× [0.648, 0.751] | 10,969 |
| Scansione completa · minimo dei campioni | ms | 16,599 → 9,549 | 0.577× [0.572, 0.593] | 18,061 → 11,977 | 0.663× [0.639, 0.687] | 10,832 |
| Scansione completa · massimo dei campioni | ms | 19,250 → 11,374 | 0.595× [0.591, 0.605] | 20,230 → 13,884 | 0.685× [0.657, 0.701] | 12,738 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 62,401 → 28,266 | 0.453× [0.449, 0.474] | 64,490 → 30,355 | 0.469× [0.468, 0.472] | 23,701 |
| JOIN e aggregazione · minimo dei campioni | ms | 61,763 → 28,030 | 0.454× [0.450, 0.459] | 63,846 → 30,002 | 0.470× [0.469, 0.470] | 23,395 |
| JOIN e aggregazione · massimo dei campioni | ms | 62,676 → 28,764 | 0.456× [0.450, 0.474] | 64,762 → 30,443 | 0.468× [0.462, 0.471] | 23,722 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 34,618 → 23,437 | 0.680× [0.664, 0.690] | 35,279 → 25,452 | 0.721× [0.680, 0.743] | 33,856 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 33,745 → 22,529 | 0.663× [0.658, 0.670] | 35,233 → 24,519 | 0.696× [0.669, 0.722] | 33,543 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 35,104 → 24,120 | 0.687× [0.675, 0.689] | 37,176 → 26,160 | 0.711× [0.687, 0.730] | 34,020 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 123,416 → 114,042 | 0.924× [0.911, 0.953] | 214,333 → 202,250 | 0.924× [0.888, 0.994] | 45,583 |
| JOIN di tre tabelle · minimo dei campioni | µs | 113,958 → 106,958 | 0.921× [0.900, 0.939] | 203,209 → 182,667 | 0.904× [0.841, 0.932] | 35,542 |
| JOIN di tre tabelle · massimo dei campioni | µs | 186,583 → 179,458 | 0.974× [0.962, 0.979] | 278,208 → 250,666 | 0.896× [0.880, 0.993] | 51,792 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 101,625 → 90,042 | 0.886× [0.858, 0.907] | 133,583 → 124,292 | 0.931× [0.905, 0.945] | 129,167 |
| Funzione finestra di rango · minimo dei campioni | µs | 98,708 → 89,667 | 0.889× [0.870, 0.922] | 130,792 → 118,500 | 0.908× [0.906, 0.920] | 110,083 |
| Funzione finestra di rango · massimo dei campioni | µs | 109,500 → 100,750 | 0.925× [0.920, 0.933] | 139 → 132,542 | 0.935× [0.932, 0.960] | 141,375 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,266 → 9,391 | 0.766× [0.766, 0.766] | 27,891 → 20,078 | 0.720× [0.720, 0.720] | 1,199 |
| File principale | MiB | 12,266 → 9,391 | 0.766× [0.766, 0.766] | 27,891 → 20,078 | 0.720× [0.720, 0.720] | 1,199 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,286 → 1,434 | 1.115× [1.115, 1.115] | 0,566 → 0,671 | 1.186× [1.186, 1.186] | 3,987 |
| Potenza media attribuita | W | 1,3703 → 1,4050 | 1.021× [1.012, 1.043] | 1,3508 → 1,3577 | 1.003× [0.997, 1.006] | 1,3762 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 18 → 15 | 0.833× [0.833, 0.889] | 18 → 15 | 0.833× [0.833, 0.833] | 7 |
| CPU di sistema | ms | 53,298 → 26,751 | 0.551× [0.465, 0.563] | 61,276 → 31,413 | 0.516× [0.512, 0.548] | 12,885 |
| CPU totale | ms | 368,367 → 211,994 | 0.579× [0.568, 0.582] | 387,286 → 232,464 | 0.602× [0.590, 0.615] | 232,916 |
| CPU utente | ms | 317,800 → 185,243 | 0.585× [0.583, 0.585] | 325,933 → 201,664 | 0.619× [0.603, 0.626] | 220,185 |
| Occupazione CPU del processo | % | 98,96 → 98,65 | 0.997× [0.994, 0.998] | 99,07 → 98,75 | 0.997× [0.996, 0.998] | 99,41 |
| RSS corrente a fine telemetria | MiB | 35,891 → 35,797 | 0.999× [0.997, 1.261] | 36,188 → 36,234 | 1.002× [1.001, 1.265] | 26,516 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 15,773 → 13,465 | 0.854× [0.854, 0.854] | 15,773 → 13,465 | 0.854× [0.854, 0.854] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 42,393 → 62,660 | 1.471× [1.457, 1.500] | 40,355 → 57,199 | 1.413× [1.384, 1.443] | 20,407 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 509,871 → 302,720 | 0.593× [0.593, 0.594] | 527,984 → 319,974 | 0.606× [0.595, 0.615] | 322,753 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.728 → 1.721 | 0.996× [0.996, 1.738] | 1.721 → 1.719 | 1.000× [0.997, 1.745] | 1.175 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 36,781 → 36,844 | 1.002× [1.002, 1.298] | 37,125 → 37,234 | 1.003× [1.002, 1.300] | 26,516 |
| Intervallo wall della telemetria | ms | 372,074 → 214,888 | 0.580× [0.569, 0.586] | 390,866 → 235,405 | 0.604× [0.592, 0.617] | 234,296 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 18,073 → 19,038 | 1.051× [1.003, 1.053] | 0 |
| Commit in preparazione | ms | 14,893 → 15,966 | 0.954× [0.890, 1.115] | 15,951 → 15,640 | 1.057× [0.946, 1.090] | 9,662 |
| Caricamento in preparazione | ms | 2,285 → 2,112 | 1.024× [0.897, 1.132] | 2,073 → 2,052 | 0.990× [0.926, 1.390] | 1,299 |
| Preparazione | ms | 42,902 → 42,697 | 0.987× [0.978, 1.014] | 59,531 → 61,206 | 1.049× [0.931, 1.065] | 20,933 |
| Apertura e schema in preparazione | ms | 25,715 → 25,937 | 1.015× [0.950, 1.040] | 24,123 → 24,001 | 0.995× [0.871, 1.091] | 9,869 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 3.228,31 → 3.237,97 | 1.011× [0.984, 1.013] | 3.211,51 → 3.278,14 | 1.010× [0.992, 1.026] | 17.043,39 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 2.686,00 → 2.676,20 | 0.996× [0.987, 1.000] | 2.722,59 → 2.699,97 | 0.986× [0.973, 1.031] | 8.679,14 |
| Chiave TEXT presente · frequenza di servizio | op/s | 28.885,68 → 32.231,24 | 1.113× [1.080, 1.140] | 29.198,53 → 32.833,14 | 1.124× [1.104, 1.157] | 159.649,28 |
| Chiave TEXT assente · frequenza di servizio | op/s | 63.018,60 → 62.570,16 | 0.969× [0.962, 0.997] | 60.611,97 → 61.216,59 | 1.010× [0.954, 1.070] | 227.253,10 |
| Intervallo TEXT · frequenza di servizio | op/s | 3.041,84 → 3.020,63 | 1.002× [0.990, 1.014] | 3.047,72 → 3.051,87 | 0.992× [0.984, 1.022] | 60.694,90 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 63,84 → 63,41 | 0.979× [0.976, 1.001] | 63,29 → 63,03 | 0.989× [0.973, 1.013] | 84,00 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 387,79 → 378,22 | 0.980× [0.772, 1.017] | 375,20 → 374,95 | 1.014× [0.996, 1.031] | 53.049,27 |
| UPDATE TEXT · frequenza di servizio | op/s | 54,78 → 54,26 | 0.982× [0.949, 0.998] | 54,21 → 53,94 | 0.990× [0.979, 1.016] | 83,85 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 303,938 → 302,417 | 0.982× [0.970, 1.014] | 307,042 → 302,375 | 0.985× [0.983, 0.998] | 58,458 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 347,667 → 359,459 | 1.042× [1.031, 1.101] | 322,334 → 343,208 | 1.095× [0.869, 1.113] | 63,292 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 354,333 → 418,375 | 1.213× [0.987, 1.313] | 423,375 → 413,458 | 0.989× [0.823, 1.183] | 67,875 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 299,958 → 299,250 | 0.983× [0.973, 1.011] | 301,875 → 295,791 | 0.983× [0.974, 0.995] | 53,375 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 426,500 → 428,625 | 1.014× [0.979, 1.343] | 428,917 → 422,542 | 0.997× [0.848, 1.153] | 70,708 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 365,729 → 366,646 | 1.003× [0.985, 1.005] | 362,480 → 363,292 | 1.009× [0.980, 1.017] | 113,646 |
| LIKE TEXT non indicizzato · P95 | µs | 416,166 → 428,542 | 1.047× [1.009, 1.112] | 378,209 → 421,416 | 1.118× [0.853, 1.154] | 122,167 |
| LIKE TEXT non indicizzato · P99 | µs | 440,458 → 515,375 | 1.167× [1.015, 1.331] | 446,709 → 512,250 | 1.147× [0.798, 1.223] | 150,708 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 361,917 → 363,125 | 1.003× [0.985, 1.003] | 356,208 → 359,416 | 1.009× [0.985, 1.014] | 111 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 522,708 → 526,583 | 1.040× [1.007, 1.286] | 538,875 → 537,042 | 0.997× [0.822, 1.204] | 157,542 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 32,500 → 28,792 | 0.887× [0.880, 0.888] | 32,708 → 28,792 | 0.877× [0.876, 0.887] | 5,792 |
| Chiave TEXT presente · P95 | µs | 37,958 → 34,083 | 0.911× [0.888, 1.016] | 38,042 → 33,542 | 0.883× [0.819, 0.893] | 6,708 |
| Chiave TEXT presente · P99 | µs | 63,583 → 55,792 | 0.801× [0.794, 1.874] | 48,209 → 42,583 | 0.894× [0.737, 1.069] | 9,584 |
| Chiave TEXT presente · minimo dei campioni | µs | 32,042 → 28,375 | 0.886× [0.873, 0.891] | 32,208 → 28,333 | 0.880× [0.873, 0.883] | 5,417 |
| Chiave TEXT presente · massimo dei campioni | µs | 139,208 → 156,333 | 0.996× [0.983, 1.338] | 137,292 → 135,792 | 0.975× [0.881, 1.252] | 26,250 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 11,230 → 11,250 | 0.996× [0.991, 1.004] | 11,333 → 11,270 | 0.994× [0.993, 1.000] | 4,292 |
| Chiave TEXT assente · P95 | µs | 13,292 → 13,666 | 1.009× [1.000, 1.179] | 13,458 → 13,208 | 0.981× [0.858, 1.140] | 4,625 |
| Chiave TEXT assente · P99 | µs | 19,667 → 18,833 | 1.186× [0.805, 1.543] | 20,584 → 16,917 | 0.827× [0.788, 0.858] | 5,583 |
| Chiave TEXT assente · minimo dei campioni | µs | 11,041 → 11,041 | 0.996× [0.996, 1.008] | 11,083 → 11,083 | 0.996× [0.996, 1.008] | 4,166 |
| Chiave TEXT assente · massimo dei campioni | µs | 442,208 → 452,292 | 1.044× [1.010, 1.167] | 502,667 → 490,958 | 0.977× [0.827, 1.159] | 9 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 322,167 → 323,791 | 0.991× [0.967, 1.011] | 323,458 → 324,688 | 0.996× [0.987, 1.010] | 16,042 |
| Intervallo TEXT · P95 | µs | 371,666 → 377,667 | 1.032× [1.012, 1.098] | 345,667 → 365 | 1.083× [0.881, 1.111] | 17,417 |
| Intervallo TEXT · P99 | µs | 446,583 → 450,875 | 1.034× [1.008, 1.297] | 460,500 → 452,458 | 0.998× [0.817, 1.197] | 25,792 |
| Intervallo TEXT · minimo dei campioni | µs | 316,416 → 317,042 | 0.997× [0.972, 1.013] | 317,875 → 316,667 | 0.993× [0.977, 1.006] | 15,208 |
| Intervallo TEXT · massimo dei campioni | µs | 499,083 → 492,917 | 0.999× [0.966, 1.321] | 477,667 → 483,792 | 1.035× [0.874, 1.206] | 33,250 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 17,940 → 18,002 | 1.003× [0.999, 1.018] | 18,022 → 18,055 | 0.999× [0.996, 1.048] | 11,966 |
| UPDATE TEXT · P95 | ms | 20,818 → 20,869 | 1.047× [1.002, 1.104] | 21,656 → 21,779 | 1.000× [0.999, 1.007] | 12,046 |
| UPDATE TEXT · P99 | ms | 21,797 → 21,857 | 1.003× [1.003, 1.107] | 21,820 → 21,837 | 1.001× [0.915, 1.002] | 12,981 |
| UPDATE TEXT · minimo dei campioni | ms | 15,812 → 15,882 | 1.007× [0.935, 1.066] | 15,838 → 15,843 | 1.005× [0.942, 1.056] | 10,041 |
| UPDATE TEXT · massimo dei campioni | ms | 21,876 → 24,895 | 1.113× [0.998, 1.141] | 23,901 → 23,948 | 1.076× [0.785, 1.094] | 16,034 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 15,673 → 15,735 | 1.014× [0.989, 1.019] | 15,663 → 15,672 | 1.009× [0.981, 1.044] | 11,945 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 16,779 → 16,980 | 1.012× [1.010, 1.023] | 16,989 → 16,983 | 1.003× [0.990, 1.014] | 12,038 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 17,418 → 17,724 | 1.018× [0.989, 1.053] | 17,598 → 17,337 | 0.983× [0.894, 1.031] | 12,963 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 13,654 → 13,796 | 1.010× [0.931, 1.045] | 13,749 → 13,878 | 1.009× [0.933, 1.030] | 9,998 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 19,794 → 21,882 | 0.996× [0.861, 1.302] | 21,888 → 22,315 | 1.067× [0.754, 1.269] | 16,011 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,303 → 2,309 | 1.000× [0.994, 1.147] | 2,362 → 2,364 | 0.988× [0.972, 1.001] | 0,019 |
| UPDATE TEXT, esecuzione · P95 | ms | 4,563 → 4,785 | 1.049× [1.035, 1.904] | 4,657 → 4,611 | 1.001× [0.981, 1.026] | 0,026 |
| UPDATE TEXT, esecuzione · P99 | ms | 4,987 → 5,052 | 1.029× [1.013, 1.930] | 5,021 → 5,032 | 1.008× [0.958, 1.011] | 0,035 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,414 → 1,431 | 0.996× [0.992, 1.029] | 1,405 → 1,399 | 0.995× [0.981, 1.006] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,088 → 5,073 | 1.298× [0.997, 1.938] | 5,151 → 5,064 | 0.991× [0.945, 0.997] | 0,040 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 9,984 → 9,984 | 1.000× [0.982, 1.081] | 10,516 → 11,328 | 1.077× [1.000, 1.086] | 0,266 |
| File principale | MiB | 9,859 → 9,859 | 1.000× [1.000, 1.000] | 10,484 → 10,484 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,160 → 4,160 | 1.000× [0.996, 1.000] | 3,963 → 3,963 | 1.000× [1.000, 1.000] | 14,113 |
| Potenza media attribuita | W | 0,1325 → 0,1294 | 0.981× [0.828, 1.101] | 0,1312 → 0,1307 | 0.983× [0.978, 1.058] | 0,0327 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.836 → 1.846 | 1.005× [1.004, 1.009] | 1.831 → 1.843 | 1.001× [0.998, 1.007] | 1.216 |
| CPU di sistema | ms | 172,602 → 175,413 | 1.016× [0.999, 1.075] | 174,739 → 175,893 | 1.007× [0.958, 1.009] | 50,859 |
| CPU totale | ms | 455,332 → 461,171 | 1.012× [0.987, 1.138] | 465,375 → 465,545 | 0.993× [0.975, 1.005] | 83,688 |
| CPU utente | ms | 282,540 → 285,758 | 1.009× [0.979, 1.181] | 290,506 → 286,535 | 0.986× [0.983, 1.003] | 32,685 |
| Occupazione CPU del processo | % | 23,36 → 23,63 | 1.010× [0.970, 1.086] | 23,76 → 23,23 | 0.994× [0.959, 1.007] | 6,79 |
| RSS corrente a fine telemetria | MiB | 9,547 → 9,672 | 1.008× [0.989, 1.023] | 9,781 → 9,797 | 0.998× [0.995, 1.008] | 7,734 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 41,016 → 41,016 | 1.000× [0.996, 1.000] | 41,551 → 41,551 | 1.000× [1.000, 1.000] | 2,922 |
| Velocità di scrittura attribuita | MiB/s | 21,050 → 20,841 | 0.979× [0.954, 0.999] | 21,138 → 21,000 | 0.990× [0.983, 1.014] | 2,388 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 258,271 → 252,484 | 0.983× [0.868, 1.120] | 259,454 → 258,688 | 0.995× [0.993, 1.043] | 39,932 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 66 → 85 | 1.136× [0.966, 1.364] | 74 → 75 | 1.041× [1.014, 1.042] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,547 → 9,672 | 1.008× [0.989, 1.023] | 9,781 → 9,797 | 0.998× [0.995, 1.008] | 7,734 |
| Intervallo wall della telemetria | s | 1,948 → 1,968 | 1.017× [1.001, 1.049] | 1,966 → 1,979 | 1.010× [0.986, 1.017] | 1,224 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 38,845 → 38,910 | 1.001× [0.975, 1.027] | 0 |
| Commit in preparazione | ms | 29,399 → 29,515 | 1.004× [0.900, 1.068] | 28,435 → 28,487 | 0.982× [0.973, 1.058] | 16,793 |
| Caricamento in preparazione | ms | 12,165 → 12,096 | 0.997× [0.988, 1.007] | 12,414 → 12,108 | 0.975× [0.965, 1.031] | 11,380 |
| Preparazione | ms | 66,676 → 65,633 | 0.984× [0.956, 1.036] | 104,653 → 104,422 | 1.008× [0.989, 1.032] | 38,371 |
| Apertura e schema in preparazione | ms | 24,772 → 24,022 | 1.008× [0.955, 1.011] | 24,140 → 24,948 | 1.035× [1.033, 1.050] | 9,294 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 334,41 → 334,86 | 1.001× [0.962, 1.002] | 334,67 → 336,68 | 1.013× [0.996, 1.031] | 1.978,87 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 276,93 → 278,02 | 0.985× [0.956, 1.008] | 277,70 → 278,48 | 1.003× [0.977, 1.047] | 1.017,90 |
| Chiave TEXT presente · frequenza di servizio | op/s | 25.248,48 → 27.830,89 | 1.095× [1.066, 1.123] | 25.030,04 → 27.434,73 | 1.110× [1.078, 1.112] | 114.749,30 |
| Chiave TEXT assente · frequenza di servizio | op/s | 5.513,25 → 5.667,99 | 0.993× [0.972, 1.034] | 5.483,40 → 5.600,41 | 1.005× [0.996, 1.046] | 204.863,46 |
| Intervallo TEXT · frequenza di servizio | op/s | 323,53 → 318,81 | 0.985× [0.957, 1.000] | 323,40 → 326,09 | 1.011× [0.990, 1.033] | 52.874,94 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 64,15 → 63,61 | 0.992× [0.959, 1.017] | 61,20 → 59,81 | 0.977× [0.967, 1.001] | 85,76 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 93,38 → 92,81 | 0.994× [0.990, 1.017] | 92,57 → 93,23 | 1.013× [0.999, 1.023] | 104.505,77 |
| UPDATE TEXT · frequenza di servizio | op/s | 38,12 → 37,69 | 0.991× [0.973, 1.017] | 36,84 → 36,52 | 0.991× [0.988, 1.000] | 85,68 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | ms | 2,988 → 2,988 | 1.000× [0.997, 1.039] | 2,984 → 2,969 | 0.991× [0.972, 1.002] | 0,509 |
| Uguaglianza TEXT non indicizzata · P95 | ms | 3,012 → 3,036 | 1.008× [1.000, 1.039] | 3,024 → 2,990 | 0.983× [0.962, 1.001] | 0,523 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | ms | 2,972 → 2,937 | 0.995× [0.988, 1.040] | 2,961 → 2,911 | 0.983× [0.973, 1.010] | 0,456 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 3,015 → 3,040 | 1.008× [1.001, 1.038] | 3,042 → 3,010 | 0.973× [0.959, 1.004] | 0,614 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 3,592 → 3,609 | 1.024× [0.996, 1.053] | 3,580 → 3,588 | 1.002× [0.955, 1.027] | 0,977 |
| LIKE TEXT non indicizzato · P95 | ms | 3,642 → 3,645 | 1.010× [1.001, 1.040] | 3,692 → 3,631 | 0.977× [0.954, 1.013] | 1,005 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 3,577 → 3,542 | 1.006× [0.982, 1.040] | 3,562 → 3,536 | 0.993× [0.956, 1.029] | 0,949 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 3,699 → 3,681 | 1.015× [0.986, 1.055] | 3,740 → 3,679 | 0.984× [0.951, 1.031] | 1,097 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 35 → 31,583 | 0.900× [0.879, 0.937] | 36,021 → 31,938 | 0.878× [0.868, 0.887] | 7,271 |
| Chiave TEXT presente · P95 | µs | 38,917 → 35,291 | 0.907× [0.898, 0.923] | 41,041 → 37,958 | 0.925× [0.832, 1.067] | 10,542 |
| Chiave TEXT presente · minimo dei campioni | µs | 29,416 → 27,334 | 0.928× [0.881, 0.933] | 29,417 → 27,334 | 0.925× [0.905, 0.932] | 6,834 |
| Chiave TEXT presente · massimo dei campioni | µs | 124,834 → 122 | 0.965× [0.936, 1.044] | 123,708 → 121,875 | 1.008× [0.984, 1.047] | 25,166 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 12,958 → 12,875 | 1.002× [0.984, 1.023] | 13,083 → 12,958 | 0.983× [0.975, 1.003] | 4,604 |
| Chiave TEXT assente · P95 | µs | 14,917 → 14,583 | 0.978× [0.881, 1.000] | 17,292 → 14,750 | 0.938× [0.821, 0.966] | 5,958 |
| Chiave TEXT assente · minimo dei campioni | µs | 12,666 → 12,667 | 1.000× [0.997, 1.000] | 12,791 → 12,833 | 1.003× [0.984, 1.003] | 4,416 |
| Chiave TEXT assente · massimo dei campioni | ms | 3,379 → 3,285 | 1.009× [0.962, 1.031] | 3,388 → 3,320 | 0.997× [0.954, 1.005] | 0,008 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | ms | 3,094 → 3,138 | 1.014× [0.997, 1.043] | 3,093 → 3,068 | 0.995× [0.968, 1.012] | 0,018 |
| Intervallo TEXT · P95 | ms | 3,125 → 3,177 | 1.017× [0.997, 1.042] | 3,137 → 3,099 | 0.982× [0.965, 1.013] | 0,023 |
| Intervallo TEXT · minimo dei campioni | ms | 3,048 → 3,093 | 1.015× [1.004, 1.047] | 3,039 → 3,018 | 0.984× [0.965, 1.005] | 0,013 |
| Intervallo TEXT · massimo dei campioni | ms | 3,130 → 3,199 | 1.022× [0.989, 1.035] | 3,195 → 3,106 | 0.958× [0.954, 1.003] | 0,031 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 25,951 → 26,718 | 1.030× [0.968, 1.037] | 26,472 → 26,897 | 1.017× [1.016, 1.019] | 11,983 |
| UPDATE TEXT · P95 | ms | 27,000 → 27,037 | 1.002× [1.001, 1.003] | 28,147 → 28,822 | 1.068× [0.996, 1.171] | 12,042 |
| UPDATE TEXT · minimo dei campioni | ms | 24,710 → 25,888 | 1.038× [1.038, 1.048] | 24,944 → 25,117 | 1.001× [0.971, 1.039] | 9,992 |
| UPDATE TEXT · massimo dei campioni | ms | 28,790 → 28,896 | 0.998× [0.976, 1.006] | 40,771 → 38,905 | 0.937× [0.932, 1.032] | 12,171 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 15,318 → 15,854 | 1.035× [0.957, 1.057] | 15,759 → 16,238 | 1.033× [1.030, 1.042] | 11,975 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 16,644 → 16,444 | 0.997× [0.988, 1.007] | 17,189 → 17,868 | 1.103× [1.009, 1.286] | 12,035 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 13,789 → 14,949 | 1.078× [1.046, 1.084] | 14,176 → 14,806 | 0.990× [0.987, 1.090] | 9,984 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 17,979 → 17,952 | 0.999× [0.969, 1.002] | 29,398 → 28,020 | 0.943× [0.906, 1.046] | 12,158 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,796 → 10,764 | 0.994× [0.985, 1.013] | 10,833 → 10,756 | 0.984× [0.982, 1.001] | 0,007 |
| UPDATE TEXT, esecuzione · P95 | ms | 10,921 → 11,023 | 1.009× [0.985, 1.011] | 11,108 → 10,954 | 0.986× [0.976, 1.009] | 0,019 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,527 → 10,530 | 0.997× [0.981, 1.024] | 10,682 → 10,519 | 0.993× [0.956, 1.014] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 11,020 → 11,065 | 1.004× [0.966, 1.023] | 11,158 → 11,018 | 0.987× [0.971, 1.009] | 0,019 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,781 → 4,641 | 0.971× [0.971, 0.971] | 10,250 → 9,828 | 0.959× [0.959, 0.959] | 1,926 |
| File principale | MiB | 4,781 → 4,641 | 0.971× [0.971, 0.971] | 10,250 → 9,828 | 0.959× [0.959, 0.959] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,529 → 8,788 | 1.030× [1.030, 1.030] | 4,504 → 4,669 | 1.037× [1.037, 1.037] | 0,284 |
| Potenza media attribuita | W | 0,7555 → 0,7584 | 1.008× [0.964, 1.009] | 0,7557 → 0,7525 | 0.994× [0.983, 1.015] | 0,2034 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 425 → 421 | 0.993× [0.991, 1.000] | 436 → 429 | 0.984× [0.984, 0.998] | 241 |
| CPU di sistema | ms | 71,314 → 71,382 | 1.001× [0.997, 1.019] | 73,978 → 73,155 | 0.994× [0.962, 1.019] | 6,779 |
| CPU totale | ms | 442,706 → 444,883 | 1.006× [0.991, 1.021] | 454,748 → 450,925 | 0.983× [0.977, 1.006] | 57,015 |
| CPU utente | ms | 373,488 → 371,192 | 1.007× [0.990, 1.022] | 382,980 → 378,442 | 0.987× [0.969, 1.009] | 50,165 |
| Occupazione CPU del processo | % | 59,52 → 59,62 | 0.999× [0.991, 1.003] | 59,94 → 58,85 | 0.981× [0.978, 1.003] | 20,05 |
| RSS corrente a fine telemetria | MiB | 16,297 → 18,062 | 1.112× [1.106, 1.116] | 16,297 → 18,328 | 1.115× [1.114, 1.127] | 12,875 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 40,781 → 40,781 | 1.000× [1.000, 1.000] | 46,164 → 45,883 | 0.994× [0.994, 0.994] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 55,430 → 54,711 | 0.993× [0.970, 1.011] | 60,919 → 60,779 | 0.991× [0.988, 0.998] | 1,923 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 567,359 → 564,069 | 0.997× [0.994, 1.016] | 576,978 → 576,891 | 1.000× [0.980, 1.018] | 57,854 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 228 → 218 | 0.969× [0.948, 1.019] | 212 → 222 | 1.014× [0.982, 1.057] | 223 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 16,297 → 18,062 | 1.112× [1.106, 1.116] | 16,297 → 18,328 | 1.115× [1.114, 1.127] | 12,875 |
| Intervallo wall della telemetria | ms | 735,725 → 745,392 | 1.007× [0.989, 1.031] | 757,790 → 754,912 | 1.003× [0.996, 1.006] | 284,424 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 103,602 → 105,441 | 1.018× [1.018, 1.018] | 105,819 → 103,661 | 0.980× [0.980, 0.980] | 81,119 |
| Consolidamento | ms | 0 → 0 | — | 145,189 → 146,283 | 1.008× [1.008, 1.008] | 0 |
| Caricamento SQL | ms | 28,772 → 27,905 | 0.970× [0.970, 0.970] | 28,483 → 28,535 | 1.002× [1.002, 1.002] | 103,607 |
| Durata totale del caricamento | ms | 155,215 → 160,178 | 1.032× [1.032, 1.032] | 306,262 → 301,848 | 0.986× [0.986, 0.986] | 196,978 |
| Lettura del payload logico | GiB/s | 0,889 → 0,891 | 1.002× [1.002, 1.002] | 0,886 → 0,888 | 1.002× [1.002, 1.002] | 2,416 |
| Lettura logica con aperture e verifica | GiB/s | 0,735 → 0,735 | 1.000× [1.000, 1.000] | 0,770 → 0,738 | 0.959× [0.959, 0.959] | 1,881 |
| Scansione e materializzazione | ms | 35,159 → 35,087 | 0.998× [0.998, 0.998] | 35,286 → 35,199 | 0.998× [0.998, 0.998] | 12,934 |
| Aperture durante scansione | ms | 4,582 → 4,666 | 1.018× [1.018, 1.018] | 2,507 → 4,390 | 1.751× [1.751, 1.751] | 0,611 |
| Durata totale della scansione | ms | 42,504 → 42,504 | 1.000× [1.000, 1.000] | 40,577 → 42,317 | 1.043× [1.043, 1.043] | 16,618 |
| Preparazione | ms | 22,775 → 26,762 | 1.175× [1.175, 1.175] | 26,696 → 23,287 | 0.872× [0.872, 0.872] | 11,717 |
| Verifica dei risultati | ms | 2,694 → 2,677 | 0.994× [0.994, 0.994] | 2,717 → 2,656 | 0.978× [0.978, 0.978] | 2,652 |
| Durata totale del carico | ms | 197,720 → 202,682 | 1.025× [1.025, 1.025] | 346,840 → 344,166 | 0.992× [0.992, 0.992] | 213,596 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | MiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 40,219 → 40,219 | 1.000× [1.000, 1.000] | 80,312 → 80,312 | 1.000× [1.000, 1.000] | 32,133 |
| File principale | MiB | 40,219 → 40,219 | 1.000× [1.000, 1.000] | 80,312 → 80,312 | 1.000× [1.000, 1.000] | 32,133 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,589 → 4,589 | 1.000× [1.000, 1.000] | 4,195 → 4,195 | 1.000× [1.000, 1.000] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,767 → 5,767 | 1.000× [1.000, 1.000] | 10,527 → 10,527 | 1.000× [1.000, 1.000] | 2,035 |
| Potenza media attribuita | W | 0,5687 → 0,5528 | 0.972× [0.972, 0.972] | 0,5546 → 0,5692 | 1.026× [1.026, 1.026] | 1,0714 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 58 → 57 | 0.983× [0.983, 0.983] | 247 → 243 | 0.984× [0.984, 0.984] | 29 |
| CPU totale per riga logica del carico | ns/riga | 566.597,66 → 564.210,94 | 0.996× [0.996, 0.996] | 1.018.363,28 → 1.018.152,34 | 1.000× [1.000, 1.000] | 720.714,84 |
| CPU di sistema | ms | 92,921 → 92,813 | 0.999× [0.999, 0.999] | 171,251 → 170,871 | 0.998× [0.998, 0.998] | 160,855 |
| CPU totale | ms | 145,049 → 144,438 | 0.996× [0.996, 0.996] | 260,701 → 260,647 | 1.000× [1.000, 1.000] | 184,503 |
| CPU utente | ms | 52,128 → 51,625 | 0.990× [0.990, 0.990] | 89,450 → 89,776 | 1.004× [1.004, 1.004] | 23,648 |
| Occupazione CPU del processo | % | 73,36 → 71,26 | 0.971× [0.971, 0.971] | 75,16 → 75,73 | 1.008× [1.008, 1.008] | 86,38 |
| RSS corrente a fine telemetria | MiB | 53,375 → 53,359 | 1.000× [1.000, 1.000] | 53,516 → 53,484 | 0.999× [0.999, 0.999] | 45,297 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 184,555 → 184,555 | 1.000× [1.000, 1.000] | 336,879 → 336,879 | 1.000× [1.000, 1.000] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 933,416 → 910,563 | 0.976× [0.976, 0.976] | 971,281 → 978,828 | 1.008× [1.008, 1.008] | 304,935 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 3,598 → 3,585 | 0.996× [0.996, 0.996] | 6,155 → 6,269 | 1.018× [1.018, 1.018] | 7,323 |
| Energia attribuita | mJ | 112,439 → 112,045 | 0.996× [0.996, 0.996] | 192,351 → 195,907 | 1.018× [1.018, 1.018] | 228,854 |
| Energia attribuita per riga logica del carico | nJ/riga | 439.216,71 → 437.676,18 | 0.996× [0.996, 0.996] | 751.370,95 → 765.262,31 | 1.018× [1.018, 1.018] | 893.962,14 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.071 → 3.069 | 0.999× [0.999, 0.999] | 3.080 → 3.077 | 0.999× [0.999, 0.999] | 2.565 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 53,375 → 53,359 | 1.000× [1.000, 1.000] | 53,516 → 53,484 | 0.999× [0.999, 0.999] | 45,312 |
| Intervallo wall della telemetria | ms | 197,720 → 202,682 | 1.025× [1.025, 1.025] | 346,840 → 344,166 | 0.992× [0.992, 0.992] | 213,596 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 3,290 → 3,513 | 1.068× [1.068, 1.068] | 6,100 → 6,115 | 1.003× [1.003, 1.003] | 3,063 |
| Consolidamento | s | 0 → 0 | — | 7,545 → 7,596 | 1.007× [1.007, 1.007] | 0 |
| Caricamento SQL | s | 0,905 → 0,896 | 0.991× [0.991, 0.991] | 0,898 → 0,896 | 0.997× [0.997, 0.997] | 3,321 |
| Durata totale del caricamento | s | 4,991 → 5,220 | 1.046× [1.046, 1.046] | 15,632 → 15,689 | 1.004× [1.004, 1.004] | 6,724 |
| Lettura del payload logico | GiB/s | 0,973 → 0,989 | 1.017× [1.017, 1.017] | 0,769 → 0,814 | 1.059× [1.059, 1.059] | 3,298 |
| Lettura logica con aperture e verifica | GiB/s | 0,781 → 0,613 | 0.784× [0.784, 0.784] | 0,535 → 0,545 | 1.018× [1.018, 1.018] | 2,458 |
| Scansione e materializzazione | s | 1,028 → 1,011 | 0.984× [0.984, 0.984] | 1,301 → 1,229 | 0.945× [0.945, 0.945] | 0,303 |
| Aperture durante scansione | ms | 164,406 → 530,384 | 3.226× [3.226, 3.226] | 477,379 → 515,528 | 1.080× [1.080, 1.080] | 14,980 |
| Durata totale della scansione | s | 1,280 → 1,633 | 1.275× [1.275, 1.275] | 1,868 → 1,834 | 0.982× [0.982, 0.982] | 0,407 |
| Preparazione | s | 0,793 → 0,809 | 1.019× [1.019, 1.019] | 1,086 → 1,080 | 0.994× [0.994, 0.994] | 0,324 |
| Verifica dei risultati | ms | 85,849 → 89,164 | 1.039× [1.039, 1.039] | 86,978 → 86,928 | 0.999× [0.999, 0.999] | 78,217 |
| Durata totale del carico | s | 6,271 → 6,852 | 1.093× [1.093, 1.093] | 17,500 → 17,523 | 1.001× [1.001, 1.001] | 7,131 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | GiB | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 2,510 → 2,510 | 1.000× [1.000, 1.000] | 1,004 |
| File principale | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 2,510 → 2,510 | 1.000× [1.000, 1.000] | 1,004 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,589 → 4,589 | 1.000× [1.000, 1.000] | 4,192 → 4,191 | 1.000× [1.000, 1.000] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,767 → 5,767 | 1.000× [1.000, 1.000] | 10,521 → 10,520 | 1.000× [1.000, 1.000] | 2,035 |
| Potenza media attribuita | W | 0,5451 → 0,4989 | 0.915× [0.915, 0.915] | 0,3509 → 0,3485 | 0.993× [0.993, 0.993] | 1,0029 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.876 → 1.854 | 0.988× [0.988, 0.988] | 11.664 → 10.606 | 0.909× [0.909, 0.909] | 971 |
| CPU totale per riga logica del carico | ns/riga | 549.119,63 → 546.858,64 | 0.996× [0.996, 0.996] | 988.615,84 → 978.904,42 | 0.990× [0.990, 0.990] | 705.039,43 |
| CPU di sistema | s | 2,861 → 2,850 | 0.996× [0.996, 0.996] | 5,248 → 5,182 | 0.987× [0.987, 0.987] | 5,051 |
| CPU totale | s | 4,498 → 4,480 | 0.996× [0.996, 0.996] | 8,099 → 8,019 | 0.990× [0.990, 0.990] | 5,776 |
| CPU utente | s | 1,638 → 1,630 | 0.995× [0.995, 0.995] | 2,850 → 2,838 | 0.996× [0.996, 0.996] | 0,725 |
| Occupazione CPU del processo | % | 71,73 → 65,38 | 0.911× [0.911, 0.911] | 46,28 → 45,76 | 0.989× [0.989, 0.989] | 80,99 |
| RSS corrente a fine telemetria | MiB | 54,234 → 54,250 | 1.000× [1.000, 1.000] | 54,297 → 54,281 | 1.000× [1.000, 1.000] | 45,609 |
| Byte letti attribuiti dal sistema | MiB | 0,008 → 0 | 0.000× [0.000, 0.000] | 109,520 → 82,031 | 0.749× [0.749, 0.749] | 0,121 |
| Velocità di lettura attribuita | MiB/s | 0,001 → 0 | 0.000× [0.000, 0.000] | 6,258 → 4,681 | 0.748× [0.748, 0.748] | 0,017 |
| Byte scritti attribuiti dal sistema | GiB | 5,767 → 5,767 | 1.000× [1.000, 1.000] | 10,521 → 10,520 | 1.000× [1.000, 1.000] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 941,760 → 861,859 | 0.915× [0.915, 0.915] | 615,622 → 614,749 | 0.999× [0.999, 0.999] | 292,277 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 3,418 → 3,419 | 1.000× [1.000, 1.000] | 6,141 → 6,106 | 0.994× [0.994, 0.994] | 7,152 |
| Energia attribuita | J | 3,418 → 3,419 | 1.000× [1.000, 1.000] | 6,141 → 6,106 | 0.994× [0.994, 0.994] | 7,152 |
| Energia attribuita per riga logica del carico | nJ/riga | 417.294,61 → 417.305,17 | 1.000× [1.000, 1.000] | 749.650,73 → 745.381,60 | 0.994× [0.994, 0.994] | 872.991,78 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.126 → 3.126 | 1.000× [1.000, 1.000] | 3.130 → 3.128 | 0.999× [0.999, 0.999] | 2.864 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 82 | 82.000× [82.000, 82.000] | 10 |
| Picco RSS del processo a fine telemetria | MiB | 54,234 → 54,250 | 1.000× [1.000, 1.000] | 54,297 → 54,281 | 1.000× [1.000, 1.000] | 45,625 |
| Intervallo wall della telemetria | s | 6,271 → 6,852 | 1.093× [1.093, 1.093] | 17,500 → 17,523 | 1.001× [1.001, 1.001] | 7,131 |
