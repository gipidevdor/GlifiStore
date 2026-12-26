# Qualificazione appaiata V3 di gruppi di commit, censimento, JOIN e recupero pagine

887 osservazioni native accettate. La matrice generale comprende 355 osservazioni in 25 profili. Le misure dedicate comprendono 240 osservazioni di gruppo, 180 JOIN e proiezioni, 72 composte e 32 di recupero pagine (24 principali e 8 diagnostiche da 128 righe). Otto ulteriori osservazioni diagnostiche da 1 GiB completano la campagna.
Revisione di base `a00e9bf1a457d1ee2ce8d5dc2cc8bd76780cc82c`. Manifesto candidato `f1f7b5b0ccaff973bc458acdda2ec828328689e54597be949cbe8123133c1f53`.

[Tabella CSV della matrice generale](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/paired-summary.csv) · [Dati grezzi della matrice generale](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Ottimizzazioni mirate

[Gruppi di commit](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/adaptive-group-results.md) · [Indice composto a freddo](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-results.md) · [Verifica checkpoint composto](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-results.md) · [JOIN proiettate](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/join-pipeline-results.md) · [Recupero pagine](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-results.md) · [Controllo recupero su 128 righe](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-small-results.md) · [Diagnostica 1 GiB](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/large-diagnostic-results.md).

| Indicatore e confine | Precedente | Candidato | Riferimento |
| --- | ---: | ---: | ---: |
| 10k, 2 writer compatibili, mutazioni/s con checkpoint | 168,8 | 303,0 | 253,2 |
| 10k, 4 writer compatibili, mutazioni/s con checkpoint | 165,3 | 495,0 | 230,5 |
| 10k, 8 writer compatibili, mutazioni/s con checkpoint | 164,5 | 899,5 | 241,6 |
| 10k, 8 writer con variazioni indipendenti di appartenenza | 126,2 | 335,0 | 192,3 |
| 100k, 8 writer compatibili, mutazioni/s con checkpoint | 151,6 | 603,5 | 235,5 |
| 100k, 8 writer con variazioni indipendenti di appartenenza | 118,5 | 276,2 | 202,8 |
| 1M, prima preparazione UPDATE composto a freddo (ms) | 475,179 | 72,782 | 0,0217 |
| 1M, verifica checkpoint composto (ms) | 474,389 | 70,922 | 0,0120 |
| 100k, JOIN estesa delta, ripetizioni (ms) | 83,103 | 45,246 | 30,430 |
| 100k, JOIN estesa consolidata, ripetizioni (ms) | 91,369 | 50,529 | 30,430 |
| 100k, scritture attribuite JOIN, 8 chiamate (MiB) | 105,313 | 49,094 | 0 |
| 100k, RSS di picco JOIN delta (MiB) | 18,516 | 17,984 | 20,391 |
| 999.999 × 30, recupero a freddo e checkpoint (ms) | 399,392 | 101,761 | — |
| 999.999 × 30, recupero dopo modifica e checkpoint (ms) | 375,237 | 44,783 | — |
| 999.999 × 30, RSS di picco recupero dopo modifica (MiB) | 11,73 | 13,16 | — |

La pubblicazione adattiva usa il gruppo compatibile già verificato e conserva la via individuale. Otto writer condividono quattro generazioni principali per 32 mutazioni. I controlli a singolo writer mantengono le distribuzioni complete, incluso il costo residuo dell'attesa quando un altro proprietario potenziale resta inattivo. Il censimento a freddo riusa i discendenti già verificati e controlla direttamente il formato BIGINT; l'assenza mai verificata conserva la scansione autorevole. Le JOIN estese evitano la seconda materializzazione dell'operando e il recupero pagine conserva prove immutabili entro un limite residente. I controlli di piccoli dati, le latenze di coda, la crescita di RSS, le diverse fasi di checkpoint e le diagnosi aggiuntive rimangono nel rapporto.

## Controlli ordinari con regressioni

| Indicatore | Precedente | Candidato | Riferimento | Rapporto appaiato C/P [min, max] |
| --- | ---: | ---: | ---: | ---: |
| JOIN diretta con GROUP BY, delta, 1k (µs) | 125,584 | 166,250 | 189,917 | 1,324 [1,297–1,338] |
| JOIN diretta con GROUP BY, delta, 10k (ms) | 2,647 | 3,054 | 1,835 | 1,155 [1,144–1,167] |
| JOIN diretta con GROUP BY, delta, 100k (ms) | 20,279 | 24,105 | 23,534 | 1,189 [1,152–1,210] |
| JOIN diretta con GROUP BY, consolidato, 100k (ms) | 22,128 | 22,259 | 23,534 | 1,006 [0,981–1,099] |
| Letture P99, otto client misti, delta (µs) | 333,125 | 363,625 | 129,333 | 1,099 [0,978–1,349] |
| Letture P99, otto client misti, consolidato (µs) | 458,542 | 519,541 | 129,333 | 1,133 [0,925–1,301] |
| Ricerche TEXT assenti P99, 1k delta (µs) | 2,791 | 6,250 | 7,958 | 2,239 [1,172–3,838] |
| Ricerche TEXT assenti P99, 1k consolidato (µs) | 2,417 | 5,583 | 7,958 | 2,310 [1,322–2,854] |

Il peggioramento della JOIN diretta con aggregazione ricorre in tutte le coppie a ogni scala delta. A 100k la CPU utente dell'intero profilo analitico aumenta del 5,8% per rapporto appaiato, con scritture attribuite identiche. Le query dirette operano su tabelle di base, mentre il nuovo trasferimento di proprietà riguarda l'operando derivato. La causa prestazionale va ancora isolata. I controlli delle latenze miste e TEXT rappresentano popolazioni distinte. Le tabelle complete riportano anche le altre variazioni per carico e confine.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 446.049,66 → 440.999,14 | 1.004× [0.978, 1.014] | 361.008,28 → 366.125,65 | 1.003× [0.988, 1.034] | 357.448,29 |
| Lettura completata · P50 | µs | 18,250 → 18,480 | 0.988× [0.975, 1.040] | 25,480 → 25,292 | 0.990× [0.988, 0.999] | 15,750 |
| Lettura completata · P99 | µs | 57,500 → 59,042 | 1.027× [0.865, 1.047] | 92 → 88,666 | 0.960× [0.959, 1.003] | 83,750 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 703,49 → 701,37 | 0.997× [0.992, 1.011] | 739,76 → 733,04 | 0.994× [0.981, 1.015] | 620,93 |
| Picco RSS del processo a fine telemetria | MiB | 11,234 → 11,172 | 0.994× [0.994, 1.001] | 12,625 → 12,594 | 0.996× [0.995, 0.999] | 8,203 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 181,22 → 195,84 | 1.028× [0.964, 1.081] | 185,61 → 183,55 | 0.950× [0.906, 1.013] | 251,92 |
| Operazioni completate, checkpoint finale incluso | op/s | 1.449,73 → 1.566,68 | 1.028× [0.964, 1.081] | 1.484,85 → 1.468,39 | 0.950× [0.906, 1.013] | 2.015,38 |
| Letture completate | op/s | 1.356,78 → 1.473,18 | 1.029× [0.961, 1.086] | 1.393,20 → 1.383,59 | 0.942× [0.902, 1.012] | 1.810,54 |
| Scrittura completata · P95 | ms | 15,077 → 14,997 | 0.995× [0.827, 1.052] | 15,062 → 15,889 | 1.006× [0.924, 1.137] | 4,158 |
| Lettura completata · P99 | µs | 333,125 → 363,625 | 1.099× [0.978, 1.349] | 458,542 → 519,541 | 1.133× [0.925, 1.301] | 129,333 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 16,74 → 19,99 | 1.232× [0.622, 1.266] | 16,65 → 18,42 | 0.970× [0.797, 1.167] | 7,41 |
| Picco RSS del processo a fine telemetria | MiB | 11,031 → 11 | 0.996× [0.989, 1.003] | 12,188 → 12,047 | 0.985× [0.980, 0.988] | 7,750 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 352.527,1 → 352.874,0 | 1.007× [0.984, 1.013] | 355.434,2 → 349.578,0 | 0.982× [0.972, 0.988] | 311.406,1 |
| Commit e checkpoint | ms | 548,887 → 543,141 | 0.990× [0.965, 1.053] | 526,374 → 526,581 | 1.000× [0.954, 1.041] | 114,117 |
| Righe durevoli | righe/s | 297.698,8 → 296.119,6 | 1.003× [0.992, 1.008] | 299.412,3 → 296.026,6 | 0.990× [0.970, 0.992] | 300.797,7 |
| Righe, tutte le fasi previste | righe/s | 297.698,8 → 296.119,6 | 1.003× [0.992, 1.008] | 225.018,3 → 222.627,3 | 0.998× [0.976, 0.999] | 300.797,7 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,516 → 240,516 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,374 → 2,374 | 1.000× [0.985, 1.000] | 4,580 → 4,580 | 1.000× [1.000, 1.000] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 15,047 → 15,172 | 1.005× [0.996, 1.009] | 15,703 → 15,750 | 1.003× [0.994, 1.010] | 11,844 |
| Riapertura | ms | 0,385 → 0,325 | 0.832× [0.826, 1.450] | 0,395 → 0,380 | 0.956× [0.770, 0.961] | 1,017 |
| SUM filtrata · prima chiamata | ms | 82,838 → 75,034 | 0.905× [0.878, 1.137] | 80,392 → 82,302 | 1.024× [0.975, 1.033] | 56,390 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 117 → 116,917 | 0.999× [0.945, 1.138] | 319,625 → 292,542 | 0.875× [0.839, 1.047] | 179,250 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,292 → 2,292 | 1.000× [0.747, 1.109] | 2,333 → 2,250 | 0.928× [0.818, 0.982] | 21,917 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 10,772 → 10,779 | 0.999× [0.998, 1.010] | 13,078 → 13,466 | 1.035× [1.004, 1.066] | 11,060 |
| Ordinamento non indicizzato · P50 | ms | 22,978 → 23,446 | 1.020× [1.019, 1.043] | 25,515 → 25,633 | 1.005× [0.975, 1.048] | 33,621 |
| JOIN e aggregazione · P50 | ms | 20,279 → 24,105 | 1.189× [1.152, 1.210] | 22,128 → 22,259 | 1.006× [0.981, 1.099] | 23,534 |
| JOIN di tre tabelle · P50 | µs | 76,792 → 81,875 | 1.116× [0.870, 1.184] | 115,834 → 113,791 | 1.164× [0.876, 1.260] | 47,417 |
| Funzione finestra di rango · P50 | µs | 99,208 → 96,708 | 0.966× [0.954, 1.021] | 133,750 → 130,083 | 0.981× [0.973, 0.987] | 128,083 |
| Picco RSS del processo a fine telemetria | MiB | 37,469 → 37,516 | 1.001× [0.990, 1.002] | 37,812 → 37,750 | 0.999× [0.998, 0.999] | 26,578 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 4,507 → 4,559 | 1.012× [1.012, 1.012] | 5,369 → 7,949 | 1.481× [1.481, 1.481] | 6,623 |
| Durata totale della scansione | ms | 402,279 → 386,738 | 0.961× [0.961, 0.961] | 329,074 → 377,727 | 1.148× [1.148, 1.148] | 409,196 |
| Lettura logica con aperture e verifica | GiB/s | 2,486 → 2,586 | 1.040× [1.040, 1.040] | 3,039 → 2,647 | 0.871× [0.871, 0.871] | 2,444 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,134 → 1,134 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,387 | 0.999× [0.999, 0.999] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 56,750 → 56,609 | 0.998× [0.998, 0.998] | 56,625 → 56,391 | 0.996× [0.996, 0.996] | 46,484 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,735 → 2,715 | 0.993× [0.993, 0.993] | 2,725 → 2,749 | 1.009× [1.009, 1.009] | 7,190 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0,209 → 0,250 | 1.196× [0.899, 1.253] | 0,250 → 0,291 | 1.164× [0.712, 1.749] | 10,417 |
| Operazioni completate (totale) | op/s | 139.474,73 → 140.839,88 | 1.005× [0.995, 1.018] | 80.586,57 → 80.590,78 | 1.006× [0.993, 1.010] | 250.703,88 |
| Letture completate | op/s | 139.474,73 → 140.839,88 | 1.005× [0.995, 1.018] | 80.586,57 → 80.590,78 | 1.006× [0.993, 1.010] | 250.703,88 |
| Lettura completata · frequenza di servizio | op/s | 143.337,31 → 145.004,70 | 1.007× [1.000, 1.019] | 81.940,74 → 82.028,41 | 1.006× [0.993, 1.010] | 267.351,76 |
| Preparazione | ms | 26,931 → 28,556 | 1.059× [0.990, 1.152] | 43,682 → 49,068 | 1.123× [1.043, 1.201] | 19,968 |
| Durata totale del carico | ms | 1,835 → 1,818 | 0.995× [0.982, 1.005] | 3,177 → 3,177 | 0.994× [0.990, 1.007] | 1,021 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 11,458 → 11,334 | 0.996× [0.989, 1.000] | 19,209 → 19,479 | 1.009× [0.997, 1.088] | 3,625 |
| Lettura completata · P95 | µs | 14 → 14,750 | 1.063× [1.054, 1.065] | 25,833 → 26,042 | 0.983× [0.981, 1.040] | 4 |
| Lettura completata · P99 | µs | 18,750 → 19,875 | 1.060× [0.968, 1.076] | 39,166 → 38,625 | 0.988× [0.963, 1.040] | 6,250 |
| Lettura completata · minimo dei campioni | µs | 0,917 → 0,916 | 0.999× [0.999, 1.000] | 0,958 → 0,916 | 0.956× [0.955, 0.957] | 3,458 |
| Lettura completata · massimo dei campioni | µs | 36,125 → 34,542 | 0.956× [0.915, 1.029] | 69,625 → 70,458 | 1.012× [0.926, 1.116] | 13,792 |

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
| Picco RSS | MiB | 9,609 → 9,609 | 1.002× [0.997, 1.003] | 10,109 → 10,047 | 0.994× [0.989, 0.997] | 6,906 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1062 → 1,0591 | 0.957× [0.946, 1.006] | 1,0577 → 1,0542 | 1.001× [0.990, 1.006] | 1,4009 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1 → 2 | 2.000× [1.000, 2.000] | 2 → 2 | 1.000× [1.000, 1.000] | 1 |
| CPU di sistema | µs | 392 → 397 | 0.995× [0.972, 1.051] | 341 → 323 | 0.947× [0.927, 1.078] | 321 |
| CPU totale | ms | 1,861 → 1,847 | 0.989× [0.984, 1.005] | 3,205 → 3,196 | 0.994× [0.991, 1.006] | 1,048 |
| CPU utente | ms | 1,469 → 1,450 | 0.993× [0.981, 0.993] | 2,883 → 2,873 | 0.997× [0.985, 1.015] | 0,723 |
| Occupazione CPU del processo | % | 101,43 → 101,42 | 1.000× [0.994, 1.002] | 100,78 → 100,72 | 0.999× [0.999, 1.002] | 102,63 |
| RSS corrente a fine telemetria | MiB | 9,531 → 9,531 | 1.002× [0.997, 1.003] | 10 → 9,938 | 0.994× [0.989, 0.997] | 6,875 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 2,047 → 1,925 | 0.950× [0.940, 1.000] | 3,356 → 3,343 | 0.996× [0.996, 0.997] | 1,418 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 16 → 17 | 1.062× [1.000, 1.308] | 23 → 24 | 1.043× [0.875, 1.091] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,609 → 9,609 | 1.002× [0.997, 1.003] | 10,109 → 10,047 | 0.994× [0.989, 0.997] | 6,906 |
| Intervallo wall della telemetria | ms | 1,835 → 1,818 | 0.995× [0.982, 1.005] | 3,177 → 3,177 | 0.994× [0.990, 1.007] | 1,021 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0,250 → 0,250 | 0.836× [0.667, 1.404] | 0,208 → 0,250 | 1.246× [0.856, 1.399] | 10,292 |
| Operazioni completate (totale) | op/s | 250.453,58 → 247.482,40 | 0.991× [0.970, 1.021] | 155.761,20 → 154.686,66 | 1.006× [0.989, 1.012] | 341.675,01 |
| Letture completate | op/s | 250.453,58 → 247.482,40 | 0.991× [0.970, 1.021] | 155.761,20 → 154.686,66 | 1.006× [0.989, 1.012] | 341.675,01 |
| Lettura completata · frequenza di servizio | op/s | 129.800,53 → 127.446,31 | 0.986× [0.971, 1.012] | 79.735,34 → 79.000,13 | 1.006× [0.983, 1.007] | 185.126,53 |
| Preparazione | ms | 26,461 → 26,699 | 0.998× [0.959, 1.160] | 44,836 → 45,157 | 1.009× [0.929, 1.064] | 18,159 |
| Durata totale del carico | ms | 2,044 → 2,069 | 1.009× [0.980, 1.031] | 3,287 → 3,310 | 0.994× [0.988, 1.011] | 1,498 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 12,270 → 12,438 | 1.017× [1.005, 1.017] | 21,374 → 21,354 | 1.000× [0.997, 1.001] | 4,188 |
| Lettura completata · P95 | µs | 14,167 → 15,500 | 0.995× [0.991, 1.132] | 25,542 → 25,875 | 0.998× [0.989, 1.026] | 11,167 |
| Lettura completata · P99 | µs | 26,125 → 24,834 | 0.957× [0.884, 0.975] | 36,291 → 40,958 | 1.015× [0.956, 1.168] | 14,667 |
| Lettura completata · minimo dei campioni | µs | 0,959 → 0,958 | 1.043× [0.875, 1.045] | 0,917 → 0,916 | 0.956× [0.955, 0.999] | 2,250 |
| Lettura completata · massimo dei campioni | µs | 77,042 → 76,083 | 1.003× [0.935, 1.019] | 111,375 → 114,625 | 1.029× [1.010, 1.042] | 29,125 |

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
| Picco RSS | MiB | 9,844 → 9,828 | 0.998× [0.994, 1.006] | 10,438 → 10,344 | 0.991× [0.985, 0.994] | 7,047 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 2,0176 → 2,0446 | 1.013× [0.953, 1.036] | 2,0988 → 2,1258 | 1.000× [0.993, 1.478] | 1,9873 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 6 → 5 | 0.833× [0.667, 1.000] | 4 → 5 | 1.000× [0.857, 1.250] | 93 |
| CPU di sistema | ms | 0,985 → 1,012 | 0.997× [0.996, 1.080] | 0,638 → 0,700 | 0.978× [0.976, 1.097] | 0,925 |
| CPU totale | ms | 4,063 → 4,150 | 1.017× [0.989, 1.031] | 6,547 → 6,603 | 0.997× [0.992, 1.017] | 2,787 |
| CPU utente | ms | 3,071 → 3,132 | 1.015× [0.987, 1.023] | 5,910 → 5,903 | 1.000× [0.994, 1.008] | 1,862 |
| Occupazione CPU del processo | % | 199,03 → 200,33 | 1.008× [1.000, 1.010] | 198,29 → 199,39 | 1.006× [0.998, 1.010] | 185,67 |
| RSS corrente a fine telemetria | MiB | 9,656 → 9,641 | 0.998× [0.994, 1.007] | 10,219 → 10,125 | 0.991× [0.985, 0.994] | 7,016 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,125 → 4,177 | 0.993× [0.983, 1.045] | 6,899 → 7,043 | 1.003× [0.994, 1.460] | 2,978 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 29 → 30 | 1.034× [0.967, 1.154] | 42 → 41 | 0.976× [0.930, 1.048] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,844 → 9,828 | 0.998× [0.994, 1.006] | 10,438 → 10,344 | 0.991× [0.985, 0.994] | 7,047 |
| Intervallo wall della telemetria | ms | 2,044 → 2,069 | 1.009× [0.980, 1.031] | 3,287 → 3,310 | 0.994× [0.988, 1.011] | 1,498 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0,292 → 0,250 | 0.997× [0.667, 1.000] | 0,292 → 0,250 | 0.856× [0.601, 0.995] | 10,333 |
| Operazioni completate (totale) | op/s | 433.737,49 → 434.911,87 | 1.004× [1.003, 1.006] | 285.770,74 → 280.036,44 | 0.980× [0.973, 1.025] | 433.454,57 |
| Letture completate | op/s | 433.737,49 → 434.911,87 | 1.004× [1.003, 1.006] | 285.770,74 → 280.036,44 | 0.980× [0.973, 1.025] | 433.454,57 |
| Lettura completata · frequenza di servizio | op/s | 112.464,18 → 114.366,54 | 1.015× [1.006, 1.017] | 74.546,41 → 73.053,79 | 0.979× [0.978, 1.025] | 115.963,73 |
| Preparazione | ms | 28,477 → 28,908 | 1.012× [1.003, 1.042] | 45,230 → 46,647 | 1.038× [1.004, 1.106] | 17,979 |
| Durata totale del carico | ms | 2,361 → 2,354 | 0.996× [0.994, 0.997] | 3,583 → 3,657 | 1.020× [0.976, 1.028] | 2,362 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 13,459 → 13,333 | 0.991× [0.980, 1.000] | 22,042 → 22,084 | 1.002× [0.998, 1.007] | 6,938 |
| Lettura completata · P95 | µs | 18 → 18,208 | 0.995× [0.933, 1.014] | 27,209 → 27,667 | 1.017× [0.957, 1.037] | 19,209 |
| Lettura completata · P99 | µs | 31,417 → 31,625 | 0.997× [0.996, 1.013] | 60,416 → 60,875 | 0.995× [0.983, 1.090] | 27,750 |
| Lettura completata · minimo dei campioni | µs | 1,041 → 1 | 0.961× [0.959, 0.961] | 1 → 0,958 | 1.000× [0.881, 1.000] | 2,375 |
| Lettura completata · massimo dei campioni | µs | 86,292 → 90,291 | 1.067× [1.019, 1.074] | 119,583 → 119,584 | 1.011× [0.998, 1.027] | 40,542 |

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
| Picco RSS | MiB | 10,250 → 10,266 | 1.002× [0.995, 1.006] | 11,125 → 11,047 | 0.996× [0.993, 0.996] | 7,469 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,8788 → 3,9426 | 1.016× [0.997, 1.085] | 4,0903 → 4,0633 | 0.995× [0.993, 0.997] | 3,4251 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 34 → 35 | 0.854× [0.824, 1.258] | 17 → 19 | 0.875× [0.647, 1.188] | 603 |
| CPU di sistema | ms | 2,439 → 2,413 | 0.989× [0.982, 1.009] | 1,573 → 1,643 | 1.060× [0.920, 1.064] | 3,300 |
| CPU totale | ms | 9,280 → 9,139 | 0.992× [0.985, 0.998] | 13,905 → 14,213 | 1.022× [0.979, 1.023] | 7,581 |
| CPU utente | ms | 6,826 → 6,726 | 0.987× [0.983, 1.003] | 12,361 → 12,546 | 1.018× [0.987, 1.018] | 4,156 |
| Occupazione CPU del processo | % | 392,84 → 390,46 | 0.997× [0.987, 1.004] | 388,78 → 388,69 | 1.002× [0.996, 1.004] | 320,83 |
| RSS corrente a fine telemetria | MiB | 9,844 → 9,859 | 1.002× [0.995, 1.006] | 10,688 → 10,609 | 0.996× [0.993, 0.996] | 7,391 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,218 → 9,253 | 1.010× [0.993, 1.082] | 14,629 → 14,856 | 1.017× [0.971, 1.021] | 8,040 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 50 → 54 | 1.060× [1.000, 1.120] | 85 → 83 | 1.000× [0.953, 1.000] | 21 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,250 → 10,266 | 1.002× [0.995, 1.006] | 11,125 → 11,047 | 0.996× [0.993, 0.996] | 7,469 |
| Intervallo wall della telemetria | ms | 2,361 → 2,354 | 0.996× [0.994, 0.997] | 3,583 → 3,657 | 1.020× [0.976, 1.028] | 2,362 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0,209 → 0,333 | 1.593× [0.856, 1.601] | 0,208 → 0,250 | 1.202× [1.196, 1.803] | 10,542 |
| Operazioni completate (totale) | op/s | 446.049,66 → 440.999,14 | 1.004× [0.978, 1.014] | 361.008,28 → 366.125,65 | 1.003× [0.988, 1.034] | 357.448,29 |
| Letture completate | op/s | 446.049,66 → 440.999,14 | 1.004× [0.978, 1.014] | 361.008,28 → 366.125,65 | 1.003× [0.988, 1.034] | 357.448,29 |
| Lettura completata · frequenza di servizio | op/s | 58.609,80 → 58.242,56 | 1.012× [0.975, 1.020] | 47.488,11 → 47.814,85 | 1.016× [1.007, 1.021] | 47.101,97 |
| Preparazione | ms | 28,590 → 28,909 | 1.011× [0.964, 1.158] | 44,921 → 46,662 | 1.009× [0.947, 1.066] | 19,534 |
| Durata totale del carico | ms | 4,591 → 4,644 | 0.996× [0.986, 1.023] | 5,673 → 5,594 | 0.997× [0.967, 1.012] | 5,730 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 18,250 → 18,480 | 0.988× [0.975, 1.040] | 25,480 → 25,292 | 0.990× [0.988, 0.999] | 15,750 |
| Lettura completata · P95 | µs | 40,292 → 39,250 | 0.963× [0.932, 0.974] | 47,583 → 47,166 | 0.991× [0.983, 0.993] | 57,500 |
| Lettura completata · P99 | µs | 57,500 → 59,042 | 1.027× [0.865, 1.047] | 92 → 88,666 | 0.960× [0.959, 1.003] | 83,750 |
| Lettura completata · minimo dei campioni | µs | 1,083 → 1,042 | 1.041× [0.926, 1.154] | 1,042 → 1,042 | 0.960× [0.926, 1.000] | 2,291 |
| Lettura completata · massimo dei campioni | µs | 163,084 → 187,833 | 1.089× [1.017, 1.217] | 222,833 → 244,334 | 1.096× [0.932, 1.254] | 141,375 |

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
| Picco RSS | MiB | 11,234 → 11,172 | 0.994× [0.994, 1.001] | 12,625 → 12,594 | 0.996× [0.995, 0.999] | 8,203 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,3269 → 4,3529 | 1.005× [0.996, 1.006] | 4,9606 → 4,9831 | 1.005× [0.983, 1.013] | 3,2660 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 857 → 841 | 0.981× [0.947, 1.062] | 462 → 464 | 1.004× [0.849, 1.089] | 1.829 |
| CPU di sistema | ms | 12,375 → 12,548 | 1.003× [0.964, 1.022] | 9,010 → 8,815 | 0.970× [0.959, 0.993] | 23,132 |
| CPU totale | ms | 32,300 → 32,550 | 0.988× [0.983, 1.034] | 42,188 → 41,854 | 0.991× [0.981, 0.992] | 35,576 |
| CPU utente | ms | 20,115 → 20,015 | 0.995× [0.980, 1.042] | 33,178 → 33,060 | 0.991× [0.984, 1.001] | 12,227 |
| Occupazione CPU del processo | % | 703,49 → 701,37 | 0.997× [0.992, 1.011] | 739,76 → 733,04 | 0.994× [0.981, 1.015] | 620,93 |
| RSS corrente a fine telemetria | MiB | 10,391 → 10,328 | 0.994× [0.994, 1.002] | 11,750 → 11,719 | 0.996× [0.995, 0.999] | 8,062 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,872 → 20,014 | 0.992× [0.992, 1.028] | 28,364 → 28,037 | 0.994× [0.979, 1.002] | 18,712 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 115 → 113 | 0.991× [0.983, 1.035] | 178 → 181 | 1.006× [0.995, 1.039] | 45 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,234 → 11,172 | 0.994× [0.994, 1.001] | 12,625 → 12,594 | 0.996× [0.995, 0.999] | 8,203 |
| Intervallo wall della telemetria | ms | 4,591 → 4,644 | 0.996× [0.986, 1.023] | 5,673 → 5,594 | 0.997× [0.967, 1.012] | 5,730 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 11,598 → 11,448 | 0.975× [0.900, 1.186] | 10,959 → 10,665 | 0.957× [0.926, 1.083] | 3,201 |
| Operazioni completate (totale) | op/s | 418,43 → 416,20 | 0.972× [0.916, 1.060] | 435,80 → 418,38 | 0.903× [0.902, 1.043] | 513,39 |
| Operazioni completate, checkpoint finale incluso | op/s | 388,93 → 387,36 | 0.976× [0.911, 1.063] | 405,54 → 391,11 | 0.914× [0.904, 1.043] | 500,62 |
| Scritture completate, checkpoint finale incluso | op/s | 194,47 → 193,68 | 0.976× [0.911, 1.063] | 202,77 → 195,55 | 0.914× [0.904, 1.043] | 250,31 |
| Letture completate | op/s | 209,21 → 208,10 | 0.972× [0.916, 1.060] | 217,90 → 209,19 | 0.903× [0.902, 1.043] | 256,69 |
| Lettura completata · frequenza di servizio | op/s | 53.687,13 → 50.281,42 | 0.963× [0.791, 1.236] | 41.450,88 → 29.443,35 | 0.757× [0.666, 0.948] | 173.951,80 |
| Preparazione | ms | 30,071 → 30,977 | 0.998× [0.962, 1.082] | 48,543 → 50,002 | 1.045× [1.000, 1.213] | 19,632 |
| Durata totale del carico | ms | 152,954 → 153,774 | 1.029× [0.944, 1.091] | 146,856 → 152,973 | 1.107× [0.958, 1.108] | 124,663 |
| Scritture completate | op/s | 209,21 → 208,10 | 0.972× [0.916, 1.060] | 217,90 → 209,19 | 0.903× [0.902, 1.043] | 256,69 |
| Scrittura completata · frequenza di servizio | op/s | 209,30 → 208,16 | 0.972× [0.916, 1.059] | 218,00 → 209,33 | 0.903× [0.903, 1.043] | 256,86 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 12,125 → 14,042 | 0.990× [0.851, 1.374] | 21,729 → 30,083 | 1.384× [1.022, 1.434] | 4,125 |
| Lettura completata · P95 | µs | 79,500 → 94,958 | 1.050× [0.829, 1.194] | 106,875 → 146,292 | 1.283× [1.041, 1.438] | 10,667 |
| Lettura completata · minimo dei campioni | µs | 1,041 → 1,166 | 1.043× [0.800, 1.321] | 1,125 → 1,542 | 1.276× [1.000, 1.592] | 3,750 |
| Lettura completata · massimo dei campioni | µs | 258,167 → 268,375 | 1.005× [0.779, 1.177] | 262,833 → 374,125 | 1.259× [1.069, 1.559] | 37,583 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 3,975 → 3,974 | 1.012× [0.978, 1.019] | 3,933 → 3,958 | 1.209× [0.884, 1.270] | 3,951 |
| Scrittura completata · P95 | ms | 13,999 → 15,014 | 1.000× [0.999, 1.080] | 14,034 → 14,937 | 1.064× [0.927, 1.068] | 4,050 |
| Scrittura completata · minimo dei campioni | ms | 2,913 → 2,969 | 1.027× [1.019, 1.030] | 2,859 → 2,964 | 1.027× [1.013, 1.037] | 3,008 |
| Scrittura completata · massimo dei campioni | ms | 14,957 → 16,009 | 1.070× [0.994, 1.076] | 14,062 → 15,018 | 1.068× [1.000, 1.072] | 8,626 |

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
| Spazio allocato dal filesystem | MiB | 4,422 → 4,422 | 1.000× [1.000, 1.000] | 5,406 → 5,406 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 4,422 → 4,422 | 1.000× [1.000, 1.000] | 5,406 → 5,406 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,109 → 10,266 | 1.020× [0.994, 1.020] | 10,625 → 10,594 | 1.000× [0.990, 1.016] | 6,969 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0371 → 0,0530 | 0.820× [0.611, 2.500] | 0,0476 → 0,0418 | 0.604× [0.522, 0.930] | 0,0126 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 204 → 202 | 0.990× [0.976, 0.995] | 203 → 205 | 1.005× [1.005, 1.010] | 139 |
| CPU di sistema | ms | 11,131 → 10,096 | 1.119× [0.757, 1.159] | 9,414 → 10,605 | 1.265× [1.113, 1.758] | 4,632 |
| CPU totale | ms | 19,954 → 17,374 | 1.120× [0.714, 1.184] | 17,418 → 19,222 | 1.231× [1.072, 1.634] | 5,398 |
| CPU utente | ms | 8,823 → 7,278 | 1.121× [0.662, 1.217] | 8,004 → 8,617 | 1.192× [1.024, 1.503] | 0,766 |
| Occupazione CPU del processo | % | 13,05 → 11,30 | 1.085× [0.757, 1.088] | 11,86 → 13,27 | 1.119× [1.112, 1.474] | 4,40 |
| RSS corrente a fine telemetria | MiB | 9,938 → 10,094 | 1.020× [0.994, 1.021] | 10,453 → 10,422 | 1.000× [0.990, 1.017] | 6,922 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 24,313 → 24,183 | 0.972× [0.916, 1.060] | 25,322 → 24,310 | 0.903× [0.902, 1.043] | 3,541 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,674 → 8,154 | 0.844× [0.666, 2.359] | 6,986 → 6,224 | 0.669× [0.579, 0.891] | 1,541 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 49 → 66 | 1.367× [0.881, 1.375] | 57 → 59 | 1.035× [0.820, 1.265] | 4 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,109 → 10,266 | 1.020× [0.994, 1.020] | 10,625 → 10,594 | 1.000× [0.990, 1.016] | 6,969 |
| Intervallo wall della telemetria | ms | 152,954 → 153,774 | 1.029× [0.944, 1.091] | 146,856 → 152,973 | 1.107× [0.958, 1.108] | 124,663 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 6,677 → 11,691 | 1.751× [1.084, 1.921] | 11,688 → 11,135 | 0.991× [0.909, 1.052] | 3,185 |
| Operazioni completate (totale) | op/s | 837,05 → 821,49 | 0.976× [0.829, 0.981] | 853,79 → 800,50 | 0.955× [0.920, 1.049] | 1.028,81 |
| Operazioni completate, checkpoint finale incluso | op/s | 802,04 → 764,15 | 0.953× [0.809, 0.972] | 792,04 → 746,06 | 0.964× [0.922, 1.047] | 996,08 |
| Scritture completate, checkpoint finale incluso | op/s | 200,51 → 191,04 | 0.953× [0.809, 0.972] | 198,01 → 186,52 | 0.964× [0.922, 1.047] | 249,02 |
| Letture completate | op/s | 627,79 → 616,12 | 0.976× [0.829, 0.981] | 640,35 → 600,38 | 0.955× [0.920, 1.049] | 771,61 |
| Lettura completata · frequenza di servizio | op/s | 39.458,79 → 42.797,49 | 0.890× [0.775, 1.188] | 33.045,54 → 32.834,15 | 0.994× [0.751, 1.364] | 83.974,00 |
| Preparazione | ms | 30,443 → 29,817 | 0.988× [0.979, 1.013] | 48,607 → 48,099 | 0.990× [0.813, 1.133] | 21,965 |
| Durata totale del carico | ms | 152,917 → 155,815 | 1.025× [1.019, 1.206] | 149,919 → 159,900 | 1.047× [0.953, 1.087] | 124,416 |
| Scritture completate | op/s | 209,26 → 205,37 | 0.976× [0.829, 0.981] | 213,45 → 200,13 | 0.955× [0.920, 1.049] | 257,20 |
| Scrittura completata · frequenza di servizio | op/s | 209,40 → 205,51 | 0.976× [0.829, 0.981] | 213,59 → 200,25 | 0.955× [0.920, 1.049] | 257,41 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 18,354 → 15,750 | 0.868× [0.818, 1.154] | 25,916 → 25,521 | 0.985× [0.713, 1.388] | 8,708 |
| Lettura completata · P95 | µs | 112,500 → 101,208 | 0.918× [0.823, 1.293] | 137,916 → 122 | 0.865× [0.772, 1.381] | 31 |
| Lettura completata · minimo dei campioni | µs | 1,500 → 1,208 | 0.806× [0.757, 1.074] | 1,292 → 1,166 | 0.902× [0.714, 1.417] | 2,750 |
| Lettura completata · massimo dei campioni | µs | 345,708 → 297,125 | 1.027× [0.766, 1.246] | 336,083 → 325,458 | 0.993× [0.685, 1.234] | 56,667 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 3,987 → 3,997 | 1.018× [1.003, 1.268] | 3,903 → 4,015 | 1.020× [1.005, 1.029] | 3,974 |
| Scrittura completata · P95 | ms | 14,966 → 14,083 | 0.941× [0.926, 1.236] | 13,997 → 14,017 | 1.078× [0.929, 1.145] | 4,052 |
| Scrittura completata · minimo dei campioni | ms | 1,674 → 2,977 | 1.763× [1.019, 2.050] | 2,953 → 2,908 | 0.998× [0.949, 1.022] | 3,051 |
| Scrittura completata · massimo dei campioni | ms | 14,993 → 15,082 | 1.001× [0.966, 1.072] | 15,957 → 15,019 | 0.941× [0.929, 1.211] | 8,313 |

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
| Spazio allocato dal filesystem | MiB | 4,422 → 4,422 | 1.000× [1.000, 1.000] | 5,406 → 5,406 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 4,422 → 4,422 | 1.000× [1.000, 1.000] | 5,406 → 5,406 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,344 → 10,406 | 1.003× [0.997, 1.006] | 11,016 → 10,922 | 0.990× [0.990, 1.006] | 7,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0442 → 0,0387 | 0.734× [0.506, 1.739] | 0,0481 → 0,0385 | 0.778× [0.706, 1.132] | 0,0191 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 217 → 224 | 1.032× [0.986, 1.037] | 212 → 211 | 0.995× [0.977, 1.014] | 192 |
| CPU di sistema | ms | 10,526 → 11,493 | 1.186× [0.637, 1.376] | 10,955 → 12,583 | 1.114× [0.956, 1.174] | 5,473 |
| CPU totale | ms | 19,449 → 21,689 | 1.197× [0.665, 1.357] | 20,825 → 23,958 | 1.065× [0.965, 1.193] | 6,743 |
| CPU utente | ms | 8,923 → 10,196 | 1.211× [0.709, 1.337] | 9,870 → 11,375 | 1.017× [0.975, 1.214] | 1,270 |
| Occupazione CPU del processo | % | 12,70 → 14,29 | 1.125× [0.653, 1.169] | 13,89 → 14,98 | 1.013× [0.980, 1.140] | 5,42 |
| RSS corrente a fine telemetria | MiB | 10,141 → 10,203 | 1.003× [0.997, 1.011] | 10,766 → 10,719 | 0.994× [0.990, 1.006] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 24,319 → 23,867 | 0.976× [0.829, 0.981] | 24,805 → 23,257 | 0.955× [0.920, 1.049] | 3,548 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 6,980 → 5,879 | 0.752× [0.611, 1.772] | 7,219 → 6,158 | 0.846× [0.739, 1.079] | 2,377 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 72 → 82 | 1.125× [1.061, 1.171] | 94 → 95 | 1.032× [0.938, 1.044] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,344 → 10,406 | 1.003× [0.997, 1.006] | 11,016 → 10,922 | 0.990× [0.990, 1.006] | 7,250 |
| Intervallo wall della telemetria | ms | 152,917 → 155,815 | 1.025× [1.019, 1.206] | 149,919 → 159,900 | 1.047× [0.953, 1.087] | 124,416 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 11,487 → 11,409 | 0.988× [0.985, 0.993] | 11,680 → 11,263 | 0.969× [0.926, 1.042] | 4,110 |
| Operazioni completate (totale) | op/s | 1.550,60 → 1.683,63 | 1.029× [0.961, 1.086] | 1.592,23 → 1.581,25 | 0.942× [0.902, 1.012] | 2.069,19 |
| Operazioni completate, checkpoint finale incluso | op/s | 1.449,73 → 1.566,68 | 1.028× [0.964, 1.081] | 1.484,85 → 1.468,39 | 0.950× [0.906, 1.013] | 2.015,38 |
| Scritture completate, checkpoint finale incluso | op/s | 181,22 → 195,84 | 1.028× [0.964, 1.081] | 185,61 → 183,55 | 0.950× [0.906, 1.013] | 251,92 |
| Letture completate | op/s | 1.356,78 → 1.473,18 | 1.029× [0.961, 1.086] | 1.393,20 → 1.383,59 | 0.942× [0.902, 1.012] | 1.810,54 |
| Lettura completata · frequenza di servizio | op/s | 29.339,06 → 26.475,84 | 0.899× [0.785, 0.986] | 21.605,98 → 21.980,11 | 1.080× [0.967, 1.090] | 44.692,01 |
| Preparazione | ms | 28,329 → 31,752 | 1.121× [1.077, 1.211] | 50,094 → 50,604 | 0.989× [0.925, 1.103] | 21,535 |
| Durata totale del carico | ms | 165,097 → 152,052 | 0.972× [0.921, 1.041] | 160,781 → 161,898 | 1.061× [0.989, 1.109] | 123,720 |
| Scritture completate | op/s | 193,83 → 210,45 | 1.029× [0.961, 1.086] | 199,03 → 197,66 | 0.942× [0.902, 1.012] | 258,65 |
| Scrittura completata · frequenza di servizio | op/s | 194,01 → 210,64 | 1.029× [0.961, 1.086] | 199,13 → 197,74 | 0.942× [0.901, 1.012] | 258,93 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 19,750 → 21,375 | 1.082× [1.007, 1.214] | 29,270 → 29,542 | 0.980× [0.940, 1.107] | 11,708 |
| Lettura completata · P95 | µs | 127,375 → 127,958 | 0.893× [0.782, 1.699] | 207,917 → 167,750 | 0.747× [0.726, 0.879] | 77,417 |
| Lettura completata · P99 | µs | 333,125 → 363,625 | 1.099× [0.978, 1.349] | 458,542 → 519,541 | 1.133× [0.925, 1.301] | 129,333 |
| Lettura completata · minimo dei campioni | µs | 1,166 → 1,458 | 1.200× [0.921, 1.250] | 1,209 → 1,583 | 1.309× [0.758, 1.413] | 2,333 |
| Lettura completata · massimo dei campioni | µs | 410,209 → 421,959 | 1.029× [0.925, 1.537] | 514,333 → 689,333 | 1.340× [0.865, 1.626] | 165,666 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 4,019 → 3,940 | 0.993× [0.974, 1.005] | 3,985 → 3,978 | 1.017× [0.995, 1.025] | 3,961 |
| Scrittura completata · P95 | ms | 15,077 → 14,997 | 0.995× [0.827, 1.052] | 15,062 → 15,889 | 1.006× [0.924, 1.137] | 4,158 |
| Scrittura completata · minimo dei campioni | ms | 2,993 → 2,951 | 0.983× [0.982, 0.986] | 2,922 → 3,010 | 1.029× [1.027, 1.030] | 2,961 |
| Scrittura completata · massimo dei campioni | ms | 16,021 → 15,032 | 0.938× [0.879, 1.061] | 15,979 → 16,926 | 1.128× [0.953, 1.309] | 7,810 |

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
| Spazio allocato dal filesystem | MiB | 4,422 → 4,422 | 1.000× [1.000, 1.000] | 5,406 → 5,406 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 4,422 → 4,422 | 1.000× [1.000, 1.000] | 5,406 → 5,406 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 11,031 → 11 | 0.996× [0.989, 1.003] | 12,188 → 12,047 | 0.985× [0.980, 0.988] | 7,750 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0471 → 0,0429 | 0.806× [0.701, 1.975] | 0,0622 → 0,0666 | 0.907× [0.732, 1.487] | 0,0416 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 343 → 337 | 0.983× [0.948, 1.165] | 333 → 309 | 0.933× [0.901, 0.949] | 321 |
| CPU di sistema | ms | 15,869 → 16,819 | 1.316× [0.496, 1.376] | 13,405 → 16,547 | 1.010× [0.774, 1.387] | 7,002 |
| CPU totale | ms | 28,949 → 30,394 | 1.197× [0.572, 1.317] | 26,776 → 29,821 | 1.029× [0.788, 1.294] | 9,110 |
| CPU utente | ms | 13,080 → 13,575 | 1.052× [0.689, 1.252] | 13,371 → 13,274 | 1.056× [0.802, 1.194] | 2,108 |
| Occupazione CPU del processo | % | 16,74 → 19,99 | 1.232× [0.622, 1.266] | 16,65 → 18,42 | 0.970× [0.797, 1.167] | 7,41 |
| RSS corrente a fine telemetria | MiB | 10,453 → 10,422 | 0.994× [0.982, 1.001] | 11,609 → 11,438 | 0.984× [0.984, 0.985] | 7,594 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 22,525 → 24,457 | 1.029× [0.961, 1.086] | 23,129 → 22,970 | 0.942× [0.902, 1.012] | 3,568 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 8,153 → 6,522 | 0.783× [0.730, 1.819] | 9,996 → 10,775 | 0.962× [0.812, 1.470] | 5,108 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 120 → 123 | 0.992× [0.933, 1.070] | 174 → 167 | 0.954× [0.948, 0.994] | 19 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,031 → 11 | 0.996× [0.989, 1.003] | 12,188 → 12,047 | 0.985× [0.980, 0.988] | 7,750 |
| Intervallo wall della telemetria | ms | 165,097 → 152,052 | 0.972× [0.921, 1.041] | 160,781 → 161,898 | 1.061× [0.989, 1.109] | 123,720 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 10,587 → 10,564 | 1.006× [0.924, 1.053] | 11,976 → 11,424 | 1.011× [0.876, 1.105] | 4,387 |
| Operazioni completate (totale) | op/s | 380,33 → 354,95 | 0.958× [0.924, 1.004] | 343,74 → 346,04 | 1.007× [0.892, 1.070] | 515,55 |
| Operazioni completate, checkpoint finale incluso | op/s | 374,52 → 349,55 | 0.958× [0.925, 1.005] | 338,17 → 340,32 | 1.006× [0.892, 1.071] | 511,03 |
| Scritture completate, checkpoint finale incluso | op/s | 187,26 → 174,78 | 0.958× [0.925, 1.005] | 169,08 → 170,16 | 1.006× [0.892, 1.071] | 255,52 |
| Letture completate | op/s | 190,17 → 177,48 | 0.958× [0.924, 1.004] | 171,87 → 173,02 | 1.007× [0.892, 1.070] | 257,77 |
| Lettura completata · frequenza di servizio | op/s | 95.132,13 → 79.538,43 | 0.817× [0.752, 1.277] | 63.410,76 → 62.289,59 | 0.977× [0.967, 1.107] | 172.102,46 |
| Preparazione | ms | 24,745 → 24,985 | 1.070× [1.010, 1.135] | 33,824 → 35,088 | 1.008× [0.977, 1.074] | 15,033 |
| Durata totale del carico | ms | 673,095 → 721,225 | 1.044× [0.996, 1.082] | 744,739 → 739,809 | 0.993× [0.935, 1.121] | 496,560 |
| Scritture completate | op/s | 190,17 → 177,48 | 0.958× [0.924, 1.004] | 171,87 → 173,02 | 1.007× [0.892, 1.070] | 257,77 |
| Scrittura completata · frequenza di servizio | op/s | 190,20 → 177,50 | 0.958× [0.924, 1.004] | 171,90 → 173,04 | 1.007× [0.892, 1.070] | 257,81 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 12,520 → 15,728 | 1.276× [0.738, 1.358] | 20,583 → 20,646 | 1.014× [0.931, 1.026] | 5,083 |
| Lettura completata · P95 | µs | 19,250 → 19,458 | 1.043× [0.802, 1.304] | 27,208 → 28,292 | 1.069× [0.827, 1.110] | 8,125 |
| Lettura completata · P99 | µs | 83,750 → 109,500 | 1.307× [0.910, 3.134] | 114,084 → 93,166 | 0.852× [0.727, 1.180] | 13,959 |
| Lettura completata · minimo dei campioni | µs | 1,375 → 1,250 | 0.940× [0.636, 1.363] | 1,375 → 1,375 | 1.000× [0.941, 1.479] | 4,833 |
| Lettura completata · massimo dei campioni | µs | 256,583 → 312,875 | 1.254× [0.849, 1.266] | 339,583 → 312,417 | 0.915× [0.781, 1.158] | 36 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 4,051 → 4,134 | 1.018× [0.919, 1.036] | 4,145 → 4,896 | 1.123× [1.048, 1.223] | 3,972 |
| Scrittura completata · P95 | ms | 15,023 → 15,990 | 1.048× [1.003, 1.064] | 16,031 → 15,928 | 0.942× [0.931, 1.068] | 4,499 |
| Scrittura completata · P99 | ms | 16,888 → 18,205 | 1.078× [1.059, 1.094] | 17,951 → 17,009 | 0.948× [0.760, 1.100] | 8,518 |
| Scrittura completata · minimo dei campioni | ms | 2,895 → 2,954 | 1.020× [0.952, 1.030] | 2,948 → 2,976 | 1.009× [0.979, 1.292] | 2,874 |
| Scrittura completata · massimo dei campioni | ms | 16,923 → 19,548 | 1.145× [0.998, 1.247] | 19,514 → 17,019 | 0.872× [0.510, 1.002] | 10,668 |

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
| Spazio allocato dal filesystem | MiB | 14,250 → 14,250 | 1.000× [1.000, 1.000] | 14,484 → 14,484 | 1.000× [1.000, 1.000] | 0,020 |
| File principale | MiB | 14,250 → 14,250 | 1.000× [1.000, 1.000] | 14,484 → 14,484 | 1.000× [1.000, 1.000] | 0,020 |
| Picco RSS | MiB | 8,953 → 9,031 | 1.009× [1.005, 1.012] | 9,328 → 9,453 | 1.013× [1.005, 1.015] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,235 → 1,235 | 1.000× [1.000, 1.000] | 1,215 → 1,215 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0217 → 0,0182 | 1.156× [0.554, 1.469] | 0,0359 → 0,0200 | 0.771× [0.414, 0.794] | 0,0081 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 840 → 856 | 1.017× [1.006, 1.039] | 903 → 854 | 0.990× [0.865, 1.005] | 595 |
| CPU di sistema | ms | 63,043 → 65,306 | 0.851× [0.825, 1.133] | 59,291 → 61,878 | 1.044× [0.915, 1.439] | 36,395 |
| CPU totale | ms | 108,840 → 113,252 | 0.874× [0.857, 1.161] | 96,876 → 107,776 | 1.077× [0.996, 1.408] | 40,250 |
| CPU utente | ms | 45,797 → 47,946 | 0.950× [0.866, 1.199] | 37,585 → 46,553 | 1.130× [1.129, 1.362] | 3,818 |
| Occupazione CPU del processo | % | 16,33 → 15,08 | 0.877× [0.792, 1.112] | 13,62 → 14,57 | 1.152× [1.003, 1.255] | 8,22 |
| RSS corrente a fine telemetria | MiB | 8,781 → 8,859 | 1.009× [1.005, 1.012] | 9,156 → 9,281 | 1.014× [1.005, 1.015] | 6,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 17,594 → 17,594 | 1.000× [1.000, 1.000] | 17,594 → 17,594 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 26,139 → 24,394 | 0.958× [0.924, 1.004] | 23,624 → 23,781 | 1.007× [0.892, 1.070] | 3,532 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,451 → 13,673 | 1.152× [0.579, 1.590] | 24,185 → 14,825 | 0.742× [0.464, 0.766] | 3,945 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 63 → 73 | 1.175× [1.109, 1.177] | 66 → 57 | 0.848× [0.826, 1.076] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,953 → 9,031 | 1.009× [1.005, 1.012] | 9,328 → 9,453 | 1.013× [1.005, 1.015] | 6,859 |
| Intervallo wall della telemetria | ms | 673,095 → 721,225 | 1.044× [0.996, 1.082] | 744,739 → 739,809 | 0.993× [0.935, 1.121] | 496,560 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 17,423 → 17,502 | 1.005× [0.997, 1.010] | 16,552 → 17,503 | 1.047× [0.995, 1.073] | 7,706 |
| Commit | ms | 17,423 → 17,502 | 1.005× [0.997, 1.010] | 16,552 → 17,503 | 1.047× [0.995, 1.073] | 4,459 |
| Caricamento con tutte le fasi previste | ms | 18,951 → 18,908 | 0.998× [0.954, 0.998] | 31,793 → 30,098 | 0.971× [0.943, 1.000] | 8,218 |
| Righe, tutte le fasi previste | righe/s | 52.768,1 → 52.886,4 | 1.002× [1.002, 1.049] | 31.453,2 → 33.224,8 | 1.030× [1.000, 1.061] | 121.681,0 |
| Consolidamento | ms | — | — | 14,018 → 12,152 | 0.932× [0.789, 0.941] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 400.000 → 371.526,23 | 0.941× [0.929, 1.532] | 384.674,57 → 379.737,22 | 0.990× [0.762, 0.997] | 267.852,36 |
| Caricamento durevole | ms | 18,951 → 18,908 | 0.998× [0.954, 0.998] | 17,960 → 18,908 | 1.047× [0.999, 1.064] | 8,218 |
| Righe durevoli | righe/s | 52.768,1 → 52.886,4 | 1.002× [1.002, 1.049] | 55.678,1 → 52.888,5 | 0.956× [0.940, 1.001] | 121.681,0 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 46.100,79 → 48.682,17 | 1.056× [1.026, 1.954] | 51.812,93 → 50.760,91 | 0.967× [0.957, 0.986] | 55.996,06 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 280.363,35 → 350.852,57 | 1.169× [1.076, 2.267] | 363.636,36 → 352.907,96 | 1.048× [0.917, 1.138] | 28.777,31 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 180.180,18 → 169.975,52 | 0.943× [0.643, 2.592] | 191.080,37 → 212.765,96 | 1.041× [0.846, 1.505] | 7.585,32 |
| Caricamento SQL | ms | 1,528 → 1,422 | 0.920× [0.668, 1.009] | 1,462 → 1,471 | 1.039× [0.960, 1.044] | 0,512 |
| Righe caricate | righe/s | 654.503,8 → 703.461,5 | 1.087× [0.991, 1.496] | 683.799,5 → 679.925,2 | 0.962× [0.958, 1.041] | 1.951.851,7 |
| Apertura e DDL | ms | 13,606 → 14,009 | 0.994× [0.953, 1.030] | 13,060 → 12,443 | 1.008× [0.820, 1.049] | 8,884 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 329.663,08 → 472.455,83 | 1.504× [0.976, 1.866] | 405.383,49 → 421.017,18 | 0.964× [0.828, 1.440] | 228.133,41 |
| Riapertura | µs | 240,916 → 241,250 | 0.887× [0.406, 1.056] | 231,542 → 233,500 | 1.007× [0.945, 1.040] | 707,750 |
| Transazione con rollback | µs | 40,292 → 43,916 | 0.876× [0.538, 1.194] | 38,583 → 37,709 | 0.950× [0.930, 1.140] | 13,458 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 93.457,94 → 82.078,89 | 0.937× [0.790, 1.756] | 91.048,15 → 83.563,13 | 0.992× [0.770, 1.049] | 35.408,51 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 73,542 → 74,625 | 0.840× [0.609, 1.015] | 63,125 → 73,625 | 1.274× [0.977, 1.367] | 12,917 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,083 → 1,042 | 0.962× [0.566, 0.999] | 1,041 → 1,167 | 1.078× [1.040, 1.416] | 3,458 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,917 → 0,916 | 0.999× [0.451, 1.047] | 0,875 → 0,958 | 1.095× [1.045, 1.095] | 3,125 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,209 → 9,125 | 1.090× [0.594, 1.112] | 8,666 → 8,667 | 1.005× [0.967, 1.162] | 4,959 |
| Equi-JOIN · prima chiamata | µs | 81,167 → 81,875 | 0.784× [0.508, 1.348] | 70,417 → 60,250 | 0.859× [0.822, 0.913] | 33,292 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 21 → 15,667 | 0.667× [0.488, 1.014] | 15,792 → 17,250 | 1.134× [0.822, 1.150] | 16,750 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,750 → 15,542 | 0.967× [0.584, 1.188] | 13,166 → 13,917 | 1.057× [1.010, 1.065] | 15,125 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 35,291 → 33,666 | 0.954× [0.504, 1.210] | 33,375 → 32,625 | 0.923× [0.890, 1.280] | 21,542 |
| SUM filtrata · prima chiamata | µs | 110,750 → 110,083 | 0.891× [0.504, 1.088] | 132,084 → 134 | 1.038× [0.929, 1.075] | 44,291 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 2 → 1,833 | 0.916× [0.467, 1.046] | 1,833 → 1,833 | 0.978× [0.932, 1.073] | 34,250 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,708 → 1,542 | 0.949× [0.441, 1.000] | 1,583 → 1,584 | 0.975× [0.974, 1.052] | 33,791 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,625 → 7,083 | 0.853× [0.421, 0.942] | 6,584 → 7 | 0.974× [0.789, 1.130] | 36,958 |
| GROUP BY COUNT · prima chiamata | µs | 209,167 → 217,958 | 0.966× [0.605, 1.083] | 232,208 → 238,500 | 1.027× [0.979, 1.075] | 151,291 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 5,458 → 3,625 | 0.664× [0.272, 2.280] | 3,375 → 3,333 | 0.988× [0.562, 1.290] | 131,542 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 3,125 → 2,875 | 0.920× [0.417, 1.028] | 2,709 → 2,875 | 1.078× [0.851, 1.138] | 129,958 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 8,583 → 11,584 | 1.363× [0.438, 1.437] | 11,125 → 8,791 | 0.826× [0.790, 1.061] | 138,042 |
| Ricerca puntuale · prima chiamata | µs | 45,333 → 45,958 | 0.790× [0.412, 1.072] | 69,417 → 61,292 | 0.912× [0.882, 0.969] | 8,417 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,667 → 1,333 | 0.484× [0.372, 0.999] | 1,458 → 1,500 | 1.029× [0.842, 1.234] | 4,250 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,250 → 1,125 | 0.966× [0.419, 1.000] | 1,167 → 1,250 | 1.071× [1.001, 1.100] | 3,958 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,292 → 5,292 | 0.906× [0.627, 1.041] | 4,834 → 4,500 | 0.947× [0.763, 1.000] | 5,292 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 68,167 → 54,792 | 0.704× [0.412, 1.078] | 88,708 → 79,542 | 0.911× [0.897, 0.949] | 36,625 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 10,041 → 9,542 | 1.013× [0.415, 1.170] | 9,834 → 10,292 | 1.149× [0.872, 1.216] | 27,541 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,416 → 8,750 | 1.055× [0.486, 1.065] | 7,917 → 8,666 | 1.095× [1.026, 1.146] | 26,084 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 16,083 → 24,875 | 1.075× [0.960, 1.654] | 15,125 → 16,500 | 1.088× [0.966, 1.456] | 30,625 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 560 → 560 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 8 → 8,031 | 1.000× [0.998, 1.006] | 8,047 → 8,016 | 0.996× [0.994, 1.000] | 6,625 |
| Picco RSS, consolidamento | MiB | — | — | 8,266 → 8,234 | 0.996× [0.994, 0.998] | — |
| Picco RSS, caricamento sql | MiB | 7,438 → 7,438 | 0.996× [0.994, 1.002] | 7,484 → 7,438 | 0.994× [0.994, 0.994] | 6,625 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 560 → 560 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 573,44 → 573,44 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,516 → 6,547 | 1.005× [1.002, 1.005] | 6,516 → 6,531 | 1.002× [1.000, 1.002] | 6,516 |
| Picco RSS | MiB | 8,969 → 9,047 | 1.003× [1.002, 1.009] | 9,172 → 9,172 | 1.002× [0.993, 1.002] | 6,875 |
| Picco RSS, riapertura | MiB | 8,969 → 9,016 | 1.003× [0.998, 1.009] | 9,156 → 9,172 | 1.002× [0.993, 1.003] | 6,875 |
| Picco RSS, transazione con rollback | MiB | 8,953 → 8,984 | 1.004× [0.998, 1.007] | 9,156 → 9,141 | 0.998× [0.992, 1.002] | 6,844 |
| RSS corrente | MiB | 8,969 → 9,047 | 1.003× [1.002, 1.009] | 9,172 → 9,172 | 1.002× [0.993, 1.002] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,525 → 1,525 | 1.000× [1.000, 1.000] | 1,500 → 1,500 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 20,821 → 20,821 | 1.000× [1.000, 1.000] | 35,840 → 35,840 | 1.000× [1.000, 1.000] | 6,144 |
| Potenza media attribuita | W | 0,2753 → 0,2688 | 1.028× [0.976, 2.593] | 0,2453 → 0,2626 | 1.070× [0.977, 1.080] | 0,5430 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 33 → 32 | 0.970× [0.969, 0.971] | 48 → 48 | 0.980× [0.979, 1.021] | 21 |
| CPU totale per riga logica del carico | ns/riga | 5.585 → 5.381 | 0.948× [0.686, 1.011] | 7.062 → 7.095 | 0.987× [0.960, 1.033] | 4.675 |
| CPU di sistema | ms | 3,683 → 3,538 | 0.961× [0.722, 1.001] | 4,680 → 4,709 | 0.988× [0.953, 1.028] | 2,413 |
| CPU totale | ms | 5,585 → 5,381 | 0.948× [0.686, 1.011] | 7,062 → 7,095 | 0.987× [0.960, 1.033] | 4,675 |
| CPU utente | ms | 1,902 → 1,851 | 0.925× [0.585, 1.029] | 2,397 → 2,386 | 0.986× [0.973, 1.044] | 2,262 |
| Occupazione CPU del processo | % | 16,58 → 15,84 | 0.955× [0.754, 0.998] | 15,53 → 15,94 | 1.027× [1.019, 1.034] | 25,04 |
| RSS corrente a fine telemetria | MiB | 8,969 → 9,047 | 1.003× [1.002, 1.009] | 9,172 → 9,172 | 1.002× [0.993, 1.002] | 6,859 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 488 → 488 | 1.000× [1.000, 1.000] | 840 → 840 | 1.000× [1.000, 1.000] | 144 |
| Velocità di scrittura attribuita | MiB/s | 13,707 → 13,769 | 1.007× [0.987, 1.099] | 17,990 → 18,765 | 1.040× [0.986, 1.078] | 7,266 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,573 → 9,468 | 1.020× [0.989, 2.359] | 11,383 → 11,478 | 1.002× [0.991, 1.029] | 10,348 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.572,68 → 9.468,29 | 1.020× [0.989, 2.359] | 11.382,86 → 11.477,60 | 1.002× [0.991, 1.029] | 10.347,87 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 230 → 236 | 1.017× [1.009, 1.026] | 243 → 244 | 1.008× [0.988, 1.008] | 101 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 8,969 → 9,047 | 1.003× [1.002, 1.009] | 9,172 → 9,172 | 1.002× [0.993, 1.002] | 6,875 |
| Intervallo wall della telemetria | ms | 34,768 → 34,611 | 0.993× [0.910, 1.013] | 45,598 → 43,716 | 0.961× [0.928, 1.014] | 19,354 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 20,284 → 19,311 | 0.952× [0.910, 1.002] | 20,288 → 19,405 | 0.956× [0.956, 0.995] | 8,359 |
| Commit | ms | 20,284 → 19,311 | 0.952× [0.910, 1.002] | 20,288 → 19,405 | 0.956× [0.956, 0.995] | 3,313 |
| Caricamento con tutte le fasi previste | ms | 23,971 → 22,922 | 0.956× [0.920, 1.000] | 40,975 → 40,840 | 0.997× [0.950, 1.049] | 13,059 |
| Righe, tutte le fasi previste | righe/s | 417.173,7 → 436.254,2 | 1.046× [1.000, 1.087] | 244.050,3 → 244.859,7 | 1.003× [0.953, 1.052] | 765.770,1 |
| Consolidamento | ms | — | — | 17,126 → 18,007 | 1.051× [0.937, 1.124] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 393.421,98 → 387.146,73 | 0.984× [0.901, 1.146] | 351.939,18 → 392.126,11 | 1.027× [1.023, 1.200] | 218.178,64 |
| Caricamento durevole | ms | 23,971 → 22,922 | 0.956× [0.920, 1.000] | 23,893 → 22,956 | 0.961× [0.957, 0.997] | 13,059 |
| Righe durevoli | righe/s | 417.173,7 → 436.254,2 | 1.046× [1.000, 1.087] | 418.539,2 → 435.608,1 | 1.041× [1.003, 1.045] | 765.770,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.166,55 → 47.095,17 | 0.960× [0.869, 1.070] | 51.590,00 → 50.000 | 0.954× [0.857, 1.011] | 54.496,51 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 337.086,23 → 322.580,65 | 1.028× [0.836, 1.046] | 269.658,07 → 358.191,85 | 1.328× [0.983, 1.543] | 3.343,82 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 198.680,76 → 200.320,51 | 0.886× [0.836, 1.052] | 189.279,22 → 237.620,00 | 1.286× [1.130, 1.372] | 775,72 |
| Caricamento SQL | ms | 3,641 → 3,590 | 0.979× [0.973, 0.986] | 3,604 → 3,551 | 0.985× [0.968, 1.006] | 4,686 |
| Righe caricate | righe/s | 2.746.152,8 → 2.785.418,3 | 1.021× [1.014, 1.027] | 2.774.341,4 → 2.816.108,1 | 1.015× [0.994, 1.033] | 2.134.187,0 |
| Apertura e DDL | ms | 13,873 → 14,466 | 1.043× [1.018, 1.086] | 13,002 → 14,130 | 1.029× [1.029, 1.087] | 9,583 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 476.099,79 → 483.886,58 | 1.004× [0.946, 1.016] | 481.974,17 → 481.974,17 | 1.000× [0.707, 1.482] | 211.640,21 |
| Riapertura | µs | 235,791 → 238,208 | 1.011× [0.955, 1.043] | 241,916 → 242,500 | 1.031× [0.926, 1.074] | 747,917 |
| Transazione con rollback | µs | 44 → 46,458 | 1.102× [1.006, 1.116] | 44,833 → 41,209 | 1.007× [0.905, 1.044] | 35,292 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 89.151,99 → 81.409,36 | 0.913× [0.869, 1.006] | 87.782,44 → 82.759,53 | 0.943× [0.866, 1.061] | 31.957,46 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 72,584 → 73,583 | 1.014× [0.938, 1.031] | 76,375 → 75,500 | 0.968× [0.939, 1.082] | 16,125 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,083 → 1,041 | 0.960× [0.960, 1.039] | 1,042 → 1,041 | 0.999× [0.923, 0.999] | 4,250 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 → 0,833 | 0.999× [0.792, 1.095] | 0,917 → 0,958 | 0.999× [0.958, 1.143] | 3,959 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,458 → 8,625 | 1.020× [0.870, 1.150] | 9,791 → 8,334 | 0.944× [0.780, 0.966] | 6 |
| Equi-JOIN · prima chiamata | µs | 78,167 → 78,375 | 0.983× [0.918, 1.006] | 76,916 → 77,791 | 1.005× [0.994, 1.024] | 38,417 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,417 → 18,584 | 1.112× [0.738, 1.196] | 15,083 → 18,750 | 1.135× [1.033, 1.282] | 17,792 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,667 → 13,625 | 1.006× [0.876, 1.045] | 13,042 → 13,625 | 1.006× [1.003, 1.048] | 15,333 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 34,542 → 37,083 | 1.092× [1.065, 1.150] | 33,291 → 30,541 | 1.050× [0.803, 1.065] | 21,833 |
| SUM filtrata · prima chiamata | µs | 707,500 → 703,958 | 1.013× [0.984, 1.072] | 820,833 → 842,750 | 1.027× [1.009, 1.039] | 314,667 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,791 → 1,791 | 1.000× [0.931, 1.024] | 2,042 → 1,750 | 0.857× [0.750, 1.098] | 298,334 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,583 → 1,541 | 0.973× [0.919, 1.026] | 1,625 → 1,542 | 0.949× [0.795, 1.054] | 298 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,834 → 8,333 | 1.012× [0.922, 1.346] | 9,459 → 7,292 | 0.771× [0.720, 0.987] | 301,625 |
| GROUP BY COUNT · prima chiamata | ms | 1,673 → 1,661 | 0.993× [0.957, 1.038] | 1,804 → 1,792 | 1.003× [0.991, 1.006] | 1,358 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,004 | 1.088× [0.939, 1.268] | 0,003 → 0,003 | 0.909× [0.809, 0.974] | 1,290 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.000× [0.918, 1.105] | 0,003 → 0,003 | 0.940× [0.831, 1.015] | 1,284 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,010 | 1.074× [1.009, 1.391] | 0,011 → 0,009 | 0.808× [0.649, 1.054] | 1,294 |
| Ricerca puntuale · prima chiamata | µs | 49,958 → 46,375 | 0.977× [0.852, 1.007] | 78,791 → 78,833 | 0.999× [0.940, 1.086] | 9,042 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,292 → 1,375 | 1.064× [0.882, 1.161] | 1,291 → 1,333 | 1.066× [0.911, 1.162] | 4,583 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,208 → 1,167 | 1.037× [0.897, 1.070] | 1,125 → 1,166 | 1.036× [0.964, 1.036] | 4,083 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,167 → 4,875 | 0.959× [0.649, 1.032] | 5,250 → 5,250 | 0.981× [0.529, 1.032] | 5,792 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 63,166 → 59,333 | 0.939× [0.858, 1.021] | 93,417 → 90,958 | 0.971× [0.950, 0.998] | 38,208 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 10,709 → 10,417 | 1.078× [0.849, 1.196] | 11,625 → 10,125 | 0.871× [0.786, 1.256] | 29,709 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,250 → 8,916 | 1.075× [1.020, 1.103] | 8,167 → 9,125 | 1.117× [1.048, 1.168] | 29,083 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 16,834 → 18,625 | 1.335× [0.978, 1.354] | 16,750 → 18,708 | 1.074× [0.983, 1.212] | 34,791 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,969 → 1,969 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 9,297 → 9,297 | 1.000× [0.998, 1.010] | 9,312 → 9,312 | 1.000× [0.997, 1.005] | 6,766 |
| Picco RSS, consolidamento | MiB | — | — | 9,578 → 9,578 | 1.000× [0.998, 1.005] | — |
| Picco RSS, caricamento sql | MiB | 7,547 → 7,516 | 0.996× [0.994, 1.004] | 7,531 → 7,547 | 1.002× [0.996, 1.006] | 6,766 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,969 → 1,969 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 206,44 → 206,44 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,516 → 6,547 | 1.002× [1.002, 1.005] | 6,516 → 6,531 | 1.002× [1.000, 1.005] | 6,516 |
| Picco RSS | MiB | 10,234 → 10,328 | 1.009× [1.006, 1.011] | 10,531 → 10,500 | 0.997× [0.996, 1.007] | 7,359 |
| Picco RSS, riapertura | MiB | 10,234 → 10,328 | 1.009× [1.006, 1.011] | 10,531 → 10,500 | 0.997× [0.996, 1.007] | 7,281 |
| Picco RSS, transazione con rollback | MiB | 10,219 → 10,297 | 1.009× [1.005, 1.009] | 10,516 → 10,469 | 0.996× [0.991, 1.007] | 7,250 |
| RSS corrente | MiB | 10,234 → 10,328 | 1.009× [1.006, 1.011] | 10,531 → 10,500 | 0.997× [0.996, 1.007] | 7,359 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,448 → 2,448 | 1.000× [1.000, 1.000] | 2,484 → 2,484 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,530 → 10,530 | 1.000× [1.000, 1.000] | 21,367 → 21,367 | 1.000× [1.000, 1.000] | 1,502 |
| Potenza media attribuita | W | 0,3890 → 0,3938 | 1.012× [0.987, 1.017] | 0,4042 → 0,3946 | 0.984× [0.940, 1.020] | 0,8551 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 32 → 33 | 1.031× [1.000, 1.094] | 50 → 53 | 1.060× [0.926, 1.125] | 24 |
| CPU totale per riga logica del carico | ns/riga | 1.273,60 → 1.252,10 | 0.985× [0.983, 1.002] | 1.874,90 → 1.844,80 | 0.986× [0.980, 1.001] | 1.823,70 |
| CPU di sistema | ms | 5,313 → 5,297 | 0.997× [0.978, 1.000] | 7,570 → 7,613 | 1.003× [0.998, 1.009] | 3,125 |
| CPU totale | ms | 12,736 → 12,521 | 0.985× [0.983, 1.002] | 18,749 → 18,448 | 0.986× [0.980, 1.001] | 18,237 |
| CPU utente | ms | 7,360 → 7,251 | 0.990× [0.973, 1.003] | 11,128 → 10,857 | 0.970× [0.969, 0.999] | 15,165 |
| Occupazione CPU del processo | % | 30,53 → 31,02 | 1.016× [0.959, 1.019] | 31,92 → 31,61 | 0.982× [0.949, 1.008] | 53,49 |
| RSS corrente a fine telemetria | MiB | 10,234 → 10,328 | 1.009× [1.006, 1.011] | 10,531 → 10,500 | 0.997× [0.996, 1.007] | 7,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,410 → 2,410 | 1.000× [1.000, 1.000] | 4,891 → 4,891 | 1.000× [1.000, 1.000] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 58,392 → 59,658 | 1.018× [0.975, 1.032] | 84,673 → 83,791 | 0.996× [0.948, 1.028] | 10,130 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,996 → 15,911 | 0.995× [0.986, 1.012] | 23,349 → 23,138 | 0.991× [0.987, 0.992] | 28,854 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.599,64 → 1.591,11 | 0.995× [0.986, 1.012] | 2.334,87 → 2.313,78 | 0.991× [0.987, 0.992] | 2.885,42 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 311 → 318 | 1.023× [1.016, 1.026] | 330 → 329 | 0.997× [0.994, 1.018] | 132 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 10,234 → 10,328 | 1.009× [1.006, 1.011] | 10,531 → 10,500 | 0.997× [0.996, 1.007] | 7,359 |
| Intervallo wall della telemetria | ms | 41,276 → 40,399 | 0.982× [0.969, 1.025] | 57,759 → 58,367 | 1.004× [0.973, 1.055] | 33,934 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 28,210 → 27,795 | 0.933× [0.908, 1.080] | 29,085 → 27,501 | 0.946× [0.793, 1.073] | 13,195 |
| Commit | ms | 28,210 → 27,795 | 0.933× [0.908, 1.080] | 29,085 → 27,501 | 0.946× [0.793, 1.073] | 7,085 |
| Caricamento con tutte le fasi previste | ms | 58,813 → 58,651 | 0.982× [0.952, 1.033] | 83,666 → 82,675 | 1.006× [0.942, 1.027] | 43,049 |
| Righe, tutte le fasi previste | righe/s | 170.030,9 → 170.499,6 | 1.018× [0.968, 1.051] | 119.523,3 → 120.955,6 | 0.994× [0.974, 1.062] | 232.292,8 |
| Consolidamento | ms | — | — | 22,460 → 24,171 | 1.074× [1.005, 1.096] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 568.698,82 → 545.494,22 | 0.964× [0.959, 1.072] | 543.065,06 → 558.098,00 | 1.054× [1.028, 1.099] | 76.431,56 |
| Caricamento durevole | ms | 58,813 → 58,651 | 0.982× [0.952, 1.033] | 60,108 → 58,504 | 0.973× [0.894, 1.036] | 43,049 |
| Righe durevoli | righe/s | 170.030,9 → 170.499,6 | 1.018× [0.968, 1.051] | 166.366,4 → 170.927,6 | 1.027× [0.965, 1.118] | 232.292,8 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 59.172,30 → 53.403,97 | 0.903× [0.843, 0.948] | 56.818,18 → 55.019,42 | 0.976× [0.889, 0.983] | 56.979,41 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 357.142,86 → 356.099,99 | 1.003× [0.997, 1.057] | 365.871,51 → 366.972,48 | 1.009× [0.952, 1.049] | 3.131,94 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 221.004,24 → 241.943,29 | 1.117× [0.784, 1.200] | 203.392,59 → 240.003,84 | 1.189× [0.944, 1.324] | 759,38 |
| Caricamento SQL | ms | 30,955 → 30,856 | 0.995× [0.994, 1.026] | 30,673 → 30,774 | 1.001× [0.999, 1.003] | 29,906 |
| Righe caricate | righe/s | 323.052,6 → 324.081,3 | 1.005× [0.974, 1.006] | 326.016,5 → 324.951,0 | 0.999× [0.997, 1.001] | 334.386,2 |
| Apertura e DDL | ms | 14,335 → 13,891 | 0.947× [0.941, 1.059] | 14,827 → 13,146 | 0.831× [0.743, 1.076] | 10,037 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 315.796,12 → 314.149,28 | 0.995× [0.982, 1.019] | 298.525,29 → 325.203,25 | 1.104× [0.858, 1.374] | 46.948,36 |
| Riapertura | µs | 249,250 → 251,500 | 1.024× [0.986, 1.032] | 243,792 → 242 | 0.983× [0.915, 1.051] | 789,292 |
| Transazione con rollback | µs | 50,125 → 52 | 1.105× [0.876, 1.257] | 48,416 → 46,625 | 0.997× [0.937, 1.079] | 19,542 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 28.929,83 → 26.286,74 | 0.895× [0.882, 0.924] | 28.673,84 → 26.857,61 | 0.937× [0.906, 0.976] | 7.122,93 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 80,958 → 82,042 | 1.031× [0.827, 1.125] | 76,583 → 80,042 | 1.029× [1.020, 1.212] | 39,750 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,042 → 1,083 | 1.039× [0.960, 1.039] | 1,083 → 1,042 | 1.001× [0.961, 1.001] | 12,709 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,916 → 1 | 1.092× [1.000, 1.095] | 0,875 → 0,917 | 1.047× [1.000, 1.101] | 12 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,667 → 4,708 | 1.009× [0.915, 1.009] | 4,916 → 4,584 | 0.912× [0.872, 0.932] | 14,584 |
| Equi-JOIN · prima chiamata | µs | 72,750 → 74,500 | 1.049× [1.003, 1.178] | 77,250 → 74,666 | 0.979× [0.967, 1.303] | 39,208 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,292 → 16,792 | 1.175× [1.040, 1.392] | 15,125 → 14,875 | 0.994× [0.920, 1.063] | 16,333 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,750 → 13,375 | 1.046× [1.046, 1.088] | 12,959 → 13,500 | 1.042× [0.975, 1.074] | 15,792 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 27,875 → 30,625 | 1.099× [0.986, 1.159] | 30,042 → 29,416 | 0.964× [0.911, 1.486] | 21,583 |
| SUM filtrata · prima chiamata | µs | 782,916 → 786 | 1.004× [0.992, 1.035] | 777,583 → 809,791 | 1.037× [1.028, 1.123] | 339,250 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,709 → 1,791 | 1.023× [0.999, 1.102] | 1,667 → 1,833 | 1.073× [1.026, 1.100] | 318,709 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,500 → 1,541 | 1.000× [0.972, 1.083] | 1,500 → 1,583 | 1.055× [1.000, 1.055] | 317,458 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,125 → 6,959 | 0.933× [0.916, 1.023] | 6,958 → 6,666 | 0.988× [0.849, 1.026] | 323,583 |
| GROUP BY COUNT · prima chiamata | ms | 1,769 → 1,767 | 0.998× [0.994, 0.999] | 1,789 → 1,759 | 0.984× [0.981, 0.999] | 1,352 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.914× [0.891, 1.250] | 0,003 → 0,003 | 0.924× [0.693, 1.015] | 1,315 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.957× [0.956, 1.046] | 0,003 → 0,003 | 1.000× [0.863, 1.045] | 1,308 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,008 | 0.980× [0.886, 1.344] | 0,009 → 0,009 | 0.908× [0.753, 1.115] | 1,328 |
| Ricerca puntuale · prima chiamata | µs | 48,791 → 49 | 1.000× [0.938, 1.127] | 108,250 → 107,958 | 0.997× [0.987, 1.156] | 32,625 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,250 → 2,208 | 0.981× [0.981, 1.000] | 2,208 → 2,250 | 0.962× [0.604, 1.019] | 21,167 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,084 | 1.000× [0.962, 1.000] | 2,083 → 2,084 | 0.960× [0.926, 1.041] | 18,542 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,459 → 6,750 | 1.032× [0.968, 1.051] | 7,459 → 6,083 | 0.816× [0.788, 1.411] | 23,833 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 122,917 → 120,459 | 0.981× [0.967, 1.124] | 200,875 → 215,958 | 1.102× [1.047, 1.142] | 173 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 31,458 → 37,500 | 1.183× [1.125, 1.192] | 31,792 → 35,500 | 1.117× [0.990, 1.201] | 138,708 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 30,959 → 32,166 | 1.035× [1.029, 1.047] | 31,667 → 32,042 | 1.012× [0.971, 1.044] | 134,292 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 46,416 → 45,208 | 1.127× [0.974, 1.134] | 44,125 → 44,209 | 0.952× [0.817, 1.303] | 146,750 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 11,609 → 11,594 | 0.999× [0.997, 0.999] | 11,609 → 11,594 | 0.999× [0.997, 0.999] | 7,953 |
| Picco RSS, consolidamento | MiB | — | — | 13,141 → 13,047 | 0.993× [0.993, 0.999] | — |
| Picco RSS, caricamento sql | MiB | 8,203 → 8,219 | 0.998× [0.996, 1.002] | 8,203 → 8,203 | 0.996× [0.996, 1.002] | 7,953 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 280,17 → 280,17 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,578 | 1.007× [1.002, 1.007] | 6,531 → 6,562 | 1.005× [1.005, 1.005] | 6,516 |
| Picco RSS | MiB | 12,547 → 12,672 | 1.012× [1.001, 1.022] | 14,266 → 14,312 | 1.005× [0.995, 1.012] | 8,688 |
| Picco RSS, riapertura | MiB | 12,547 → 12,672 | 1.014× [1.001, 1.022] | 14,266 → 14,312 | 1.005× [0.995, 1.011] | 8,594 |
| Picco RSS, transazione con rollback | MiB | 12,531 → 12,641 | 1.014× [1.000, 1.021] | 14,250 → 14,281 | 1.002× [0.992, 1.010] | 8,562 |
| RSS corrente | MiB | 12,547 → 12,672 | 1.012× [1.001, 1.022] | 14,266 → 14,312 | 1.005× [0.995, 1.012] | 8,688 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,925 → 3,925 | 1.000× [1.000, 1.000] | 4,114 → 4,114 | 1.000× [1.000, 1.000] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,492 → 2,492 | 1.000× [1.000, 1.000] | 4,803 → 4,803 | 1.000× [1.000, 1.000] | 0,828 |
| Potenza media attribuita | W | 0,7483 → 0,7484 | 1.000× [0.984, 1.048] | 0,6839 → 0,7105 | 1.039× [0.964, 1.069] | 1,0288 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 42 → 41 | 0.976× [0.932, 0.976] | 62 → 62 | 1.000× [0.984, 1.000] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.206,20 → 4.223 | 1.004× [0.995, 1.032] | 5.407,20 → 5.413 | 1.001× [1.000, 1.004] | 4.824,10 |
| CPU di sistema | ms | 8,185 → 8,429 | 1.028× [0.996, 1.140] | 13,415 → 13,681 | 1.018× [1.007, 1.020] | 6,570 |
| CPU totale | ms | 42,062 → 42,230 | 1.004× [0.995, 1.032] | 54,072 → 54,130 | 1.001× [1.000, 1.004] | 48,241 |
| CPU utente | ms | 33,877 → 33,801 | 0.998× [0.995, 1.008] | 40,557 → 40,453 | 0.996× [0.994, 1.003] | 41,671 |
| Occupazione CPU del processo | % | 53,90 → 55,72 | 1.034× [0.980, 1.053] | 52,22 → 53,91 | 1.040× [0.970, 1.080] | 73,27 |
| RSS corrente a fine telemetria | MiB | 12,547 → 12,672 | 1.012× [1.001, 1.022] | 14,266 → 14,312 | 1.005× [0.995, 1.012] | 8,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,703 → 5,703 | 1.000× [1.000, 1.000] | 10,992 → 10,992 | 1.000× [1.000, 1.000] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 74,021 → 74,392 | 1.001× [0.985, 1.049] | 105,982 → 109,912 | 1.040× [0.969, 1.075] | 28,775 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 57,507 → 57,483 | 0.999× [0.998, 1.000] | 71,143 → 70,953 | 0.994× [0.994, 0.999] | 67,733 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.750,68 → 5.748,26 | 0.999× [0.998, 1.000] | 7.114,33 → 7.095,34 | 0.994× [0.994, 0.999] | 6.773,32 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 459 → 468 | 1.024× [1.004, 1.041] | 569 → 573 | 1.011× [0.993, 1.021] | 218 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 12,547 → 12,672 | 1.012× [1.001, 1.022] | 14,266 → 14,312 | 1.005× [0.995, 1.012] | 8,688 |
| Intervallo wall della telemetria | ms | 77,048 → 76,663 | 0.999× [0.953, 1.015] | 103,717 → 100,009 | 0.961× [0.930, 1.032] | 65,840 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 82,133 → 82,275 | 0.983× [0.964, 1.005] | 68,718 → 82,265 | 1.126× [1.107, 1.297] | 30,656 |
| Commit | ms | 82,133 → 82,275 | 0.983× [0.964, 1.005] | 68,718 → 82,265 | 1.126× [1.107, 1.297] | 9,150 |
| Caricamento con tutte le fasi previste | ms | 369,001 → 368,174 | 0.998× [0.986, 1.046] | 475,190 → 500,056 | 1.032× [1.031, 1.074] | 349,300 |
| Righe, tutte le fasi previste | righe/s | 271.002,0 → 271.610,8 | 1.002× [0.956, 1.015] | 210.442,2 → 199.977,5 | 0.969× [0.931, 0.970] | 286.286,9 |
| Consolidamento | ms | — | — | 125,062 → 127,947 | 1.023× [1.017, 1.039] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 474.293,30 → 512.767,92 | 1.192× [0.949, 1.193] | 542.947,12 → 530.898,28 | 1.017× [0.969, 1.063] | 493,91 |
| Caricamento durevole | ms | 369,001 → 368,174 | 0.998× [0.986, 1.046] | 352,743 → 372,109 | 1.034× [1.030, 1.095] | 349,300 |
| Righe durevoli | righe/s | 271.002,0 → 271.610,8 | 1.002× [0.956, 1.015] | 283.492,5 → 268.738,5 | 0.967× [0.913, 0.971] | 286.286,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 63.124,94 → 59.523,10 | 0.925× [0.893, 0.943] | 58.765,46 → 58.679,94 | 0.933× [0.878, 1.074] | 53.239,06 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 196.386,49 → 195.442,29 | 0.995× [0.995, 1.081] | 203.724,08 → 182.648,40 | 0.822× [0.810, 1.711] | 184,62 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 153.846,15 → 176.997,42 | 1.269× [1.024, 1.322] | 211.255,70 → 214.279,59 | 1.038× [0.986, 1.133] | 50,12 |
| Caricamento SQL | ms | 286,165 → 285,899 | 1.002× [0.991, 1.058] | 284,025 → 289,844 | 1.015× [1.006, 1.049] | 318,644 |
| Righe caricate | righe/s | 349.448,9 → 349.773,9 | 0.998× [0.945, 1.009] | 352.081,1 → 345.013,6 | 0.985× [0.954, 0.994] | 313.829,5 |
| Apertura e DDL | ms | 13,951 → 13,871 | 1.009× [0.834, 1.011] | 13,211 → 13,064 | 0.879× [0.624, 1.170] | 10,007 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 297.053,23 → 307.692,31 | 1.060× [0.959, 1.077] | 310.867,94 → 318.288,88 | 1.035× [1.016, 1.238] | 46.948,36 |
| Riapertura | µs | 293,625 → 291,333 | 1.022× [0.873, 1.028] | 281,584 → 286,125 | 1.024× [0.948, 1.112] | 880,042 |
| Transazione con rollback | µs | 67,708 → 63,125 | 0.921× [0.914, 1.005] | 64,042 → 63,084 | 0.987× [0.967, 1.169] | 24,917 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 28.248,59 → 25.488,49 | 0.913× [0.886, 0.932] | 28.867,19 → 27.453,82 | 0.937× [0.934, 0.951] | 7.359,24 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,113 → 0,111 | 0.986× [0.717, 1.001] | 0,112 → 0,110 | 0.981× [0.916, 1.304] | 2,566 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.966× [0.889, 1.000] | 0,001 → 0,001 | 0.961× [0.960, 1.125] | 1,964 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000958 → 0,000917 | 0.913× [0.815, 1.200] | 0,000875 → 0,000917 | 1.096× [1.000, 1.101] | 1,923 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 → 0,005 | 0.823× [0.769, 1.076] | 0,005 → 0,005 | 0.955× [0.916, 0.983] | 2,181 |
| Equi-JOIN · prima chiamata | µs | 77,708 → 80,250 | 1.022× [0.882, 1.060] | 80,375 → 78,500 | 0.977× [0.945, 1.079] | 40,916 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 13,083 → 13,917 | 1.064× [1.051, 1.233] | 14,709 → 16,083 | 1.093× [0.754, 1.261] | 17 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,541 → 13,250 | 1.071× [1.050, 1.100] | 13,125 → 13,042 | 0.994× [0.994, 1.030] | 15,084 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 27,250 → 25,875 | 0.951× [0.943, 1.047] | 26,625 → 28,500 | 1.116× [0.948, 1.319] | 21,625 |
| SUM filtrata · prima chiamata | ms | 8,392 → 8,304 | 0.980× [0.935, 0.990] | 7,922 → 8,311 | 1.040× [1.035, 1.057] | 5,444 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.954× [0.953, 1.000] | 0,002 → 0,002 | 1.087× [0.780, 1.100] | 5,413 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 1.055× [1.055, 1.111] | 0,002 → 0,002 | 1.027× [0.854, 1.108] | 5,386 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,018 → 0,018 | 0.993× [0.867, 1.029] | 0,016 → 0,020 | 1.270× [0.539, 1.332] | 5,455 |
| GROUP BY COUNT · prima chiamata | ms | 8,760 → 8,575 | 0.973× [0.931, 1.016] | 8,016 → 8,203 | 1.028× [1.023, 1.044] | 20,427 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 → 0,004 | 0.949× [0.570, 0.989] | 0,003 → 0,003 | 1.014× [0.973, 1.089] | 19,876 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.970× [0.933, 1.127] | 0,003 → 0,003 | 0.985× [0.969, 1.016] | 19,805 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,014 → 0,011 | 0.837× [0.679, 0.885] | 0,012 → 0,011 | 0.897× [0.817, 0.982] | 20,177 |
| Ricerca puntuale · prima chiamata | µs | 57,250 → 50,500 | 0.894× [0.836, 0.994] | 119,833 → 119,584 | 0.975× [0.911, 1.013] | 58,875 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,291 → 2,292 | 1.000× [0.964, 1.056] | 2,417 → 2,292 | 0.982× [0.561, 0.983] | 21,958 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,084 → 2,041 | 1.000× [0.979, 1.019] | 2,167 → 2,083 | 0.926× [0.923, 1.040] | 18,459 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 7,708 → 6,875 | 0.847× [0.833, 1.100] | 6,500 → 6,500 | 1.007× [0.942, 1.106] | 23,292 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 117,916 → 121,083 | 1.050× [0.992, 1.134] | 209,625 → 247,167 | 1.214× [0.978, 1.229] | 168,417 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,333 → 33,333 | 1.043× [1.031, 1.144] | 31,875 → 35,667 | 1.123× [1.036, 1.125] | 135,459 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,875 → 32,083 | 1.024× [1.004, 1.031] | 31,417 → 32,042 | 1.011× [1.009, 1.025] | 131,750 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 47,917 → 55,875 | 1.146× [1.130, 1.241] | 46,291 → 41,375 | 1.032× [0.894, 1.190] | 140,792 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 14 → 14 | 1.000× [0.997, 1.004] | 14,031 → 14 | 0.998× [0.997, 1.008] | 9,297 |
| Picco RSS, consolidamento | MiB | — | — | 14,781 → 14,750 | 0.999× [0.993, 1.002] | — |
| Picco RSS, caricamento sql | MiB | 8,203 → 8,203 | 1.000× [0.998, 1.010] | 8,203 → 8,234 | 1.004× [0.998, 1.017] | 9,297 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 252,64 → 252,64 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,578 | 1.007× [1.005, 1.007] | 6,547 → 6,578 | 1.005× [1.002, 1.007] | 6,531 |
| Picco RSS | MiB | 14,922 → 15,172 | 1.017× [1.007, 1.021] | 15,875 → 16,031 | 1.002× [1.002, 1.015] | 11,641 |
| Picco RSS, riapertura | MiB | 14,922 → 15,172 | 1.017× [1.007, 1.021] | 15,875 → 16,031 | 1.002× [1.002, 1.016] | 11,641 |
| Picco RSS, transazione con rollback | MiB | 14,906 → 15,141 | 1.016× [1.005, 1.019] | 15,859 → 15,984 | 1.000× [1.000, 1.014] | 11,609 |
| RSS corrente | MiB | 14,922 → 15,172 | 1.017× [1.007, 1.021] | 15,875 → 16,031 | 1.002× [1.002, 1.015] | 11,641 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,123 → 5,123 | 1.000× [1.000, 1.000] | 5,315 → 5,315 | 1.000× [1.000, 1.000] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,896 → 2,896 | 1.000× [1.000, 1.000] | 5,594 → 5,594 | 1.000× [1.000, 1.000] | 0,885 |
| Potenza media attribuita | W | 1,2654 → 1,2723 | 1.006× [0.961, 1.011] | 1,2466 → 1,1999 | 0.970× [0.949, 0.976] | 1,2817 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 53 → 53 | 1.000× [0.898, 1.000] | 125 → 123 | 0.984× [0.924, 1.041] | 33 |
| CPU totale per riga logica del carico | ns/riga | 3.660,29 → 3.657,65 | 1.004× [0.964, 1.042] | 4.606,51 → 4.796,50 | 1.040× [1.034, 1.059] | 5.118,69 |
| CPU di sistema | ms | 55,907 → 55,856 | 0.988× [0.789, 1.011] | 86,668 → 101,037 | 1.171× [1.162, 1.216] | 82,545 |
| CPU totale | ms | 366,029 → 365,765 | 1.004× [0.964, 1.042] | 460,651 → 479,650 | 1.040× [1.034, 1.059] | 511,869 |
| CPU utente | ms | 310,122 → 309,909 | 1.003× [0.995, 1.052] | 374,618 → 378,613 | 1.005× [1.002, 1.032] | 429,324 |
| Occupazione CPU del processo | % | 90,81 → 90,79 | 1.000× [0.979, 1.013] | 89,60 → 90,61 | 0.999× [0.997, 1.012] | 96,58 |
| RSS corrente a fine telemetria | MiB | 14,922 → 15,172 | 1.017× [1.007, 1.021] | 15,875 → 16,031 | 1.002× [1.002, 1.015] | 11,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,285 → 66,285 | 1.000× [1.000, 1.000] | 128,047 → 128,047 | 1.000× [1.000, 1.000] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 164,100 → 165,520 | 1.009× [0.959, 1.016] | 250,932 → 238,963 | 0.966× [0.942, 0.973] | 38,206 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 512,789 → 509,524 | 1.002× [0.990, 1.002] | 636,169 → 640,539 | 1.004× [1.004, 1.007] | 679,794 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.127,89 → 5.095,24 | 1.002× [0.990, 1.002] | 6.361,69 → 6.405,39 | 1.004× [1.004, 1.007] | 6.797,94 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 611 → 628 | 1.028× [1.013, 1.034] | 672 → 683 | 1.004× [1.004, 1.024] | 406 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 14,922 → 15,172 | 1.017× [1.007, 1.021] | 15,875 → 16,031 | 1.002× [1.002, 1.015] | 11,641 |
| Intervallo wall della telemetria | ms | 403,931 → 400,466 | 0.991× [0.984, 1.043] | 510,286 → 535,845 | 1.035× [1.028, 1.062] | 529,916 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 548,887 → 543,141 | 0.990× [0.965, 1.053] | 526,374 → 526,581 | 1.000× [0.954, 1.041] | 114,117 |
| Commit | ms | 548,887 → 543,141 | 0.990× [0.965, 1.053] | 526,374 → 526,581 | 1.000× [0.954, 1.041] | 8,657 |
| Caricamento con tutte le fasi previste | s | 3,359 → 3,377 | 0.997× [0.992, 1.008] | 4,444 → 4,492 | 1.002× [1.001, 1.024] | 3,324 |
| Righe, tutte le fasi previste | righe/s | 297.698,8 → 296.119,6 | 1.003× [0.992, 1.008] | 225.018,3 → 222.627,3 | 0.998× [0.976, 0.999] | 300.797,7 |
| Consolidamento | s | — | — | 1,108 → 1,112 | 0.979× [0.977, 1.004] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 500.000 → 517.223,54 | 1.013× [0.966, 1.083] | 497.908,78 → 519.426,55 | 1.026× [1.000, 1.125] | 42,45 |
| Caricamento durevole | s | 3,359 → 3,377 | 0.997× [0.992, 1.008] | 3,340 → 3,378 | 1.010× [1.008, 1.031] | 3,324 |
| Righe durevoli | righe/s | 297.698,8 → 296.119,6 | 1.003× [0.992, 1.008] | 299.412,3 → 296.026,6 | 0.990× [0.970, 0.992] | 300.797,7 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 63.257,51 → 56.048,78 | 0.916× [0.823, 0.947] | 53.714,92 → 58.852,61 | 1.051× [1.027, 1.144] | 52.196,43 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 141.019,86 → 110.392,33 | 0.854× [0.580, 1.061] | 113.853,72 → 107.819,04 | 0.982× [0.947, 1.074] | 16,99 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 87.020,08 → 148.698,88 | 1.709× [0.640, 1.945] | 93.023,26 → 124.223,60 | 1.351× [0.790, 1.633] | 4,75 |
| Caricamento SQL | s | 2,837 → 2,834 | 0.993× [0.987, 1.016] | 2,813 → 2,861 | 1.019× [1.012, 1.029] | 3,211 |
| Righe caricate | righe/s | 352.527,1 → 352.874,0 | 1.007× [0.984, 1.013] | 355.434,2 → 349.578,0 | 0.982× [0.972, 0.988] | 311.406,1 |
| Apertura e DDL | ms | 14,836 → 16,449 | 1.091× [1.009, 1.267] | 15,528 → 15,671 | 0.956× [0.941, 1.016] | 12,718 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 265.477,33 → 309.252,85 | 1.199× [0.565, 1.291] | 256.950,51 → 320.020,48 | 1.204× [1.079, 1.445] | 46.511,20 |
| Riapertura | ms | 0,385 → 0,325 | 0.832× [0.826, 1.450] | 0,395 → 0,380 | 0.956× [0.770, 0.961] | 1,017 |
| Transazione con rollback | µs | 68,209 → 61,542 | 0.888× [0.882, 1.339] | 75,916 → 71,167 | 0.937× [0.691, 0.978] | 25,834 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 28.142,69 → 26.743,97 | 0.962× [0.912, 0.968] | 29.041,91 → 27.303,75 | 0.945× [0.914, 0.955] | 7.111,53 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,107 → 0,113 | 0.925× [0.877, 1.536] | 0,120 → 0,116 | 0.960× [0.956, 0.963] | 24,706 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.961× [0.926, 1.132] | 0,001 → 0,001 | 1.038× [1.000, 1.039] | 23,695 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000916 → 0,000917 | 0.955× [0.880, 1.048] | 0,000958 → 0,000917 | 0.957× [0.913, 1.045] | 21,711 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 → 0,005 | 0.936× [0.894, 1.133] | 0,006 → 0,005 | 0.961× [0.833, 0.985] | 24,382 |
| Equi-JOIN · prima chiamata | µs | 77,500 → 68,791 | 0.847× [0.833, 1.292] | 84,750 → 79,083 | 0.933× [0.763, 0.973] | 38,958 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 13,625 → 16,625 | 1.172× [1.122, 1.239] | 15,334 → 13,750 | 0.948× [0.808, 1.019] | 18,417 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,916 → 13 | 1.007× [0.987, 1.065] | 13,084 → 13 | 1.016× [0.962, 1.032] | 15,292 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 25,333 → 27,167 | 1.089× [1.005, 1.257] | 28,416 → 29,333 | 1.017× [0.958, 1.032] | 24,208 |
| SUM filtrata · prima chiamata | ms | 82,838 → 75,034 | 0.905× [0.878, 1.137] | 80,392 → 82,302 | 1.024× [0.975, 1.033] | 56,390 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.044× [1.022, 1.070] | 0,002 → 0,002 | 0.980× [0.891, 1.021] | 59,798 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 1.027× [1.025, 1.027] | 0,002 → 0,002 | 1.025× [0.999, 1.080] | 55,904 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,028 → 0,037 | 1.180× [0.889, 1.980] | 0,035 → 0,038 | 1.023× [0.924, 1.079] | 60,135 |
| GROUP BY COUNT · prima chiamata | ms | 89,911 → 82,730 | 0.920× [0.883, 1.060] | 86,141 → 81,570 | 0.945× [0.940, 0.998] | 212,376 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.959× [0.740, 1.041] | 0,004 → 0,003 | 0.881× [0.403, 1.080] | 211,297 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.015× [0.906, 1.016] | 0,003 → 0,003 | 0.971× [0.930, 1.077] | 206,182 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,038 → 0,021 | 0.554× [0.404, 1.929] | 0,030 → 0,028 | 0.749× [0.745, 1.620] | 212,331 |
| Ricerca puntuale · prima chiamata | µs | 81,833 → 70,709 | 0.823× [0.786, 1.428] | 163,833 → 145,958 | 0.886× [0.757, 0.927] | 82,167 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,292 → 2,292 | 1.000× [0.747, 1.109] | 2,333 → 2,250 | 0.928× [0.818, 0.982] | 21,917 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,209 → 2,042 | 0.905× [0.875, 1.000] | 2,083 → 2,083 | 1.020× [0.980, 1.038] | 20,042 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 7,625 → 6,875 | 0.902× [0.716, 2.272] | 8,917 → 6,375 | 0.683× [0.682, 0.874] | 23,209 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 117 → 116,917 | 0.999× [0.945, 1.138] | 319,625 → 292,542 | 0.875× [0.839, 1.047] | 179,250 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,292 → 33,541 | 1.039× [1.001, 1.159] | 31,958 → 35,875 | 1.123× [1.114, 1.130] | 140,750 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,791 → 32,333 | 1.009× [1.007, 1.033] | 31,584 → 32,375 | 1.031× [1.018, 1.033] | 136,500 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 43,250 → 53,500 | 1.069× [1.036, 1.270] | 45,084 → 41,500 | 0.920× [0.920, 1.070] | 144,250 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 256,109 → 256,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 14,109 → 13,984 | 0.991× [0.987, 0.992] | 14,078 → 14,094 | 1.001× [0.993, 1.006] | 9,453 |
| Picco RSS, consolidamento | MiB | — | — | 14,469 → 14,375 | 0.994× [0.984, 1.001] | — |
| Picco RSS, caricamento sql | MiB | 8,250 → 8,188 | 0.990× [0.987, 0.992] | 8,219 → 8,281 | 1.004× [0.992, 1.015] | 9,453 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,516 → 240,516 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 136,12 → 136,12 | 1.000× [1.000, 1.000] | 252,20 → 252,20 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,562 | 1.005× [1.000, 1.005] | 6,531 → 6,578 | 1.005× [1.005, 1.007] | 6,547 |
| Picco RSS | MiB | 15,047 → 15,172 | 1.005× [0.996, 1.009] | 15,703 → 15,750 | 1.003× [0.994, 1.010] | 11,844 |
| Picco RSS, riapertura | MiB | 15,047 → 15,172 | 1.005× [0.996, 1.009] | 15,703 → 15,750 | 1.003× [0.994, 1.010] | 11,844 |
| Picco RSS, transazione con rollback | MiB | 15,016 → 15,141 | 1.004× [0.995, 1.008] | 15,688 → 15,703 | 1.001× [0.993, 1.008] | 11,844 |
| RSS corrente | MiB | 15,047 → 15,172 | 1.005× [0.996, 1.009] | 15,703 → 15,750 | 1.003× [0.994, 1.010] | 11,688 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,185 → 4,185 | 1.000× [0.985, 1.000] | 4,358 → 4,358 | 1.000× [1.000, 1.000] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,374 → 2,374 | 1.000× [0.985, 1.000] | 4,580 → 4,580 | 1.000× [1.000, 1.000] | 0,881 |
| Potenza media attribuita | W | 1,3869 → 1,3805 | 0.999× [0.989, 1.010] | 1,3229 → 1,3153 | 0.998× [0.984, 1.003] | 1,3078 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 139 → 111 | 0.848× [0.763, 1.000] | 185 → 163 | 1.000× [0.881, 1.156] | 91 |
| CPU totale per riga logica del carico | ns/riga | 3.518,00 → 3.515,41 | 0.999× [0.990, 1.012] | 4.570,71 → 4.617,24 | 1.005× [1.000, 1.022] | 5.084,05 |
| CPU di sistema | ms | 448,864 → 451,128 | 0.995× [0.992, 1.016] | 891,763 → 883,277 | 0.992× [0.941, 0.999] | 729,382 |
| CPU totale | s | 3,518 → 3,515 | 0.999× [0.990, 1.012] | 4,571 → 4,617 | 1.005× [1.000, 1.022] | 5,084 |
| CPU utente | s | 3,072 → 3,064 | 0.997× [0.989, 1.015] | 3,679 → 3,732 | 1.015× [1.008, 1.027] | 4,352 |
| Occupazione CPU del processo | % | 98,44 → 98,43 | 1.000× [1.000, 1.010] | 98,24 → 98,36 | 1.001× [1.000, 1.003] | 99,31 |
| RSS corrente a fine telemetria | MiB | 15,047 → 15,172 | 1.005× [0.996, 1.009] | 15,703 → 15,750 | 1.003× [0.994, 1.010] | 11,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,531 → 0,531 | 1.000× [0.985, 1.000] | 1,024 → 1,024 | 1.000× [1.000, 1.000] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 151,705 → 151,034 | 0.996× [0.988, 1.010] | 225,298 → 222,892 | 0.998× [0.979, 1.001] | 39,372 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 4,946 → 4,939 | 0.999× [0.990, 1.001] | 6,166 → 6,186 | 1.002× [1.000, 1.006] | 6,691 |
| Energia attribuita per riga logica del carico | nJ/riga | 4.946,41 → 4.938,75 | 0.999× [0.990, 1.001] | 6.166,14 → 6.185,74 | 1.002× [1.000, 1.006] | 6.691,21 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 619 → 629 | 1.010× [0.997, 1.016] | 661 → 665 | 1.006× [0.992, 1.017] | 422 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 15,047 → 15,172 | 1.005× [0.996, 1.009] | 15,703 → 15,750 | 1.003× [0.994, 1.010] | 11,844 |
| Intervallo wall della telemetria | s | 3,581 → 3,578 | 0.990× [0.989, 1.012] | 4,653 → 4,703 | 1.002× [0.999, 1.022] | 5,119 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 109,41 → 116,18 | 1.037× [1.037, 1.145] | 96,94 → 107,89 | 1.098× [1.071, 1.287] | 106,32 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.309,29 → 1.278,86 | 0.999× [0.931, 1.021] | 1.244,58 → 1.281,75 | 1.030× [0.972, 1.183] | 56.137,64 |
| DELETE batch · frequenza di servizio | op/s | 100,93 → 106,42 | 1.034× [1.028, 1.135] | 89,94 → 99,10 | 1.093× [1.063, 1.279] | 106,10 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 125,04 → 140,97 | 1.094× [1.019, 1.192] | 111,88 → 128,27 | 1.090× [0.957, 1.294] | 105,36 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.730,33 → 3.651,40 | 0.984× [0.972, 0.999] | 3.602,97 → 3.687,02 | 1.013× [0.979, 1.103] | 19.484,03 |
| INSERT batch · frequenza di servizio | op/s | 120,98 → 135,72 | 1.091× [1.017, 1.184] | 108,54 → 123,76 | 1.088× [0.958, 1.287] | 104,78 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 108,44 → 115,29 | 1.063× [1.033, 1.138] | 98,85 → 105,58 | 1.014× [0.956, 1.304] | 97,41 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 711,39 → 725,92 | 1.021× [0.971, 1.069] | 697,75 → 693,26 | 0.990× [0.981, 1.072] | 33.471,04 |
| UPDATE batch · frequenza di servizio | op/s | 94,51 → 99,28 | 1.050× [1.038, 1.122] | 86,58 → 91,62 | 1.011× [0.960, 1.272] | 97,11 |
| Consolidamento | ms | 0 → 0 | — | 13,066 → 12,857 | 0.984× [0.863, 0.995] | 0 |
| Commit in preparazione | ms | 16,877 → 17,383 | 1.066× [0.893, 1.297] | 17,435 → 15,458 | 0.850× [0.749, 1.183] | 9,413 |
| Caricamento in preparazione | ms | 1,744 → 1,701 | 0.975× [0.911, 1.131] | 1,618 → 1,627 | 0.985× [0.941, 1.038] | 0,534 |
| Preparazione | ms | 32,313 → 31,479 | 0.902× [0.898, 1.216] | 47,229 → 43,629 | 0.920× [0.792, 1.073] | 16,740 |
| Apertura e schema in preparazione | ms | 13,356 → 12,058 | 0.903× [0.721, 1.139] | 14,250 → 11,477 | 0.948× [0.754, 1.008] | 7,158 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 126,04 → 128,41 | 1.042× [1.017, 1.075] | 116,08 → 127,69 | 1.095× [1.082, 1.254] | 104,79 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 27.400,74 → 26.951,20 | 0.982× [0.972, 1.080] | 20.274,72 → 19.752,42 | 0.965× [0.947, 1.081] | 101.107,74 |
| DELETE singolo · frequenza di servizio | op/s | 125,45 → 127,80 | 1.042× [1.017, 1.075] | 115,43 → 126,85 | 1.094× [1.081, 1.252] | 104,66 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 124,03 → 136,69 | 1.058× [1.018, 1.251] | 114,07 → 122,66 | 1.043× [0.950, 1.322] | 104,27 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 19.432,11 → 19.359,69 | 1.014× [0.996, 1.036] | 18.339,35 → 19.671,98 | 1.073× [0.961, 1.208] | 79.747,17 |
| INSERT singolo · frequenza di servizio | op/s | 123,25 → 135,71 | 1.058× [1.018, 1.249] | 113,41 → 121,90 | 1.042× [0.951, 1.321] | 104,11 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 135,23 → 139,38 | 1.049× [1.031, 1.059] | 114,88 → 130,70 | 1.049× [1.022, 1.335] | 98,60 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 12.706,41 → 12.833,47 | 1.012× [0.962, 1.028] | 12.165,02 → 12.156,39 | 0.996× [0.967, 1.070] | 63.868,62 |
| UPDATE singolo · frequenza di servizio | op/s | 133,80 → 137,88 | 1.048× [1.031, 1.059] | 113,84 → 129,30 | 1.048× [1.022, 1.332] | 98,43 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 9,347 → 8,739 | 0.935× [0.802, 1.036] | 11,858 → 9,485 | 0.840× [0.697, 0.905] | 9,947 |
| DELETE batch · P95 | ms | 13,470 → 13,806 | 1.025× [0.880, 1.026] | 15,464 → 13,838 | 0.895× [0.865, 1.059] | 11,024 |
| DELETE batch · P99 | ms | 15,240 → 14,958 | 0.973× [0.895, 1.104] | 16,291 → 15,513 | 0.999× [0.843, 1.006] | 11,935 |
| DELETE batch · minimo dei campioni | ms | 5,680 → 5,653 | 0.995× [0.795, 1.030] | 5,798 → 5,770 | 0.995× [0.967, 1.001] | 3,498 |
| DELETE batch · massimo dei campioni | ms | 15,702 → 15,294 | 0.925× [0.873, 1.281] | 16,882 → 17,084 | 0.950× [0.876, 1.132] | 13,837 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 8,615 → 7,941 | 0.922× [0.779, 1.048] | 11,127 → 8,697 | 0.829× [0.673, 0.912] | 9,923 |
| DELETE batch, commit e checkpoint · P95 | ms | 12,804 → 12,553 | 0.980× [0.925, 1.017] | 14,053 → 12,759 | 0.908× [0.905, 1.061] | 11,007 |
| DELETE batch, commit e checkpoint · P99 | ms | 13,902 → 13,970 | 1.005× [0.923, 1.045] | 14,845 → 14,021 | 0.953× [0.883, 1.008] | 11,911 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 5,081 → 5,066 | 0.997× [0.777, 1.028] | 5,167 → 5,165 | 0.995× [0.963, 1.005] | 3,487 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 15,005 → 14,210 | 0.945× [0.874, 1.371] | 15,374 → 15,557 | 0.903× [0.888, 1.201] | 13,818 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | µs | 706,042 → 751,104 | 1.062× [1.013, 1.065] | 746,833 → 752 | 1.013× [0.970, 1.015] | 20,667 |
| DELETE batch, esecuzione · P95 | ms | 1,256 → 1,481 | 1.000× [0.741, 1.367] | 1,508 → 1,427 | 0.940× [0.751, 1.022] | 0,022 |
| DELETE batch, esecuzione · P99 | ms | 1,498 → 1,525 | 1.021× [1.006, 1.376] | 1,529 → 1,519 | 0.992× [0.984, 1.038] | 0,027 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 575,500 → 578,250 | 1.005× [0.992, 1.009] | 575 → 577,458 | 1.005× [0.985, 1.008] | 6,917 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,507 → 1,532 | 1.016× [1.002, 1.059] | 1,539 → 1,567 | 1.018× [0.978, 1.037] | 0,028 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 7,980 → 6,444 | 0.876× [0.785, 0.931] | 9,947 → 7,505 | 0.838× [0.607, 1.068] | 10,013 |
| INSERT batch · P95 | ms | 11,854 → 11,546 | 0.974× [0.946, 0.988] | 11,824 → 12,163 | 0.988× [0.984, 1.095] | 11,599 |
| INSERT batch · P99 | ms | 12,154 → 11,998 | 0.987× [0.925, 1.058] | 12,827 → 12,743 | 0.998× [0.991, 1.001] | 11,979 |
| INSERT batch · minimo dei campioni | ms | 4,015 → 4,051 | 1.034× [0.961, 1.314] | 4,207 → 4,149 | 0.979× [0.929, 1.068] | 3,570 |
| INSERT batch · massimo dei campioni | ms | 12,812 → 12,135 | 0.947× [0.806, 1.307] | 13,435 → 16,317 | 1.036× [0.996, 1.240] | 17,164 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 7,667 → 6,159 | 0.877× [0.775, 0.923] | 9,649 → 7,230 | 0.834× [0.600, 1.067] | 9,956 |
| INSERT batch, commit e checkpoint · P95 | ms | 11,590 → 11,228 | 0.976× [0.941, 0.977] | 11,587 → 11,783 | 0.988× [0.973, 1.086] | 11,520 |
| INSERT batch, commit e checkpoint · P99 | ms | 11,946 → 11,766 | 0.985× [0.927, 1.058] | 12,505 → 12,522 | 1.000× [0.984, 1.001] | 11,902 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 3,781 → 3,819 | 1.035× [0.970, 1.322] | 3,956 → 3,899 | 0.985× [0.932, 1.069] | 3,535 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,592 → 11,889 | 0.944× [0.804, 1.313] | 12,878 → 15,983 | 1.042× [1.009, 1.272] | 17,144 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | µs | 255,896 → 261,458 | 1.017× [1.000, 1.031] | 277,270 → 273,126 | 1.007× [0.914, 1.012] | 57,479 |
| INSERT batch, esecuzione · P95 | µs | 320,750 → 335,625 | 1.046× [0.943, 1.131] | 367,916 → 324 | 0.945× [0.748, 1.152] | 66,916 |
| INSERT batch, esecuzione · P99 | µs | 550,417 → 561,291 | 1.020× [0.987, 1.032] | 553,458 → 551,375 | 0.996× [0.967, 1.308] | 68,875 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 207,334 → 206,125 | 0.998× [0.977, 1.003] | 205,042 → 205 | 0.993× [0.993, 1.000] | 19,667 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 554,750 → 567,458 | 1.030× [1.002, 1.047] | 558,208 → 558,709 | 1.001× [0.999, 1.127] | 76,375 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 10,386 → 9,582 | 0.935× [0.854, 0.948] | 12,182 → 10,280 | 0.902× [0.674, 0.993] | 10,926 |
| UPDATE batch · P95 | ms | 15,719 → 14,620 | 0.930× [0.903, 1.028] | 15,418 → 15,978 | 1.032× [1.007, 1.036] | 11,959 |
| UPDATE batch · P99 | ms | 16,348 → 16,298 | 0.997× [0.960, 1.018] | 16,604 → 18,120 | 1.097× [0.869, 1.135] | 12,004 |
| UPDATE batch · minimo dei campioni | ms | 6,175 → 6,006 | 0.995× [0.967, 1.017] | 5,988 → 6,141 | 1.026× [0.955, 1.146] | 3,586 |
| UPDATE batch · massimo dei campioni | ms | 17,183 → 18,192 | 0.969× [0.812, 1.106] | 17,105 → 18,251 | 1.067× [0.820, 1.099] | 12,838 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 9,131 → 7,957 | 0.905× [0.779, 0.930] | 10,887 → 8,951 | 0.911× [0.636, 0.999] | 10,896 |
| UPDATE batch, commit e checkpoint · P95 | ms | 13,406 → 12,930 | 0.964× [0.918, 1.045] | 13,077 → 13,838 | 1.011× [1.006, 1.058] | 11,934 |
| UPDATE batch, commit e checkpoint · P99 | ms | 14,035 → 14,001 | 0.998× [0.927, 1.053] | 14,285 → 15,812 | 1.113× [0.847, 1.159] | 11,967 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 5,171 → 5,008 | 0.992× [0.958, 1.016] | 5,073 → 5,200 | 1.025× [0.961, 1.117] | 3,544 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 14,848 → 17,288 | 0.962× [0.804, 1.219] | 14,766 → 15,927 | 1.079× [0.763, 1.174] | 12,805 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,171 → 1,187 | 1.007× [1.004, 1.025] | 1,183 → 1,182 | 1.002× [0.967, 1.011] | 0,032 |
| UPDATE batch, esecuzione · P95 | ms | 2,334 → 2,333 | 1.000× [0.999, 1.007] | 2,337 → 2,333 | 1.004× [0.997, 1.007] | 0,039 |
| UPDATE batch, esecuzione · P99 | ms | 2,341 → 2,357 | 1.006× [1.001, 1.013] | 2,351 → 2,341 | 1.000× [0.993, 1.009] | 0,045 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 895,458 → 896,875 | 1.003× [0.999, 1.005] | 893,250 → 896,041 | 1.003× [0.991, 1.013] | 9,791 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,357 → 2,367 | 1.005× [0.993, 1.012] | 2,352 → 2,374 | 0.998× [0.995, 1.009] | 0,057 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 8,282 → 7,144 | 0.834× [0.800, 1.005] | 9,823 → 7,493 | 0.836× [0.744, 0.849] | 9,987 |
| DELETE singolo · P95 | ms | 11,788 → 11,010 | 0.963× [0.934, 0.982] | 11,920 → 10,964 | 0.918× [0.915, 1.016] | 11,119 |
| DELETE singolo · P99 | ms | 11,885 → 11,834 | 0.996× [0.942, 0.998] | 12,853 → 12,434 | 0.965× [0.921, 1.076] | 11,959 |
| DELETE singolo · minimo dei campioni | ms | 3,762 → 3,794 | 1.008× [0.780, 1.361] | 3,858 → 3,896 | 1.010× [0.992, 1.031] | 3,503 |
| DELETE singolo · massimo dei campioni | ms | 16,789 → 13,511 | 0.847× [0.805, 0.992] | 12,938 → 12,736 | 0.917× [0.912, 1.152] | 15,980 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 8,246 → 7,112 | 0.833× [0.800, 1.005] | 9,773 → 7,461 | 0.837× [0.744, 0.873] | 9,974 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,729 → 10,969 | 0.962× [0.932, 0.982] | 11,886 → 10,907 | 0.918× [0.912, 1.081] | 11,114 |
| DELETE singolo, commit e checkpoint · P99 | ms | 11,825 → 11,766 | 0.994× [0.944, 0.997] | 12,821 → 11,938 | 0.931× [0.919, 1.082] | 11,944 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 3,736 → 3,762 | 1.007× [0.778, 1.364] | 3,828 → 3,867 | 1.010× [0.991, 1.030] | 3,495 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 16,757 → 13,465 | 0.848× [0.804, 0.989] | 12,912 → 12,403 | 0.956× [0.915, 1.057] | 15,967 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | µs | 30,750 → 31,084 | 1.011× [0.984, 1.013] | 31,042 → 31,104 | 0.993× [0.934, 1.039] | 11 |
| DELETE singolo, esecuzione · P95 | µs | 60,417 → 61,125 | 1.028× [0.952, 1.047] | 61,542 → 60,542 | 0.978× [0.978, 1.005] | 13,334 |
| DELETE singolo, esecuzione · P99 | µs | 62,708 → 66,375 | 1.093× [0.863, 1.106] | 69,541 → 74,041 | 1.110× [0.982, 1.303] | 15,791 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,333 → 22,125 | 1.004× [0.991, 1.011] | 21,833 → 21,666 | 0.998× [0.961, 0.998] | 3,417 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,063 → 0,075 | 1.186× [0.978, 1.267] | 1,064 → 1,300 | 1.209× [1.064, 1.221] | 0,017 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 7,628 → 7,264 | 0.960× [0.731, 0.998] | 9,773 → 7,624 | 0.890× [0.620, 1.015] | 10,019 |
| INSERT singolo · P95 | ms | 11,605 → 11,108 | 0.963× [0.878, 1.013] | 11,621 → 11,644 | 0.994× [0.950, 1.019] | 11,062 |
| INSERT singolo · P99 | ms | 12,262 → 11,725 | 0.970× [0.868, 0.989] | 12,273 → 12,254 | 1.004× [0.949, 1.045] | 11,147 |
| INSERT singolo · minimo dei campioni | ms | 3,836 → 3,864 | 1.007× [0.782, 1.026] | 3,915 → 4,175 | 1.066× [0.954, 1.106] | 3,424 |
| INSERT singolo · massimo dei campioni | ms | 12,593 → 12,450 | 0.988× [0.882, 1.175] | 12,866 → 12,653 | 0.983× [0.645, 1.056] | 14,736 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 7,571 → 7,221 | 0.959× [0.730, 1.000] | 9,728 → 7,582 | 0.888× [0.620, 1.016] | 10,003 |
| INSERT singolo, commit e checkpoint · P95 | ms | 11,572 → 11,025 | 0.961× [0.879, 1.012] | 11,557 → 11,581 | 0.996× [0.954, 1.021] | 11,047 |
| INSERT singolo, commit e checkpoint · P99 | ms | 12,231 → 11,671 | 0.973× [0.867, 0.988] | 12,235 → 12,218 | 1.003× [0.954, 1.045] | 11,141 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 3,794 → 3,826 | 1.008× [0.780, 1.027] | 3,865 → 4,131 | 1.069× [0.954, 1.103] | 3,415 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,519 → 12,364 | 0.988× [0.882, 1.177] | 12,782 → 12,619 | 0.987× [0.641, 1.052] | 14,718 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | µs | 47,958 → 47,625 | 0.982× [0.981, 1.007] | 49,688 → 48,271 | 0.966× [0.943, 1.092] | 13,792 |
| INSERT singolo, esecuzione · P95 | µs | 86,500 → 85,291 | 0.938× [0.827, 1.028] | 90,250 → 83,125 | 0.921× [0.893, 1.037] | 18,500 |
| INSERT singolo, esecuzione · P99 | µs | 103,166 → 92,375 | 0.925× [0.740, 1.006] | 112,167 → 92,459 | 0.782× [0.778, 1.234] | 21,167 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 29,792 → 29,333 | 1.006× [0.985, 1.022] | 28,666 → 29,625 | 1.033× [1.015, 1.043] | 4,167 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 134,167 → 97,209 | 0.770× [0.608, 0.860] | 119,375 → 93,750 | 0.752× [0.656, 1.396] | 23,917 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 7,107 → 6,178 | 0.878× [0.840, 0.930] | 9,622 → 7,152 | 0.897× [0.618, 0.942] | 10,933 |
| UPDATE singolo · P95 | ms | 11,648 → 11,287 | 0.958× [0.918, 0.974] | 11,417 → 11,423 | 1.013× [0.918, 1.072] | 11,988 |
| UPDATE singolo · P99 | ms | 12,623 → 11,715 | 0.921× [0.918, 0.936] | 12,623 → 12,610 | 0.999× [0.932, 1.035] | 12,190 |
| UPDATE singolo · minimo dei campioni | ms | 3,808 → 3,895 | 1.047× [1.023, 1.308] | 3,991 → 3,948 | 0.989× [0.952, 1.041] | 3,538 |
| UPDATE singolo · massimo dei campioni | ms | 12,960 → 11,968 | 0.923× [0.919, 1.012] | 12,914 → 13,259 | 1.027× [0.927, 1.470] | 15,157 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 7,007 → 6,096 | 0.874× [0.837, 0.932] | 9,540 → 7,070 | 0.896× [0.613, 0.941] | 10,916 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 11,577 → 11,229 | 0.957× [0.924, 0.973] | 11,247 → 11,309 | 1.008× [0.918, 1.082] | 11,968 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 12,557 → 11,652 | 0.922× [0.919, 0.935] | 12,559 → 12,538 | 0.998× [0.923, 1.030] | 12,163 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 3,739 → 3,825 | 1.046× [1.023, 1.314] | 3,917 → 3,867 | 0.987× [0.954, 1.037] | 3,529 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,834 → 11,908 | 0.928× [0.912, 1.005] | 12,737 → 13,173 | 1.034× [0.925, 1.479] | 15,137 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | µs | 75,917 → 76,854 | 1.012× [1.002, 1.033] | 79 → 77,584 | 0.989× [0.915, 1.020] | 15,792 |
| UPDATE singolo, esecuzione · P95 | µs | 114,167 → 96,458 | 0.845× [0.831, 1.105] | 114,792 → 134,167 | 1.185× [0.737, 1.252] | 25,459 |
| UPDATE singolo, esecuzione · P99 | µs | 143,500 → 109,458 | 0.763× [0.651, 1.112] | 161 → 170,208 | 1.057× [0.991, 1.153] | 31,042 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 52,459 → 52,250 | 1.001× [0.992, 1.052] | 52,791 → 53,750 | 1.015× [1.009, 1.029] | 4,791 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 169,542 → 160,208 | 0.945× [0.783, 1.276] | 176 → 193,625 | 1.100× [0.951, 3.170] | 32,958 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,719 → 80,953 | 1.000× [0.994, 1.006] | 80,109 → 80,266 | 1.002× [0.995, 1.008] | 0,020 |
| File principale | MiB | 75,500 → 75,500 | 1.000× [1.000, 1.000] | 75,812 → 75,812 | 1.000× [1.000, 1.000] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,315 → 1,315 | 1.000× [1.000, 1.001] | 1,311 → 1,311 | 1.000× [1.000, 1.000] | 600,800 |
| Potenza media attribuita | W | 0,0836 → 0,0852 | 1.043× [0.973, 1.102] | 0,0783 → 0,0801 | 1.023× [0.969, 1.300] | 0,0080 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 7.783 → 7.750 | 0.993× [0.993, 1.001] | 7.747 → 7.732 | 0.999× [0.998, 1.003] | 7.794 |
| CPU di sistema | ms | 620,389 → 622,187 | 1.003× [0.973, 1.054] | 640,228 → 620,773 | 1.003× [0.907, 1.010] | 284,107 |
| CPU totale | s | 1,385 → 1,393 | 0.992× [0.975, 1.037] | 1,421 → 1,398 | 0.993× [0.907, 1.016] | 0,325 |
| CPU utente | ms | 763,718 → 765,587 | 0.983× [0.976, 1.022] | 788,366 → 776,782 | 0.985× [0.907, 1.020] | 41,388 |
| Occupazione CPU del processo | % | 24,61 → 26,10 | 1.072× [1.047, 1.074] | 22,61 → 25,25 | 1.049× [1.021, 1.157] | 5,54 |
| RSS corrente a fine telemetria | MiB | 10,172 → 10,297 | 1.012× [1.011, 1.020] | 10,359 → 10,500 | 1.015× [1.000, 1.017] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 99,250 → 99,250 | 1.000× [1.000, 1.001] | 99,410 → 99,410 | 1.000× [1.000, 1.000] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 17,394 → 18,896 | 1.055× [1.034, 1.103] | 15,943 → 17,397 | 1.057× [1.005, 1.276] | 1,996 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 475,610 → 447,410 | 0.989× [0.941, 1.000] | 461,073 → 451,391 | 0.968× [0.964, 1.019] | 46,840 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 136 → 140 | 1.029× [1.000, 1.059] | 131 → 137 | 1.046× [1.000, 1.053] | 34 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,172 → 10,297 | 1.012× [1.011, 1.020] | 10,359 → 10,500 | 1.015× [1.000, 1.017] | 7,172 |
| Intervallo wall della telemetria | s | 5,701 → 5,252 | 0.948× [0.908, 0.967] | 6,236 → 5,714 | 0.946× [0.784, 0.995] | 5,878 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 106,74 → 104,78 | 1.048× [0.909, 1.134] | 125,43 → 108,17 | 0.949× [0.772, 1.028] | 95,81 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.366,39 → 1.364,62 | 1.009× [0.807, 1.047] | 1.403,72 → 1.405,26 | 1.001× [0.882, 1.068] | 56.364,70 |
| DELETE batch · frequenza di servizio | op/s | 99,00 → 97,31 | 1.045× [0.901, 1.128] | 114,81 → 100,44 | 0.958× [0.779, 1.026] | 95,63 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 125,14 → 130,58 | 1.075× [0.812, 1.155] | 137,27 → 135,45 | 0.937× [0.860, 1.007] | 92,62 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.787,13 → 3.730,12 | 1.003× [0.922, 1.006] | 3.774,33 → 3.910,74 | 1.007× [0.963, 1.067] | 19.350,99 |
| INSERT batch · frequenza di servizio | op/s | 121,25 → 126,15 | 1.073× [0.816, 1.150] | 132,41 → 131,03 | 0.941× [0.863, 1.007] | 92,16 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 102,46 → 103,92 | 1.014× [0.957, 1.090] | 114,79 → 105,63 | 0.993× [0.891, 1.032] | 97,46 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 870,96 → 819,94 | 0.940× [0.939, 1.086] | 884,61 → 840,08 | 0.950× [0.788, 1.116] | 31.706,27 |
| UPDATE batch · frequenza di servizio | op/s | 91,55 → 92,23 | 1.022× [0.955, 1.072] | 102,81 → 93,82 | 1.007× [0.879, 1.022] | 97,14 |
| Consolidamento | ms | 0 → 0 | — | 15,008 → 18,896 | 1.121× [1.060, 1.267] | 0 |
| Commit in preparazione | ms | 18,192 → 20,971 | 1.211× [0.824, 1.555] | 19,371 → 18,939 | 1.028× [0.790, 1.034] | 6,278 |
| Caricamento in preparazione | ms | 3,708 → 3,662 | 0.977× [0.972, 1.348] | 3,682 → 4,009 | 1.089× [1.024, 1.112] | 4,852 |
| Preparazione | ms | 34,612 → 40,509 | 1.213× [0.805, 1.217] | 52,789 → 52,816 | 1.001× [0.827, 1.093] | 19,936 |
| Apertura e schema in preparazione | ms | 12,390 → 11,205 | 0.830× [0.718, 1.175] | 13,924 → 11,889 | 0.777× [0.640, 0.978] | 8,647 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 115,16 → 121,72 | 1.073× [0.869, 1.274] | 133,50 → 122,46 | 0.993× [0.849, 1.156] | 101,38 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 27.466,30 → 27.598,92 | 0.939× [0.774, 1.127] | 3.191,45 → 2.806,64 | 0.942× [0.787, 0.989] | 88.806,40 |
| DELETE singolo · frequenza di servizio | op/s | 114,67 → 121,18 | 1.073× [0.869, 1.273] | 127,77 → 116,97 | 0.991× [0.854, 1.139] | 101,24 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 122,04 → 138,91 | 1.026× [0.945, 1.217] | 132,77 → 144,04 | 1.096× [0.852, 1.099] | 96,92 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 22.283,13 → 17.513,75 | 0.780× [0.773, 1.123] | 19.286,42 → 20.720,90 | 1.074× [1.012, 1.080] | 70.964,01 |
| INSERT singolo · frequenza di servizio | op/s | 121,37 → 137,79 | 1.024× [0.944, 1.216] | 131,97 → 142,90 | 1.095× [0.853, 1.099] | 96,77 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 123,84 → 116,07 | 0.937× [0.865, 1.178] | 134,04 → 117,11 | 1.034× [0.830, 1.061] | 93,42 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 13.306,74 → 10.814,48 | 0.870× [0.790, 0.984] | 12.648,88 → 12.670,59 | 0.985× [0.983, 1.029] | 46.278,62 |
| UPDATE singolo · frequenza di servizio | op/s | 122,72 → 114,83 | 0.936× [0.865, 1.176] | 132,65 → 115,90 | 1.034× [0.831, 1.060] | 93,21 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 9,617 → 9,655 | 0.973× [0.925, 1.116] | 7,878 → 9,658 | 1.111× [0.925, 1.234] | 11,956 |
| DELETE batch · P95 | ms | 14,060 → 13,286 | 0.945× [0.906, 1.031] | 12,207 → 13,389 | 1.071× [1.007, 1.269] | 12,000 |
| DELETE batch · minimo dei campioni | ms | 5,798 → 6,428 | 1.109× [0.851, 1.612] | 6,257 → 5,989 | 0.957× [0.770, 1.368] | 3,588 |
| DELETE batch · massimo dei campioni | ms | 14,995 → 14,320 | 0.942× [0.874, 1.108] | 13,429 → 14,312 | 1.066× [0.872, 1.218] | 12,081 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 8,761 → 8,929 | 0.976× [0.933, 1.109] | 7,101 → 8,846 | 1.117× [0.930, 1.250] | 11,934 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,443 → 12,704 | 0.945× [0.885, 1.029] | 11,521 → 12,795 | 1.073× [1.014, 1.296] | 11,989 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 5,199 → 5,711 | 1.099× [0.866, 1.683] | 5,497 → 5,311 | 0.966× [0.759, 1.372] | 3,576 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 14,303 → 13,417 | 0.924× [0.873, 1.055] | 12,810 → 13,531 | 1.056× [0.869, 1.213] | 12,058 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | µs | 686,958 → 714,646 | 0.976× [0.953, 1.198] | 692,334 → 685,729 | 0.990× [0.908, 1.151] | 20,730 |
| DELETE batch, esecuzione · P95 | µs | 888,917 → 903 | 1.019× [0.919, 1.411] | 882,833 → 882,708 | 1.000× [0.919, 1.182] | 27,959 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 583,708 → 581,667 | 0.992× [0.976, 1.007] | 583,417 → 587,958 | 1.008× [0.966, 1.013] | 7,375 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,101 → 0,941 | 1.061× [0.762, 1.377] | 0,888 → 0,902 | 1.001× [0.992, 1.250] | 0,029 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 7,328 → 7,763 | 0.978× [0.817, 1.142] | 7,041 → 7,317 | 1.010× [1.004, 1.150] | 11,940 |
| INSERT batch · P95 | ms | 12,130 → 11,329 | 0.934× [0.914, 1.276] | 11,073 → 11,252 | 1.011× [0.959, 1.094] | 12,830 |
| INSERT batch · minimo dei campioni | ms | 4,291 → 4,252 | 0.983× [0.967, 1.781] | 4,238 → 4,156 | 0.981× [0.894, 1.327] | 3,616 |
| INSERT batch · massimo dei campioni | ms | 12,530 → 13,228 | 1.056× [0.926, 1.315] | 12,235 → 12,101 | 0.997× [0.917, 1.010] | 19,902 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 7,045 → 7,462 | 0.976× [0.812, 1.128] | 6,767 → 7,068 | 1.009× [1.007, 1.157] | 11,882 |
| INSERT batch, commit e checkpoint · P95 | ms | 11,900 → 11,114 | 0.934× [0.912, 1.275] | 10,782 → 11,034 | 1.016× [0.961, 1.097] | 12,747 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 4,033 → 3,996 | 0.980× [0.971, 1.826] | 3,962 → 3,929 | 0.992× [0.903, 1.337] | 3,579 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,301 → 12,912 | 1.054× [0.928, 1.313] | 12,003 → 11,846 | 0.993× [0.918, 1.011] | 19,809 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | µs | 248,521 → 272,625 | 1.016× [0.973, 1.155] | 269,312 → 250,084 | 0.941× [0.884, 1.004] | 57,874 |
| INSERT batch, esecuzione · P95 | µs | 300,541 → 317 | 1.055× [0.935, 1.373] | 297,333 → 289,334 | 0.975× [0.967, 1.027] | 80,333 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 208,125 → 210,750 | 1.016× [0.994, 1.028] | 210,083 → 217 | 1.032× [0.999, 1.033] | 21,958 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 339,125 → 317,042 | 0.868× [0.731, 1.049] | 304,541 → 296,667 | 0.979× [0.974, 1.034] | 89,083 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 10,288 → 10,130 | 0.985× [0.821, 1.066] | 9,319 → 9,681 | 1.032× [0.990, 1.039] | 11,063 |
| UPDATE batch · P95 | ms | 14,988 → 15,162 | 1.040× [0.957, 1.057] | 14,269 → 14,224 | 0.997× [0.903, 1.198] | 12,627 |
| UPDATE batch · minimo dei campioni | ms | 6,939 → 6,525 | 0.972× [0.940, 1.202] | 6,207 → 6,245 | 1.006× [0.950, 1.060] | 3,567 |
| UPDATE batch · massimo dei campioni | ms | 15,539 → 16,183 | 1.026× [0.940, 1.089] | 14,414 → 16,719 | 1.181× [0.915, 1.231] | 16,559 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 9,071 → 8,913 | 1.000× [0.784, 1.054] | 8,251 → 8,650 | 1.042× [1.006, 1.048] | 11,022 |
| UPDATE batch, commit e checkpoint · P95 | ms | 13,398 → 13,447 | 0.979× [0.969, 1.063] | 13,223 → 12,800 | 0.951× [0.907, 1.157] | 12,589 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 5,598 → 5,484 | 0.980× [0.963, 1.230] | 5,153 → 5,242 | 1.017× [0.948, 1.050] | 3,547 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 13,832 → 13,939 | 1.008× [0.937, 1.013] | 13,510 → 14,403 | 1.087× [0.922, 1.137] | 16,540 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 1,056 → 1,156 | 1.054× [0.988, 1.166] | 1,069 → 1,074 | 1.005× [0.883, 1.210] | 0,032 |
| UPDATE batch, esecuzione · P95 | ms | 1,505 → 2,327 | 1.036× [0.980, 1.547] | 1,377 → 1,645 | 1.195× [0.913, 1.686] | 0,056 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 903,625 → 903,291 | 1.000× [0.932, 1.004] | 902,500 → 920,750 | 1.020× [0.979, 1.093] | 11,750 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,301 → 2,330 | 1.015× [1.012, 1.043] | 1,514 → 2,315 | 1.409× [0.880, 1.557] | 0,056 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 8,794 → 8,298 | 0.944× [0.603, 1.071] | 7,218 → 7,390 | 0.977× [0.875, 1.081] | 11,938 |
| DELETE singolo · P95 | ms | 11,860 → 11,288 | 0.952× [0.908, 1.242] | 11,832 → 11,958 | 0.925× [0.683, 1.086] | 12,954 |
| DELETE singolo · minimo dei campioni | ms | 5,103 → 4,375 | 0.957× [0.808, 1.293] | 4,150 → 4,014 | 0.962× [0.948, 1.048] | 3,496 |
| DELETE singolo · massimo dei campioni | ms | 12,672 → 12,411 | 0.963× [0.864, 1.241] | 20,803 → 22,902 | 1.067× [0.862, 1.149] | 13,033 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 8,763 → 8,262 | 0.943× [0.602, 1.071] | 7,189 → 7,353 | 0.977× [0.872, 1.082] | 11,928 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,827 → 11,228 | 0.949× [0.908, 1.244] | 11,764 → 11,935 | 0.928× [0.715, 1.090] | 12,940 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 5,076 → 4,341 | 0.958× [0.806, 1.296] | 4,114 → 3,987 | 0.959× [0.950, 1.049] | 3,489 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 12,606 → 12,338 | 0.960× [0.864, 1.238] | 14,790 → 16,568 | 0.949× [0.768, 1.198] | 13,013 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | µs | 30,021 → 30,938 | 1.012× [0.939, 1.826] | 33,708 → 32,104 | 0.908× [0.831, 1.065] | 11,666 |
| DELETE singolo, esecuzione · P95 | µs | 59,041 → 60,292 | 1.076× [0.671, 1.406] | 67,875 → 55,042 | 0.811× [0.623, 0.880] | 16,667 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,667 → 22,959 | 1.032× [0.951, 1.059] | 22,084 → 23,166 | 1.006× [0.835, 1.183] | 4,041 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,071 → 0,065 | 0.892× [0.824, 1.169] | 5,568 → 6,565 | 1.092× [1.022, 1.297] | 0,022 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 7,717 → 6,675 | 0.922× [0.689, 1.062] | 6,996 → 6,733 | 0.832× [0.799, 1.164] | 11,946 |
| INSERT singolo · P95 | ms | 12,048 → 11,233 | 0.999× [0.913, 1.002] | 11,521 → 11,812 | 0.984× [0.968, 1.031] | 12,010 |
| INSERT singolo · minimo dei campioni | ms | 4,250 → 4,037 | 0.950× [0.756, 1.821] | 4,210 → 4,026 | 1.039× [0.925, 1.332] | 3,591 |
| INSERT singolo · massimo dei campioni | ms | 12,158 → 12,273 | 1.054× [1.004, 1.075] | 12,231 → 12,152 | 0.992× [0.775, 1.095] | 12,058 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 7,669 → 6,630 | 0.920× [0.688, 1.062] | 6,953 → 6,654 | 0.829× [0.798, 1.166] | 11,922 |
| INSERT singolo, commit e checkpoint · P95 | ms | 11,972 → 11,200 | 1.000× [0.916, 1.002] | 11,435 → 11,768 | 0.984× [0.967, 1.035] | 12,004 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 4,197 → 3,998 | 0.953× [0.754, 1.827] | 4,152 → 3,987 | 1.039× [0.929, 1.332] | 3,580 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,108 → 12,234 | 1.053× [1.003, 1.075] | 12,167 → 12,110 | 0.994× [0.774, 1.095] | 12,051 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | µs | 44,708 → 52,375 | 1.180× [0.904, 1.281] | 52,896 → 46,938 | 0.931× [0.887, 0.960] | 13,334 |
| INSERT singolo, esecuzione · P95 | µs | 62,292 → 81,041 | 1.355× [0.862, 1.536] | 75,791 → 52,625 | 1.020× [0.689, 1.040] | 24,458 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 29,833 → 30,666 | 0.963× [0.941, 1.134] | 30,541 → 32,500 | 1.064× [0.847, 1.216] | 5,500 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 78,667 → 103,083 | 1.310× [1.038, 2.350] | 84,875 → 89,542 | 1.055× [0.672, 1.244] | 24,708 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 7,492 → 8,253 | 1.102× [0.830, 1.180] | 7,431 → 8,684 | 0.994× [0.887, 1.169] | 11,948 |
| UPDATE singolo · P95 | ms | 12,119 → 11,942 | 1.020× [0.948, 1.092] | 11,980 → 12,221 | 1.020× [0.962, 1.116] | 12,134 |
| UPDATE singolo · minimo dei campioni | ms | 5,328 → 5,564 | 1.002× [0.794, 1.366] | 4,506 → 4,027 | 0.917× [0.814, 1.008] | 3,627 |
| UPDATE singolo · massimo dei campioni | ms | 12,464 → 12,263 | 0.979× [0.961, 1.075] | 12,345 → 12,464 | 1.010× [0.990, 1.422] | 13,990 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 7,415 → 8,092 | 1.091× [0.829, 1.177] | 7,338 → 8,601 | 0.995× [0.886, 1.172] | 11,927 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,039 → 11,776 | 1.022× [0.946, 1.089] | 11,845 → 12,148 | 1.021× [0.968, 1.116] | 12,081 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 5,270 → 5,473 | 1.000× [0.790, 1.368] | 4,452 → 3,961 | 0.912× [0.815, 1.009] | 3,612 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,404 → 12,200 | 0.981× [0.952, 1.076] | 12,274 → 12,407 | 1.011× [0.989, 1.425] | 13,973 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | µs | 72,792 → 84,084 | 1.100× [1.042, 1.155] | 76,708 → 76,416 | 0.958× [0.947, 0.996] | 19,480 |
| UPDATE singolo, esecuzione · P95 | µs | 91,958 → 125,125 | 1.395× [0.886, 1.396] | 112,916 → 97,709 | 0.932× [0.859, 1.110] | 44,750 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 55,417 → 53,625 | 0.991× [0.935, 1.130] | 56 → 57,083 | 1.019× [0.822, 1.125] | 7,708 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 111,875 → 164,875 | 1.469× [1.359, 2.028] | 142,375 → 171,333 | 1.227× [1.086, 1.235] | 51,916 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 16,375 → 16,250 | 0.986× [0.962, 0.993] | 18,125 → 18,375 | 1.014× [0.980, 1.055] | 0,133 |
| File principale | MiB | 16,016 → 16,016 | 1.000× [1.000, 1.000] | 17,750 → 17,750 | 1.000× [1.000, 1.000] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,241 → 1,241 | 1.000× [1.000, 1.000] | 1,239 → 1,239 | 1.000× [1.000, 1.000] | 26,088 |
| Potenza media attribuita | W | 0,1362 → 0,1234 | 1.087× [0.669, 1.154] | 0,1384 → 0,1374 | 0.993× [0.625, 1.215] | 0,0094 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.568 → 1.544 | 0.983× [0.979, 1.008] | 1.558 → 1.568 | 0.996× [0.983, 1.012] | 1.546 |
| CPU di sistema | ms | 102,209 → 119,209 | 1.109× [0.933, 1.239] | 111,286 → 109,515 | 0.954× [0.917, 1.081] | 60,408 |
| CPU totale | ms | 341,071 → 362,824 | 1.001× [0.974, 1.188] | 364,265 → 362,679 | 0.991× [0.922, 1.174] | 71,076 |
| CPU utente | ms | 239,238 → 243,615 | 0.991× [0.956, 1.167] | 241,621 → 244,233 | 1.011× [0.924, 1.217] | 12,550 |
| Occupazione CPU del processo | % | 27,96 → 29,66 | 1.061× [1.021, 1.112] | 28,87 → 29,91 | 0.980× [0.936, 1.041] | 5,96 |
| RSS corrente a fine telemetria | MiB | 12,234 → 12,422 | 1.013× [0.997, 1.030] | 12,625 → 12,766 | 1.014× [1.009, 1.015] | 8,703 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 19,875 → 19,875 | 1.000× [1.000, 1.000] | 21,984 → 21,984 | 1.000× [1.000, 1.000] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 15,788 → 16,095 | 1.019× [0.893, 1.142] | 19,286 → 18,212 | 1.016× [0.835, 1.050] | 2,757 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 169,960 → 152,374 | 1.011× [0.750, 1.067] | 175,379 → 165,889 | 0.946× [0.749, 1.197] | 12,537 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 187 → 195 | 1.057× [0.989, 1.096] | 190 → 196 | 1.046× [1.032, 1.072] | 126 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 12,234 → 12,422 | 1.013× [0.997, 1.030] | 12,625 → 12,766 | 1.014× [1.009, 1.015] | 8,703 |
| Intervallo wall della telemetria | s | 1,259 → 1,235 | 0.981× [0.876, 1.120] | 1,140 → 1,207 | 0.985× [0.953, 1.198] | 1,257 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 73,99 → 74,77 | 1.021× [0.976, 1.171] | 69,02 → 73,39 | 1.044× [0.985, 1.149] | 83,68 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.631,21 → 1.622,75 | 1.002× [0.986, 1.004] | 1.638,67 → 1.638,56 | 1.000× [0.986, 1.007] | 97.169,14 |
| DELETE batch · frequenza di servizio | op/s | 70,75 → 71,47 | 1.021× [0.977, 1.163] | 66,23 → 70,20 | 1.042× [0.986, 1.142] | 83,61 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 79,60 → 79,02 | 0.996× [0.990, 1.007] | 79,26 → 79,25 | 0.996× [0.996, 1.001] | 84,44 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 4.407,98 → 4.336,31 | 0.980× [0.969, 1.010] | 4.287,50 → 4.470,11 | 1.043× [1.021, 1.049] | 32.461,56 |
| INSERT batch · frequenza di servizio | op/s | 78,17 → 77,60 | 0.996× [0.991, 1.006] | 77,83 → 77,87 | 0.996× [0.996, 1.001] | 84,22 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 73,88 → 72,27 | 0.969× [0.968, 0.995] | 71,46 → 69,14 | 0.965× [0.948, 1.019] | 83,96 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.083,10 → 1.085,48 | 1.001× [0.995, 1.012] | 1.073,97 → 1.065,96 | 0.987× [0.987, 0.999] | 28.157,91 |
| UPDATE batch · frequenza di servizio | op/s | 69,16 → 67,76 | 0.971× [0.970, 0.996] | 67,00 → 64,92 | 0.967× [0.951, 1.016] | 83,68 |
| Consolidamento | ms | 0 → 0 | — | 97,030 → 93,614 | 0.955× [0.937, 1.001] | 0 |
| Commit in preparazione | ms | 79,634 → 85,566 | 1.043× [1.002, 1.261] | 82,726 → 81,584 | 0.978× [0.977, 1.016] | 14,379 |
| Caricamento in preparazione | ms | 21,878 → 21,301 | 0.962× [0.955, 1.026] | 21,777 → 21,327 | 0.985× [0.972, 0.989] | 48,534 |
| Preparazione | ms | 117,112 → 120,919 | 1.020× [0.991, 1.199] | 216,549 → 211,511 | 0.971× [0.960, 1.004] | 72,995 |
| Apertura e schema in preparazione | ms | 14,765 → 15,105 | 0.985× [0.980, 1.106] | 14,375 → 14,820 | 0.986× [0.974, 1.045] | 10,200 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 79,68 → 79,62 | 0.999× [0.970, 1.005] | 31,11 → 29,62 | 0.941× [0.802, 0.995] | 83,25 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 40.110,71 → 38.400 | 0.932× [0.861, 1.192] | 64,36 → 66,95 | 1.042× [1.021, 1.061] | 107.142,86 |
| DELETE singolo · frequenza di servizio | op/s | 79,52 → 79,44 | 0.999× [0.970, 1.005] | 20,96 → 20,51 | 0.965× [0.870, 1.010] | 83,17 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 80,40 → 80,13 | 0.997× [0.983, 1.010] | 78,75 → 79,75 | 1.013× [0.965, 1.046] | 83,92 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 25.677,68 → 26.058,86 | 1.030× [0.988, 1.064] | 24.708,64 → 23.308,57 | 0.944× [0.855, 1.026] | 165.910,85 |
| INSERT singolo · frequenza di servizio | op/s | 80,15 → 79,88 | 0.997× [0.984, 1.010] | 78,50 → 79,50 | 1.013× [0.965, 1.045] | 83,88 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 73,31 → 73,18 | 0.984× [0.983, 1.078] | 72,86 → 71,44 | 0.992× [0.954, 0.999] | 81,67 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 10.851,56 → 10.534,00 | 0.945× [0.856, 1.008] | 9.229,55 → 9.735,01 | 1.031× [1.008, 1.124] | 96.382,45 |
| UPDATE singolo · frequenza di servizio | op/s | 72,81 → 72,69 | 0.984× [0.983, 1.077] | 72,30 → 70,94 | 0.992× [0.955, 1.000] | 81,61 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 13,955 → 13,835 | 0.991× [0.982, 1.002] | 13,990 → 13,984 | 0.994× [0.992, 1.000] | 11,953 |
| DELETE batch · minimo dei campioni | ms | 13,882 → 13,770 | 0.990× [0.984, 1.009] | 13,946 → 13,952 | 0.992× [0.951, 1.006] | 11,932 |
| DELETE batch · massimo dei campioni | ms | 14,543 → 14,545 | 0.959× [0.695, 1.059] | 15,826 → 14,797 | 0.937× [0.707, 1.058] | 11,997 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 13,345 → 13,213 | 0.990× [0.981, 1.002] | 13,382 → 13,376 | 0.994× [0.992, 1.000] | 11,937 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 13,272 → 13,159 | 0.991× [0.982, 1.010] | 13,330 → 13,327 | 0.992× [0.949, 1.005] | 11,923 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 13,927 → 13,918 | 0.957× [0.685, 1.061] | 15,218 → 14,175 | 0.935× [0.697, 1.060] | 11,989 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | µs | 613,667 → 615,417 | 0.999× [0.997, 1.017] | 608,917 → 610,625 | 1.003× [0.993, 1.023] | 8,542 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 609,833 → 608,792 | 1.002× [0.992, 1.006] | 607,500 → 607,667 | 1.001× [0.995, 1.002] | 7,708 |
| DELETE batch, esecuzione · massimo dei campioni | µs | 614,834 → 622,250 | 1.006× [0.987, 1.019] | 613,917 → 614,458 | 0.995× [0.989, 1.019] | 14,333 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 12,783 → 12,894 | 1.008× [1.000, 1.010] | 12,913 → 12,864 | 0.998× [0.987, 1.000] | 11,992 |
| INSERT batch · minimo dei campioni | ms | 12,669 → 12,843 | 1.007× [0.985, 1.028] | 12,630 → 12,758 | 1.018× [1.002, 1.018] | 11,859 |
| INSERT batch · massimo dei campioni | ms | 12,938 → 12,922 | 0.996× [0.990, 0.999] | 12,983 → 12,916 | 0.995× [0.995, 1.006] | 12,001 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 12,561 → 12,668 | 1.009× [0.999, 1.010] | 12,677 → 12,636 | 0.999× [0.989, 1.000] | 11,969 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 12,440 → 12,623 | 1.007× [0.985, 1.029] | 12,402 → 12,536 | 1.018× [1.003, 1.019] | 11,816 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,710 → 12,674 | 0.995× [0.990, 0.997] | 12,759 → 12,695 | 0.996× [0.995, 1.007] | 11,971 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | µs | 226,208 → 227,166 | 1.011× [0.990, 1.012] | 232,583 → 222,125 | 0.977× [0.955, 0.983] | 28,250 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 218,709 → 220,209 | 1.007× [0.985, 1.051] | 227 → 221 | 0.974× [0.964, 0.982] | 22,250 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 233,583 → 236,917 | 1.036× [0.974, 1.063] | 236,875 → 227 | 0.958× [0.913, 0.975] | 42,292 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 14,416 → 14,654 | 1.023× [0.998, 1.026] | 14,440 → 15,167 | 1.055× [1.018, 1.108] | 11,978 |
| UPDATE batch · minimo dei campioni | ms | 14,218 → 14,571 | 1.027× [1.005, 1.037] | 14,263 → 14,227 | 0.995× [0.974, 1.053] | 11,863 |
| UPDATE batch · massimo dei campioni | ms | 14,733 → 15,050 | 1.030× [1.009, 1.041] | 16,060 → 16,017 | 0.999× [0.961, 1.052] | 12,167 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 13,476 → 13,730 | 1.024× [0.999, 1.028] | 13,527 → 14,239 | 1.058× [1.019, 1.112] | 11,933 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 13,280 → 13,639 | 1.028× [1.006, 1.040] | 13,345 → 13,300 | 0.994× [0.971, 1.057] | 11,800 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 13,802 → 14,140 | 1.031× [1.009, 1.044] | 15,097 → 15,083 | 1.000× [0.958, 1.057] | 12,155 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | µs | 921,208 → 921,292 | 1.001× [0.978, 1.002] | 924,250 → 934,208 | 1.008× [1.004, 1.019] | 37,750 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 918,167 → 916,583 | 0.998× [0.988, 1.003] | 913,250 → 926,209 | 1.017× [1.007, 1.018] | 12,083 |
| UPDATE batch, esecuzione · massimo dei campioni | µs | 931 → 931 | 1.008× [0.983, 1.016] | 951,875 → 951,375 | 1.002× [0.992, 1.015] | 57,834 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 12,822 → 12,875 | 1.004× [0.995, 1.013] | 12,837 → 12,902 | 1.004× [1.003, 1.005] | 12,010 |
| DELETE singolo · minimo dei campioni | ms | 11,970 → 11,935 | 0.997× [0.993, 1.000] | 12,120 → 11,978 | 1.002× [0.983, 1.007] | 11,978 |
| DELETE singolo · massimo dei campioni | ms | 12,934 → 12,955 | 1.002× [0.997, 1.076] | 117,342 → 121,467 | 1.045× [0.988, 1.178] | 12,083 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 12,800 → 12,834 | 1.003× [0.995, 1.013] | 12,814 → 12,870 | 1.004× [1.003, 1.004] | 11,996 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 11,946 → 11,912 | 0.997× [0.992, 1.000] | 12,095 → 11,956 | 1.002× [0.982, 1.007] | 11,973 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 12,904 → 12,932 | 1.002× [0.997, 1.078] | 70,680 → 76,540 | 1.087× [1.006, 1.322] | 12,076 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | µs | 23,750 → 25,875 | 1.031× [1.002, 1.116] | 24,542 → 26,708 | 1.132× [0.900, 1.253] | 5,709 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 23,042 → 22,667 | 1.017× [0.964, 1.021] | 23,083 → 22,625 | 1.013× [0.964, 1.143] | 4,375 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,030 → 0,028 | 1.081× [0.664, 1.368] | 46,563 → 44,760 | 0.959× [0.942, 0.980] | 0,018 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 12,420 → 12,442 | 0.982× [0.978, 1.020] | 12,931 → 12,854 | 0.994× [0.942, 1.018] | 11,939 |
| INSERT singolo · minimo dei campioni | ms | 11,968 → 12,100 | 1.011× [1.004, 1.043] | 12,258 → 11,958 | 0.974× [0.929, 1.073] | 11,863 |
| INSERT singolo · massimo dei campioni | ms | 12,785 → 12,750 | 0.989× [0.988, 1.018] | 13,026 → 13,056 | 0.999× [0.994, 1.020] | 12,014 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 12,374 → 12,391 | 0.981× [0.980, 1.020] | 12,898 → 12,804 | 0.993× [0.940, 1.018] | 11,933 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 11,936 → 12,068 | 1.011× [1.003, 1.043] | 12,207 → 11,918 | 0.975× [0.929, 1.073] | 11,857 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,740 → 12,715 | 0.989× [0.987, 1.019] | 12,990 → 13,000 | 0.999× [0.994, 1.020] | 12,008 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | µs | 36,209 → 35,875 | 0.969× [0.881, 1.066] | 38,416 → 39,792 | 1.020× [0.947, 1.331] | 5,750 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 31,750 → 31,416 | 0.992× [0.979, 1.001] | 32,917 → 33,250 | 1.034× [0.967, 1.156] | 5,208 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 46,333 → 46,875 | 0.902× [0.876, 1.146] | 50,333 → 51,625 | 1.052× [0.999, 1.106] | 6,833 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 12,469 → 12,695 | 1.010× [0.880, 1.050] | 12,605 → 12,821 | 1.029× [0.936, 1.043] | 12,012 |
| UPDATE singolo · minimo dei campioni | ms | 12,377 → 12,354 | 1.004× [0.975, 1.010] | 12,251 → 12,145 | 0.991× [0.964, 0.991] | 11,929 |
| UPDATE singolo · massimo dei campioni | ms | 16,357 → 16,422 | 0.999× [0.936, 1.027] | 16,388 → 17,682 | 1.080× [0.994, 1.102] | 12,831 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 12,408 → 12,634 | 1.010× [0.879, 1.051] | 12,550 → 12,746 | 1.028× [0.936, 1.043] | 12,004 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 12,322 → 12,297 | 1.003× [0.976, 1.011] | 12,186 → 12,079 | 0.991× [0.965, 0.992] | 11,914 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 16,194 → 16,257 | 0.998× [0.933, 1.028] | 16,187 → 17,507 | 1.082× [0.994, 1.104] | 12,818 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | µs | 62,167 → 60,125 | 0.970× [0.967, 0.990] | 67,084 → 68,708 | 0.967× [0.878, 1.074] | 8,584 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 57,250 → 56,917 | 0.996× [0.961, 1.020] | 59,834 → 60,958 | 0.943× [0.896, 1.181] | 8,083 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 161 → 163,250 | 1.097× [1.013, 1.358] | 198,291 → 174 | 0.878× [0.877, 1.034] | 14,083 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,047 → 10,047 | 1.000× [1.000, 1.000] | 26,094 → 26,094 | 1.000× [1.000, 1.000] | 1,195 |
| File principale | MiB | 10,047 → 10,047 | 1.000× [1.000, 1.000] | 26,094 → 26,094 | 1.000× [1.000, 1.000] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,323 → 0,323 | 1.000× [1.000, 1.000] | 1,177 → 1,177 | 1.000× [1.000, 1.000] | 0,399 |
| Potenza media attribuita | W | 0,6296 → 0,6324 | 1.007× [0.990, 1.011] | 0,7056 → 0,6985 | 0.988× [0.966, 1.002] | 0,0373 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 235 → 235 | 1.000× [0.992, 1.038] | 263 → 270 | 1.027× [1.011, 1.030] | 225 |
| CPU di sistema | ms | 20,387 → 20,377 | 1.000× [0.945, 1.068] | 37,733 → 36,330 | 0.970× [0.911, 0.999] | 7,527 |
| CPU totale | ms | 176,213 → 178,130 | 1.011× [0.987, 1.026] | 257,496 → 256,476 | 0.996× [0.979, 1.005] | 28,705 |
| CPU utente | ms | 155,826 → 157,753 | 1.012× [0.993, 1.020] | 219,257 → 218,706 | 0.996× [0.991, 1.010] | 21,178 |
| Occupazione CPU del processo | % | 44,33 → 44,75 | 1.009× [0.989, 1.027] | 50,65 → 49,85 | 0.984× [0.945, 1.002] | 12,11 |
| RSS corrente a fine telemetria | MiB | 25,922 → 26,016 | 1.004× [0.999, 1.007] | 26,219 → 26,234 | 1.002× [0.997, 1.006] | 23,641 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,250 → 3,250 | 1.000× [1.000, 1.000] | 30,703 → 30,703 | 1.000× [1.000, 1.000] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 8,176 → 8,165 | 1.001× [0.999, 1.001] | 60,315 → 60,136 | 0.997× [0.949, 1.005] | 1,987 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 251,408 → 253,000 | 1.006× [0.988, 1.012] | 357,781 → 358,986 | 1.005× [0.983, 1.019] | 8,531 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 804 → 813 | 1.011× [0.990, 1.019] | 802 → 806 | 1.011× [0.996, 1.012] | 992 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,922 → 26,016 | 1.004× [0.999, 1.007] | 26,219 → 26,234 | 1.002× [0.997, 1.006] | 23,641 |
| Intervallo wall della telemetria | ms | 397,483 → 398,040 | 0.999× [0.999, 1.001] | 509,048 → 510,559 | 1.003× [0.995, 1.054] | 239,787 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 7,689 |
| Preparazione e interruzione del processo figlio | ms | 35,658 → 35,227 | 1.002× [0.988, 1.016] | 45,235 → 46,564 | 1.029× [1.001, 1.044] | 27,604 |
| Riapertura | ms | 16,244 → 16,364 | 1.005× [0.994, 1.008] | 16,413 → 16,426 | 1.001× [0.868, 1.003] | 0,578 |
| Preparazione | ms | 35,658 → 35,227 | 1.002× [0.988, 1.016] | 45,235 → 46,564 | 1.029× [1.001, 1.044] | 27,604 |
| Verifica dei risultati | µs | 317,334 → 319,125 | 1.111× [0.820, 1.157] | 337,292 → 383,292 | 1.129× [0.989, 1.157] | 178,125 |
| Durata totale del recupero nel processo padre | ms | 16,585 → 16,671 | 1.008× [0.990, 1.010] | 16,769 → 16,843 | 1.004× [0.870, 1.006] | 8,693 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 608 → 608 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 608 → 608 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 608 → 608 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 7 → 6,984 | 0.998× [0.993, 0.998] | 7,219 → 7,172 | 0.996× [0.989, 0.998] | 6,750 |
| WAL prima della riapertura | KiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,391 → 0,391 | 1.000× [1.000, 1.000] | 0,237 → 0,237 | 1.000× [1.000, 1.000] | 3,200 |
| Potenza media attribuita | W | 0,0264 → 0,0265 | 0.988× [0.987, 1.048] | 0,0267 → 0,0271 | 1.023× [0.980, 1.165] | 0,1138 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [1.000, 1.000] | 15 → 16 | 1.067× [1.067, 1.133] | 11 |
| CPU di sistema | µs | 559 → 575 | 1.064× [0.928, 1.065] | 555 → 610 | 1.100× [1.025, 1.128] | 748 |
| CPU totale | ms | 0,864 → 0,901 | 1.043× [0.896, 1.079] | 0,905 → 1,006 | 1.101× [1.010, 1.118] | 1,073 |
| CPU utente | µs | 306 → 307 | 1.003× [0.843, 1.105] | 356 → 392 | 1.101× [0.986, 1.103] | 324 |
| Occupazione CPU del processo | % | 5,21 → 5,38 | 1.033× [0.905, 1.071] | 5,37 → 5,97 | 1.113× [1.094, 1.161] | 12,32 |
| RSS corrente a fine telemetria | MiB | 7 → 6,984 | 0.998× [0.993, 0.998] | 7,219 → 7,172 | 0.996× [0.989, 0.998] | 6,734 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,797 |
| Byte scritti attribuiti dal sistema | KiB | 144 → 144 | 1.000× [1.000, 1.000] | 144 → 144 | 1.000× [1.000, 1.000] | 64 |
| Velocità di scrittura attribuita | MiB/s | 8,479 → 8,435 | 0.992× [0.990, 1.010] | 8,386 → 8,349 | 0.996× [0.994, 1.149] | 7,190 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 440,293 → 442,292 | 0.997× [0.995, 1.038] | 448,925 → 455,172 | 1.014× [0.986, 1.028] | 988,955 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 98 → 99 | 1.010× [0.990, 1.010] | 112 → 111 | 1.000× [0.982, 1.009] | 86 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 7 → 6,984 | 0.998× [0.993, 0.998] | 7,219 → 7,172 | 0.996× [0.989, 0.998] | 6,750 |
| Intervallo wall della telemetria | ms | 16,585 → 16,671 | 1.008× [0.990, 1.010] | 16,769 → 16,843 | 1.004× [0.870, 1.006] | 8,693 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,309 |
| Preparazione e interruzione del processo figlio | ms | 44,792 → 44,411 | 0.988× [0.979, 1.032] | 63,429 → 63,815 | 1.022× [0.997, 1.050] | 34,033 |
| Riapertura | ms | 16,589 → 16,849 | 1.016× [1.013, 1.085] | 15,830 → 16,767 | 1.055× [1.051, 1.066] | 0,572 |
| Preparazione | ms | 44,792 → 44,411 | 0.988× [0.979, 1.032] | 63,429 → 63,815 | 1.022× [0.997, 1.050] | 34,033 |
| Verifica dei risultati | ms | 1,661 → 1,666 | 0.992× [0.945, 1.222] | 1,958 → 2 | 1.022× [1.018, 1.031] | 1,576 |
| Durata totale del recupero nel processo padre | ms | 18,291 → 18,535 | 1.013× [1.006, 1.098] | 17,808 → 18,753 | 1.052× [1.049, 1.061] | 10,698 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,016 → 2,016 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,016 → 2,016 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,016 → 2,016 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,391 → 8,359 | 0.994× [0.994, 0.996] | 8,594 → 8,578 | 0.998× [0.993, 1.000] | 8,219 |
| WAL prima della riapertura | KiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,136 → 0,136 | 1.000× [1.000, 1.000] | 0,070 → 0,070 | 1.000× [1.000, 1.000] | 0,516 |
| Potenza media attribuita | W | 0,0247 → 0,0239 | 0.980× [0.910, 0.989] | 0,0251 → 0,0237 | 0.945× [0.939, 0.946] | 0,2710 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 15 → 15 | 1.000× [1.000, 1.067] | 16 → 15 | 0.938× [0.938, 1.062] | 11 |
| CPU di sistema | µs | 770 → 699 | 0.900× [0.874, 1.189] | 859 → 838 | 1.020× [0.974, 1.091] | 927 |
| CPU totale | ms | 2,251 → 2,221 | 0.986× [0.955, 1.151] | 2,543 → 2,582 | 1.015× [1.012, 1.027] | 2,464 |
| CPU utente | ms | 1,475 → 1,522 | 1.032× [0.997, 1.133] | 1,720 → 1,730 | 1.013× [0.999, 1.031] | 1,537 |
| Occupazione CPU del processo | % | 12,31 → 11,98 | 0.973× [0.949, 1.049] | 14,28 → 13,79 | 0.966× [0.954, 0.979] | 22,99 |
| RSS corrente a fine telemetria | MiB | 8,391 → 8,359 | 0.994× [0.994, 0.996] | 8,594 → 8,578 | 0.998× [0.993, 1.000] | 8,188 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,461 |
| Byte scritti attribuiti dal sistema | KiB | 144 → 144 | 1.000× [1.000, 1.000] | 144 → 144 | 1.000× [1.000, 1.000] | 64 |
| Velocità di scrittura attribuita | MiB/s | 7,688 → 7,587 | 0.987× [0.911, 0.994] | 7,897 → 7,499 | 0.951× [0.943, 0.953] | 5,842 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0,447 → 0,445 | 0.998× [0.986, 1.002] | 0,447 → 0,444 | 0.993× [0.993, 0.996] | 2,907 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 187 → 187 | 1.000× [0.995, 1.000] | 200 → 201 | 1.005× [0.990, 1.005] | 178 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,391 → 8,359 | 0.994× [0.994, 0.996] | 8,594 → 8,578 | 0.998× [0.993, 1.000] | 8,219 |
| Intervallo wall della telemetria | ms | 18,291 → 18,535 | 1.013× [1.006, 1.098] | 17,808 → 18,753 | 1.052× [1.049, 1.061] | 10,698 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 13,992 → 15,986 | 1.133× [0.999, 1.220] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.117,84 → 9.134,67 | 0.997× [0.994, 1.007] | 6.621,51 → 6.516,51 | 0.988× [0.983, 0.992] | 8.769,53 |
| JOIN e aggregazione · frequenza di servizio | op/s | 7.425,39 → 5.680,94 | 0.769× [0.751, 0.783] | 5.788,50 → 5.836,29 | 1.009× [0.996, 1.014] | 5.219,09 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.933,50 → 4.922,06 | 0.996× [0.987, 1.015] | 4.147,66 → 4.131,24 | 0.994× [0.992, 1.008] | 4.452,27 |
| Commit in preparazione | ms | 18,496 → 19,424 | 1.060× [0.942, 1.062] | 19,419 → 19,335 | 1.002× [0.996, 1.053] | 8,552 |
| Caricamento in preparazione | ms | 1,530 → 1,529 | 1.000× [0.949, 1.025] | 1,530 → 1,519 | 1.037× [0.992, 1.041] | 0,547 |
| Preparazione | ms | 42,963 → 44,191 | 1.067× [0.987, 1.303] | 57,561 → 61,617 | 1.073× [0.940, 1.081] | 26,712 |
| Apertura e schema in preparazione | ms | 21,993 → 23,061 | 1.077× [1.024, 1.514] | 22,616 → 23,665 | 1.051× [0.846, 1.076] | 17,612 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 24.202,12 → 23.494,83 | 0.976× [0.961, 0.983] | 15.294,94 → 15.205,28 | 1.001× [0.975, 1.015] | 46.998,89 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.898,57 → 11.839,59 | 0.997× [0.987, 1.008] | 9.091,08 → 8.886,42 | 0.995× [0.965, 1.001] | 10.470,52 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 104,833 → 104,354 | 0.996× [0.991, 0.997] | 145,334 → 145,562 | 1.005× [1.000, 1.010] | 111,875 |
| Scansione completa · P95 | µs | 108,792 → 107,791 | 0.988× [0.987, 0.997] | 151,917 → 152,792 | 0.987× [0.978, 1.025] | 116,875 |
| Scansione completa · minimo dei campioni | µs | 103,750 → 102,875 | 0.990× [0.985, 1.009] | 143,417 → 143,834 | 1.003× [0.998, 1.007] | 109,500 |
| Scansione completa · massimo dei campioni | µs | 198,625 → 209,500 | 1.055× [1.035, 1.139] | 260,458 → 275,792 | 1.130× [0.994, 1.146] | 144,459 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 125,584 → 166,250 | 1.324× [1.297, 1.338] | 163,104 → 161,188 | 0.990× [0.979, 1.003] | 189,917 |
| JOIN e aggregazione · P95 | µs | 141,167 → 183,125 | 1.300× [1.259, 1.314] | 175,875 → 176,583 | 1.005× [0.982, 1.006] | 198,708 |
| JOIN e aggregazione · minimo dei campioni | µs | 124,500 → 165,167 | 1.327× [1.308, 1.335] | 159,709 → 158,250 | 0.997× [0.985, 0.998] | 186,250 |
| JOIN e aggregazione · massimo dei campioni | µs | 263,542 → 307,541 | 1.144× [1.141, 1.337] | 327,792 → 332,833 | 1.048× [0.975, 1.061] | 221,958 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 198,646 → 198,166 | 0.997× [0.996, 1.005] | 236,146 → 236,708 | 1.004× [0.995, 1.006] | 221,480 |
| Ordinamento non indicizzato · P95 | µs | 220,375 → 221,792 | 0.998× [0.952, 1.043] | 257,125 → 261,709 | 1.018× [0.978, 1.042] | 230,916 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 194,709 → 196,208 | 1.008× [0.993, 1.011] | 233,500 → 234,166 | 1.003× [0.981, 1.007] | 217,709 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 238,625 → 248,750 | 1.035× [1.001, 1.060] | 290,292 → 295,875 | 1.014× [0.999, 1.034] | 260,375 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 38 → 37,938 | 0.998× [0.992, 1.011] | 59,146 → 60,417 | 1.021× [0.995, 1.037] | 19,104 |
| JOIN di tre tabelle · P95 | µs | 50,042 → 51,625 | 1.017× [0.963, 1.122] | 74,042 → 76,625 | 1.035× [0.896, 1.087] | 28,166 |
| JOIN di tre tabelle · minimo dei campioni | µs | 33,833 → 33,500 | 1.000× [0.989, 1.005] | 55 → 55,041 | 1.007× [0.999, 1.008] | 18,417 |
| JOIN di tre tabelle · massimo dei campioni | µs | 100,083 → 116,792 | 1.143× [1.075, 1.167] | 156,167 → 165,958 | 1.063× [0.985, 1.105] | 42,542 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 82,021 → 82,416 | 1.011× [0.995, 1.012] | 108,062 → 109,896 | 1.009× [0.995, 1.031] | 92,458 |
| Funzione finestra di rango · P95 | µs | 94,375 → 89,750 | 0.956× [0.951, 0.984] | 119,125 → 120,875 | 0.980× [0.950, 1.021] | 109,750 |
| Funzione finestra di rango · minimo dei campioni | µs | 81,250 → 81,459 | 1.005× [0.999, 1.013] | 107,125 → 108,875 | 1.006× [0.995, 1.028] | 90,625 |
| Funzione finestra di rango · massimo dei campioni | µs | 105,666 → 104,125 | 0.934× [0.931, 1.045] | 131,625 → 132,375 | 1.003× [0.998, 1.059] | 136,166 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,594 → 0,594 | 1.000× [1.000, 1.000] | 1,047 → 1,047 | 1.000× [1.000, 1.000] | 0,027 |
| File principale | MiB | 0,594 → 0,594 | 1.000× [1.000, 1.000] | 1,047 → 1,047 | 1.000× [1.000, 1.000] | 0,027 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1432 → 1,0367 | 0.903× [0.903, 0.907] | 0,8330 → 0,8214 | 0.983× [0.979, 1.014] | 0,9562 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,769 → 0,792 | 1.040× [1.030, 1.084] | 1,410 → 1,424 | 1.001× [1.000, 1.053] | 0,257 |
| CPU totale | ms | 12,726 → 13,557 | 1.065× [1.065, 1.067] | 16,087 → 16,178 | 1.007× [0.994, 1.010] | 14,230 |
| CPU utente | ms | 11,957 → 12,765 | 1.067× [1.066, 1.068] | 14,664 → 14,712 | 1.006× [0.993, 1.008] | 13,993 |
| Occupazione CPU del processo | % | 100,08 → 100,08 | 1.000× [1.000, 1.000] | 100,07 → 100,07 | 1.000× [1.000, 1.001] | 100,06 |
| RSS corrente a fine telemetria | MiB | 9,750 → 9,859 | 1.011× [0.991, 1.021] | 10,156 → 10,078 | 0.992× [0.991, 1.002] | 7,234 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,537 → 14,045 | 0.964× [0.962, 0.966] | 13,392 → 13,270 | 0.991× [0.987, 1.008] | 13,552 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 83 → 87 | 1.048× [0.966, 1.114] | 86 → 83 | 0.965× [0.898, 1.087] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,750 → 9,859 | 1.011× [0.991, 1.021] | 10,156 → 10,078 | 0.992× [0.991, 1.002] | 7,234 |
| Intervallo wall della telemetria | ms | 12,715 → 13,547 | 1.065× [1.065, 1.067] | 16,076 → 16,155 | 1.007× [0.994, 1.009] | 14,223 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 20,011 → 20,058 | 1.000× [0.999, 1.003] | 0 |
| Scansione completa · frequenza di servizio | op/s | 1.003,92 → 992,67 | 0.986× [0.985, 1.005] | 789,06 → 813,71 | 1.031× [1.000, 1.042] | 898,00 |
| JOIN e aggregazione · frequenza di servizio | op/s | 376,26 → 325,56 | 0.865× [0.860, 0.872] | 342,50 → 359,84 | 1.046× [1.008, 1.068] | 540,93 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 372,49 → 370,81 | 0.991× [0.983, 1.005] | 337,66 → 343,55 | 1.030× [0.983, 1.033] | 405,72 |
| Commit in preparazione | ms | 32,432 → 30,799 | 0.950× [0.912, 1.069] | 30,628 → 30,554 | 0.998× [0.969, 1.000] | 8,329 |
| Caricamento in preparazione | ms | 3,712 → 3,673 | 0.985× [0.960, 1.004] | 3,681 → 3,655 | 0.985× [0.974, 1.008] | 4,809 |
| Preparazione | ms | 59,217 → 58,481 | 0.988× [0.985, 0.989] | 78,980 → 76,680 | 0.951× [0.901, 1.013] | 33,032 |
| Apertura e schema in preparazione | ms | 22,949 → 24,000 | 1.046× [0.884, 1.108] | 24,618 → 23,328 | 0.887× [0.734, 1.045] | 18,956 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 17.503,94 → 16.708,72 | 0.959× [0.897, 1.025] | 11.746,74 → 12.972,10 | 1.123× [0.835, 1.207] | 40.548,62 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.124,66 → 11.069,49 | 0.988× [0.984, 1.016] | 8.423,27 → 8.661,92 | 1.028× [0.981, 1.064] | 9.884,15 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,952 → 0,978 | 1.020× [1.002, 1.041] | 1,223 → 1,199 | 0.978× [0.975, 0.987] | 1,090 |
| Scansione completa · minimo dei campioni | ms | 0,943 → 0,949 | 1.006× [0.996, 1.036] | 1,214 → 1,191 | 0.981× [0.974, 0.989] | 1,079 |
| Scansione completa · massimo dei campioni | ms | 1,298 → 1,257 | 0.968× [0.944, 0.973] | 1,540 → 1,421 | 0.899× [0.883, 1.028] | 1,271 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 2,647 → 3,054 | 1.155× [1.144, 1.167] | 2,904 → 2,764 | 0.953× [0.933, 0.997] | 1,835 |
| JOIN e aggregazione · minimo dei campioni | ms | 2,590 → 3,001 | 1.153× [1.148, 1.170] | 2,862 → 2,716 | 0.959× [0.944, 0.971] | 1,822 |
| JOIN e aggregazione · massimo dei campioni | ms | 2,784 → 3,197 | 1.149× [1.126, 1.178] | 3,062 → 2,972 | 0.964× [0.955, 1.003] | 1,865 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,675 → 2,698 | 1.014× [0.983, 1.023] | 2,965 → 2,881 | 0.960× [0.960, 1.030] | 2,438 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,597 → 2,611 | 1.010× [0.995, 1.010] | 2,887 → 2,824 | 0.978× [0.969, 0.997] | 2,432 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,785 → 2,816 | 1.011× [1.006, 1.029] | 3,064 → 3,027 | 0.987× [0.970, 1.012] | 2,589 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 47,291 → 52,104 | 1.095× [0.986, 1.152] | 74,208 → 67,562 | 0.905× [0.857, 1.042] | 21,438 |
| JOIN di tre tabelle · minimo dei campioni | µs | 40,833 → 41,625 | 1.027× [1.019, 1.072] | 64,916 → 62,250 | 0.970× [0.934, 1.012] | 17,125 |
| JOIN di tre tabelle · massimo dei campioni | µs | 112,958 → 108,292 | 0.945× [0.901, 1.080] | 166,458 → 146,541 | 0.856× [0.831, 1.504] | 41,917 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 87,604 → 88,791 | 1.014× [1.009, 1.044] | 115,042 → 113,729 | 0.989× [0.941, 1.005] | 95,146 |
| Funzione finestra di rango · minimo dei campioni | µs | 83,167 → 85,334 | 1.026× [1.007, 1.040] | 113,083 → 111,625 | 0.994× [0.985, 0.996] | 92,084 |
| Funzione finestra di rango · massimo dei campioni | µs | 103,667 → 98,416 | 0.949× [0.930, 0.989] | 134,542 → 126,916 | 0.920× [0.915, 1.106] | 128,167 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,250 → 1,250 | 1.000× [1.000, 1.000] | 2,438 → 2,438 | 1.000× [1.000, 1.000] | 0,129 |
| File principale | MiB | 1,250 → 1,250 | 1.000× [1.000, 1.000] | 2,438 → 2,438 | 1.000× [1.000, 1.000] | 0,129 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,600 → 1,600 | 1.000× [1.000, 1.000] | 0,821 → 0,821 | 1.000× [1.000, 1.000] | 0 |
| Potenza media attribuita | W | 1,4070 → 1,3673 | 0.973× [0.967, 0.973] | 1,3507 → 1,3827 | 1.024× [0.998, 1.024] | 1,1399 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [1.000, 1.000] | 16 → 16 | 1.000× [1.000, 1.125] | 0 |
| CPU di sistema | ms | 10,989 → 11,072 | 1.006× [1.006, 1.025] | 11,931 → 11,222 | 0.944× [0.933, 1.030] | 0,317 |
| CPU totale | ms | 56,230 → 59,849 | 1.058× [1.057, 1.071] | 63,348 → 61,138 | 0.958× [0.957, 1.009] | 49,603 |
| CPU utente | ms | 45,299 → 48,582 | 1.070× [1.066, 1.086] | 51,390 → 49,916 | 0.964× [0.960, 1.003] | 49,286 |
| Occupazione CPU del processo | % | 98,79 → 98,86 | 1.001× [1.000, 1.001] | 98,95 → 99,06 | 1.001× [0.999, 1.002] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,781 → 11,875 | 1.007× [0.996, 1.024] | 12,125 → 12,062 | 0.991× [0.990, 0.996] | 9,422 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 35,136 → 33,035 | 0.946× [0.935, 0.947] | 31,239 → 32,365 | 1.044× [0.994, 1.045] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 80,205 → 82,777 | 1.029× [1.028, 1.034] | 86,475 → 85,447 | 0.981× [0.980, 1.004] | 56,194 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 134 → 137 | 1.007× [0.963, 1.070] | 134 → 128 | 0.963× [0.906, 0.977] | 166 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,781 → 11,875 | 1.007× [0.996, 1.024] | 12,125 → 12,062 | 0.991× [0.990, 0.996] | 9,422 |
| Intervallo wall della telemetria | ms | 56,921 → 60,542 | 1.058× [1.056, 1.070] | 64,022 → 61,796 | 0.958× [0.957, 1.006] | 49,595 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 95,941 → 93,360 | 0.973× [0.920, 0.979] | 0 |
| Scansione completa · frequenza di servizio | op/s | 93,68 → 94,96 | 1.012× [1.009, 1.083] | 76,82 → 75,08 | 0.977× [0.972, 0.979] | 87,39 |
| JOIN e aggregazione · frequenza di servizio | op/s | 49,54 → 41,49 | 0.829× [0.825, 0.863] | 44,65 → 44,20 | 0.990× [0.925, 1.012] | 42,51 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 43,64 → 43,18 | 0.987× [0.985, 0.990] | 39,40 → 39,33 | 0.998× [0.978, 1.018] | 29,56 |
| Commit in preparazione | ms | 85,620 → 84,645 | 0.963× [0.276, 1.007] | 86,020 → 84,127 | 0.964× [0.956, 0.980] | 14,713 |
| Caricamento in preparazione | ms | 21,928 → 21,306 | 0.969× [0.966, 0.972] | 21,527 → 21,773 | 1.013× [0.985, 1.017] | 48,942 |
| Preparazione | ms | 131,142 → 131,428 | 0.967× [0.371, 1.015] | 227,163 → 222,280 | 0.978× [0.964, 0.984] | 83,360 |
| Apertura e schema in preparazione | ms | 23,744 → 24,976 | 0.990× [0.985, 1.086] | 23,559 → 24,919 | 1.052× [1.013, 1.115] | 19,662 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 10.788,11 → 10.731,88 | 0.951× [0.885, 1.029] | 7.552,70 → 6.968,67 | 0.912× [0.867, 1.039] | 22.705,77 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.002,77 → 10.230,21 | 1.016× [1.015, 1.023] | 7.606,95 → 7.698,88 | 1.012× [0.994, 1.025] | 7.702,18 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 10,772 → 10,779 | 0.999× [0.998, 1.010] | 13,078 → 13,466 | 1.035× [1.004, 1.066] | 11,060 |
| Scansione completa · minimo dei campioni | ms | 9,689 → 9,663 | 0.965× [0.960, 1.009] | 11,957 → 12,330 | 1.031× [1.004, 1.035] | 10,900 |
| Scansione completa · massimo dei campioni | ms | 11,284 → 11,194 | 1.000× [0.805, 1.000] | 13,701 → 14,053 | 1.020× [1.000, 1.028] | 12,628 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 20,279 → 24,105 | 1.189× [1.152, 1.210] | 22,128 → 22,259 | 1.006× [0.981, 1.099] | 23,534 |
| JOIN e aggregazione · minimo dei campioni | ms | 19,991 → 23,926 | 1.209× [1.152, 1.240] | 21,988 → 22,233 | 1.009× [0.996, 1.094] | 23,464 |
| JOIN e aggregazione · massimo dei campioni | ms | 20,395 → 24,321 | 1.192× [1.174, 1.219] | 22,777 → 23,436 | 1.016× [0.987, 1.053] | 23,575 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 22,978 → 23,446 | 1.020× [1.019, 1.043] | 25,515 → 25,633 | 1.005× [0.975, 1.048] | 33,621 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,056 → 22,357 | 1.024× [1.002, 1.024] | 24,506 → 24,574 | 1.004× [0.965, 1.006] | 33,491 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 23,718 → 23,906 | 0.996× [0.982, 1.008] | 26,142 → 26,308 | 1.006× [0.996, 1.014] | 34,402 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 76,792 → 81,875 | 1.116× [0.870, 1.184] | 115,834 → 113,791 | 1.164× [0.876, 1.260] | 47,417 |
| JOIN di tre tabelle · minimo dei campioni | µs | 68,084 → 67,708 | 1.034× [0.911, 1.162] | 94,750 → 99,958 | 1.006× [0.978, 1.240] | 36 |
| JOIN di tre tabelle · massimo dei campioni | µs | 129,042 → 137,875 | 1.068× [1.024, 1.083] | 188,542 → 196,833 | 1.044× [1.013, 1.107] | 53,625 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 99,208 → 96,708 | 0.966× [0.954, 1.021] | 133,750 → 130,083 | 0.981× [0.973, 0.987] | 128,083 |
| Funzione finestra di rango · minimo dei campioni | µs | 92,958 → 94,917 | 1.022× [0.970, 1.033] | 123,541 → 125,417 | 1.001× [0.975, 1.050] | 112,459 |
| Funzione finestra di rango · massimo dei campioni | µs | 105,292 → 101,459 | 0.970× [0.911, 1.007] | 137,917 → 134,167 | 0.991× [0.966, 0.991] | 142,708 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 8,062 → 8,062 | 1.000× [1.000, 1.000] | 16,781 → 16,781 | 1.000× [1.000, 1.000] | 1,199 |
| File principale | MiB | 8,062 → 8,062 | 1.000× [1.000, 1.000] | 16,781 → 16,781 | 1.000× [1.000, 1.000] | 1,199 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,121 → 1,121 | 1.000× [1.000, 1.000] | 0,538 → 0,538 | 1.000× [1.000, 1.000] | 3,987 |
| Potenza media attribuita | W | 1,3924 → 1,3573 | 0.985× [0.967, 1.042] | 1,3567 → 1,3359 | 0.986× [0.968, 1.001] | 1,3833 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 13 → 14 | 1.077× [0.750, 1.333] | 12 → 12 | 1.000× [1.000, 1.500] | 7 |
| CPU di sistema | ms | 28,568 → 28,789 | 0.982× [0.969, 1.023] | 31,976 → 34,422 | 1.076× [0.992, 1.212] | 11,883 |
| CPU totale | ms | 190,475 → 201,841 | 1.045× [1.041, 1.069] | 209,975 → 212,895 | 1.015× [0.995, 1.037] | 233,660 |
| CPU utente | ms | 161,907 → 173,052 | 1.058× [1.052, 1.077] | 178,936 → 178,919 | 1.004× [0.995, 1.007] | 221,793 |
| Occupazione CPU del processo | % | 99,00 → 99,03 | 1.000× [1.000, 1.001] | 99,20 → 99,10 | 0.999× [0.999, 1.000] | 99,43 |
| RSS corrente a fine telemetria | MiB | 36,422 → 36,469 | 1.000× [0.961, 1.001] | 36,859 → 36,734 | 0.997× [0.995, 0.997] | 26,578 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 46,940 → 44,329 | 0.959× [0.935, 0.961] | 42,688 → 42,064 | 0.984× [0.963, 1.005] | 20,363 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 267,595 → 276,643 | 1.034× [1.028, 1.085] | 286,962 → 287,354 | 1.001× [0.995, 1.005] | 325,020 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.722 → 1.724 | 1.001× [0.948, 1.002] | 1.721 → 1.713 | 0.995× [0.995, 0.998] | 1.175 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 37,469 → 37,516 | 1.001× [0.990, 1.002] | 37,812 → 37,750 | 0.999× [0.998, 0.999] | 26,578 |
| Intervallo wall della telemetria | ms | 192,484 → 203,822 | 1.043× [1.041, 1.069] | 211,654 → 214,798 | 1.016× [0.995, 1.038] | 234,801 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,972 → 12,984 | 1.085× [1.083, 1.086] | 0 |
| Commit in preparazione | ms | 18,663 → 19,906 | 1.054× [1.005, 1.104] | 19,087 → 20,786 | 1.059× [0.995, 1.107] | 9,604 |
| Caricamento in preparazione | ms | 2,050 → 2,020 | 1.009× [0.967, 1.033] | 2,058 → 2,039 | 0.991× [0.974, 1.358] | 1,487 |
| Preparazione | ms | 35,411 → 36,936 | 1.033× [0.995, 1.045] | 47,725 → 51,460 | 1.078× [1.034, 1.103] | 21,086 |
| Apertura e schema in preparazione | ms | 15,382 → 15,000 | 0.985× [0.950, 1.039] | 14,800 → 15,495 | 1.055× [1.047, 1.145] | 10,738 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 9.512,04 → 9.400,23 | 1.009× [0.962, 1.025] | 9.612,65 → 9.152,83 | 0.960× [0.937, 0.969] | 16.437,80 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 5.410,58 → 5.413,76 | 1.006× [0.972, 1.037] | 5.447,64 → 5.216,86 | 0.958× [0.954, 0.960] | 8.311,29 |
| Chiave TEXT presente · frequenza di servizio | op/s | 58.117,03 → 56.225,80 | 0.986× [0.953, 1.007] | 58.100,11 → 53.294,19 | 0.917× [0.900, 0.930] | 155.129,19 |
| Chiave TEXT assente · frequenza di servizio | op/s | 313.731,40 → 283.018,33 | 0.976× [0.830, 0.976] | 317.921,56 → 256.273,58 | 0.801× [0.771, 0.842] | 219.401,69 |
| Intervallo TEXT · frequenza di servizio | op/s | 23.547,63 → 22.616,11 | 0.987× [0.960, 1.003] | 23.453,54 → 22.339,92 | 0.953× [0.946, 0.954] | 57.660,52 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 78,73 → 76,04 | 0.960× [0.838, 1.147] | 88,73 → 77,03 | 0.930× [0.868, 0.940] | 81,81 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 378,10 → 362,80 | 0.958× [0.951, 1.074] | 369,74 → 389,15 | 1.041× [1.002, 1.195] | 59.205,30 |
| UPDATE TEXT · frequenza di servizio | op/s | 65,15 → 62,85 | 0.959× [0.859, 1.133] | 72,23 → 64,30 | 0.951× [0.890, 0.979] | 81,69 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 104,770 → 103,459 | 0.987× [0.984, 1.003] | 103,625 → 103,604 | 1.002× [0.983, 1.002] | 58,584 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 107,042 → 120,625 | 1.007× [0.946, 1.146] | 106,250 → 127,458 | 1.177× [1.136, 1.352] | 73,625 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 111,500 → 123,167 | 1.072× [0.841, 1.328] | 110,625 → 148,250 | 1.341× [1.314, 1.358] | 83,541 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 104,083 → 102,625 | 0.986× [0.984, 1.005] | 102,292 → 102,709 | 1.002× [0.982, 1.005] | 53,459 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 125,583 → 142,500 | 0.970× [0.956, 1.362] | 122,167 → 165,667 | 1.405× [1.279, 1.561] | 84,834 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 183,146 → 179,312 | 0.994× [0.971, 0.994] | 182,230 → 182,042 | 0.999× [0.976, 1.008] | 113,896 |
| LIKE TEXT non indicizzato · P95 | µs | 190,875 → 217,583 | 0.997× [0.963, 1.142] | 189,208 → 223,166 | 1.179× [1.157, 1.360] | 151,667 |
| LIKE TEXT non indicizzato · P99 | µs | 196,917 → 228,250 | 1.004× [0.869, 1.434] | 194,084 → 276,084 | 1.411× [1.408, 1.422] | 171,375 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 181,250 → 177,791 | 0.993× [0.975, 0.995] | 180,542 → 180,417 | 0.997× [0.974, 1.011] | 110,125 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 255 → 264,458 | 1.037× [0.986, 1.440] | 223,459 → 310,083 | 1.379× [1.363, 1.539] | 201,833 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 15,834 → 15,854 | 0.997× [0.992, 1.003] | 15,854 → 15,875 | 1.001× [0.997, 1.009] | 5,875 |
| Chiave TEXT presente · P95 | µs | 16,583 → 19,250 | 1.033× [0.870, 1.359] | 16,625 → 22,958 | 1.401× [1.152, 1.406] | 8,667 |
| Chiave TEXT presente · P99 | µs | 26,666 → 26,666 | 0.997× [0.965, 1.041] | 25,708 → 34,125 | 1.306× [1.305, 1.606] | 11,667 |
| Chiave TEXT presente · minimo dei campioni | µs | 15,583 → 15,500 | 0.995× [0.989, 1.003] | 15,542 → 15,541 | 1.000× [0.989, 1.005] | 5,416 |
| Chiave TEXT presente · massimo dei campioni | µs | 126,625 → 147,916 | 1.184× [1.042, 1.315] | 126,500 → 209,750 | 1.640× [1.401, 1.658] | 35 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 1,417 → 1,416 | 1.000× [0.971, 1.015] | 1,417 → 1,458 | 1.030× [1.029, 1.031] | 4,291 |
| Chiave TEXT assente · P95 | µs | 1,583 → 1,750 | 1.001× [0.857, 1.184] | 1,583 → 2,083 | 1.316× [1.194, 1.333] | 5,625 |
| Chiave TEXT assente · P99 | µs | 2,791 → 6,250 | 2.239× [1.172, 3.838] | 2,417 → 5,583 | 2.310× [1.322, 2.854] | 7,958 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,292 → 1,292 | 1.000× [0.999, 1.001] | 1,292 → 1,333 | 1.000× [1.000, 1.033] | 4,125 |
| Chiave TEXT assente · massimo dei campioni | µs | 174,041 → 203,959 | 1.034× [1.026, 1.335] | 172,583 → 235,959 | 1.367× [1.264, 1.457] | 12,250 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 39,833 → 39,792 | 1.000× [0.994, 1.006] | 39,750 → 39,896 | 1.008× [1.004, 1.127] | 16,250 |
| Intervallo TEXT · P95 | µs | 49,917 → 58,458 | 1.026× [0.980, 1.192] | 49,958 → 59,375 | 1.190× [1.183, 1.307] | 21,292 |
| Intervallo TEXT · P99 | µs | 50,708 → 59,583 | 1.039× [0.923, 1.281] | 51,750 → 70,583 | 1.360× [1.310, 1.415] | 31,416 |
| Intervallo TEXT · minimo dei campioni | µs | 38,666 → 38,500 | 0.998× [0.995, 1.003] | 38,875 → 39,042 | 1.004× [0.988, 1.007] | 14,917 |
| Intervallo TEXT · massimo dei campioni | µs | 58,584 → 69,458 | 1.081× [1.022, 1.642] | 62,125 → 86,083 | 1.386× [1.205, 1.662] | 39,875 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 14,942 → 15,852 | 1.061× [0.931, 1.140] | 14,068 → 14,800 | 1.061× [0.991, 1.099] | 11,981 |
| UPDATE TEXT · P95 | ms | 17,858 → 18,803 | 1.061× [0.877, 1.109] | 17,278 → 17,065 | 0.988× [0.902, 1.114] | 12,987 |
| UPDATE TEXT · P99 | ms | 18,852 → 21,819 | 1.158× [0.940, 1.163] | 19,668 → 18,810 | 0.997× [0.876, 1.019] | 16,017 |
| UPDATE TEXT · minimo dei campioni | ms | 10,316 → 13,862 | 1.003× [0.935, 1.469] | 9,700 → 9,708 | 0.993× [0.703, 1.332] | 10,738 |
| UPDATE TEXT · massimo dei campioni | ms | 20,860 → 21,848 | 1.060× [0.750, 1.570] | 20,106 → 22,860 | 1.148× [0.584, 9.908] | 16,019 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 12,676 → 12,858 | 1.033× [0.910, 1.090] | 12,146 → 12,372 | 1.034× [0.993, 1.238] | 11,967 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 14,219 → 14,607 | 1.053× [0.953, 1.059] | 14,192 → 14,661 | 1.033× [1.009, 1.033] | 12,966 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 16,273 → 17,205 | 1.057× [0.940, 1.333] | 14,981 → 15,165 | 1.013× [0.965, 1.015] | 16,005 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 7,640 → 11,807 | 1.009× [0.977, 1.579] | 7,588 → 7,602 | 1.002× [0.637, 1.395] | 10,717 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 17,620 → 19,315 | 1.096× [0.755, 1.853] | 18,520 → 20,352 | 1.343× [0.544, 10.493] | 16,011 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,442 → 2,499 | 0.985× [0.974, 1.058] | 2,584 → 2,408 | 0.932× [0.898, 0.955] | 0,018 |
| UPDATE TEXT, esecuzione · P95 | ms | 4,862 → 4,642 | 1.008× [0.799, 1.039] | 4,686 → 4,569 | 0.979× [0.738, 1.023] | 0,027 |
| UPDATE TEXT, esecuzione · P99 | ms | 5,236 → 5,441 | 1.028× [1.005, 1.068] | 4,954 → 5,275 | 1.065× [0.917, 1.098] | 0,035 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,503 → 1,480 | 1.008× [0.969, 1.020] | 1,478 → 1,484 | 1.004× [0.994, 1.051] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,422 → 5,608 | 1.017× [1.012, 1.034] | 5,305 → 5,405 | 1.024× [0.914, 1.087] | 0,041 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 11,922 → 11,922 | 1.008× [0.982, 1.020] | 12,219 → 11,922 | 0.974× [0.973, 0.992] | 0,262 |
| File principale | MiB | 11,406 → 11,406 | 1.000× [1.000, 1.000] | 11,719 → 11,719 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,740 → 2,740 | 1.000× [1.000, 1.000] | 2,706 → 2,706 | 1.000× [1.000, 1.000] | 14,113 |
| Potenza media attribuita | W | 0,1278 → 0,1186 | 0.925× [0.885, 1.197] | 0,1315 → 0,1289 | 1.010× [0.908, 1.128] | 0,0338 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.558 → 1.544 | 0.991× [0.985, 1.006] | 1.556 → 1.550 | 0.994× [0.993, 1.023] | 1.244 |
| CPU di sistema | ms | 189,737 → 198,659 | 1.016× [0.953, 1.047] | 199,496 → 188,947 | 0.961× [0.865, 0.996] | 49,276 |
| CPU totale | ms | 393,473 → 408,175 | 1.027× [0.950, 1.042] | 407,721 → 390,667 | 0.970× [0.873, 1.004] | 82,977 |
| CPU utente | ms | 201,997 → 209,516 | 1.037× [0.948, 1.038] | 208,225 → 201,720 | 0.978× [0.880, 1.011] | 33,701 |
| Occupazione CPU del processo | % | 24,80 → 24,96 | 1.000× [0.888, 1.071] | 27,09 → 24,27 | 0.896× [0.854, 0.923] | 6,61 |
| RSS corrente a fine telemetria | MiB | 10,172 → 10,219 | 1.005× [0.997, 1.009] | 10,266 → 10,266 | 1.000× [0.992, 1.009] | 7,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 31,250 → 31,250 | 1.000× [1.000, 1.000] | 31,707 → 31,707 | 1.000× [1.000, 1.000] | 2,922 |
| Velocità di scrittura attribuita | MiB/s | 19,693 → 19,005 | 0.960× [0.864, 1.127] | 22,066 → 19,695 | 0.951× [0.893, 0.978] | 2,327 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 194,676 → 198,745 | 1.025× [0.964, 1.063] | 184,757 → 204,744 | 1.062× [1.018, 1.153] | 42,363 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 96 → 96 | 1.032× [0.969, 1.042] | 97 → 99 | 1.011× [0.961, 1.021] | 39 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,172 → 10,219 | 1.005× [0.997, 1.009] | 10,266 → 10,266 | 1.000× [0.992, 1.009] | 7,812 |
| Intervallo wall della telemetria | s | 1,587 → 1,644 | 1.042× [0.887, 1.158] | 1,437 → 1,610 | 1.051× [1.022, 1.120] | 1,256 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 12,386 → 12,397 | 1.001× [0.975, 1.030] | 0 |
| Commit in preparazione | ms | 35,779 → 35,704 | 1.012× [0.966, 1.025] | 37,541 → 44,139 | 1.174× [1.165, 4.364] | 17,813 |
| Caricamento in preparazione | ms | 12,223 → 11,870 | 0.958× [0.936, 0.977] | 12,000 → 12,061 | 0.990× [0.987, 1.008] | 11,300 |
| Preparazione | ms | 63,750 → 62,946 | 0.989× [0.962, 1.018] | 76,776 → 83,964 | 1.107× [1.085, 2.642] | 39,245 |
| Apertura e schema in preparazione | ms | 15,241 → 14,893 | 0.958× [0.951, 1.068] | 14,793 → 14,977 | 1.034× [1.012, 1.080] | 10,002 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 1.057,28 → 1.049,32 | 0.992× [0.986, 1.004] | 1.053,21 → 1.058,12 | 1.005× [0.940, 1.011] | 1.983,82 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 578,67 → 580,76 | 1.004× [0.990, 1.016] | 578,36 → 560,07 | 0.968× [0.954, 0.998] | 1.015,35 |
| Chiave TEXT presente · frequenza di servizio | op/s | 33.259,44 → 31.608,06 | 0.950× [0.939, 1.139] | 33.326,39 → 33.087,55 | 0.993× [0.848, 1.054] | 108.376,41 |
| Chiave TEXT assente · frequenza di servizio | op/s | 15.401,40 → 15.532,46 | 0.999× [0.990, 1.084] | 14.444,80 → 14.682,96 | 0.972× [0.668, 1.022] | 200.086,04 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.655,32 → 22.316,27 | 0.985× [0.964, 1.055] | 22.323,50 → 22.244,89 | 0.998× [0.939, 1.011] | 54.023,83 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 71,39 → 70,87 | 0.995× [0.986, 1.007] | 63,20 → 67,22 | 1.073× [1.048, 1.084] | 81,88 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 92,48 → 92,28 | 0.998× [0.996, 1.004] | 91,70 → 91,73 | 0.995× [0.974, 1.000] | 101.953,95 |
| UPDATE TEXT · frequenza di servizio | op/s | 40,29 → 40,25 | 0.999× [0.990, 1.003] | 37,41 → 38,79 | 1.040× [1.017, 1.049] | 81,82 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 943,646 → 945,479 | 1.000× [0.996, 1.008] | 943,479 → 942,916 | 0.996× [0.994, 1.004] | 507,646 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 956,584 → 960,208 | 0.999× [0.997, 1.099] | 965,417 → 947,500 | 0.987× [0.967, 1.396] | 519,667 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 937,667 → 937,959 | 1.001× [0.996, 1.008] | 940,125 → 939,042 | 0.997× [0.993, 1.003] | 450,625 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 0,974 → 0,994 | 1.026× [0.977, 1.161] | 1,005 → 0,995 | 0.990× [0.950, 1.500] | 0,618 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 1,718 → 1,696 | 0.988× [0.986, 1.009] | 1,719 → 1,739 | 1.016× [0.999, 1.033] | 0,979 |
| LIKE TEXT non indicizzato · P95 | ms | 1,768 → 1,770 | 1.001× [0.974, 1.025] | 1,750 → 1,844 | 1.053× [1.032, 1.262] | 1,006 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 1,703 → 1,686 | 0.990× [0.986, 1.008] | 1,702 → 1,722 | 1.012× [1.000, 1.035] | 0,950 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 1,853 → 1,892 | 1.027× [0.940, 1.143] | 1,844 → 1,940 | 1.052× [1.008, 1.244] | 1,102 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 24,834 → 24,396 | 0.982× [0.933, 1.030] | 24,833 → 24,980 | 0.990× [0.964, 1.018] | 7,542 |
| Chiave TEXT presente · P95 | µs | 30,542 → 33,584 | 1.100× [0.435, 2.030] | 33,458 → 30,958 | 0.907× [0.850, 1.277] | 13,875 |
| Chiave TEXT presente · minimo dei campioni | µs | 16,459 → 16,708 | 0.988× [0.982, 1.015] | 16,917 → 16,209 | 0.965× [0.953, 0.990] | 6,916 |
| Chiave TEXT presente · massimo dei campioni | µs | 138,375 → 145,208 | 1.049× [0.860, 1.101] | 129,708 → 134,167 | 1.031× [0.873, 1.694] | 36,250 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 1,667 → 1,625 | 0.987× [0.963, 1.025] | 1,708 → 1,646 | 0.963× [0.927, 1.051] | 4,542 |
| Chiave TEXT assente · P95 | µs | 7,750 → 8,375 | 1.081× [0.824, 1.114] | 7,875 → 7,709 | 0.964× [0.899, 1.392] | 6,375 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,500 → 1,459 | 1.000× [0.973, 1.000] | 1,542 → 1,500 | 0.973× [0.946, 1.029] | 4,333 |
| Chiave TEXT assente · massimo dei campioni | ms | 1,254 → 1,241 | 0.997× [0.924, 1.008] | 1,347 → 1,323 | 1.031× [0.978, 1.504] | 0,010 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 41,438 → 41,666 | 1.002× [0.998, 1.007] | 41,562 → 41,854 | 1.013× [1.002, 1.032] | 17,729 |
| Intervallo TEXT · P95 | µs | 59,125 → 59,041 | 0.999× [0.885, 1.011] | 58,875 → 59,958 | 1.020× [0.961, 1.251] | 20,583 |
| Intervallo TEXT · minimo dei campioni | µs | 26,667 → 27,250 | 1.008× [1.008, 1.042] | 27,125 → 27,375 | 1.003× [0.905, 1.020] | 12,875 |
| Intervallo TEXT · massimo dei campioni | µs | 64,500 → 69,875 | 1.083× [0.724, 1.118] | 71,750 → 71,875 | 1.002× [0.959, 1.288] | 32,375 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 24,937 → 24,924 | 0.999× [0.999, 1.000] | 25,797 → 24,926 | 0.966× [0.963, 1.033] | 11,989 |
| UPDATE TEXT · P95 | ms | 25,162 → 25,945 | 1.031× [0.968, 1.041] | 35,667 → 25,899 | 0.744× [0.726, 0.813] | 13,003 |
| UPDATE TEXT · minimo dei campioni | ms | 23,901 → 23,769 | 0.995× [0.992, 1.037] | 24,022 → 23,951 | 0.993× [0.964, 1.050] | 11,837 |
| UPDATE TEXT · massimo dei campioni | ms | 25,969 → 26,315 | 1.013× [0.991, 1.037] | 42,788 → 42,749 | 0.999× [0.905, 1.072] | 14,174 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 14,059 → 14,011 | 1.001× [0.997, 1.003] | 14,936 → 14,051 | 0.941× [0.927, 0.997] | 11,981 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 14,588 → 15,056 | 1.032× [0.951, 1.065] | 24,788 → 15,002 | 0.620× [0.594, 0.716] | 12,994 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 13,139 → 13,137 | 1.009× [0.987, 1.030] | 13,356 → 13,203 | 0.979× [0.951, 1.039] | 11,814 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 15,102 → 15,783 | 1.056× [0.962, 1.057] | 32,049 → 32,013 | 0.999× [0.853, 1.103] | 14,168 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,818 → 10,882 | 1.002× [0.994, 1.006] | 10,888 → 10,858 | 1.001× [0.996, 1.022] | 0,007 |
| UPDATE TEXT, esecuzione · P95 | ms | 11,060 → 11,149 | 1.007× [1.000, 1.008] | 11,122 → 11,278 | 1.027× [1.006, 1.047] | 0,018 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,476 → 10,495 | 0.996× [0.995, 1.006] | 10,515 → 10,498 | 0.998× [0.980, 1.028] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 11,165 → 11,177 | 1.007× [1.001, 1.012] | 11,293 → 11,315 | 1.027× [0.996, 1.051] | 0,021 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,812 → 4,812 | 1.000× [1.000, 1.000] | 7,266 → 7,266 | 1.000× [1.000, 1.000] | 1,926 |
| File principale | MiB | 4,812 → 4,812 | 1.000× [1.000, 1.000] | 7,266 → 7,266 | 1.000× [1.000, 1.000] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,062 → 8,062 | 1.000× [1.000, 1.000] | 6,014 → 6,014 | 1.000× [0.985, 1.000] | 0,284 |
| Potenza media attribuita | W | 0,6706 → 0,6719 | 1.003× [0.993, 1.009] | 0,6533 → 0,6693 | 1.025× [1.015, 1.047] | 0,1973 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 379 → 381 | 1.005× [1.003, 1.019] | 379 → 394 | 1.038× [1.034, 1.059] | 244 |
| CPU di sistema | ms | 64,612 → 64,701 | 1.003× [0.937, 1.007] | 67,770 → 66,662 | 0.981× [0.979, 1.039] | 6,662 |
| CPU totale | ms | 299,982 → 301,653 | 0.998× [0.998, 1.006] | 312,973 → 316,714 | 1.018× [1.000, 1.028] | 51,647 |
| CPU utente | ms | 235,370 → 237,475 | 1.006× [0.996, 1.014] | 245,361 → 250,052 | 1.025× [1.005, 1.028] | 44,985 |
| Occupazione CPU del processo | % | 52,83 → 52,71 | 0.996× [0.992, 1.007] | 51,57 → 53,57 | 1.042× [1.038, 1.045] | 17,62 |
| RSS corrente a fine telemetria | MiB | 18,359 → 18,406 | 1.005× [0.997, 1.010] | 18,578 → 18,703 | 1.011× [0.999, 1.013] | 12,828 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 38,797 → 38,797 | 1.000× [1.000, 1.000] | 43,695 → 43,695 | 1.000× [0.985, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 68,310 → 68,191 | 0.998× [0.993, 1.001] | 72,030 → 74,356 | 1.027× [0.995, 1.043] | 1,878 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 380,802 → 383,685 | 1.005× [1.000, 1.008] | 395,587 → 397,389 | 1.005× [0.997, 1.005] | 57,193 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 228 → 234 | 1.022× [1.000, 1.026] | 241 → 244 | 1.008× [0.992, 1.051] | 219 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,359 → 18,406 | 1.005× [0.997, 1.010] | 18,578 → 18,703 | 1.011× [0.999, 1.013] | 12,828 |
| Intervallo wall della telemetria | ms | 567,954 → 568,943 | 1.002× [0.999, 1.007] | 606,630 → 587,646 | 0.974× [0.959, 0.990] | 291,190 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 114,570 → 99,511 | 0.869× [0.869, 0.869] | 82,688 → 99,578 | 1.204× [1.204, 1.204] | 78,943 |
| Consolidamento | ms | 0 → 0 | — | 11,569 → 12,432 | 1.075× [1.075, 1.075] | 0 |
| Caricamento SQL | ms | 32,918 → 28,571 | 0.868× [0.868, 0.868] | 23,710 → 27,931 | 1.178× [1.178, 1.178] | 102,581 |
| Durata totale del caricamento | ms | 158,658 → 142,661 | 0.899× [0.899, 0.899] | 129,308 → 153,718 | 1.189× [1.189, 1.189] | 190,881 |
| Lettura del payload logico | GiB/s | 2,402 → 3,387 | 1.410× [1.410, 1.410] | 2,883 → 2,471 | 0.857× [0.857, 0.857] | 2,376 |
| Lettura logica con aperture e verifica | GiB/s | 1,927 → 2,704 | 1.403× [1.403, 1.403] | 2,245 → 1,984 | 0.884× [0.884, 0.884] | 1,850 |
| Scansione e materializzazione | ms | 13,009 → 9,226 | 0.709× [0.709, 0.709] | 10,838 → 12,649 | 1.167× [1.167, 1.167] | 13,150 |
| Aperture durante scansione | µs | 319,125 → 331,667 | 1.039× [1.039, 1.039] | 245,875 → 285,125 | 1.160× [1.160, 1.160] | 600,209 |
| Durata totale della scansione | ms | 16,219 → 11,559 | 0.713× [0.713, 0.713] | 13,919 → 15,750 | 1.132× [1.132, 1.132] | 16,895 |
| Preparazione | ms | 11,073 → 14,507 | 1.310× [1.310, 1.310] | 11,287 → 13,716 | 1.215× [1.215, 1.215] | 8,824 |
| Verifica dei risultati | ms | 2,803 → 1,952 | 0.697× [0.697, 0.697] | 2,747 → 2,732 | 0.995× [0.995, 0.995] | 2,666 |
| Durata totale del carico | ms | 174,877 → 154,220 | 0.882× [0.882, 0.882] | 143,227 → 169,468 | 1.183× [1.183, 1.183] | 207,777 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | MiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 36,219 → 36,219 | 1.000× [1.000, 1.000] | 36,281 → 36,281 | 1.000× [1.000, 1.000] | 32,133 |
| File principale | MiB | 36,219 → 36,219 | 1.000× [1.000, 1.000] | 36,281 → 36,281 | 1.000× [1.000, 1.000] | 32,133 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,873 → 3,873 | 1.000× [1.000, 1.000] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Potenza media attribuita | W | 0,4418 → 0,6031 | 1.365× [1.365, 1.365] | 0,5997 → 0,5303 | 0.884× [0.884, 0.884] | 1,1204 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 51 → 53 | 1.039× [1.039, 1.039] | 62 → 60 | 0.968× [0.968, 0.968] | 31 |
| CPU totale per riga logica del carico | ns/riga | 488.066,41 → 434.832,03 | 0.891× [0.891, 0.891] | 351.792,97 → 459.554,69 | 1.306× [1.306, 1.306] | 718.296,88 |
| CPU di sistema | ms | 80,570 → 69,964 | 0.868× [0.868, 0.868] | 49,240 → 74,872 | 1.521× [1.521, 1.521] | 160,102 |
| CPU totale | ms | 124,945 → 111,317 | 0.891× [0.891, 0.891] | 90,059 → 117,646 | 1.306× [1.306, 1.306] | 183,884 |
| CPU utente | ms | 44,375 → 41,353 | 0.932× [0.932, 0.932] | 40,819 → 42,774 | 1.048× [1.048, 1.048] | 23,782 |
| Occupazione CPU del processo | % | 71,45 → 72,18 | 1.010× [1.010, 1.010] | 62,88 → 69,42 | 1.104× [1.104, 1.104] | 88,50 |
| RSS corrente a fine telemetria | MiB | 56,531 → 55,562 | 0.983× [0.983, 0.983] | 55,766 → 55,594 | 0.997× [0.997, 0.997] | 45,281 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 140,430 → 140,430 | 1.000× [1.000, 1.000] | 140,523 → 140,523 | 1.000× [1.000, 1.000] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 803,019 → 910,579 | 1.134× [1.134, 1.134] | 981,124 → 829,205 | 0.845× [0.845, 0.845] | 313,475 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,472 → 2,976 | 1.204× [1.204, 1.204] | 2,749 → 2,876 | 1.046× [1.046, 1.046] | 7,449 |
| Energia attribuita | mJ | 77,257 → 93,003 | 1.204× [1.204, 1.204] | 85,898 → 89,872 | 1.046× [1.046, 1.046] | 232,797 |
| Energia attribuita per riga logica del carico | nJ/riga | 301.785,58 → 363.292,46 | 1.204× [1.204, 1.204] | 335.539,61 → 351.061,12 | 1.046× [1.046, 1.046] | 909.361,79 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.273 → 3.212 | 0.981× [0.981, 0.981] | 3.224 → 3.215 | 0.997× [0.997, 0.997] | 2.563 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 56,531 → 55,562 | 0.983× [0.983, 0.983] | 55,766 → 55,594 | 0.997× [0.997, 0.997] | 45,297 |
| Intervallo wall della telemetria | ms | 174,877 → 154,220 | 0.882× [0.882, 0.882] | 143,227 → 169,468 | 1.183× [1.183, 1.183] | 207,777 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 3,211 → 3,238 | 1.009× [1.009, 1.009] | 3,735 → 6,199 | 1.660× [1.660, 1.660] | 3,010 |
| Consolidamento | ms | 0 → 0 | — | 360,866 → 413,754 | 1.147× [1.147, 1.147] | 0 |
| Caricamento SQL | s | 0,884 → 0,885 | 1.001× [1.001, 1.001] | 0,881 → 0,888 | 1.008× [1.008, 1.008] | 3,284 |
| Durata totale del caricamento | s | 4,507 → 4,559 | 1.012× [1.012, 1.012] | 5,369 → 7,949 | 1.481× [1.481, 1.481] | 6,623 |
| Lettura del payload logico | GiB/s | 3,252 → 3,394 | 1.044× [1.044, 1.044] | 3,990 → 3,464 | 0.868× [0.868, 0.868] | 3,313 |
| Lettura logica con aperture e verifica | GiB/s | 2,486 → 2,586 | 1.040× [1.040, 1.040] | 3,039 → 2,647 | 0.871× [0.871, 0.871] | 2,444 |
| Scansione e materializzazione | ms | 307,516 → 294,676 | 0.958× [0.958, 0.958] | 250,599 → 288,704 | 1.152× [1.152, 1.152] | 301,838 |
| Aperture durante scansione | ms | 8,858 → 8,567 | 0.967× [0.967, 0.967] | 7,661 → 8,400 | 1.096× [1.096, 1.096] | 15,823 |
| Durata totale della scansione | ms | 402,279 → 386,738 | 0.961× [0.961, 0.961] | 329,074 → 377,727 | 1.148× [1.148, 1.148] | 409,196 |
| Preparazione | ms | 410,367 → 433,860 | 1.057× [1.057, 1.057] | 389,819 → 446,692 | 1.146× [1.146, 1.146] | 313,681 |
| Verifica dei risultati | ms | 83,527 → 81,260 | 0.973× [0.973, 0.973] | 69,306 → 78,406 | 1.131× [1.131, 1.131] | 79,091 |
| Durata totale del carico | s | 4,910 → 4,946 | 1.007× [1.007, 1.007] | 5,698 → 8,327 | 1.461× [1.461, 1.461] | 7,032 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | GiB | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,134 → 1,134 | 1.000× [1.000, 1.000] | 1,004 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,134 → 1,134 | 1.000× [1.000, 1.000] | 1,004 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,873 → 3,870 | 0.999× [0.999, 0.999] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,387 | 0.999× [0.999, 0.999] | 2,035 |
| Potenza media attribuita | W | 0,5570 → 0,5489 | 0.985× [0.985, 0.985] | 0,4783 → 0,3301 | 0.690× [0.690, 0.690] | 1,0224 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.742 → 1.666 | 0.956× [0.956, 0.956] | 2.036 → 2.041 | 1.002× [1.002, 1.002] | 1.101 |
| CPU totale per riga logica del carico | ns/riga | 420.939,33 → 413.803,22 | 0.983× [0.983, 0.983] | 414.394,53 → 425.488,89 | 1.027× [1.027, 1.027] | 695.781,74 |
| CPU di sistema | s | 2,118 → 2,069 | 0.977× [0.977, 0.977] | 2,080 → 2,158 | 1.038× [1.038, 1.038] | 4,978 |
| CPU totale | s | 3,448 → 3,390 | 0.983× [0.983, 0.983] | 3,395 → 3,486 | 1.027× [1.027, 1.027] | 5,700 |
| CPU utente | s | 1,330 → 1,321 | 0.993× [0.993, 0.993] | 1,315 → 1,327 | 1.009× [1.009, 1.009] | 0,722 |
| Occupazione CPU del processo | % | 70,24 → 68,54 | 0.976× [0.976, 0.976] | 59,58 → 41,86 | 0.703× [0.703, 0.703] | 81,05 |
| RSS corrente a fine telemetria | MiB | 56,750 → 56,609 | 0.998× [0.998, 0.998] | 56,625 → 56,391 | 0.996× [0.996, 0.996] | 46,469 |
| Byte letti attribuiti dal sistema | KiB | 284 → 8 | 0.028× [0.028, 0.028] | 28 → 4 | 0.143× [0.143, 0.143] | 160 |
| Velocità di lettura attribuita | KiB/s | 57,846 → 1,617 | 0.028× [0.028, 0.028] | 4,914 → 0,480 | 0.098× [0.098, 0.098] | 22,752 |
| Byte scritti attribuiti dal sistema | GiB | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,387 | 0.999× [0.999, 0.999] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 915,301 → 908,572 | 0.993× [0.993, 0.993] | 789,172 → 539,521 | 0.684× [0.684, 0.684] | 296,384 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,735 → 2,715 | 0.993× [0.993, 0.993] | 2,725 → 2,749 | 1.009× [1.009, 1.009] | 7,190 |
| Energia attribuita | J | 2,735 → 2,715 | 0.993× [0.993, 0.993] | 2,725 → 2,749 | 1.009× [1.009, 1.009] | 7,190 |
| Energia attribuita per riga logica del carico | nJ/riga | 333.808,52 → 331.385,77 | 0.993× [0.993, 0.993] | 332.695,31 → 335.568,25 | 1.009× [1.009, 1.009] | 877.690,66 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.287 → 3.279 | 0.998× [0.998, 0.998] | 3.279 → 3.265 | 0.996× [0.996, 0.996] | 2.918 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 7 |
| Picco RSS del processo a fine telemetria | MiB | 56,750 → 56,609 | 0.998× [0.998, 0.998] | 56,625 → 56,391 | 0.996× [0.996, 0.996] | 46,484 |
| Intervallo wall della telemetria | s | 4,910 → 4,946 | 1.007× [1.007, 1.007] | 5,698 → 8,327 | 1.461× [1.461, 1.461] | 7,032 |


## Pubblicazione raggruppata di UPDATE e DELETE sulla stessa tabella

Una tabella di tre BIGINT, 32 mutazioni alternate DELETE e UPDATE su intervalli disgiunti di sei chiavi (tre presenti e tre assenti), 3 ripetizioni appaiate.
La tabella riporta le mediane delle osservazioni e dei quantili calcolati per ripetizione.
I retry sono serializzati e misurati dopo il completamento di tutti i primi tentativi.
I writer alternano DELETE e UPDATE. Lo scenario stale inserisce e cancella una riga indipendente
dopo ogni tornata di preparazione, prima del commit. Il riferimento usa il proprio gate di scrittura
seriale; le mutazioni e gli oracoli restano equivalenti. Le misure iniziano su catalogo riaperto e
comprendono la preparazione, le mutazioni strutturali, l'acknowledgement e il checkpoint finale.
I profili native mantengono il default durevole dei piccoli checkpoint. Automatico, individuale ed esplicito selezionano la sola ammissione del gruppo.
RSS di picco del processo fino al checkpoint, inclusa la costruzione del fixture; la verifica completa
della tabella avviene fuori dal tempo misurato e viene ripetuta dopo riapertura.

| Righe | Writer | Scenario | Profilo | Submission→ack P50 (ms) | Commit P95 (ms) | Mutazioni/s prima del checkpoint | Mutazioni/s completi | Checkpoint (ms) | RSS picco (MiB) | Conflitti | Generazioni principali | WAL pre-checkpoint (KiB) |
| ---: | ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10000 | 1 | steady | prior-ordinary | 3.758 | 14.025 | 201.57 | 188.79 | 9.832 | 10.33 | 0 | 32 | 320.00 |
| 10000 | 1 | steady | candidate-automatic | 3.835 | 14.680 | 194.25 | 182.36 | 10.872 | 10.38 | 0 | 32 | 320.00 |
| 10000 | 1 | steady | candidate-ordinary | 3.844 | 13.849 | 200.33 | 187.55 | 10.830 | 10.45 | 0 | 32 | 320.00 |
| 10000 | 1 | steady | candidate-explicit | 3.903 | 14.849 | 185.22 | 174.32 | 10.841 | 10.47 | 0 | 32 | 320.00 |
| 10000 | 1 | steady | reference | 3.970 | 4.058 | 257.86 | 251.08 | 3.337 | 7.11 | 0 | — | 132.80 |
| 10000 | 1 | stale | prior-ordinary | 5.004 | 16.847 | 55.69 | 54.65 | 10.921 | 10.64 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | candidate-automatic | 4.994 | 15.982 | 55.98 | 55.02 | 10.944 | 10.73 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | candidate-ordinary | 5.016 | 15.982 | 56.06 | 54.93 | 9.839 | 10.70 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | candidate-explicit | 4.947 | 15.871 | 56.65 | 55.58 | 10.823 | 10.73 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | reference | 3.949 | 4.044 | 87.61 | 86.44 | 4.862 | 7.06 | 0 | — | 390.30 |
| 10000 | 2 | steady | prior-ordinary | 8.670 | 19.606 | 178.05 | 168.76 | 11.773 | 10.47 | 0 | 32 | 320.00 |
| 10000 | 2 | steady | candidate-automatic | 4.433 | 14.753 | 340.85 | 303.04 | 10.796 | 10.67 | 0 | 16 | 256.00 |
| 10000 | 2 | steady | candidate-ordinary | 8.775 | 19.609 | 182.72 | 170.47 | 10.857 | 10.52 | 0 | 32 | 320.00 |
| 10000 | 2 | steady | candidate-explicit | 3.868 | 14.797 | 352.55 | 318.04 | 9.902 | 10.34 | 0 | 16 | 256.00 |
| 10000 | 2 | steady | reference | 7.154 | 4.016 | 260.12 | 253.21 | 3.228 | 7.16 | 0 | — | 132.80 |
| 10000 | 2 | stale | prior-ordinary | 9.985 | 21.032 | 81.89 | 80.48 | 6.729 | 10.75 | 0 | 32 | 32.00 |
| 10000 | 2 | stale | candidate-automatic | 5.091 | 18.039 | 107.09 | 103.37 | 10.830 | 10.97 | 0 | 16 | 192.00 |
| 10000 | 2 | stale | candidate-ordinary | 9.972 | 20.945 | 83.84 | 82.36 | 6.656 | 10.77 | 0 | 32 | 32.00 |
| 10000 | 2 | stale | candidate-explicit | 6.036 | 18.020 | 104.96 | 101.06 | 11.762 | 11.00 | 0 | 16 | 192.00 |
| 10000 | 2 | stale | reference | 7.912 | 4.010 | 130.68 | 128.47 | 3.565 | 7.22 | 0 | — | 261.55 |
| 10000 | 4 | steady | prior-ordinary | 18.304 | 29.263 | 173.15 | 165.27 | 9.635 | 10.69 | 0 | 32 | 320.00 |
| 10000 | 4 | steady | candidate-automatic | 5.268 | 15.508 | 573.60 | 494.99 | 10.676 | 10.59 | 0 | 8 | 448.00 |
| 10000 | 4 | steady | candidate-ordinary | 17.458 | 27.494 | 184.20 | 174.38 | 9.759 | 10.81 | 0 | 32 | 320.00 |
| 10000 | 4 | steady | candidate-explicit | 5.227 | 15.492 | 583.23 | 487.93 | 9.891 | 10.44 | 0 | 8 | 448.00 |
| 10000 | 4 | steady | reference | 15.971 | 4.899 | 242.63 | 230.53 | 3.131 | 7.42 | 0 | — | 132.80 |
| 10000 | 4 | stale | prior-ordinary | 21.965 | 31.075 | 106.05 | 103.38 | 7.590 | 10.97 | 0 | 32 | 32.00 |
| 10000 | 4 | stale | candidate-automatic | 6.960 | 8.905 | 197.58 | 186.32 | 9.732 | 11.25 | 0 | 8 | 352.00 |
| 10000 | 4 | stale | candidate-ordinary | 22.965 | 31.855 | 103.57 | 100.69 | 9.733 | 11.09 | 0 | 32 | 112.00 |
| 10000 | 4 | stale | candidate-explicit | 6.922 | 8.078 | 204.28 | 191.13 | 10.726 | 11.12 | 0 | 8 | 352.00 |
| 10000 | 4 | stale | reference | 15.984 | 4.076 | 165.25 | 160.99 | 5.106 | 7.44 | 0 | — | 197.18 |
| 10000 | 8 | steady | prior-ordinary | 46.005 | 46.532 | 175.02 | 164.45 | 11.709 | 11.20 | 0 | 32 | 320.00 |
| 10000 | 8 | steady | candidate-automatic | 5.016 | 5.888 | 1285.22 | 899.53 | 10.672 | 10.78 | 0 | 4 | 464.00 |
| 10000 | 8 | steady | candidate-ordinary | 46.013 | 48.934 | 174.16 | 164.49 | 11.364 | 11.36 | 0 | 32 | 320.00 |
| 10000 | 8 | steady | candidate-explicit | 5.021 | 5.801 | 1194.71 | 848.96 | 10.839 | 10.77 | 0 | 4 | 464.00 |
| 10000 | 8 | steady | reference | 30.920 | 4.008 | 250.61 | 241.63 | 3.837 | 7.77 | 0 | — | 132.80 |
| 10000 | 8 | stale | prior-ordinary | 50.133 | 50.909 | 132.87 | 126.20 | 12.591 | 11.56 | 0 | 32 | 320.00 |
| 10000 | 8 | stale | candidate-automatic | 8.919 | 9.062 | 377.81 | 334.97 | 10.827 | 11.00 | 0 | 4 | 368.00 |
| 10000 | 8 | stale | candidate-ordinary | 47.839 | 50.860 | 136.34 | 130.37 | 9.600 | 11.59 | 0 | 32 | 320.00 |
| 10000 | 8 | stale | candidate-explicit | 9.064 | 9.071 | 377.84 | 331.65 | 11.774 | 10.98 | 0 | 4 | 368.00 |
| 10000 | 8 | stale | reference | 32.002 | 4.069 | 196.90 | 192.34 | 3.849 | 7.75 | 0 | — | 164.99 |
| 100000 | 1 | steady | prior-ordinary | 3.871 | 15.868 | 169.13 | 160.63 | 10.862 | 14.22 | 0 | 32 | 320.00 |
| 100000 | 1 | steady | candidate-automatic | 3.880 | 15.885 | 181.51 | 170.94 | 10.901 | 14.39 | 0 | 32 | 320.00 |
| 100000 | 1 | steady | candidate-ordinary | 3.894 | 14.932 | 184.77 | 174.78 | 10.931 | 14.31 | 0 | 32 | 320.00 |
| 100000 | 1 | steady | candidate-explicit | 4.769 | 15.924 | 164.39 | 154.92 | 11.035 | 14.28 | 0 | 32 | 320.00 |
| 100000 | 1 | steady | reference | 3.972 | 4.053 | 260.24 | 251.47 | 4.220 | 8.91 | 0 | — | 128.78 |
| 100000 | 1 | stale | prior-ordinary | 4.940 | 15.879 | 56.11 | 54.97 | 11.823 | 14.72 | 0 | 32 | 224.00 |
| 100000 | 1 | stale | candidate-automatic | 4.994 | 17.009 | 53.15 | 52.20 | 10.839 | 14.91 | 0 | 32 | 224.00 |
| 100000 | 1 | stale | candidate-ordinary | 4.999 | 15.991 | 54.60 | 53.59 | 10.960 | 14.89 | 0 | 32 | 224.00 |
| 100000 | 1 | stale | candidate-explicit | 5.020 | 15.990 | 52.36 | 51.36 | 10.960 | 14.91 | 0 | 32 | 224.00 |
| 100000 | 1 | stale | reference | 3.937 | 4.002 | 90.38 | 88.86 | 5.944 | 8.84 | 0 | — | 394.33 |
| 100000 | 2 | steady | prior-ordinary | 8.821 | 19.771 | 158.71 | 149.92 | 10.970 | 14.34 | 0 | 32 | 320.00 |
| 100000 | 2 | steady | candidate-automatic | 4.722 | 15.667 | 313.14 | 268.14 | 10.896 | 14.45 | 0 | 16 | 256.00 |
| 100000 | 2 | steady | candidate-ordinary | 8.815 | 19.612 | 169.09 | 159.91 | 10.847 | 14.53 | 0 | 32 | 320.00 |
| 100000 | 2 | steady | candidate-explicit | 3.904 | 14.762 | 309.87 | 282.01 | 9.857 | 14.42 | 0 | 16 | 256.00 |
| 100000 | 2 | steady | reference | 7.079 | 4.246 | 264.93 | 254.22 | 5.082 | 8.86 | 0 | — | 128.78 |
| 100000 | 2 | stale | prior-ordinary | 9.932 | 20.034 | 78.80 | 77.65 | 7.748 | 14.80 | 0 | 32 | 32.00 |
| 100000 | 2 | stale | candidate-automatic | 5.021 | 17.973 | 102.83 | 99.03 | 11.843 | 15.06 | 0 | 16 | 224.00 |
| 100000 | 2 | stale | candidate-ordinary | 9.990 | 20.948 | 79.65 | 78.31 | 6.756 | 14.95 | 0 | 32 | 32.00 |
| 100000 | 2 | stale | candidate-explicit | 5.996 | 17.923 | 100.56 | 97.25 | 10.840 | 15.14 | 0 | 16 | 224.00 |
| 100000 | 2 | stale | reference | 7.128 | 4.005 | 132.90 | 130.54 | 5.425 | 8.97 | 0 | — | 265.58 |
| 100000 | 4 | steady | prior-ordinary | 18.563 | 30.533 | 151.50 | 144.07 | 11.792 | 14.59 | 0 | 32 | 320.00 |
| 100000 | 4 | steady | candidate-automatic | 4.512 | 15.523 | 530.61 | 449.85 | 10.772 | 14.59 | 0 | 8 | 448.00 |
| 100000 | 4 | steady | candidate-ordinary | 18.544 | 29.505 | 166.55 | 156.97 | 11.776 | 14.73 | 0 | 32 | 320.00 |
| 100000 | 4 | steady | candidate-explicit | 5.419 | 16.539 | 482.54 | 408.91 | 11.833 | 14.67 | 0 | 8 | 448.00 |
| 100000 | 4 | steady | reference | 13.997 | 4.021 | 270.10 | 261.12 | 4.037 | 9.11 | 0 | — | 128.78 |
| 100000 | 4 | stale | prior-ordinary | 18.987 | 28.061 | 106.61 | 104.22 | 6.877 | 14.95 | 0 | 32 | 48.00 |
| 100000 | 4 | stale | candidate-automatic | 6.186 | 7.023 | 191.30 | 179.66 | 10.844 | 14.91 | 0 | 8 | 384.00 |
| 100000 | 4 | stale | candidate-ordinary | 19.026 | 30.041 | 108.20 | 104.68 | 6.776 | 15.27 | 0 | 32 | 48.00 |
| 100000 | 4 | stale | candidate-explicit | 6.965 | 7.055 | 184.68 | 173.82 | 10.799 | 14.86 | 0 | 8 | 384.00 |
| 100000 | 4 | stale | reference | 13.993 | 4.010 | 184.29 | 178.99 | 5.035 | 9.14 | 0 | — | 201.20 |
| 100000 | 8 | steady | prior-ordinary | 45.003 | 46.038 | 159.03 | 151.57 | 10.779 | 15.17 | 0 | 32 | 320.00 |
| 100000 | 8 | steady | candidate-automatic | 6.077 | 17.138 | 698.89 | 603.54 | 6.835 | 14.95 | 0 | 4 | 208.00 |
| 100000 | 8 | steady | candidate-ordinary | 43.974 | 45.955 | 170.78 | 162.26 | 10.071 | 15.28 | 0 | 32 | 320.00 |
| 100000 | 8 | steady | candidate-explicit | 5.989 | 17.025 | 699.64 | 597.61 | 6.880 | 14.89 | 0 | 4 | 208.00 |
| 100000 | 8 | steady | reference | 31.920 | 4.196 | 243.93 | 235.46 | 4.714 | 9.55 | 0 | — | 128.78 |
| 100000 | 8 | stale | prior-ordinary | 48.988 | 49.917 | 123.44 | 118.47 | 10.834 | 15.42 | 0 | 32 | 320.00 |
| 100000 | 8 | stale | candidate-automatic | 8.952 | 18.944 | 307.65 | 276.18 | 11.689 | 15.22 | 0 | 4 | 288.00 |
| 100000 | 8 | stale | candidate-ordinary | 48.914 | 49.014 | 133.10 | 126.91 | 10.831 | 15.69 | 0 | 32 | 320.00 |
| 100000 | 8 | stale | candidate-explicit | 9.033 | 19.080 | 307.06 | 277.40 | 11.740 | 15.34 | 0 | 4 | 288.00 |
| 100000 | 8 | stale | reference | 29.973 | 4.032 | 209.36 | 202.82 | 4.923 | 9.53 | 0 | — | 160.97 |

Le generazioni delle mutazioni principali escludono le due mutazioni strutturali di ogni tornata stale. Il throughput
delle sole mutazioni principali comprende comunque quelle mutazioni; la tabella CSV riporta anche il throughput di
tutte le mutazioni. Le latenze per commit del riferimento e di GlifiStore hanno confini distinti
perché il riferimento esegue il proprio BEGIN/mutazione dentro l'attesa serializzata di submission.
Il rapporto appaiato usa ogni osservazione con la stessa coordinata e ripetizione.


## Checked projected dense ranges and independent JOIN pipelines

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
| 1000 | narrow | cold_ms | 0.34325 | 0.342167 | 0.076917 | 0.486542 | 0.480708 | 1.0318 | 1.0163 |
| 1000 | narrow | warm_ms | 0.037666 | 0.041125 | 0.029792 | 0.081917 | 0.082708 | 1.06528 | 1.01599 |
| 1000 | narrow | reopen_ms | 0.242417 | 0.236416 | 0.72275 | 0.241958 | 0.247791 | 0.975245 | 0.97646 |
| 1000 | narrow | peak_rss_mib | 7.40625 | 7.29688 | 6.54688 | 7.5625 | 7.65625 | 0.989384 | 0.987755 |
| 1000 | narrow | current_rss_mib | 7.40625 | 7.29688 | 6.54688 | 7.5625 | 7.65625 | 0.989384 | 0.987755 |
| 1000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | broad | cold_ms | 1.58629 | 0.599584 | 0.391584 | 0.741792 | 1.70933 | 0.352341 | 0.433966 |
| 1000 | broad | warm_ms | 1.09942 | 0.2755 | 0.305459 | 0.350042 | 1.16183 | 0.250588 | 0.297781 |
| 1000 | broad | reopen_ms | 0.282458 | 0.316792 | 0.714 | 0.2945 | 0.298375 | 1.12244 | 0.987013 |
| 1000 | broad | peak_rss_mib | 8.42188 | 7.89062 | 6.6875 | 8.15625 | 8.57812 | 0.940631 | 0.95082 |
| 1000 | broad | current_rss_mib | 8.42188 | 7.89062 | 6.6875 | 8.15625 | 8.57812 | 0.940631 | 0.95082 |
| 1000 | broad | disk_write_mib | 0.5 | 0 | 0 | 0 | 0.5 | 0 | 0 |
| 1000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | cold_ms | 0.354334 | 0.33725 | 0.078958 | 0.451125 | 0.462584 | 0.951786 | 0.995726 |
| 1000 | narrow_projected_join | warm_ms | 0.037834 | 0.038958 | 0.025916 | 0.057708 | 0.060833 | 1.02521 | 0.987115 |
| 1000 | narrow_projected_join | reopen_ms | 0.258583 | 0.25 | 0.750875 | 0.260417 | 0.276 | 0.966808 | 0.984168 |
| 1000 | narrow_projected_join | peak_rss_mib | 7.32812 | 7.23438 | 6.51562 | 7.46875 | 7.5625 | 0.985075 | 0.987603 |
| 1000 | narrow_projected_join | current_rss_mib | 7.32812 | 7.23438 | 6.51562 | 7.46875 | 7.5625 | 0.985075 | 0.987603 |
| 1000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | cold_ms | 0.24225 | 0.237625 | 0.045459 | 0.283375 | 0.297 | 0.963707 | 1.00126 |
| 1000 | narrow_ordered_projection | warm_ms | 0.018666 | 0.018625 | 0.014334 | 0.041667 | 0.041291 | 1.0163 | 1.01116 |
| 1000 | narrow_ordered_projection | reopen_ms | 0.250708 | 0.254958 | 0.813084 | 0.255916 | 0.2755 | 0.99142 | 0.956595 |
| 1000 | narrow_ordered_projection | peak_rss_mib | 6.90625 | 6.84375 | 6.5 | 7 | 7.0625 | 0.99095 | 0.99115 |
| 1000 | narrow_ordered_projection | current_rss_mib | 6.90625 | 6.84375 | 6.5 | 7 | 7.0625 | 0.99095 | 0.99115 |
| 1000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | cold_ms | 1.0375 | 1.05279 | 0.085792 | 1.49021 | 1.48646 | 1.03177 | 1.00252 |
| 10000 | narrow | warm_ms | 0.041375 | 0.042167 | 0.032041 | 0.08325 | 0.081583 | 1.02719 | 1.02911 |
| 10000 | narrow | reopen_ms | 0.290625 | 0.2785 | 0.810459 | 0.279041 | 0.283458 | 1.02837 | 1.01736 |
| 10000 | narrow | peak_rss_mib | 7.35938 | 7.34375 | 6.53125 | 7.5625 | 7.64062 | 0.993658 | 0.985743 |
| 10000 | narrow | current_rss_mib | 7.35938 | 7.34375 | 6.53125 | 7.5625 | 7.64062 | 0.993658 | 0.985743 |
| 10000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | broad | cold_ms | 11.1557 | 5.73013 | 3.45754 | 6.78787 | 11.8689 | 0.522915 | 0.579142 |
| 10000 | broad | warm_ms | 9.95758 | 5.18908 | 2.98338 | 5.84796 | 10.6535 | 0.527185 | 0.554342 |
| 10000 | broad | reopen_ms | 0.340541 | 0.301208 | 0.813375 | 0.353041 | 0.35125 | 0.956332 | 1.0051 |
| 10000 | broad | peak_rss_mib | 9.42188 | 8.92188 | 8.20312 | 9.1875 | 9.70312 | 0.946932 | 0.94686 |
| 10000 | broad | current_rss_mib | 9.42188 | 8.92188 | 8.20312 | 9.1875 | 9.70312 | 0.946932 | 0.94686 |
| 10000 | broad | disk_write_mib | 10.2812 | 4.9375 | 0 | 4.9375 | 10.2812 | 0.480243 | 0.480243 |
| 10000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | cold_ms | 0.900417 | 0.88175 | 0.073417 | 1.14217 | 1.16158 | 0.979268 | 0.992539 |
| 10000 | narrow_projected_join | warm_ms | 0.036209 | 0.036625 | 0.028875 | 0.060833 | 0.058042 | 1.00342 | 1.03824 |
| 10000 | narrow_projected_join | reopen_ms | 0.240791 | 0.236417 | 0.7045 | 0.238459 | 0.240333 | 0.963321 | 1.00658 |
| 10000 | narrow_projected_join | peak_rss_mib | 7.35938 | 7.28125 | 6.51562 | 7.51562 | 7.5625 | 0.989384 | 0.993802 |
| 10000 | narrow_projected_join | current_rss_mib | 7.35938 | 7.28125 | 6.51562 | 7.51562 | 7.5625 | 0.989384 | 0.993802 |
| 10000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | cold_ms | 0.840958 | 0.864792 | 0.040708 | 1.05517 | 1.01388 | 1.00069 | 0.980706 |
| 10000 | narrow_ordered_projection | warm_ms | 0.018584 | 0.0195 | 0.017125 | 0.040958 | 0.041542 | 1.00674 | 0.985942 |
| 10000 | narrow_ordered_projection | reopen_ms | 0.2475 | 0.257791 | 0.778667 | 0.25875 | 0.246791 | 0.992431 | 1.00169 |
| 10000 | narrow_ordered_projection | peak_rss_mib | 6.92188 | 6.89062 | 6.5 | 7 | 7.09375 | 0.995485 | 0.986784 |
| 10000 | narrow_ordered_projection | current_rss_mib | 6.92188 | 6.89062 | 6.5 | 7 | 7.09375 | 0.995485 | 0.986784 |
| 10000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | cold_ms | 7.38017 | 7.40892 | 0.091291 | 10.8729 | 10.1398 | 1.01338 | 0.994337 |
| 100000 | narrow | warm_ms | 0.042917 | 0.042792 | 0.031125 | 0.085833 | 0.084125 | 0.998092 | 1.02331 |
| 100000 | narrow | reopen_ms | 0.284334 | 0.275166 | 0.829208 | 0.2875 | 0.299208 | 1.00809 | 0.9812 |
| 100000 | narrow | peak_rss_mib | 7.4375 | 7.35938 | 6.5625 | 7.60938 | 7.64062 | 0.989496 | 0.99591 |
| 100000 | narrow | current_rss_mib | 7.4375 | 7.35938 | 6.5625 | 7.60938 | 7.64062 | 0.989496 | 0.99591 |
| 100000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | broad | cold_ms | 89.4818 | 48.0829 | 33.3784 | 53.9045 | 90.7027 | 0.532932 | 0.594298 |
| 100000 | broad | warm_ms | 83.103 | 45.2459 | 30.43 | 50.5287 | 91.3686 | 0.54552 | 0.554241 |
| 100000 | broad | reopen_ms | 0.352709 | 0.350208 | 0.844042 | 0.372375 | 0.327292 | 0.992909 | 1.13864 |
| 100000 | broad | peak_rss_mib | 18.5156 | 17.9844 | 20.3906 | 18.3281 | 18.7188 | 0.970514 | 0.979132 |
| 100000 | broad | current_rss_mib | 18.5156 | 17.9844 | 20.3906 | 18.3281 | 18.7188 | 0.970514 | 0.979132 |
| 100000 | broad | disk_write_mib | 105.312 | 49.0938 | 0 | 49.0938 | 105.312 | 0.466172 | 0.466172 |
| 100000 | broad | disk_read_mib | 0 | 0 | 0 | 0.0078125 | 0.0234375 | — | 0.666667 |
| 100000 | narrow_projected_join | cold_ms | 6.72896 | 6.59892 | 0.078834 | 8.31733 | 8.23354 | 0.980674 | 1.01185 |
| 100000 | narrow_projected_join | warm_ms | 0.040208 | 0.039 | 0.02775 | 0.05875 | 0.059875 | 0.968912 | 1.02994 |
| 100000 | narrow_projected_join | reopen_ms | 0.246708 | 0.247 | 0.716459 | 0.250792 | 0.244917 | 0.98193 | 0.994436 |
| 100000 | narrow_projected_join | peak_rss_mib | 7.34375 | 7.34375 | 6.53125 | 7.51562 | 7.54688 | 1 | 0.995859 |
| 100000 | narrow_projected_join | current_rss_mib | 7.34375 | 7.34375 | 6.53125 | 7.51562 | 7.54688 | 1 | 0.995859 |
| 100000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | cold_ms | 7.28825 | 7.37737 | 0.05125 | 8.74967 | 9.05637 | 1.0101 | 0.974277 |
| 100000 | narrow_ordered_projection | warm_ms | 0.02025 | 0.0205 | 0.016333 | 0.044208 | 0.041291 | 1.01235 | 1.03967 |
| 100000 | narrow_ordered_projection | reopen_ms | 0.261166 | 0.2665 | 0.851292 | 0.284958 | 0.27975 | 1.03515 | 1.03172 |
| 100000 | narrow_ordered_projection | peak_rss_mib | 6.90625 | 6.875 | 6.5 | 7.01562 | 7.0625 | 0.995475 | 0.995565 |
| 100000 | narrow_ordered_projection | current_rss_mib | 6.90625 | 6.875 | 6.5 | 7.01562 | 7.0625 | 0.995475 | 0.995565 |
| 100000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |


## Checked BIGINT-pair index refinement, reopen profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

The original reopen profile issues no query after acknowledgement until the owner closes and reopens, with no untimed write admission before the measured UPDATE.

### 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 11.9243 | 12.9019 | 16.0274 | 1.0689 | 0.8325 |
| reopen_ms | 0.2123 | 0.2065 | 0.5145 | 1.0385 | 0.4327 |
| hit_us | 14.8125 | 14.7295 | 6.1040 | 0.9957 | 2.4130 |
| miss_ms | 0.0018 | 0.0019 | 0.0051 | 1.0342 | 0.3603 |
| first_miss_ms | 0.0753 | 0.0752 | 0.0055 | 1.0163 | 14.3333 |
| later_miss_us | 1.5000 | 1.5830 | 5.0000 | 1.0586 | 0.3025 |
| update_prepare_ms | 0.4951 | 0.2088 | 0.0181 | 0.4273 | 11.5846 |
| update_durable_ms | 15.6592 | 13.0370 | 13.2353 | 0.8995 | 0.9352 |
| delete_prepare_ms | 0.1131 | 0.1079 | 0.0138 | 0.9473 | 7.8484 |
| delete_durable_ms | 11.9321 | 11.7266 | 11.0239 | 0.9828 | 0.9766 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.6406 | 8.6250 | 7.0625 | 1.0000 | 1.2212 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

### 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 21.7560 | 21.8860 | 19.8381 | 1.0060 | 1.1021 |
| reopen_ms | 0.2212 | 0.2260 | 0.4443 | 0.9728 | 0.4789 |
| hit_us | 15.6250 | 15.1670 | 6.9580 | 0.9587 | 2.2195 |
| miss_ms | 0.0020 | 0.0020 | 0.0051 | 1.0629 | 0.3950 |
| first_miss_ms | 0.5911 | 0.5735 | 0.0055 | 0.9664 | 103.4825 |
| later_miss_us | 1.5830 | 1.6670 | 5.0000 | 1.0265 | 0.3416 |
| update_prepare_ms | 3.9390 | 0.8213 | 0.0153 | 0.2078 | 52.3156 |
| update_durable_ms | 15.5308 | 15.5685 | 11.1077 | 1.0040 | 1.4038 |
| delete_prepare_ms | 0.0992 | 0.1026 | 0.0206 | 1.1231 | 4.9738 |
| delete_durable_ms | 11.8830 | 11.9590 | 11.9095 | 1.0007 | 1.0042 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.5156 | 10.4688 | 7.4062 | 0.9985 | 1.4135 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

### 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 126.2352 | 111.7880 | 104.6122 | 0.8584 | 1.0686 |
| reopen_ms | 0.2725 | 0.2732 | 0.4918 | 0.9690 | 0.5266 |
| hit_us | 15.6875 | 15.5210 | 7.1460 | 0.9746 | 2.1195 |
| miss_ms | 0.0030 | 0.0027 | 0.0054 | 0.9580 | 0.4943 |
| first_miss_ms | 5.6735 | 5.7815 | 0.0072 | 1.0105 | 772.3536 |
| later_miss_us | 1.7080 | 1.7920 | 5.3340 | 0.9754 | 0.3308 |
| update_prepare_ms | 40.9556 | 7.1786 | 0.0173 | 0.1736 | 416.1497 |
| update_durable_ms | 29.3263 | 17.0701 | 15.5128 | 0.6854 | 1.1569 |
| delete_prepare_ms | 0.1010 | 0.1124 | 0.0208 | 1.1617 | 5.2489 |
| delete_durable_ms | 10.8990 | 10.9800 | 14.9431 | 0.9796 | 0.7406 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.3125 | 14.3594 | 9.5312 | 1.0033 | 1.5066 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

### 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 792.0725 | 803.5225 | 713.0566 | 1.0190 | 1.1192 |
| reopen_ms | 0.2916 | 0.3011 | 0.6254 | 1.1301 | 0.4814 |
| hit_us | 20.2915 | 20.1455 | 7.5835 | 1.0083 | 2.6565 |
| miss_ms | 0.0078 | 0.0079 | 0.0050 | 1.0261 | 1.5750 |
| first_miss_ms | 60.2991 | 57.4958 | 0.0057 | 0.9535 | 10,042.8592 |
| later_miss_us | 1.9590 | 1.8330 | 5.0000 | 0.9148 | 0.3696 |
| update_prepare_ms | 475.1786 | 72.7820 | 0.0217 | 0.1532 | 3,424.1723 |
| update_durable_ms | 16.9601 | 16.5064 | 11.9800 | 0.9733 | 1.3740 |
| delete_prepare_ms | 0.1238 | 0.1224 | 0.0203 | 0.9892 | 6.0432 |
| delete_durable_ms | 10.9490 | 9.9955 | 10.0140 | 0.9265 | 0.9983 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.3438 | 14.3906 | 9.5312 | 1.0033 | 1.5082 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).


## Checked BIGINT-pair index refinement, retained-checkpoint profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

After reopening and completing the original read probes, a transaction executes an exact missing-pair DELETE and rolls back. That separate setup latency includes checkpoint admission and the absent mutation. The subsequent timed successful mutations reuse the retained owner, with unchanged persistent extent before their start. Compare within this profile.

### 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 0.4640 | 0.1698 | 0.0117 | 0.3669 | 14.9371 |
| load_ms | 11.9285 | 10.9697 | 12.1190 | 0.9251 | 0.9791 |
| reopen_ms | 0.2188 | 0.2100 | 0.4510 | 0.9602 | 0.4632 |
| hit_us | 14.6045 | 14.5415 | 5.8120 | 0.9957 | 2.5020 |
| miss_ms | 0.0018 | 0.0018 | 0.0050 | 1.0474 | 0.3644 |
| first_miss_ms | 0.0826 | 0.0778 | 0.0052 | 0.9744 | 15.0000 |
| later_miss_us | 1.4580 | 1.5830 | 4.8750 | 1.0553 | 0.3247 |
| update_prepare_ms | 0.0646 | 0.0621 | 0.0163 | 0.9498 | 3.8135 |
| update_durable_ms | 11.3737 | 11.6545 | 10.9869 | 1.0343 | 1.0608 |
| delete_prepare_ms | 0.0915 | 0.0937 | 0.0196 | 1.0396 | 4.8554 |
| delete_durable_ms | 9.9038 | 9.9627 | 11.8325 | 1.1116 | 0.9081 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.6406 | 8.6406 | 7.0625 | 0.9964 | 1.2181 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

### 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 3.8379 | 0.7861 | 0.0135 | 0.2048 | 55.9648 |
| load_ms | 20.8658 | 20.9570 | 16.8870 | 1.0044 | 1.2410 |
| reopen_ms | 0.2126 | 0.2057 | 0.4333 | 0.9675 | 0.4943 |
| hit_us | 16.2085 | 15.5625 | 7.3335 | 0.9782 | 2.1970 |
| miss_ms | 0.0020 | 0.0020 | 0.0050 | 1.0441 | 0.4017 |
| first_miss_ms | 0.6085 | 0.6091 | 0.0055 | 1.0081 | 109.9107 |
| later_miss_us | 1.7080 | 1.5840 | 5.0000 | 1.0273 | 0.3166 |
| update_prepare_ms | 0.0619 | 0.0616 | 0.0178 | 0.9979 | 3.4613 |
| update_durable_ms | 12.3977 | 11.4551 | 11.0297 | 0.9240 | 1.1371 |
| delete_prepare_ms | 0.0948 | 0.0937 | 0.0135 | 1.0312 | 6.5137 |
| delete_durable_ms | 10.0260 | 8.9825 | 11.0360 | 0.7691 | 0.8139 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.4844 | 10.4844 | 7.4219 | 1.0000 | 1.4126 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

### 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 41.2752 | 7.3553 | 0.0131 | 0.1833 | 585.9703 |
| load_ms | 102.2485 | 100.1935 | 77.5357 | 1.0134 | 1.3442 |
| reopen_ms | 0.2717 | 0.2811 | 0.4680 | 1.0486 | 0.6214 |
| hit_us | 15.4165 | 15.1465 | 7.0625 | 0.9892 | 2.1638 |
| miss_ms | 0.0026 | 0.0035 | 0.0051 | 1.2943 | 0.6871 |
| first_miss_ms | 5.8683 | 5.9414 | 0.0080 | 1.0125 | 746.5030 |
| later_miss_us | 1.5830 | 1.9160 | 4.9170 | 1.1113 | 0.3897 |
| update_prepare_ms | 0.0661 | 0.0658 | 0.0173 | 1.0183 | 3.8844 |
| update_durable_ms | 15.2145 | 15.3727 | 9.8683 | 1.0120 | 1.5046 |
| delete_prepare_ms | 0.0954 | 0.0833 | 0.0198 | 0.8498 | 4.4278 |
| delete_durable_ms | 9.8771 | 10.0203 | 10.9959 | 1.0145 | 0.9113 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.2812 | 14.3750 | 9.5156 | 1.0066 | 1.5107 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

### 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 474.3888 | 70.9223 | 0.0120 | 0.1495 | 5,849.2577 |
| load_ms | 810.7733 | 804.9689 | 711.2848 | 1.0010 | 1.1238 |
| reopen_ms | 0.2970 | 0.2557 | 0.5611 | 0.7940 | 0.4558 |
| hit_us | 20.7705 | 20.2295 | 7.2915 | 0.9779 | 2.7744 |
| miss_ms | 0.0108 | 0.0086 | 0.0051 | 0.8344 | 1.6748 |
| first_miss_ms | 62.2169 | 57.5813 | 0.0057 | 0.9304 | 10,236.6816 |
| later_miss_us | 2.0830 | 2.0420 | 5.0000 | 0.9803 | 0.4050 |
| update_prepare_ms | 0.1050 | 0.0971 | 0.0183 | 0.9747 | 5.2978 |
| update_durable_ms | 15.9888 | 15.7387 | 12.2226 | 0.9468 | 1.3442 |
| delete_prepare_ms | 0.1034 | 0.1089 | 0.0237 | 1.0635 | 4.5923 |
| delete_durable_ms | 11.7325 | 12.8569 | 10.9445 | 1.1526 | 1.2492 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.3438 | 14.3750 | 9.5312 | 1.0011 | 1.5066 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-summary.csv) · [Commands](pair-retained-checkpoint-commands.jsonl) · [Environment](pair-retained-checkpoint-environment.json).


## Checked dense row-page reclamation

24 accepted native observations at four scales with thirty columns, three alternating paired processes per scale.
Each pair starts as byte-identical copies of the prior checkpointed seed. The first maintenance reclaims unreachable pages from a deleted overflow table. A point UPDATE of the measured table changes one exact cell with an older snapshot pinned. Maintenance must reject while that snapshot remains live, and releasing it permits the second reclamation. A disjoint 1-MiB INSERT follows and creates the third reclamation boundary. Each timed successful maintenance includes its explicit durable checkpoint. UPDATE, pinned read, transaction release and INSERT are outside these intervals. Every cell and the disjoint payload is checked after reopen, and exact final main bytes, extents, reclaimed counts and empty sidecar must match the predecessor for every paired observation.
The pinned control measures the rejected operation alone. Attributed I/O and peak process RSS retain native counter scope; RSS accumulates earlier process work. The native reader-count witness is separate instrumented evidence. The two arms use identical single-writer group-disabled preferences. The comparison reference is the exact prior engine, since the current operation has its own page-credit and snapshot contract.

| Rows | Cold prior (ms) | Cold candidate (ms) | Same-table prior (ms) | Same-table candidate (ms) | Disjoint prior (ms) | Disjoint candidate (ms) | Reclaimed cold / same / disjoint |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 128 | 17.995 | 23.416 | 12.617 | 12.860 | 14.545 | 14.868 | 255/2/72 |
| 10,000 | 25.419 | 21.447 | 15.926 | 13.034 | 13.532 | 13.615 | 255/2/72 |
| 100,000 | 59.536 | 28.839 | 47.638 | 13.921 | 14.718 | 13.739 | 255/2/72 |
| 999,999 | 399.392 | 101.761 | 375.237 | 44.783 | 14.589 | 12.653 | 255/2/72 |

### 128 rows

| Boundary | Metric | Unit | Prior | Candidate | Paired candidate/prior [min, max] |
| --- | --- | --- | ---: | ---: | ---: |
| Cold census | wall_ns | ms | 17.995 | 23.416 | 1.310 [0.974, 1.472] |
| Cold census | cpu_total_ns | ms | 3.363 | 3.878 | 1.297 [0.905, 1.309] |
| Cold census | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| Cold census | disk_write_bytes | MiB | 8.023 | 8.023 | 1.000 [1.000, 1.000] |
| Cold census | peak_rss_bytes | MiB | 10.219 | 10.141 | 0.992 [0.991, 0.994] |
| After same-table point UPDATE | wall_ns | ms | 12.617 | 12.860 | 1.004 [0.944, 1.063] |
| After same-table point UPDATE | cpu_total_ns | ms | 1.236 | 1.300 | 1.052 [0.914, 1.091] |
| After same-table point UPDATE | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After same-table point UPDATE | disk_write_bytes | MiB | 0.066 | 0.066 | 1.000 [1.000, 1.000] |
| After same-table point UPDATE | peak_rss_bytes | MiB | 11.516 | 11.438 | 0.993 [0.992, 0.997] |
| After disjoint INSERT | wall_ns | ms | 14.545 | 14.868 | 1.008 [0.719, 1.058] |
| After disjoint INSERT | cpu_total_ns | ms | 2.189 | 2.320 | 0.980 [0.966, 1.260] |
| After disjoint INSERT | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After disjoint INSERT | disk_write_bytes | MiB | 2.301 | 2.301 | 1.000 [1.000, 1.000] |
| After disjoint INSERT | peak_rss_bytes | MiB | 18.766 | 18.672 | 0.995 [0.994, 0.998] |
| Pinned-snapshot rejection | pinned_reject_ns | µs | 6.125 | 1.750 | 0.372 [0.272, 0.589] |

### 10,000 rows

| Boundary | Metric | Unit | Prior | Candidate | Paired candidate/prior [min, max] |
| --- | --- | --- | ---: | ---: | ---: |
| Cold census | wall_ns | ms | 25.419 | 21.447 | 0.844 [0.772, 0.989] |
| Cold census | cpu_total_ns | ms | 7.117 | 3.527 | 0.484 [0.470, 0.573] |
| Cold census | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| Cold census | disk_write_bytes | MiB | 8.023 | 8.023 | 1.000 [1.000, 1.000] |
| Cold census | peak_rss_bytes | MiB | 10.297 | 10.188 | 0.989 [0.989, 0.992] |
| After same-table point UPDATE | wall_ns | ms | 15.926 | 13.034 | 0.821 [0.699, 0.822] |
| After same-table point UPDATE | cpu_total_ns | ms | 4.860 | 1.437 | 0.296 [0.253, 0.355] |
| After same-table point UPDATE | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After same-table point UPDATE | disk_write_bytes | MiB | 0.066 | 0.066 | 1.000 [1.000, 1.000] |
| After same-table point UPDATE | peak_rss_bytes | MiB | 11.641 | 11.594 | 0.995 [0.993, 0.999] |
| After disjoint INSERT | wall_ns | ms | 13.532 | 13.615 | 1.006 [0.817, 1.226] |
| After disjoint INSERT | cpu_total_ns | ms | 2.025 | 1.864 | 0.926 [0.803, 1.083] |
| After disjoint INSERT | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After disjoint INSERT | disk_write_bytes | MiB | 2.301 | 2.301 | 1.000 [1.000, 1.000] |
| After disjoint INSERT | peak_rss_bytes | MiB | 18.906 | 18.828 | 0.998 [0.995, 0.998] |
| Pinned-snapshot rejection | pinned_reject_ns | µs | 1.417 | 1.334 | 0.941 [0.676, 1.029] |

### 100,000 rows

| Boundary | Metric | Unit | Prior | Candidate | Paired candidate/prior [min, max] |
| --- | --- | --- | ---: | ---: | ---: |
| Cold census | wall_ns | ms | 59.536 | 28.839 | 0.484 [0.479, 0.498] |
| Cold census | cpu_total_ns | ms | 40.887 | 10.945 | 0.262 [0.236, 0.268] |
| Cold census | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| Cold census | disk_write_bytes | MiB | 8.023 | 8.023 | 1.000 [1.000, 1.000] |
| Cold census | peak_rss_bytes | MiB | 10.297 | 10.328 | 1.003 [1.002, 1.005] |
| After same-table point UPDATE | wall_ns | ms | 47.638 | 13.921 | 0.303 [0.291, 0.324] |
| After same-table point UPDATE | cpu_total_ns | ms | 36.972 | 4.060 | 0.110 [0.105, 0.111] |
| After same-table point UPDATE | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After same-table point UPDATE | disk_write_bytes | MiB | 0.066 | 0.066 | 1.000 [1.000, 1.000] |
| After same-table point UPDATE | peak_rss_bytes | MiB | 11.609 | 11.734 | 1.011 [1.005, 1.012] |
| After disjoint INSERT | wall_ns | ms | 14.718 | 13.739 | 1.005 [0.819, 1.052] |
| After disjoint INSERT | cpu_total_ns | ms | 2.102 | 2.001 | 0.963 [0.812, 0.969] |
| After disjoint INSERT | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After disjoint INSERT | disk_write_bytes | MiB | 2.301 | 2.301 | 1.000 [1.000, 1.000] |
| After disjoint INSERT | peak_rss_bytes | MiB | 18.906 | 18.984 | 1.004 [1.002, 1.007] |
| Pinned-snapshot rejection | pinned_reject_ns | µs | 1.542 | 1.583 | 1.027 [1.026, 1.091] |

### 999,999 rows

| Boundary | Metric | Unit | Prior | Candidate | Paired candidate/prior [min, max] |
| --- | --- | --- | ---: | ---: | ---: |
| Cold census | wall_ns | ms | 399.392 | 101.761 | 0.255 [0.234, 0.256] |
| Cold census | cpu_total_ns | ms | 382.080 | 81.691 | 0.214 [0.199, 0.216] |
| Cold census | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| Cold census | disk_write_bytes | MiB | 8.023 | 8.023 | 1.000 [1.000, 1.000] |
| Cold census | peak_rss_bytes | MiB | 10.359 | 11.750 | 1.134 [1.134, 1.136] |
| After same-table point UPDATE | wall_ns | ms | 375.237 | 44.783 | 0.119 [0.108, 0.120] |
| After same-table point UPDATE | cpu_total_ns | ms | 363.253 | 33.991 | 0.094 [0.082, 0.094] |
| After same-table point UPDATE | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After same-table point UPDATE | disk_write_bytes | MiB | 0.066 | 0.066 | 1.000 [1.000, 1.000] |
| After same-table point UPDATE | peak_rss_bytes | MiB | 11.734 | 13.156 | 1.123 [1.120, 1.125] |
| After disjoint INSERT | wall_ns | ms | 14.589 | 12.653 | 0.929 [0.681, 0.933] |
| After disjoint INSERT | cpu_total_ns | ms | 2.143 | 2.187 | 1.021 [0.879, 1.054] |
| After disjoint INSERT | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After disjoint INSERT | disk_write_bytes | MiB | 2.312 | 2.301 | 0.995 [0.995, 0.995] |
| After disjoint INSERT | peak_rss_bytes | MiB | 18.969 | 20.375 | 1.074 [1.073, 1.075] |
| Pinned-snapshot rejection | pinned_reject_ns | µs | 1.750 | 2.500 | 1.429 [1.167, 1.794] |

[Accepted raw observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-summary.csv) · [Commands](dense-reclamation-commands.jsonl) · [Environment](dense-reclamation-environment.json).

The [additional small-control diagnostic](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-small-results.md) retains eight independent observations in four alternating 128-row pairs. They reproduce the exact selected address and pinned snapshot contract, with a cold wall-time median paired ratio of 1.124 and unchanged attributed write bytes. The original 1.310 cold control remains visible above.


## Diagnostic alternating 128-row reclamation pairs

Eight further accepted native observations at 128 rows by thirty columns, four alternating prior/candidate pairs. The exact same probes were used. A fresh seed was regenerated by the exact prior binary with identical logical values and file geometry. Each pair starts from byte-identical copies of that seed, verifies the pinned-snapshot rejection, every reopened value, identical reclaimed counts, canonical final main bytes and empty sidecar. Diagnostic timings stay separate from the primary 24-observation population.

| Boundary | Metric | Unit | Prior | Candidate | Paired candidate/prior [min, max] |
| --- | --- | --- | ---: | ---: | ---: |
| Cold census | wall_ns | ms | 19.243 | 21.284 | 1.124 [0.828, 1.181] |
| Cold census | cpu_total_ns | ms | 3.018 | 3.147 | 1.049 [0.910, 1.149] |
| Cold census | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| Cold census | disk_write_bytes | MiB | 8.023 | 8.023 | 1.000 [1.000, 1.000] |
| Cold census | peak_rss_bytes | MiB | 10.219 | 10.148 | 0.993 [0.991, 0.995] |
| After same-table point UPDATE | wall_ns | ms | 11.953 | 10.981 | 0.919 [0.915, 1.015] |
| After same-table point UPDATE | cpu_total_ns | ms | 1.072 | 1.097 | 1.015 [0.996, 1.080] |
| After same-table point UPDATE | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After same-table point UPDATE | disk_write_bytes | MiB | 0.066 | 0.066 | 1.000 [1.000, 1.000] |
| After same-table point UPDATE | peak_rss_bytes | MiB | 11.531 | 11.445 | 0.992 [0.992, 0.996] |
| After disjoint INSERT | wall_ns | ms | 13.187 | 13.612 | 1.036 [0.872, 1.150] |
| After disjoint INSERT | cpu_total_ns | ms | 1.940 | 2.013 | 1.038 [0.973, 1.122] |
| After disjoint INSERT | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After disjoint INSERT | disk_write_bytes | MiB | 2.301 | 2.301 | 1.000 [1.000, 1.000] |
| After disjoint INSERT | peak_rss_bytes | MiB | 18.789 | 18.688 | 0.995 [0.993, 0.997] |
| Pinned-snapshot rejection | pinned_reject_ns | µs | 4.333 | 1.105 | 0.244 [0.182, 0.329] |

The initial primary cold control observed a paired wall-time ratio of 1.310, with user CPU decreasing in all three pairs. The four additional alternating pairs produce 1.124 median wall-time ratio (0.828–1.181) and 1.049 total CPU ratio. The original magnitude does not recur in these controls. However, median cold wall time remains higher in the diagnostic. User CPU is lower in every additional pair (median 1.048→1.010 ms), and system CPU rises in the aggregate (median 1.981→2.138 ms). Attributed writes are identical in all seven primary and diagnostic pairs (8,413,184 bytes). The diagnostic same-table complete ratio is 0.919; disjoint ratio 1.036. These observations describe local I/O and timing variability at the selected small durable boundary and leave a measured small cold latency penalty.

[Accepted raw observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-small-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-small-summary.csv) · [Commands](dense-reclamation-small-commands.jsonl) · [Environment](dense-reclamation-small-environment.json).


## Diagnostica del caricamento consolidato da 1 GiB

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
