# Qualificazione appaiata di concorrenza, commit e letture V3

355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `93773cc7d82d485f4101a90e3c3742e0a5db51c7`. Manifesto candidato `f97f29a9754d7ba726b0a83986ed6327fadd878f3c4dcdec1770b973301ad34b`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 28.523,88 → 276.792,59 | 9.637× [9.305, 10.439] | 16.913,26 → 240.343,85 | 14.210× [13.556, 14.570] | 359.272,03 |
| Lettura completata · P50 | µs | 34,875 → 36,625 | 1.050× [1.042, 1.062] | 58,917 → 43,458 | 0.737× [0.733, 0.740] | 14,875 |
| Lettura completata · P99 | µs | 37,584 → 79,875 | 2.125× [1.983, 2.727] | 66,167 → 85,458 | 1.313× [1.292, 1.818] | 85,250 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 107,34 → 728,26 | 6.800× [6.472, 6.875] | 104,48 → 736,53 | 7.051× [6.934, 7.217] | 614,46 |
| Picco RSS del processo a fine telemetria | MiB | 9,781 → 10,859 | 1.105× [1.102, 1.116] | 11,766 → 13,812 | 1.174× [1.165, 1.181] | 8,203 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 59,56 → 59,32 | 0.996× [0.988, 1.028] | 59,21 → 59,66 | 1.012× [0.995, 1.025] | 250,53 |
| Operazioni completate, checkpoint finale incluso | op/s | 476,48 → 474,52 | 0.996× [0.988, 1.028] | 473,66 → 477,26 | 1.012× [0.995, 1.025] | 2.004,26 |
| Letture completate | op/s | 416,92 → 415,21 | 0.996× [0.988, 1.028] | 414,45 → 417,61 | 1.012× [0.995, 1.025] | 1.810,55 |
| Scrittura completata · P95 | ms | 18,894 → 19,965 | 0.902× [0.839, 1.172] | 21,965 → 17,030 | 0.775× [0.772, 0.956] | 4,056 |
| Lettura completata · P99 | ms | 96,358 → 101,953 | 1.058× [0.103, 6.246] | 132,911 → 83,938 | 0.388× [0.237, 2.409] | 0,124 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 9,99 → 13,59 | 1.359× [1.342, 1.500] | 10,72 → 13,80 | 1.310× [1.287, 1.312] | 8,72 |
| Picco RSS del processo a fine telemetria | MiB | 10,312 → 11,281 | 1.094× [1.064, 1.107] | 12,547 → 13,922 | 1.112× [1.108, 1.114] | 7,812 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 349.064,5 → 345.336,2 | 0.989× [0.988, 1.000] | 349.932,1 → 346.700,8 | 0.993× [0.984, 1.010] | 311.788,9 |
| Commit e checkpoint | s | 1,057 → 0,897 | 0.857× [0.822, 0.863] | 1,018 → 0,891 | 0.872× [0.862, 0.876] | 0,108 |
| Righe durevoli | righe/s | 254.969,2 → 265.378,5 | 1.038× [1.031, 1.042] | 258.027,6 → 264.499,9 | 1.033× [1.022, 1.043] | 301.550,7 |
| Righe, tutte le fasi previste | righe/s | 254.969,2 → 265.378,5 | 1.038× [1.031, 1.042] | 169.329,2 → 177.923,5 | 1.051× [1.041, 1.061] | 301.550,7 |
| File principale | MiB | 354,984 → 354,984 | 1.000× [1.000, 1.000] | 743,922 → 743,922 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,897 → 5,894 | 0.999× [0.999, 0.999] | 12,240 → 12,232 | 0.999× [0.996, 0.999] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 13,469 → 14,656 | 1.082× [1.082, 1.093] | 14,375 → 15,484 | 1.077× [1.071, 1.089] | 11,859 |
| Riapertura | ms | 5,430 → 5,493 | 0.921× [0.801, 1.012] | 3,920 → 4,377 | 1.033× [0.816, 3.206] | 0,995 |
| SUM filtrata · prima chiamata | ms | 158,361 → 159,521 | 1.007× [0.945, 1.084] | 103,593 → 107,122 | 1.035× [0.983, 1.062] | 57,871 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 205,167 → 203,166 | 0.902× [0.898, 1.006] | 576 → 670,625 | 1.115× [1.008, 1.167] | 179,583 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,917 → 2,292 | 0.786× [0.478, 0.914] | 2,625 → 2,375 | 0.984× [0.891, 1.076] | 20,125 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 25,060 → 17,990 | 0.713× [0.712, 0.762] | 26,777 → 19,552 | 0.734× [0.675, 0.811] | 10,931 |
| Ordinamento non indicizzato · P50 | ms | 41,207 → 34,679 | 0.842× [0.841, 0.851] | 42,421 → 35,580 | 0.835× [0.826, 0.878] | 34,052 |
| JOIN e aggregazione · P50 | ms | 121,167 → 62,915 | 0.513× [0.512, 0.519] | 121,893 → 66,114 | 0.540× [0.535, 0.542] | 23,580 |
| JOIN di tre tabelle · P50 | µs | 144,833 → 117,750 | 0.813× [0.731, 0.912] | 223,542 → 226,125 | 1.017× [0.900, 1.192] | 43,917 |
| Funzione finestra di rango · P50 | µs | 102,500 → 102,958 | 0.979× [0.944, 1.019] | 137,542 → 134,542 | 0.989× [0.974, 1.052] | 120,333 |
| Picco RSS del processo a fine telemetria | MiB | 36,797 → 36,797 | 1.001× [1.000, 1.292] | 37,188 → 37,125 | 1.000× [0.768, 1.286] | 26,578 |

### Dataset partizionati di grandi dimensioni — 17 GiB di payload logico (sopra la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 134,546 → 141,232 | 1.050× [1.050, 1.050] | 297,195 → 306,201 | 1.030× [1.030, 1.030] | 113,573 |
| Durata totale della scansione | s | 83,018 → 85,281 | 1.027× [1.027, 1.027] | 86,802 → 78,927 | 0.909× [0.909, 0.909] | 16,289 |
| Lettura logica con aperture e verifica | GiB/s | 0,205 → 0,199 | 0.973× [0.973, 0.973] | 0,196 → 0,215 | 1.100× [1.100, 1.100] | 1,044 |
| File principale | GiB | 21,366 → 21,366 | 1.000× [1.000, 1.000] | 42,666 → 42,666 | 1.000× [1.000, 1.000] | 17,071 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,770 → 5,766 | 0.999× [0.999, 0.999] | 10,532 → 10,523 | 0.999× [0.999, 0.999] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 52,734 → 55,703 | 1.056× [1.056, 1.056] | 53,672 → 56,469 | 1.052× [1.052, 1.052] | 46,625 |
| Energia attribuita per GiB di payload logico | J/GiB | 4,514 → 3,838 | 0.850× [0.850, 0.850] | 7,828 → 6,524 | 0.833× [0.833, 0.833] | 7,145 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11 |
| Operazioni completate (totale) | op/s | 29.465,79 → 63.041,89 | 2.139× [2.101, 2.207] | 17.350,05 → 48.954,22 | 2.815× [2.779, 2.901] | 248.966,69 |
| Letture completate | op/s | 29.465,79 → 63.041,89 | 2.139× [2.101, 2.207] | 17.350,05 → 48.954,22 | 2.815× [2.779, 2.901] | 248.966,69 |
| Lettura completata · frequenza di servizio | op/s | 29.678,98 → 63.939,93 | 2.154× [2.115, 2.226] | 17.410,13 → 49.458,60 | 2.833× [2.801, 2.923] | 263.679,40 |
| Preparazione | ms | 36,739 → 33,558 | 0.856× [0.847, 1.034] | 59,805 → 57,178 | 0.948× [0.900, 0.997] | 20,020 |
| Durata totale del carico | ms | 8,688 → 4,061 | 0.467× [0.453, 0.476] | 14,755 → 5,229 | 0.355× [0.345, 0.360] | 1,028 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 33,292 → 22,250 | 0.663× [0.658, 0.670] | 57,333 → 26,708 | 0.468× [0.459, 0.483] | 3,667 |
| Lettura completata · P95 | µs | 35,834 → 31,833 | 0.888× [0.857, 0.900] | 60,292 → 43,458 | 0.721× [0.675, 0.732] | 4,125 |
| Lettura completata · P99 | µs | 37,917 → 33,833 | 0.876× [0.874, 0.913] | 64,292 → 55,125 | 0.857× [0.783, 0.884] | 6,666 |
| Lettura completata · minimo dei campioni | µs | 16,291 → 0,875 | 0.056× [0.045, 0.092] | 14,584 → 0,875 | 0.060× [0.056, 0.069] | 3,500 |
| Lettura completata · massimo dei campioni | µs | 49,750 → 46,542 | 0.954× [0.877, 1.010] | 77,708 → 59,375 | 0.757× [0.710, 0.775] | 14,083 |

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
| Spazio allocato dal filesystem | MiB | 1,344 → 1,344 | 1.000× [1.000, 1.000] | 3,047 → 3,047 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,344 → 1,344 | 1.000× [1.000, 1.000] | 3,047 → 3,047 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,469 → 9,625 | 1.017× [1.015, 1.018] | 11,500 → 11,734 | 1.018× [1.018, 1.029] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,2314 → 1,2802 | 1.040× [1.030, 1.044] | 1,1428 → 1,2391 | 1.084× [1.051, 1.122] | 1,3879 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2 → 1 | 1.000× [0.500, 1.000] | 2 → 1 | 1.000× [0.500, 1.000] | 1 |
| CPU di sistema | ms | 1,467 → 0,553 | 0.377× [0.371, 0.386] | 3,033 → 0,470 | 0.155× [0.137, 0.168] | 0,325 |
| CPU totale | ms | 8,716 → 4,085 | 0.469× [0.454, 0.477] | 14,783 → 5,252 | 0.356× [0.346, 0.362] | 1,050 |
| CPU utente | ms | 7,227 → 3,532 | 0.489× [0.468, 0.497] | 11,812 → 4,782 | 0.408× [0.403, 0.410] | 0,731 |
| Occupazione CPU del processo | % | 100,34 → 100,60 | 1.003× [1.002, 1.003] | 100,19 → 100,58 | 1.005× [1.002, 1.006] | 102,20 |
| RSS corrente a fine telemetria | MiB | 9,375 → 9,531 | 1.017× [1.015, 1.018] | 11,406 → 11,641 | 1.018× [1.018, 1.029] | 6,828 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 10,656 → 5,199 | 0.488× [0.471, 0.490] | 16,863 → 6,486 | 0.387× [0.373, 0.390] | 1,426 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 11 → 14 | 1.273× [1.273, 1.364] | 12 → 16 | 1.143× [1.091, 1.500] | 3 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,469 → 9,625 | 1.017× [1.015, 1.018] | 11,500 → 11,734 | 1.018× [1.018, 1.029] | 6,859 |
| Intervallo wall della telemetria | ms | 8,688 → 4,061 | 0.467× [0.453, 0.476] | 14,755 → 5,229 | 0.355× [0.345, 0.360] | 1,028 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 12,708 |
| Operazioni completate (totale) | op/s | 28.923,76 → 118.995,96 | 4.132× [4.050, 4.133] | 16.928,12 → 93.577,94 | 5.528× [5.472, 5.625] | 328.995,98 |
| Letture completate | op/s | 28.923,76 → 118.995,96 | 4.132× [4.050, 4.133] | 16.928,12 → 93.577,94 | 5.528× [5.472, 5.625] | 328.995,98 |
| Lettura completata · frequenza di servizio | op/s | 19.170,85 → 60.374,33 | 3.154× [3.122, 3.171] | 11.247,67 → 47.552,49 | 4.225× [4.174, 4.713] | 179.554,81 |
| Preparazione | ms | 31,851 → 32,180 | 1.010× [0.964, 1.062] | 58,672 → 59,802 | 1.000× [0.992, 1.051] | 19,227 |
| Durata totale del carico | ms | 17,702 → 4,303 | 0.242× [0.242, 0.247] | 30,246 → 5,471 | 0.181× [0.178, 0.183] | 1,556 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 34,750 → 30,083 | 0.872× [0.866, 0.873] | 58,854 → 38,146 | 0.648× [0.642, 0.650] | 4,125 |
| Lettura completata · P95 | µs | 36,500 → 32,542 | 0.892× [0.888, 0.905] | 62,167 → 43,333 | 0.697× [0.685, 0.716] | 11,791 |
| Lettura completata · P99 | µs | 38,583 → 37,250 | 0.959× [0.956, 0.965] | 67,333 → 52,500 | 0.824× [0.778, 0.831] | 14,417 |
| Lettura completata · minimo dei campioni | µs | 22,334 → 0,875 | 0.039× [0.037, 0.069] | 18,458 → 0,917 | 0.047× [0.046, 0.052] | 2,250 |
| Lettura completata · massimo dei campioni | ms | 9,120 → 0,099 | 0.011× [0.011, 0.011] | 15,459 → 0,133 | 0.008574× [0.008431, 0.00905] | 0,030 |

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
| Spazio allocato dal filesystem | MiB | 1,344 → 1,344 | 1.000× [1.000, 1.000] | 3,047 → 3,047 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,344 → 1,344 | 1.000× [1.000, 1.000] | 3,047 → 3,047 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,609 → 9,797 | 1.020× [1.016, 1.025] | 11,594 → 11,953 | 1.028× [1.028, 1.040] | 7,031 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,2347 → 2,4481 | 1.969× [1.969, 2.006] | 1,1441 → 2,2656 | 1.982× [1.068, 2.114] | 2,0363 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 260 → 6 | 0.023× [0.011, 0.023] | 261 → 5 | 0.019× [0.012, 0.027] | 121 |
| CPU di sistema | ms | 3,710 → 1,429 | 0.389× [0.369, 0.407] | 7,083 → 1,097 | 0.158× [0.147, 0.167] | 0,993 |
| CPU totale | ms | 18,248 → 8,602 | 0.469× [0.466, 0.476] | 30,903 → 10,888 | 0.352× [0.344, 0.358] | 2,814 |
| CPU utente | ms | 14,538 → 7,173 | 0.492× [0.489, 0.494] | 23,961 → 9,791 | 0.409× [0.404, 0.415] | 1,847 |
| Occupazione CPU del processo | % | 103,35 → 199,92 | 1.929× [1.927, 1.938] | 102,24 → 199,00 | 1.948× [1.936, 1.961] | 180,82 |
| RSS corrente a fine telemetria | MiB | 9,438 → 9,594 | 1.017× [1.013, 1.022] | 11,422 → 11,750 | 1.027× [1.026, 1.038] | 6,984 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 21,856 → 10,626 | 0.486× [0.476, 0.486] | 34,567 → 12,396 | 0.359× [0.190, 0.386] | 3,059 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 18 → 23 | 1.278× [1.211, 1.600] | 17 → 27 | 1.588× [1.529, 1.824] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,609 → 9,797 | 1.020× [1.016, 1.025] | 11,594 → 11,953 | 1.028× [1.028, 1.040] | 7,031 |
| Intervallo wall della telemetria | ms | 17,702 → 4,303 | 0.242× [0.242, 0.247] | 30,246 → 5,471 | 0.181× [0.178, 0.183] | 1,556 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 9,708 |
| Operazioni completate (totale) | op/s | 28.704,51 → 226.845,63 | 7.927× [7.903, 7.943] | 16.815,16 → 177.572,24 | 10.629× [10.344, 10.703] | 435.590,28 |
| Letture completate | op/s | 28.704,51 → 226.845,63 | 7.927× [7.903, 7.943] | 16.815,16 → 177.572,24 | 10.629× [10.344, 10.703] | 435.590,28 |
| Lettura completata · frequenza di servizio | op/s | 11.401,68 → 58.348,34 | 5.114× [5.097, 5.147] | 6.712,78 → 45.268,64 | 6.811× [6.602, 6.832] | 116.211,78 |
| Preparazione | ms | 29,164 → 33,684 | 1.188× [1.029, 1.206] | 56,389 → 58,822 | 1.019× [0.994, 1.078] | 18,427 |
| Durata totale del carico | ms | 35,674 → 4,514 | 0.126× [0.126, 0.127] | 60,897 → 5,767 | 0.094× [0.093, 0.097] | 2,351 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 34,875 → 30,958 | 0.888× [0.887, 0.888] | 59,167 → 39,167 | 0.662× [0.655, 0.677] | 6,833 |
| Lettura completata · P95 | µs | 35,958 → 32,750 | 0.910× [0.907, 0.912] | 61,500 → 44,500 | 0.720× [0.712, 0.742] | 19,500 |
| Lettura completata · P99 | µs | 38,542 → 37,792 | 0.973× [0.955, 0.999] | 65,333 → 55,250 | 0.838× [0.835, 0.862] | 26,625 |
| Lettura completata · minimo dei campioni | µs | 19,916 → 0,917 | 0.044× [0.040, 0.048] | 18,958 → 0,958 | 0.053× [0.045, 0.054] | 2,417 |
| Lettura completata · massimo dei campioni | ms | 27,068 → 0,103 | 0.00394× [0.003817, 0.005576] | 45,909 → 0,163 | 0.003565× [0.003308, 0.003642] | 0,037 |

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
| Spazio allocato dal filesystem | MiB | 1,344 → 1,344 | 1.000× [1.000, 1.000] | 3,047 → 3,047 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,344 → 1,344 | 1.000× [1.000, 1.000] | 3,047 → 3,047 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,672 → 10,094 | 1.045× [1.040, 1.047] | 11,703 → 12,484 | 1.067× [1.064, 1.077] | 7,406 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,2480 → 4,7730 | 3.824× [3.813, 3.831] | 1,1503 → 4,6397 | 4.024× [3.324, 4.111] | 3,4070 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 776 → 12 | 0.015× [0.012, 0.017] | 775 → 17 | 0.022× [0.018, 0.026] | 608 |
| CPU di sistema | ms | 8,425 → 3,260 | 0.385× [0.382, 0.387] | 15,195 → 2,571 | 0.169× [0.162, 0.185] | 3,371 |
| CPU totale | ms | 37,801 → 17,784 | 0.469× [0.468, 0.472] | 63,463 → 22,832 | 0.359× [0.355, 0.369] | 7,600 |
| CPU utente | ms | 29,384 → 14,502 | 0.493× [0.492, 0.497] | 48,204 → 20,261 | 0.419× [0.417, 0.426] | 4,225 |
| Occupazione CPU del processo | % | 105,96 → 394,24 | 3.720× [3.717, 3.726] | 103,79 → 396,40 | 3.817× [3.805, 3.819] | 317,17 |
| RSS corrente a fine telemetria | MiB | 9,453 → 9,672 | 1.023× [1.020, 1.028] | 11,484 → 12,062 | 1.050× [1.049, 1.059] | 7,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 44,576 → 21,510 | 0.483× [0.481, 0.483] | 70,043 → 27,065 | 0.387× [0.311, 0.389] | 8,109 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 29 → 40 | 1.414× [1.379, 1.600] | 27 → 62 | 2.296× [2.185, 2.370] | 23 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,672 → 10,094 | 1.045× [1.040, 1.047] | 11,703 → 12,484 | 1.067× [1.064, 1.077] | 7,406 |
| Intervallo wall della telemetria | ms | 35,674 → 4,514 | 0.126× [0.126, 0.127] | 60,897 → 5,767 | 0.094× [0.093, 0.097] | 2,351 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 13,292 |
| Operazioni completate (totale) | op/s | 28.523,88 → 276.792,59 | 9.637× [9.305, 10.439] | 16.913,26 → 240.343,85 | 14.210× [13.556, 14.570] | 359.272,03 |
| Letture completate | op/s | 28.523,88 → 276.792,59 | 9.637× [9.305, 10.439] | 16.913,26 → 240.343,85 | 14.210× [13.556, 14.570] | 359.272,03 |
| Lettura completata · frequenza di servizio | op/s | 6.316,23 → 36.379,96 | 5.727× [5.638, 6.156] | 3.743,66 → 31.836,28 | 8.504× [8.111, 8.529] | 47.609,13 |
| Preparazione | ms | 34,302 → 34,601 | 0.984× [0.977, 1.091] | 55,034 → 58,845 | 1.069× [0.972, 1.118] | 19,010 |
| Durata totale del carico | ms | 71,800 → 7,399 | 0.104× [0.096, 0.107] | 121,088 → 8,521 | 0.070× [0.069, 0.074] | 5,700 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 34,875 → 36,625 | 1.050× [1.042, 1.062] | 58,917 → 43,458 | 0.737× [0.733, 0.740] | 14,875 |
| Lettura completata · P95 | µs | 35,959 → 61,500 | 1.704× [1.593, 1.730] | 60,959 → 69,250 | 1.136× [1.136, 1.222] | 60 |
| Lettura completata · P99 | µs | 37,584 → 79,875 | 2.125× [1.983, 2.727] | 66,167 → 85,458 | 1.313× [1.292, 1.818] | 85,250 |
| Lettura completata · minimo dei campioni | µs | 18,667 → 1 | 0.054× [0.028, 0.067] | 21,625 → 1,166 | 0.054× [0.028, 0.066] | 2,250 |
| Lettura completata · massimo dei campioni | ms | 62,782 → 0,247 | 0.004003× [0.003936, 0.005271] | 91,008 → 0,330 | 0.00358× [0.003381, 0.003645] | 0,141 |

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
| Spazio allocato dal filesystem | MiB | 1,344 → 1,344 | 1.000× [1.000, 1.000] | 3,047 → 3,047 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,344 → 1,344 | 1.000× [1.000, 1.000] | 3,047 → 3,047 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,781 → 10,859 | 1.105× [1.102, 1.116] | 11,766 → 13,812 | 1.174× [1.165, 1.181] | 8,203 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,2607 → 5,2952 | 4.190× [4.107, 4.364] | 1,1604 → 5,5604 | 4.784× [4.701, 4.844] | 3,2561 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.808 → 678 | 0.375× [0.320, 0.408] | 1.811 → 557 | 0.308× [0.255, 0.311] | 1.778 |
| CPU di sistema | ms | 17,755 → 16,026 | 0.872× [0.801, 0.940] | 30,121 → 12,682 | 0.421× [0.419, 0.434] | 22,985 |
| CPU totale | ms | 77,067 → 53,884 | 0.696× [0.659, 0.706] | 126,484 → 62,761 | 0.496× [0.495, 0.512] | 35,076 |
| CPU utente | ms | 59,204 → 37,619 | 0.637× [0.616, 0.641] | 96,363 → 50,079 | 0.520× [0.519, 0.537] | 11,987 |
| Occupazione CPU del processo | % | 107,34 → 728,26 | 6.800× [6.472, 6.875] | 104,48 → 736,53 | 7.051× [6.934, 7.217] | 614,46 |
| RSS corrente a fine telemetria | MiB | 9,484 → 10 | 1.054× [1.046, 1.054] | 11,484 → 12,953 | 1.128× [1.120, 1.135] | 8,094 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 90,143 → 39,179 | 0.435× [0.418, 0.441] | 140,741 → 47,381 | 0.337× [0.332, 0.347] | 18,741 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 46 → 82 | 1.756× [1.745, 1.804] | 48 → 146 | 3.062× [2.860, 3.106] | 43 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,781 → 10,859 | 1.105× [1.102, 1.116] | 11,766 → 13,812 | 1.174× [1.165, 1.181] | 8,203 |
| Intervallo wall della telemetria | ms | 71,800 → 7,399 | 0.104× [0.096, 0.107] | 121,088 → 8,521 | 0.070× [0.069, 0.074] | 5,700 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,095 |
| Operazioni completate (totale) | op/s | 122,95 → 119,38 | 1.001× [0.955, 1.001] | 118,01 → 121,86 | 1.032× [0.997, 1.065] | 505,39 |
| Operazioni completate, checkpoint finale incluso | op/s | 122,95 → 119,38 | 1.001× [0.955, 1.001] | 118,01 → 121,86 | 1.032× [0.997, 1.065] | 489,56 |
| Scritture completate, checkpoint finale incluso | op/s | 61,47 → 59,69 | 1.001× [0.955, 1.001] | 59,01 → 60,93 | 1.032× [0.997, 1.065] | 244,78 |
| Letture completate | op/s | 61,47 → 59,69 | 1.001× [0.955, 1.001] | 59,01 → 60,93 | 1.032× [0.997, 1.065] | 252,70 |
| Lettura completata · frequenza di servizio | op/s | 115,71 → 59,70 | 0.507× [0.249, 0.914] | 107,03 → 60,94 | 0.569× [0.190, 0.938] | 158.251,32 |
| Preparazione | ms | 32,987 → 35,317 | 1.078× [0.932, 1.093] | 60,445 → 62,618 | 1.036× [0.947, 1.136] | 21,008 |
| Durata totale del carico | ms | 520,545 → 536,096 | 0.999× [0.999, 1.047] | 542,315 → 525,186 | 0.969× [0.939, 1.003] | 126,634 |
| Scritture completate | op/s | 61,47 → 59,69 | 1.001× [0.955, 1.001] | 59,01 → 60,93 | 1.032× [0.997, 1.065] | 252,70 |
| Scrittura completata · frequenza di servizio | op/s | 61,48 → 59,88 | 1.004× [0.958, 1.004] | 59,01 → 61,15 | 1.036× [1.000, 1.066] | 252,84 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 74,937 → 81,188 | 1.082× [0.832, 1.921] | 91,625 → 101,896 | 1.134× [1.040, 161.787] | 4,770 |
| Lettura completata · P95 | ms | 61,739 → 65,049 | 1.054× [0.428, 4.823] | 31,921 → 32,415 | 1.015× [0.976, 3.869] | 0,012 |
| Lettura completata · minimo dei campioni | µs | 42,375 → 3,500 | 0.083× [0.065, 0.089] | 56,833 → 3,416 | 0.060× [0.055, 0.063] | 4,333 |
| Lettura completata · massimo dei campioni | ms | 117,040 → 435,036 | 3.390× [2.802, 3.957] | 280,098 → 328,035 | 1.171× [1.113, 1.410] | 0,037 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 16,085 → 16,993 | 1.000× [0.997, 1.057] | 16,996 → 16,504 | 0.971× [0.942, 1.037] | 3,948 |
| Scrittura completata · P95 | ms | 18,018 → 17,046 | 0.947× [0.944, 0.998] | 19,009 → 17,153 | 0.895× [0.725, 0.944] | 5,933 |
| Scrittura completata · minimo dei campioni | ms | 13,061 → 15,023 | 1.152× [0.938, 1.161] | 13,043 → 14,072 | 0.997× [0.995, 1.079] | 2,934 |
| Scrittura completata · massimo dei campioni | ms | 18,988 → 18,909 | 0.953× [0.901, 1.264] | 19,983 → 18,036 | 0.909× [0.852, 0.915] | 8,524 |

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
| Spazio allocato dal filesystem | MiB | 4,531 → 4,812 | 1.062× [1.013, 1.081] | 6,297 → 6,422 | 1.010× [1.010, 1.020] | 0,121 |
| File principale | MiB | 4,531 → 4,812 | 1.062× [1.013, 1.081] | 6,297 → 6,422 | 1.010× [1.010, 1.020] | 0,121 |
| Picco RSS | MiB | 10,188 → 10,234 | 1.002× [1.002, 1.008] | 12,109 → 12,250 | 1.014× [1.009, 1.034] | 6,984 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,793 → 1,688 | 0.942× [0.925, 0.987] | 1,290 → 1,265 | 0.990× [0.981, 0.990] | 3,645 |
| Potenza media attribuita | W | 0,0107 → 0,0077 | 0.693× [0.447, 1.073] | 0,0101 → 0,0090 | 0.931× [0.841, 1.793] | 0,0108 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 629 → 607 | 0.970× [0.922, 1.003] | 642 → 610 | 0.950× [0.926, 1.100] | 145 |
| CPU di sistema | ms | 26,886 → 25,553 | 0.950× [0.886, 1.211] | 25,600 → 25,549 | 0.998× [0.938, 1.012] | 6,236 |
| CPU totale | ms | 44,804 → 41,774 | 0.932× [0.911, 1.244] | 42,739 → 41,702 | 0.945× [0.932, 1.025] | 7,174 |
| CPU utente | ms | 17,301 → 16,446 | 0.951× [0.905, 1.298] | 17,063 → 16,335 | 0.957× [0.833, 1.045] | 0,956 |
| Occupazione CPU del processo | % | 8,35 → 7,79 | 0.933× [0.869, 1.245] | 7,94 → 7,94 | 0.992× [0.976, 1.021] | 5,58 |
| RSS corrente a fine telemetria | MiB | 9,984 → 10,016 | 1.005× [1.003, 1.006] | 11,875 → 12,047 | 1.013× [1.008, 1.033] | 6,938 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 15,609 → 15,156 | 1.001× [0.955, 1.001] | 14,982 → 15,471 | 1.032× [0.997, 1.065] | 3,486 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,567 → 4,043 | 0.726× [0.446, 1.072] | 5,546 → 4,709 | 0.902× [0.844, 1.684] | 1,389 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 54 → 51 | 0.944× [0.925, 1.037] | 53 → 49 | 0.980× [0.698, 1.000] | 4 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,188 → 10,234 | 1.002× [1.002, 1.008] | 12,109 → 12,250 | 1.014× [1.009, 1.034] | 6,984 |
| Intervallo wall della telemetria | ms | 520,545 → 536,096 | 0.999× [0.999, 1.047] | 542,315 → 525,186 | 0.969× [0.939, 1.003] | 126,634 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,110 |
| Operazioni completate (totale) | op/s | 236,37 → 236,82 | 1.023× [1.002, 1.032] | 239,02 → 238,45 | 0.998× [0.958, 1.030] | 1.021,23 |
| Operazioni completate, checkpoint finale incluso | op/s | 236,37 → 236,82 | 1.023× [1.002, 1.032] | 239,02 → 238,45 | 0.998× [0.958, 1.030] | 988,80 |
| Scritture completate, checkpoint finale incluso | op/s | 59,09 → 59,20 | 1.023× [1.002, 1.032] | 59,75 → 59,61 | 0.998× [0.958, 1.030] | 247,20 |
| Letture completate | op/s | 177,28 → 177,61 | 1.023× [1.002, 1.032] | 179,26 → 178,83 | 0.998× [0.958, 1.030] | 765,92 |
| Lettura completata · frequenza di servizio | op/s | 440,15 → 59,22 | 0.139× [0.128, 0.999] | 103,96 → 59,63 | 0.574× [0.124, 1.026] | 99.537,67 |
| Preparazione | ms | 34,738 → 32,974 | 0.954× [0.925, 1.018] | 61,810 → 61,135 | 0.960× [0.896, 0.996] | 19,347 |
| Durata totale del carico | ms | 541,530 → 540,499 | 0.978× [0.969, 0.998] | 535,523 → 536,810 | 1.002× [0.971, 1.043] | 125,339 |
| Scritture completate | op/s | 59,09 → 59,20 | 1.023× [1.002, 1.032] | 59,75 → 59,61 | 0.998× [0.958, 1.030] | 255,31 |
| Scrittura completata · frequenza di servizio | op/s | 59,66 → 59,32 | 1.025× [0.992, 1.035] | 59,76 → 59,78 | 1.000× [0.961, 1.019] | 255,48 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 56,584 → 84,062 | 1.486× [1.136, 1.729] | 67,812 → 110,792 | 1.634× [1.417, 3.252] | 6,875 |
| Lettura completata · P95 | ms | 1,828 → 100,044 | 54.714× [4.787, 74.496] | 32,441 → 67,902 | 2.098× [1.575, 4.403] | 0,026 |
| Lettura completata · minimo dei campioni | µs | 45,458 → 3,375 | 0.072× [0.058, 0.090] | 42,166 → 3,625 | 0.086× [0.079, 0.096] | 2,708 |
| Lettura completata · massimo dei campioni | ms | 66,637 → 186,976 | 2.951× [0.347, 3.572] | 410,838 → 102,109 | 0.363× [0.249, 1.239] | 0,037 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 16,988 → 16,995 | 0.999× [0.945, 1.001] | 16,989 → 16,990 | 1.000× [1.000, 1.062] | 3,975 |
| Scrittura completata · P95 | ms | 18,902 → 17,033 | 0.900× [0.744, 1.001] | 17,995 → 17,036 | 0.953× [0.853, 1.001] | 4,049 |
| Scrittura completata · minimo dei campioni | ms | 14,016 → 15,100 | 1.070× [1.047, 1.077] | 14,972 → 15,001 | 1.003× [0.941, 1.103] | 3,047 |
| Scrittura completata · massimo dei campioni | ms | 23,012 → 17,452 | 1.001× [0.740, 1.016] | 20,967 → 17,168 | 0.819× [0.711, 0.921] | 8,241 |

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
| Spazio allocato dal filesystem | MiB | 4,406 → 4,797 | 1.089× [0.987, 1.099] | 6,422 → 6,469 | 1.002× [0.993, 1.064] | 0,121 |
| File principale | MiB | 4,406 → 4,797 | 1.089× [0.987, 1.099] | 6,422 → 6,469 | 1.002× [0.993, 1.064] | 0,121 |
| Picco RSS | MiB | 10,141 → 10,641 | 1.046× [1.044, 1.051] | 12,250 → 12,844 | 1.052× [1.039, 1.163] | 7,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,844 → 1,694 | 0.919× [0.910, 1.013] | 1,265 → 1,256 | 0.998× [0.940, 1.007] | 3,645 |
| Potenza media attribuita | W | 0,0110 → 0,0097 | 0.848× [0.835, 0.967] | 0,0115 → 0,0108 | 0.863× [0.804, 1.099] | 0,0221 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 684 → 767 | 1.121× [1.078, 1.177] | 664 → 767 | 1.155× [1.100, 1.164] | 199 |
| CPU di sistema | ms | 27,527 → 29,158 | 1.067× [0.889, 1.115] | 26,507 → 29,501 | 1.113× [1.064, 1.141] | 5,504 |
| CPU totale | ms | 47,335 → 50,843 | 1.078× [0.935, 1.093] | 47,372 → 53,261 | 1.113× [1.101, 1.200] | 6,731 |
| CPU utente | ms | 20,190 → 21,648 | 1.064× [1.005, 1.093] | 20,448 → 24,118 | 1.179× [1.086, 1.282] | 1,186 |
| Occupazione CPU del processo | % | 8,82 → 9,41 | 1.095× [0.965, 1.102] | 8,63 → 9,88 | 1.134× [1.067, 1.197] | 5,37 |
| RSS corrente a fine telemetria | MiB | 9,938 → 10,172 | 1.025× [1.020, 1.025] | 11,953 → 12,406 | 1.037× [1.025, 1.162] | 7,156 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 15,004 → 15,032 | 1.023× [1.002, 1.032] | 15,172 → 15,136 | 0.998× [0.958, 1.030] | 3,522 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,888 → 5,280 | 0.822× [0.817, 0.965] | 5,953 → 5,811 | 0.900× [0.805, 1.068] | 2,814 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 63 → 72 | 1.238× [1.125, 1.373] | 65 → 86 | 1.299× [1.062, 1.686] | 9 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,141 → 10,641 | 1.046× [1.044, 1.051] | 12,250 → 12,844 | 1.052× [1.039, 1.163] | 7,250 |
| Intervallo wall della telemetria | ms | 541,530 → 540,499 | 0.978× [0.969, 0.998] | 535,523 → 536,810 | 1.002× [0.971, 1.043] | 125,339 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,008 |
| Operazioni completate (totale) | op/s | 476,48 → 474,52 | 0.996× [0.988, 1.028] | 473,66 → 477,26 | 1.012× [0.995, 1.025] | 2.069,20 |
| Operazioni completate, checkpoint finale incluso | op/s | 476,48 → 474,52 | 0.996× [0.988, 1.028] | 473,66 → 477,26 | 1.012× [0.995, 1.025] | 2.004,26 |
| Scritture completate, checkpoint finale incluso | op/s | 59,56 → 59,32 | 0.996× [0.988, 1.028] | 59,21 → 59,66 | 1.012× [0.995, 1.025] | 250,53 |
| Letture completate | op/s | 416,92 → 415,21 | 0.996× [0.988, 1.028] | 414,45 → 417,61 | 1.012× [0.995, 1.025] | 1.810,55 |
| Lettura completata · frequenza di servizio | op/s | 266,60 → 59,34 | 0.220× [0.075, 0.990] | 206,52 → 59,70 | 0.289× [0.210, 0.556] | 40.114,33 |
| Preparazione | ms | 35,107 → 34,005 | 0.969× [0.942, 0.972] | 58,155 → 63,943 | 1.131× [1.024, 1.189] | 22,257 |
| Durata totale del carico | ms | 537,271 → 539,491 | 1.004× [0.972, 1.012] | 540,473 → 536,390 | 0.988× [0.976, 1.005] | 123,720 |
| Scritture completate | op/s | 59,56 → 59,32 | 0.996× [0.988, 1.028] | 59,21 → 59,66 | 1.012× [0.995, 1.025] | 258,65 |
| Scrittura completata · frequenza di servizio | op/s | 60,91 → 59,44 | 0.992× [0.976, 1.031] | 59,22 → 59,78 | 1.017× [0.996, 1.029] | 258,89 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | ms | 0,048 → 0,209 | 4.103× [2.487, 336.113] | 0,077 → 15,931 | 214.053× [1.485, 232.008] | 0,016 |
| Lettura completata · P95 | ms | 16,492 → 67,012 | 4.063× [1.306, 5.254] | 35,250 → 50,979 | 1.192× [1.096, 2.407] | 0,078 |
| Lettura completata · P99 | ms | 96,358 → 101,953 | 1.058× [0.103, 6.246] | 132,911 → 83,938 | 0.388× [0.237, 2.409] | 0,124 |
| Lettura completata · minimo dei campioni | µs | 5,583 → 3,666 | 0.505× [0.077, 0.664] | 42,209 → 2,042 | 0.081× [0.048, 0.438] | 2,834 |
| Lettura completata · massimo dei campioni | ms | 116,050 → 136,031 | 1.318× [0.134, 2.517] | 141,257 → 113,866 | 0.468× [0.259, 2.369] | 0,145 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 16,967 → 16,989 | 1.001× [1.000, 1.007] | 16,987 → 16,957 | 1.001× [0.971, 1.059] | 3,966 |
| Scrittura completata · P95 | ms | 18,894 → 19,965 | 0.902× [0.839, 1.172] | 21,965 → 17,030 | 0.775× [0.772, 0.956] | 4,056 |
| Scrittura completata · minimo dei campioni | ms | 14,130 → 14,049 | 1.064× [0.935, 1.079] | 14,046 → 14,917 | 1.028× [0.999, 1.065] | 3,062 |
| Scrittura completata · massimo dei campioni | ms | 22,094 → 21,958 | 0.880× [0.771, 1.409] | 23,048 → 18,088 | 0.785× [0.742, 0.793] | 6,669 |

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
| Spazio allocato dal filesystem | MiB | 4,438 → 4,797 | 1.081× [0.984, 1.096] | 6,250 → 6,453 | 1.032× [0.988, 1.066] | 0,121 |
| File principale | MiB | 4,438 → 4,797 | 1.081× [0.984, 1.096] | 6,250 → 6,453 | 1.032× [0.988, 1.066] | 0,121 |
| Picco RSS | MiB | 10,312 → 11,281 | 1.094× [1.064, 1.107] | 12,547 → 13,922 | 1.112× [1.108, 1.114] | 7,812 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,831 → 1,694 | 0.925× [0.912, 1.016] | 1,300 → 1,259 | 0.969× [0.938, 1.012] | 3,645 |
| Potenza media attribuita | W | 0,0138 → 0,0137 | 1.012× [0.373, 1.230] | 0,0163 → 0,0209 | 1.236× [0.835, 1.282] | 0,0346 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 825 → 1.176 | 1.434× [1.347, 1.436] | 838 → 1.153 | 1.369× [1.344, 1.506] | 353 |
| CPU di sistema | ms | 29,494 → 39,616 | 1.343× [1.311, 1.446] | 30,666 → 38,703 | 1.272× [1.262, 1.370] | 8,415 |
| CPU totale | ms | 54,724 → 73,744 | 1.348× [1.322, 1.518] | 58,597 → 74,496 | 1.279× [1.271, 1.319] | 10,936 |
| CPU utente | ms | 25,230 → 34,128 | 1.353× [1.335, 1.611] | 27,931 → 35,793 | 1.281× [1.265, 1.286] | 2,521 |
| Occupazione CPU del processo | % | 9,99 → 13,59 | 1.359× [1.342, 1.500] | 10,72 → 13,80 | 1.310× [1.287, 1.312] | 8,72 |
| RSS corrente a fine telemetria | MiB | 9,953 → 10,375 | 1.042× [1.036, 1.049] | 11,984 → 13,016 | 1.090× [1.085, 1.096] | 7,656 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 15,123 → 15,061 | 0.996× [0.988, 1.028] | 15,033 → 15,148 | 1.012× [0.995, 1.025] | 3,568 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,496 → 7,374 | 0.984× [0.377, 1.235] | 8,933 → 11,234 | 1.207× [0.825, 1.289] | 4,239 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 87 → 114 | 1.310× [1.299, 1.425] | 86 → 148 | 1.721× [1.495, 1.800] | 20 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,312 → 11,281 | 1.094× [1.064, 1.107] | 12,547 → 13,922 | 1.112× [1.108, 1.114] | 7,812 |
| Intervallo wall della telemetria | ms | 537,271 → 539,491 | 1.004× [0.972, 1.012] | 540,473 → 536,390 | 0.988× [0.976, 1.005] | 123,720 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,476 |
| Operazioni completate (totale) | op/s | 119,26 → 119,84 | 1.005× [0.998, 1.009] | 118,66 → 119,89 | 1.010× [0.987, 1.027] | 509,11 |
| Operazioni completate, checkpoint finale incluso | op/s | 119,26 → 119,84 | 1.005× [0.998, 1.009] | 118,66 → 119,89 | 1.010× [0.987, 1.027] | 500,60 |
| Scritture completate, checkpoint finale incluso | op/s | 59,63 → 59,92 | 1.005× [0.998, 1.009] | 59,33 → 59,95 | 1.010× [0.987, 1.027] | 250,30 |
| Letture completate | op/s | 59,63 → 59,92 | 1.005× [0.998, 1.009] | 59,33 → 59,95 | 1.010× [0.987, 1.027] | 254,55 |
| Lettura completata · frequenza di servizio | op/s | 88,03 → 59,92 | 0.680× [0.267, 0.956] | 70,81 → 59,95 | 0.839× [0.011, 1.027] | 240.416,67 |
| Preparazione | ms | 26,322 → 28,120 | 1.049× [1.046, 1.117] | 44,232 → 46,247 | 1.052× [1.046, 1.062] | 13,675 |
| Durata totale del carico | s | 2,147 → 2,136 | 0.995× [0.991, 1.002] | 2,157 → 2,135 | 0.990× [0.974, 1.014] | 0,503 |
| Scritture completate | op/s | 59,63 → 59,92 | 1.005× [0.998, 1.009] | 59,33 → 59,95 | 1.010× [0.987, 1.027] | 254,55 |
| Scrittura completata · frequenza di servizio | op/s | 59,63 → 60,05 | 1.006× [1.000, 1.012] | 59,33 → 60,02 | 1.012× [0.990, 1.024] | 254,59 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 42,979 → 37,062 | 0.985× [0.620, 1.053] | 71,104 → 40,374 | 0.625× [0.438, 1.163] | 3,708 |
| Lettura completata · P95 | ms | 0,187 → 0,154 | 1.440× [0.009364, 267.487] | 0,156 → 30,903 | 301.560× [92.350, 506.611] | 0,006 |
| Lettura completata · P99 | ms | 149,281 → 288,113 | 1.930× [1.236, 4.237] | 16,647 → 557,847 | 41.511× [0.760, 4100.823] | 0,010 |
| Lettura completata · minimo dei campioni | µs | 33,584 → 1,709 | 0.059× [0.043, 0.072] | 35,417 → 1,500 | 0.042× [0.026, 0.069] | 3,458 |
| Lettura completata · massimo dei campioni | s | 1,217 → 0,994 | 1.120× [0.816, 2.918] | 1,018 → 0,948 | 0.931× [0.370, 69.687] | 0,0000304 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 16,988 → 16,985 | 1.000× [0.997, 1.000] | 16,985 → 16,989 | 1.000× [0.999, 1.001] | 3,993 |
| Scrittura completata · P95 | ms | 17,141 → 17,029 | 0.999× [0.944, 1.050] | 17,024 → 17,032 | 1.000× [0.896, 1.002] | 4,031 |
| Scrittura completata · P99 | ms | 20,900 → 18,002 | 0.858× [0.816, 0.951] | 22,994 → 17,166 | 0.761× [0.745, 1.000] | 7,767 |
| Scrittura completata · minimo dei campioni | ms | 14,009 → 13,880 | 0.988× [0.958, 1.069] | 14,004 → 13,949 | 1.000× [0.862, 1.068] | 2,940 |
| Scrittura completata · massimo dei campioni | ms | 22,104 → 22,741 | 1.035× [0.815, 1.044] | 24,020 → 23,985 | 0.959× [0.715, 1.037] | 7,802 |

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
| Spazio allocato dal filesystem | MiB | 13,516 → 14,656 | 1.084× [0.993, 1.106] | 14,906 → 14,859 | 1.002× [0.991, 1.151] | 0,020 |
| File principale | MiB | 13,516 → 14,203 | 1.051× [1.006, 1.102] | 14,250 → 14,438 | 1.016× [0.991, 1.144] | 0,020 |
| Picco RSS | MiB | 8,469 → 8,547 | 1.009× [1.007, 1.015] | 8,812 → 9 | 1.021× [1.016, 1.028] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,405 → 2,288 | 0.952× [0.908, 0.995] | 2,281 → 2,251 | 0.984× [0.874, 1.009] | 89,800 |
| Potenza media attribuita | W | 0,0110 → 0,0096 | 1.107× [0.855, 1.264] | 0,0078 → 0,0086 | 0.869× [0.648, 1.322] | 0,0104 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2.510 → 2.420 | 0.964× [0.948, 1.011] | 2.461 → 2.432 | 0.976× [0.951, 1.036] | 595 |
| CPU di sistema | ms | 97,885 → 92,867 | 0.917× [0.896, 1.003] | 101,882 → 98,763 | 0.922× [0.905, 1.014] | 27,376 |
| CPU totale | ms | 163,787 → 153,308 | 0.909× [0.874, 0.998] | 173,443 → 161,959 | 0.932× [0.887, 1.006] | 30,545 |
| CPU utente | ms | 65,902 → 60,441 | 0.898× [0.842, 0.990] | 71,237 → 63,196 | 0.947× [0.862, 0.993] | 3,246 |
| Occupazione CPU del processo | % | 7,63 → 7,28 | 0.918× [0.879, 0.996] | 7,98 → 7,58 | 0.919× [0.911, 1.016] | 6,12 |
| RSS corrente a fine telemetria | MiB | 8,250 → 8,297 | 1.008× [1.004, 1.019] | 8,625 → 8,781 | 1.018× [1.016, 1.018] | 6,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 32,500 → 32,500 | 1.000× [1.000, 1.000] | 32,500 → 32,500 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 15,141 → 15,214 | 1.005× [0.998, 1.009] | 15,065 → 15,221 | 1.010× [0.987, 1.027] | 3,488 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 23,088 → 20,488 | 1.102× [0.856, 1.253] | 16,481 → 18,342 | 0.880× [0.641, 1.287] | 5,155 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 57 → 54 | 1.038× [0.912, 1.053] | 57 → 57 | 1.000× [0.900, 1.018] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,469 → 8,547 | 1.009× [1.007, 1.015] | 8,812 → 9 | 1.021× [1.016, 1.028] | 6,859 |
| Intervallo wall della telemetria | s | 2,147 → 2,136 | 0.995× [0.991, 1.002] | 2,157 → 2,135 | 0.990× [0.974, 1.014] | 0,503 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 15,413 → 15,280 | 0.991× [0.900, 1.263] | 16,338 → 17,207 | 1.057× [0.888, 1.129] | 9,543 |
| Commit | ms | 15,413 → 15,280 | 0.991× [0.900, 1.263] | 16,338 → 17,207 | 1.057× [0.888, 1.129] | 3,553 |
| Caricamento con tutte le fasi previste | ms | 16,233 → 16,101 | 0.992× [0.891, 1.255] | 35,145 → 35,138 | 1.000× [0.945, 1.028] | 10,063 |
| Righe, tutte le fasi previste | righe/s | 61.604,3 → 62.106,5 | 1.008× [0.797, 1.123] | 28.453,7 → 28.459,6 | 1.000× [0.972, 1.059] | 99.369,4 |
| Consolidamento | ms | — | — | 18,897 → 17,958 | 0.953× [0.950, 0.997] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 346.836,85 → 297.035,58 | 0.990× [0.772, 1.009] | 306.880,26 → 298.507,46 | 0.978× [0.850, 1.908] | 230.308,61 |
| Caricamento durevole | ms | 16,233 → 16,101 | 0.992× [0.891, 1.255] | 17,266 → 18,088 | 1.048× [0.889, 1.119] | 10,063 |
| Righe durevoli | righe/s | 61.604,3 → 62.106,5 | 1.008× [0.797, 1.123] | 57.918,1 → 55.285,3 | 0.955× [0.893, 1.124] | 99.369,4 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 43.827,36 → 36.574,30 | 0.872× [0.771, 0.932] | 39.369,77 → 44.826,16 | 1.138× [1.031, 1.154] | 48.308,71 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 249.975,00 → 231.663,81 | 0.835× [0.821, 1.029] | 278.427,44 → 194.174,76 | 0.862× [0.411, 1.186] | 24.921,99 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 168.537,43 → 127.113,26 | 0.746× [0.719, 0.872] | 159.790,36 → 154.040,48 | 1.026× [0.782, 1.130] | 6.569,59 |
| Caricamento SQL | µs | 819,250 → 889,209 | 1.002× [0.775, 1.111] | 980,375 → 917,250 | 0.909× [0.878, 0.965] | 520,500 |
| Righe caricate | righe/s | 1.220.628,6 → 1.124.595,0 | 0.998× [0.900, 1.290] | 1.020.017,9 → 1.090.215,3 | 1.100× [1.036, 1.139] | 1.921.229,6 |
| Apertura e DDL | ms | 24,798 → 25,830 | 1.052× [0.949, 1.082] | 25,841 → 25,480 | 0.986× [0.926, 1.012] | 10,277 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 485.908,65 → 372.689,33 | 0.849× [0.588, 0.870] | 474.338,30 → 487.852,47 | 0.980× [0.937, 1.045] | 196.401,92 |
| Riapertura | ms | 3,839 → 3,736 | 1.249× [0.973, 1.367] | 3,914 → 3,605 | 1.010× [0.921, 1.017] | 0,736 |
| Transazione con rollback | µs | 40,292 → 50,458 | 1.098× [0.975, 1.372] | 45,167 → 49 | 1.085× [0.987, 1.346] | 15,875 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 74.906,37 → 57.664,81 | 0.795× [0.770, 0.843] | 83.682,01 → 75.614,37 | 0.939× [0.881, 1.108] | 29.666,20 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 76,208 → 84 | 0.926× [0.736, 1.258] | 113,167 → 80,084 | 0.922× [0.704, 0.940] | 15,792 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,167 → 1,458 | 1.206× [1.107, 1.285] | 1,292 → 1,375 | 1.064× [1.000, 1.270] | 4,042 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,125 → 1,292 | 1.107× [1.037, 1.292] | 1,042 → 1,208 | 1.159× [1.111, 1.208] | 3,791 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 9,375 → 10,958 | 0.960× [0.953, 1.275] | 10,834 → 10,833 | 0.912× [0.598, 1.000] | 5,834 |
| Equi-JOIN · prima chiamata | µs | 83,667 → 84,375 | 1.115× [0.998, 1.226] | 80,250 → 73,750 | 0.923× [0.878, 0.940] | 42 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 19,667 → 24,291 | 1.235× [1.039, 1.250] | 21,625 → 21,333 | 0.964× [0.948, 1.189] | 19,500 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14,959 → 18,250 | 1.131× [1.063, 1.352] | 17,667 → 15,417 | 0.995× [0.792, 1.014] | 17,500 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 34,750 → 39,917 | 1.149× [0.982, 1.488] | 40,875 → 31,459 | 0.729× [0.714, 0.885] | 27,250 |
| SUM filtrata · prima chiamata | µs | 145,791 → 168,250 | 1.003× [0.810, 1.224] | 204,875 → 195,667 | 0.930× [0.911, 1.290] | 50,375 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,959 → 2,541 | 1.149× [1.051, 1.382] | 2 → 2,125 | 1.042× [0.965, 1.109] | 39,833 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,916 → 2,084 | 1.044× [1.021, 1.204] | 1,792 → 1,875 | 1.023× [0.981, 1.046] | 39,334 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 9,417 → 9,875 | 0.951× [0.950, 1.063] | 10 → 15,959 | 1.223× [0.765, 3.508] | 41,833 |
| GROUP BY COUNT · prima chiamata | µs | 239,958 → 306,208 | 1.245× [1.095, 1.276] | 259,291 → 280,333 | 1.074× [1.032, 1.109] | 178,459 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 4 → 7,292 | 1.250× [0.953, 1.842] | 4,458 → 4,042 | 0.991× [0.577, 1.215] | 149,750 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 3,500 → 4,167 | 1.175× [1.053, 1.250] | 3,417 → 3,375 | 0.988× [0.958, 1.039] | 147,875 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 10,750 → 13,500 | 1.493× [1.137, 1.713] | 12,667 → 13 | 0.908× [0.812, 1.324] | 162,792 |
| Ricerca puntuale · prima chiamata | µs | 58,666 → 76,709 | 1.154× [0.942, 1.409] | 98,334 → 119,959 | 1.224× [1.220, 1.571] | 9,750 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,458 → 1,708 | 1.105× [1.057, 1.171] | 1,333 → 1,375 | 1.069× [1.001, 1.100] | 4,875 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,291 → 1,542 | 1.187× [1.162, 1.234] | 1,208 → 1,291 | 1.035× [1.027, 1.069] | 4,625 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,541 → 6,625 | 1.239× [1.144, 2.337] | 5,167 → 4,750 | 0.958× [0.919, 1.106] | 6,166 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 85,583 → 90,750 | 1.060× [0.970, 1.208] | 123,667 → 119,375 | 0.966× [0.947, 1.014] | 41,042 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 12,042 → 15,792 | 1.370× [1.044, 1.553] | 10,750 → 12,584 | 0.903× [0.855, 1.411] | 32,792 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 9,625 → 11,625 | 1.077× [1.056, 1.284] | 8,500 → 8,625 | 0.995× [0.986, 1.025] | 29,291 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 21,750 → 27,375 | 1.326× [1.259, 1.558] | 16,750 → 20,291 | 1.154× [0.813, 1.227] | 38,917 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 352 → 352 | 1.000× [1.000, 1.000] | 656 → 656 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 7,406 → 7,516 | 1.015× [1.008, 1.021] | 7,391 → 7,531 | 1.017× [1.013, 1.019] | 6,609 |
| Picco RSS, consolidamento | MiB | — | — | 7,828 → 7,875 | 1.006× [0.998, 1.012] | — |
| Picco RSS, caricamento sql | MiB | 6,875 → 6,969 | 1.014× [1.009, 1.018] | 6,875 → 7,016 | 1.020× [1.009, 1.020] | 6,609 |
| File principale | KiB | 352 → 352 | 1.000× [1.000, 1.000] | 656 → 656 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 360,45 → 360,45 | 1.000× [1.000, 1.000] | 671,74 → 671,74 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,375 → 6,422 | 1.007× [1.007, 1.007] | 6,375 → 6,422 | 1.007× [1.007, 1.007] | 6,500 |
| Picco RSS | MiB | 8,234 → 8,453 | 1.023× [1.019, 1.027] | 8,750 → 9 | 1.027× [1.016, 1.036] | 6,875 |
| Picco RSS, riapertura | MiB | 8,234 → 8,453 | 1.023× [1.019, 1.027] | 8,750 → 9 | 1.027× [1.014, 1.036] | 6,875 |
| Picco RSS, transazione con rollback | MiB | 8,219 → 8,422 | 1.023× [1.021, 1.027] | 8,750 → 8,891 | 1.020× [1.011, 1.027] | 6,844 |
| RSS corrente | MiB | 8,234 → 8,453 | 1.023× [1.019, 1.027] | 8,750 → 9 | 1.027× [1.016, 1.036] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,216 → 2,216 | 1.000× [1.000, 1.000] | 2,274 → 2,274 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 33,280 → 33,280 | 1.000× [1.000, 1.000] | 63,659 → 63,659 | 1.000× [1.000, 1.000] | 6,144 |
| Potenza media attribuita | W | 0,2172 → 0,2015 | 0.960× [0.873, 1.281] | 0,1688 → 0,1647 | 0.999× [0.976, 1.014] | 0,4139 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 45 → 45 | 1.000× [0.938, 1.093] | 65 → 65 | 0.985× [0.970, 1.015] | 21 |
| CPU totale per riga logica del carico | ns/riga | 5.148 → 5.809 | 1.021× [0.886, 1.142] | 8.700 → 8.650 | 0.990× [0.923, 0.994] | 5.043 |
| CPU di sistema | ms | 3,333 → 3,693 | 1.027× [0.847, 1.110] | 5,718 → 5,694 | 0.994× [0.899, 0.996] | 2,458 |
| CPU totale | ms | 5,148 → 5,809 | 1.021× [0.886, 1.142] | 8,700 → 8,650 | 0.990× [0.923, 0.994] | 5,043 |
| CPU utente | ms | 1,815 → 2,116 | 1.010× [0.969, 1.204] | 2,979 → 2,922 | 0.981× [0.968, 0.991] | 2,587 |
| Occupazione CPU del processo | % | 11,28 → 11,35 | 0.975× [0.929, 1.006] | 12,81 → 13,05 | 1.007× [0.928, 1.019] | 22,35 |
| RSS corrente a fine telemetria | MiB | 8,234 → 8,453 | 1.023× [1.019, 1.027] | 8,750 → 9 | 1.027× [1.016, 1.036] | 6,859 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 0,762 → 0,762 | 1.000× [1.000, 1.000] | 1,457 → 1,457 | 1.000× [1.000, 1.000] | 0,141 |
| Velocità di scrittura attribuita | MiB/s | 16,594 → 15,842 | 0.955× [0.881, 1.048] | 21,693 → 21,953 | 1.013× [1.006, 1.030] | 6,231 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,863 → 9,778 | 1.006× [0.991, 1.222] | 11,067 → 10,697 | 0.970× [0.963, 1.008] | 9,340 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.863,21 → 9.778,34 | 1.006× [0.991, 1.222] | 11.067,43 → 10.696,98 | 0.970× [0.963, 1.008] | 9.339,86 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 183 → 196 | 1.060× [1.048, 1.071] | 216 → 231 | 1.064× [1.037, 1.090] | 101 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,234 → 8,453 | 1.023× [1.019, 1.027] | 8,750 → 9 | 1.027× [1.016, 1.036] | 6,875 |
| Intervallo wall della telemetria | ms | 45,902 → 48,082 | 1.047× [0.954, 1.136] | 67,167 → 66,370 | 0.987× [0.971, 0.994] | 22,568 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 19,448 → 20,445 | 1.076× [1.041, 1.104] | 20,434 → 20,349 | 0.893× [0.868, 0.996] | 7,506 |
| Commit | ms | 19,448 → 20,445 | 1.076× [1.041, 1.104] | 20,434 → 20,349 | 0.893× [0.868, 0.996] | 3,387 |
| Caricamento con tutte le fasi previste | ms | 22,283 → 23,321 | 1.067× [1.045, 1.090] | 49,322 → 47,465 | 0.957× [0.925, 0.979] | 12,125 |
| Righe, tutte le fasi previste | righe/s | 448.779,3 → 428.788,9 | 0.937× [0.918, 0.957] | 202.750,8 → 210.681,4 | 1.045× [1.021, 1.082] | 824.713,9 |
| Consolidamento | ms | — | — | 25,034 → 24,885 | 0.965× [0.962, 0.996] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 425.495,70 → 396.008,24 | 0.928× [0.825, 0.934] | 300.733,79 → 363.636,36 | 1.239× [0.772, 1.258] | 212.008,14 |
| Caricamento durevole | ms | 22,283 → 23,321 | 1.067× [1.045, 1.090] | 23,291 → 23,248 | 0.913× [0.886, 0.998] | 12,125 |
| Righe durevoli | righe/s | 448.779,3 → 428.788,9 | 0.937× [0.918, 0.957] | 429.348,9 → 430.139,1 | 1.095× [1.002, 1.128] | 824.713,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 49.221,32 → 53.570,47 | 1.088× [0.878, 1.119] | 54.052,89 → 51.768,94 | 0.958× [0.892, 1.119] | 50.104,22 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 266.652,45 → 245.893,58 | 1.030× [0.771, 1.163] | 272.123,65 → 315.796,12 | 1.054× [0.879, 1.185] | 3.349,99 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 200.000 → 185.473,70 | 0.927× [0.689, 1.708] | 237.608,71 → 168.531,75 | 0.756× [0.690, 0.786] | 786,24 |
| Caricamento SQL | ms | 2,883 → 2,933 | 1.009× [0.997, 1.070] | 2,829 → 2,899 | 1.037× [1.015, 1.053] | 4,694 |
| Righe caricate | righe/s | 3.468.108,7 → 3.409.429,5 | 0.991× [0.934, 1.003] | 3.534.870,4 → 3.449.117,9 | 0.965× [0.950, 0.985] | 2.130.568,5 |
| Apertura e DDL | ms | 24,068 → 26,405 | 1.097× [1.007, 1.148] | 25,469 → 25,006 | 0.997× [0.925, 1.114] | 9,320 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 504.184,73 → 521.757,28 | 0.987× [0.882, 1.155] | 412.405,15 → 425.531,91 | 1.016× [0.768, 1.085] | 222.637,81 |
| Riapertura | ms | 4,426 → 4,438 | 0.999× [0.978, 1.003] | 4,112 → 3,944 | 0.959× [0.764, 1.158] | 0,711 |
| Transazione con rollback | µs | 36,917 → 43,708 | 1.176× [1.102, 1.184] | 39,250 → 42,792 | 1.107× [0.986, 1.204] | 35,583 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 83.391,71 → 78.176,30 | 0.926× [0.847, 1.051] | 82.645,99 → 83.860,26 | 1.024× [0.993, 1.029] | 32.976,09 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 67,541 → 65,042 | 0.992× [0.936, 1.053] | 69,125 → 70,333 | 1.017× [0.977, 1.090] | 17,584 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,125 → 1,167 | 1.036× [1.000, 1.037] | 1,166 → 1,208 | 0.961× [0.879, 1.214] | 4,375 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 → 1 | 1.143× [0.953, 1.251] | 0,875 → 0,958 | 1.048× [0.921, 1.150] | 3,959 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 7,583 → 7,959 | 1.055× [1.049, 1.098] | 8,459 → 9,125 | 1.074× [0.752, 1.079] | 6,334 |
| Equi-JOIN · prima chiamata | µs | 70,583 → 68,375 | 0.969× [0.889, 1.029] | 72,541 → 69,500 | 0.964× [0.931, 0.988] | 36,667 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,333 → 18,250 | 1.058× [0.871, 1.084] | 16,625 → 17,833 | 1.135× [0.988, 1.258] | 20,833 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,541 → 13,458 | 1.003× [0.963, 1.006] | 13,209 → 13,916 | 1.035× [0.997, 1.222] | 15,541 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 30,292 → 30,834 | 0.912× [0.865, 1.023] | 30,625 → 26,708 | 0.910× [0.694, 0.973] | 21,958 |
| SUM filtrata · prima chiamata | ms | 0,934 → 0,937 | 1.007× [0.998, 1.013] | 1,103 → 1,135 | 1.030× [0.986, 1.032] | 0,311 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,792 → 1,875 | 1.046× [0.849, 2.093] | 1,833 → 1,709 | 0.909× [0.483, 0.977] | 297,959 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,584 → 1,666 | 1.052× [0.834, 1.139] | 1,625 → 1,500 | 0.923× [0.875, 1.082] | 297,750 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 11,166 → 8,500 | 0.974× [0.549, 0.976] | 7,041 → 9,125 | 1.369× [0.735, 1.521] | 300,584 |
| GROUP BY COUNT · prima chiamata | ms | 1,685 → 1,792 | 1.060× [1.044, 1.063] | 1,861 → 1,960 | 1.060× [1.044, 1.067] | 1,370 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,005 | 1.628× [0.493, 1.757] | 0,003 → 0,004 | 1.407× [1.261, 1.414] | 1,268 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.123× [0.812, 1.191] | 0,003 → 0,003 | 1.070× [1.064, 1.188] | 1,261 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,010 → 0,010 | 0.838× [0.711, 1.251] | 0,008 → 0,011 | 1.351× [1.123, 1.385] | 1,292 |
| Ricerca puntuale · prima chiamata | µs | 58,625 → 58,875 | 1.001× [0.967, 1.060] | 83,333 → 98,500 | 1.205× [1.182, 1.205] | 10,209 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,209 → 1,250 | 1.034× [0.934, 1.034] | 1,250 → 1,250 | 1.035× [0.968, 1.333] | 4,250 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,125 → 1,125 | 1.039× [0.931, 1.074] | 1,083 → 1,167 | 1.078× [0.963, 1.121] | 3,959 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,041 → 4,625 | 1.000× [0.820, 1.207] | 7,458 → 6,792 | 0.930× [0.886, 1.179] | 5,583 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 76,542 → 71,292 | 0.912× [0.892, 0.987] | 108,417 → 106,542 | 1.008× [0.958, 1.055] | 39,250 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 10,041 → 11,250 | 1.133× [0.934, 1.299] | 11,584 → 10,916 | 0.981× [0.819, 1.065] | 30,333 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,375 → 8,875 | 1.020× [0.951, 1.116] | 8,667 → 8,708 | 0.943× [0.937, 1.015] | 26,125 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 17,208 → 18,625 | 1.093× [0.912, 1.157] | 17,916 → 17,541 | 0.979× [0.936, 1.200] | 35,958 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,406 → 1,406 | 1.000× [1.000, 1.000] | 3,094 → 3,094 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 9,156 → 9,234 | 1.009× [1.007, 1.010] | 9,141 → 9,234 | 1.010× [1.009, 1.012] | 6,750 |
| Picco RSS, consolidamento | MiB | — | — | 11,125 → 11,172 | 1.006× [1.004, 1.008] | — |
| Picco RSS, caricamento sql | MiB | 6,984 → 7,062 | 1.011× [1.009, 1.011] | 6,969 → 7,047 | 1.011× [1.007, 1.011] | 6,750 |
| File principale | MiB | 1,406 → 1,406 | 1.000× [1.000, 1.000] | 3,094 → 3,094 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 147,46 → 147,46 | 1.000× [1.000, 1.000] | 324,40 → 324,40 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,375 → 6,422 | 1.007× [1.007, 1.007] | 6,375 → 6,422 | 1.007× [1.007, 1.007] | 6,500 |
| Picco RSS | MiB | 10,031 → 10,172 | 1.014× [1.014, 1.020] | 12,047 → 12,266 | 1.016× [1.013, 1.026] | 7,328 |
| Picco RSS, riapertura | MiB | 10,031 → 10,172 | 1.014× [1.014, 1.020] | 12,047 → 12,250 | 1.016× [1.012, 1.025] | 7,250 |
| Picco RSS, transazione con rollback | MiB | 10,016 → 10,141 | 1.012× [1.012, 1.019] | 12,031 → 12,219 | 1.016× [1.010, 1.022] | 7,234 |
| RSS corrente | MiB | 10,031 → 10,172 | 1.014× [1.014, 1.020] | 12,047 → 12,266 | 1.016× [1.013, 1.026] | 7,328 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,372 → 2,372 | 1.000× [1.000, 1.000] | 2,347 → 2,347 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 14,575 → 14,575 | 1.000× [1.000, 1.000] | 31,727 → 31,727 | 1.000× [1.000, 1.000] | 1,502 |
| Potenza media attribuita | W | 0,3655 → 0,3430 | 0.931× [0.930, 0.960] | 0,3732 → 0,3779 | 1.049× [1.012, 1.050] | 0,8838 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 48 → 48 | 1.000× [0.959, 1.000] | 71 → 72 | 1.000× [0.937, 1.014] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.258,10 → 1.272 | 1.008× [1.002, 1.013] | 2.122,40 → 2.146,90 | 1.003× [1.003, 1.012] | 1.812,40 |
| CPU di sistema | ms | 5,154 → 5,099 | 0.997× [0.989, 1.005] | 8,454 → 8,525 | 1.011× [0.994, 1.012] | 2,972 |
| CPU totale | ms | 12,581 → 12,720 | 1.008× [1.002, 1.013] | 21,224 → 21,469 | 1.003× [1.003, 1.012] | 18,124 |
| CPU utente | ms | 7,513 → 7,586 | 1.018× [1.005, 1.022] | 12,886 → 12,915 | 1.009× [0.998, 1.011] | 15,083 |
| Occupazione CPU del processo | % | 23,25 → 21,85 | 0.936× [0.934, 0.969] | 25,86 → 26,30 | 1.040× [1.017, 1.041] | 55,77 |
| RSS corrente a fine telemetria | MiB | 10,031 → 10,172 | 1.014× [1.014, 1.020] | 12,047 → 12,266 | 1.016× [1.013, 1.026] | 7,312 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,336 → 3,336 | 1.000× [1.000, 1.000] | 7,262 → 7,262 | 1.000× [1.000, 1.000] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 61,079 → 57,305 | 0.933× [0.924, 0.961] | 88,479 → 89,130 | 1.037× [1.006, 1.038] | 10,578 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,831 → 19,928 | 0.999× [0.998, 1.007] | 30,428 → 30,786 | 1.012× [1.007, 1.012] | 28,722 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.983,08 → 1.992,75 | 0.999× [0.998, 1.007] | 3.042,79 → 3.078,57 | 1.012× [1.007, 1.012] | 2.872,23 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 298 → 306 | 1.027× [1.027, 1.041] | 427 → 440 | 1.026× [1.021, 1.045] | 130 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 10,031 → 10,172 | 1.014× [1.014, 1.020] | 12,047 → 12,266 | 1.016× [1.013, 1.026] | 7,328 |
| Intervallo wall della telemetria | ms | 54,617 → 58,213 | 1.072× [1.041, 1.082] | 82,072 → 81,473 | 0.964× [0.963, 0.994] | 32,497 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 26,121 → 25,805 | 0.982× [0.964, 1.004] | 25,131 → 25,172 | 1.026× [0.887, 1.043] | 12,778 |
| Commit | ms | 26,121 → 25,805 | 0.982× [0.964, 1.004] | 25,131 → 25,172 | 1.026× [0.887, 1.043] | 6,950 |
| Caricamento con tutte le fasi previste | ms | 55,793 → 55,899 | 1.018× [0.983, 1.020] | 92,789 → 93,955 | 1.013× [0.968, 1.043] | 43,023 |
| Righe, tutte le fasi previste | righe/s | 179.233,3 → 178.893,0 | 0.982× [0.980, 1.017] | 107.770,9 → 106.434,3 | 0.988× [0.958, 1.033] | 232.433,1 |
| Consolidamento | ms | — | — | 37,004 → 37,996 | 1.005× [0.997, 1.027] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 568.634,14 → 526.426,62 | 0.939× [0.798, 0.973] | 425.531,91 → 401.348,53 | 1.000× [0.916, 1.090] | 76.528,66 |
| Caricamento durevole | ms | 55,793 → 55,899 | 1.018× [0.983, 1.020] | 54,976 → 55,940 | 1.018× [0.949, 1.055] | 43,023 |
| Righe durevoli | righe/s | 179.233,3 → 178.893,0 | 0.982× [0.980, 1.017] | 181.896,0 → 178.762,2 | 0.983× [0.948, 1.054] | 232.433,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 57.415,83 → 53.933,36 | 0.938× [0.921, 0.939] | 56.550,21 → 49.504,46 | 0.874× [0.635, 0.895] | 54.545,26 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 297.743,11 → 264.326,50 | 0.899× [0.809, 1.095] | 378.501,14 → 348.820,99 | 0.922× [0.819, 1.104] | 3.145,23 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 254.245,91 → 205.128,21 | 0.803× [0.734, 1.120] | 254.258,84 → 257.506,31 | 1.015× [0.965, 3.485] | 764,71 |
| Caricamento SQL | ms | 29,873 → 30,595 | 1.031× [1.000, 1.052] | 29,846 → 30,308 | 1.011× [1.007, 1.064] | 30,069 |
| Righe caricate | righe/s | 334.751,4 → 326.851,2 | 0.970× [0.950, 1.000] | 335.057,5 → 329.944,1 | 0.989× [0.939, 0.993] | 332.563,8 |
| Apertura e DDL | ms | 24,936 → 25,500 | 1.009× [0.799, 1.042] | 25,486 → 25,826 | 1.013× [0.940, 1.079] | 10,115 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 296.296,30 → 278.442,95 | 0.898× [0.863, 1.141] | 262.013,31 → 299.239,93 | 1.128× [1.060, 1.170] | 46.154,41 |
| Riapertura | ms | 3,677 → 3,529 | 0.923× [0.766, 0.967] | 4,986 → 4,769 | 0.978× [0.748, 0.981] | 0,714 |
| Transazione con rollback | µs | 46,458 → 50,250 | 1.086× [1.014, 1.092] | 47,959 → 53,291 | 1.145× [1.064, 1.187] | 18,750 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.755,85 → 26.572,14 | 0.993× [0.968, 1.022] | 27.946,08 → 25.745,46 | 0.937× [0.910, 0.940] | 7.277,14 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 82,500 → 83,209 | 1.048× [0.993, 1.073] | 92,750 → 97,708 | 1.042× [1.002, 1.223] | 26,292 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,083 → 1,208 | 1.111× [1.000, 1.159] | 1,291 → 1,333 | 1.033× [0.523, 1.033] | 12,875 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,833 → 0,875 | 1.106× [0.908, 1.251] | 0,958 → 0,916 | 1.000× [0.913, 1.041] | 12,042 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,667 → 4,875 | 1.045× [1.045, 1.095] | 5,417 → 5,375 | 0.930× [0.908, 1.024] | 14,500 |
| Equi-JOIN · prima chiamata | µs | 73,125 → 70,583 | 0.965× [0.858, 1.080] | 72,041 → 73,250 | 0.962× [0.943, 1.025] | 38,125 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,084 → 18,500 | 1.238× [1.230, 1.325] | 16 → 19,625 | 1.233× [1.227, 1.239] | 17,792 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,042 → 13,458 | 1.019× [1.013, 1.042] | 12,959 → 13,208 | 1.032× [1.003, 1.033] | 15,459 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 28,792 → 27,375 | 0.986× [0.893, 0.991] | 28,583 → 31,666 | 1.108× [1.103, 2.095] | 21,541 |
| SUM filtrata · prima chiamata | ms | 1,457 → 1,461 | 1.004× [0.993, 1.009] | 1,046 → 1,036 | 0.998× [0.958, 1.010] | 0,330 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,792 | 1.049× [0.886, 1.143] | 1,625 → 1,791 | 1.048× [1.025, 1.103] | 318 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,500 → 1,500 | 1.000× [0.945, 1.000] | 1,500 → 1,583 | 1.083× [0.895, 1.085] | 316,125 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 9,709 → 10,416 | 1.033× [0.888, 1.177] | 6,584 → 7,083 | 1.076× [0.859, 1.377] | 319,709 |
| GROUP BY COUNT · prima chiamata | ms | 2,254 → 2,350 | 1.047× [1.043, 1.049] | 1,840 → 1,950 | 1.054× [1.039, 1.068] | 1,343 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,004 | 1.284× [1.000, 1.746] | 0,003 → 0,003 | 0.943× [0.918, 1.000] | 1,307 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.032× [0.968, 1.106] | 0,003 → 0,003 | 1.015× [0.985, 1.048] | 1,299 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 → 0,009 | 1.112× [0.800, 1.236] | 0,008 → 0,008 | 0.979× [0.134, 1.135] | 1,320 |
| Ricerca puntuale · prima chiamata | µs | 60,417 → 64,875 | 1.074× [1.039, 1.147] | 237,917 → 248,834 | 1.046× [1.036, 1.060] | 34 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,291 → 2,291 | 1.057× [0.852, 1.946] | 2,500 → 2,292 | 0.946× [0.859, 0.950] | 21,125 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,083 | 1.000× [0.980, 1.040] | 2 → 2,125 | 1.062× [1.000, 1.085] | 18,208 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,875 → 6,042 | 0.947× [0.707, 1.273] | 6,583 → 7,500 | 1.082× [1.050, 1.154] | 26,083 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 170,667 → 166,792 | 0.952× [0.915, 1.007] | 421,708 → 445,542 | 1.057× [0.984, 1.162] | 171,583 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 34,625 → 34,625 | 1.002× [0.989, 1.007] | 31,833 → 35,583 | 1.130× [1.055, 1.170] | 138,375 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 32,292 → 32,291 | 1.000× [0.953, 1.037] | 31,542 → 32,500 | 1.034× [1.021, 1.037] | 135,416 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 47,125 → 53,416 | 1.065× [1.051, 1.156] | 51,083 → 54,875 | 1.074× [1.045, 1.098] | 140,667 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 3,781 → 3,781 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 16,641 → 16,734 | 1.006× [1.002, 1.007] | 16,656 → 16,703 | 1.003× [1.003, 1.006] | 7,969 |
| Picco RSS, consolidamento | MiB | — | — | 17,266 → 17,266 | 1.000× [0.998, 1.001] | — |
| Picco RSS, caricamento sql | MiB | 7,484 → 7,547 | 1.006× [1.000, 1.008] | 7,484 → 7,531 | 1.006× [1.004, 1.010] | 7,969 |
| File principale | MiB | 3,781 → 3,781 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 396,49 → 396,49 | 1.000× [1.000, 1.000] | 838,86 → 838,86 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,422 → 6,453 | 1.005× [1.005, 1.005] | 6,406 → 6,469 | 1.007× [1.005, 1.010] | 6,531 |
| Picco RSS | MiB | 17,672 → 17,953 | 1.015× [1.014, 1.016] | 18,844 → 19,031 | 1.011× [1.008, 1.013] | 8,781 |
| Picco RSS, riapertura | MiB | 17,672 → 17,953 | 1.015× [1.014, 1.016] | 18,844 → 19,031 | 1.011× [1.008, 1.013] | 8,688 |
| Picco RSS, transazione con rollback | MiB | 17,656 → 17,922 | 1.014× [1.013, 1.015] | 18,844 → 19,016 | 1.011× [1.007, 1.012] | 8,672 |
| RSS corrente | MiB | 17,672 → 17,953 | 1.015× [1.014, 1.016] | 18,844 → 19,031 | 1.011× [1.008, 1.013] | 8,781 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,753 → 2,753 | 1.000× [1.000, 1.000] | 3,243 → 3,215 | 0.992× [0.992, 0.992] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,548 → 4,548 | 1.000× [1.000, 1.000] | 11,334 → 11,238 | 0.992× [0.992, 0.992] | 0,828 |
| Potenza media attribuita | W | 0,7059 → 0,7024 | 1.021× [0.987, 1.060] | 0,6536 → 0,6421 | 0.982× [0.968, 1.031] | 1,0324 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 54 → 55 | 1.019× [1.000, 1.019] | 90 → 92 | 1.022× [0.957, 1.034] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.490,40 → 4.579,40 | 1.022× [0.994, 1.038] | 6.238,40 → 6.277,80 | 1.006× [0.994, 1.035] | 4.808,60 |
| CPU di sistema | ms | 9,893 → 9,977 | 1.008× [0.992, 1.029] | 18,526 → 18,671 | 1.010× [0.980, 1.049] | 6,337 |
| CPU totale | ms | 44,904 → 45,794 | 1.022× [0.994, 1.038] | 62,384 → 62,778 | 1.006× [0.994, 1.035] | 48,086 |
| CPU utente | ms | 35,011 → 35,676 | 1.019× [0.995, 1.046] | 44,092 → 44,072 | 1.005× [1.000, 1.030] | 41,700 |
| Occupazione CPU del processo | % | 50,05 → 51,76 | 1.014× [0.999, 1.101] | 49,13 → 49,18 | 1.001× [0.991, 1.029] | 73,51 |
| RSS corrente a fine telemetria | MiB | 17,672 → 17,953 | 1.015× [1.014, 1.016] | 18,844 → 19,031 | 1.011× [1.008, 1.013] | 8,766 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 10,410 → 10,410 | 1.000× [1.000, 1.000] | 25,941 → 25,723 | 0.992× [0.992, 0.992] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 116,223 → 115,591 | 1.020× [0.978, 1.060] | 204,479 → 199,639 | 0.976× [0.959, 1.027] | 28,909 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 63,248 → 63,449 | 1.001× [1.000, 1.010] | 82,919 → 82,879 | 0.998× [0.995, 1.001] | 67,622 |
| Energia attribuita per riga logica del carico | nJ/riga | 6.324,77 → 6.344,89 | 1.001× [1.000, 1.010] | 8.291,92 → 8.287,93 | 0.998× [0.995, 1.001] | 6.762,24 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 787 → 805 | 1.020× [1.019, 1.023] | 862 → 873 | 1.014× [1.010, 1.017] | 223 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 17,672 → 17,953 | 1.015× [1.014, 1.016] | 18,844 → 19,031 | 1.011× [1.008, 1.013] | 8,781 |
| Intervallo wall della telemetria | ms | 89,570 → 90,060 | 0.980× [0.943, 1.023] | 126,866 → 128,846 | 1.016× [0.965, 1.034] | 65,534 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 119,386 → 109,070 | 0.914× [0.892, 0.944] | 123,566 → 107,242 | 0.875× [0.716, 0.908] | 33,637 |
| Commit | ms | 119,386 → 109,070 | 0.914× [0.892, 0.944] | 123,566 → 107,242 | 0.875× [0.716, 0.908] | 12,532 |
| Caricamento con tutte le fasi previste | ms | 405,281 → 403,013 | 0.995× [0.973, 1.021] | 631,820 → 600,761 | 0.951× [0.918, 0.990] | 352,212 |
| Righe, tutte le fasi previste | righe/s | 246.742,6 → 248.130,7 | 1.005× [0.979, 1.028] | 158.272,8 → 166.455,6 | 1.052× [1.010, 1.089] | 283.920,1 |
| Consolidamento | ms | — | — | 216,715 → 204,753 | 0.945× [0.912, 0.954] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 510.620,92 → 406.735,54 | 0.797× [0.725, 1.193] | 387.056,82 → 362.502,72 | 1.029× [0.840, 1.297] | 519,16 |
| Caricamento durevole | ms | 405,281 → 403,013 | 0.995× [0.973, 1.021] | 411,049 → 396,008 | 0.954× [0.922, 1.009] | 352,212 |
| Righe durevoli | righe/s | 246.742,6 → 248.130,7 | 1.005× [0.979, 1.028] | 243.279,7 → 252.520,2 | 1.048× [0.991, 1.085] | 283.920,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 55.530,88 → 54.422,36 | 0.966× [0.947, 1.029] | 53.811,47 → 50.933,61 | 0.932× [0.916, 1.056] | 53.572,19 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 124.226,69 → 115.273,78 | 0.864× [0.817, 1.066] | 233.918,13 → 161.948,57 | 0.675× [0.644, 0.990] | 193,21 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 164.609,05 → 164.155,09 | 0.930× [0.799, 1.208] | 215.063,01 → 207.598,09 | 0.926× [0.768, 1.456] | 51,51 |
| Caricamento SQL | ms | 286,917 → 293,943 | 1.029× [1.008, 1.053] | 287,057 → 289,974 | 1.010× [0.972, 1.067] | 321,830 |
| Righe caricate | righe/s | 348.532,4 → 340.201,8 | 0.972× [0.950, 0.993] | 348.363,3 → 344.859,0 | 0.990× [0.937, 1.028] | 310.723,3 |
| Apertura e DDL | ms | 25,420 → 24,180 | 0.957× [0.856, 1.025] | 22,780 → 25,817 | 1.128× [1.123, 1.177] | 10,762 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 274.604,57 → 337.086,23 | 1.228× [0.941, 1.674] | 272.732,23 → 277.131,14 | 1.143× [0.984, 1.188] | 47.468,50 |
| Riapertura | ms | 4,855 → 4,878 | 1.005× [0.871, 1.301] | 5,114 → 4,806 | 1.022× [0.825, 1.051] | 0,815 |
| Transazione con rollback | µs | 61 → 62,917 | 1.075× [1.031, 1.081] | 55,875 → 60,041 | 1.072× [1.053, 1.200] | 24,291 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.648,76 → 26.275,55 | 0.988× [0.898, 1.030] | 26.298,49 → 26.519,43 | 1.017× [0.871, 1.041] | 7.433,10 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,109 → 0,110 | 1.020× [0.935, 1.040] | 0,105 → 0,110 | 1.049× [1.044, 1.075] | 2,474 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.160× [0.894, 1.375] | 0,001 → 0,001 | 1.063× [0.965, 1.138] | 1,919 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000834 → 0,000959 | 1.106× [1.046, 1.249] | 0,000916 → 0,001 | 1.138× [1.130, 1.191] | 1,876 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 → 0,005 | 0.833× [0.725, 1.023] | 0,006 → 0,006 | 0.980× [0.907, 1.267] | 1,989 |
| Equi-JOIN · prima chiamata | µs | 73,209 → 68,917 | 0.970× [0.941, 1.027] | 73,709 → 66,333 | 0.917× [0.860, 0.967] | 43,500 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,666 → 16,500 | 0.990× [0.821, 1.134] | 14,417 → 17,625 | 1.216× [0.924, 1.283] | 19,375 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,125 → 13,291 | 1.003× [0.970, 1.019] | 12,834 → 13,750 | 1.071× [1.061, 1.106] | 15,833 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 28,333 → 30,375 | 1.064× [0.953, 1.094] | 30,708 → 28,416 | 1.027× [0.925, 1.030] | 22 |
| SUM filtrata · prima chiamata | ms | 15,728 → 16,132 | 1.010× [0.997, 1.063] | 11,120 → 11,074 | 0.999× [0.969, 1.001] | 5,202 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.225× [0.911, 1.830] | 0,002 → 0,002 | 1.137× [1.077, 1.325] | 5,174 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 1.000× [0.945, 1.058] | 0,001 → 0,002 | 1.115× [1.058, 1.115] | 5,161 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,033 → 0,029 | 1.018× [0.788, 1.068] | 0,015 → 0,022 | 1.287× [0.998, 1.739] | 5,191 |
| GROUP BY COUNT · prima chiamata | ms | 15,335 → 15,610 | 0.991× [0.989, 1.082] | 10,948 → 11,059 | 1.010× [0.988, 1.018] | 19,627 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.907× [0.887, 0.944] | 0,003 → 0,003 | 1.087× [0.514, 1.412] | 19,372 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.953× [0.939, 1.016] | 0,003 → 0,003 | 1.143× [0.969, 1.197] | 19,312 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,019 → 0,019 | 1.152× [0.785, 1.427] | 0,011 → 0,011 | 1.055× [0.988, 1.162] | 19,623 |
| Ricerca puntuale · prima chiamata | µs | 77,875 → 83,917 | 1.059× [1.032, 1.198] | 257,459 → 269,292 | 1.044× [1.017, 1.069] | 49,375 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,459 → 2,167 | 0.881× [0.859, 0.909] | 2,667 → 2,709 | 0.891× [0.613, 1.320] | 19,834 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,041 → 2 | 0.980× [0.941, 1.041] | 2 → 2,125 | 1.062× [0.961, 1.062] | 18,625 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,250 → 5,916 | 1.029× [0.505, 1.213] | 6,875 → 6,583 | 0.939× [0.729, 1.039] | 24,416 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 179,333 → 179,292 | 1.000× [0.912, 1.063] | 415,958 → 440,125 | 1.042× [0.987, 1.068] | 174,208 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,875 → 34,208 | 0.967× [0.926, 1.060] | 32,792 → 32,417 | 0.989× [0.932, 1.073] | 135,042 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,583 → 31,500 | 0.999× [0.989, 1.004] | 31,750 → 31,541 | 0.993× [0.988, 1.011] | 131,458 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 55,209 → 55,625 | 1.007× [0.986, 1.532] | 54,542 → 52,166 | 0.913× [0.823, 1.622] | 138,209 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 35,672 → 35,672 | 1.000× [1.000, 1.000] | 74,719 → 74,719 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 12,312 → 13,328 | 1.082× [1.080, 1.091] | 12,266 → 13,344 | 1.087× [1.087, 1.091] | 9,344 |
| Picco RSS, consolidamento | MiB | — | — | 12,578 → 13,609 | 1.081× [1.080, 1.085] | — |
| Picco RSS, caricamento sql | MiB | 7,531 → 7,562 | 1.004× [0.998, 1.010] | 7,500 → 7,562 | 1.008× [1.006, 1.010] | 9,344 |
| File principale | MiB | 35,672 → 35,672 | 1.000× [1.000, 1.000] | 74,719 → 74,719 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 374,05 → 374,05 | 1.000× [1.000, 1.000] | 783,48 → 783,48 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,406 → 6,469 | 1.010× [1.007, 1.012] | 6,422 → 6,453 | 1.005× [1.002, 1.005] | 6,531 |
| Picco RSS | MiB | 13,406 → 14,531 | 1.084× [1.081, 1.101] | 14,188 → 15,359 | 1.081× [1.080, 1.087] | 11,672 |
| Picco RSS, riapertura | MiB | 13,406 → 14,531 | 1.084× [1.081, 1.099] | 14,188 → 15,344 | 1.080× [1.080, 1.087] | 11,672 |
| Picco RSS, transazione con rollback | MiB | 13,391 → 14,500 | 1.083× [1.080, 1.100] | 14,188 → 15,328 | 1.079× [1.079, 1.085] | 11,641 |
| RSS corrente | MiB | 13,406 → 14,531 | 1.084× [1.081, 1.101] | 14,188 → 15,359 | 1.081× [1.080, 1.087] | 11,672 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,796 → 3,780 | 0.996× [0.996, 0.996] | 3,761 → 3,753 | 0.998× [0.998, 0.998] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,916 → 5,891 | 0.996× [0.996, 0.996] | 12,279 → 12,253 | 0.998× [0.998, 0.998] | 0,885 |
| Potenza media attribuita | W | 1,1717 → 1,1546 | 0.986× [0.961, 0.998] | 1,0827 → 1,0856 | 1.003× [0.970, 1.026] | 1,2819 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 59 → 60 | 1.017× [1.017, 1.067] | 258 → 258 | 1.000× [0.988, 1.008] | 37 |
| CPU totale per riga logica del carico | ns/riga | 4.273,44 → 4.229,81 | 0.991× [0.976, 1.014] | 6.116,31 → 5.793,11 | 0.946× [0.920, 0.990] | 5.082,46 |
| CPU di sistema | ms | 100,607 → 90,184 | 0.892× [0.870, 0.906] | 195,642 → 168,965 | 0.870× [0.757, 0.875] | 78,327 |
| CPU totale | ms | 427,344 → 422,981 | 0.991× [0.976, 1.014] | 611,631 → 579,311 | 0.946× [0.920, 0.990] | 508,246 |
| CPU utente | ms | 326,737 → 331,428 | 1.023× [1.008, 1.047] | 409,266 → 410,346 | 1.000× [0.978, 1.048] | 429,919 |
| Occupazione CPU del processo | % | 90,27 → 89,95 | 0.999× [0.995, 0.999] | 88,76 → 87,86 | 0.990× [0.986, 0.994] | 95,65 |
| RSS corrente a fine telemetria | MiB | 13,406 → 14,531 | 1.084× [1.081, 1.101] | 14,188 → 15,359 | 1.081× [1.080, 1.087] | 11,656 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 135,398 → 134,836 | 0.996× [0.996, 0.996] | 281,051 → 280,441 | 0.998× [0.998, 0.998] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 286,413 → 286,373 | 1.000× [0.981, 1.020] | 408,893 → 425,332 | 1.040× [1.002, 1.074] | 38,364 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 556,193 → 543,606 | 0.975× [0.975, 0.982] | 743,459 → 715,758 | 0.962× [0.953, 0.966] | 677,445 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.561,93 → 5.436,06 | 0.975× [0.975, 0.982] | 7.434,59 → 7.157,58 | 0.962× [0.953, 0.966] | 6.774,45 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 514 → 585 | 1.138× [1.134, 1.168] | 564 → 638 | 1.129× [1.128, 1.138] | 408 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 13,406 → 14,531 | 1.084× [1.081, 1.101] | 14,188 → 15,359 | 1.081× [1.080, 1.087] | 11,672 |
| Intervallo wall della telemetria | ms | 472,738 → 470,841 | 0.996× [0.976, 1.015] | 687,346 → 659,348 | 0.959× [0.929, 0.996] | 527,731 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 1,057 → 0,897 | 0.857× [0.822, 0.863] | 1,018 → 0,891 | 0.872× [0.862, 0.876] | 0,108 |
| Commit | s | 1,057 → 0,897 | 0.857× [0.822, 0.863] | 1,018 → 0,891 | 0.872× [0.862, 0.876] | 0,009 |
| Caricamento con tutte le fasi previste | s | 3,922 → 3,768 | 0.964× [0.960, 0.970] | 5,906 → 5,620 | 0.952× [0.942, 0.961] | 3,316 |
| Righe, tutte le fasi previste | righe/s | 254.969,2 → 265.378,5 | 1.038× [1.031, 1.042] | 169.329,2 → 177.923,5 | 1.051× [1.041, 1.061] | 301.550,7 |
| Consolidamento | s | — | — | 2,025 → 1,844 | 0.919× [0.911, 0.925] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 545.434,71 → 526.371,20 | 0.948× [0.930, 1.027] | 378.587,11 → 456.246,01 | 1.283× [0.871, 1.800] | 42,61 |
| Caricamento durevole | s | 3,922 → 3,768 | 0.964× [0.960, 0.970] | 3,876 → 3,781 | 0.968× [0.959, 0.979] | 3,316 |
| Righe durevoli | righe/s | 254.969,2 → 265.378,5 | 1.038× [1.031, 1.042] | 258.027,6 → 264.499,9 | 1.033× [1.022, 1.043] | 301.550,7 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 54.250,53 → 54.224,05 | 1.004× [0.654, 1.189] | 53.120,29 → 54.078,61 | 1.000× [0.949, 1.022] | 50.062,08 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 131.292,18 → 131.721,07 | 1.052× [0.764, 1.113] | 136.061,83 → 114.392,92 | 0.841× [0.548, 0.889] | 17,02 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 128.488,46 → 98.118,09 | 0.802× [0.748, 0.819] | 150.006,00 → 94.268,48 | 0.722× [0.620, 0.896] | 4,75 |
| Caricamento SQL | s | 2,865 → 2,896 | 1.011× [1.000, 1.012] | 2,858 → 2,884 | 1.007× [0.990, 1.016] | 3,207 |
| Righe caricate | righe/s | 349.064,5 → 345.336,2 | 0.989× [0.988, 1.000] | 349.932,1 → 346.700,8 | 0.993× [0.984, 1.010] | 311.788,9 |
| Apertura e DDL | ms | 27,027 → 25,977 | 0.961× [0.693, 1.145] | 26,675 → 26,119 | 0.956× [0.789, 1.000] | 8,818 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 209.065,06 → 325.182,10 | 1.468× [1.303, 2.224] | 253.691,21 → 289.167,78 | 0.944× [0.887, 1.183] | 47.058,82 |
| Riapertura | ms | 5,430 → 5,493 | 0.921× [0.801, 1.012] | 3,920 → 4,377 | 1.033× [0.816, 3.206] | 0,995 |
| Transazione con rollback | µs | 66 → 71,167 | 1.078× [0.981, 1.141] | 54 → 67 | 1.240× [1.062, 1.370] | 24,833 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.269,75 → 27.328,68 | 1.040× [0.934, 1.059] | 27.842,28 → 26.578,07 | 0.955× [0.950, 0.980] | 7.259,54 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,114 → 0,117 | 1.112× [0.988, 1.398] | 0,125 → 0,120 | 0.963× [0.951, 0.977] | 24,356 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,000958 → 0,001 | 1.044× [1.000, 1.382] | 0,001 → 0,001 | 0.969× [0.900, 1.167] | 23,443 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000833 → 0,000916 | 1.101× [0.912, 1.157] | 0,000958 → 0,001 | 1.044× [1.044, 1.046] | 23,349 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 0.955× [0.954, 1.075] | 0,006 → 0,006 | 0.972× [0.448, 1.189] | 23,712 |
| Equi-JOIN · prima chiamata | µs | 74,750 → 73,500 | 0.942× [0.940, 1.029] | 60,708 → 71,125 | 1.147× [0.969, 1.172] | 39,458 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,500 → 16,334 | 1.029× [0.727, 1.068] | 14,584 → 16,250 | 1.091× [1.036, 1.114] | 20,459 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,958 → 13,125 | 0.990× [0.957, 1.046] | 12,833 → 13,417 | 1.046× [1.033, 1.047] | 16,334 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 30,292 → 31,834 | 0.954× [0.909, 2.246] | 31,875 → 27,542 | 0.918× [0.851, 0.969] | 23,875 |
| SUM filtrata · prima chiamata | ms | 158,361 → 159,521 | 1.007× [0.945, 1.084] | 103,593 → 107,122 | 1.035× [0.983, 1.062] | 57,871 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.075× [0.999, 1.171] | 0,002 → 0,002 | 1.022× [0.769, 1.024] | 59,439 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,001 | 0.972× [0.921, 1.028] | 0,002 → 0,001 | 0.972× [0.946, 1.001] | 57,372 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,031 → 0,027 | 0.878× [0.775, 1.297] | 0,022 → 0,037 | 1.944× [1.150, 2.277] | 59,991 |
| GROUP BY COUNT · prima chiamata | ms | 164,469 → 153,500 | 0.933× [0.931, 0.998] | 100,878 → 109,493 | 1.063× [1.035, 1.085] | 210,300 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,004 | 1.215× [1.195, 1.319] | 0,003 → 0,004 | 1.125× [0.845, 1.415] | 211,906 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.095× [1.031, 1.154] | 0,003 → 0,003 | 1.113× [0.973, 1.134] | 208,061 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,027 → 0,027 | 1.002× [1.002, 1.006] | 0,021 → 0,029 | 1.244× [1.096, 1.376] | 214,265 |
| Ricerca puntuale · prima chiamata | µs | 100,167 → 107,042 | 1.046× [0.959, 1.077] | 260,666 → 313,834 | 1.187× [1.050, 1.204] | 85,500 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,917 → 2,292 | 0.786× [0.478, 0.914] | 2,625 → 2,375 | 0.984× [0.891, 1.076] | 20,125 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,084 | 1.000× [0.922, 1.041] | 2,041 → 2,167 | 1.062× [1.000, 1.133] | 18,666 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 10,208 → 6,542 | 0.690× [0.357, 0.963] | 6,416 → 7,167 | 1.092× [1.012, 1.182] | 24,250 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 205,167 → 203,166 | 0.902× [0.898, 1.006] | 576 → 670,625 | 1.115× [1.008, 1.167] | 179,583 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,334 → 32,709 | 0.981× [0.947, 1.013] | 32,208 → 34,667 | 1.096× [0.975, 1.150] | 137,041 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,542 → 31,708 | 0.985× [0.983, 1.005] | 31,458 → 32,167 | 1.023× [0.996, 1.033] | 135 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 55,458 → 53,041 | 0.956× [0.851, 1.268] | 49,292 → 49,875 | 1.012× [0.963, 1.151] | 141,708 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 368,109 → 368,109 | 1.000× [1.000, 1.000] | 752,109 → 752,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 12,375 → 13,453 | 1.088× [1.082, 1.090] | 12,406 → 13,391 | 1.086× [1.078, 1.089] | 9,453 |
| Picco RSS, consolidamento | MiB | — | — | 12,719 → 13,750 | 1.077× [1.071, 1.084] | — |
| Picco RSS, caricamento sql | MiB | 7,531 → 7,625 | 1.015× [1.002, 1.015] | 7,562 → 7,547 | 1.010× [0.996, 1.010] | 9,453 |
| File principale | MiB | 354,984 → 354,984 | 1.000× [1.000, 1.000] | 743,922 → 743,922 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 372,23 → 372,23 | 1.000× [1.000, 1.000] | 780,06 → 780,06 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,422 → 6,469 | 1.007× [1.005, 1.010] | 6,422 → 6,469 | 1.007× [1.007, 1.007] | 6,531 |
| Picco RSS | MiB | 13,469 → 14,656 | 1.082× [1.082, 1.093] | 14,375 → 15,484 | 1.077× [1.071, 1.089] | 11,859 |
| Picco RSS, riapertura | MiB | 13,469 → 14,656 | 1.082× [1.082, 1.093] | 14,375 → 15,469 | 1.075× [1.071, 1.088] | 11,859 |
| Picco RSS, transazione con rollback | MiB | 13,438 → 14,625 | 1.083× [1.081, 1.093] | 14,375 → 15,438 | 1.074× [1.072, 1.086] | 11,859 |
| RSS corrente | MiB | 13,469 → 14,656 | 1.082× [1.082, 1.093] | 14,375 → 15,484 | 1.077× [1.071, 1.089] | 11,719 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,802 → 3,800 | 0.999× [0.999, 0.999] | 3,766 → 3,763 | 0.999× [0.996, 0.999] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,897 → 5,894 | 0.999× [0.999, 0.999] | 12,240 → 12,232 | 0.999× [0.996, 0.999] | 0,881 |
| Potenza media attribuita | W | 1,2685 → 1,2742 | 1.003× [1.003, 1.008] | 1,1891 → 1,1911 | 1.002× [0.991, 1.004] | 1,3074 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 166 → 147 | 0.886× [0.564, 0.981] | 1.849 → 1.758 | 0.951× [0.945, 0.957] | 92 |
| CPU totale per riga logica del carico | ns/riga | 4.218,59 → 4.090,89 | 0.966× [0.966, 0.970] | 5.970,19 → 5.712,82 | 0.957× [0.948, 0.965] | 5.085,82 |
| CPU di sistema | s | 0,975 → 0,812 | 0.837× [0.833, 0.842] | 1,899 → 1,606 | 0.846× [0.837, 0.883] | 0,729 |
| CPU totale | s | 4,219 → 4,091 | 0.966× [0.966, 0.970] | 5,970 → 5,713 | 0.957× [0.948, 0.965] | 5,086 |
| CPU utente | s | 3,258 → 3,283 | 1.006× [1.006, 1.008] | 4,072 → 4,086 | 1.003× [1.000, 1.009] | 4,356 |
| Occupazione CPU del processo | % | 98,11 → 98,21 | 1.002× [1.001, 1.003] | 96,52 → 96,63 | 1.001× [1.000, 1.002] | 99,45 |
| RSS corrente a fine telemetria | MiB | 13,469 → 14,656 | 1.082× [1.082, 1.093] | 14,375 → 15,484 | 1.077× [1.071, 1.089] | 11,703 |
| Byte letti attribuiti dal sistema | KiB | 8 → 0 | — | 188 → 16 | 0.063× [0.000, 0.128] | 0 |
| Velocità di lettura attribuita | KiB/s | 1,835 → 0 | — | 30,415 → 2,746 | 0.067× [0.000, 0.133] | 0 |
| Byte scritti attribuiti dal sistema | GiB | 1,318 → 1,317 | 0.999× [0.999, 0.999] | 2,736 → 2,734 | 0.999× [0.996, 0.999] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 313,126 → 323,665 | 1.035× [1.034, 1.036] | 453,240 → 473,586 | 1.045× [1.034, 1.056] | 39,337 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 5,468 → 5,329 | 0.968× [0.968, 0.975] | 7,350 → 7,017 | 0.954× [0.950, 0.958] | 6,680 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.468,09 → 5.328,72 | 0.968× [0.968, 0.975] | 7.349,71 → 7.017,11 | 0.954× [0.950, 0.958] | 6.679,67 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 518 → 593 | 1.135× [1.134, 1.154] | 576 → 646 | 1.122× [1.112, 1.141] | 421 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 13,469 → 14,656 | 1.082× [1.082, 1.093] | 14,375 → 15,484 | 1.077× [1.071, 1.089] | 11,859 |
| Intervallo wall della telemetria | s | 4,311 → 4,168 | 0.965× [0.964, 0.967] | 6,181 → 5,912 | 0.956× [0.946, 0.964] | 5,114 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 59,48 → 60,01 | 1.000× [0.979, 1.022] | 60,34 → 61,30 | 1.029× [0.963, 1.029] | 89,93 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 514,80 → 537,47 | 1.044× [0.945, 1.129] | 538,99 → 507,53 | 1.049× [0.909, 1.051] | 47.747,83 |
| DELETE batch · frequenza di servizio | op/s | 53,68 → 53,99 | 1.012× [0.986, 1.014] | 54,26 → 54,69 | 1.031× [0.957, 1.032] | 89,76 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 58,58 → 59,10 | 1.009× [0.998, 1.020] | 59,12 → 59,81 | 1.009× [1.005, 1.032] | 90,10 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 661,16 → 692,74 | 0.997× [0.992, 1.120] | 701,24 → 659,12 | 0.999× [0.912, 1.022] | 16.510,38 |
| INSERT batch · frequenza di servizio | op/s | 53,81 → 54,24 | 1.008× [1.007, 1.018] | 54,52 → 54,74 | 1.010× [0.998, 1.029] | 89,60 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 59,19 → 60,45 | 1.004× [0.996, 1.021] | 60,29 → 59,48 | 0.986× [0.980, 0.998] | 83,66 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 503,53 → 492,97 | 1.010× [0.965, 1.012] | 502,94 → 504,29 | 1.003× [0.904, 1.032] | 28.887,46 |
| UPDATE batch · frequenza di servizio | op/s | 52,96 → 53,77 | 1.005× [0.998, 1.015] | 53,80 → 53,04 | 0.986× [0.977, 0.999] | 83,40 |
| Consolidamento | ms | 0 → 0 | — | 18,998 → 18,860 | 1.045× [0.929, 1.156] | 0 |
| Commit in preparazione | ms | 15,193 → 15,335 | 0.994× [0.900, 1.063] | 15,266 → 15,457 | 1.020× [1.011, 1.185] | 8,539 |
| Caricamento in preparazione | µs | 913,458 → 990,208 | 1.206× [0.700, 1.207] | 822,041 → 790,417 | 0.962× [0.826, 1.268] | 524,916 |
| Preparazione | ms | 43,365 → 42,509 | 1.043× [0.926, 1.187] | 60,290 → 61,060 | 0.991× [0.988, 1.145] | 19,028 |
| Apertura e schema in preparazione | ms | 25,210 → 26,299 | 1.066× [0.954, 1.255] | 25,453 → 27,010 | 1.025× [0.935, 1.108] | 9,979 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 63,16 → 62,88 | 1.005× [0.995, 1.024] | 63,11 → 63,11 | 0.992× [0.991, 1.003] | 90,25 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 577,19 → 589,49 | 1.037× [0.966, 1.080] | 566,65 → 591,29 | 1.043× [0.935, 1.102] | 85.433,43 |
| DELETE singolo · frequenza di servizio | op/s | 56,60 → 57,00 | 1.008× [1.003, 1.018] | 56,78 → 56,60 | 0.996× [0.986, 1.012] | 90,14 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 63,19 → 63,38 | 1.008× [1.003, 1.024] | 63,53 → 63,46 | 1.007× [0.987, 1.010] | 89,42 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 755,06 → 777,27 | 1.032× [0.949, 1.035] | 734,65 → 759,25 | 0.986× [0.983, 1.137] | 67.567,34 |
| INSERT singolo · frequenza di servizio | op/s | 58,41 → 58,43 | 1.010× [0.999, 1.025] | 58,70 → 58,94 | 1.005× [0.998, 1.008] | 89,29 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 62,47 → 63,42 | 1.016× [1.009, 1.032] | 63,80 → 63,05 | 0.995× [0.987, 1.002] | 83,46 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 687,65 → 736,18 | 1.083× [0.975, 1.136] | 698,58 → 703,38 | 0.997× [0.975, 1.101] | 56.591,91 |
| UPDATE singolo · frequenza di servizio | op/s | 57,41 → 58,11 | 1.019× [1.012, 1.036] | 58,51 → 57,98 | 1.002× [0.986, 1.003] | 83,33 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 18,725 → 18,629 | 0.997× [0.988, 1.043] | 18,229 → 17,870 | 0.977× [0.952, 1.046] | 10,947 |
| DELETE batch · P95 | ms | 21,495 → 21,539 | 1.002× [0.999, 1.048] | 21,377 → 21,426 | 0.998× [0.957, 1.047] | 13,989 |
| DELETE batch · P99 | ms | 21,622 → 22,541 | 1.002× [0.888, 1.046] | 21,514 → 21,565 | 1.003× [0.961, 1.047] | 17,937 |
| DELETE batch · minimo dei campioni | ms | 14,766 → 14,871 | 1.010× [1.003, 1.012] | 14,826 → 14,730 | 0.945× [0.937, 1.004] | 9,890 |
| DELETE batch · massimo dei campioni | ms | 21,644 → 23,880 | 1.105× [0.811, 1.137] | 21,553 → 22,476 | 1.004× [0.931, 1.055] | 17,998 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 16,744 → 16,599 | 0.988× [0.985, 1.012] | 16,425 → 16,436 | 0.984× [0.982, 1.025] | 10,924 |
| DELETE batch, commit e checkpoint · P95 | ms | 18,577 → 18,682 | 1.006× [1.002, 1.055] | 18,499 → 18,651 | 0.999× [0.960, 1.055] | 13,962 |
| DELETE batch, commit e checkpoint · P99 | ms | 18,758 → 18,973 | 1.006× [0.910, 1.014] | 18,677 → 19,612 | 1.067× [0.983, 1.070] | 17,922 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 13,357 → 13,451 | 1.016× [1.007, 1.020] | 13,277 → 12,870 | 0.982× [0.939, 0.983] | 9,873 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 18,809 → 22,302 | 1.186× [0.845, 1.213] | 18,683 → 20,038 | 1.005× [0.987, 1.089] | 17,977 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | ms | 1,533 → 1,446 | 0.937× [0.861, 1.095] | 1,463 → 1,554 | 0.995× [0.796, 1.147] | 0,021 |
| DELETE batch, esecuzione · P95 | ms | 2,895 → 2,876 | 0.987× [0.964, 1.016] | 2,903 → 2,886 | 0.994× [0.944, 1.021] | 0,025 |
| DELETE batch, esecuzione · P99 | ms | 3,032 → 2,896 | 0.953× [0.951, 1.069] | 2,953 → 2,933 | 0.993× [0.940, 1.064] | 0,028 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 1,128 → 1,085 | 0.963× [0.962, 0.991] | 1,092 → 1,089 | 1.017× [0.948, 1.023] | 0,009 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 3,141 → 2,903 | 0.918× [0.916, 1.231] | 2,986 → 3,002 | 1.006× [0.907, 1.069] | 0,028 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 18,703 → 18,013 | 0.999× [0.963, 1.000] | 18,027 → 18,031 | 0.989× [0.974, 1.004] | 11,002 |
| INSERT batch · P95 | ms | 20,717 → 20,768 | 0.998× [0.995, 1.005] | 20,717 → 20,613 | 0.995× [0.957, 1.040] | 11,154 |
| INSERT batch · P99 | ms | 20,803 → 20,826 | 1.001× [0.958, 1.050] | 20,856 → 20,939 | 0.999× [0.963, 1.039] | 15,947 |
| INSERT batch · minimo dei campioni | ms | 15,795 → 15,018 | 0.993× [0.936, 1.001] | 15,848 → 15,797 | 0.997× [0.939, 1.065] | 9,891 |
| INSERT batch · massimo dei campioni | ms | 21,840 → 20,984 | 1.001× [0.961, 1.039] | 25,016 → 21,787 | 0.871× [0.778, 1.139] | 15,977 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 16,879 → 16,815 | 0.996× [0.992, 1.001] | 16,817 → 16,742 | 0.984× [0.975, 0.997] | 10,943 |
| INSERT batch, commit e checkpoint · P95 | ms | 18,508 → 18,523 | 1.001× [0.983, 1.008] | 18,403 → 18,346 | 0.997× [0.975, 1.014] | 11,094 |
| INSERT batch, commit e checkpoint · P99 | ms | 18,612 → 18,909 | 1.001× [0.976, 1.044] | 18,844 → 19,295 | 1.024× [0.943, 1.048] | 15,879 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 14,748 → 13,909 | 0.981× [0.930, 0.981] | 14,664 → 14,613 | 0.991× [0.933, 1.067] | 9,814 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 19,550 → 20,053 | 1.026× [1.003, 1.032] | 23,916 → 19,750 | 0.826× [0.760, 1.161] | 15,918 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | ms | 1,235 → 1,176 | 0.987× [0.870, 1.054] | 1,180 → 1,262 | 0.976× [0.960, 1.101] | 0,059 |
| INSERT batch, esecuzione · P95 | ms | 2,255 → 2,263 | 1.002× [0.964, 1.022] | 2,307 → 2,277 | 0.997× [0.981, 1.012] | 0,074 |
| INSERT batch, esecuzione · P99 | ms | 2,311 → 2,302 | 0.998× [0.963, 1.064] | 2,348 → 2,395 | 1.007× [0.984, 1.040] | 0,083 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 800,584 → 826,250 | 0.985× [0.981, 1.032] | 820,584 → 827,584 | 0.993× [0.903, 1.085] | 26 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 2,437 → 2,370 | 0.960× [0.952, 1.060] | 2,380 → 2,451 | 0.965× [0.863, 1.043] | 0,083 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 18,707 → 18,429 | 0.985× [0.968, 1.003] | 18,636 → 18,699 | 1.003× [0.998, 1.053] | 11,924 |
| UPDATE batch · P95 | ms | 21,312 → 21,180 | 0.996× [0.994, 1.001] | 21,242 → 21,226 | 0.999× [0.967, 1.006] | 12,012 |
| UPDATE batch · P99 | ms | 21,386 → 21,406 | 1.001× [0.956, 1.004] | 22,356 → 21,383 | 0.958× [0.954, 0.998] | 15,025 |
| UPDATE batch · minimo dei campioni | ms | 14,734 → 14,741 | 1.000× [0.992, 1.060] | 15,611 → 14,765 | 0.946× [0.874, 1.068] | 10,678 |
| UPDATE batch · massimo dei campioni | ms | 26,507 → 24,547 | 0.923× [0.912, 0.971] | 24,709 → 23,601 | 0.961× [0.867, 1.029] | 15,996 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 16,892 → 16,408 | 0.991× [0.971, 1.002] | 16,532 → 16,657 | 1.018× [0.991, 1.026] | 11,887 |
| UPDATE batch, commit e checkpoint · P95 | ms | 18,534 → 18,366 | 0.991× [0.966, 1.000] | 18,443 → 18,471 | 1.002× [0.979, 1.011] | 11,978 |
| UPDATE batch, commit e checkpoint · P99 | ms | 18,656 → 18,609 | 0.982× [0.948, 1.002] | 19,582 → 19,541 | 0.999× [0.946, 0.999] | 14,992 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 13,259 → 13,633 | 1.030× [0.995, 1.058] | 14,038 → 13,375 | 0.945× [0.881, 1.070] | 10,632 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 24,513 → 22,132 | 0.901× [0.898, 0.991] | 23,286 → 22,154 | 0.982× [0.797, 1.014] | 15,963 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,924 → 1,706 | 0.939× [0.884, 1.075] | 1,669 → 1,653 | 0.981× [0.979, 1.242] | 0,032 |
| UPDATE batch, esecuzione · P95 | ms | 2,816 → 2,818 | 0.996× [0.985, 1.033] | 2,847 → 2,821 | 0.990× [0.990, 1.003] | 0,046 |
| UPDATE batch, esecuzione · P99 | ms | 2,878 → 2,934 | 0.990× [0.986, 1.026] | 2,919 → 2,903 | 0.983× [0.979, 1.049] | 0,059 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 1,068 → 1,055 | 1.007× [0.989, 1.021] | 1,069 → 1,100 | 0.971× [0.961, 1.064] | 0,016 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,920 → 2,954 | 0.986× [0.971, 1.071] | 3,006 → 3,053 | 1.016× [0.986, 1.048] | 0,077 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 17,775 → 17,395 | 0.997× [0.974, 1.000] | 17,757 → 17,753 | 1.001× [0.965, 1.044] | 10,978 |
| DELETE singolo · P95 | ms | 19,644 → 18,935 | 0.996× [0.955, 1.000] | 19,598 → 19,016 | 0.968× [0.967, 1.006] | 11,090 |
| DELETE singolo · P99 | ms | 19,843 → 19,833 | 1.002× [0.998, 1.043] | 19,913 → 19,847 | 0.995× [0.833, 1.160] | 15,951 |
| DELETE singolo · minimo dei campioni | ms | 13,937 → 14,858 | 1.011× [0.947, 1.134] | 15,743 → 13,891 | 0.931× [0.874, 0.959] | 9,847 |
| DELETE singolo · massimo dei campioni | ms | 24,580 → 24,817 | 1.010× [0.760, 1.157] | 23,976 → 23,039 | 0.977× [0.878, 1.097] | 16,003 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 15,680 → 15,778 | 0.985× [0.978, 1.006] | 15,715 → 15,712 | 1.005× [1.000, 1.005] | 10,964 |
| DELETE singolo, commit e checkpoint · P95 | ms | 17,219 → 17,150 | 0.994× [0.987, 1.000] | 17,098 → 17,419 | 1.012× [1.007, 1.035] | 11,077 |
| DELETE singolo, commit e checkpoint · P99 | ms | 17,418 → 17,691 | 1.016× [0.996, 1.043] | 18,965 → 17,729 | 0.925× [0.793, 1.218] | 15,945 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 12,769 → 13,371 | 0.995× [0.940, 1.122] | 14,278 → 12,761 | 0.955× [0.894, 0.978] | 9,833 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 22,074 → 23,455 | 1.063× [0.721, 1.102] | 22,398 → 21,768 | 0.970× [0.876, 1.103] | 15,990 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | ms | 1,438 → 1,385 | 1.026× [0.864, 1.060] | 1,457 → 1,345 | 0.923× [0.776, 1.302] | 0,011 |
| DELETE singolo, esecuzione · P95 | ms | 2,500 → 2,470 | 0.983× [0.953, 1.011] | 2,535 → 2,499 | 0.981× [0.979, 0.994] | 0,015 |
| DELETE singolo, esecuzione · P99 | ms | 2,565 → 2,502 | 0.974× [0.932, 1.075] | 2,613 → 2,557 | 0.979× [0.974, 0.989] | 0,016 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 917,083 → 921,625 | 1.005× [0.961, 1.019] | 941,083 → 940,500 | 0.959× [0.863, 1.055] | 4,334 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 2,608 → 2,538 | 0.958× [0.935, 1.128] | 2,694 → 2,561 | 0.950× [0.946, 0.952] | 0,018 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 16,892 → 16,836 | 0.997× [0.994, 0.999] | 16,840 → 16,860 | 0.997× [0.996, 1.002] | 11,020 |
| INSERT singolo · P95 | ms | 18,650 → 18,639 | 0.965× [0.957, 1.037] | 18,638 → 18,837 | 1.011× [0.951, 1.061] | 11,888 |
| INSERT singolo · P99 | ms | 19,640 → 19,531 | 0.998× [0.946, 1.100] | 19,632 → 19,867 | 1.013× [0.920, 1.109] | 14,961 |
| INSERT singolo · minimo dei campioni | ms | 13,860 → 15,485 | 1.117× [1.056, 1.176] | 13,879 → 13,916 | 1.003× [0.991, 1.006] | 9,946 |
| INSERT singolo · massimo dei campioni | ms | 22,848 → 22,796 | 1.002× [0.928, 1.036] | 24,020 → 22,923 | 0.937× [0.923, 1.153] | 17,895 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 15,830 → 15,737 | 0.994× [0.994, 0.994] | 15,706 → 15,687 | 1.000× [0.992, 1.003] | 11,005 |
| INSERT singolo, commit e checkpoint · P95 | ms | 16,994 → 17,040 | 0.991× [0.966, 1.014] | 16,842 → 17,140 | 1.018× [0.975, 1.051] | 11,865 |
| INSERT singolo, commit e checkpoint · P99 | ms | 17,493 → 17,212 | 0.992× [0.975, 1.163] | 17,911 → 18,903 | 1.055× [0.939, 1.112] | 14,951 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 12,819 → 13,276 | 1.036× [1.001, 1.187] | 12,956 → 12,974 | 1.001× [1.001, 1.002] | 9,933 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 21,872 → 21,680 | 1.006× [0.927, 1.029] | 22,995 → 21,749 | 0.926× [0.873, 1.170] | 17,869 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | ms | 1,136 → 1,119 | 0.984× [0.980, 1.018] | 1,140 → 1,133 | 0.994× [0.972, 1.006] | 0,014 |
| INSERT singolo, esecuzione · P95 | ms | 2,197 → 2,168 | 0.992× [0.951, 1.049] | 2,197 → 2,189 | 0.997× [0.984, 1.011] | 0,020 |
| INSERT singolo, esecuzione · P99 | ms | 2,307 → 2,220 | 0.957× [0.953, 1.075] | 2,244 → 2,272 | 1.009× [0.995, 1.086] | 0,024 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 758,500 → 787,125 | 0.986× [0.945, 1.038] | 788,791 → 778,834 | 0.985× [0.823, 0.988] | 6,167 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 2,317 → 2,226 | 0.959× [0.956, 1.091] | 2,364 → 2,359 | 1.003× [0.967, 1.026] | 0,024 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 17,585 → 16,721 | 0.990× [0.951, 0.996] | 16,784 → 16,824 | 1.001× [0.994, 1.032] | 11,919 |
| UPDATE singolo · P95 | ms | 19,278 → 19,205 | 0.997× [0.996, 0.999] | 19,241 → 19,247 | 0.999× [0.998, 1.010] | 12,018 |
| UPDATE singolo · P99 | ms | 19,326 → 19,464 | 1.009× [0.982, 1.049] | 19,518 → 20,695 | 1.001× [0.975, 1.178] | 15,873 |
| UPDATE singolo · minimo dei campioni | ms | 14,686 → 13,656 | 0.930× [0.928, 0.995] | 14,725 → 14,624 | 1.053× [0.983, 1.159] | 9,872 |
| UPDATE singolo · massimo dei campioni | ms | 20,054 → 22,691 | 1.083× [0.999, 1.131] | 20,318 → 23,720 | 1.167× [0.964, 1.281] | 18,010 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 15,995 → 15,605 | 0.990× [0.969, 0.991] | 15,602 → 15,720 | 1.008× [0.994, 1.009] | 11,901 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 16,922 → 16,928 | 1.000× [0.993, 1.008] | 16,877 → 16,975 | 1.001× [0.997, 1.027] | 11,996 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 17,331 → 17,537 | 1.002× [1.002, 1.049] | 17,938 → 19,390 | 1.004× [0.976, 1.219] | 15,854 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 13,465 → 12,486 | 0.927× [0.908, 0.981] | 12,979 → 13,477 | 1.016× [1.008, 1.187] | 9,837 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 18,463 → 21,383 | 1.015× [0.990, 1.162] | 18,151 → 22,623 | 1.246× [0.962, 1.349] | 17,982 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | ms | 1,227 → 1,211 | 0.974× [0.949, 0.996] | 1,233 → 1,231 | 0.998× [0.987, 1.018] | 0,016 |
| UPDATE singolo, esecuzione · P95 | ms | 2,418 → 2,361 | 0.976× [0.941, 0.998] | 2,412 → 2,414 | 1.001× [0.975, 1.011] | 0,026 |
| UPDATE singolo, esecuzione · P99 | ms | 2,466 → 2,387 | 0.968× [0.933, 1.078] | 2,539 → 2,507 | 0.988× [0.986, 1.004] | 0,033 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 142,708 → 152,292 | 1.161× [0.759, 1.267] | 205,042 → 185,583 | 0.805× [0.782, 0.916] | 7 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 2,466 → 2,447 | 0.968× [0.913, 1.122] | 2,586 → 2,521 | 0.985× [0.941, 1.006] | 0,033 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 112,344 → 112,125 | 0.998× [0.993, 1.007] | 112,484 → 112,266 | 0.998× [0.998, 1.000] | 0,020 |
| File principale | MiB | 100,344 → 100,344 | 1.000× [1.000, 1.000] | 100,938 → 100,938 | 1.000× [1.000, 1.000] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,599 → 2,599 | 1.000× [1.000, 1.000] | 2,590 → 2,590 | 1.000× [1.000, 1.000] | 600,800 |
| Potenza media attribuita | W | 0,0442 → 0,0469 | 1.039× [1.009, 1.073] | 0,0480 → 0,0436 | 1.002× [0.861, 1.090] | 0,0052 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 11.428 → 11.433 | 1.000× [1.000, 1.006] | 11.430 → 11.477 | 1.001× [0.998, 1.011] | 7.476 |
| CPU di sistema | s | 1,087 → 1,061 | 0.976× [0.941, 1.049] | 1,087 → 1,103 | 1.014× [0.983, 1.019] | 0,304 |
| CPU totale | s | 2,012 → 1,962 | 0.975× [0.933, 1.027] | 1,996 → 2,006 | 1.005× [0.974, 1.020] | 0,351 |
| CPU utente | ms | 924,762 → 900,835 | 0.974× [0.924, 1.001] | 908,776 → 904,103 | 0.994× [0.964, 1.022] | 47,608 |
| Occupazione CPU del processo | % | 18,55 → 18,41 | 0.989× [0.941, 1.035] | 18,48 → 18,42 | 0.994× [0.982, 1.025] | 5,08 |
| RSS corrente a fine telemetria | MiB | 9,594 → 9,719 | 1.015× [1.008, 1.016] | 10,062 → 10,062 | 1.003× [0.986, 1.016] | 7,188 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 260,801 → 260,801 | 1.000× [1.000, 1.000] | 261,402 → 261,402 | 1.000× [1.000, 1.000] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 23,740 → 23,935 | 1.009× [1.008, 1.014] | 24,141 → 23,959 | 1.005× [0.989, 1.008] | 1,705 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 492,215 → 510,559 | 1.025× [1.001, 1.064] | 518,418 → 470,882 | 1.013× [0.857, 1.082] | 35,172 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 137 → 144 | 1.058× [1.036, 1.099] | 142 → 139 | 0.993× [0.916, 1.042] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,594 → 9,719 | 1.015× [1.008, 1.016] | 10,062 → 10,062 | 1.003× [0.986, 1.016] | 7,188 |
| Intervallo wall della telemetria | s | 10,986 → 10,896 | 0.991× [0.986, 0.992] | 10,827 → 10,911 | 0.995× [0.992, 1.011] | 6,883 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 48,58 → 47,92 | 0.978× [0.968, 0.989] | 48,16 → 47,58 | 0.989× [0.980, 0.999] | 82,46 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 138,47 → 136,65 | 0.996× [0.975, 1.001] | 138,43 → 138,64 | 1.001× [0.989, 1.026] | 48.651,62 |
| DELETE batch · frequenza di servizio | op/s | 36,01 → 35,48 | 0.983× [0.970, 0.992] | 35,73 → 35,31 | 0.996× [0.985, 0.998] | 82,30 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 49,71 → 49,07 | 0.993× [0.974, 1.001] | 48,92 → 49,56 | 1.006× [0.998, 1.020] | 84,56 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 227,00 → 230,41 | 1.015× [0.998, 1.016] | 227,68 → 229,73 | 1.011× [1.009, 1.014] | 16.177,42 |
| INSERT batch · frequenza di servizio | op/s | 40,78 → 40,46 | 0.997× [0.978, 1.003] | 40,27 → 40,74 | 1.007× [1.001, 1.018] | 84,11 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 47,70 → 47,94 | 1.002× [0.998, 1.016] | 48,13 → 48,54 | 0.993× [0.991, 1.021] | 84,62 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 137,81 → 136,91 | 0.991× [0.988, 1.010] | 138,47 → 138,55 | 1.004× [1.001, 1.005] | 28.590,13 |
| UPDATE batch · frequenza di servizio | op/s | 35,40 → 35,48 | 0.999× [0.995, 1.014] | 35,74 → 35,95 | 0.996× [0.994, 1.016] | 84,29 |
| Consolidamento | ms | 0 → 0 | — | 25,980 → 25,126 | 1.002× [0.966, 1.040] | 0 |
| Commit in preparazione | ms | 22,129 → 20,441 | 0.961× [0.839, 0.972] | 20,408 → 19,478 | 0.954× [0.946, 1.049] | 8,398 |
| Caricamento in preparazione | ms | 3,266 → 2,869 | 0.877× [0.692, 0.948] | 2,871 → 2,867 | 0.991× [0.988, 1.015] | 4,741 |
| Preparazione | ms | 51,345 → 48,334 | 0.965× [0.941, 1.004] | 76,216 → 73,712 | 0.995× [0.952, 1.015] | 23,168 |
| Apertura e schema in preparazione | ms | 24,074 → 26,070 | 1.053× [0.969, 1.083] | 26,942 → 26,371 | 0.989× [0.934, 1.005] | 9,515 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 61,85 → 61,32 | 1.009× [0.979, 1.028] | 60,23 → 59,74 | 1.005× [0.968, 1.023] | 82,95 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 180,25 → 178,40 | 0.994× [0.990, 1.003] | 180,86 → 180,84 | 0.998× [0.995, 1.007] | 80.054,12 |
| DELETE singolo · frequenza di servizio | op/s | 45,97 → 45,64 | 1.005× [0.982, 1.022] | 45,19 → 44,92 | 1.005× [0.975, 1.016] | 82,84 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 63,53 → 63,62 | 1.008× [0.979, 1.010] | 60,89 → 61,07 | 1.015× [1.001, 1.034] | 84,06 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 232,86 → 237,21 | 1.017× [1.009, 1.024] | 235,27 → 239,00 | 1.017× [1.006, 1.018] | 69.253,76 |
| INSERT singolo · frequenza di servizio | op/s | 50,01 → 50,09 | 1.008× [0.987, 1.013] | 48,37 → 48,64 | 1.016× [1.004, 1.028] | 83,94 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 63,20 → 63,17 | 0.994× [0.981, 1.020] | 61,77 → 63,45 | 0.992× [0.989, 1.039] | 84,43 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 195,26 → 193,68 | 0.999× [0.972, 1.005] | 195,23 → 195,32 | 0.997× [0.995, 1.000] | 43.537,41 |
| UPDATE singolo · frequenza di servizio | op/s | 47,84 → 47,63 | 0.995× [0.987, 1.008] | 46,81 → 47,89 | 0.994× [0.990, 1.029] | 84,25 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 28,008 → 28,077 | 1.003× [1.002, 1.004] | 28,056 → 28,087 | 0.999× [0.984, 1.002] | 11,954 |
| DELETE batch · P95 | ms | 29,037 → 29,140 | 1.004× [1.001, 1.068] | 29,100 → 29,115 | 1.001× [0.999, 1.003] | 12,046 |
| DELETE batch · minimo dei campioni | ms | 25,974 → 26,099 | 1.036× [1.005, 1.039] | 26,160 → 26,090 | 0.997× [0.961, 1.000] | 11,005 |
| DELETE batch · massimo dei campioni | ms | 29,120 → 29,218 | 1.002× [1.000, 1.241] | 29,138 → 31,167 | 1.070× [1.065, 1.144] | 15,987 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 20,802 → 20,816 | 1.002× [0.993, 1.004] | 20,810 → 20,786 | 0.996× [0.984, 1.005] | 11,931 |
| DELETE batch, commit e checkpoint · P95 | ms | 21,845 → 21,855 | 1.002× [0.999, 1.082] | 21,934 → 21,901 | 1.000× [0.996, 1.001] | 12,037 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 18,532 → 18,810 | 1.049× [1.015, 1.050] | 18,995 → 18,807 | 0.990× [0.960, 1.009] | 10,996 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 21,923 → 21,926 | 1.001× [0.998, 1.310] | 21,967 → 23,861 | 1.086× [1.082, 1.206] | 15,961 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | ms | 7,200 → 7,316 | 1.004× [1.000, 1.029] | 7,204 → 7,206 | 1.002× [0.981, 1.012] | 0,021 |
| DELETE batch, esecuzione · P95 | ms | 7,364 → 7,391 | 0.992× [0.986, 1.022] | 7,420 → 7,335 | 0.994× [0.952, 0.999] | 0,025 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 7,049 → 7,214 | 1.024× [0.996, 1.029] | 7,086 → 7,128 | 1.009× [1.006, 1.013] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 7,432 → 7,405 | 0.994× [0.975, 1.001] | 7,456 → 7,365 | 0.993× [0.863, 1.007] | 0,026 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 24,882 → 24,994 | 1.003× [0.969, 1.021] | 24,962 → 24,928 | 1.000× [0.997, 1.036] | 11,934 |
| INSERT batch · P95 | ms | 25,964 → 25,956 | 0.999× [0.992, 1.036] | 25,960 → 25,930 | 0.998× [0.998, 1.000] | 12,021 |
| INSERT batch · minimo dei campioni | ms | 22,052 → 21,950 | 0.952× [0.908, 1.047] | 22,964 → 22,046 | 0.964× [0.958, 0.992] | 10,904 |
| INSERT batch · massimo dei campioni | ms | 25,983 → 25,986 | 0.999× [0.897, 1.242] | 26,976 → 25,964 | 0.962× [0.957, 1.000] | 12,047 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 20,453 → 20,566 | 1.008× [0.964, 1.024] | 20,541 → 20,582 | 1.002× [0.998, 1.043] | 11,876 |
| INSERT batch, commit e checkpoint · P95 | ms | 21,547 → 21,613 | 1.001× [1.001, 1.045] | 21,589 → 21,599 | 1.000× [0.992, 1.004] | 11,958 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 17,816 → 17,596 | 0.943× [0.885, 1.053] | 18,597 → 17,737 | 0.958× [0.954, 0.992] | 10,839 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 21,601 → 21,636 | 0.998× [0.880, 1.301] | 22,490 → 21,693 | 0.965× [0.955, 1.003] | 12,006 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | ms | 4,407 → 4,342 | 0.986× [0.985, 1.002] | 4,389 → 4,343 | 0.988× [0.985, 0.989] | 0,062 |
| INSERT batch, esecuzione · P95 | ms | 4,456 → 4,399 | 0.987× [0.974, 1.001] | 4,504 → 4,413 | 0.977× [0.964, 1.001] | 0,073 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 4,291 → 4,266 | 1.000× [0.984, 1.019] | 4,231 → 4,269 | 1.018× [1.004, 1.019] | 0,024 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 4,567 → 4,404 | 0.975× [0.964, 0.982] | 4,520 → 4,490 | 0.997× [0.960, 1.001] | 0,084 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 28,270 → 28,203 | 0.998× [0.997, 1.001] | 28,222 → 27,757 | 0.998× [0.964, 0.998] | 11,965 |
| UPDATE batch · P95 | ms | 29,341 → 29,197 | 0.993× [0.992, 0.999] | 29,267 → 29,145 | 0.996× [0.995, 0.996] | 12,009 |
| UPDATE batch · minimo dei campioni | ms | 26,200 → 26,184 | 0.999× [0.992, 1.047] | 25,051 → 26,406 | 1.039× [1.037, 1.083] | 10,116 |
| UPDATE batch · massimo dei campioni | ms | 30,211 → 29,292 | 0.970× [0.832, 1.035] | 29,277 → 29,249 | 0.999× [0.997, 1.001] | 12,074 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 20,991 → 20,923 | 0.995× [0.988, 1.000] | 20,982 → 20,528 | 0.996× [0.953, 0.998] | 11,926 |
| UPDATE batch, commit e checkpoint · P95 | ms | 22,049 → 21,934 | 0.995× [0.994, 0.997] | 21,962 → 21,881 | 0.996× [0.995, 0.999] | 11,973 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 18,940 → 18,964 | 1.000× [0.997, 1.046] | 17,907 → 19,262 | 1.057× [1.049, 1.125] | 10,078 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 23,037 → 22,069 | 0.958× [0.787, 1.041] | 22,009 → 22,066 | 1.003× [0.995, 1.006] | 12,055 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 7,275 → 7,292 | 1.004× [0.987, 1.021] | 7,221 → 7,224 | 0.997× [0.996, 1.000] | 0,035 |
| UPDATE batch, esecuzione · P95 | ms | 7,479 → 7,409 | 0.990× [0.970, 0.996] | 7,416 → 7,300 | 0.984× [0.979, 0.985] | 0,049 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 6,995 → 7,196 | 1.029× [1.004, 1.032] | 7,048 → 7,132 | 1.012× [1.009, 1.014] | 0,015 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 7,834 → 7,578 | 0.967× [0.906, 1.030] | 7,449 → 7,351 | 0.983× [0.972, 0.996] | 0,080 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 21,943 → 21,870 | 0.984× [0.981, 0.997] | 21,985 → 21,983 | 0.997× [0.962, 1.003] | 11,980 |
| DELETE singolo · P95 | ms | 22,919 → 22,947 | 0.994× [0.959, 1.003] | 23,827 → 23,702 | 1.002× [0.995, 1.081] | 12,079 |
| DELETE singolo · minimo dei campioni | ms | 19,003 → 19,956 | 1.003× [0.996, 1.099] | 20,021 → 19,994 | 1.005× [0.947, 1.046] | 10,970 |
| DELETE singolo · massimo dei campioni | ms | 23,005 → 22,986 | 0.998× [0.822, 1.248] | 26,913 → 25,955 | 0.964× [0.963, 1.152] | 16,058 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 16,406 → 16,259 | 0.974× [0.974, 0.991] | 16,408 → 16,459 | 0.994× [0.947, 1.005] | 11,966 |
| DELETE singolo, commit e checkpoint · P95 | ms | 17,461 → 17,394 | 0.979× [0.948, 1.005] | 18,284 → 18,193 | 0.999× [0.995, 1.096] | 12,069 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 13,671 → 14,487 | 1.015× [0.988, 1.117] | 14,641 → 14,517 | 1.014× [0.921, 1.051] | 10,964 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 17,461 → 17,452 | 0.996× [0.772, 1.334] | 21,146 → 20,260 | 0.958× [0.948, 1.211] | 16,043 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | ms | 5,501 → 5,562 | 1.003× [1.001, 1.027] | 5,533 → 5,520 | 0.999× [0.991, 1.009] | 0,012 |
| DELETE singolo, esecuzione · P95 | ms | 5,683 → 5,655 | 0.995× [0.920, 1.008] | 5,666 → 5,644 | 1.002× [0.983, 1.009] | 0,016 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 5,370 → 5,432 | 1.012× [1.005, 1.044] | 5,387 → 5,454 | 1.013× [0.997, 1.014] | 0,005 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 6,379 → 5,728 | 0.898× [0.797, 1.124] | 5,766 → 5,752 | 0.995× [0.994, 1.002] | 0,021 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 20,196 → 20,132 | 0.994× [0.975, 1.025] | 20,234 → 20,220 | 0.973× [0.957, 1.003] | 11,964 |
| INSERT singolo · P95 | ms | 21,165 → 21,166 | 0.999× [0.999, 1.001] | 24,165 → 21,180 | 0.879× [0.788, 0.996] | 12,041 |
| INSERT singolo · minimo dei campioni | ms | 19,108 → 18,190 | 0.952× [0.945, 1.010] | 18,246 → 19,122 | 0.997× [0.992, 1.049] | 10,896 |
| INSERT singolo · massimo dei campioni | ms | 21,194 → 21,282 | 1.004× [0.973, 1.048] | 26,980 → 26,958 | 1.000× [0.977, 1.000] | 12,941 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 15,951 → 15,904 | 0.997× [0.992, 1.034] | 15,976 → 16,007 | 0.969× [0.953, 1.007] | 11,948 |
| INSERT singolo, commit e checkpoint · P95 | ms | 16,929 → 17,002 | 1.004× [0.999, 1.006] | 19,913 → 17,042 | 0.857× [0.762, 0.998] | 12,026 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 14,821 → 13,982 | 0.945× [0.934, 1.002] | 14,090 → 14,980 | 0.999× [0.989, 1.065] | 10,874 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 16,951 → 17,044 | 1.004× [0.998, 1.011] | 22,511 → 22,507 | 1.000× [0.960, 1.005] | 12,922 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | ms | 4,243 → 4,193 | 0.988× [0.982, 1.002] | 4,227 → 4,162 | 0.985× [0.983, 0.989] | 0,014 |
| INSERT singolo, esecuzione · P95 | ms | 4,328 → 4,272 | 0.987× [0.942, 1.007] | 4,363 → 4,269 | 0.967× [0.965, 1.012] | 0,020 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 4,131 → 4,110 | 0.984× [0.977, 1.021] | 4,113 → 4,115 | 1.007× [0.991, 1.009] | 0,006 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 4,967 → 4,340 | 0.867× [0.724, 1.109] | 4,548 → 4,459 | 0.997× [0.980, 1.002] | 0,021 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 21,172 → 21,151 | 1.000× [0.997, 1.020] | 21,172 → 21,151 | 0.999× [0.998, 1.000] | 11,970 |
| UPDATE singolo · P95 | ms | 22,208 → 22,181 | 0.999× [0.997, 1.042] | 22,186 → 22,267 | 1.004× [1.003, 1.146] | 12,008 |
| UPDATE singolo · minimo dei campioni | ms | 15,718 → 16,644 | 1.002× [0.997, 1.062] | 15,777 → 16,600 | 1.056× [1.003, 1.122] | 10,133 |
| UPDATE singolo · massimo dei campioni | ms | 22,214 → 22,975 | 1.001× [0.992, 1.040] | 29,069 → 23,134 | 1.000× [0.769, 1.044] | 12,045 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 15,831 → 15,743 | 1.005× [0.982, 1.043] | 15,832 → 15,792 | 0.995× [0.993, 1.003] | 11,939 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 16,831 → 16,739 | 0.995× [0.988, 1.056] | 16,835 → 16,872 | 1.003× [0.999, 1.151] | 11,983 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 13,676 → 14,665 | 1.072× [1.045, 1.074] | 14,199 → 13,762 | 0.973× [0.943, 0.995] | 10,116 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 16,889 → 17,557 | 0.996× [0.992, 1.054] | 23,255 → 17,656 | 1.024× [0.719, 1.042] | 12,030 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | ms | 5,380 → 5,434 | 1.002× [0.998, 1.027] | 5,397 → 5,381 | 1.000× [0.997, 1.006] | 0,022 |
| UPDATE singolo, esecuzione · P95 | ms | 5,447 → 5,480 | 1.005× [0.979, 1.036] | 5,517 → 5,421 | 0.990× [0.982, 1.023] | 0,048 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 145,750 → 122,083 | 0.833× [0.666, 0.985] | 163,208 → 158,708 | 0.990× [0.910, 1.001] | 7,959 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 5,503 → 5,524 | 1.004× [0.984, 1.038] | 5,519 → 5,478 | 0.998× [0.984, 1.041] | 0,056 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 96,656 → 96,656 | 1.000× [0.999, 1.001] | 96,875 → 96,875 | 1.000× [0.999, 1.001] | 0,133 |
| File principale | MiB | 84,844 → 84,844 | 1.000× [1.000, 1.000] | 89,281 → 89,281 | 1.000× [1.000, 1.000] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,745 → 2,745 | 1.000× [1.000, 1.000] | 2,670 → 2,670 | 1.000× [1.000, 1.002] | 26,088 |
| Potenza media attribuita | W | 0,4587 → 0,4566 | 0.998× [0.984, 0.998] | 0,4607 → 0,4551 | 0.991× [0.988, 0.996] | 0,0059 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2.617 → 2.612 | 1.000× [0.987, 1.002] | 2.621 → 2.615 | 1.008× [0.996, 1.011] | 1.544 |
| CPU di sistema | ms | 276,089 → 276,391 | 1.001× [0.993, 1.002] | 275,919 → 278,703 | 1.009× [1.008, 1.028] | 60,213 |
| CPU totale | s | 1,063 → 1,056 | 0.992× [0.988, 1.001] | 1,069 → 1,060 | 0.992× [0.992, 0.992] | 0,074 |
| CPU utente | ms | 786,724 → 783,212 | 0.992× [0.982, 1.001] | 792,190 → 779,850 | 0.987× [0.980, 0.987] | 13,758 |
| Occupazione CPU del processo | % | 35,72 → 35,34 | 0.990× [0.986, 0.992] | 35,54 → 35,16 | 0.997× [0.988, 1.000] | 5,12 |
| RSS corrente a fine telemetria | MiB | 11,594 → 11,781 | 1.016× [0.852, 1.016] | 15,203 → 15,391 | 1.012× [1.009, 1.013] | 8,719 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 232,898 → 232,898 | 1.000× [1.000, 1.000] | 238,418 → 238,418 | 1.000× [1.000, 1.002] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 78,431 → 77,660 | 0.993× [0.990, 1.005] | 79,119 → 79,505 | 1.005× [0.995, 1.010] | 2,400 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,373 → 1,365 | 0.994× [0.990, 1.009] | 1,385 → 1,372 | 0.988× [0.986, 0.992] | 0,009 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 156 → 163 | 1.045× [0.568, 1.065] | 258 → 266 | 1.027× [1.012, 1.035] | 125 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,594 → 11,781 | 1.016× [0.852, 1.016] | 15,203 → 15,391 | 1.012× [1.009, 1.013] | 8,719 |
| Intervallo wall della telemetria | s | 2,969 → 2,999 | 1.007× [0.996, 1.011] | 3,012 → 2,999 | 0.995× [0.992, 1.005] | 1,444 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 11,29 → 16,61 | 1.080× [0.998, 1.585] | 11,85 → 12,02 | 1.015× [0.873, 1.062] | 83,62 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 15,09 → 15,10 | 0.980× [0.975, 1.008] | 15,22 → 15,05 | 0.990× [0.942, 1.005] | 80.627,82 |
| DELETE batch · frequenza di servizio | op/s | 6,46 → 7,91 | 1.025× [0.991, 1.276] | 6,66 → 6,68 | 1.003× [0.906, 1.037] | 83,50 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 11,24 → 16,62 | 1.072× [1.012, 1.527] | 11,89 → 11,89 | 1.007× [0.988, 1.080] | 81,56 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 27,16 → 27,26 | 0.999× [0.989, 1.013] | 27,00 → 27,47 | 1.015× [0.965, 1.017] | 30.638,51 |
| INSERT batch · frequenza di servizio | op/s | 7,97 → 10,33 | 1.050× [1.008, 1.318] | 8,26 → 8,32 | 0.997× [0.993, 1.060] | 81,33 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 11,76 → 14,92 | 1.095× [0.999, 1.332] | 12,54 → 11,58 | 0.924× [0.672, 1.090] | 81,23 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 15,29 → 15,00 | 0.974× [0.961, 0.981] | 15,63 → 15,05 | 0.968× [0.960, 0.981] | 28.616,94 |
| UPDATE batch · frequenza di servizio | op/s | 6,65 → 7,43 | 1.024× [0.991, 1.152] | 6,96 → 6,55 | 0.940× [0.793, 1.042] | 80,96 |
| Consolidamento | ms | 0 → 0 | — | 105,872 → 128,821 | 1.243× [1.129, 3.091] | 0 |
| Commit in preparazione | ms | 86,835 → 57,623 | 0.884× [0.664, 0.929] | 62,862 → 85,789 | 1.162× [0.801, 1.365] | 15,348 |
| Caricamento in preparazione | ms | 20,543 → 20,568 | 0.999× [0.962, 1.010] | 20,613 → 20,873 | 1.024× [0.984, 1.051] | 48,535 |
| Preparazione | ms | 133,015 → 103,288 | 0.905× [0.777, 0.961] | 215,744 → 263,351 | 1.237× [1.159, 1.903] | 74,638 |
| Apertura e schema in preparazione | ms | 26,790 → 25,147 | 0.981× [0.909, 1.027] | 26,534 → 28,866 | 1.103× [1.006, 1.356] | 10,641 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 52,27 → 56,42 | 1.014× [1.012, 1.282] | 27,87 → 24,39 | 0.792× [0.748, 1.039] | 73,87 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 21,16 → 20,55 | 0.975× [0.955, 0.982] | 20,97 → 20,38 | 0.987× [0.932, 0.993] | 98.363,88 |
| DELETE singolo · frequenza di servizio | op/s | 15,00 → 15,10 | 0.985× [0.971, 1.052] | 11,97 → 11,20 | 0.899× [0.843, 1.014] | 73,80 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 51,09 → 59,50 | 1.190× [1.009, 1.198] | 25,54 → 21,39 | 0.837× [0.647, 1.072] | 71,62 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 27,44 → 27,24 | 0.993× [0.984, 1.009] | 27,17 → 27,04 | 0.994× [0.946, 1.001] | 124.569,20 |
| INSERT singolo · frequenza di servizio | op/s | 17,85 → 18,81 | 1.054× [1.009, 1.055] | 13,15 → 11,96 | 0.909× [0.772, 1.038] | 71,59 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 48,06 → 58,94 | 1.231× [0.978, 1.399] | 59,94 → 45,89 | 0.766× [0.569, 1.018] | 81,79 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 31,41 → 30,94 | 0.987× [0.978, 0.992] | 31,55 → 30,98 | 0.981× [0.944, 0.992] | 91.600,26 |
| UPDATE singolo · frequenza di servizio | op/s | 18,97 → 20,31 | 1.071× [0.987, 1.146] | 20,49 → 18,49 | 0.894× [0.773, 1.002] | 81,69 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 154,801 → 126,671 | 0.979× [0.794, 1.006] | 152,141 → 149,886 | 0.985× [0.962, 1.171] | 11,982 |
| DELETE batch · minimo dei campioni | ms | 152,774 → 124,212 | 0.969× [0.760, 1.017] | 141,488 → 146,994 | 0.983× [0.966, 1.039] | 11,932 |
| DELETE batch · massimo dei campioni | ms | 156,915 → 128,335 | 0.977× [0.796, 1.005] | 156,827 → 153,600 | 0.969× [0.964, 1.155] | 12,044 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 88,676 → 61,275 | 0.941× [0.649, 0.994] | 87,469 → 83,446 | 0.953× [0.915, 1.291] | 11,971 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 87,571 → 57,883 | 0.895× [0.592, 1.003] | 77,227 → 81,214 | 0.948× [0.868, 1.052] | 11,902 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 89,371 → 61,405 | 0.941× [0.651, 1.008] | 88,455 → 88,173 | 0.963× [0.960, 1.265] | 12,036 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | ms | 65,430 → 66,328 | 1.026× [0.993, 1.034] | 66,194 → 66,521 | 1.029× [0.988, 1.053] | 0,009 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 65,201 → 65,395 | 1.032× [0.988, 1.038] | 63,266 → 65,778 | 1.029× [1.024, 1.070] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 66,746 → 66,929 | 0.996× [0.995, 1.012] | 67,750 → 67,091 | 0.981× [0.968, 1.063] | 0,021 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 124,884 → 97,861 | 0.958× [0.771, 0.994] | 122,794 → 118,879 | 0.983× [0.931, 1.017] | 12,059 |
| INSERT batch · minimo dei campioni | ms | 123,802 → 94,754 | 0.957× [0.726, 0.992] | 104,731 → 116,954 | 1.098× [0.937, 1.202] | 11,928 |
| INSERT batch · massimo dei campioni | ms | 126,873 → 98,862 | 0.943× [0.779, 0.990] | 130,871 → 124,858 | 0.925× [0.882, 0.960] | 12,829 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 88,266 → 61,145 | 0.950× [0.663, 0.992] | 85,513 → 82,450 | 0.986× [0.903, 1.011] | 12,011 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 86,793 → 57,982 | 0.932× [0.615, 0.992] | 67,263 → 80,830 | 1.140× [0.914, 1.334] | 11,904 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 90,227 → 61,824 | 0.917× [0.685, 0.982] | 94,236 → 88,366 | 0.874× [0.843, 0.960] | 12,800 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | ms | 36,771 → 36,771 | 0.999× [0.994, 1.007] | 37,016 → 36,401 | 0.992× [0.983, 1.034] | 0,027 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 36,645 → 36,457 | 0.995× [0.992, 1.003] | 36,634 → 36,094 | 0.984× [0.980, 1.047] | 0,023 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 37,033 → 36,825 | 1.002× [0.975, 1.030] | 37,280 → 36,729 | 0.985× [0.981, 1.029] | 0,047 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 150,476 → 132,064 | 0.987× [0.848, 1.005] | 149,189 → 151,306 | 1.014× [0.960, 1.197] | 12,017 |
| UPDATE batch · minimo dei campioni | ms | 150,091 → 120,837 | 0.977× [0.754, 0.994] | 129,239 → 149,727 | 1.166× [0.970, 1.184] | 11,932 |
| UPDATE batch · massimo dei campioni | ms | 150,740 → 154,855 | 1.000× [0.967, 1.027] | 155,069 → 157,309 | 1.014× [0.950, 1.417] | 12,997 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 85,808 → 60,553 | 0.926× [0.677, 0.981] | 85,168 → 84,945 | 0.997× [0.921, 1.382] | 11,976 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 83,258 → 55,727 | 0.917× [0.582, 0.993] | 64,070 → 82,255 | 1.284× [0.934, 1.346] | 11,879 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 86,010 → 88,518 | 0.985× [0.897, 1.029] | 91,671 → 89,899 | 0.981× [0.899, 1.792] | 12,981 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | ms | 64,730 → 66,113 | 1.029× [0.997, 1.039] | 64,061 → 66,358 | 1.033× [1.020, 1.037] | 0,037 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 64,668 → 65,110 | 1.026× [1.005, 1.036] | 63,398 → 65,610 | 1.034× [1.026, 1.035] | 0,015 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 66,371 → 67,095 | 1.048× [1.004, 1.077] | 64,603 → 67,410 | 1.032× [1.014, 1.053] | 0,053 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 66,788 → 65,937 | 1.015× [0.956, 1.034] | 67,756 → 67,883 | 1.030× [0.989, 1.221] | 11,946 |
| DELETE singolo · minimo dei campioni | ms | 66,321 → 65,808 | 1.008× [0.926, 1.029] | 64,863 → 66,004 | 1.020× [1.001, 1.202] | 11,895 |
| DELETE singolo · massimo dei campioni | ms | 66,856 → 66,932 | 1.001× [0.969, 1.047] | 117,943 → 134,053 | 1.158× [0.978, 1.215] | 16,807 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 19,243 → 18,200 | 1.002× [0.809, 1.006] | 18,667 → 19,411 | 1.002× [0.937, 1.748] | 11,942 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 18,635 → 16,699 | 0.969× [0.718, 0.999] | 18,594 → 18,581 | 1.162× [0.969, 1.472] | 11,877 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 19,516 → 18,271 | 0.955× [0.810, 0.993] | 70,433 → 83,983 | 1.192× [0.967, 1.367] | 16,792 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | ms | 47,232 → 48,731 | 1.032× [1.019, 1.051] | 47,510 → 49,181 | 1.011× [1.007, 1.065] | 0,009 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 46,858 → 48,068 | 1.017× [1.016, 1.028] | 46,654 → 47,990 | 1.016× [1.014, 1.087] | 0,004 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 47,705 → 49,329 | 1.029× [1.021, 1.061] | 49,219 → 50,011 | 1.016× [0.997, 1.068] | 0,018 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 56,648 → 53,245 | 0.940× [0.932, 0.981] | 54,707 → 56,254 | 1.006× [1.006, 1.356] | 11,990 |
| INSERT singolo · minimo dei campioni | ms | 54,550 → 52,277 | 0.977× [0.948, 0.992] | 54,557 → 54,736 | 1.002× [1.001, 1.219] | 11,853 |
| INSERT singolo · massimo dei campioni | ms | 56,865 → 54,530 | 0.959× [0.936, 1.001] | 118,943 → 141,320 | 1.188× [0.934, 1.302] | 16,998 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 20,099 → 16,299 | 0.811× [0.805, 0.906] | 18,992 → 19,433 | 0.985× [0.954, 1.952] | 11,982 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 18,009 → 15,613 | 0.966× [0.819, 1.052] | 18,240 → 18,928 | 1.021× [1.018, 1.550] | 11,847 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 20,606 → 18,391 | 0.888× [0.761, 1.026] | 80,217 → 101,414 | 1.283× [0.914, 1.441] | 16,983 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | ms | 36,035 → 36,298 | 1.011× [1.007, 1.011] | 36,180 → 36,820 | 1.022× [1.002, 1.065] | 0,007 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 35,818 → 36,155 | 1.005× [0.999, 1.009] | 35,715 → 35,886 | 1.007× [1.005, 1.062] | 0,005 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 36,873 → 36,952 | 1.005× [0.969, 1.028] | 38,725 → 38,395 | 0.991× [0.989, 1.046] | 0,012 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 65,794 → 66,249 | 1.017× [0.992, 1.023] | 65,635 → 66,877 | 1.019× [1.002, 1.238] | 12,125 |
| UPDATE singolo · minimo dei campioni | ms | 24,465 → 15,748 | 0.600× [0.482, 1.020] | 14,596 → 27,275 | 1.417× [0.987, 2.045] | 12,024 |
| UPDATE singolo · massimo dei campioni | ms | 66,882 → 66,776 | 1.007× [0.998, 1.035] | 66,272 → 67,440 | 1.026× [0.997, 1.323] | 12,703 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 19,074 → 18,048 | 1.082× [0.946, 1.102] | 18,258 → 18,989 | 1.038× [0.983, 1.722] | 12,116 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 18,680 → 15,582 | 0.985× [0.760, 1.020] | 14,382 → 18,805 | 1.394× [0.980, 1.424] | 12,015 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 24,295 → 18,200 | 0.749× [0.480, 0.970] | 18,356 → 27,692 | 1.509× [0.984, 2.060] | 12,686 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | ms | 47,166 → 48,048 | 1.016× [1.007, 1.039] | 47,278 → 47,920 | 1.014× [1.014, 1.061] | 0,009 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 168,750 → 164,750 | 1.013× [0.907, 1.156] | 212,417 → 210,417 | 0.991× [0.965, 1.323] | 8,167 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 48,170 → 48,726 | 1.008× [1.000, 1.019] | 47,871 → 48,715 | 1.026× [1.000, 1.057] | 0,015 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 128,359 → 128,250 | 1.000× [0.999, 1.000] | 170,672 → 174,562 | 1.013× [0.999, 1.024] | 1,195 |
| File principale | MiB | 120,062 → 120,062 | 1.000× [1.000, 1.000] | 162,484 → 162,484 | 1.000× [1.000, 1.000] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,442 → 3,375 | 0.980× [0.980, 0.980] | 3,045 → 2,987 | 0.981× [0.980, 0.981] | 0,399 |
| Potenza media attribuita | W | 0,9252 → 1,0448 | 0.994× [0.994, 1.129] | 0,9694 → 0,9036 | 0.935× [0.848, 0.999] | 0,0363 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 881 → 874 | 0.992× [0.981, 1.004] | 1.072 → 1.058 | 0.987× [0.970, 1.044] | 226 |
| CPU di sistema | ms | 301,703 → 273,866 | 0.895× [0.864, 0.925] | 347,806 → 306,928 | 0.887× [0.882, 1.000] | 7,294 |
| CPU totale | s | 1,419 → 1,398 | 0.985× [0.977, 0.992] | 1,522 → 1,490 | 0.979× [0.973, 0.992] | 0,026 |
| CPU utente | s | 1,119 → 1,130 | 1.009× [1.007, 1.010] | 1,178 → 1,177 | 0.998× [0.990, 1.008] | 0,019 |
| Occupazione CPU del processo | % | 70,67 → 79,91 | 1.004× [1.002, 1.131] | 74,48 → 69,71 | 0.938× [0.864, 1.005] | 10,91 |
| RSS corrente a fine telemetria | MiB | 25,531 → 25,609 | 1.003× [1.002, 1.004] | 25,734 → 25,891 | 1.009× [1.004, 1.015] | 23,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 413,297 → 405,223 | 0.980× [0.980, 0.980] | 494,723 → 485,391 | 0.981× [0.980, 0.981] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 204,360 → 231,930 | 0.997× [0.993, 1.135] | 242,108 → 227,560 | 0.940× [0.853, 1.013] | 1,902 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,865 → 1,825 | 0.977× [0.976, 0.982] | 1,981 → 1,934 | 0.974× [0.968, 0.976] | 0,009 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 879 → 818 | 0.931× [0.928, 0.931] | 871 → 814 | 0.938× [0.930, 0.947] | 993 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,531 → 25,609 | 1.003× [1.002, 1.004] | 25,734 → 25,891 | 1.009× [1.004, 1.015] | 23,672 |
| Intervallo wall della telemetria | s | 2,022 → 1,747 | 0.983× [0.864, 0.988] | 2,043 → 2,133 | 1.044× [0.968, 1.148] | 0,251 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,613 |
| Preparazione e interruzione del processo figlio | ms | 52,491 → 51,684 | 0.999× [0.914, 1.025] | 70,734 → 70,772 | 1.001× [0.989, 1.004] | 28,154 |
| Riapertura | ms | 4,154 → 4,430 | 1.022× [1.005, 1.069] | 4,273 → 4,447 | 1.047× [1.014, 1.049] | 0,579 |
| Preparazione | ms | 52,491 → 51,684 | 0.999× [0.914, 1.025] | 70,734 → 70,772 | 1.001× [0.989, 1.004] | 28,154 |
| Verifica dei risultati | µs | 467,875 → 338,667 | 0.802× [0.724, 0.821] | 664,500 → 484,458 | 0.752× [0.729, 0.860] | 188,459 |
| Durata totale del recupero nel processo padre | ms | 4,640 → 4,785 | 1.002× [0.992, 1.036] | 4,914 → 4,956 | 1.009× [1.001, 1.010] | 9,641 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 400 → 400 | 1.000× [1.000, 1.000] | 704 → 704 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 400 → 400 | 1.000× [1.000, 1.000] | 704 → 704 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 400 → 400 | 1.000× [1.000, 1.000] | 704 → 704 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 6,703 → 6,750 | 1.007× [1.007, 1.009] | 6,859 → 6,906 | 1.011× [1.007, 1.011] | 6,703 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0,0383 → 0,0405 | 1.005× [0.937, 1.057] | 0,0359 → 0,0354 | 0.997× [0.557, 1.033] | 0,0997 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 4 → 3 | 0.750× [0.750, 1.333] | 3 → 3 | 1.000× [1.000, 1.250] | 11 |
| CPU di sistema | µs | 349 → 323 | 0.930× [0.926, 1.074] | 425 → 499 | 1.174× [1.053, 1.191] | 803 |
| CPU totale | ms | 0,787 → 0,648 | 0.885× [0.823, 0.928] | 1,014 → 0,929 | 0.948× [0.916, 0.961] | 1,135 |
| CPU utente | µs | 438 → 325 | 0.813× [0.742, 0.844] | 574 → 425 | 0.740× [0.730, 0.881] | 332 |
| Occupazione CPU del processo | % | 17,02 → 13,53 | 0.892× [0.795, 0.926] | 20,64 → 18,74 | 0.939× [0.908, 0.960] | 11,74 |
| RSS corrente a fine telemetria | MiB | 6,703 → 6,750 | 1.007× [1.007, 1.009] | 6,859 → 6,906 | 1.011× [1.007, 1.011] | 6,688 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,621 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 6,483 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 177,214 → 194,091 | 1.007× [0.929, 1.095] | 176,576 → 177,040 | 0.998× [0.562, 1.043] | 963,927 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 81 → 84 | 1.037× [1.037, 1.050] | 91 → 94 | 1.044× [1.033, 1.056] | 84 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,703 → 6,750 | 1.007× [1.007, 1.009] | 6,859 → 6,906 | 1.011× [1.007, 1.011] | 6,703 |
| Intervallo wall della telemetria | ms | 4,640 → 4,785 | 1.002× [0.992, 1.036] | 4,914 → 4,956 | 1.009× [1.001, 1.010] | 9,641 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,140 |
| Preparazione e interruzione del processo figlio | ms | 62,427 → 63,317 | 1.007× [1.000, 1.016] | 90,769 → 89,234 | 0.983× [0.972, 1.000] | 34,300 |
| Riapertura | ms | 4,441 → 5,120 | 1.022× [1.012, 1.205] | 4,246 → 5,084 | 1.209× [1.028, 1.301] | 0,569 |
| Preparazione | ms | 62,427 → 63,317 | 1.007× [1.000, 1.016] | 90,769 → 89,234 | 0.983× [0.972, 1.000] | 34,300 |
| Verifica dei risultati | ms | 3,224 → 2,388 | 0.741× [0.733, 0.794] | 3,265 → 2,565 | 0.786× [0.762, 0.804] | 1,671 |
| Durata totale del recupero nel processo padre | ms | 7,689 → 7,543 | 0.931× [0.902, 1.007] | 7,628 → 7,658 | 1.024× [0.911, 1.108] | 10,628 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 3,141 → 3,141 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 3,141 → 3,141 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 3,141 → 3,141 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,109 → 8,156 | 1.006× [1.006, 1.006] | 8,234 → 8,297 | 1.006× [1.006, 1.008] | 8,203 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0,0258 → 0,0269 | 1.079× [0.976, 1.113] | 0,0263 → 0,0260 | 0.956× [0.846, 1.089] | 0,2739 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 4 → 5 | 1.250× [1.250, 1.667] | 4 → 4 | 1.000× [0.667, 1.000] | 11 |
| CPU di sistema | µs | 666 → 629 | 0.956× [0.920, 1.033] | 687 → 743 | 1.075× [1.011, 1.082] | 992 |
| CPU totale | ms | 3,521 → 2,711 | 0.770× [0.761, 0.818] | 3,570 → 2,883 | 0.808× [0.784, 0.820] | 2,589 |
| CPU utente | ms | 2,855 → 2,098 | 0.735× [0.715, 0.770] | 2,893 → 2,139 | 0.745× [0.716, 0.769] | 1,594 |
| Occupazione CPU del processo | % | 45,99 → 36,31 | 0.854× [0.756, 0.879] | 47,73 → 37,65 | 0.789× [0.740, 0.861] | 24,29 |
| RSS corrente a fine telemetria | MiB | 8,109 → 8,156 | 1.006× [1.006, 1.006] | 8,234 → 8,297 | 1.006× [1.006, 1.008] | 8,172 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,470 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 5,881 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0,200 → 0,200 | 1.003× [0.983, 1.004] | 0,203 → 0,199 | 0.979× [0.937, 0.992] | 2,913 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 171 → 174 | 1.018× [1.012, 1.018] | 179 → 183 | 1.017× [1.011, 1.022] | 179 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,109 → 8,156 | 1.006× [1.006, 1.006] | 8,234 → 8,297 | 1.006× [1.006, 1.008] | 8,203 |
| Intervallo wall della telemetria | ms | 7,689 → 7,543 | 0.931× [0.902, 1.007] | 7,628 → 7,658 | 1.024× [0.911, 1.108] | 10,628 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 21,021 → 19,981 | 0.906× [0.681, 1.048] | 0 |
| Scansione completa · frequenza di servizio | op/s | 4.157,97 → 5.776,52 | 1.389× [1.365, 1.451] | 3.701,02 → 5.062,07 | 1.362× [1.331, 1.384] | 8.820,45 |
| JOIN e aggregazione · frequenza di servizio | op/s | 203,39 → 2.684,68 | 13.198× [13.161, 13.293] | 201,49 → 2.344,08 | 11.611× [11.538, 11.743] | 5.310,67 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 3.033,39 → 3.799,96 | 1.262× [1.220, 1.296] | 2.822,92 → 3.480,99 | 1.232× [1.213, 1.264] | 4.491,19 |
| Commit in preparazione | ms | 18,530 → 17,592 | 1.003× [0.948, 1.053] | 18,500 → 18,630 | 1.008× [1.004, 1.009] | 8,557 |
| Caricamento in preparazione | ms | 1,576 → 1,536 | 0.972× [0.955, 0.997] | 1,518 → 1,505 | 0.991× [0.953, 1.027] | 0,529 |
| Preparazione | ms | 79,531 → 79,655 | 1.001× [0.991, 1.055] | 101,085 → 101,039 | 0.988× [0.939, 1.031] | 28,932 |
| Apertura e schema in preparazione | ms | 59,425 → 60,530 | 1.018× [0.988, 1.057] | 60,074 → 60,931 | 1.036× [1.010, 1.090] | 19,823 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 12.887,98 → 13.446,90 | 1.043× [1.034, 1.062] | 6.766,29 → 6.862,74 | 1.015× [1.011, 1.049] | 47.412,24 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.642,87 → 11.891,51 | 1.025× [1.021, 1.032] | 8.864,11 → 8.985,40 | 1.025× [0.988, 1.029] | 10.444,31 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 234,750 → 168,104 | 0.716× [0.697, 0.728] | 258,500 → 191,437 | 0.734× [0.728, 0.745] | 110,770 |
| Scansione completa · P95 | µs | 240,125 → 173,125 | 0.721× [0.611, 0.740] | 268,375 → 197,875 | 0.756× [0.624, 0.756] | 119,167 |
| Scansione completa · minimo dei campioni | µs | 231,709 → 166,708 | 0.721× [0.705, 0.730] | 253,500 → 187,833 | 0.740× [0.730, 0.741] | 108,708 |
| Scansione completa · massimo dei campioni | µs | 351,209 → 261,917 | 0.757× [0.654, 0.785] | 392,958 → 304,500 | 0.775× [0.660, 0.810] | 150,916 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | ms | 4,888 → 0,363 | 0.074× [0.074, 0.074] | 4,942 → 0,419 | 0.085× [0.084, 0.085] | 0,186 |
| JOIN e aggregazione · P95 | ms | 4,972 → 0,380 | 0.077× [0.075, 0.078] | 4,988 → 0,436 | 0.087× [0.086, 0.088] | 0,196 |
| JOIN e aggregazione · minimo dei campioni | ms | 4,859 → 0,360 | 0.074× [0.074, 0.075] | 4,897 → 0,412 | 0.084× [0.084, 0.085] | 0,184 |
| JOIN e aggregazione · massimo dei campioni | ms | 5,121 → 0,499 | 0.097× [0.092, 0.098] | 5,177 → 0,559 | 0.108× [0.094, 0.112] | 0,216 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 325,250 → 258,500 | 0.790× [0.782, 0.814] | 347,938 → 282,084 | 0.811× [0.803, 0.823] | 219,812 |
| Ordinamento non indicizzato · P95 | µs | 354,917 → 281,125 | 0.776× [0.709, 0.817] | 385,917 → 303,458 | 0.793× [0.702, 0.827] | 232,042 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 318,708 → 255,084 | 0.800× [0.783, 0.825] | 344,083 → 278,208 | 0.810× [0.804, 0.816] | 216,458 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 371,333 → 312 | 0.836× [0.724, 0.840] | 402,542 → 342,625 | 0.855× [0.706, 0.857] | 265,125 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 71,250 → 69,521 | 0.976× [0.975, 0.976] | 141,104 → 138,896 | 0.984× [0.947, 0.990] | 19,020 |
| JOIN di tre tabelle · P95 | µs | 98,125 → 79,667 | 0.812× [0.812, 0.928] | 162,375 → 156,625 | 0.965× [0.900, 0.967] | 30,542 |
| JOIN di tre tabelle · minimo dei campioni | µs | 68,375 → 66,500 | 0.971× [0.966, 0.973] | 138,458 → 135,208 | 0.977× [0.969, 0.985] | 18,291 |
| JOIN di tre tabelle · massimo dei campioni | µs | 139,875 → 142,834 | 1.053× [0.911, 1.164] | 223,709 → 224,916 | 1.047× [0.916, 1.056] | 41,917 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 83,667 → 82,125 | 0.982× [0.966, 0.984] | 110,562 → 109,542 | 0.984× [0.974, 1.011] | 90,813 |
| Funzione finestra di rango · P95 | µs | 92,250 → 88,917 | 0.969× [0.916, 0.974] | 120,042 → 116,125 | 0.955× [0.947, 1.001] | 112,500 |
| Funzione finestra di rango · minimo dei campioni | µs | 81,958 → 81,208 | 0.991× [0.988, 0.993] | 108,583 → 108,791 | 0.995× [0.985, 1.012] | 90 |
| Funzione finestra di rango · massimo dei campioni | µs | 107,625 → 103,291 | 0.960× [0.856, 1.061] | 145,708 → 132,917 | 0.912× [0.882, 1.043] | 137,667 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,594 → 0,594 | 1.000× [1.000, 1.000] | 1,141 → 1,141 | 1.000× [1.000, 1.000] | 0,027 |
| File principale | MiB | 0,594 → 0,594 | 1.000× [1.000, 1.000] | 1,141 → 1,141 | 1.000× [1.000, 1.000] | 0,027 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,579 → 0 | 0.000× [0.000, 0.000] | 0,822 → 0 | 0.000× [0.000, 0.000] | 0 |
| Potenza media attribuita | W | 1,2974 → 1,3950 | 1.075× [1.074, 1.109] | 1,2878 → 1,1129 | 0.864× [0.861, 0.884] | 0,9708 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 22 → 0 | 0.000× [0.000, 0.000] | 21 → 0 | 0.000× [0.000, 0.000] | 0 |
| CPU di sistema | ms | 61,176 → 1,116 | 0.018× [0.017, 0.018] | 62,269 → 1,972 | 0.032× [0.031, 0.032] | 0,269 |
| CPU totale | ms | 113,784 → 20,546 | 0.181× [0.178, 0.181] | 117,669 → 24,526 | 0.208× [0.206, 0.209] | 14,006 |
| CPU utente | ms | 52,608 → 19,499 | 0.371× [0.363, 0.373] | 55,418 → 22,554 | 0.407× [0.400, 0.409] | 13,772 |
| Occupazione CPU del processo | % | 99,75 → 100,04 | 1.003× [1.003, 1.003] | 99,76 → 100,03 | 1.003× [1.003, 1.003] | 100,05 |
| RSS corrente a fine telemetria | MiB | 9,344 → 9,266 | 0.992× [0.982, 0.993] | 10,047 → 9,922 | 0.983× [0.977, 0.989] | 7,266 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 960 → 0 | 0.000× [0.000, 0.000] | 960 → 0 | 0.000× [0.000, 0.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 8,219 → 0 | 0.000× [0.000, 0.000] | 7,948 → 0 | 0.000× [0.000, 0.000] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 147,623 → 28,753 | 0.194× [0.194, 0.196] | 151,907 → 27,298 | 0.180× [0.180, 0.182] | 13,586 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 95 → 89 | 0.937× [0.890, 0.937] | 99 → 83 | 0.860× [0.828, 0.883] | 37 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,344 → 9,266 | 0.992× [0.982, 0.993] | 10,047 → 9,922 | 0.983× [0.977, 0.989] | 7,266 |
| Intervallo wall della telemetria | ms | 114,059 → 20,537 | 0.181× [0.177, 0.181] | 117,955 → 24,520 | 0.208× [0.205, 0.209] | 14,000 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 27,982 → 27,099 | 1.000× [0.926, 1.003] | 0 |
| Scansione completa · frequenza di servizio | op/s | 433,78 → 606,54 | 1.395× [1.385, 1.567] | 409,09 → 555,74 | 1.358× [1.358, 1.405] | 909,13 |
| JOIN e aggregazione · frequenza di servizio | op/s | 15,54 → 158,51 | 10.184× [10.168, 10.842] | 15,57 → 152,57 | 9.837× [9.754, 9.864] | 543,09 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 251,23 → 299,39 | 1.189× [1.182, 1.286] | 244,31 → 287,44 | 1.177× [1.172, 1.189] | 409,16 |
| Commit in preparazione | ms | 24,708 → 23,620 | 0.959× [0.879, 0.997] | 23,496 → 23,663 | 1.039× [0.998, 1.139] | 8,334 |
| Caricamento in preparazione | ms | 3,675 → 3,670 | 1.007× [0.988, 1.016] | 3,642 → 3,608 | 0.999× [0.985, 1.010] | 4,771 |
| Preparazione | ms | 86,063 → 86,361 | 1.001× [0.991, 1.003] | 116,091 → 116,491 | 1.002× [0.982, 1.030] | 33,440 |
| Apertura e schema in preparazione | ms | 58,678 → 59,833 | 1.019× [1.006, 1.037] | 61,011 → 61,201 | 1.002× [0.987, 1.003] | 20,062 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 11.926,95 → 10.930,19 | 0.936× [0.906, 1.007] | 6.161,55 → 6.148,92 | 0.992× [0.990, 1.028] | 40.955,28 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.239,25 → 11.024,98 | 0.979× [0.979, 0.999] | 8.446,62 → 8.366,76 | 0.994× [0.973, 0.999] | 9.962,65 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 2,256 → 1,598 | 0.708× [0.630, 0.714] | 2,391 → 1,749 | 0.732× [0.700, 0.734] | 1,065 |
| Scansione completa · minimo dei campioni | ms | 2,231 → 1,585 | 0.705× [0.644, 0.719] | 2,375 → 1,715 | 0.722× [0.712, 0.732] | 1,055 |
| Scansione completa · massimo dei campioni | ms | 2,615 → 1,961 | 0.752× [0.665, 0.762] | 2,811 → 2,128 | 0.759× [0.739, 0.762] | 1,328 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 64,312 → 6,267 | 0.098× [0.095, 0.098] | 64,279 → 6,522 | 0.101× [0.101, 0.102] | 1,841 |
| JOIN e aggregazione · minimo dei campioni | ms | 64,103 → 6,220 | 0.097× [0.095, 0.098] | 63,893 → 6,439 | 0.101× [0.100, 0.102] | 1,817 |
| JOIN e aggregazione · massimo dei campioni | ms | 64,795 → 6,399 | 0.099× [0.085, 0.102] | 64,587 → 6,757 | 0.105× [0.104, 0.106] | 1,870 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 3,961 → 3,335 | 0.842× [0.777, 0.853] | 4,086 → 3,472 | 0.852× [0.847, 0.856] | 2,423 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 3,899 → 3,237 | 0.834× [0.766, 0.840] | 3,974 → 3,353 | 0.843× [0.839, 0.844] | 2,408 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 4,097 → 3,486 | 0.851× [0.793, 0.853] | 4,207 → 3,605 | 0.858× [0.842, 0.858] | 2,577 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 76,792 → 83,104 | 1.082× [1.027, 1.082] | 157,666 → 154,520 | 0.997× [0.972, 0.998] | 20,479 |
| JOIN di tre tabelle · minimo dei campioni | µs | 60,042 → 60,833 | 1.013× [0.916, 1.098] | 145,292 → 134,375 | 0.925× [0.902, 1.011] | 16,667 |
| JOIN di tre tabelle · massimo dei campioni | µs | 142,958 → 157,458 | 1.040× [1.001, 1.213] | 225,833 → 228,125 | 1.010× [0.991, 1.106] | 42,334 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 85,416 → 88,626 | 1.038× [0.992, 1.041] | 115,521 → 117,166 | 1.010× [1.009, 1.026] | 94,584 |
| Funzione finestra di rango · minimo dei campioni | µs | 84 → 86 | 1.024× [1.009, 1.040] | 112,833 → 113,333 | 1.001× [0.996, 1.032] | 91,458 |
| Funzione finestra di rango · massimo dei campioni | µs | 105,625 → 105,708 | 1.001× [0.990, 1.023] | 132,500 → 136,709 | 1.017× [1.014, 1.047] | 131,916 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,656 → 1,656 | 1.000× [1.000, 1.000] | 3,594 → 3,594 | 1.000× [1.000, 1.000] | 0,129 |
| File principale | MiB | 1,656 → 1,656 | 1.000× [1.000, 1.000] | 3,594 → 3,594 | 1.000× [1.000, 1.000] | 0,129 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,717 → 2,113 | 0.448× [0.448, 0.512] | 2,174 → 0,974 | 0.448× [0.448, 0.448] | 0 |
| Potenza media attribuita | W | 1,3192 → 1,3908 | 1.054× [1.047, 1.085] | 1,3218 → 1,3783 | 1.043× [1.041, 1.045] | 1,1307 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 34 → 16 | 0.471× [0.444, 0.471] | 35 → 16 | 0.457× [0.432, 0.485] | 0 |
| CPU di sistema | ms | 330,788 → 14,852 | 0.045× [0.042, 0.045] | 330,681 → 16,070 | 0.049× [0.048, 0.049] | 0,441 |
| CPU totale | ms | 568,267 → 95,574 | 0.169× [0.160, 0.169] | 570,325 → 100,699 | 0.177× [0.175, 0.177] | 49,344 |
| CPU utente | ms | 237,479 → 80,730 | 0.341× [0.330, 0.342] | 239,390 → 84,698 | 0.354× [0.352, 0.354] | 48,867 |
| Occupazione CPU del processo | % | 99,45 → 98,93 | 0.995× [0.995, 0.995] | 99,49 → 98,96 | 0.995× [0.995, 0.995] | 100,02 |
| RSS corrente a fine telemetria | MiB | 12,016 → 11,984 | 0.996× [0.995, 0.997] | 14,391 → 14,266 | 0.991× [0.979, 0.999] | 9,391 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 7,812 → 3,500 | 0.448× [0.448, 0.512] | 7,812 → 3,500 | 0.448× [0.448, 0.448] | 0 |
| Velocità di scrittura attribuita | MiB/s | 13,672 → 36,231 | 2.643× [2.640, 3.189] | 13,626 → 34,396 | 2.524× [2.519, 2.541] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 755,831 → 134,392 | 0.178× [0.174, 0.179] | 757,850 → 140,171 | 0.185× [0.184, 0.185] | 55,937 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 158 → 150 | 0.955× [0.937, 0.956] | 160 → 147 | 0.936× [0.866, 0.938] | 165 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 12,016 → 11,984 | 0.996× [0.995, 0.997] | 14,391 → 14,266 | 0.991× [0.979, 0.999] | 9,391 |
| Intervallo wall della telemetria | ms | 571,407 → 96,601 | 0.170× [0.161, 0.170] | 573,338 → 101,755 | 0.177× [0.176, 0.178] | 49,337 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 106,740 → 102,775 | 0.962× [0.956, 0.972] | 0 |
| Scansione completa · frequenza di servizio | op/s | 40,33 → 56,33 | 1.394× [1.368, 1.397] | 37,90 → 52,08 | 1.361× [1.296, 1.399] | 87,77 |
| JOIN e aggregazione · frequenza di servizio | op/s | 8,27 → 15,89 | 1.941× [1.921, 1.943] | 8,18 → 15,11 | 1.847× [1.847, 1.867] | 42,44 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 24,33 → 28,82 | 1.182× [1.179, 1.203] | 23,54 → 28,07 | 1.193× [1.144, 1.207] | 29,35 |
| Commit in preparazione | ms | 64,520 → 62,086 | 0.941× [0.698, 0.967] | 64,348 → 61,563 | 0.952× [0.897, 0.977] | 14,221 |
| Caricamento in preparazione | ms | 21,920 → 21,907 | 1.006× [0.984, 1.010] | 21,792 → 21,962 | 1.008× [1.006, 1.014] | 48,711 |
| Preparazione | ms | 142,547 → 139,410 | 0.960× [0.825, 0.996] | 253,439 → 243,865 | 0.964× [0.952, 0.982] | 79,768 |
| Apertura e schema in preparazione | ms | 56,107 → 57,195 | 0.947× [0.932, 1.064] | 57,272 → 56,003 | 0.977× [0.947, 1.028] | 17,132 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 6.459,14 → 7.148,52 | 1.107× [1.041, 1.147] | 4.239,53 → 4.186,30 | 0.996× [0.940, 1.060] | 23.210,83 |
| Funzione finestra di rango · frequenza di servizio | op/s | 9.591,04 → 9.648,88 | 1.020× [0.975, 1.039] | 7.345,45 → 7.551,94 | 1.009× [0.990, 1.054] | 8.034,80 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 25,060 → 17,990 | 0.713× [0.712, 0.762] | 26,777 → 19,552 | 0.734× [0.675, 0.811] | 10,931 |
| Scansione completa · minimo dei campioni | ms | 23,365 → 16,443 | 0.702× [0.692, 0.705] | 24,248 → 17,867 | 0.731× [0.717, 0.742] | 10,727 |
| Scansione completa · massimo dei campioni | ms | 25,578 → 18,957 | 0.729× [0.729, 0.747] | 27,466 → 20,577 | 0.751× [0.730, 0.773] | 12,649 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 121,167 → 62,915 | 0.513× [0.512, 0.519] | 121,893 → 66,114 | 0.540× [0.535, 0.542] | 23,580 |
| JOIN e aggregazione · minimo dei campioni | ms | 119,928 → 62,754 | 0.517× [0.515, 0.524] | 121,409 → 65,937 | 0.539× [0.533, 0.543] | 23,417 |
| JOIN e aggregazione · massimo dei campioni | ms | 121,648 → 63,120 | 0.517× [0.516, 0.519] | 123,302 → 66,449 | 0.539× [0.539, 0.545] | 23,731 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 41,207 → 34,679 | 0.842× [0.841, 0.851] | 42,421 → 35,580 | 0.835× [0.826, 0.878] | 34,052 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 40,564 → 33,737 | 0.827× [0.820, 0.842] | 41,026 → 34,978 | 0.848× [0.844, 0.855] | 33,609 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 41,283 → 35,533 | 0.861× [0.832, 0.862] | 43,814 → 36,493 | 0.833× [0.817, 0.890] | 34,830 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 144,833 → 117,750 | 0.813× [0.731, 0.912] | 223,542 → 226,125 | 1.017× [0.900, 1.192] | 43,917 |
| JOIN di tre tabelle · minimo dei campioni | µs | 134,958 → 115,792 | 0.852× [0.814, 0.930] | 215,083 → 203,500 | 0.946× [0.835, 1.007] | 35,791 |
| JOIN di tre tabelle · massimo dei campioni | µs | 185,584 → 188,375 | 1.015× [1.013, 1.028] | 272,791 → 274,584 | 1.050× [0.991, 1.076] | 49,750 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 102,500 → 102,958 | 0.979× [0.944, 1.019] | 137,542 → 134,542 | 0.989× [0.974, 1.052] | 120,333 |
| Funzione finestra di rango · minimo dei campioni | µs | 100,042 → 99,375 | 0.972× [0.938, 1.035] | 129,708 → 126,916 | 1.001× [0.943, 1.006] | 110,792 |
| Funzione finestra di rango · massimo dei campioni | µs | 107,833 → 110,375 | 1.002× [0.991, 1.024] | 140,875 → 136,541 | 0.975× [0.916, 1.000] | 142,583 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,266 → 12,266 | 1.000× [1.000, 1.000] | 27,891 → 27,891 | 1.000× [1.000, 1.000] | 1,199 |
| File principale | MiB | 12,266 → 12,266 | 1.000× [1.000, 1.000] | 27,891 → 27,891 | 1.000× [1.000, 1.000] | 1,199 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,785 → 1,286 | 0.462× [0.462, 0.462] | 1,225 → 0,566 | 0.462× [0.462, 0.462] | 3,987 |
| Potenza media attribuita | W | 1,3346 → 1,3649 | 1.021× [1.017, 1.025] | 1,3357 → 1,3407 | 1.004× [1.002, 1.019] | 1,3721 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 39 → 18 | 0.462× [0.429, 0.513] | 39 → 18 | 0.462× [0.462, 0.769] | 6 |
| CPU di sistema | ms | 79,233 → 55,482 | 0.681× [0.667, 0.723] | 87,479 → 63,637 | 0.727× [0.675, 0.779] | 13,500 |
| CPU totale | ms | 583,043 → 370,388 | 0.636× [0.635, 0.638] | 591,129 → 387,342 | 0.655× [0.644, 0.665] | 234,123 |
| CPU utente | ms | 499,902 → 314,906 | 0.630× [0.623, 0.632] | 508,756 → 325,823 | 0.639× [0.634, 0.655] | 220,824 |
| Occupazione CPU del processo | % | 98,55 → 98,81 | 1.002× [1.002, 1.005] | 98,60 → 98,84 | 1.002× [1.000, 1.003] | 99,33 |
| RSS corrente a fine telemetria | MiB | 36,125 → 35,938 | 0.995× [0.994, 1.258] | 36,469 → 36,219 | 0.992× [0.784, 1.254] | 26,578 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 34,160 → 15,773 | 0.462× [0.462, 0.462] | 34,160 → 15,773 | 0.462× [0.462, 0.462] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 57,738 → 42,065 | 0.727× [0.727, 0.729] | 57,098 → 40,249 | 0.705× [0.696, 0.719] | 20,285 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 787,714 → 510,992 | 0.649× [0.645, 0.650] | 801,940 → 525,991 | 0.656× [0.655, 0.666] | 323,894 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.809 → 1.728 | 0.956× [0.953, 1.619] | 1.807 → 1.721 | 0.951× [0.544, 1.619] | 1.175 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 36,797 → 36,797 | 1.001× [1.000, 1.292] | 37,188 → 37,125 | 1.000× [0.768, 1.286] | 26,578 |
| Intervallo wall della telemetria | ms | 591,644 → 374,976 | 0.635× [0.634, 0.635] | 598,272 → 391,892 | 0.655× [0.642, 0.664] | 235,708 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 18,227 → 18,000 | 0.988× [0.905, 1.002] | 0 |
| Commit in preparazione | ms | 16,208 → 16,991 | 1.050× [1.015, 1.074] | 17,665 → 16,289 | 0.953× [0.904, 0.958] | 9,691 |
| Caricamento in preparazione | ms | 2,389 → 2,151 | 0.903× [0.896, 1.154] | 2,392 → 2,132 | 0.872× [0.863, 0.891] | 1,274 |
| Preparazione | ms | 43,892 → 45,159 | 1.032× [1.029, 1.053] | 63,498 → 61,031 | 0.954× [0.941, 0.985] | 19,998 |
| Apertura e schema in preparazione | ms | 24,765 → 26,027 | 1.051× [1.012, 1.054] | 25,868 → 24,860 | 0.961× [0.927, 1.050] | 9,146 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 2.765,00 → 3.205,03 | 1.127× [1.109, 1.199] | 3.232,91 → 3.209,33 | 0.993× [0.991, 1.006] | 16.392,67 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 2.418,35 → 2.646,16 | 1.069× [1.067, 1.139] | 2.740,10 → 2.669,39 | 0.974× [0.961, 0.975] | 8.264,74 |
| Chiave TEXT presente · frequenza di servizio | op/s | 28.608,15 → 29.108,93 | 1.018× [0.970, 1.069] | 28.882,60 → 28.990,81 | 1.004× [0.963, 1.014] | 158.112,77 |
| Chiave TEXT assente · frequenza di servizio | op/s | 62.248,48 → 61.345,03 | 0.968× [0.940, 1.027] | 60.869,09 → 64.683,05 | 1.063× [1.023, 1.073] | 223.856,87 |
| Intervallo TEXT · frequenza di servizio | op/s | 2.639,95 → 2.987,28 | 1.098× [1.083, 1.172] | 3.051,87 → 3.012,85 | 0.989× [0.987, 1.005] | 57.740,85 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 62,52 → 62,86 | 1.003× [1.000, 1.008] | 62,72 → 62,53 | 0.997× [0.993, 1.002] | 83,64 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 374,99 → 377,46 | 1.007× [0.992, 1.038] | 382,08 → 359,16 | 0.948× [0.933, 0.988] | 51.570,66 |
| UPDATE TEXT · frequenza di servizio | op/s | 53,61 → 53,93 | 1.001× [1.001, 1.012] | 53,96 → 53,52 | 0.991× [0.990, 0.993] | 83,49 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 356,271 → 306,958 | 0.872× [0.832, 0.902] | 304,416 → 307,375 | 1.014× [0.995, 1.020] | 58,396 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 398,250 → 354,541 | 0.932× [0.838, 0.990] | 352,375 → 333,709 | 0.947× [0.901, 0.999] | 70,958 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 482,083 → 379,917 | 0.886× [0.753, 1.048] | 418,459 → 357,250 | 0.853× [0.815, 1.122] | 75,583 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 340,250 → 303,750 | 0.898× [0.855, 0.936] | 300 → 302,667 | 1.017× [0.996, 1.019] | 53,291 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 497,833 → 432,583 | 0.907× [0.860, 1.190] | 425,167 → 369,333 | 0.872× [0.808, 1.020] | 81,125 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 408,542 → 370,375 | 0.918× [0.877, 0.934] | 359,042 → 371,646 | 1.035× [1.034, 1.037] | 113,709 |
| LIKE TEXT non indicizzato · P95 | µs | 420,291 → 428,542 | 1.047× [0.778, 1.058] | 416,583 → 392,458 | 0.933× [0.920, 1.033] | 140,500 |
| LIKE TEXT non indicizzato · P99 | µs | 528,666 → 525,208 | 0.993× [0.790, 1.304] | 466,334 → 445,959 | 0.959× [0.878, 1.149] | 161,125 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 395,208 → 366,708 | 0.928× [0.897, 0.968] | 353,625 → 366 | 1.033× [1.028, 1.049] | 109,916 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 598,208 → 572,875 | 0.974× [0.881, 1.341] | 528,292 → 455,667 | 0.867× [0.863, 1.026] | 187,625 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 32,834 → 32,542 | 0.991× [0.918, 1.001] | 32,458 → 33,167 | 1.006× [1.005, 1.024] | 5,709 |
| Chiave TEXT presente · P95 | µs | 38,209 → 38,166 | 0.999× [0.906, 1.158] | 38,125 → 38,375 | 1.007× [0.909, 1.023] | 7,167 |
| Chiave TEXT presente · P99 | µs | 56,209 → 59,375 | 1.056× [0.864, 1.695] | 47,708 → 43,792 | 0.924× [0.851, 1.054] | 9,875 |
| Chiave TEXT presente · minimo dei campioni | µs | 32,167 → 32,167 | 1.003× [0.977, 1.005] | 32 → 32,375 | 1.012× [0.997, 1.021] | 5,417 |
| Chiave TEXT presente · massimo dei campioni | µs | 155,875 → 148,083 | 0.953× [0.737, 1.178] | 158,458 → 143,375 | 0.858× [0.778, 1.319] | 25,083 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 11,500 → 11,250 | 0.978× [0.941, 0.996] | 11,375 → 11,292 | 0.991× [0.982, 1.004] | 4,208 |
| Chiave TEXT assente · P95 | µs | 13,292 → 13,541 | 1.019× [0.917, 1.194] | 13,416 → 12,666 | 0.944× [0.870, 1.026] | 5,209 |
| Chiave TEXT assente · P99 | µs | 17,750 → 18,166 | 1.035× [0.915, 1.483] | 20,292 → 16,833 | 0.830× [0.661, 1.050] | 6,292 |
| Chiave TEXT assente · minimo dei campioni | µs | 11,250 → 11,084 | 0.982× [0.978, 1.007] | 11,083 → 11,083 | 1.000× [0.989, 1.008] | 4,042 |
| Chiave TEXT assente · massimo dei campioni | µs | 431,958 → 474,375 | 1.160× [1.044, 1.181] | 494,417 → 422,375 | 0.854× [0.818, 0.891] | 9,125 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 373,062 → 329,125 | 0.898× [0.847, 0.919] | 322,334 → 328,270 | 1.018× [0.999, 1.022] | 16,375 |
| Intervallo TEXT · P95 | µs | 399,583 → 381,791 | 0.931× [0.918, 1.022] | 371,958 → 348,084 | 0.936× [0.923, 0.990] | 20,417 |
| Intervallo TEXT · P99 | µs | 448,625 → 453,167 | 1.010× [0.946, 1.032] | 451,416 → 404,250 | 0.896× [0.875, 0.995] | 25,917 |
| Intervallo TEXT · minimo dei campioni | µs | 361,209 → 323,250 | 0.895× [0.874, 0.944] | 316,666 → 321,459 | 1.016× [0.997, 1.016] | 14,875 |
| Intervallo TEXT · massimo dei campioni | µs | 529,250 → 480,375 | 1.060× [0.908, 1.195] | 473,083 → 426,958 | 0.903× [0.874, 0.983] | 30,125 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 18,878 → 18,855 | 0.999× [0.957, 1.000] | 18,381 → 18,865 | 1.025× [1.003, 1.048] | 11,969 |
| UPDATE TEXT · P95 | ms | 21,775 → 21,768 | 1.000× [1.000, 1.043] | 21,800 → 21,771 | 1.000× [0.959, 1.046] | 12,038 |
| UPDATE TEXT · P99 | ms | 21,837 → 21,842 | 1.000× [0.956, 1.044] | 21,871 → 21,915 | 1.002× [0.919, 1.003] | 12,987 |
| UPDATE TEXT · minimo dei campioni | ms | 15,880 → 14,933 | 0.940× [0.937, 1.002] | 14,912 → 14,927 | 1.008× [1.001, 1.063] | 10,050 |
| UPDATE TEXT · massimo dei campioni | ms | 24,728 → 23,953 | 1.000× [0.883, 1.096] | 24,619 → 26,503 | 1.077× [0.875, 1.206] | 15,028 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 16,074 → 15,874 | 0.988× [0.976, 1.025] | 15,870 → 15,936 | 1.004× [0.997, 1.019] | 11,948 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 16,883 → 16,926 | 1.003× [1.000, 1.008] | 16,975 → 17,113 | 1.009× [0.990, 1.010] | 12,026 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 17,079 → 17,422 | 1.020× [0.959, 1.060] | 18,953 → 17,521 | 0.924× [0.904, 0.951] | 12,968 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 13,989 → 12,806 | 0.960× [0.877, 1.013] | 12,713 → 13,031 | 1.001× [0.995, 1.100] | 10,000 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 22,575 → 22,491 | 0.982× [0.781, 1.280] | 21,979 → 22,379 | 1.055× [0.769, 1.086] | 14,998 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,363 → 2,359 | 1.000× [0.989, 1.000] | 2,322 → 2,430 | 1.064× [1.005, 1.076] | 0,019 |
| UPDATE TEXT, esecuzione · P95 | ms | 4,670 → 4,763 | 1.006× [0.997, 1.061] | 4,674 → 4,755 | 1.004× [1.001, 1.046] | 0,030 |
| UPDATE TEXT, esecuzione · P99 | ms | 5,102 → 5,022 | 0.988× [0.965, 1.003] | 5,052 → 5,014 | 0.992× [0.989, 1.069] | 0,037 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,429 → 1,434 | 1.017× [0.992, 1.018] | 1,411 → 1,424 | 1.006× [1.004, 1.023] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,123 → 5,097 | 0.995× [0.978, 1.014] | 5,254 → 5,107 | 0.981× [0.654, 1.054] | 0,042 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,797 → 9,891 | 0.916× [0.916, 0.925] | 11,422 → 11,422 | 1.000× [0.992, 1.086] | 0,266 |
| File principale | MiB | 9,859 → 9,859 | 1.000× [1.000, 1.000] | 10,484 → 10,484 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,160 → 4,160 | 1.000× [1.000, 1.000] | 3,963 → 3,963 | 1.000× [1.000, 1.004] | 14,113 |
| Potenza media attribuita | W | 0,1381 → 0,1312 | 0.950× [0.943, 0.953] | 0,1344 → 0,1292 | 0.976× [0.949, 1.000] | 0,0319 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.841 → 1.841 | 0.999× [0.997, 1.004] | 1.844 → 1.846 | 0.999× [0.998, 1.008] | 1.224 |
| CPU di sistema | ms | 178,417 → 178,011 | 0.997× [0.984, 0.998] | 177,052 → 187,728 | 1.038× [1.004, 1.083] | 50,987 |
| CPU totale | ms | 484,086 → 469,242 | 0.972× [0.937, 0.979] | 463,542 → 487,765 | 1.037× [1.013, 1.054] | 85,491 |
| CPU utente | ms | 305,326 → 291,231 | 0.957× [0.910, 0.969] | 286,490 → 296,811 | 1.036× [1.018, 1.036] | 34,504 |
| Occupazione CPU del processo | % | 24,23 → 23,60 | 0.977× [0.956, 0.985] | 23,47 → 24,32 | 1.026× [1.005, 1.044] | 6,94 |
| RSS corrente a fine telemetria | MiB | 9,609 → 9,781 | 1.011× [1.000, 1.021] | 9,766 → 10,531 | 1.008× [1.006, 1.085] | 7,797 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 41,016 → 41,016 | 1.000× [1.000, 1.000] | 41,551 → 41,551 | 1.000× [1.000, 1.004] | 2,922 |
| Velocità di scrittura attribuita | MiB/s | 20,504 → 20,677 | 1.006× [1.006, 1.021] | 20,947 → 20,839 | 0.991× [0.990, 0.996] | 2,376 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 275,483 → 260,870 | 0.938× [0.930, 0.948] | 265,528 → 257,350 | 0.986× [0.956, 1.010] | 39,073 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 71 → 86 | 1.115× [1.000, 1.211] | 73 → 73 | 1.089× [1.000, 1.473] | 38 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,609 → 9,781 | 1.011× [1.000, 1.021] | 9,766 → 10,531 | 1.008× [1.006, 1.085] | 7,797 |
| Intervallo wall della telemetria | s | 2,000 → 1,984 | 0.994× [0.979, 0.994] | 1,976 → 1,994 | 1.010× [1.008, 1.010] | 1,230 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 38,901 → 36,896 | 0.948× [0.926, 0.972] | 0 |
| Commit in preparazione | ms | 28,548 → 29,428 | 1.031× [0.961, 1.051] | 29,422 → 28,541 | 0.978× [0.967, 0.988] | 15,664 |
| Caricamento in preparazione | ms | 14,339 → 12,081 | 0.928× [0.840, 0.941] | 12,181 → 12,089 | 0.992× [0.975, 1.026] | 11,305 |
| Preparazione | ms | 68,887 → 66,490 | 0.967× [0.962, 0.995] | 104,743 → 103,280 | 0.988× [0.958, 0.991] | 36,068 |
| Apertura e schema in preparazione | ms | 25,517 → 24,916 | 0.976× [0.915, 1.021] | 25,187 → 25,333 | 1.006× [0.981, 1.072] | 9,044 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 292,38 → 329,53 | 1.127× [1.114, 1.138] | 334,62 → 335,29 | 1.002× [1.001, 1.011] | 1.972,99 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 252,91 → 268,65 | 1.072× [1.061, 1.106] | 279,64 → 277,20 | 0.991× [0.988, 1.013] | 1.015,22 |
| Chiave TEXT presente · frequenza di servizio | op/s | 25.218,04 → 25.404,83 | 1.007× [0.985, 1.041] | 24.758,85 → 25.320,33 | 1.017× [1.002, 1.028] | 114.560,66 |
| Chiave TEXT assente · frequenza di servizio | op/s | 5.460,87 → 5.461,24 | 0.996× [0.992, 1.000] | 5.553,43 → 5.532,82 | 0.996× [0.989, 1.004] | 206.724,76 |
| Intervallo TEXT · frequenza di servizio | op/s | 284,70 → 316,68 | 1.124× [1.112, 1.133] | 321,20 → 322,46 | 1.007× [1.004, 1.015] | 52.534,11 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 66,36 → 65,86 | 0.996× [0.955, 1.015] | 62,76 → 64,03 | 1.011× [1.002, 1.021] | 81,95 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 92,79 → 92,49 | 0.991× [0.984, 1.007] | 91,99 → 92,04 | 1.001× [1.001, 1.002] | 96.192,69 |
| UPDATE TEXT · frequenza di servizio | op/s | 38,51 → 38,15 | 0.991× [0.976, 1.005] | 37,35 → 37,76 | 1.007× [1.002, 1.013] | 81,87 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | ms | 3,428 → 3,030 | 0.884× [0.881, 0.896] | 2,992 → 2,981 | 0.998× [0.986, 0.998] | 0,509 |
| Uguaglianza TEXT non indicizzata · P95 | ms | 3,454 → 3,071 | 0.889× [0.868, 0.896] | 3,024 → 3,003 | 0.993× [0.992, 1.009] | 0,539 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | ms | 3,353 → 3,010 | 0.898× [0.883, 0.904] | 2,947 → 2,953 | 1.002× [0.987, 1.006] | 0,459 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 3,465 → 3,076 | 0.888× [0.866, 0.895] | 3,054 → 3,003 | 0.991× [0.981, 1.011] | 0,604 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 3,943 → 3,706 | 0.931× [0.903, 0.944] | 3,558 → 3,603 | 1.009× [0.985, 1.012] | 0,978 |
| LIKE TEXT non indicizzato · P95 | ms | 4,003 → 3,753 | 0.934× [0.904, 0.938] | 3,659 → 3,642 | 0.995× [0.987, 1.022] | 1,019 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 3,915 → 3,687 | 0.933× [0.903, 0.948] | 3,505 → 3,585 | 1.017× [0.992, 1.023] | 0,955 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 4,042 → 3,779 | 0.936× [0.935, 0.937] | 3,756 → 3,692 | 0.994× [0.983, 1.012] | 1,095 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 35,521 → 35,562 | 1.001× [0.985, 1.023] | 35,500 → 35,916 | 1.010× [0.985, 1.021] | 7,479 |
| Chiave TEXT presente · P95 | µs | 39,583 → 39,209 | 0.960× [0.909, 1.084] | 50,083 → 39,375 | 0.783× [0.711, 1.054] | 10,833 |
| Chiave TEXT presente · minimo dei campioni | µs | 29,583 → 29,291 | 0.988× [0.983, 0.990] | 29,333 → 29,250 | 0.997× [0.925, 1.013] | 6,833 |
| Chiave TEXT presente · massimo dei campioni | µs | 130,625 → 127,209 | 0.974× [0.921, 1.003] | 122,250 → 120,875 | 0.997× [0.989, 1.012] | 26,625 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 13,062 → 13 | 0.995× [0.992, 1.002] | 12,958 → 13 | 1.003× [0.990, 1.011] | 4,541 |
| Chiave TEXT assente · P95 | µs | 15,333 → 14,833 | 1.005× [0.855, 1.069] | 14,708 → 14,417 | 0.943× [0.609, 1.140] | 5,708 |
| Chiave TEXT assente · minimo dei campioni | µs | 12,833 → 12,792 | 1.007× [0.997, 1.007] | 12,708 → 12,709 | 1.000× [0.997, 1.010] | 4,334 |
| Chiave TEXT assente · massimo dei campioni | ms | 3,410 → 3,415 | 1.005× [1.001, 1.010] | 3,336 → 3,362 | 1.009× [0.996, 1.011] | 0,009 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | ms | 3,508 → 3,171 | 0.891× [0.882, 0.904] | 3,104 → 3,106 | 0.992× [0.986, 1.000] | 0,018 |
| Intervallo TEXT · P95 | ms | 3,544 → 3,188 | 0.890× [0.879, 0.900] | 3,215 → 3,146 | 0.986× [0.978, 0.990] | 0,021 |
| Intervallo TEXT · minimo dei campioni | ms | 3,478 → 3,102 | 0.886× [0.881, 0.892] | 3,050 → 3,051 | 1.000× [0.987, 1.007] | 0,015 |
| Intervallo TEXT · massimo dei campioni | ms | 3,577 → 3,189 | 0.892× [0.885, 0.893] | 3,290 → 3,146 | 0.965× [0.956, 0.981] | 0,032 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 25,948 → 25,958 | 1.000× [0.999, 1.002] | 25,935 → 25,940 | 1.000× [0.999, 1.001] | 11,998 |
| UPDATE TEXT · P95 | ms | 26,612 → 26,983 | 1.014× [0.938, 1.110] | 27,977 → 26,908 | 0.963× [0.814, 1.032] | 12,667 |
| UPDATE TEXT · minimo dei campioni | ms | 24,877 → 24,915 | 1.003× [0.999, 1.039] | 24,885 → 24,924 | 1.038× [1.002, 1.041] | 11,656 |
| UPDATE TEXT · massimo dei campioni | ms | 26,924 → 29,076 | 1.044× [1.019, 1.187] | 39,675 → 38,795 | 0.976× [0.954, 0.983] | 15,978 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 15,157 → 15,143 | 1.004× [0.990, 1.007] | 15,105 → 15,126 | 1.000× [0.994, 1.003] | 11,988 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 15,319 → 15,794 | 1.033× [0.889, 1.203] | 17,181 → 15,875 | 0.923× [0.714, 1.036] | 12,655 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 14,070 → 14,112 | 1.017× [0.971, 1.059] | 13,859 → 13,969 | 1.067× [1.003, 1.068] | 11,647 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 16,003 → 17,992 | 1.045× [1.016, 1.345] | 28,847 → 27,946 | 0.969× [0.936, 0.988] | 15,972 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,765 → 10,806 | 1.012× [0.996, 1.031] | 10,839 → 10,883 | 1.002× [0.995, 1.005] | 0,007 |
| UPDATE TEXT, esecuzione · P95 | ms | 10,900 → 10,949 | 1.006× [1.004, 1.019] | 11,050 → 11,072 | 0.998× [0.994, 1.010] | 0,018 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,668 → 10,655 | 0.998× [0.975, 1.004] | 10,645 → 10,672 | 1.003× [0.993, 1.008] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 10,990 → 11,082 | 1.001× [0.982, 1.008] | 11,268 → 11,084 | 0.982× [0.975, 0.992] | 0,022 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,781 → 4,781 | 1.000× [1.000, 1.000] | 10,250 → 10,250 | 1.000× [1.000, 1.000] | 1,926 |
| File principale | MiB | 4,781 → 4,781 | 1.000× [1.000, 1.000] | 10,250 → 10,250 | 1.000× [1.000, 1.000] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,529 → 8,529 | 1.000× [1.000, 1.000] | 4,504 → 4,504 | 1.000× [1.000, 1.000] | 0,284 |
| Potenza media attribuita | W | 0,7867 → 0,7668 | 0.972× [0.966, 0.994] | 0,7732 → 0,7777 | 1.003× [0.997, 1.012] | 0,1974 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 424 → 423 | 1.002× [0.998, 1.005] | 428 → 431 | 1.005× [0.995, 1.012] | 262 |
| CPU di sistema | ms | 70,106 → 70,677 | 0.996× [0.995, 1.020] | 73,880 → 74,144 | 1.011× [0.992, 1.013] | 6,606 |
| CPU totale | ms | 468,395 → 446,259 | 0.953× [0.951, 0.957] | 457,125 → 454,991 | 0.993× [0.993, 0.995] | 53,818 |
| CPU utente | ms | 398,289 → 376,413 | 0.945× [0.943, 0.946] | 382,363 → 380,847 | 0.990× [0.990, 0.996] | 47,413 |
| Occupazione CPU del processo | % | 61,96 → 60,46 | 0.979× [0.963, 0.989] | 60,99 → 61,02 | 1.002× [0.998, 1.006] | 18,65 |
| RSS corrente a fine telemetria | MiB | 15,844 → 16,297 | 1.029× [1.016, 1.029] | 16,109 → 16,469 | 1.022× [1.011, 1.031] | 12,891 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 40,781 → 40,781 | 1.000× [1.000, 1.000] | 46,164 → 46,164 | 1.000× [1.000, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 53,792 → 54,569 | 1.030× [1.011, 1.033] | 61,648 → 62,098 | 1.007× [1.005, 1.012] | 1,856 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 596,502 → 568,793 | 0.962× [0.938, 0.963] | 580,584 → 576,661 | 0.992× [0.991, 1.005] | 58,056 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 205 → 223 | 1.088× [1.070, 1.112] | 200 → 223 | 1.104× [1.055, 1.121] | 222 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 15,844 → 16,297 | 1.029× [1.016, 1.029] | 16,109 → 16,469 | 1.022× [1.011, 1.031] | 12,891 |
| Intervallo wall della telemetria | ms | 758,134 → 747,332 | 0.971× [0.968, 0.989] | 748,834 → 743,410 | 0.993× [0.988, 0.995] | 294,632 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 115,827 → 104,877 | 0.905× [0.905, 0.905] | 117,577 → 103,854 | 0.883× [0.883, 0.883] | 75,872 |
| Consolidamento | ms | 0 → 0 | — | 159,897 → 145,982 | 0.913× [0.913, 0.913] | 0 |
| Caricamento SQL | ms | 28,203 → 28,419 | 1.008× [1.008, 1.008] | 28,466 → 28,342 | 0.996× [0.996, 0.996] | 102,426 |
| Durata totale del caricamento | ms | 169,335 → 158,767 | 0.938× [0.938, 0.938] | 330,272 → 304,536 | 0.922× [0.922, 0.922] | 188,555 |
| Lettura del payload logico | GiB/s | 0,789 → 0,899 | 1.139× [1.139, 1.139] | 0,792 → 0,899 | 1.136× [1.136, 1.136] | 2,454 |
| Lettura logica con aperture e verifica | GiB/s | 0,675 → 0,740 | 1.096× [1.096, 1.096] | 0,676 → 0,740 | 1.095× [1.095, 1.095] | 1,907 |
| Scansione e materializzazione | ms | 39,590 → 34,749 | 0.878× [0.878, 0.878] | 39,472 → 34,758 | 0.881× [0.881, 0.881] | 12,735 |
| Aperture durante scansione | ms | 3,930 → 4,713 | 1.199× [1.199, 1.199] | 4,058 → 4,733 | 1.166× [1.166, 1.166] | 0,591 |
| Durata totale della scansione | ms | 46,263 → 42,206 | 0.912× [0.912, 0.912] | 46,258 → 42,230 | 0.913× [0.913, 0.913] | 16,384 |
| Preparazione | ms | 25,227 → 25,396 | 1.007× [1.007, 1.007] | 24,262 → 26,281 | 1.083× [1.083, 1.083] | 9,748 |
| Verifica dei risultati | ms | 2,680 → 2,676 | 0.999× [0.999, 0.999] | 2,663 → 2,674 | 1.004× [1.004, 1.004] | 2,604 |
| Durata totale del carico | ms | 215,597 → 200,973 | 0.932× [0.932, 0.932] | 376,530 → 346,766 | 0.921× [0.921, 0.921] | 204,940 |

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
| Scrittura attribuita per byte del file principale finale | × | 4,591 → 4,589 | 0.999× [0.999, 0.999] | 4,197 → 4,195 | 0.999× [0.999, 0.999] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,771 → 5,767 | 0.999× [0.999, 0.999] | 10,534 → 10,527 | 0.999× [0.999, 0.999] | 2,035 |
| Potenza media attribuita | W | 0,6193 → 0,5579 | 0.901× [0.901, 0.901] | 0,6263 → 0,5642 | 0.901× [0.901, 0.901] | 1,1151 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 51 → 58 | 1.137× [1.137, 1.137] | 234 → 244 | 1.043× [1.043, 1.043] | 29 |
| CPU totale per riga logica del carico | ns/riga | 629.890,62 → 559.214,84 | 0.888× [0.888, 0.888] | 1.144.628,91 → 1.004.792,97 | 0.878× [0.878, 0.878] | 715.117,19 |
| CPU di sistema | ms | 104,209 → 91,486 | 0.878× [0.878, 0.878] | 193,260 → 167,262 | 0.865× [0.865, 0.865] | 159,863 |
| CPU totale | ms | 161,252 → 143,159 | 0.888× [0.888, 0.888] | 293,025 → 257,227 | 0.878× [0.878, 0.878] | 183,070 |
| CPU utente | ms | 57,043 → 51,673 | 0.906× [0.906, 0.906] | 99,765 → 89,965 | 0.902× [0.902, 0.902] | 23,207 |
| Occupazione CPU del processo | % | 74,79 → 71,23 | 0.952× [0.952, 0.952] | 77,82 → 74,18 | 0.953× [0.953, 0.953] | 89,33 |
| RSS corrente a fine telemetria | MiB | 51,141 → 53,359 | 1.043× [1.043, 1.043] | 51,297 → 53,562 | 1.044× [1.044, 1.044] | 45,297 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 184,664 → 184,555 | 0.999× [0.999, 0.999] | 337,082 → 336,879 | 0.999× [0.999, 0.999] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 856,522 → 918,306 | 1.072× [1.072, 1.072] | 895,232 → 971,489 | 1.085× [1.085, 1.085] | 317,815 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 4,273 → 3,588 | 0.840× [0.840, 0.840] | 7,547 → 6,261 | 0.830× [0.830, 0.830] | 7,313 |
| Energia attribuita | mJ | 133,523 → 112,133 | 0.840× [0.840, 0.840] | 235,830 → 195,657 | 0.830× [0.830, 0.830] | 228,522 |
| Energia attribuita per riga logica del carico | nJ/riga | 521.573,40 → 438.017,66 | 0.840× [0.840, 0.840] | 921.210,01 → 764.286,07 | 0.830× [0.830, 0.830] | 892.663,94 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 2.927 → 3.070 | 1.049× [1.049, 1.049] | 2.937 → 3.083 | 1.050× [1.050, 1.050] | 2.563 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 51,141 → 53,359 | 1.043× [1.043, 1.043] | 51,297 → 53,562 | 1.044× [1.044, 1.044] | 45,312 |
| Intervallo wall della telemetria | ms | 215,597 → 200,973 | 0.932× [0.932, 0.932] | 376,530 → 346,766 | 0.921× [0.921, 0.921] | 204,940 |

### Dataset partizionati di grandi dimensioni — 17 GiB di payload logico (sopra la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 104,407 → 107,096 | 1.026× [1.026, 1.026] | 119,516 → 119,147 | 0.997× [0.997, 0.997] | 51,873 |
| Consolidamento | s | 0 → 0 | — | 145,679 → 149,600 | 1.027× [1.027, 1.027] | 0 |
| Caricamento SQL | s | 15,249 → 15,338 | 1.006× [1.006, 1.006] | 16,276 → 17,151 | 1.054× [1.054, 1.054] | 56,065 |
| Durata totale del caricamento | s | 134,546 → 141,232 | 1.050× [1.050, 1.050] | 297,195 → 306,201 | 1.030× [1.030, 1.030] | 113,573 |
| Lettura del payload logico | GiB/s | 0,219 → 0,212 | 0.971× [0.971, 0.971] | 0,210 → 0,232 | 1.102× [1.102, 1.102] | 1,193 |
| Lettura logica con aperture e verifica | GiB/s | 0,205 → 0,199 | 0.973× [0.973, 0.973] | 0,196 → 0,215 | 1.100× [1.100, 1.100] | 1,044 |
| Scansione e materializzazione | s | 77,774 → 80,127 | 1.030× [1.030, 1.030] | 80,780 → 73,278 | 0.907× [0.907, 0.907] | 14,244 |
| Aperture durante scansione | s | 3,742 → 3,660 | 0.978× [0.978, 0.978] | 4,518 → 4,147 | 0.918× [0.918, 0.918] | 0,366 |
| Durata totale della scansione | s | 83,018 → 85,281 | 1.027× [1.027, 1.027] | 86,802 → 78,927 | 0.909× [0.909, 0.909] | 16,289 |
| Preparazione | s | 14,853 → 18,762 | 1.263× [1.263, 1.263] | 15,687 → 20,264 | 1.292× [1.292, 1.292] | 5,367 |
| Verifica dei risultati | s | 1,468 → 1,459 | 0.994× [0.994, 0.994] | 1,471 → 1,467 | 0.997× [0.997, 0.997] | 1,427 |
| Durata totale del carico | s | 217,564 → 226,513 | 1.041× [1.041, 1.041] | 383,997 → 385,128 | 1.003× [1.003, 1.003] | 129,861 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | GiB | 17 → 17 | 1.000× [1.000, 1.000] | 17 → 17 | 1.000× [1.000, 1.000] | 17 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | GiB | 21,366 → 21,366 | 1.000× [1.000, 1.000] | 42,868 → 42,976 | 1.003× [1.003, 1.003] | 17,071 |
| File principale | GiB | 21,366 → 21,366 | 1.000× [1.000, 1.000] | 42,666 → 42,666 | 1.000× [1.000, 1.000] | 17,071 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,591 → 4,588 | 0.999× [0.999, 0.999] | 4,196 → 4,193 | 0.999× [0.999, 0.999] | 2,026 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,770 → 5,766 | 0.999× [0.999, 0.999] | 10,532 → 10,523 | 0.999× [0.999, 0.999] | 2,035 |
| Potenza media attribuita | W | 0,3527 → 0,2880 | 0.817× [0.817, 0.817] | 0,3466 → 0,2880 | 0.831× [0.831, 0.831] | 0,9353 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 753.355 → 755.891 | 1.003× [1.003, 1.003] | 855.966 → 861.818 | 1.007× [1.007, 1.007] | 93.788 |
| CPU totale per riga logica del carico | ns/riga | 664.431,09 → 595.578,86 | 0.896× [0.896, 0.896] | 1.179.339,83 → 1.051.690,07 | 0.892× [0.892, 0.892] | 712.146,37 |
| CPU di sistema | s | 61,540 → 55,055 | 0.895× [0.895, 0.895] | 110,122 → 97,902 | 0.889× [0.889, 0.889] | 86,743 |
| CPU totale | s | 92,531 → 82,943 | 0.896× [0.896, 0.896] | 164,240 → 146,463 | 0.892× [0.892, 0.892] | 99,176 |
| CPU utente | s | 30,991 → 27,888 | 0.900× [0.900, 0.900] | 54,118 → 48,561 | 0.897× [0.897, 0.897] | 12,433 |
| Occupazione CPU del processo | % | 42,53 → 36,62 | 0.861× [0.861, 0.861] | 42,77 → 38,03 | 0.889× [0.889, 0.889] | 76,37 |
| RSS corrente a fine telemetria | MiB | 52,734 → 55,703 | 1.056× [1.056, 1.056] | 45,719 → 56,469 | 1.235× [1.235, 1.235] | 46,609 |
| Byte letti attribuiti dal sistema | GiB | 21,340 → 21,340 | 1.000× [1.000, 1.000] | 21,366 → 21,352 | 0.999× [0.999, 0.999] | 17,072 |
| Velocità di lettura attribuita | MiB/s | 100,439 → 96,471 | 0.960× [0.960, 0.960] | 56,977 → 56,773 | 0.996× [0.996, 0.996] | 134,618 |
| Byte scritti attribuiti dal sistema | GiB | 98,089 → 98,029 | 0.999× [0.999, 0.999] | 179,042 → 178,895 | 0.999× [0.999, 0.999] | 34,588 |
| Velocità di scrittura attribuita | MiB/s | 461,671 → 443,158 | 0.960× [0.960, 0.960] | 477,449 → 475,656 | 0.996× [0.996, 0.996] | 272,739 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 4,514 → 3,838 | 0.850× [0.850, 0.850] | 7,828 → 6,524 | 0.833× [0.833, 0.833] | 7,145 |
| Energia attribuita | J | 76,743 → 65,242 | 0.850× [0.850, 0.850] | 133,083 → 110,907 | 0.833× [0.833, 0.833] | 121,459 |
| Energia attribuita per riga logica del carico | nJ/riga | 551.057,94 → 468.478,08 | 0.850× [0.850, 0.850] | 955.615,63 → 796.381,31 | 0.833× [0.833, 0.833] | 872.151,86 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 4.277 → 4.212 | 0.985× [0.985, 0.985] | 6.355 → 6.758 | 1.063× [1.063, 1.063] | 7.540 |
| Page-in | unità | 1 → 83 | 83.000× [83.000, 83.000] | 80 → 84 | 1.050× [1.050, 1.050] | 10 |
| Picco RSS del processo a fine telemetria | MiB | 52,734 → 55,703 | 1.056× [1.056, 1.056] | 53,672 → 56,469 | 1.052× [1.052, 1.052] | 46,625 |
| Intervallo wall della telemetria | s | 217,564 → 226,513 | 1.041× [1.041, 1.041] | 383,997 → 385,128 | 1.003× [1.003, 1.003] | 129,861 |
