# Qualificazione V3 di predicati, retirement, coppie BIGINT e JOIN

355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `e4eaa61778a197b414dfc7f7d25bacf2b0c3286d`. Manifesto candidato `21e5c1172b0c652d042e85d1b614a1a5b237b307006d414f65f5f49db6be5854`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 448.160,44 → 446.864,77 | 1.023× [0.987, 1.025] | 363.265,49 → 365.407,08 | 1.005× [0.975, 1.043] | 364.126,63 |
| Lettura completata · P50 | µs | 18,375 → 18,230 | 1.006× [0.968, 1.008] | 25,250 → 25,270 | 1.001× [0.998, 1.004] | 14,791 |
| Lettura completata · P99 | µs | 57,708 → 56,333 | 0.956× [0.945, 1.024] | 87,750 → 82,209 | 0.975× [0.914, 0.979] | 82,042 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 710,55 → 701,76 | 0.984× [0.984, 1.014] | 733,45 → 742,85 | 1.013× [0.998, 1.014] | 610,13 |
| Picco RSS del processo a fine telemetria | MiB | 11,141 → 11,156 | 1.001× [1.000, 1.001] | 12,578 → 12,594 | 1.001× [0.994, 1.004] | 8,250 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 91,91 → 88,77 | 0.981× [0.966, 0.983] | 90,73 → 90,77 | 1.009× [0.921, 1.108] | 250,06 |
| Operazioni completate, checkpoint finale incluso | op/s | 735,24 → 710,14 | 0.981× [0.966, 0.983] | 725,83 → 726,19 | 1.009× [0.921, 1.108] | 2.000,50 |
| Letture completate | op/s | 643,34 → 621,37 | 0.981× [0.966, 0.983] | 635,10 → 635,41 | 1.009× [0.921, 1.108] | 1.793,34 |
| Scrittura completata · P95 | ms | 12,000 → 12,119 | 1.007× [1.004, 1.015] | 12,094 → 12,032 | 0.992× [0.925, 1.057] | 4,171 |
| Lettura completata · P99 | µs | 361,959 → 368,083 | 0.998× [0.893, 1.258] | 433,084 → 442,167 | 1.021× [0.784, 1.385] | 142,166 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 10,69 → 10,88 | 0.945× [0.834, 1.106] | 10,79 → 10,70 | 0.992× [0.940, 1.236] | 6,98 |
| Picco RSS del processo a fine telemetria | MiB | 10,969 → 10,938 | 0.999× [0.993, 1.003] | 12,094 → 12,125 | 1.003× [0.996, 1.017] | 7,750 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 356.852,4 → 350.471,9 | 0.982× [0.969, 1.026] | 355.209,7 → 348.782,0 | 0.982× [0.937, 0.984] | 312.021,7 |
| Commit e checkpoint | ms | 602,433 → 579,702 | 0.942× [0.886, 1.018] | 593,738 → 593,037 | 0.999× [0.993, 1.013] | 113,753 |
| Righe durevoli | righe/s | 294.977,2 → 293.204,9 | 0.994× [0.982, 1.032] | 295.036,7 → 289.266,0 | 0.983× [0.949, 0.987] | 301.326,6 |
| Righe, tutte le fasi previste | righe/s | 294.977,2 → 293.204,9 | 0.994× [0.982, 1.032] | 218.536,7 → 215.451,5 | 0.986× [0.959, 0.992] | 301.326,6 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,500 → 240,500 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,941 | 1.000× [0.992, 1.000] | 5,632 → 5,632 | 1.000× [0.988, 1.000] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 14,969 → 15,141 | 1.011× [1.001, 1.017] | 15,562 → 15,719 | 1.007× [1.000, 1.017] | 11,812 |
| Riapertura | ms | 0,361 → 0,380 | 1.018× [0.931, 1.331] | 0,320 → 0,283 | 1.004× [0.821, 1.043] | 1,044 |
| SUM filtrata · prima chiamata | ms | 86,202 → 84,138 | 0.971× [0.944, 1.020] | 79,089 → 79,098 | 1.002× [0.966, 1.102] | 59,900 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 192,458 → 187,958 | 0.992× [0.771, 1.252] | 316,958 → 347,333 | 1.097× [0.938, 1.138] | 170,125 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,250 → 2,375 | 1.056× [1.038, 2.381] | 2,250 → 2,667 | 1.207× [1.091, 1.796] | 22,958 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 10,712 → 9,608 | 0.897× [0.889, 0.902] | 13,259 → 12,254 | 0.921× [0.912, 0.927] | 10,738 |
| Ordinamento non indicizzato · P50 | ms | 23,220 → 22,356 | 0.960× [0.954, 0.974] | 25,905 → 24,695 | 0.961× [0.953, 0.971] | 33,927 |
| JOIN e aggregazione · P50 | ms | 20,719 → 19,724 | 0.969× [0.946, 1.000] | 23,369 → 23,684 | 1.006× [0.993, 1.055] | 23,655 |
| JOIN di tre tabelle · P50 | µs | 79,250 → 74,500 | 0.939× [0.934, 0.940] | 120,625 → 113,708 | 0.999× [0.943, 1.036] | 39,375 |
| Funzione finestra di rango · P50 | µs | 99 → 92 | 0.961× [0.928, 0.966] | 132,625 → 125,250 | 0.944× [0.922, 0.970] | 121,958 |
| Picco RSS del processo a fine telemetria | MiB | 37,438 → 28,797 | 0.769× [0.769, 0.770] | 37,688 → 29,141 | 0.774× [0.772, 0.774] | 26,562 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 4,366 → 7,410 | 1.697× [1.697, 1.697] | 7,756 → 7,728 | 0.996× [0.996, 0.996] | 6,691 |
| Durata totale della scansione | ms | 360,736 → 411,889 | 1.142× [1.142, 1.142] | 392,517 → 380,325 | 0.969× [0.969, 0.969] | 397,286 |
| Lettura logica con aperture e verifica | GiB/s | 2,772 → 2,428 | 0.876× [0.876, 0.876] | 2,548 → 2,629 | 1.032× [1.032, 1.032] | 2,517 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,133 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,386 → 4,391 | 1.001× [1.001, 1.001] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 56,484 → 56,531 | 1.001× [1.001, 1.001] | 59,547 → 56,844 | 0.955× [0.955, 0.955] | 45,672 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,714 → 2,737 | 1.009× [1.009, 1.009] | 2,727 → 2,743 | 1.006× [1.006, 1.006] | 7,246 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 10,667 |
| Operazioni completate (totale) | op/s | 141.228,37 → 141.332,38 | 1.002× [0.987, 1.069] | 81.193,60 → 80.595,02 | 0.993× [0.953, 1.022] | 250.571,13 |
| Letture completate | op/s | 141.228,37 → 141.332,38 | 1.002× [0.987, 1.069] | 81.193,60 → 80.595,02 | 0.993× [0.953, 1.022] | 250.571,13 |
| Lettura completata · frequenza di servizio | op/s | 145.702,74 → 145.516,64 | 1.000× [0.985, 1.070] | 82.570,82 → 82.124,56 | 0.995× [0.953, 1.021] | 267.049,44 |
| Preparazione | ms | 29,953 → 28,336 | 0.926× [0.920, 0.946] | 46,102 → 46,357 | 1.006× [0.953, 1.138] | 19,261 |
| Durata totale del carico | ms | 1,813 → 1,811 | 0.998× [0.935, 1.013] | 3,153 → 3,176 | 1.007× [0.979, 1.050] | 1,022 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 11,375 → 11,396 | 1.002× [0.993, 1.006] | 19,750 → 19,562 | 0.987× [0.961, 1.132] | 3,625 |
| Lettura completata · P95 | µs | 13,959 → 13,375 | 0.984× [0.840, 1.003] | 25 → 25,542 | 1.038× [0.979, 1.041] | 4,125 |
| Lettura completata · P99 | µs | 20,291 → 19,583 | 0.908× [0.713, 1.093] | 35,833 → 38,750 | 1.081× [0.984, 1.148] | 7,292 |
| Lettura completata · minimo dei campioni | µs | 0,875 → 0,958 | 1.047× [1.046, 1.150] | 0,916 → 0,875 | 0.955× [0.955, 1.047] | 3,458 |
| Lettura completata · massimo dei campioni | µs | 35,208 → 35,791 | 1.006× [0.920, 1.144] | 69,584 → 75,750 | 0.984× [0.953, 1.385] | 19,542 |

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
| Picco RSS | MiB | 9,578 → 9,578 | 1.000× [0.998, 1.000] | 10,031 → 10,047 | 1.002× [1.000, 1.002] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1198 → 1,1337 | 0.996× [0.995, 1.153] | 1,0575 → 1,0630 | 1.009× [0.975, 1.045] | 1,3828 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2 → 2 | 1.000× [0.286, 1.000] | 2 → 2 | 1.000× [1.000, 2.500] | 2 |
| CPU di sistema | µs | 406 → 393 | 0.998× [0.947, 1.011] | 301 → 353 | 1.131× [0.940, 1.221] | 318 |
| CPU totale | ms | 1,846 → 1,841 | 1.004× [0.948, 1.011] | 3,175 → 3,208 | 1.010× [0.979, 1.057] | 1,044 |
| CPU utente | ms | 1,448 → 1,452 | 1.003× [0.948, 1.015] | 2,861 → 2,879 | 0.997× [0.983, 1.040] | 0,723 |
| Occupazione CPU del processo | % | 101,31 → 101,64 | 1.006× [0.998, 1.013] | 100,70 → 101,00 | 1.003× [1.000, 1.007] | 102,19 |
| RSS corrente a fine telemetria | MiB | 9,500 → 9,500 | 1.000× [0.998, 1.000] | 9,922 → 9,938 | 1.002× [1.000, 1.002] | 6,844 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 2,043 → 2,046 | 1.008× [0.994, 1.078] | 3,339 → 3,416 | 1.023× [0.987, 1.052] | 1,414 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 18 → 19 | 1.000× [0.905, 1.167] | 24 → 26 | 1.083× [1.042, 1.208] | 4 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,578 → 9,578 | 1.000× [0.998, 1.000] | 10,031 → 10,047 | 1.002× [1.000, 1.002] | 6,875 |
| Intervallo wall della telemetria | ms | 1,813 → 1,811 | 0.998× [0.935, 1.013] | 3,153 → 3,176 | 1.007× [0.979, 1.050] | 1,022 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 10,750 |
| Operazioni completate (totale) | op/s | 244.405,99 → 241.153,96 | 0.992× [0.986, 0.994] | 152.674,40 → 153.150,12 | 1.002× [0.974, 1.018] | 340.869,30 |
| Letture completate | op/s | 244.405,99 → 241.153,96 | 0.992× [0.986, 0.994] | 152.674,40 → 153.150,12 | 1.002× [0.974, 1.018] | 340.869,30 |
| Lettura completata · frequenza di servizio | op/s | 126.179,14 → 126.128,51 | 0.998× [0.991, 1.008] | 77.899,96 → 78.402,94 | 1.006× [0.976, 1.019] | 182.326,18 |
| Preparazione | ms | 28,035 → 29,098 | 1.003× [0.919, 1.038] | 45,480 → 44,587 | 1.000× [0.977, 1.026] | 17,537 |
| Durata totale del carico | ms | 2,095 → 2,123 | 1.008× [1.006, 1.014] | 3,354 → 3,343 | 0.998× [0.982, 1.026] | 1,502 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 12,542 → 12,562 | 0.988× [0.987, 1.002] | 21,188 → 21,416 | 1.011× [0.987, 1.020] | 4,125 |
| Lettura completata · P95 | µs | 15,458 → 15,375 | 0.980× [0.962, 1.003] | 26,333 → 25,708 | 0.981× [0.972, 1.011] | 11,459 |
| Lettura completata · P99 | µs | 27,833 → 23,792 | 0.864× [0.829, 0.890] | 41,333 → 39,916 | 1.000× [0.966, 1.016] | 14,209 |
| Lettura completata · minimo dei campioni | µs | 0,958 → 0,958 | 0.999× [0.958, 1.000] | 0,916 → 0,875 | 1.000× [0.955, 1.000] | 2,209 |
| Lettura completata · massimo dei campioni | µs | 79,125 → 81,500 | 1.043× [0.994, 1.336] | 112,625 → 117 | 1.037× [0.989, 1.053] | 35,667 |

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
| Picco RSS | MiB | 9,781 → 9,766 | 0.998× [0.997, 1.002] | 10,422 → 10,359 | 0.997× [0.988, 1.006] | 7,078 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,8454 → 1,9862 | 1.007× [0.990, 1.106] | 2,0698 → 1,1025 | 0.996× [0.523, 1.018] | 2,0646 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 6 → 6 | 1.167× [1.000, 1.200] | 4 → 4 | 1.000× [0.800, 1.250] | 93 |
| CPU di sistema | ms | 1,061 → 1,081 | 1.019× [1.007, 1.048] | 0,745 → 0,723 | 0.970× [0.953, 1.080] | 0,990 |
| CPU totale | ms | 4,168 → 4,207 | 1.009× [1.005, 1.014] | 6,690 → 6,664 | 1.000× [0.986, 1.026] | 2,824 |
| CPU utente | ms | 3,123 → 3,117 | 1.005× [0.996, 1.012] | 5,945 → 5,966 | 1.004× [0.990, 1.020] | 1,844 |
| Occupazione CPU del processo | % | 198,96 → 199,25 | 1.001× [0.992, 1.007] | 199,49 → 199,90 | 1.002× [1.000, 1.004] | 184,99 |
| RSS corrente a fine telemetria | MiB | 9,594 → 9,578 | 0.998× [0.997, 1.002] | 10,203 → 10,141 | 0.997× [0.988, 1.006] | 7,031 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 3,865 → 4,194 | 1.013× [0.997, 1.121] | 6,842 → 3,657 | 1.000× [0.521, 1.022] | 3,214 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 29 → 30 | 1.034× [1.000, 1.065] | 46 → 46 | 1.000× [0.872, 1.122] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,781 → 9,766 | 0.998× [0.997, 1.002] | 10,422 → 10,359 | 0.997× [0.988, 1.006] | 7,078 |
| Intervallo wall della telemetria | ms | 2,095 → 2,123 | 1.008× [1.006, 1.014] | 3,354 → 3,343 | 0.998× [0.982, 1.026] | 1,502 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 12,625 |
| Operazioni completate (totale) | op/s | 403.235,49 → 406.564,43 | 0.999× [0.712, 1.056] | 255.396,12 → 263.812,68 | 1.020× [1.004, 1.072] | 428.945,44 |
| Letture completate | op/s | 403.235,49 → 406.564,43 | 0.999× [0.712, 1.056] | 255.396,12 → 263.812,68 | 1.020× [1.004, 1.072] | 428.945,44 |
| Lettura completata · frequenza di servizio | op/s | 105.572,27 → 107.425,23 | 1.026× [0.806, 1.039] | 69.242,61 → 69.474,71 | 1.001× [0.962, 1.041] | 114.500,21 |
| Preparazione | ms | 23,039 → 22,347 | 0.981× [0.956, 1.118] | 38,838 → 37,213 | 0.963× [0.958, 0.984] | 17,659 |
| Durata totale del carico | ms | 2,539 → 2,519 | 1.001× [0.947, 1.404] | 4,009 → 3,882 | 0.980× [0.933, 0.996] | 2,387 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 13,562 → 13,375 | 0.986× [0.856, 1.002] | 22,083 → 22,104 | 1.001× [0.994, 1.009] | 6,750 |
| Lettura completata · P95 | µs | 21,333 → 20,584 | 1.019× [0.959, 1.307] | 33,500 → 32 | 0.955× [0.908, 1.023] | 20,208 |
| Lettura completata · P99 | µs | 33,917 → 33,042 | 0.935× [0.815, 1.201] | 63,209 → 60,375 | 1.001× [0.930, 1.036] | 31,083 |
| Lettura completata · minimo dei campioni | µs | 1,042 → 0,959 | 0.923× [0.880, 1.001] | 0,917 → 0,958 | 1.000× [0.961, 1.045] | 2,375 |
| Lettura completata · massimo dei campioni | µs | 96,542 → 98,750 | 1.181× [0.982, 1.641] | 128,417 → 135,541 | 1.077× [0.936, 1.084] | 54,125 |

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
| Picco RSS | MiB | 10,219 → 10,188 | 0.997× [0.995, 1.005] | 11,047 → 11 | 0.996× [0.993, 0.999] | 7,469 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,7881 → 3,7070 | 0.979× [0.652, 1.040] | 3,8378 → 3,9004 | 1.024× [1.016, 1.028] | 3,3290 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 64 → 72 | 0.986× [0.781, 2.804] | 44 → 58 | 1.250× [1.184, 1.395] | 600 |
| CPU di sistema | ms | 2,745 → 2,675 | 0.986× [0.974, 1.327] | 1,956 → 1,915 | 0.979× [0.931, 1.092] | 3,364 |
| CPU totale | ms | 9,817 → 9,577 | 0.980× [0.966, 1.217] | 14,917 → 14,808 | 0.996× [0.957, 1.036] | 7,546 |
| CPU utente | ms | 7,044 → 6,902 | 0.977× [0.962, 1.174] | 12,961 → 12,850 | 0.999× [0.962, 1.028] | 4,182 |
| Occupazione CPU del processo | % | 386,29 → 378,15 | 0.979× [0.867, 1.019] | 371,43 → 381,50 | 1.026× [1.016, 1.040] | 315,55 |
| RSS corrente a fine telemetria | MiB | 9,812 → 9,781 | 0.997× [0.995, 1.005] | 10,609 → 10,562 | 0.996× [0.993, 0.999] | 7,406 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,483 → 9,225 | 0.979× [0.916, 0.985] | 15,413 → 15,136 | 0.996× [0.959, 1.020] | 8,024 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 55 → 54 | 1.000× [0.982, 1.053] | 85 → 87 | 1.024× [1.012, 1.035] | 23 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,219 → 10,188 | 0.997× [0.995, 1.005] | 11,047 → 11 | 0.996× [0.993, 0.999] | 7,469 |
| Intervallo wall della telemetria | ms | 2,539 → 2,519 | 1.001× [0.947, 1.404] | 4,009 → 3,882 | 0.980× [0.933, 0.996] | 2,387 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,834 |
| Operazioni completate (totale) | op/s | 448.160,44 → 446.864,77 | 1.023× [0.987, 1.025] | 363.265,49 → 365.407,08 | 1.005× [0.975, 1.043] | 364.126,63 |
| Letture completate | op/s | 448.160,44 → 446.864,77 | 1.023× [0.987, 1.025] | 363.265,49 → 365.407,08 | 1.005× [0.975, 1.043] | 364.126,63 |
| Lettura completata · frequenza di servizio | op/s | 58.574,40 → 58.859,19 | 1.012× [0.993, 1.033] | 47.290,74 → 48.225,84 | 0.996× [0.985, 1.021] | 47.945,80 |
| Preparazione | ms | 25,906 → 25,766 | 0.977× [0.905, 0.995] | 38,994 → 42,506 | 1.062× [1.021, 1.097] | 19,265 |
| Durata totale del carico | ms | 4,570 → 4,583 | 0.977× [0.975, 1.014] | 5,638 → 5,605 | 0.995× [0.959, 1.025] | 5,624 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 18,375 → 18,230 | 1.006× [0.968, 1.008] | 25,250 → 25,270 | 1.001× [0.998, 1.004] | 14,791 |
| Lettura completata · P95 | µs | 40,209 → 40,250 | 0.994× [0.980, 1.027] | 48,166 → 48 | 0.995× [0.991, 0.997] | 59,500 |
| Lettura completata · P99 | µs | 57,708 → 56,333 | 0.956× [0.945, 1.024] | 87,750 → 82,209 | 0.975× [0.914, 0.979] | 82,042 |
| Lettura completata · minimo dei campioni | µs | 1,125 → 1,166 | 1.036× [0.889, 1.036] | 1,042 → 1 | 0.923× [0.919, 0.961] | 2,166 |
| Lettura completata · massimo dei campioni | µs | 161,042 → 181,083 | 1.116× [0.995, 1.449] | 220,875 → 227,083 | 1.028× [0.951, 1.317] | 132,792 |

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
| Picco RSS | MiB | 11,141 → 11,156 | 1.001× [1.000, 1.001] | 12,578 → 12,594 | 1.001× [0.994, 1.004] | 8,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,3408 → 4,3509 | 1.002× [0.988, 1.016] | 4,9191 → 4,9523 | 1.013× [1.003, 1.015] | 3,2955 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 876 → 826 | 1.001× [0.912, 1.004] | 470 → 479 | 1.019× [0.857, 1.220] | 1.770 |
| CPU di sistema | ms | 12,407 → 12,261 | 0.995× [0.936, 1.008] | 8,953 → 8,991 | 1.004× [0.989, 1.046] | 22,065 |
| CPU totale | ms | 32,468 → 32,162 | 0.989× [0.962, 0.997] | 42,025 → 41,626 | 1.007× [0.972, 1.023] | 34,204 |
| CPU utente | ms | 20,061 → 19,876 | 0.985× [0.978, 0.991] | 33,103 → 32,635 | 1.008× [0.968, 1.017] | 12,276 |
| Occupazione CPU del processo | % | 710,55 → 701,76 | 0.984× [0.984, 1.014] | 733,45 → 742,85 | 1.013× [0.998, 1.014] | 610,13 |
| RSS corrente a fine telemetria | MiB | 10,297 → 10,312 | 1.002× [0.997, 1.003] | 11,703 → 11,719 | 1.001× [0.993, 1.004] | 8,125 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 20,009 → 19,940 | 0.991× [0.979, 1.001] | 27,837 → 27,964 | 1.009× [0.972, 1.029] | 18,522 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 111 → 113 | 1.018× [0.941, 1.037] | 180 → 185 | 1.028× [1.000, 1.074] | 45 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,141 → 11,156 | 1.001× [1.000, 1.001] | 12,578 → 12,594 | 1.001× [0.994, 1.004] | 8,250 |
| Intervallo wall della telemetria | ms | 4,570 → 4,583 | 0.977× [0.975, 1.014] | 5,638 → 5,605 | 0.995× [0.959, 1.025] | 5,624 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,057 |
| Operazioni completate (totale) | op/s | 179,95 → 177,53 | 0.986× [0.947, 1.061] | 175,09 → 184,66 | 1.021× [1.017, 1.061] | 516,77 |
| Operazioni completate, checkpoint finale incluso | op/s | 179,95 → 177,53 | 0.986× [0.947, 1.061] | 175,09 → 184,66 | 1.021× [1.017, 1.061] | 489,69 |
| Scritture completate, checkpoint finale incluso | op/s | 89,98 → 88,76 | 0.986× [0.947, 1.061] | 87,54 → 92,33 | 1.021× [1.017, 1.061] | 244,84 |
| Letture completate | op/s | 89,98 → 88,76 | 0.986× [0.947, 1.061] | 87,54 → 92,33 | 1.021× [1.017, 1.061] | 258,39 |
| Lettura completata · frequenza di servizio | op/s | 58.733,38 → 51.832,10 | 0.882× [0.855, 1.106] | 41.045,37 → 37.968,86 | 0.972× [0.864, 1.086] | 191.425,34 |
| Preparazione | ms | 30,179 → 30,169 | 0.988× [0.982, 1.136] | 45,591 → 50,540 | 1.017× [1.005, 1.109] | 18,671 |
| Durata totale del carico | ms | 355,648 → 360,505 | 1.014× [0.943, 1.056] | 365,533 → 346,591 | 0.980× [0.942, 0.983] | 123,846 |
| Scritture completate | op/s | 89,98 → 88,76 | 0.986× [0.947, 1.061] | 87,54 → 92,33 | 1.021× [1.017, 1.061] | 258,39 |
| Scrittura completata · frequenza di servizio | op/s | 89,99 → 88,78 | 0.986× [0.947, 1.061] | 87,56 → 92,35 | 1.021× [1.017, 1.061] | 258,49 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 11,938 → 12,042 | 1.005× [0.876, 1.171] | 21,834 → 21,792 | 1.004× [0.831, 1.135] | 3,958 |
| Lettura completata · P95 | µs | 79,459 → 82,916 | 0.998× [0.910, 1.196] | 115,125 → 112,625 | 1.039× [0.897, 1.070] | 10,042 |
| Lettura completata · minimo dei campioni | µs | 1,083 → 1 | 1.000× [0.800, 1.039] | 1,084 → 1,208 | 1.134× [0.961, 1.159] | 3,750 |
| Lettura completata · massimo dei campioni | µs | 230,416 → 251,292 | 1.091× [0.892, 1.174] | 255,042 → 304,417 | 1.061× [0.995, 1.219] | 28,333 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,021 → 11,060 | 1.000× [0.923, 1.004] | 11,072 → 10,974 | 0.990× [0.926, 0.997] | 3,956 |
| Scrittura completata · P95 | ms | 12,906 → 12,986 | 1.006× [0.994, 1.255] | 12,414 → 12,922 | 1.041× [0.923, 1.077] | 4,108 |
| Scrittura completata · minimo dei campioni | ms | 9,007 → 9,949 | 1.106× [1.006, 1.110] | 9,964 → 9,470 | 0.950× [0.899, 1.022] | 2,993 |
| Scrittura completata · massimo dei campioni | ms | 13,012 → 12,996 | 0.999× [0.923, 1.574] | 13 → 13,544 | 1.066× [0.924, 1.119] | 7,679 |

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
| Picco RSS | MiB | 10,172 → 10,203 | 1.003× [1.002, 1.016] | 10,531 → 10,531 | 0.997× [0.993, 1.006] | 6,969 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0251 → 0,0168 | 0.475× [0.449, 1.774] | 0,0162 → 0,0170 | 0.760× [0.703, 1.799] | 0,0240 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 437 → 439 | 1.018× [0.987, 1.028] | 448 → 446 | 1.007× [0.978, 1.021] | 139 |
| CPU di sistema | ms | 18,694 → 20,626 | 1.249× [0.730, 1.936] | 21,574 → 20,398 | 1.033× [0.748, 1.191] | 3,592 |
| CPU totale | ms | 27,764 → 31,369 | 1.295× [0.751, 1.871] | 33,098 → 31,769 | 1.027× [0.754, 1.189] | 4,263 |
| CPU utente | ms | 9,070 → 10,743 | 1.389× [0.793, 1.757] | 11,524 → 11,371 | 1.017× [0.764, 1.184] | 0,671 |
| Occupazione CPU del processo | % | 7,86 → 8,35 | 1.276× [0.797, 1.772] | 9,05 → 9,17 | 1.045× [0.800, 1.213] | 3,44 |
| RSS corrente a fine telemetria | MiB | 10 → 10,031 | 1.003× [1.002, 1.016] | 10,359 → 10,359 | 0.997× [0.992, 1.006] | 6,922 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 13,004 → 12,829 | 0.986× [0.947, 1.061] | 12,653 → 13,344 | 1.021× [1.017, 1.061] | 3,564 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 8,854 → 6,320 | 0.482× [0.474, 1.673] | 5,915 → 5,893 | 0.747× [0.689, 1.695] | 2,974 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 61 → 65 | 1.048× [1.016, 1.196] | 61 → 61 | 0.984× [0.852, 1.164] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,172 → 10,203 | 1.003× [1.002, 1.016] | 10,531 → 10,531 | 0.997× [0.993, 1.006] | 6,969 |
| Intervallo wall della telemetria | ms | 355,648 → 360,505 | 1.014× [0.943, 1.056] | 365,533 → 346,591 | 0.980× [0.942, 0.983] | 123,846 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,949 |
| Operazioni completate (totale) | op/s | 349,34 → 356,08 | 1.019× [0.978, 1.092] | 337,23 → 348,23 | 1.024× [0.956, 1.041] | 996,89 |
| Operazioni completate, checkpoint finale incluso | op/s | 349,34 → 356,08 | 1.019× [0.978, 1.092] | 337,23 → 348,23 | 1.024× [0.956, 1.041] | 967,48 |
| Scritture completate, checkpoint finale incluso | op/s | 87,33 → 89,02 | 1.019× [0.978, 1.092] | 84,31 → 87,06 | 1.024× [0.956, 1.041] | 241,87 |
| Letture completate | op/s | 262,00 → 267,06 | 1.019× [0.978, 1.092] | 252,92 → 261,17 | 1.024× [0.956, 1.041] | 747,67 |
| Lettura completata · frequenza di servizio | op/s | 48.728,89 → 52.546,34 | 1.138× [0.926, 1.143] | 36.574,84 → 37.279,73 | 1.019× [0.853, 1.405] | 93.472,59 |
| Preparazione | ms | 29,663 → 29,542 | 0.987× [0.962, 1.026] | 48,560 → 46,326 | 0.938× [0.931, 1.077] | 19,811 |
| Durata totale del carico | ms | 366,408 → 359,470 | 0.981× [0.916, 1.022] | 379,567 → 367,577 | 0.976× [0.960, 1.046] | 128,400 |
| Scritture completate | op/s | 87,33 → 89,02 | 1.019× [0.978, 1.092] | 84,31 → 87,06 | 1.024× [0.956, 1.041] | 249,22 |
| Scrittura completata · frequenza di servizio | op/s | 87,36 → 89,04 | 1.019× [0.978, 1.092] | 84,33 → 87,08 | 1.024× [0.956, 1.041] | 249,40 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 15,812 → 13,562 | 0.858× [0.833, 1.205] | 22,312 → 22,229 | 1.009× [0.727, 1.151] | 7 |
| Lettura completata · P95 | µs | 92,042 → 90,750 | 1.016× [0.704, 1.064] | 124,375 → 121,041 | 0.987× [0.695, 1.214] | 31,334 |
| Lettura completata · minimo dei campioni | µs | 1,125 → 1,083 | 0.963× [0.822, 1.167] | 1,084 → 0,958 | 0.884× [0.677, 1.174] | 2,584 |
| Lettura completata · massimo dei campioni | µs | 277,375 → 240,750 | 0.919× [0.868, 1.010] | 303,209 → 303,791 | 1.007× [0.687, 1.202] | 55,041 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,186 → 11,014 | 0.985× [0.914, 0.999] | 11,988 → 11,854 | 0.996× [0.931, 1.079] | 3,986 |
| Scrittura completata · P95 | ms | 13,011 → 12,997 | 0.999× [0.998, 1.008] | 13,014 → 12,985 | 0.997× [0.993, 0.998] | 4,203 |
| Scrittura completata · minimo dei campioni | ms | 9,982 → 9,958 | 0.998× [0.907, 1.108] | 9,987 → 9,927 | 0.999× [0.994, 0.999] | 2,960 |
| Scrittura completata · massimo dei campioni | ms | 13,024 → 13,010 | 1.000× [0.998, 1.394] | 13,295 → 13,011 | 0.989× [0.931, 0.995] | 8,390 |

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
| Picco RSS | MiB | 10,297 → 10,391 | 1.012× [1.000, 1.015] | 10,953 → 11 | 1.006× [1.000, 1.006] | 7,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0195 → 0,0153 | 0.843× [0.719, 1.405] | 0,0185 → 0,0200 | 1.083× [0.517, 1.505] | 0,0249 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 447 → 449 | 1.002× [0.989, 1.029] | 451 → 451 | 1.004× [0.987, 1.011] | 200 |
| CPU di sistema | ms | 21,819 → 22,423 | 0.966× [0.876, 1.057] | 22,621 → 22,560 | 0.980× [0.830, 1.382] | 5,305 |
| CPU totale | ms | 33,710 → 35,202 | 1.012× [0.866, 1.066] | 35,715 → 35,198 | 0.974× [0.837, 1.361] | 6,400 |
| CPU utente | ms | 11,748 → 12,779 | 1.081× [0.847, 1.102] | 12,960 → 12,503 | 0.965× [0.850, 1.327] | 1,095 |
| Occupazione CPU del processo | % | 9,45 → 9,79 | 1.031× [0.945, 1.043] | 9,39 → 9,66 | 1.015× [0.858, 1.301] | 4,94 |
| RSS corrente a fine telemetria | MiB | 10,094 → 10,188 | 1.012× [1.000, 1.016] | 10,734 → 10,797 | 1.006× [1.000, 1.007] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,623 → 12,866 | 1.019× [0.978, 1.092] | 12,185 → 12,582 | 1.024× [0.956, 1.041] | 3,438 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,575 → 5,539 | 0.861× [0.706, 1.286] | 7,026 → 7,304 | 1.040× [0.541, 1.469] | 3,198 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 77 → 82 | 1.065× [1.000, 1.160] | 93 → 103 | 1.108× [1.030, 1.157] | 12 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,297 → 10,391 | 1.012× [1.000, 1.015] | 10,953 → 11 | 1.006× [1.000, 1.006] | 7,250 |
| Intervallo wall della telemetria | ms | 366,408 → 359,470 | 0.981× [0.916, 1.022] | 379,567 → 367,577 | 0.976× [0.960, 1.046] | 128,400 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,108 |
| Operazioni completate (totale) | op/s | 735,24 → 710,14 | 0.981× [0.966, 0.983] | 725,83 → 726,19 | 1.009× [0.921, 1.108] | 2.049,53 |
| Operazioni completate, checkpoint finale incluso | op/s | 735,24 → 710,14 | 0.981× [0.966, 0.983] | 725,83 → 726,19 | 1.009× [0.921, 1.108] | 2.000,50 |
| Scritture completate, checkpoint finale incluso | op/s | 91,91 → 88,77 | 0.981× [0.966, 0.983] | 90,73 → 90,77 | 1.009× [0.921, 1.108] | 250,06 |
| Letture completate | op/s | 643,34 → 621,37 | 0.981× [0.966, 0.983] | 635,10 → 635,41 | 1.009× [0.921, 1.108] | 1.793,34 |
| Lettura completata · frequenza di servizio | op/s | 27.048,93 → 26.687,62 | 0.971× [0.859, 1.227] | 24.207,71 → 21.988,00 | 0.887× [0.826, 0.943] | 41.189,70 |
| Preparazione | ms | 30,085 → 30,720 | 1.037× [0.861, 1.248] | 46,304 → 48,686 | 1.125× [1.028, 1.190] | 20,464 |
| Durata totale del carico | ms | 348,185 → 360,491 | 1.019× [1.017, 1.035] | 352,702 → 352,526 | 0.991× [0.903, 1.086] | 124,906 |
| Scritture completate | op/s | 91,91 → 88,77 | 0.981× [0.966, 0.983] | 90,73 → 90,77 | 1.009× [0.921, 1.108] | 256,19 |
| Scrittura completata · frequenza di servizio | op/s | 91,92 → 88,79 | 0.981× [0.966, 0.983] | 90,77 → 90,79 | 1.009× [0.921, 1.107] | 256,45 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 22,520 → 22,521 | 1.000× [0.794, 1.099] | 25,854 → 30,146 | 1.166× [1.047, 1.195] | 11,084 |
| Lettura completata · P95 | µs | 167,417 → 131,333 | 1.126× [0.622, 1.206] | 171,084 → 212,125 | 1.216× [1.008, 1.503] | 84,917 |
| Lettura completata · P99 | µs | 361,959 → 368,083 | 0.998× [0.893, 1.258] | 433,084 → 442,167 | 1.021× [0.784, 1.385] | 142,166 |
| Lettura completata · minimo dei campioni | µs | 1,500 → 1,542 | 1.055× [0.780, 1.089] | 1,167 → 1,375 | 1.178× [0.933, 1.214] | 2,333 |
| Lettura completata · massimo dei campioni | µs | 434,333 → 416,709 | 0.959× [0.919, 1.265] | 462,375 → 472,709 | 1.022× [0.710, 1.798] | 165,667 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 10,998 → 11,316 | 1.032× [1.001, 1.074] | 10,988 → 11,018 | 1.001× [0.914, 1.091] | 3,980 |
| Scrittura completata · P95 | ms | 12,000 → 12,119 | 1.007× [1.004, 1.015] | 12,094 → 12,032 | 0.992× [0.925, 1.057] | 4,171 |
| Scrittura completata · minimo dei campioni | ms | 9,946 → 9,955 | 1.007× [1.001, 1.037] | 9,881 → 9,938 | 0.948× [0.903, 1.161] | 3,046 |
| Scrittura completata · massimo dei campioni | ms | 12,090 → 12,214 | 1.002× [0.998, 1.015] | 13,029 → 12,841 | 0.984× [0.977, 0.986] | 7,896 |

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
| Picco RSS | MiB | 10,969 → 10,938 | 0.999× [0.993, 1.003] | 12,094 → 12,125 | 1.003× [0.996, 1.017] | 7,750 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0243 → 0,0214 | 1.107× [0.779, 1.233] | 0,0329 → 0,0251 | 0.764× [0.693, 1.401] | 0,0353 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 572 → 566 | 0.990× [0.969, 1.053] | 549 → 551 | 0.998× [0.978, 1.046] | 331 |
| CPU di sistema | ms | 22,785 → 25,272 | 0.971× [0.870, 1.133] | 23,552 → 24,084 | 1.023× [0.809, 1.205] | 6,813 |
| CPU totale | ms | 37,157 → 40,068 | 0.963× [0.864, 1.125] | 37,586 → 40,492 | 1.077× [0.849, 1.225] | 8,924 |
| CPU utente | ms | 14,372 → 14,796 | 0.949× [0.854, 1.112] | 14,034 → 16,408 | 1.169× [0.913, 1.254] | 2,111 |
| Occupazione CPU del processo | % | 10,69 → 10,88 | 0.945× [0.834, 1.106] | 10,79 → 10,70 | 0.992× [0.940, 1.236] | 6,98 |
| RSS corrente a fine telemetria | MiB | 10,328 → 10,422 | 1.002× [1.000, 1.015] | 11,531 → 11,484 | 1.000× [0.995, 1.014] | 7,609 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 13,283 → 12,830 | 0.981× [0.966, 0.983] | 13,113 → 13,120 | 1.009× [0.921, 1.108] | 3,534 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 8,455 → 7,899 | 1.128× [0.793, 1.276] | 11,475 → 9,518 | 0.829× [0.687, 1.265] | 4,902 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 120 → 131 | 1.000× [1.000, 1.158] | 170 → 171 | 1.006× [0.989, 1.006] | 19 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,969 → 10,938 | 0.999× [0.993, 1.003] | 12,094 → 12,125 | 1.003× [0.996, 1.017] | 7,750 |
| Intervallo wall della telemetria | ms | 348,185 → 360,491 | 1.019× [1.017, 1.035] | 352,702 → 352,526 | 0.991× [0.903, 1.086] | 124,906 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,347 |
| Operazioni completate (totale) | op/s | 179,83 → 174,79 | 0.988× [0.944, 1.010] | 172,78 → 175,38 | 1.015× [0.963, 1.033] | 526,03 |
| Operazioni completate, checkpoint finale incluso | op/s | 179,83 → 174,79 | 0.988× [0.944, 1.010] | 172,78 → 175,38 | 1.015× [0.963, 1.033] | 522,43 |
| Scritture completate, checkpoint finale incluso | op/s | 89,92 → 87,39 | 0.988× [0.944, 1.010] | 86,39 → 87,69 | 1.015× [0.963, 1.033] | 261,22 |
| Letture completate | op/s | 89,92 → 87,39 | 0.988× [0.944, 1.010] | 86,39 → 87,69 | 1.015× [0.963, 1.033] | 263,01 |
| Lettura completata · frequenza di servizio | op/s | 94.349,15 → 95.820,43 | 1.012× [0.969, 1.338] | 48.533,23 → 57.329,33 | 1.207× [0.985, 1.233] | 231.326,69 |
| Preparazione | ms | 23,906 → 22,707 | 0.950× [0.902, 1.065] | 38,613 → 36,286 | 0.938× [0.919, 1.029] | 15,421 |
| Durata totale del carico | s | 1,424 → 1,465 | 1.012× [0.990, 1.060] | 1,482 → 1,460 | 0.985× [0.968, 1.038] | 0,487 |
| Scritture completate | op/s | 89,92 → 87,39 | 0.988× [0.944, 1.010] | 86,39 → 87,69 | 1.015× [0.963, 1.033] | 263,01 |
| Scrittura completata · frequenza di servizio | op/s | 89,92 → 87,40 | 0.988× [0.944, 1.010] | 86,39 → 87,70 | 1.015× [0.963, 1.033] | 263,07 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 13,458 → 12,208 | 0.907× [0.727, 0.998] | 29,312 → 24,812 | 0.825× [0.804, 1.014] | 3,812 |
| Lettura completata · P95 | µs | 16,791 → 15 | 0.955× [0.730, 1.253] | 35 → 29,625 | 0.829× [0.822, 1.013] | 6,458 |
| Lettura completata · P99 | µs | 95,083 → 87,708 | 0.928× [0.741, 0.994] | 149,125 → 127,459 | 0.855× [0.753, 1.034] | 10,500 |
| Lettura completata · minimo dei campioni | µs | 1,083 → 1 | 0.960× [0.734, 1.154] | 1,333 → 1,333 | 0.844× [0.800, 1.000] | 3,584 |
| Lettura completata · massimo dei campioni | µs | 259,125 → 260,417 | 1.005× [0.803, 1.098] | 375,708 → 311,834 | 0.813× [0.743, 1.019] | 32 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 11,027 → 11,052 | 1.002× [0.929, 1.088] | 11,111 → 11,111 | 1.001× [0.930, 1.075] | 3,970 |
| Scrittura completata · P95 | ms | 12,052 → 12,978 | 1.006× [1.000, 1.085] | 12,959 → 12,916 | 0.928× [0.923, 1.069] | 4,041 |
| Scrittura completata · P99 | ms | 12,958 → 13,040 | 1.005× [1.000, 1.038] | 15,092 → 14,071 | 1.086× [0.873, 1.120] | 4,899 |
| Scrittura completata · minimo dei campioni | ms | 9,867 → 9,943 | 1.014× [1.008, 1.093] | 9,847 → 9,960 | 1.012× [1.000, 1.111] | 2,928 |
| Scrittura completata · massimo dei campioni | ms | 13,005 → 16,906 | 1.027× [0.948, 1.300] | 17,103 → 18,958 | 1.063× [1.059, 1.342] | 7,603 |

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
| Spazio allocato dal filesystem | MiB | 12,703 → 13,141 | 1.000× [0.978, 1.050] | 13,359 → 12,891 | 0.965× [0.939, 1.022] | 0,020 |
| File principale | MiB | 12,266 → 12,266 | 1.000× [1.000, 1.000] | 12,484 → 12,484 | 1.000× [1.000, 1.000] | 0,020 |
| Picco RSS | MiB | 8,953 → 8,953 | 0.997× [0.986, 1.007] | 9,281 → 9,297 | 0.998× [0.997, 1.014] | 6,891 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,508 → 1,508 | 1.000× [1.000, 1.000] | 1,482 → 1,482 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0142 → 0,0124 | 0.778× [0.685, 1.052] | 0,0137 → 0,0130 | 0.939× [0.875, 1.207] | 0,0110 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.745 → 1.775 | 1.006× [1.002, 1.017] | 1.765 → 1.752 | 0.993× [0.982, 1.011] | 551 |
| CPU di sistema | ms | 81,435 → 88,167 | 1.093× [0.974, 1.134] | 86,780 → 87,477 | 0.991× [0.985, 1.015] | 23,982 |
| CPU totale | ms | 128,365 → 136,614 | 1.081× [0.965, 1.140] | 134,472 → 134,076 | 1.013× [0.984, 1.023] | 27,213 |
| CPU utente | ms | 46,509 → 48,447 | 1.059× [0.949, 1.151] | 47,692 → 47,475 | 1.009× [0.973, 1.096] | 3,073 |
| Occupazione CPU del processo | % | 9,02 → 9,19 | 1.020× [0.953, 1.152] | 9,08 → 9,07 | 1.028× [0.948, 1.056] | 5,59 |
| RSS corrente a fine telemetria | MiB | 8,781 → 8,781 | 0.996× [0.986, 1.007] | 9,109 → 9,125 | 0.998× [0.997, 1.014] | 6,844 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 12,996 → 12,631 | 0.988× [0.944, 1.010] | 12,486 → 12,674 | 1.015× [0.963, 1.033] | 3,604 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 20,055 → 18,178 | 0.825× [0.678, 1.064] | 20,355 → 19,764 | 0.925× [0.848, 1.253] | 5,005 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 67 → 70 | 1.045× [0.925, 1.060] | 63 → 69 | 1.037× [1.030, 1.095] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,953 → 8,953 | 0.997× [0.986, 1.007] | 9,281 → 9,297 | 0.998× [0.997, 1.014] | 6,891 |
| Intervallo wall della telemetria | s | 1,424 → 1,465 | 1.012× [0.990, 1.060] | 1,482 → 1,460 | 0.985× [0.968, 1.038] | 0,487 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 12,398 → 12,559 | 1.013× [0.922, 1.060] | 13,149 → 13,361 | 1.016× [0.930, 1.068] | 8,436 |
| Commit | ms | 12,398 → 12,559 | 1.013× [0.922, 1.060] | 13,149 → 13,361 | 1.016× [0.930, 1.068] | 4,369 |
| Caricamento con tutte le fasi previste | ms | 14,256 → 15,106 | 0.990× [0.927, 1.060] | 28,130 → 27,217 | 0.968× [0.965, 1.087] | 8,964 |
| Righe, tutte le fasi previste | righe/s | 70.144,9 → 66.200,9 | 1.010× [0.944, 1.078] | 35.549,3 → 36.741,6 | 1.034× [0.920, 1.036] | 111.558,9 |
| Consolidamento | ms | — | — | 13,096 → 12,129 | 0.994× [0.867, 1.209] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 297.053,23 → 376.194,42 | 1.129× [0.972, 1.266] | 358.243,18 → 401.348,53 | 1.151× [1.114, 1.685] | 264.886,63 |
| Caricamento durevole | ms | 14,256 → 15,106 | 0.990× [0.927, 1.060] | 15,072 → 15,146 | 1.006× [0.940, 1.066] | 8,964 |
| Righe durevoli | righe/s | 70.144,9 → 66.200,9 | 1.010× [0.944, 1.078] | 66.350,2 → 66.025,1 | 0.994× [0.938, 1.064] | 111.558,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.314,97 → 38.784,64 | 0.926× [0.746, 1.095] | 49.019,61 → 48.760,51 | 1.020× [0.995, 1.445] | 53.883,96 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 293.410,01 → 302.260,91 | 1.108× [0.783, 1.238] | 330.578,51 → 288.450,44 | 0.873× [0.736, 1.190] | 28.804,66 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 189.279,22 → 168.067,23 | 0.822× [0.758, 0.972] | 163.265,31 → 173.913,04 | 1.123× [1.065, 1.131] | 7.553,82 |
| Caricamento SQL | ms | 1,544 → 1,516 | 0.964× [0.916, 1.053] | 1,468 → 1,524 | 1.039× [0.934, 1.043] | 0,515 |
| Righe caricate | righe/s | 647.668,4 → 659.558,0 | 1.037× [0.950, 1.092] | 681.431,0 → 656.131,8 | 0.963× [0.959, 1.071] | 1.943.479,7 |
| Apertura e DDL | ms | 20,130 → 20,862 | 1.036× [1.015, 1.053] | 21,644 → 21,189 | 0.979× [0.916, 1.047] | 8,981 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 514.986,10 → 384.644,97 | 0.955× [0.612, 2.157] | 479.984,64 → 398.724,08 | 0.887× [0.831, 0.923] | 214.288,78 |
| Riapertura | µs | 241,417 → 225,500 | 0.934× [0.851, 0.972] | 273,167 → 231,166 | 0.958× [0.846, 1.063] | 666,916 |
| Transazione con rollback | µs | 35,875 → 39,583 | 1.030× [0.981, 1.118] | 49,917 → 37,500 | 0.863× [0.682, 0.906] | 13,917 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 87.082,22 → 78.175,08 | 0.958× [0.750, 1.267] | 76.480,67 → 80.160,32 | 1.092× [0.852, 1.196] | 29.433,23 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 65,042 → 64,667 | 0.979× [0.911, 1.023] | 87,375 → 69,500 | 1.012× [0.754, 1.398] | 13,750 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,541 → 1,208 | 0.948× [0.703, 1.159] | 1,083 → 1,125 | 1.000× [0.659, 1.077] | 3,542 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,916 → 1 | 1.000× [0.944, 1.092] | 1 → 0,958 | 0.958× [0.866, 1.001] | 3,167 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 10,208 → 8,875 | 0.869× [0.857, 1.011] | 9,500 → 7,917 | 0.816× [0.673, 0.848] | 5,042 |
| Equi-JOIN · prima chiamata | µs | 79,833 → 78,125 | 1.056× [0.929, 1.130] | 71,042 → 81,084 | 1.081× [0.997, 1.306] | 39,583 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,125 → 19,667 | 1.043× [0.895, 1.148] | 16,542 → 17,375 | 0.914× [0.720, 1.130] | 17,959 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,708 → 15,125 | 1.103× [0.930, 1.214] | 13,666 → 13,959 | 0.966× [0.752, 1.050] | 15,958 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 35,541 → 40,792 | 1.099× [0.813, 1.182] | 40,042 → 34,125 | 0.891× [0.603, 0.921] | 26 |
| SUM filtrata · prima chiamata | µs | 109,666 → 106,416 | 0.966× [0.865, 1.000] | 148,125 → 134,500 | 1.036× [0.891, 1.087] | 44,208 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,791 → 2,333 | 1.001× [0.868, 1.366] | 1,917 → 1,958 | 0.955× [0.796, 1.217] | 34,542 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,625 → 1,833 | 1.000× [0.862, 1.222] | 1,708 → 1,791 | 1.000× [0.796, 1.146] | 33,917 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 9,750 → 8,333 | 0.855× [0.780, 1.066] | 7,542 → 9 | 1.279× [0.884, 1.286] | 36,083 |
| GROUP BY COUNT · prima chiamata | µs | 207,458 → 210,125 | 1.000× [0.810, 1.017] | 236 → 237,916 | 1.008× [0.750, 1.060] | 158,542 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 4,417 → 6,833 | 1.023× [0.905, 1.547] | 3,834 → 4,167 | 0.922× [0.865, 1.087] | 131,458 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 2,833 → 3,209 | 1.108× [0.779, 1.133] | 2,959 → 3,333 | 0.943× [0.837, 1.176] | 128,333 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 10,584 → 11,916 | 1.126× [1.024, 2.511] | 10,958 → 9,333 | 0.852× [0.833, 0.876] | 143,750 |
| Ricerca puntuale · prima chiamata | µs | 41,375 → 46,041 | 1.144× [0.974, 1.345] | 76,833 → 76,041 | 1.047× [0.970, 1.222] | 8,083 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,375 → 1,500 | 0.970× [0.677, 1.200] | 1,291 → 1,458 | 1.100× [0.929, 1.129] | 4,500 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,167 → 1,208 | 1.035× [0.820, 1.115] | 1,209 → 1,250 | 1.034× [0.825, 1.071] | 4 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,375 → 5,334 | 1.105× [0.447, 1.391] | 5,292 → 5,166 | 0.957× [0.882, 1.078] | 5,375 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 68,292 → 69,334 | 0.986× [0.863, 1.154] | 99,208 → 108,208 | 1.017× [0.791, 1.162] | 34,958 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 8,542 → 13,250 | 1.317× [0.855, 1.590] | 10,959 → 12,708 | 1.160× [0.814, 1.456] | 32,500 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,125 → 8,875 | 1.092× [0.904, 1.134] | 8,667 → 9,083 | 1.053× [0.813, 1.053] | 26,209 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 17,209 → 16,917 | 0.872× [0.683, 1.198] | 16,250 → 18,125 | 1.115× [0.533, 1.300] | 39,667 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 544 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 7,938 → 8,062 | 1.014× [1.004, 1.018] | 8,016 → 8,031 | 1.002× [0.988, 1.010] | 6,625 |
| Picco RSS, consolidamento | MiB | — | — | 8,234 → 8,219 | 1.000× [0.985, 1.004] | — |
| Picco RSS, caricamento sql | MiB | 7,344 → 7,500 | 1.019× [1.013, 1.021] | 7,422 → 7,516 | 1.013× [1.004, 1.021] | 6,625 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 544 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 557,06 → 557,06 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,500 → 6,547 | 1.007× [1.007, 1.007] | 6,500 → 6,547 | 1.007× [1.005, 1.007] | 6,500 |
| Picco RSS | MiB | 8,875 → 8,953 | 1.004× [1.000, 1.021] | 9,078 → 9,188 | 1.003× [0.993, 1.012] | 6,875 |
| Picco RSS, riapertura | MiB | 8,859 → 8,953 | 1.004× [1.002, 1.021] | 9,078 → 9,188 | 1.005× [0.995, 1.012] | 6,875 |
| Picco RSS, transazione con rollback | MiB | 8,844 → 8,938 | 1.005× [1.004, 1.023] | 9,078 → 9,125 | 1.003× [0.985, 1.009] | 6,859 |
| RSS corrente | MiB | 8,875 → 8,953 | 1.004× [1.000, 1.021] | 9,078 → 9,188 | 1.003× [0.993, 1.012] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,475 → 1,475 | 1.000× [1.000, 1.000] | 1,500 → 1,500 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 20,139 → 20,139 | 1.000× [1.000, 1.000] | 34,816 → 34,816 | 1.000× [1.000, 1.000] | 6,144 |
| Potenza media attribuita | W | 0,2700 → 0,2634 | 0.995× [0.975, 1.065] | 0,2147 → 0,2200 | 1.103× [1.004, 1.946] | 0,5057 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 34 → 34 | 1.029× [0.971, 1.062] | 48 → 48 | 1.000× [0.980, 1.064] | 21 |
| CPU totale per riga logica del carico | ns/riga | 5.636 → 5.496 | 0.975× [0.947, 1.024] | 7.155 → 7.219 | 1.009× [0.896, 1.034] | 4.734 |
| CPU di sistema | ms | 3,776 → 3,618 | 0.958× [0.955, 1.031] | 4,678 → 4,690 | 1.001× [0.868, 1.003] | 2,389 |
| CPU totale | ms | 5,636 → 5,496 | 0.975× [0.947, 1.024] | 7,155 → 7,219 | 1.009× [0.896, 1.034] | 4,734 |
| CPU utente | ms | 1,860 → 1,878 | 1.010× [0.919, 1.012] | 2,477 → 2,529 | 1.021× [0.955, 1.097] | 2,345 |
| Occupazione CPU del processo | % | 16,58 → 16,48 | 0.980× [0.931, 0.994] | 13,83 → 14,80 | 1.030× [0.870, 1.070] | 23,84 |
| RSS corrente a fine telemetria | MiB | 8,875 → 8,953 | 1.004× [1.000, 1.021] | 9,078 → 9,188 | 1.003× [0.993, 1.012] | 6,859 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 472 → 472 | 1.000× [1.000, 1.000] | 816 → 816 | 1.000× [1.000, 1.000] | 144 |
| Velocità di scrittura attribuita | MiB/s | 12,950 → 12,386 | 0.983× [0.956, 1.019] | 15,808 → 15,834 | 0.997× [0.971, 1.060] | 6,976 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,610 → 9,505 | 1.020× [0.976, 1.084] | 11,043 → 11,128 | 1.040× [1.008, 2.004] | 10,195 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.610,14 → 9.505,39 | 1.020× [0.976, 1.084] | 11.043,44 → 11.128,10 | 1.040× [1.008, 2.004] | 10.194,68 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 225 → 227 | 0.996× [0.987, 1.041] | 238 → 242 | 0.996× [0.972, 1.017] | 102 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,875 → 8,953 | 1.004× [1.000, 1.021] | 9,078 → 9,188 | 1.003× [0.993, 1.012] | 6,875 |
| Intervallo wall della telemetria | ms | 35,593 → 37,215 | 1.017× [0.981, 1.046] | 50,409 → 50,328 | 1.003× [0.943, 1.030] | 20,158 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 15,867 → 15,876 | 0.942× [0.938, 1.001] | 14,837 → 14,795 | 1.063× [0.987, 1.073] | 8,295 |
| Commit | ms | 15,867 → 15,876 | 0.942× [0.938, 1.001] | 14,837 → 14,795 | 1.063× [0.987, 1.073] | 4,255 |
| Caricamento con tutte le fasi previste | ms | 19,391 → 19,407 | 0.955× [0.948, 1.001] | 34,286 → 35,363 | 1.031× [0.999, 1.059] | 13,052 |
| Righe, tutte le fasi previste | righe/s | 515.710,9 → 515.265,8 | 1.048× [0.999, 1.055] | 291.666,4 → 282.783,8 | 0.970× [0.944, 1.001] | 766.156,3 |
| Consolidamento | ms | — | — | 15,969 → 17,110 | 1.068× [0.940, 1.078] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 389.650,87 → 393.421,98 | 0.987× [0.936, 1.173] | 363.662,81 → 421.017,18 | 1.142× [1.011, 1.189] | 212.395,40 |
| Caricamento durevole | ms | 19,391 → 19,407 | 0.955× [0.948, 1.001] | 18,372 → 18,253 | 1.051× [0.991, 1.056] | 13,052 |
| Righe durevoli | righe/s | 515.710,9 → 515.265,8 | 1.048× [0.999, 1.055] | 544.318,9 → 547.857,7 | 0.951× [0.947, 1.009] | 766.156,3 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 52.816,72 → 47.003,97 | 0.943× [0.839, 0.988] | 51.679,59 → 50.933,61 | 0.978× [0.866, 1.118] | 50.251,26 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 288.450,44 → 348.845,32 | 1.206× [1.062, 1.349] | 360.386,33 → 377.358,49 | 1.003× [0.912, 1.122] | 3.345,79 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 214.288,78 → 217.391,30 | 0.980× [0.948, 1.149] | 201.686,10 → 198.997,05 | 1.012× [0.958, 1.068] | 784,68 |
| Caricamento SQL | ms | 3,524 → 3,531 | 1.004× [0.994, 1.009] | 3,433 → 3,458 | 1.003× [0.989, 1.007] | 4,732 |
| Righe caricate | righe/s | 2.837.717,5 → 2.831.791,8 | 0.996× [0.992, 1.006] | 2.912.692,1 → 2.892.228,9 | 0.997× [0.993, 1.011] | 2.113.364,7 |
| Apertura e DDL | ms | 21,580 → 20,757 | 0.971× [0.935, 0.990] | 20,719 → 20,989 | 1.027× [0.984, 1.041] | 9,614 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 431.592,58 → 394.726,45 | 0.915× [0.877, 0.940] | 481.881,26 → 413.804,52 | 0.859× [0.691, 1.229] | 220.604,46 |
| Riapertura | µs | 224,792 → 227,417 | 1.012× [0.986, 1.092] | 216,083 → 217,958 | 0.962× [0.945, 1.056] | 679,209 |
| Transazione con rollback | µs | 35,750 → 37,875 | 1.044× [0.997, 1.064] | 36,792 → 33,416 | 1.025× [0.908, 1.039] | 34,375 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 100.836,95 → 89.418,24 | 0.911× [0.887, 0.929] | 85.713,31 → 86.958,03 | 1.067× [0.827, 1.108] | 34.812,64 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 64,542 → 63,667 | 0.986× [0.940, 1.097] | 55,125 → 55,291 | 1.006× [0.977, 1.054] | 16,708 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,167 → 1,083 | 0.928× [0.807, 0.929] | 1,125 → 1 | 0.889× [0.889, 0.964] | 4,375 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,916 → 0,917 | 1.000× [0.881, 1.047] | 0,959 → 0,958 | 0.999× [0.875, 1.045] | 4,042 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,416 → 8,333 | 1.047× [0.808, 1.114] | 9,208 → 7,542 | 0.860× [0.784, 1.011] | 6,125 |
| Equi-JOIN · prima chiamata | µs | 71,750 → 71,834 | 1.095× [0.963, 1.256] | 56,667 → 61,250 | 1.072× [1.002, 1.081] | 38,625 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 15,125 → 19,291 | 1.282× [1.047, 1.297] | 16,541 → 14,542 | 0.989× [0.826, 1.010] | 18,209 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13 → 13,292 | 1.046× [0.927, 1.106] | 13 → 13 | 1.023× [0.981, 1.244] | 15,542 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,167 → 33,959 | 1.044× [0.911, 1.158] | 31,750 → 33,792 | 0.991× [0.971, 1.388] | 24,500 |
| SUM filtrata · prima chiamata | µs | 705,542 → 698,583 | 0.991× [0.986, 1.027] | 757,125 → 777,250 | 1.001× [0.974, 1.029] | 309,167 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 2 → 1,708 | 0.930× [0.836, 0.959] | 1,708 → 1,666 | 0.975× [0.907, 1.154] | 298,583 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,666 → 1,583 | 0.926× [0.907, 1.027] | 1,541 → 1,542 | 1.058× [0.830, 1.081] | 297,833 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7 → 6,584 | 0.917× [0.898, 1.080] | 6,833 → 6,792 | 0.987× [0.911, 1.152] | 300,583 |
| GROUP BY COUNT · prima chiamata | ms | 1,627 → 1,696 | 1.042× [1.038, 1.072] | 1,724 → 1,756 | 1.025× [1.009, 1.035] | 1,375 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.987× [0.742, 1.103] | 0,004 → 0,004 | 1.000× [0.989, 1.034] | 1,262 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.031× [0.958, 1.138] | 0,003 → 0,003 | 1.000× [0.987, 1.029] | 1,260 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,010 → 0,009 | 0.878× [0.869, 1.049] | 0,011 → 0,009 | 0.849× [0.812, 1.083] | 1,282 |
| Ricerca puntuale · prima chiamata | µs | 39,125 → 43,750 | 1.118× [1.115, 1.124] | 61,583 → 62,959 | 1.026× [1.022, 1.033] | 8,791 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,417 → 1,542 | 1.107× [0.903, 1.176] | 1,334 → 1,250 | 0.937× [0.857, 1.162] | 4,250 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,167 → 1,292 | 1.036× [0.912, 1.178] | 1,125 → 1,167 | 1.037× [1.000, 1.154] | 3,958 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,250 → 4,833 | 1.183× [1.079, 1.250] | 4,667 → 6,875 | 1.320× [1.071, 1.777] | 5,541 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 62,917 → 66,375 | 1.055× [0.992, 1.103] | 90,084 → 98,333 | 1.007× [0.987, 1.123] | 37,709 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 8,500 → 11,917 | 1.342× [1.201, 1.459] | 8,417 → 10,167 | 1.074× [1.038, 1.238] | 29,709 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 7,792 → 8,292 | 1.064× [1.054, 1.076] | 7,750 → 8,583 | 1.039× [1.030, 1.140] | 25,792 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 14,542 → 14,833 | 0.971× [0.921, 1.020] | 25,542 → 17,333 | 0.666× [0.602, 1.593] | 30,500 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,953 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 9,312 → 9,281 | 0.997× [0.995, 1.007] | 9,328 → 9,312 | 0.998× [0.993, 1.010] | 6,750 |
| Picco RSS, consolidamento | MiB | — | — | 9,547 → 9,562 | 0.998× [0.995, 1.007] | — |
| Picco RSS, caricamento sql | MiB | 7,500 → 7,562 | 1.008× [0.998, 1.019] | 7,516 → 7,578 | 1.008× [1.004, 1.025] | 6,750 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,953 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 204,80 → 204,80 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,516 → 6,547 | 1.005× [1.005, 1.007] | 6,500 → 6,547 | 1.007× [1.007, 1.012] | 6,516 |
| Picco RSS | MiB | 10,125 → 10,172 | 1.003× [0.991, 1.015] | 10,422 → 10,453 | 1.003× [0.997, 1.009] | 7,312 |
| Picco RSS, riapertura | MiB | 10,125 → 10,172 | 1.003× [0.991, 1.014] | 10,422 → 10,438 | 1.001× [0.999, 1.009] | 7,234 |
| Picco RSS, transazione con rollback | MiB | 10,109 → 10,141 | 1.003× [0.989, 1.014] | 10,406 → 10,422 | 1.000× [0.998, 1.014] | 7,234 |
| RSS corrente | MiB | 10,125 → 10,172 | 1.003× [0.991, 1.015] | 10,422 → 10,453 | 1.003× [0.997, 1.009] | 7,312 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,421 → 2,421 | 1.000× [1.000, 1.000] | 2,484 → 2,484 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,411 → 10,411 | 1.000× [1.000, 1.000] | 21,197 → 21,197 | 1.000× [1.000, 1.000] | 1,502 |
| Potenza media attribuita | W | 0,3509 → 0,3603 | 1.039× [1.027, 1.052] | 0,3952 → 0,3917 | 0.991× [0.962, 1.011] | 0,8562 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 36 → 35 | 1.000× [0.972, 1.029] | 52 → 52 | 1.000× [0.981, 1.000] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.229,70 → 1.247,70 | 1.015× [0.985, 1.019] | 1.786,30 → 1.754,90 | 1.004× [0.982, 1.006] | 1.804 |
| CPU di sistema | ms | 5,159 → 5,155 | 0.999× [0.926, 1.009] | 7,263 → 6,731 | 0.980× [0.927, 0.983] | 2,948 |
| CPU totale | ms | 12,297 → 12,477 | 1.015× [0.985, 1.019] | 17,863 → 17,549 | 1.004× [0.982, 1.006] | 18,040 |
| CPU utente | ms | 7,138 → 7,322 | 1.026× [1.026, 1.028] | 10,600 → 10,824 | 1.021× [1.018, 1.023] | 15,075 |
| Occupazione CPU del processo | % | 27,30 → 28,63 | 1.043× [1.016, 1.049] | 30,55 → 29,40 | 0.961× [0.952, 1.011] | 53,61 |
| RSS corrente a fine telemetria | MiB | 10,125 → 10,172 | 1.003× [0.991, 1.015] | 10,422 → 10,453 | 1.003× [0.997, 1.009] | 7,297 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,383 → 2,383 | 1.000× [1.000, 1.000] | 4,852 → 4,852 | 1.000× [1.000, 1.000] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 52,906 → 54,446 | 1.029× [1.028, 1.031] | 83,915 → 81,285 | 0.969× [0.958, 1.004] | 10,198 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,805 → 15,936 | 1.008× [0.998, 1.023] | 22,949 → 23,113 | 1.007× [1.004, 1.023] | 28,602 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.580,52 → 1.593,62 | 1.008× [0.998, 1.023] | 2.294,88 → 2.311,30 | 1.007× [1.004, 1.023] | 2.860,24 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 305 → 305 | 0.997× [0.971, 1.023] | 324 → 324 | 1.000× [0.985, 1.009] | 130 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 10,125 → 10,172 | 1.003× [0.991, 1.015] | 10,422 → 10,453 | 1.003× [0.997, 1.009] | 7,312 |
| Intervallo wall della telemetria | ms | 45,038 → 43,765 | 0.972× [0.970, 0.973] | 57,815 → 59,686 | 1.032× [0.996, 1.044] | 33,708 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 19,131 → 17,918 | 0.937× [0.916, 1.047] | 19,111 → 18,970 | 0.992× [0.948, 0.994] | 10,662 |
| Commit | ms | 19,131 → 17,918 | 0.937× [0.916, 1.047] | 19,111 → 18,970 | 0.992× [0.948, 0.994] | 5,576 |
| Caricamento con tutte le fasi previste | ms | 49,909 → 50,900 | 1.020× [0.980, 1.045] | 73,884 → 73,885 | 1.000× [0.958, 1.078] | 40,246 |
| Righe, tutte le fasi previste | righe/s | 200.366,5 → 196.462,5 | 0.981× [0.956, 1.021] | 135.346,8 → 135.345,7 | 1.000× [0.927, 1.044] | 248.469,8 |
| Consolidamento | ms | — | — | 23,937 → 23,068 | 0.963× [0.956, 1.241] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 552.913,86 → 519.480,52 | 0.973× [0.912, 0.987] | 566.059,10 → 552.975,01 | 0.977× [0.926, 1.066] | 76.239,27 |
| Caricamento durevole | ms | 49,909 → 50,900 | 1.020× [0.980, 1.045] | 49,928 → 49,886 | 1.000× [0.959, 1.018] | 40,246 |
| Righe durevoli | righe/s | 200.366,5 → 196.462,5 | 0.981× [0.956, 1.021] | 200.288,9 → 200.458,0 | 1.000× [0.983, 1.042] | 248.469,8 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 58.167,94 → 53.073,49 | 0.937× [0.898, 0.993] | 54.201,72 → 58.337,61 | 1.076× [0.907, 1.259] | 55.070,32 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 304.599,45 → 338.043,40 | 0.963× [0.944, 1.229] | 358.166,19 → 354.007,36 | 0.985× [0.980, 1.003] | 3.139,55 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 166.206,83 → 178.577,81 | 1.031× [0.726, 1.433] | 243.914,34 → 219.384,84 | 0.905× [0.776, 1.047] | 769,13 |
| Caricamento SQL | ms | 30,448 → 31,557 | 1.044× [1.020, 1.072] | 30,816 → 30,915 | 1.005× [0.966, 1.033] | 29,715 |
| Righe caricate | righe/s | 328.432,8 → 316.891,1 | 0.958× [0.933, 0.980] | 324.501,5 → 323.463,2 | 0.995× [0.968, 1.035] | 336.530,4 |
| Apertura e DDL | ms | 20,270 → 20,432 | 1.004× [0.998, 1.057] | 21,078 → 20,653 | 1.035× [0.973, 1.045] | 9,426 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 335.188,04 → 256.397,11 | 0.763× [0.752, 0.987] | 327.868,85 → 284.365,58 | 0.867× [0.826, 0.931] | 46.856,84 |
| Riapertura | µs | 239 → 250,500 | 1.122× [0.958, 1.155] | 246,958 → 231,209 | 0.938× [0.919, 1.005] | 709,083 |
| Transazione con rollback | µs | 44,541 → 49,292 | 1.107× [1.063, 1.119] | 43,541 → 43,167 | 1.013× [0.989, 1.051] | 15,583 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 29.411,76 → 27.985,18 | 0.964× [0.920, 0.981] | 29.426,30 → 29.563,93 | 0.996× [0.966, 1.042] | 7.354,29 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 74,375 → 81,334 | 1.094× [1.024, 1.208] | 76,625 → 70,416 | 0.893× [0.833, 0.975] | 26,167 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,125 → 1,084 | 0.964× [0.896, 1.250] | 1 → 1,042 | 1.042× [0.857, 1.042] | 13 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,916 → 0,917 | 1.001× [1.000, 1.048] | 0,916 → 0,916 | 0.956× [0.955, 1.096] | 12,042 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,750 → 5,166 | 1.088× [1.054, 1.095] | 4,750 → 4,833 | 1.045× [0.939, 1.070] | 14,042 |
| Equi-JOIN · prima chiamata | µs | 68,167 → 76,209 | 1.080× [1.040, 1.292] | 71,500 → 60,917 | 0.852× [0.802, 0.984] | 35,167 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 13,167 → 14,959 | 1.087× [1.057, 1.173] | 15,166 → 14,166 | 0.934× [0.886, 1.090] | 18,833 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,291 → 13,375 | 1.063× [1.034, 1.115] | 12,583 → 13 | 1.033× [0.945, 1.054] | 15,167 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 32,916 → 32,875 | 1.001× [0.940, 1.001] | 33,541 → 28,958 | 0.861× [0.843, 1.119] | 21,125 |
| SUM filtrata · prima chiamata | µs | 786,542 → 791,667 | 1.007× [0.999, 1.111] | 794,791 → 750 | 0.953× [0.939, 0.980] | 329 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,958 → 1,833 | 0.936× [0.857, 1.073] | 1,667 → 1,708 | 1.000× [0.976, 1.025] | 319,042 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,542 → 1,584 | 0.973× [0.927, 1.108] | 1,584 → 1,542 | 0.973× [0.948, 0.973] | 316 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,125 → 7,209 | 1.012× [0.862, 1.199] | 6,917 → 7,208 | 1.024× [1.012, 1.073] | 320,917 |
| GROUP BY COUNT · prima chiamata | ms | 1,735 → 1,739 | 1.003× [0.986, 1.037] | 1,720 → 1,738 | 1.006× [0.997, 1.035] | 1,341 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,005 → 0,006 | 1.246× [0.539, 1.750] | 0,003 → 0,003 | 1.040× [0.986, 1.486] | 1,301 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.028× [0.886, 1.095] | 0,003 → 0,003 | 1.000× [0.955, 1.076] | 1,291 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,013 → 0,009 | 0.700× [0.661, 1.108] | 0,008 → 0,008 | 0.990× [0.936, 1.208] | 1,305 |
| Ricerca puntuale · prima chiamata | µs | 42,666 → 49,416 | 1.133× [1.109, 1.375] | 102,292 → 92,375 | 0.928× [0.876, 1.040] | 33,208 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,292 → 2,834 | 1.231× [1.031, 1.291] | 2,209 → 2,292 | 1.079× [1.019, 1.254] | 21,375 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,292 | 1.062× [1.037, 1.100] | 2,041 → 2,042 | 1.000× [0.980, 1.082] | 19,125 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,209 → 6,875 | 1.134× [1.100, 1.215] | 6,542 → 6,375 | 1.151× [0.944, 1.280] | 23,333 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 173,500 → 172,042 | 0.912× [0.902, 1.212] | 254,917 → 236,375 | 0.948× [0.927, 1.011] | 161,250 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,458 → 34,250 | 1.033× [1.024, 1.107] | 32,500 → 32,250 | 0.992× [0.971, 1.078] | 135,042 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,667 → 31,666 | 0.992× [0.984, 1.024] | 31,583 → 31,916 | 1.011× [1.000, 1.029] | 131,875 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 38,875 → 43,542 | 1.120× [1.039, 1.146] | 37,917 → 39,375 | 1.038× [0.888, 1.106] | 137,500 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 11,547 → 11,531 | 0.999× [0.995, 1.003] | 11,594 → 11,656 | 1.005× [1.004, 1.008] | 7,969 |
| Picco RSS, consolidamento | MiB | — | — | 13,125 → 13,141 | 1.001× [1.001, 1.006] | — |
| Picco RSS, caricamento sql | MiB | 8,141 → 8,141 | 1.000× [0.998, 1.006] | 8,172 → 8,250 | 1.011× [1.010, 1.014] | 7,969 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 280,17 → 280,17 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,562 | 1.005× [1.005, 1.007] | 6,531 → 6,578 | 1.007× [1.007, 1.010] | 6,516 |
| Picco RSS | MiB | 12,594 → 12,609 | 1.001× [0.999, 1.020] | 14,141 → 14,359 | 1.015× [1.001, 1.026] | 8,688 |
| Picco RSS, riapertura | MiB | 12,594 → 12,609 | 1.001× [0.999, 1.020] | 14,141 → 14,344 | 1.014× [1.001, 1.026] | 8,594 |
| Picco RSS, transazione con rollback | MiB | 12,578 → 12,562 | 0.999× [0.999, 1.018] | 14,125 → 14,312 | 1.013× [1.001, 1.025] | 8,578 |
| RSS corrente | MiB | 12,594 → 12,609 | 1.001× [0.999, 1.020] | 14,141 → 14,359 | 1.015× [1.001, 1.026] | 8,688 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,925 → 3,925 | 1.000× [1.000, 1.000] | 4,114 → 4,114 | 1.000× [1.000, 1.000] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,492 → 2,492 | 1.000× [1.000, 1.000] | 4,803 → 4,803 | 1.000× [1.000, 1.000] | 0,828 |
| Potenza media attribuita | W | 0,7698 → 0,7736 | 1.005× [0.963, 1.017] | 0,7167 → 0,7231 | 1.007× [0.939, 1.016] | 1,0862 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 39 → 40 | 1.026× [0.975, 1.026] | 60 → 60 | 1.000× [0.983, 1.033] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.146,90 → 4.275,10 | 1.051× [1.014, 1.053] | 5.327,90 → 5.280,20 | 0.991× [0.958, 1.029] | 4.724,20 |
| CPU di sistema | ms | 8,090 → 8 | 0.987× [0.984, 1.140] | 12,804 → 12,316 | 0.962× [0.891, 1.034] | 6,038 |
| CPU totale | ms | 41,469 → 42,751 | 1.051× [1.014, 1.053] | 53,279 → 52,802 | 0.991× [0.958, 1.029] | 47,242 |
| CPU utente | ms | 33,484 → 34,547 | 1.032× [1.021, 1.068] | 40,475 → 40,566 | 1.000× [0.979, 1.027] | 41,204 |
| Occupazione CPU del processo | % | 56,17 → 57,32 | 1.028× [1.000, 1.038] | 53,78 → 54,08 | 0.984× [0.929, 1.034] | 75,95 |
| RSS corrente a fine telemetria | MiB | 12,594 → 12,609 | 1.001× [0.999, 1.020] | 14,141 → 14,359 | 1.015× [1.001, 1.026] | 8,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,703 → 5,703 | 1.000× [1.000, 1.000] | 10,992 → 10,992 | 1.000× [1.000, 1.000] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 76,886 → 75,783 | 0.986× [0.952, 1.014] | 110,947 → 111,301 | 1.005× [0.937, 1.026] | 30,640 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 57,112 → 57,978 | 1.012× [1.003, 1.020] | 71,005 → 71,196 | 1.002× [0.982, 1.011] | 67,403 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.711,19 → 5.797,77 | 1.012× [1.003, 1.020] | 7.100,53 → 7.119,60 | 1.002× [0.982, 1.011] | 6.740,27 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 463 → 461 | 0.996× [0.991, 1.029] | 562 → 573 | 1.020× [0.997, 1.036] | 218 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 12,594 → 12,609 | 1.001× [0.999, 1.020] | 14,141 → 14,359 | 1.015× [1.001, 1.026] | 8,688 |
| Intervallo wall della telemetria | ms | 74,176 → 75,256 | 1.015× [0.987, 1.051] | 99,076 → 98,761 | 0.995× [0.974, 1.067] | 61,831 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 74,090 → 74,819 | 1.010× [0.842, 1.140] | 74,964 → 64,290 | 0.896× [0.783, 1.036] | 28,971 |
| Commit | ms | 74,090 → 74,819 | 1.010× [0.842, 1.140] | 74,964 → 64,290 | 0.896× [0.783, 1.036] | 7,723 |
| Caricamento con tutte le fasi previste | ms | 359,757 → 362,628 | 1.001× [0.976, 1.032] | 497,680 → 471,103 | 0.950× [0.942, 0.957] | 353,641 |
| Righe, tutte le fasi previste | righe/s | 277.965,3 → 275.764,9 | 0.999× [0.969, 1.024] | 200.932,1 → 212.268,0 | 1.052× [1.045, 1.061] | 282.773,0 |
| Consolidamento | ms | — | — | 122,453 → 117,128 | 0.950× [0.896, 0.989] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 508.388,41 → 535.733,42 | 1.080× [0.917, 1.083] | 521.757,28 → 555.555,56 | 1.070× [1.018, 1.088] | 531,61 |
| Caricamento durevole | ms | 359,757 → 362,628 | 1.001× [0.976, 1.032] | 369,624 → 354,811 | 0.959× [0.938, 0.960] | 353,641 |
| Righe durevoli | righe/s | 277.965,3 → 275.764,9 | 0.999× [0.969, 1.024] | 270.545,1 → 281.840,4 | 1.043× [1.042, 1.066] | 282.773,0 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 57.006,69 → 54.054,05 | 0.948× [0.829, 1.029] | 36.308,18 → 53.144,56 | 1.464× [0.946, 1.785] | 54.919,71 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 239.532,43 → 206.177,06 | 0.761× [0.709, 1.280] | 193.229,25 → 246.913,58 | 1.202× [0.933, 1.415] | 191,19 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 199.664,56 → 224.315,84 | 1.145× [0.991, 1.220] | 218.188,17 → 233.929,07 | 1.077× [1.027, 1.100] | 51,17 |
| Caricamento SQL | ms | 285,232 → 288,507 | 1.008× [0.999, 1.011] | 304,294 → 289,954 | 0.949× [0.944, 1.007] | 324,683 |
| Righe caricate | righe/s | 350.591,4 → 346.612,5 | 0.992× [0.989, 1.001] | 328.629,2 → 344.882,2 | 1.054× [0.993, 1.059] | 307.992,8 |
| Apertura e DDL | ms | 21,139 → 21,365 | 1.021× [0.926, 1.052] | 21,933 → 22,414 | 1.022× [0.954, 1.077] | 10,012 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 340.901,34 → 299.257,84 | 0.885× [0.777, 0.927] | 334.246,94 → 327.868,85 | 0.978× [0.737, 0.984] | 44.776,39 |
| Riapertura | µs | 243,167 → 251,625 | 1.035× [1.019, 1.056] | 285,625 → 250,708 | 0.976× [0.842, 0.994] | 828,917 |
| Transazione con rollback | µs | 49,250 → 56,084 | 1.164× [0.964, 1.202] | 56,959 → 52,542 | 1.026× [0.807, 1.042] | 22,583 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 29.895,54 → 28.070,18 | 0.939× [0.911, 0.984] | 28.341,94 → 29.013,43 | 0.998× [0.983, 1.037] | 7.102,26 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,109 → 0,106 | 0.888× [0.639, 1.437] | 0,104 → 0,081 | 0.821× [0.720, 0.951] | 2,053 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.929× [0.866, 1.037] | 0,001 → 0,001 | 1.000× [0.857, 1.084] | 1,869 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000958 | 0.958× [0.917, 1.045] | 0,000958 → 0,000917 | 1.044× [0.913, 1.048] | 1,863 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 0.935× [0.926, 1.127] | 0,005 → 0,005 | 0.904× [0.853, 0.984] | 1,903 |
| Equi-JOIN · prima chiamata | µs | 59,750 → 66,667 | 1.045× [1.028, 1.149] | 72,792 → 67,041 | 1.094× [0.894, 1.143] | 41,375 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,125 → 15,541 | 1.147× [1.100, 1.174] | 17,500 → 14,958 | 0.798× [0.783, 1.152] | 17,500 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,583 → 13 | 1.037× [1.016, 1.076] | 12,750 → 13,042 | 1.023× [0.825, 1.057] | 15,917 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,750 → 30,459 | 0.942× [0.880, 1.398] | 57,459 → 31,083 | 0.674× [0.322, 1.083] | 22,333 |
| SUM filtrata · prima chiamata | ms | 8,421 → 8,514 | 1.001× [0.911, 1.096] | 8,057 → 7,523 | 0.937× [0.892, 1.011] | 5,270 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.174× [0.911, 1.205] | 0,002 → 0,002 | 0.904× [0.875, 1.459] | 5,225 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 1.054× [0.974, 1.167] | 0,002 → 0,002 | 0.977× [0.926, 0.999] | 5,215 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,014 → 0,017 | 1.434× [0.685, 1.491] | 0,017 → 0,013 | 0.786× [0.651, 0.918] | 5,251 |
| GROUP BY COUNT · prima chiamata | ms | 8,342 → 8,614 | 0.999× [0.949, 1.069] | 8,340 → 7,982 | 0.937× [0.923, 1.046] | 20,034 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.986× [0.839, 1.014] | 0,003 → 0,003 | 1.000× [1.000, 1.012] | 19,516 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.048× [0.957, 1.049] | 0,003 → 0,003 | 0.969× [0.919, 1.000] | 19,289 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,010 → 0,010 | 0.916× [0.695, 0.980] | 0,011 → 0,009 | 0.899× [0.813, 0.922] | 19,809 |
| Ricerca puntuale · prima chiamata | µs | 43,209 → 46,042 | 0.982× [0.941, 1.066] | 114,584 → 103,541 | 1.023× [0.858, 1.066] | 53,584 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,250 → 2,458 | 1.157× [1.037, 1.278] | 2,208 → 2,208 | 1.000× [1.000, 2.055] | 21,708 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,042 → 2,083 | 1.020× [0.979, 1.125] | 2,042 → 2,042 | 1.042× [1.000, 1.100] | 20,167 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,500 → 6,584 | 1.205× [1.082, 1.228] | 6 → 6,333 | 1.042× [0.994, 1.063] | 25,291 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 151,333 → 153,292 | 1.027× [1.013, 1.053] | 250,375 → 249,209 | 1.057× [0.913, 1.072] | 166,667 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,542 → 33,750 | 1.037× [1.033, 1.061] | 32,458 → 33,625 | 1.041× [1.003, 1.041] | 139,959 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,958 → 31,542 | 0.991× [0.984, 0.997] | 31,375 → 31,459 | 1.008× [0.999, 1.009] | 135,417 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 37 → 45,959 | 1.237× [1.066, 1.398] | 41,167 → 40,500 | 0.980× [0.963, 1.065] | 145,334 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 13,984 → 13,953 | 0.998× [0.992, 0.998] | 13,984 → 14 | 0.999× [0.999, 1.002] | 9,312 |
| Picco RSS, consolidamento | MiB | — | — | 14,781 → 14,734 | 0.997× [0.994, 0.998] | — |
| Picco RSS, caricamento sql | MiB | 8,141 → 8,156 | 1.002× [0.994, 1.006] | 8,172 → 8,188 | 1.000× [0.998, 1.004] | 9,312 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 252,64 → 252,64 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,578 | 1.007× [1.002, 1.012] | 6,531 → 6,562 | 1.007× [1.002, 1.010] | 6,516 |
| Picco RSS | MiB | 14,859 → 15,031 | 1.011× [1.004, 1.013] | 15,844 → 15,969 | 1.008× [1.000, 1.009] | 11,672 |
| Picco RSS, riapertura | MiB | 14,859 → 15,031 | 1.011× [1.004, 1.013] | 15,844 → 15,969 | 1.008× [1.000, 1.009] | 11,672 |
| Picco RSS, transazione con rollback | MiB | 14,859 → 15 | 1.009× [1.005, 1.011] | 15,828 → 15,953 | 1.008× [1.001, 1.009] | 11,641 |
| RSS corrente | MiB | 14,859 → 15,031 | 1.011× [1.004, 1.013] | 15,844 → 15,969 | 1.008× [1.000, 1.009] | 11,672 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,123 → 5,123 | 1.000× [1.000, 1.000] | 5,315 → 5,315 | 1.000× [1.000, 1.000] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,896 → 2,896 | 1.000× [1.000, 1.000] | 5,594 → 5,594 | 1.000× [1.000, 1.000] | 0,885 |
| Potenza media attribuita | W | 1,2753 → 1,2646 | 1.013× [0.972, 1.024] | 1,1900 → 1,2437 | 1.045× [1.037, 1.049] | 1,2880 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 61 → 57 | 0.919× [0.902, 1.053] | 129 → 128 | 0.984× [0.970, 1.032] | 38 |
| CPU totale per riga logica del carico | ns/riga | 3.648,65 → 3.688,09 | 1.001× [0.973, 1.042] | 4.832,42 → 4.575,71 | 0.952× [0.937, 0.958] | 5.108,93 |
| CPU di sistema | ms | 58,815 → 60,775 | 0.967× [0.772, 1.294] | 93,846 → 84,846 | 0.918× [0.745, 0.994] | 78,474 |
| CPU totale | ms | 364,865 → 368,809 | 1.001× [0.973, 1.042] | 483,242 → 457,571 | 0.952× [0.937, 0.958] | 510,893 |
| CPU utente | ms | 307,051 → 309,413 | 1.008× [1.003, 1.011] | 389,396 → 373,950 | 0.960× [0.950, 0.993] | 432,367 |
| Occupazione CPU del processo | % | 90,81 → 90,92 | 1.004× [0.996, 1.006] | 89,55 → 89,21 | 0.999× [0.989, 0.999] | 96,60 |
| RSS corrente a fine telemetria | MiB | 14,859 → 15,031 | 1.011× [1.004, 1.013] | 15,844 → 15,969 | 1.008× [1.000, 1.009] | 11,656 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,285 → 66,285 | 1.000× [1.000, 1.000] | 128,047 → 128,047 | 1.000× [1.000, 1.000] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 165,353 → 163,410 | 1.003× [0.966, 1.024] | 237,345 → 249,658 | 1.049× [1.043, 1.056] | 38,283 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 511,237 → 512,939 | 1.007× [1.001, 1.010] | 641,520 → 637,854 | 0.994× [0.994, 0.996] | 680,709 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.112,37 → 5.129,39 | 1.007× [1.001, 1.010] | 6.415,20 → 6.378,54 | 0.994× [0.994, 0.996] | 6.807,09 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 608 → 616 | 1.012× [1.002, 1.015] | 671 → 676 | 1.007× [0.996, 1.009] | 409 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,859 → 15,031 | 1.011× [1.004, 1.013] | 15,844 → 15,969 | 1.008× [1.000, 1.009] | 11,672 |
| Intervallo wall della telemetria | ms | 400,870 → 405,636 | 0.997× [0.977, 1.035] | 539,497 → 512,888 | 0.953× [0.947, 0.959] | 528,853 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 602,433 → 579,702 | 0.942× [0.886, 1.018] | 593,738 → 593,037 | 0.999× [0.993, 1.013] | 113,753 |
| Commit | ms | 602,433 → 579,702 | 0.942× [0.886, 1.018] | 593,738 → 593,037 | 0.999× [0.993, 1.013] | 8,991 |
| Caricamento con tutte le fasi previste | s | 3,390 → 3,411 | 1.006× [0.969, 1.018] | 4,576 → 4,641 | 1.014× [1.008, 1.043] | 3,319 |
| Righe, tutte le fasi previste | righe/s | 294.977,2 → 293.204,9 | 0.994× [0.982, 1.032] | 218.536,7 → 215.451,5 | 0.986× [0.959, 0.992] | 301.326,6 |
| Consolidamento | s | — | — | 1,186 → 1,182 | 1.005× [0.992, 1.013] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 510.673,07 → 504.286,43 | 0.941× [0.890, 1.086] | 510.620,92 → 542.947,12 | 1.062× [1.013, 1.088] | 41,70 |
| Caricamento durevole | s | 3,390 → 3,411 | 1.006× [0.969, 1.018] | 3,389 → 3,457 | 1.018× [1.013, 1.054] | 3,319 |
| Righe durevoli | righe/s | 294.977,2 → 293.204,9 | 0.994× [0.982, 1.032] | 295.036,7 → 289.266,0 | 0.983× [0.949, 0.987] | 301.326,6 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 52.863,06 → 51.970,73 | 0.983× [0.807, 1.166] | 56.737,59 → 57.804,14 | 1.001× [0.998, 1.760] | 54.795,12 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 136.990,05 → 115.606,94 | 0.941× [0.520, 0.967] | 140.350,88 → 112.785,35 | 0.807× [0.679, 0.866] | 17,05 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 130.150,71 → 107.526,88 | 0.984× [0.522, 1.123] | 136.668,03 → 115.268,46 | 0.768× [0.718, 1.050] | 4,77 |
| Caricamento SQL | s | 2,802 → 2,853 | 1.018× [0.975, 1.032] | 2,815 → 2,867 | 1.018× [1.016, 1.067] | 3,205 |
| Righe caricate | righe/s | 356.852,4 → 350.471,9 | 0.982× [0.969, 1.026] | 355.209,7 → 348.782,0 | 0.982× [0.937, 0.984] | 312.021,7 |
| Apertura e DDL | ms | 23,028 → 25,085 | 1.049× [0.980, 1.175] | 25,358 → 26,328 | 0.967× [0.958, 1.265] | 12,129 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 330.556,66 → 261.437,91 | 0.773× [0.623, 0.950] | 329.641,35 → 242.400,74 | 0.732× [0.729, 0.835] | 45.488,87 |
| Riapertura | ms | 0,361 → 0,380 | 1.018× [0.931, 1.331] | 0,320 → 0,283 | 1.004× [0.821, 1.043] | 1,044 |
| Transazione con rollback | µs | 75,041 → 73,792 | 0.981× [0.613, 1.428] | 54,584 → 58,375 | 0.973× [0.914, 1.172] | 27,625 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 29.476,79 → 27.586,05 | 0.977× [0.917, 1.012] | 29.600,34 → 28.742,24 | 0.971× [0.966, 0.995] | 6.994,64 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,114 → 0,118 | 1.191× [0.749, 1.282] | 0,116 → 0,111 | 0.959× [0.888, 1.011] | 24,445 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.897× [0.885, 1.030] | 0,001 → 0,001 | 0.960× [0.929, 1.000] | 23,926 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000916 → 0,000917 | 1.048× [0.913, 1.092] | 0,000917 → 0,000917 | 0.954× [0.881, 1.001] | 23,692 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,006 | 1.200× [0.864, 1.207] | 0,005 → 0,005 | 0.938× [0.905, 0.992] | 24,050 |
| Equi-JOIN · prima chiamata | µs | 77,750 → 82,084 | 1.041× [1.030, 1.282] | 64,500 → 63,416 | 1.052× [0.941, 1.097] | 39,417 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,167 → 14,333 | 0.835× [0.766, 1.525] | 14,709 → 13,708 | 0.923× [0.641, 0.949] | 17 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,167 → 13 | 0.994× [0.969, 1.047] | 12,792 → 12,958 | 1.013× [0.994, 1.027] | 16,583 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 30,459 → 31,333 | 1.042× [0.945, 1.213] | 30,667 → 31,416 | 1.023× [0.437, 1.041] | 22,208 |
| SUM filtrata · prima chiamata | ms | 86,202 → 84,138 | 0.971× [0.944, 1.020] | 79,089 → 79,098 | 1.002× [0.966, 1.102] | 59,900 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.122× [1.073, 1.429] | 0,002 → 0,002 | 1.119× [1.019, 1.121] | 58,723 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 1.083× [1.000, 1.132] | 0,002 → 0,002 | 1.051× [1.028, 1.139] | 57,349 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,029 → 0,036 | 1.057× [1.031, 1.793] | 0,029 → 0,036 | 1.255× [1.176, 1.598] | 60,259 |
| GROUP BY COUNT · prima chiamata | ms | 88,434 → 95,655 | 1.061× [1.014, 1.086] | 84,571 → 81,999 | 1.027× [0.970, 1.036] | 212,944 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.000× [1.000, 1.111] | 0,003 → 0,003 | 1.060× [0.964, 1.266] | 210,530 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.969× [0.943, 0.985] | 0,003 → 0,003 | 1.075× [0.938, 1.093] | 207,388 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,027 → 0,030 | 1.011× [0.883, 2.005] | 0,024 → 0,029 | 1.415× [0.776, 1.710] | 211,953 |
| Ricerca puntuale · prima chiamata | µs | 77,041 → 82,084 | 1.052× [0.954, 1.558] | 122,250 → 134,083 | 0.986× [0.921, 1.185] | 89,458 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,250 → 2,375 | 1.056× [1.038, 2.381] | 2,250 → 2,667 | 1.207× [1.091, 1.796] | 22,958 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,042 → 2,084 | 1.021× [1.000, 1.060] | 2,084 → 2,167 | 1.040× [1.040, 1.106] | 19,833 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,292 → 7,875 | 1.235× [1.086, 1.667] | 6,042 → 7,541 | 1.084× [1.077, 1.358] | 23,459 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 192,458 → 187,958 | 0.992× [0.771, 1.252] | 316,958 → 347,333 | 1.097× [0.938, 1.138] | 170,125 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,916 → 34,625 | 1.035× [0.939, 1.068] | 32,708 → 32,334 | 0.989× [0.965, 1.006] | 142,458 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 32,042 → 31,625 | 0.996× [0.980, 1.003] | 31,750 → 31,792 | 1.003× [0.983, 1.004] | 138,584 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 37,458 → 45,209 | 1.056× [1.003, 1.379] | 38,625 → 43,917 | 1.106× [1.018, 1.176] | 151,667 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 256,109 → 256,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 14,094 → 14,094 | 1.000× [0.999, 1.001] | 14,062 → 14,109 | 1.003× [0.999, 1.011] | 9,469 |
| Picco RSS, consolidamento | MiB | — | — | 14,469 → 14,469 | 1.000× [0.992, 1.005] | — |
| Picco RSS, caricamento sql | MiB | 8,156 → 8,219 | 1.008× [0.998, 1.010] | 8,156 → 8,234 | 1.006× [1.002, 1.023] | 9,469 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,500 → 240,500 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 136,12 → 136,12 | 1.000× [1.000, 1.000] | 252,18 → 252,18 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,578 | 1.007× [1.005, 1.010] | 6,547 → 6,578 | 1.005× [1.002, 1.007] | 6,516 |
| Picco RSS | MiB | 14,969 → 15,141 | 1.011× [1.001, 1.017] | 15,562 → 15,719 | 1.007× [1.000, 1.017] | 11,812 |
| Picco RSS, riapertura | MiB | 14,969 → 15,125 | 1.010× [1.001, 1.017] | 15,562 → 15,719 | 1.006× [1.000, 1.016] | 11,812 |
| Picco RSS, transazione con rollback | MiB | 14,953 → 15,125 | 1.011× [1.002, 1.017] | 15,531 → 15,703 | 1.008× [1.000, 1.017] | 11,812 |
| RSS corrente | MiB | 14,969 → 15,141 | 1.011× [1.001, 1.017] | 15,562 → 15,719 | 1.007× [1.000, 1.017] | 11,703 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,186 → 5,186 | 1.000× [0.992, 1.000] | 5,360 → 5,360 | 1.000× [0.988, 1.000] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,941 | 1.000× [0.992, 1.000] | 5,632 → 5,632 | 1.000× [0.988, 1.000] | 0,881 |
| Potenza media attribuita | W | 1,3682 → 1,3822 | 1.006× [0.995, 1.035] | 1,2958 → 1,2919 | 1.000× [0.964, 1.001] | 1,3086 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 113 → 137 | 1.212× [0.757, 1.270] | 597 → 637 | 0.988× [0.982, 1.074] | 92 |
| CPU totale per riga logica del carico | ns/riga | 3.555,35 → 3.588,61 | 1.009× [0.972, 1.018] | 4.686,16 → 4.755,25 | 1.015× [1.009, 1.044] | 5.075,74 |
| CPU di sistema | ms | 524,313 → 480,319 | 0.915× [0.914, 1.044] | 987,273 → 998,490 | 1.015× [0.987, 1.044] | 731,190 |
| CPU totale | s | 3,555 → 3,589 | 1.009× [0.972, 1.018] | 4,686 → 4,755 | 1.015× [1.009, 1.044] | 5,076 |
| CPU utente | s | 3,053 → 3,094 | 1.014× [0.981, 1.026] | 3,692 → 3,753 | 1.015× [1.015, 1.043] | 4,362 |
| Occupazione CPU del processo | % | 98,39 → 98,45 | 1.000× [1.000, 1.001] | 97,78 → 97,79 | 1.001× [0.999, 1.003] | 99,39 |
| RSS corrente a fine telemetria | MiB | 14,969 → 15,141 | 1.011× [1.001, 1.017] | 15,562 → 15,719 | 1.007× [1.000, 1.017] | 11,688 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 48 |
| Velocità di lettura attribuita | KiB/s | 0 → 0 | — | 0 → 0 | — | 8,804 |
| Byte scritti attribuiti dal sistema | GiB | 0,657 → 0,657 | 1.000× [0.992, 1.000] | 1,259 → 1,259 | 1.000× [0.988, 1.000] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 186,102 → 184,692 | 0.991× [0.974, 1.029] | 268,964 → 265,220 | 0.986× [0.946, 0.994] | 39,521 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 4,975 → 5,015 | 1.013× [1.006, 1.015] | 6,220 → 6,277 | 1.007× [1.007, 1.014] | 6,705 |
| Energia attribuita per riga logica del carico | nJ/riga | 4.975,41 → 5.014,92 | 1.013× [1.006, 1.015] | 6.220,22 → 6.277,40 | 1.007× [1.007, 1.014] | 6.704,88 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 615 → 623 | 1.013× [0.997, 1.021] | 653 → 660 | 1.006× [0.995, 1.020] | 421 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 2.000] | 1 → 1 | 1.000× [1.000, 1.000] | 7 |
| Picco RSS del processo a fine telemetria | MiB | 14,969 → 15,141 | 1.011× [1.001, 1.017] | 15,562 → 15,719 | 1.007× [1.000, 1.017] | 11,812 |
| Intervallo wall della telemetria | s | 3,617 → 3,645 | 1.009× [0.972, 1.018] | 4,792 → 4,860 | 1.014× [1.006, 1.045] | 5,104 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 79,43 → 81,83 | 1.034× [1.030, 1.059] | 79,13 → 77,77 | 0.967× [0.962, 1.030] | 91,11 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.096,88 → 1.114,06 | 1.016× [1.012, 1.022] | 1.154,44 → 1.142,14 | 1.005× [0.976, 1.067] | 52.778,50 |
| DELETE batch · frequenza di servizio | op/s | 73,96 → 76,17 | 1.033× [1.030, 1.056] | 74,07 → 72,88 | 0.967× [0.965, 1.032] | 90,94 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 92,01 → 92,98 | 0.988× [0.974, 1.032] | 92,10 → 91,61 | 1.000× [0.933, 1.003] | 90,08 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.455,93 → 3.431,01 | 1.006× [0.993, 1.027] | 3.542,95 → 3.405,18 | 0.983× [0.946, 1.016] | 18.257,34 |
| INSERT batch · frequenza di servizio | op/s | 89,62 → 90,51 | 0.988× [0.974, 1.032] | 89,77 → 89,26 | 0.998× [0.935, 1.003] | 89,61 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 78,81 → 80,28 | 1.026× [0.981, 1.034] | 77,85 → 77,35 | 0.987× [0.986, 0.994] | 83,66 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 680,27 → 666,37 | 1.026× [0.962, 1.044] | 631,34 → 631,91 | 0.998× [0.967, 1.032] | 31.323,44 |
| UPDATE batch · frequenza di servizio | op/s | 70,50 → 71,96 | 1.019× [0.988, 1.033] | 69,46 → 68,90 | 0.992× [0.984, 0.994] | 83,43 |
| Consolidamento | ms | 0 → 0 | — | 11,958 → 12,898 | 1.079× [0.621, 1.288] | 0 |
| Commit in preparazione | ms | 14,003 → 12,223 | 1.008× [0.749, 1.034] | 12,686 → 13,707 | 1.080× [1.000, 1.268] | 10,498 |
| Caricamento in preparazione | ms | 2,091 → 2,073 | 0.991× [0.780, 1.255] | 1,556 → 1,579 | 1.015× [0.978, 1.126] | 0,514 |
| Preparazione | ms | 37,024 → 36,529 | 0.963× [0.882, 1.022] | 47,507 → 50,458 | 1.036× [0.857, 1.236] | 21,501 |
| Apertura e schema in preparazione | ms | 21,515 → 22,233 | 1.033× [0.775, 1.128] | 21,699 → 21,238 | 0.979× [0.907, 1.330] | 10,489 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 90,50 → 95,42 | 1.041× [1.030, 1.055] | 91,14 → 88,78 | 0.974× [0.947, 1.037] | 91,70 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 23.660,23 → 24.278,50 | 0.980× [0.906, 1.062] | 19.577,14 → 18.741,08 | 0.957× [0.934, 0.972] | 94.447,79 |
| DELETE singolo · frequenza di servizio | op/s | 90,15 → 95,06 | 1.041× [1.030, 1.055] | 90,72 → 88,36 | 0.974× [0.947, 1.036] | 91,60 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 91,61 → 91,79 | 0.993× [0.970, 1.012] | 91,14 → 90,34 | 0.989× [0.944, 1.012] | 90,28 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 16.818,26 → 17.145,56 | 0.912× [0.910, 1.054] | 17.297,66 → 16.849,31 | 1.027× [0.974, 1.039] | 76.827,04 |
| INSERT singolo · frequenza di servizio | op/s | 91,12 → 91,21 | 0.993× [0.970, 1.011] | 90,65 → 89,89 | 0.989× [0.944, 1.013] | 90,16 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 91,41 → 92,51 | 1.030× [0.992, 1.032] | 88,86 → 90,80 | 1.002× [0.988, 1.028] | 84,04 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 11.600,87 → 11.723,44 | 0.981× [0.958, 1.011] | 12.086,06 → 11.481,22 | 0.950× [0.943, 1.064] | 59.883,22 |
| UPDATE singolo · frequenza di servizio | op/s | 90,69 → 91,69 | 1.029× [0.992, 1.031] | 88,21 → 90,08 | 1.002× [0.988, 1.028] | 83,91 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 13,245 → 12,759 | 0.961× [0.960, 0.963] | 13,342 → 13,510 | 1.027× [0.977, 1.034] | 10,943 |
| DELETE batch · P95 | ms | 16,054 → 15,454 | 0.949× [0.940, 0.986] | 15,514 → 16,120 | 1.039× [0.986, 1.076] | 11,067 |
| DELETE batch · P99 | ms | 16,627 → 16,171 | 0.939× [0.937, 0.994] | 16,438 → 16,560 | 1.007× [0.986, 1.099] | 11,820 |
| DELETE batch · minimo dei campioni | ms | 11,063 → 10,683 | 0.969× [0.966, 0.981] | 10,954 → 10,983 | 0.992× [0.978, 1.003] | 9,961 |
| DELETE batch · massimo dei campioni | ms | 16,989 → 16,231 | 0.952× [0.679, 0.973] | 16,570 → 20,013 | 1.135× [0.982, 1.502] | 15,979 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 12,437 → 11,993 | 0.964× [0.938, 0.965] | 12,630 → 12,836 | 1.018× [0.980, 1.041] | 10,920 |
| DELETE batch, commit e checkpoint · P95 | ms | 14,703 → 14,109 | 0.949× [0.934, 0.974] | 14,137 → 14,653 | 1.037× [0.992, 1.043] | 11,052 |
| DELETE batch, commit e checkpoint · P99 | ms | 15,150 → 14,660 | 0.933× [0.930, 0.996] | 14,942 → 15,058 | 1.008× [0.987, 1.104] | 11,791 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,390 → 10,086 | 0.972× [0.971, 0.988] | 10,368 → 10,240 | 0.988× [0.974, 0.989] | 9,947 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 15,501 → 14,722 | 0.947× [0.658, 0.970] | 15,061 → 19,343 | 1.147× [1.024, 1.556] | 15,957 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | µs | 757,146 → 751,146 | 0.985× [0.985, 0.997] | 748,542 → 745,334 | 0.997× [0.996, 1.004] | 20,562 |
| DELETE batch, esecuzione · P95 | ms | 1,516 → 1,510 | 0.998× [0.991, 1.000] | 1,503 → 1,509 | 1.000× [1.000, 1.006] | 0,024 |
| DELETE batch, esecuzione · P99 | ms | 1,534 → 1,522 | 0.995× [0.992, 0.998] | 1,509 → 1,536 | 1.003× [1.001, 1.018] | 0,026 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 576,958 → 577,583 | 1.000× [0.994, 1.006] | 575,292 → 577,209 | 1.003× [0.999, 1.005] | 7,125 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,543 → 1,530 | 0.994× [0.990, 0.996] | 1,532 → 1,544 | 1.008× [0.994, 1.008] | 0,027 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 11,236 → 10,936 | 1.011× [0.962, 1.014] | 11,076 → 11,187 | 1.010× [0.992, 1.084] | 11,014 |
| INSERT batch · P95 | ms | 12,475 → 12,359 | 0.982× [0.974, 1.030] | 12,549 → 12,522 | 1.006× [0.984, 1.006] | 11,352 |
| INSERT batch · P99 | ms | 12,965 → 13,365 | 1.031× [0.951, 1.243] | 13,045 → 16,416 | 1.251× [0.994, 1.486] | 16,989 |
| INSERT batch · minimo dei campioni | ms | 8,914 → 9,253 | 1.039× [0.848, 1.059] | 9,002 → 9,304 | 1.031× [0.949, 1.050] | 9,929 |
| INSERT batch · massimo dei campioni | ms | 13,457 → 14,137 | 1.000× [0.922, 1.051] | 13,488 → 17,618 | 1.241× [0.994, 1.563] | 18,045 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,918 → 10,622 | 1.004× [0.960, 1.020] | 10,758 → 10,883 | 1.012× [0.994, 1.079] | 10,953 |
| INSERT batch, commit e checkpoint · P95 | ms | 12,207 → 12,139 | 0.981× [0.976, 1.031] | 12,256 → 12,168 | 1.009× [0.987, 1.023] | 11,327 |
| INSERT batch, commit e checkpoint · P99 | ms | 12,635 → 13,085 | 1.036× [0.954, 1.274] | 12,499 → 16,201 | 1.258× [1.015, 1.502] | 16,924 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 8,668 → 8,959 | 1.039× [0.845, 1.055] | 8,786 → 9,091 | 1.027× [0.941, 1.056] | 9,900 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,903 → 13,540 | 0.995× [0.913, 1.049] | 13,116 → 17,360 | 1.241× [1.003, 1.574] | 17,998 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | µs | 276,938 → 277,500 | 1.002× [0.997, 1.055] | 275,041 → 278,292 | 0.999× [0.993, 1.012] | 58,958 |
| INSERT batch, esecuzione · P95 | µs | 559,084 → 549,250 | 0.982× [0.752, 1.297] | 530,875 → 552 | 1.014× [1.007, 1.354] | 69,417 |
| INSERT batch, esecuzione · P99 | µs | 570,250 → 567,083 | 0.978× [0.968, 1.045] | 553,417 → 562,667 | 1.005× [0.952, 1.037] | 76,458 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 204,541 → 205,292 | 1.012× [1.002, 1.013] | 202,792 → 205,416 | 1.013× [1.003, 1.028] | 20,666 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 581,458 → 570,166 | 0.952× [0.952, 1.068] | 559,791 → 564,542 | 0.998× [0.939, 1.024] | 90,292 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 13,877 → 13,540 | 0.961× [0.960, 1.008] | 14,046 → 14,055 | 1.014× [1.001, 1.020] | 11,919 |
| UPDATE batch · P95 | ms | 16,747 → 16,400 | 0.981× [0.979, 1.003] | 17,065 → 17,021 | 1.024× [0.995, 1.035] | 12,020 |
| UPDATE batch · P99 | ms | 17,320 → 17,209 | 0.994× [0.943, 1.040] | 17,384 → 18,277 | 1.043× [1.042, 1.058] | 13,710 |
| UPDATE batch · minimo dei campioni | ms | 11,873 → 12,056 | 1.014× [1.011, 1.015] | 11,948 → 12,056 | 1.005× [1.000, 1.099] | 10,029 |
| UPDATE batch · massimo dei campioni | ms | 19,592 → 21,050 | 1.043× [0.941, 1.153] | 17,400 → 18,413 | 1.048× [1.000, 1.321] | 16,016 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,576 → 12,278 | 0.961× [0.958, 1.019] | 12,721 → 12,697 | 1.013× [0.994, 1.021] | 11,884 |
| UPDATE batch, commit e checkpoint · P95 | ms | 14,669 → 14,082 | 0.974× [0.960, 1.005] | 14,801 → 15,033 | 1.020× [0.994, 1.068] | 11,999 |
| UPDATE batch, commit e checkpoint · P99 | ms | 15,014 → 14,898 | 0.992× [0.936, 1.048] | 15,067 → 16,025 | 1.051× [1.009, 1.064] | 13,658 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 10,941 → 10,845 | 1.028× [0.990, 1.034] | 10,843 → 11,035 | 1.018× [1.004, 1.099] | 9,993 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 18,416 → 18,732 | 1.051× [0.887, 1.100] | 15,407 → 16,132 | 1.057× [1.001, 1.343] | 15,983 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,211 → 1,235 | 0.995× [0.982, 1.041] | 1,249 → 1,251 | 1.005× [0.907, 1.012] | 0,032 |
| UPDATE batch, esecuzione · P95 | ms | 2,343 → 2,334 | 0.995× [0.995, 0.999] | 2,333 → 2,347 | 1.002× [1.001, 1.008] | 0,042 |
| UPDATE batch, esecuzione · P99 | ms | 2,357 → 2,347 | 0.995× [0.993, 1.001] | 2,353 → 2,377 | 0.997× [0.996, 1.025] | 0,049 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 900,917 → 895,125 | 0.994× [0.990, 1.000] | 894,583 → 898,500 | 1.004× [0.996, 1.010] | 10,791 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,368 → 2,352 | 0.992× [0.988, 0.995] | 2,364 → 2,390 | 0.996× [0.994, 1.063] | 0,061 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 10,922 → 10,801 | 0.989× [0.922, 0.995] | 10,884 → 10,985 | 1.005× [1.002, 1.011] | 10,982 |
| DELETE singolo · P95 | ms | 12,851 → 11,931 | 0.929× [0.928, 0.998] | 12,795 → 12,860 | 1.005× [0.998, 1.075] | 11,059 |
| DELETE singolo · P99 | ms | 12,887 → 12,094 | 0.936× [0.724, 0.999] | 12,898 → 13,135 | 1.005× [1.004, 1.067] | 11,171 |
| DELETE singolo · minimo dei campioni | ms | 8,868 → 8,830 | 1.002× [0.993, 1.125] | 8,927 → 9,050 | 1.010× [0.771, 1.092] | 9,837 |
| DELETE singolo · massimo dei campioni | ms | 16,993 → 16,906 | 0.995× [0.962, 1.006] | 13,119 → 13,784 | 1.015× [0.819, 1.051] | 14,929 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,882 → 10,739 | 0.987× [0.924, 0.994] | 10,842 → 10,952 | 1.007× [1.001, 1.011] | 10,970 |
| DELETE singolo, commit e checkpoint · P95 | ms | 12,792 → 11,869 | 0.929× [0.928, 0.996] | 12,702 → 12,797 | 1.007× [0.939, 1.073] | 11,046 |
| DELETE singolo, commit e checkpoint · P99 | ms | 12,828 → 12,036 | 0.935× [0.722, 1.001] | 12,810 → 12,844 | 1.003× [1.001, 1.069] | 11,162 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,838 → 8,792 | 1.001× [0.994, 1.124] | 8,900 → 9,018 | 1.010× [0.770, 1.092] | 9,832 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 16,960 → 16,872 | 0.995× [0.962, 1.008] | 12,847 → 13,726 | 0.998× [0.819, 1.069] | 14,924 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | µs | 35,479 → 34,250 | 1.111× [0.937, 1.146] | 32,854 → 32,354 | 0.970× [0.959, 1.206] | 11,166 |
| DELETE singolo, esecuzione · P95 | µs | 61,833 → 61,750 | 1.000× [0.864, 1.012] | 61,417 → 61,625 | 1.006× [0.990, 1.072] | 14 |
| DELETE singolo, esecuzione · P99 | µs | 66,875 → 65,375 | 1.009× [0.826, 1.026] | 66,625 → 75,833 | 0.957× [0.949, 1.140] | 15,250 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 21,792 → 22,042 | 1.011× [0.992, 1.021] | 21,917 → 21,667 | 0.989× [0.954, 1.045] | 3,625 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,070 → 0,078 | 1.038× [1.009, 1.122] | 1,039 → 1,256 | 1.251× [1.020, 1.261] | 0,017 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 10,917 → 10,996 | 1.018× [0.992, 1.034] | 10,850 → 11,089 | 1.024× [0.981, 1.064] | 10,996 |
| INSERT singolo · P95 | ms | 12,519 → 12,081 | 0.996× [0.961, 1.034] | 12,552 → 12,447 | 0.992× [0.983, 1.048] | 11,142 |
| INSERT singolo · P99 | ms | 12,979 → 12,693 | 0.978× [0.960, 1.025] | 13,057 → 12,713 | 0.974× [0.905, 1.030] | 12,031 |
| INSERT singolo · minimo dei campioni | ms | 8,846 → 9,248 | 1.024× [1.005, 1.051] | 8,929 → 9,200 | 1.004× [0.982, 1.104] | 10,024 |
| INSERT singolo · massimo dei campioni | ms | 13,106 → 17,701 | 1.030× [0.946, 1.427] | 16,295 → 15,263 | 1.022× [0.873, 1.134] | 16,638 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,871 → 10,936 | 1.017× [0.993, 1.035] | 10,780 → 11,024 | 1.022× [0.983, 1.068] | 10,981 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,469 → 11,999 | 0.992× [0.959, 1.034] | 12,500 → 12,408 | 0.993× [0.985, 1.051] | 11,136 |
| INSERT singolo, commit e checkpoint · P99 | ms | 12,876 → 12,657 | 0.983× [0.962, 1.025] | 12,962 → 12,677 | 0.978× [0.906, 1.031] | 12,014 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,814 → 9,196 | 1.024× [1.004, 1.048] | 8,887 → 9,152 | 1.003× [0.981, 1.104] | 10,014 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 13,001 → 17,655 | 1.028× [0.948, 1.425] | 16,264 → 15,164 | 1.019× [0.869, 1.133] | 16,615 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | µs | 51,938 → 50,312 | 1.017× [0.969, 1.133] | 50,750 → 51,875 | 1.022× [0.963, 1.023] | 13,708 |
| INSERT singolo, esecuzione · P95 | µs | 92,792 → 91,959 | 0.996× [0.977, 1.064] | 92,917 → 93,042 | 1.001× [1.001, 1.041] | 17,750 |
| INSERT singolo, esecuzione · P99 | µs | 113,625 → 123,750 | 1.089× [1.004, 1.336] | 102,833 → 105,791 | 1.023× [1.020, 1.264] | 21,708 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 29,208 → 29,500 | 1.010× [0.984, 1.032] | 28,666 → 29,125 | 1.041× [0.975, 1.043] | 4,375 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 121 → 128,750 | 1.143× [0.946, 1.336] | 118,125 → 120,958 | 0.935× [0.812, 1.195] | 25,833 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 11,067 → 10,701 | 0.963× [0.947, 1.007] | 11,340 → 11,066 | 1.000× [0.976, 1.023] | 11,941 |
| UPDATE singolo · P95 | ms | 12,463 → 12,285 | 0.994× [0.931, 1.013] | 12,553 → 12,449 | 1.007× [0.988, 1.008] | 12,036 |
| UPDATE singolo · P99 | ms | 12,661 → 12,382 | 0.997× [0.938, 1.000] | 12,971 → 12,994 | 1.025× [0.730, 1.033] | 12,900 |
| UPDATE singolo · minimo dei campioni | ms | 9,649 → 9,724 | 1.021× [0.988, 1.026] | 9,664 → 9,766 | 1.006× [0.999, 1.028] | 10,766 |
| UPDATE singolo · massimo dei campioni | ms | 12,676 → 13,333 | 1.011× [1.008, 1.064] | 17,320 → 16,278 | 0.841× [0.748, 1.295] | 15,960 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,973 → 10,635 | 0.964× [0.949, 1.008] | 11,266 → 10,992 | 0.997× [0.976, 1.023] | 11,922 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,404 → 12,195 | 0.992× [0.930, 1.013] | 12,447 → 12,370 | 1.002× [0.990, 1.008] | 12,020 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 12,588 → 12,318 | 0.995× [0.938, 0.998] | 12,821 → 12,850 | 1.020× [0.726, 1.039] | 12,889 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,574 → 9,641 | 1.020× [0.984, 1.026] | 9,583 → 9,672 | 1.005× [1.001, 1.026] | 10,752 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,594 → 13,278 | 1.018× [1.009, 1.065] | 17,239 → 16,201 | 0.841× [0.743, 1.298] | 15,944 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | µs | 78,020 → 76,624 | 0.980× [0.977, 1.041] | 77,542 → 77,354 | 1.011× [0.951, 1.035] | 16,333 |
| UPDATE singolo, esecuzione · P95 | µs | 147,917 → 150,959 | 1.010× [0.976, 1.021] | 143,416 → 148,167 | 1.039× [0.950, 1.053] | 25,583 |
| UPDATE singolo, esecuzione · P99 | µs | 173,958 → 161,250 | 0.927× [0.921, 0.974] | 151,916 → 163,500 | 1.075× [1.067, 1.096] | 29,666 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 52,291 → 52,417 | 1.002× [0.993, 1.023] | 52,042 → 51,792 | 1.006× [0.987, 1.025] | 5,500 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 187,542 → 177,083 | 1.013× [0.944, 1.186] | 163,041 → 180,084 | 1.105× [0.999, 1.148] | 30,791 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,516 → 80,734 | 1.004× [0.997, 1.008] | 80,031 → 80,031 | 1.000× [0.992, 1.008] | 0,020 |
| File principale | MiB | 66,125 → 66,125 | 1.000× [1.000, 1.000] | 66,422 → 66,422 | 1.000× [1.000, 1.000] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,431 → 1,431 | 1.000× [1.000, 1.000] | 1,427 → 1,427 | 1.000× [1.000, 1.000] | 600,800 |
| Potenza media attribuita | W | 0,0622 → 0,0621 | 0.992× [0.923, 1.065] | 0,0621 → 0,0629 | 1.019× [0.940, 1.036] | 0,0065 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 8.178 → 8.115 | 0.992× [0.988, 0.999] | 8.080 → 8.113 | 1.004× [1.002, 1.005] | 7.756 |
| CPU di sistema | ms | 680,527 → 660,081 | 1.037× [0.947, 1.043] | 657,564 → 670,255 | 1.037× [0.974, 1.041] | 301,648 |
| CPU totale | s | 1,516 → 1,506 | 1.027× [0.962, 1.028] | 1,509 → 1,532 | 1.016× [0.981, 1.043] | 0,345 |
| CPU utente | ms | 830,110 → 843,038 | 1.015× [0.975, 1.019] | 850,970 → 847,905 | 0.996× [0.987, 1.048] | 43,459 |
| Occupazione CPU del processo | % | 19,61 → 20,29 | 1.035× [0.969, 1.057] | 19,63 → 19,76 | 1.007× [0.972, 1.027] | 5,06 |
| RSS corrente a fine telemetria | MiB | 9,953 → 10,016 | 1.008× [0.995, 1.016] | 10,188 → 10,250 | 1.006× [0.998, 1.011] | 7,188 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 94,602 → 94,602 | 1.000× [1.000, 1.000] | 94,770 → 94,770 | 1.000× [1.000, 1.000] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 12,347 → 12,539 | 1.008× [1.007, 1.029] | 12,332 → 12,223 | 0.990× [0.984, 0.991] | 1,718 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 483,032 → 465,667 | 0.964× [0.915, 1.058] | 474,407 → 487,938 | 1.029× [0.955, 1.047] | 44,505 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 126 → 127 | 1.000× [0.992, 1.134] | 124 → 131 | 1.048× [1.024, 1.065] | 35 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,953 → 10,016 | 1.008× [0.995, 1.016] | 10,188 → 10,250 | 1.006× [0.998, 1.011] | 7,188 |
| Intervallo wall della telemetria | s | 7,662 → 7,545 | 0.992× [0.972, 0.993] | 7,685 → 7,753 | 1.010× [1.009, 1.016] | 6,830 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 82,36 → 79,91 | 0.970× [0.910, 1.034] | 81,85 → 81,41 | 0.981× [0.964, 1.006] | 84,12 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.165,24 → 1.188,50 | 1.020× [0.823, 1.289] | 1.302,33 → 1.231,08 | 0.896× [0.815, 1.153] | 48.465,34 |
| DELETE batch · frequenza di servizio | op/s | 76,92 → 74,88 | 0.973× [0.904, 1.048] | 76,36 → 75,61 | 0.976× [0.975, 0.992] | 83,96 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 91,83 → 91,38 | 0.945× [0.944, 1.046] | 92,29 → 93,25 | 1.041× [0.994, 1.050] | 84,74 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.828,94 → 3.586,10 | 0.937× [0.842, 1.141] | 3.639,45 → 3.712,44 | 0.992× [0.976, 1.020] | 17.118,99 |
| INSERT batch · frequenza di servizio | op/s | 89,68 → 88,98 | 0.944× [0.942, 1.048] | 90,01 → 90,75 | 1.040× [0.995, 1.049] | 84,32 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 80,81 → 78,93 | 0.984× [0.977, 0.997] | 78,23 → 80,07 | 0.989× [0.978, 1.078] | 84,56 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 788,05 → 792,34 | 1.019× [0.968, 1.024] | 767,36 → 821,34 | 1.070× [0.905, 1.111] | 27.395,72 |
| UPDATE batch · frequenza di servizio | op/s | 73,29 → 71,52 | 0.988× [0.976, 0.999] | 71,43 → 73,06 | 0.990× [0.981, 1.077] | 84,29 |
| Consolidamento | ms | 0 → 0 | — | 18,082 → 17,958 | 0.956× [0.950, 1.125] | 0 |
| Commit in preparazione | ms | 16,213 → 15,947 | 1.077× [0.942, 1.079] | 16,619 → 16,612 | 0.983× [0.748, 1.006] | 9,360 |
| Caricamento in preparazione | ms | 3,756 → 3,797 | 1.011× [1.002, 1.176] | 3,749 → 3,607 | 0.959× [0.826, 1.002] | 4,716 |
| Preparazione | ms | 41,810 → 41,202 | 1.039× [0.953, 1.054] | 60,634 → 60,170 | 0.956× [0.933, 1.047] | 22,626 |
| Apertura e schema in preparazione | ms | 21,510 → 21,770 | 1.012× [0.952, 1.018] | 22,294 → 22,587 | 1.032× [0.962, 1.038] | 10,258 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 97,90 → 91,52 | 0.935× [0.892, 1.021] | 92,11 → 90,92 | 1.036× [0.968, 1.100] | 83,20 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 31.252,00 → 25.498,01 | 0.813× [0.734, 1.246] | 3.031,64 → 3.277,77 | 1.127× [0.958, 1.239] | 83.740,17 |
| DELETE singolo · frequenza di servizio | op/s | 97,59 → 91,15 | 0.934× [0.892, 1.022] | 89,39 → 88,41 | 1.038× [0.968, 1.104] | 83,10 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 94,37 → 93,88 | 0.990× [0.951, 1.010] | 93,01 → 93,27 | 1.056× [0.957, 1.091] | 84,64 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 22.236,58 → 18.232,29 | 0.801× [0.717, 1.171] | 20.110,51 → 18.833,10 | 0.848× [0.749, 0.936] | 72.529,20 |
| INSERT singolo · frequenza di servizio | op/s | 93,85 → 93,40 | 0.988× [0.950, 1.011] | 92,58 → 92,54 | 1.055× [0.957, 1.088] | 84,53 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 92,00 → 88,83 | 0.963× [0.954, 1.015] | 88,96 → 89,77 | 1.000× [0.991, 1.044] | 84,12 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 12.974,03 → 11.111,90 | 0.852× [0.822, 1.145] | 12.214,67 → 11.684,79 | 0.957× [0.894, 1.000] | 45.172,53 |
| UPDATE singolo · frequenza di servizio | op/s | 91,36 → 88,09 | 0.962× [0.953, 1.016] | 88,31 → 88,83 | 1.000× [0.990, 1.042] | 83,95 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 13,171 → 13,496 | 1.025× [0.945, 1.125] | 12,513 → 13,097 | 1.040× [0.996, 1.073] | 11,959 |
| DELETE batch · P95 | ms | 14,306 → 14,584 | 0.988× [0.984, 1.080] | 14,686 → 14,228 | 1.001× [0.906, 1.080] | 12,058 |
| DELETE batch · minimo dei campioni | ms | 10,922 → 11,740 | 1.076× [0.945, 1.100] | 11,289 → 11,064 | 0.977× [0.972, 1.087] | 10,998 |
| DELETE batch · massimo dei campioni | ms | 14,724 → 14,663 | 0.978× [0.947, 1.073] | 15,262 → 14,710 | 1.001× [0.879, 1.078] | 12,154 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 12,243 → 12,727 | 1.039× [0.948, 1.118] | 11,778 → 12,222 | 1.031× [0.986, 1.071] | 11,937 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,590 → 13,637 | 0.977× [0.975, 1.060] | 13,624 → 13,642 | 1.001× [0.960, 1.113] | 12,036 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,280 → 10,963 | 1.066× [0.949, 1.130] | 10,703 → 10,461 | 0.974× [0.967, 1.092] | 10,989 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 13,611 → 13,914 | 0.980× [0.976, 1.080] | 14,582 → 14,011 | 1.001× [0.921, 1.063] | 12,139 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | µs | 682,062 → 783,396 | 1.160× [0.822, 1.272] | 679,334 → 741,938 | 1.043× [0.952, 1.092] | 20,896 |
| DELETE batch, esecuzione · P95 | ms | 1,487 → 1,499 | 1.012× [0.673, 1.251] | 1,098 → 1,508 | 1.393× [0.586, 1.415] | 0,025 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 582,959 → 588,958 | 1.011× [1.001, 1.013] | 584,250 → 580,583 | 0.994× [0.976, 1.000] | 9,458 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,496 → 1,504 | 1.009× [0.974, 1.014] | 1,107 → 1,513 | 1.367× [0.976, 1.412] | 0,026 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 10,945 → 11,460 | 1.044× [1.005, 1.100] | 11,255 → 10,865 | 0.989× [0.924, 1.007] | 11,940 |
| INSERT batch · P95 | ms | 12,059 → 12,813 | 1.065× [0.943, 1.075] | 12,105 → 12,144 | 1.000× [0.918, 1.003] | 11,969 |
| INSERT batch · minimo dei campioni | ms | 9,356 → 9,206 | 0.981× [0.957, 1.004] | 9,374 → 9,113 | 0.982× [0.853, 1.022] | 10,899 |
| INSERT batch · massimo dei campioni | ms | 12,776 → 12,946 | 1.013× [0.687, 1.492] | 15,341 → 12,477 | 0.796× [0.691, 1.059] | 12,777 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,673 → 11,068 | 1.041× [1.004, 1.090] | 11,046 → 10,555 | 0.987× [0.924, 1.002] | 11,880 |
| INSERT batch, commit e checkpoint · P95 | ms | 11,802 → 12,520 | 1.067× [0.946, 1.077] | 11,894 → 11,914 | 1.001× [0.915, 1.003] | 11,927 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 9,129 → 8,991 | 0.992× [0.978, 1.004] | 9,165 → 8,880 | 0.978× [0.840, 1.018] | 10,825 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,485 → 12,652 | 1.013× [0.686, 1.505] | 14,944 → 12,194 | 0.803× [0.687, 1.036] | 12,680 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | µs | 256,188 → 276,916 | 1.081× [0.891, 1.198] | 274,062 → 254,666 | 1.053× [0.900, 1.142] | 59,188 |
| INSERT batch, esecuzione · P95 | µs | 297,375 → 339,541 | 1.142× [0.780, 1.337] | 349,292 → 298,583 | 0.872× [0.855, 0.910] | 71,375 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 203,834 → 210,958 | 1.024× [1.021, 1.053] | 206,084 → 207,458 | 1.008× [0.982, 1.009] | 35,250 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 334,250 → 353,166 | 1.057× [0.589, 1.691] | 417,708 → 364,292 | 1.021× [0.663, 1.349] | 76,583 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 13,472 → 13,920 | 1.019× [1.018, 1.033] | 13,389 → 13,274 | 0.991× [0.934, 1.030] | 11,969 |
| UPDATE batch · P95 | ms | 15,160 → 15,186 | 1.002× [0.999, 1.111] | 15,712 → 15,922 | 1.064× [0.857, 1.072] | 12,042 |
| UPDATE batch · minimo dei campioni | ms | 12,324 → 12,290 | 1.004× [0.997, 1.011] | 12,452 → 12,386 | 0.986× [0.983, 1.120] | 10,093 |
| UPDATE batch · massimo dei campioni | ms | 16,015 → 16,084 | 0.989× [0.944, 1.057] | 17,949 → 17,292 | 0.868× [0.842, 1.150] | 12,049 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,292 → 12,735 | 1.027× [1.026, 1.036] | 12,181 → 12,306 | 1.019× [0.919, 1.036] | 11,931 |
| UPDATE batch, commit e checkpoint · P95 | ms | 13,664 → 13,633 | 1.003× [0.965, 1.067] | 14,694 → 13,594 | 0.980× [0.864, 1.060] | 12,003 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 11,268 → 11,246 | 0.998× [0.994, 1.001] | 11,308 → 11,150 | 0.986× [0.963, 1.111] | 10,058 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 13,713 → 13,777 | 0.994× [0.986, 1.005] | 16,895 → 15,799 | 0.816× [0.803, 1.188] | 12,012 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 1,165 → 1,105 | 0.948× [0.939, 1.053] | 1,159 → 1,173 | 1.010× [0.977, 1.072] | 0,035 |
| UPDATE batch, esecuzione · P95 | ms | 2,310 → 2,307 | 0.995× [0.836, 0.999] | 2,300 → 2,323 | 0.997× [0.666, 1.193] | 0,044 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 899,250 → 901,125 | 1.003× [0.994, 1.003] | 901,834 → 894,417 | 0.992× [0.991, 0.995] | 29,459 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,323 → 2,326 | 1.005× [0.996, 1.009] | 2,337 → 2,329 | 0.981× [0.823, 1.009] | 0,066 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 10,413 → 10,944 | 1.053× [1.001, 1.102] | 10,878 → 10,836 | 0.916× [0.915, 1.006] | 11,963 |
| DELETE singolo · P95 | ms | 11,762 → 11,901 | 1.084× [0.925, 1.093] | 12,887 → 11,940 | 0.922× [0.807, 1.001] | 12,046 |
| DELETE singolo · minimo dei campioni | ms | 8,929 → 8,998 | 1.001× [0.990, 1.022] | 9,796 → 8,932 | 0.906× [0.902, 1.116] | 11,848 |
| DELETE singolo · massimo dei campioni | ms | 11,866 → 12,803 | 1.085× [0.923, 1.165] | 21,283 → 22,189 | 0.915× [0.908, 1.098] | 12,808 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,387 → 10,915 | 1.052× [1.002, 1.102] | 10,834 → 10,785 | 0.917× [0.914, 1.006] | 11,950 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,696 → 11,874 | 1.084× [0.925, 1.095] | 12,842 → 11,915 | 0.923× [0.806, 1.001] | 12,034 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,897 → 8,965 | 1.000× [0.989, 1.021] | 9,763 → 8,910 | 0.907× [0.902, 1.116] | 11,839 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 11,836 → 12,763 | 1.084× [0.925, 1.164] | 15,381 → 16,816 | 0.970× [0.919, 1.118] | 12,794 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | µs | 29,770 → 32,022 | 1.111× [0.826, 1.307] | 31,584 → 30,979 | 0.972× [0.942, 1.016] | 11,958 |
| DELETE singolo, esecuzione · P95 | µs | 58,875 → 60,792 | 1.023× [0.905, 1.575] | 66,166 → 65,042 | 0.883× [0.848, 1.106] | 15,708 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,209 → 22,917 | 1.045× [0.942, 1.050] | 22,875 → 22,416 | 0.984× [0.960, 1.033] | 8,542 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,066 → 0,066 | 0.999× [0.980, 1.210] | 5,902 → 5,270 | 0.880× [0.773, 1.038] | 0,019 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 10,711 → 11,000 | 1.011× [0.964, 1.079] | 10,650 → 10,765 | 0.962× [0.962, 1.059] | 11,968 |
| INSERT singolo · P95 | ms | 11,844 → 12,099 | 1.022× [0.983, 1.059] | 12,053 → 11,973 | 0.955× [0.902, 1.020] | 12,953 |
| INSERT singolo · minimo dei campioni | ms | 8,394 → 8,771 | 1.045× [0.962, 1.082] | 9,233 → 9,314 | 0.952× [0.935, 1.072] | 9,976 |
| INSERT singolo · massimo dei campioni | ms | 12,100 → 12,218 | 1.010× [0.984, 1.047] | 12,722 → 12,613 | 0.960× [0.718, 1.016] | 12,979 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,638 → 10,949 | 1.012× [0.968, 1.080] | 10,584 → 10,670 | 0.964× [0.957, 1.057] | 11,953 |
| INSERT singolo, commit e checkpoint · P95 | ms | 11,793 → 12,023 | 1.019× [0.986, 1.058] | 12,011 → 11,929 | 0.952× [0.907, 1.021] | 12,936 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,364 → 8,715 | 1.042× [0.959, 1.080] | 9,199 → 9,275 | 0.950× [0.935, 1.070] | 9,952 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,065 → 12,181 | 1.010× [0.987, 1.046] | 12,657 → 12,486 | 0.954× [0.714, 1.017] | 12,964 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | µs | 42,812 → 52,416 | 1.302× [0.866, 1.426] | 43,917 → 49,792 | 1.248× [0.998, 1.853] | 13,730 |
| INSERT singolo, esecuzione · P95 | µs | 69,666 → 87,166 | 1.251× [0.927, 1.813] | 83,334 → 95,416 | 1.099× [1.085, 1.145] | 16,833 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 29,750 → 30,541 | 1.027× [0.915, 1.059] | 30,292 → 29,167 | 0.977× [0.954, 0.992] | 7,375 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 95,375 → 93,750 | 0.983× [0.869, 1.364] | 123,209 → 110,542 | 0.931× [0.846, 1.333] | 20,666 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 11,182 → 11,299 | 1.010× [0.997, 1.058] | 11,446 → 11,367 | 0.988× [0.979, 1.006] | 11,956 |
| UPDATE singolo · P95 | ms | 11,898 → 12,617 | 1.061× [0.992, 1.068] | 12,344 → 12,269 | 0.975× [0.942, 1.011] | 12,010 |
| UPDATE singolo · minimo dei campioni | ms | 9,941 → 9,784 | 0.984× [0.928, 1.030] | 9,840 → 9,890 | 1.011× [0.933, 1.066] | 11,010 |
| UPDATE singolo · massimo dei campioni | ms | 12,443 → 12,671 | 1.046× [0.996, 1.146] | 12,534 → 12,653 | 0.999× [0.784, 1.066] | 12,055 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,106 → 11,222 | 1.010× [0.997, 1.053] | 11,387 → 11,258 | 0.988× [0.976, 1.003] | 11,930 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 11,823 → 12,470 | 1.059× [0.992, 1.062] | 12,185 → 12,204 | 0.974× [0.941, 1.019] | 11,989 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,843 → 9,707 | 0.986× [0.926, 1.026] | 9,758 → 9,816 | 1.011× [0.933, 1.057] | 10,988 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,368 → 12,592 | 1.046× [1.000, 1.139] | 12,478 → 12,531 | 0.996× [0.781, 1.068] | 12,035 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | µs | 72,354 → 81,792 | 1.140× [0.808, 1.252] | 75,854 → 78,896 | 1.062× [0.974, 1.356] | 19,916 |
| UPDATE singolo, esecuzione · P95 | µs | 127,917 → 123,250 | 1.102× [0.776, 1.123] | 149,500 → 151,083 | 1.011× [1.003, 1.357] | 47,042 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 52,792 → 54,250 | 1.028× [1.016, 1.040] | 53,667 → 54,292 | 1.012× [0.991, 1.021] | 9,208 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 147,542 → 154,250 | 1.082× [0.884, 1.145] | 158,333 → 161,333 | 1.076× [0.956, 1.107] | 53,583 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 14,766 → 14,625 | 1.006× [0.976, 1.015] | 16,484 → 16,250 | 0.986× [0.954, 1.026] | 0,133 |
| File principale | MiB | 14,141 → 14,141 | 1.000× [1.000, 1.000] | 15,859 → 15,859 | 1.000× [1.000, 1.000] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,345 → 1,345 | 1.000× [1.000, 1.000] | 1,332 → 1,332 | 1.000× [1.000, 1.000] | 26,088 |
| Potenza media attribuita | W | 0,1147 → 0,0950 | 0.828× [0.659, 1.406] | 0,1180 → 0,1200 | 1.017× [0.968, 1.043] | 0,0057 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.609 → 1.614 | 1.003× [0.993, 1.006] | 1.613 → 1.607 | 1.000× [0.996, 1.000] | 1.530 |
| CPU di sistema | ms | 100,082 → 110,433 | 1.184× [0.835, 1.314] | 101,151 → 102,996 | 1.018× [0.981, 1.228] | 64,367 |
| CPU totale | ms | 348,420 → 389,158 | 1.146× [0.864, 1.173] | 356,978 → 359,326 | 1.007× [1.001, 1.106] | 75,918 |
| CPU utente | ms | 248,338 → 267,636 | 1.078× [0.876, 1.168] | 255,827 → 256,330 | 1.009× [1.002, 1.051] | 11,551 |
| Occupazione CPU del processo | % | 22,29 → 23,75 | 1.083× [0.896, 1.095] | 22,50 → 22,61 | 1.014× [0.985, 1.150] | 5,25 |
| RSS corrente a fine telemetria | MiB | 12 → 12,172 | 1.017× [0.977, 1.017] | 12,188 → 12,281 | 1.008× [1.008, 1.008] | 8,719 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 19,023 → 19,023 | 1.000× [1.000, 1.000] | 21,125 → 21,125 | 1.000× [1.000, 1.000] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 12,169 → 11,634 | 0.956× [0.924, 1.037] | 13,313 → 13,038 | 1.013× [0.978, 1.040] | 2,400 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 179,296 → 155,375 | 0.867× [0.713, 1.356] | 187,324 → 194,686 | 1.030× [0.930, 1.039] | 8,273 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 173 → 181 | 1.071× [0.906, 1.075] | 169 → 178 | 1.047× [1.030, 1.053] | 125 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 12 → 12,172 | 1.017× [0.977, 1.017] | 12,188 → 12,281 | 1.008× [1.008, 1.008] | 8,719 |
| Intervallo wall della telemetria | s | 1,563 → 1,635 | 1.046× [0.964, 1.083] | 1,587 → 1,620 | 0.988× [0.962, 1.022] | 1,444 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 83,10 → 86,69 | 1.034× [1.018, 1.176] | 81,56 → 78,87 | 0.907× [0.853, 0.967] | 85,70 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.631,62 → 1.616,74 | 0.991× [0.989, 1.006] | 1.634,14 → 1.627,71 | 0.990× [0.988, 1.000] | 104.043,84 |
| DELETE batch · frequenza di servizio | op/s | 79,05 → 82,27 | 1.032× [1.017, 1.165] | 77,68 → 75,23 | 0.911× [0.859, 0.968] | 85,61 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 88,15 → 93,02 | 1.055× [0.987, 1.156] | 91,19 → 93,13 | 0.961× [0.882, 1.112] | 83,72 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 4.324,59 → 4.320,17 | 1.015× [0.981, 1.025] | 4.389,98 → 4.385,70 | 0.986× [0.858, 1.026] | 39.845,40 |
| INSERT batch · frequenza di servizio | op/s | 86,42 → 91,06 | 1.054× [0.988, 1.153] | 89,36 → 90,87 | 0.961× [0.881, 1.110] | 83,54 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 78,58 → 82,00 | 1.035× [1.011, 1.128] | 84,26 → 83,79 | 1.017× [0.897, 1.048] | 88,42 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.077,46 → 1.075,49 | 0.998× [0.984, 1.010] | 1.065,83 → 1.059,29 | 0.994× [0.994, 0.999] | 46.571,56 |
| UPDATE batch · frequenza di servizio | op/s | 73,18 → 76,19 | 1.033× [1.010, 1.117] | 78,08 → 77,65 | 1.015× [0.905, 1.044] | 88,25 |
| Consolidamento | ms | 0 → 0 | — | 70,121 → 71,030 | 1.013× [1.002, 1.013] | 0 |
| Commit in preparazione | ms | 52,795 → 47,200 | 0.900× [0.884, 0.989] | 50,854 → 51,875 | 1.008× [0.993, 1.030] | 13,948 |
| Caricamento in preparazione | ms | 21,373 → 20,836 | 0.961× [0.937, 1.019] | 21,420 → 21,175 | 0.979× [0.974, 1.024] | 48,908 |
| Preparazione | ms | 95,354 → 89,911 | 0.936× [0.932, 0.992] | 164,300 → 162,943 | 1.015× [0.984, 1.016] | 71,516 |
| Apertura e schema in preparazione | ms | 21,180 → 21,218 | 1.002× [0.972, 1.045] | 21,195 → 19,746 | 1.065× [0.838, 1.086] | 9,440 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 91,82 → 97,72 | 1.034× [1.031, 1.073] | 41,50 → 40,90 | 0.982× [0.954, 0.995] | 83,60 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 41.143,23 → 39.045,72 | 0.949× [0.837, 0.971] | 65,16 → 65,59 | 1.006× [0.992, 1.008] | 106.666,67 |
| DELETE singolo · frequenza di servizio | op/s | 91,61 → 97,48 | 1.034× [1.031, 1.072] | 25,22 → 25,07 | 0.991× [0.975, 0.994] | 83,53 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 91,08 → 90,92 | 0.998× [0.852, 1.000] | 92,36 → 90,02 | 0.995× [0.893, 1.008] | 85,65 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 24.365,48 → 25.550,18 | 1.049× [0.963, 1.079] | 25.769,65 → 25.696,15 | 0.998× [0.894, 1.037] | 160.728,64 |
| INSERT singolo · frequenza di servizio | op/s | 90,73 → 90,56 | 0.998× [0.852, 1.000] | 92,03 → 89,67 | 0.994× [0.893, 1.008] | 85,60 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 89,10 → 86,59 | 0.974× [0.898, 1.036] | 92,09 → 91,13 | 0.990× [0.912, 1.101] | 84,08 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 10.755,93 → 11.984,04 | 1.109× [0.944, 1.140] | 9.331,29 → 9.297,51 | 0.982× [0.977, 1.000] | 85.309,67 |
| UPDATE singolo · frequenza di servizio | op/s | 88,37 → 85,82 | 0.974× [0.899, 1.037] | 91,21 → 90,24 | 0.989× [0.913, 1.100] | 83,99 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 12,846 → 11,907 | 0.982× [0.923, 0.996] | 12,830 → 13,561 | 1.068× [1.050, 1.073] | 11,974 |
| DELETE batch · minimo dei campioni | ms | 11,907 → 11,704 | 0.975× [0.638, 0.998] | 12,654 → 12,702 | 1.014× [0.994, 1.074] | 11,021 |
| DELETE batch · massimo dei campioni | ms | 13,777 → 12,858 | 0.985× [0.920, 0.991] | 12,921 → 13,720 | 1.145× [1.054, 1.396] | 12,071 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 12,234 → 11,295 | 0.981× [0.918, 0.996] | 12,229 → 12,945 | 1.070× [1.052, 1.076] | 11,962 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 11,297 → 11,093 | 0.975× [0.617, 0.996] | 12,045 → 12,094 | 1.014× [0.994, 1.078] | 11,012 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 13,166 → 12,244 | 0.985× [0.916, 0.990] | 12,314 → 13,102 | 1.153× [1.056, 1.415] | 12,059 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | µs | 610,459 → 620,042 | 1.016× [1.005, 1.021] | 612,833 → 615,875 | 1.007× [1.001, 1.011] | 9,167 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 608,208 → 610,375 | 1.002× [0.998, 1.005] | 606,708 → 609,667 | 1.010× [1.001, 1.015] | 8,792 |
| DELETE batch, esecuzione · massimo dei campioni | µs | 618,125 → 624,333 | 1.010× [0.973, 1.013] | 616,292 → 617,541 | 1.010× [0.999, 1.013] | 10,875 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 11,792 → 10,776 | 0.914× [0.877, 1.041] | 10,952 → 10,787 | 1.053× [0.909, 1.083] | 11,976 |
| INSERT batch · minimo dei campioni | ms | 11,119 → 10,619 | 0.955× [0.884, 0.984] | 10,625 → 10,431 | 1.085× [0.888, 1.209] | 11,937 |
| INSERT batch · massimo dei campioni | ms | 11,828 → 11,551 | 0.979× [0.843, 1.012] | 11,996 → 11,797 | 0.989× [0.905, 1.122] | 11,997 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 11,565 → 10,546 | 0.912× [0.875, 1.043] | 10,729 → 10,560 | 1.054× [0.908, 1.085] | 11,954 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 10,885 → 10,402 | 0.956× [0.881, 0.985] | 10,401 → 10,081 | 1.087× [0.886, 1.201] | 11,914 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 11,614 → 11,303 | 0.976× [0.841, 1.011] | 11,768 → 11,572 | 0.989× [0.905, 1.125] | 11,971 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | µs | 231,500 → 227,875 | 0.977× [0.976, 1.018] | 223,375 → 226,959 | 0.992× [0.991, 1.025] | 24,792 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 216,916 → 220,792 | 1.029× [0.983, 1.047] | 222,459 → 223,167 | 1.003× [0.995, 1.006] | 22,417 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 247,542 → 245,375 | 0.941× [0.928, 1.055] | 235,292 → 231,833 | 1.015× [0.941, 1.487] | 28,167 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 14,018 → 13,152 | 0.915× [0.890, 0.983] | 12,355 → 12,715 | 1.012× [0.933, 1.100] | 11,979 |
| UPDATE batch · minimo dei campioni | ms | 13,097 → 12,095 | 0.982× [0.824, 1.062] | 11,920 → 12,690 | 1.034× [1.021, 1.065] | 10,005 |
| UPDATE batch · massimo dei campioni | ms | 14,376 → 13,642 | 0.941× [0.941, 1.030] | 14,268 → 13,274 | 0.927× [0.922, 1.151] | 12,012 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 13,091 → 12,218 | 0.909× [0.881, 0.981] | 11,437 → 11,785 | 1.013× [0.928, 1.103] | 11,962 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 12,136 → 11,174 | 0.983× [0.809, 1.068] | 10,990 → 11,763 | 1.029× [1.022, 1.070] | 9,968 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 13,449 → 12,722 | 0.938× [0.936, 1.033] | 13,305 → 12,354 | 0.920× [0.920, 1.169] | 12,000 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | µs | 927,459 → 934 | 0.995× [0.994, 1.021] | 924,625 → 927 | 1.002× [0.997, 1.004] | 16,500 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 918,792 → 920,959 | 1.002× [0.994, 1.017] | 922,792 → 924,375 | 0.997× [0.995, 1.002] | 11,750 |
| UPDATE batch, esecuzione · massimo dei campioni | µs | 939,959 → 943,375 | 1.012× [0.975, 1.017] | 978,833 → 990,875 | 1.012× [1.009, 1.021] | 36,167 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 10,976 → 10,844 | 0.988× [0.906, 0.996] | 10,975 → 10,919 | 0.989× [0.922, 1.098] | 11,981 |
| DELETE singolo · minimo dei campioni | ms | 9,908 → 9,867 | 0.995× [0.893, 0.996] | 9,946 → 9,995 | 1.005× [0.999, 1.097] | 11,941 |
| DELETE singolo · massimo dei campioni | ms | 11,862 → 10,991 | 0.926× [0.915, 1.003] | 97,889 → 98,875 | 1.011× [1.009, 1.021] | 12,024 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,953 → 10,812 | 0.987× [0.905, 0.995] | 10,949 → 10,896 | 0.990× [0.922, 1.098] | 11,975 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 9,885 → 9,840 | 0.995× [0.893, 0.996] | 9,921 → 9,968 | 1.005× [0.999, 1.097] | 11,922 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 11,835 → 10,965 | 0.926× [0.914, 1.002] | 51,428 → 52,483 | 1.025× [1.009, 1.047] | 12,019 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | µs | 23,416 → 25,209 | 1.071× [1.012, 1.277] | 25,459 → 26,791 | 1.052× [0.893, 1.212] | 4,667 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,791 → 24 | 1.083× [0.998, 1.134] | 23,833 → 22,708 | 0.953× [0.928, 1.004] | 4,417 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,027 → 0,030 | 1.138× [0.953, 1.176] | 45,995 → 45,688 | 0.994× [0.992, 1.008] | 0,018 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 11,274 → 10,915 | 1.023× [0.968, 1.040] | 10,733 → 11,171 | 1.067× [1.041, 1.103] | 11,958 |
| INSERT singolo · minimo dei campioni | ms | 9,951 → 10,828 | 1.088× [1.059, 1.102] | 9,948 → 10,105 | 0.990× [0.926, 1.094] | 10,985 |
| INSERT singolo · massimo dei campioni | ms | 11,989 → 11,612 | 0.962× [0.919, 1.376] | 11,916 → 11,751 | 0.987× [0.984, 1.163] | 12,022 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 11,223 → 10,881 | 1.024× [0.969, 1.041] | 10,697 → 11,119 | 1.068× [1.039, 1.101] | 11,952 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,917 → 10,788 | 1.088× [1.058, 1.103] | 9,916 → 10,056 | 0.990× [0.924, 1.094] | 10,978 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 11,950 → 11,571 | 0.960× [0.919, 1.377] | 11,866 → 11,718 | 0.988× [0.986, 1.165] | 12,014 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | µs | 41,375 → 38,541 | 0.921× [0.877, 0.967] | 34,250 → 34,583 | 1.006× [0.978, 1.140] | 6,416 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 33,875 → 33,958 | 1.002× [0.924, 1.220] | 31,833 → 33,041 | 1.038× [0.996, 1.053] | 4,708 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 50,042 → 47,917 | 0.968× [0.814, 1.122] | 49,334 → 49,125 | 0.996× [0.919, 1.148] | 7,416 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 11,403 → 11,090 | 0.956× [0.956, 1.067] | 10,236 → 10,999 | 1.075× [0.919, 1.175] | 11,944 |
| UPDATE singolo · minimo dei campioni | ms | 10,376 → 10,858 | 1.047× [0.902, 1.079] | 9,965 → 10,563 | 1.037× [0.929, 1.124] | 11,712 |
| UPDATE singolo · massimo dei campioni | ms | 12,173 → 12,782 | 1.050× [1.033, 1.208] | 12,630 → 11,704 | 0.939× [0.883, 1.004] | 12,017 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,337 → 11,028 | 0.963× [0.951, 1.078] | 10,039 → 10,943 | 1.090× [0.917, 1.161] | 11,934 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 10,312 → 10,795 | 1.047× [0.909, 1.082] | 9,908 → 10,386 | 1.022× [0.918, 1.125] | 11,693 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,110 → 12,593 | 1.040× [1.033, 1.203] | 12,429 → 11,645 | 0.939× [0.891, 1.016] | 12,008 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | µs | 65,417 → 63,542 | 0.988× [0.808, 0.997] | 64,708 → 63,709 | 0.974× [0.966, 1.188] | 10,083 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 56,916 → 59,208 | 1.040× [0.905, 1.164] | 57 → 58,334 | 0.990× [0.978, 1.023] | 8,625 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 156,750 → 122,584 | 0.774× [0.768, 1.257] | 197,125 → 199,833 | 1.014× [0.971, 1.044] | 16,333 |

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
| Potenza media attribuita | W | 0,6920 → 0,7086 | 1.024× [0.988, 1.061] | 0,8151 → 0,8120 | 0.995× [0.993, 1.040] | 0,0444 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 239 → 240 | 0.996× [0.983, 1.008] | 289 → 287 | 0.990× [0.990, 1.017] | 221 |
| CPU di sistema | ms | 20,327 → 19,706 | 0.969× [0.954, 1.060] | 38,453 → 40,293 | 1.062× [1.021, 1.083] | 7,289 |
| CPU totale | ms | 175,217 → 178,925 | 1.021× [1.009, 1.025] | 259,656 → 262,891 | 1.012× [1.006, 1.032] | 24,768 |
| CPU utente | ms | 155,254 → 159,106 | 1.020× [1.016, 1.028] | 221,203 → 222,128 | 1.000× [0.997, 1.033] | 17,242 |
| Occupazione CPU del processo | % | 47,56 → 49,30 | 1.027× [0.994, 1.049] | 56,74 → 57,02 | 0.999× [0.961, 1.014] | 10,26 |
| RSS corrente a fine telemetria | MiB | 25,828 → 25,812 | 1.000× [0.997, 1.000] | 26,094 → 26,047 | 0.999× [0.995, 0.999] | 23,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,098 → 3,098 | 1.000× [1.000, 1.000] | 30,551 → 30,551 | 1.000× [1.000, 1.000] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 8,421 → 8,536 | 1.005× [0.970, 1.039] | 66,814 → 65,960 | 0.983× [0.950, 0.992] | 2,039 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 252,513 → 257,173 | 1.019× [1.018, 1.021] | 358,999 → 375,784 | 1.046× [1.003, 1.058] | 10,774 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 800 → 795 | 1.001× [0.991, 1.001] | 796 → 796 | 1.000× [0.999, 1.003] | 991 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,828 → 25,812 | 1.000× [0.997, 1.000] | 26,094 → 26,047 | 0.999× [0.995, 0.999] | 23,625 |
| Intervallo wall della telemetria | ms | 367,834 → 362,913 | 0.995× [0.962, 1.031] | 457,251 → 463,170 | 1.017× [1.008, 1.053] | 233,667 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 6,710 |
| Preparazione e interruzione del processo figlio | ms | 40,982 → 40,684 | 0.981× [0.914, 0.993] | 51,701 → 53,453 | 1.092× [1.030, 1.107] | 27,208 |
| Riapertura | µs | 266,125 → 273,834 | 1.013× [0.951, 1.436] | 270,958 → 282,500 | 1.053× [1.002, 1.074] | 574 |
| Preparazione | ms | 40,982 → 40,684 | 0.981× [0.914, 0.993] | 51,701 → 53,453 | 1.092× [1.030, 1.107] | 27,208 |
| Verifica dei risultati | µs | 286,208 → 292,167 | 1.021× [0.921, 1.032] | 343,083 → 347,667 | 1.013× [0.999, 1.032] | 181,292 |
| Durata totale del recupero nel processo padre | ms | 0,591 → 0,577 | 1.021× [0.934, 1.200] | 0,632 → 0,645 | 1.041× [0.999, 1.044] | 7,735 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 6,922 → 6,938 | 1.002× [1.002, 1.002] | 7,094 → 7,156 | 1.009× [1.002, 1.011] | 6,734 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,1275 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 343 → 320 | 1.016× [0.892, 1.188] | 335 → 347 | 1.046× [0.982, 1.058] | 776 |
| CPU totale | ms | 0,600 → 0,586 | 1.023× [0.933, 1.115] | 0,641 → 0,653 | 1.042× [0.995, 1.045] | 1,097 |
| CPU utente | µs | 257 → 254 | 1.004× [0.988, 1.031] | 297 → 306 | 1.030× [1.010, 1.037] | 322 |
| Occupazione CPU del processo | % | 101,36 → 101,45 | 0.999× [0.929, 1.002] | 101,32 → 101,26 | 1.001× [0.996, 1.001] | 14,32 |
| RSS corrente a fine telemetria | MiB | 6,922 → 6,938 | 1.002× [1.002, 1.002] | 7,094 → 7,156 | 1.009× [1.002, 1.011] | 6,719 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 2,020 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 8,081 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 0 → 0 | — | 0 → 0 | — | 986,454 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 96 → 96 | 1.010× [1.000, 1.021] | 107 → 111 | 1.037× [1.009, 1.037] | 87 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,922 → 6,938 | 1.002× [1.002, 1.002] | 7,094 → 7,156 | 1.009× [1.002, 1.011] | 6,734 |
| Intervallo wall della telemetria | ms | 0,591 → 0,577 | 1.021× [0.934, 1.200] | 0,632 → 0,645 | 1.041× [0.999, 1.044] | 7,735 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 7,239 |
| Preparazione e interruzione del processo figlio | ms | 48,589 → 49,014 | 1.022× [0.997, 1.029] | 65,860 → 66,359 | 1.008× [0.958, 1.015] | 33,438 |
| Riapertura | µs | 277 → 276,250 | 0.997× [0.997, 1.011] | 273,542 → 285,541 | 1.041× [1.024, 1.044] | 588,250 |
| Preparazione | ms | 48,589 → 49,014 | 1.022× [0.997, 1.029] | 65,860 → 66,359 | 1.008× [0.958, 1.015] | 33,438 |
| Verifica dei risultati | ms | 1,754 → 1,693 | 0.968× [0.956, 1.083] | 1,889 → 1,907 | 1.009× [1.006, 1.054] | 1,644 |
| Durata totale del recupero nel processo padre | ms | 2,039 → 1,983 | 0.974× [0.961, 1.072] | 2,159 → 2,201 | 1.012× [1.012, 1.053] | 9,739 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,312 → 8,328 | 1.002× [1.002, 1.002] | 8,500 → 8,547 | 1.006× [1.004, 1.007] | 8,203 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,2992 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 547 → 543 | 0.968× [0.931, 1.248] | 487 → 551 | 1.098× [1.093, 1.131] | 967 |
| CPU totale | ms | 2,046 → 1,992 | 0.970× [0.962, 1.072] | 2,166 → 2,213 | 1.013× [1.012, 1.055] | 2,577 |
| CPU utente | ms | 1,499 → 1,459 | 0.973× [0.970, 1.018] | 1,694 → 1,675 | 0.989× [0.983, 1.032] | 1,588 |
| Occupazione CPU del processo | % | 100,45 → 100,42 | 1.000× [0.995, 1.001] | 100,34 → 100,38 | 1.000× [1.000, 1.002] | 26,40 |
| RSS corrente a fine telemetria | MiB | 8,312 → 8,328 | 1.002× [1.002, 1.002] | 8,500 → 8,547 | 1.006× [1.004, 1.007] | 8,172 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,604 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 6,418 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0 → 0 | — | 0 → 0 | — | 2,915 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 185 → 186 | 1.005× [1.005, 1.011] | 197 → 200 | 1.015× [1.010, 1.015] | 180 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,312 → 8,328 | 1.002× [1.002, 1.002] | 8,500 → 8,547 | 1.006× [1.004, 1.007] | 8,203 |
| Intervallo wall della telemetria | ms | 2,039 → 1,983 | 0.974× [0.961, 1.072] | 2,159 → 2,201 | 1.012× [1.012, 1.053] | 9,739 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 13,970 → 13,984 | 1.074× [0.998, 1.079] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.178,86 → 9.027,30 | 0.983× [0.977, 0.991] | 6.766,57 → 6.705,41 | 0.987× [0.986, 0.991] | 8.734,57 |
| JOIN e aggregazione · frequenza di servizio | op/s | 6.713,48 → 7.258,11 | 1.050× [0.990, 1.081] | 5.522,82 → 5.816,98 | 1.036× [1.029, 1.058] | 5.308,97 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 5.048,96 → 5.042,60 | 0.996× [0.959, 1.002] | 4.184,32 → 4.118,26 | 0.993× [0.984, 1.002] | 4.515,48 |
| Commit in preparazione | ms | 11,688 → 12,572 | 1.066× [0.919, 1.244] | 13,628 → 13,669 | 1.003× [0.862, 1.065] | 7,662 |
| Caricamento in preparazione | ms | 1,563 → 1,581 | 1.018× [0.987, 1.118] | 1,578 → 1,537 | 0.988× [0.961, 0.989] | 0,531 |
| Preparazione | ms | 57,147 → 56,440 | 0.982× [0.961, 1.002] | 71,715 → 72,395 | 1.025× [0.928, 1.039] | 25,112 |
| Apertura e schema in preparazione | ms | 43,499 → 41,539 | 0.955× [0.937, 0.973] | 42,418 → 42,286 | 1.019× [0.924, 1.019] | 16,924 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 22.333,87 → 22.133,12 | 1.008× [0.887, 1.029] | 13.679,10 → 13.428,81 | 0.985× [0.971, 0.991] | 48.406,58 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.189,55 → 12.470,43 | 1.023× [1.008, 1.024] | 9.228,11 → 9.450,30 | 1.024× [0.989, 1.034] | 10.509,03 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 103,354 → 105,521 | 1.021× [1.014, 1.022] | 141,250 → 143,250 | 1.006× [1.005, 1.020] | 111,562 |
| Scansione completa · P95 | µs | 109,375 → 111,917 | 1.023× [1.005, 1.123] | 147,750 → 149,083 | 1.008× [0.965, 1.010] | 117,709 |
| Scansione completa · minimo dei campioni | µs | 102,125 → 104,333 | 1.022× [1.013, 1.032] | 139,167 → 141,209 | 1.010× [1.008, 1.029] | 110,041 |
| Scansione completa · massimo dei campioni | µs | 202,334 → 197,542 | 0.981× [0.964, 0.999] | 251,625 → 257,625 | 1.061× [0.994, 1.093] | 153,875 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 135,438 → 130,208 | 0.961× [0.918, 0.975] | 172,312 → 162,771 | 0.949× [0.931, 0.962] | 185,979 |
| JOIN e aggregazione · P95 | µs | 153,625 → 139,959 | 0.946× [0.892, 1.213] | 186,917 → 184,500 | 0.986× [0.964, 0.996] | 192,417 |
| JOIN e aggregazione · minimo dei campioni | µs | 133,167 → 127,958 | 0.961× [0.922, 0.985] | 168,584 → 158,917 | 0.951× [0.937, 0.958] | 182,917 |
| JOIN e aggregazione · massimo dei campioni | µs | 253,958 → 263,084 | 1.033× [0.931, 1.036] | 316,292 → 327,042 | 1.041× [1.018, 1.134] | 224,625 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 193,416 → 193,520 | 1.001× [0.997, 1.040] | 235,604 → 238,708 | 1.004× [0.990, 1.021] | 218,646 |
| Ordinamento non indicizzato · P95 | µs | 217,125 → 216,375 | 1.022× [0.968, 1.045] | 258,041 → 256,708 | 0.990× [0.980, 0.995] | 231 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 190,916 → 192,792 | 1.012× [1.008, 1.030] | 232,375 → 234,625 | 1.018× [0.991, 1.020] | 216,667 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 243,125 → 240,292 | 0.988× [0.972, 1.025] | 282,917 → 284,125 | 1.004× [0.969, 1.064] | 259 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 41,834 → 40,708 | 0.973× [0.970, 0.988] | 67,542 → 67,083 | 1.002× [0.972, 1.026] | 18,522 |
| JOIN di tre tabelle · P95 | µs | 53,292 → 55,833 | 1.030× [0.977, 2.278] | 79,875 → 83,959 | 1.051× [1.037, 1.225] | 26,625 |
| JOIN di tre tabelle · minimo dei campioni | µs | 36,333 → 35,958 | 0.979× [0.970, 0.998] | 62,417 → 62,750 | 1.003× [0.995, 1.007] | 18 |
| JOIN di tre tabelle · massimo dei campioni | µs | 106,875 → 112,291 | 1.047× [1.019, 1.217] | 164,625 → 167,625 | 1.018× [0.999, 1.076] | 42,625 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 79,062 → 77,146 | 0.976× [0.975, 0.987] | 105,688 → 102,979 | 0.974× [0.970, 1.003] | 90,979 |
| Funzione finestra di rango · P95 | µs | 90,708 → 91,167 | 1.024× [0.956, 1.204] | 123,958 → 117,583 | 0.955× [0.916, 1.036] | 105,709 |
| Funzione finestra di rango · minimo dei campioni | µs | 78,083 → 75,917 | 0.977× [0.959, 0.984] | 103,167 → 102,125 | 0.990× [0.968, 0.997] | 89,500 |
| Funzione finestra di rango · massimo dei campioni | µs | 103,750 → 104,667 | 1.004× [0.967, 1.022] | 128,459 → 130,417 | 1.012× [0.990, 1.126] | 130 |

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
| Potenza media attribuita | W | 1,1210 → 1,1767 | 1.030× [1.024, 1.148] | 0,8217 → 0,8282 | 0.999× [0.989, 1.009] | 0,9647 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,811 → 0,801 | 0.988× [0.964, 1.067] | 1,448 → 1,492 | 1.034× [1.004, 1.057] | 0,267 |
| CPU totale | ms | 12,823 → 12,597 | 0.987× [0.982, 1.021] | 16,203 → 16,101 | 0.998× [0.993, 1.000] | 14,061 |
| CPU utente | ms | 11,960 → 11,796 | 0.988× [0.982, 1.017] | 14,728 → 14,609 | 0.994× [0.992, 0.995] | 13,794 |
| Occupazione CPU del processo | % | 100,07 → 100,08 | 1.000× [0.997, 1.001] | 100,06 → 100,07 | 1.000× [1.000, 1.000] | 100,05 |
| RSS corrente a fine telemetria | MiB | 9,672 → 9,672 | 1.007× [0.982, 1.010] | 9,984 → 10,031 | 0.998× [0.998, 1.011] | 7,234 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,367 → 14,680 | 1.011× [1.010, 1.175] | 13,304 → 13,327 | 0.997× [0.990, 1.002] | 13,557 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 82 → 79 | 0.963× [0.948, 0.988] | 85 → 91 | 1.071× [1.022, 1.159] | 37 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,672 → 9,672 | 1.007× [0.982, 1.010] | 9,984 → 10,031 | 0.998× [0.998, 1.011] | 7,234 |
| Intervallo wall della telemetria | ms | 12,816 → 12,576 | 0.987× [0.981, 1.024] | 16,191 → 16,091 | 0.998× [0.993, 1.000] | 14,054 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 18,989 → 18,961 | 0.998× [0.991, 1.052] | 0 |
| Scansione completa · frequenza di servizio | op/s | 1.022,03 → 998,37 | 0.977× [0.966, 0.987] | 811,37 → 801,42 | 0.988× [0.976, 1.008] | 907,77 |
| JOIN e aggregazione · frequenza di servizio | op/s | 374,38 → 367,54 | 0.988× [0.974, 0.993] | 346,62 → 341,69 | 0.983× [0.976, 1.026] | 529,54 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 370,75 → 371,98 | 0.991× [0.989, 1.015] | 341,95 → 344,58 | 1.008× [0.986, 1.018] | 412,26 |
| Commit in preparazione | ms | 17,595 → 17,726 | 1.004× [0.998, 1.065] | 18,521 → 17,370 | 0.938× [0.846, 1.047] | 8,294 |
| Caricamento in preparazione | ms | 3,785 → 3,776 | 0.998× [0.990, 1.012] | 3,718 → 3,741 | 1.006× [0.978, 1.076] | 4,749 |
| Preparazione | ms | 65,473 → 66,494 | 1.002× [0.997, 1.059] | 86,401 → 84,068 | 0.944× [0.941, 0.973] | 31,295 |
| Apertura e schema in preparazione | ms | 44,286 → 44,374 | 1.002× [0.972, 1.089] | 44,990 → 43,686 | 0.954× [0.863, 0.971] | 18,228 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 16.300,18 → 15.788,22 | 0.959× [0.887, 1.064] | 11.004,76 → 11.689,46 | 1.070× [0.967, 1.074] | 40.259,88 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.464,73 → 11.508,72 | 0.991× [0.983, 1.011] | 8.737,61 → 8.911,57 | 1.024× [1.004, 1.029] | 9.854,24 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,946 → 0,968 | 1.029× [1.009, 1.032] | 1,186 → 1,205 | 1.016× [1.001, 1.032] | 1,063 |
| Scansione completa · minimo dei campioni | ms | 0,931 → 0,952 | 1.022× [1.021, 1.037] | 1,170 → 1,194 | 1.021× [1.011, 1.040] | 1,052 |
| Scansione completa · massimo dei campioni | ms | 1,224 → 1,236 | 1.011× [0.998, 1.022] | 1,504 → 1,523 | 0.990× [0.914, 1.012] | 1,354 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 2,660 → 2,703 | 1.009× [1.005, 1.031] | 2,848 → 2,905 | 1.020× [0.979, 1.029] | 1,900 |
| JOIN e aggregazione · minimo dei campioni | ms | 2,619 → 2,650 | 1.002× [0.991, 1.015] | 2,809 → 2,866 | 1.024× [0.981, 1.025] | 1,842 |
| JOIN e aggregazione · massimo dei campioni | ms | 2,792 → 2,832 | 1.014× [1.008, 1.024] | 3,026 → 3,042 | 1.020× [0.963, 1.022] | 1,911 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,698 → 2,699 | 1.000× [0.980, 1.025] | 2,905 → 2,873 | 0.984× [0.972, 1.029] | 2,411 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,608 → 2,568 | 0.990× [0.977, 1.005] | 2,816 → 2,827 | 1.002× [1.001, 1.012] | 2,396 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,761 → 2,803 | 1.015× [1.000, 1.033] | 3,030 → 3,039 | 1.001× [0.991, 1.012] | 2,552 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 52,020 → 56 | 1.073× [0.951, 1.141] | 76,083 → 76,376 | 1.004× [0.946, 1.015] | 20,750 |
| JOIN di tre tabelle · minimo dei campioni | µs | 43,584 → 44,417 | 1.019× [0.901, 1.078] | 70,333 → 70,875 | 1.010× [0.969, 1.019] | 16,916 |
| JOIN di tre tabelle · massimo dei campioni | µs | 110,209 → 116,542 | 1.067× [1.057, 1.126] | 163,083 → 158,750 | 0.956× [0.942, 0.973] | 44,042 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 85,958 → 86,292 | 1.008× [0.964, 1.031] | 111,666 → 108,750 | 0.972× [0.961, 0.991] | 95,416 |
| Funzione finestra di rango · minimo dei campioni | µs | 80,833 → 80,625 | 0.997× [0.989, 1.003] | 108,041 → 105,459 | 0.980× [0.976, 0.985] | 91,375 |
| Funzione finestra di rango · massimo dei campioni | µs | 97,542 → 103,125 | 1.034× [1.014, 1.076] | 126,708 → 128,292 | 1.013× [1.012, 1.036] | 132,417 |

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
| Potenza media attribuita | W | 1,4050 → 1,4078 | 1.002× [0.990, 1.008] | 1,3607 → 1,3573 | 0.997× [0.990, 1.018] | 1,1515 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [1.000, 1.250] | 16 → 16 | 1.000× [1.000, 1.062] | 0 |
| CPU di sistema | ms | 11,277 → 11,255 | 0.992× [0.980, 1.020] | 12,282 → 12,196 | 0.983× [0.925, 1.005] | 0,532 |
| CPU totale | ms | 56,217 → 56,653 | 1.011× [0.996, 1.022] | 61,905 → 62,308 | 1.008× [0.981, 1.011] | 49,078 |
| CPU utente | ms | 44,930 → 45,246 | 1.016× [1.000, 1.022] | 49,530 → 49,997 | 1.009× [0.995, 1.018] | 48,546 |
| Occupazione CPU del processo | % | 98,80 → 98,80 | 1.000× [1.000, 1.001] | 98,92 → 98,93 | 1.000× [1.000, 1.001] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,750 → 11,766 | 1.007× [0.999, 1.007] | 12,047 → 12,078 | 1.003× [0.994, 1.010] | 9,391 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 35,148 → 34,881 | 0.989× [0.979, 1.004] | 31,958 → 31,741 | 0.991× [0.989, 1.020] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 79,948 → 80,617 | 1.011× [1.004, 1.013] | 85,158 → 85,574 | 0.999× [0.998, 1.008] | 56,424 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 132 → 131 | 1.023× [0.978, 1.023] | 133 → 139 | 1.053× [0.949, 1.061] | 166 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,750 → 11,766 | 1.007× [0.999, 1.007] | 12,047 → 12,078 | 1.003× [0.994, 1.010] | 9,391 |
| Intervallo wall della telemetria | ms | 56,902 → 57,339 | 1.011× [0.996, 1.021] | 62,583 → 63,010 | 1.009× [0.981, 1.011] | 49,071 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 71,202 → 67,109 | 0.929× [0.926, 1.001] | 0 |
| Scansione completa · frequenza di servizio | op/s | 93,95 → 98,08 | 1.044× [1.040, 1.051] | 75,91 → 80,59 | 1.057× [1.022, 1.065] | 89,13 |
| JOIN e aggregazione · frequenza di servizio | op/s | 48,40 → 49,46 | 1.027× [0.984, 1.030] | 42,83 → 42,76 | 0.998× [0.937, 1.008] | 42,25 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 43,12 → 44,40 | 1.030× [1.023, 1.042] | 38,86 → 40,38 | 1.035× [1.019, 1.039] | 29,39 |
| Commit in preparazione | ms | 51,374 → 53,476 | 1.041× [1.003, 1.104] | 52,140 → 48,391 | 0.932× [0.911, 0.977] | 14,084 |
| Caricamento in preparazione | ms | 21,957 → 22,016 | 1.003× [0.999, 1.050] | 21,176 → 21,336 | 1.008× [0.982, 1.011] | 48,793 |
| Preparazione | ms | 116,821 → 119,060 | 1.019× [1.009, 1.051] | 187,706 → 179,889 | 0.959× [0.949, 1.000] | 81,825 |
| Apertura e schema in preparazione | ms | 42,833 → 43,503 | 1.001× [0.992, 1.023] | 42,508 → 44,285 | 1.022× [0.973, 1.062] | 18,782 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 10.492,59 → 10.907,46 | 1.040× [0.985, 1.072] | 6.831,77 → 7.108,31 | 1.040× [0.985, 1.080] | 24.456,46 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.166,63 → 10.316,65 | 1.010× [0.994, 1.015] | 7.559,06 → 7.826,95 | 1.025× [1.014, 1.038] | 8.126,43 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 10,712 → 9,608 | 0.897× [0.889, 0.902] | 13,259 → 12,254 | 0.921× [0.912, 0.927] | 10,738 |
| Scansione completa · minimo dei campioni | ms | 9,848 → 9,420 | 0.976× [0.954, 0.995] | 12,166 → 11,949 | 0.987× [0.976, 0.997] | 10,505 |
| Scansione completa · massimo dei campioni | ms | 11,371 → 11,542 | 1.003× [0.973, 1.019] | 14,095 → 13,063 | 0.943× [0.918, 1.017] | 12,699 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 20,719 → 19,724 | 0.969× [0.946, 1.000] | 23,369 → 23,684 | 1.006× [0.993, 1.055] | 23,655 |
| JOIN e aggregazione · minimo dei campioni | ms | 20,292 → 19,697 | 0.979× [0.964, 1.021] | 22,917 → 22,751 | 0.989× [0.988, 1.113] | 23,582 |
| JOIN e aggregazione · massimo dei campioni | ms | 20,974 → 21,336 | 1.010× [0.966, 1.026] | 23,580 → 23,814 | 1.010× [0.996, 1.038] | 23,888 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 23,220 → 22,356 | 0.960× [0.954, 0.974] | 25,905 → 24,695 | 0.961× [0.953, 0.971] | 33,927 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,389 → 21,975 | 0.982× [0.965, 0.992] | 24,672 → 24,582 | 0.996× [0.985, 1.016] | 33,060 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 23,901 → 23,030 | 0.962× [0.960, 0.975] | 26,324 → 25,011 | 0.950× [0.944, 0.960] | 34,851 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 79,250 → 74,500 | 0.939× [0.934, 0.940] | 120,625 → 113,708 | 0.999× [0.943, 1.036] | 39,375 |
| JOIN di tre tabelle · minimo dei campioni | µs | 68,500 → 63,958 | 0.934× [0.879, 1.052] | 107,417 → 110,417 | 0.945× [0.922, 1.050] | 33,417 |
| JOIN di tre tabelle · massimo dei campioni | µs | 138,166 → 141 | 0.989× [0.955, 1.045] | 207,042 → 190,208 | 0.919× [0.872, 1.062] | 52,125 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 99 → 92 | 0.961× [0.928, 0.966] | 132,625 → 125,250 | 0.944× [0.922, 0.970] | 121,958 |
| Funzione finestra di rango · minimo dei campioni | µs | 95,041 → 91,791 | 0.966× [0.956, 0.987] | 128,375 → 122,208 | 0.953× [0.952, 0.993] | 108,959 |
| Funzione finestra di rango · massimo dei campioni | µs | 100,542 → 107,500 | 1.066× [1.036, 1.069] | 136,792 → 136,875 | 1.014× [0.994, 1.028] | 140,083 |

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
| Potenza media attribuita | W | 1,3807 → 1,4158 | 1.029× [1.012, 1.038] | 1,3199 → 1,3435 | 1.018× [0.987, 1.025] | 1,3781 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 12 → 12 | 1.000× [1.000, 1.333] | 12 → 12 | 1.000× [0.750, 1.000] | 7 |
| CPU di sistema | ms | 31,664 → 26,153 | 0.813× [0.761, 0.897] | 36,593 → 30,903 | 0.832× [0.828, 0.999] | 12,402 |
| CPU totale | ms | 190,405 → 184,306 | 0.963× [0.961, 0.983] | 213,244 → 206,618 | 0.967× [0.966, 1.003] | 234,234 |
| CPU utente | ms | 158,782 → 158,591 | 0.999× [0.994, 1.000] | 176,410 → 175,715 | 0.996× [0.994, 1.003] | 221,768 |
| Occupazione CPU del processo | % | 98,85 → 98,92 | 1.001× [1.000, 1.002] | 98,80 → 98,66 | 0.999× [0.996, 1.000] | 99,39 |
| RSS corrente a fine telemetria | MiB | 36,297 → 28,797 | 0.793× [0.793, 0.794] | 36,672 → 29,141 | 0.795× [0.794, 0.796] | 26,562 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 46,904 → 48,494 | 1.039× [1.018, 1.043] | 41,820 → 43,211 | 1.034× [0.993, 1.034] | 20,288 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 265,959 → 263,784 | 0.994× [0.991, 0.995] | 284,525 → 281,508 | 0.991× [0.984, 0.995] | 324,773 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.713 → 974 | 0.569× [0.567, 0.569] | 1.714 → 976 | 0.570× [0.569, 0.570] | 1.176 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 37,438 → 28,797 | 0.769× [0.769, 0.770] | 37,688 → 29,141 | 0.774× [0.772, 0.774] | 26,562 |
| Intervallo wall della telemetria | ms | 192,630 → 186,314 | 0.962× [0.959, 0.983] | 216,050 → 209,095 | 0.967× [0.967, 1.007] | 235,668 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,874 → 11,926 | 1.007× [0.826, 1.079] | 0 |
| Commit in preparazione | ms | 12,446 → 14,242 | 1.137× [1.121, 1.153] | 13,188 → 12,649 | 0.929× [0.869, 1.127] | 9,683 |
| Caricamento in preparazione | ms | 2,285 → 2,122 | 1.013× [0.789, 1.072] | 2,137 → 2,505 | 1.030× [0.986, 1.192] | 1,281 |
| Preparazione | ms | 37,147 → 37,412 | 1.007× [0.956, 1.069] | 48,338 → 47,518 | 0.983× [0.880, 1.076] | 20,820 |
| Apertura e schema in preparazione | ms | 22,365 → 21,317 | 0.929× [0.839, 1.074] | 21,379 → 21,444 | 0.959× [0.903, 1.073] | 9,844 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 9.537,09 → 9.353,30 | 0.991× [0.961, 1.015] | 9.498,82 → 9.190,68 | 0.960× [0.949, 1.011] | 16.870,04 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 5.493,85 → 5.228,02 | 0.953× [0.935, 0.995] | 5.436,10 → 5.128,77 | 0.959× [0.938, 0.984] | 8.547,68 |
| Chiave TEXT presente · frequenza di servizio | op/s | 56.803,53 → 56.416,18 | 1.018× [0.934, 1.038] | 56.679,93 → 54.748,26 | 0.964× [0.915, 1.048] | 161.869,14 |
| Chiave TEXT assente · frequenza di servizio | op/s | 302.607,57 → 303.753,79 | 1.044× [0.885, 1.187] | 296.991,48 → 264.757,59 | 0.938× [0.855, 1.042] | 229.028,96 |
| Intervallo TEXT · frequenza di servizio | op/s | 23.000,40 → 22.539,86 | 1.002× [0.961, 1.021] | 22.863,88 → 22.022,01 | 0.963× [0.941, 1.004] | 61.090,23 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 85,70 → 85,10 | 0.997× [0.986, 1.009] | 86,10 → 86,54 | 1.009× [0.959, 1.032] | 85,04 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 391,61 → 389,06 | 1.007× [0.925, 1.082] | 401,35 → 407,00 | 1.038× [0.896, 1.040] | 54.453,69 |
| UPDATE TEXT · frequenza di servizio | op/s | 70,31 → 69,71 | 0.999× [0.975, 1.022] | 70,89 → 71,36 | 1.014× [0.948, 1.033] | 84,91 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 103,083 → 103,980 | 1.010× [1.005, 1.011] | 102,917 → 103,208 | 1.003× [0.999, 1.014] | 59,084 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 120,750 → 121,584 | 0.994× [0.856, 1.033] | 120,750 → 143,584 | 1.143× [0.993, 1.196] | 65,458 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 122,125 → 123,417 | 0.987× [0.832, 1.201] | 126,458 → 147,166 | 1.164× [0.994, 1.230] | 70 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 102,291 → 102,958 | 1.008× [1.006, 1.009] | 101,958 → 102,291 | 1.002× [0.997, 1.011] | 54,333 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 138,292 → 133,750 | 1.008× [0.810, 1.172] | 137 → 164,333 | 1.167× [1.013, 1.224] | 85,875 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 178,833 → 184,750 | 1.038× [1.018, 1.048] | 178,729 → 183,062 | 1.025× [1.006, 1.032] | 114,708 |
| LIKE TEXT non indicizzato · P95 | µs | 216,708 → 223,542 | 1.054× [1.018, 1.063] | 215,250 → 262 | 1.169× [1.037, 1.217] | 127,250 |
| LIKE TEXT non indicizzato · P99 | µs | 224,041 → 228,417 | 1.040× [0.855, 1.263] | 222,667 → 276,500 | 1.206× [1.024, 1.293] | 155,791 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 177,292 → 182,125 | 1.039× [1.014, 1.044] | 176,958 → 181,333 | 1.025× [1.003, 1.031] | 110,875 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 263,542 → 268,792 | 0.984× [0.883, 1.271] | 263,875 → 301,625 | 1.108× [0.963, 1.143] | 169,167 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 16,083 → 16 | 0.995× [0.990, 1.005] | 15,959 → 16 | 1.000× [0.997, 1.003] | 5,750 |
| Chiave TEXT presente · P95 | µs | 19,417 → 19,292 | 0.978× [0.839, 1.054] | 19,250 → 22,875 | 1.162× [0.984, 1.203] | 7,208 |
| Chiave TEXT presente · P99 | µs | 27,291 → 29,208 | 1.067× [1.064, 1.626] | 30,667 → 29,250 | 0.954× [0.680, 1.508] | 12,583 |
| Chiave TEXT presente · minimo dei campioni | µs | 15,750 → 15,750 | 1.000× [0.992, 1.005] | 15,708 → 15,583 | 0.997× [0.992, 1.000] | 5,375 |
| Chiave TEXT presente · massimo dei campioni | µs | 132,750 → 133,416 | 0.969× [0.835, 1.343] | 122,625 → 154,333 | 1.053× [0.769, 1.761] | 22,583 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 1,416 → 1,375 | 1.000× [0.971, 1.000] | 1,417 → 1,375 | 0.970× [0.970, 1.030] | 4,250 |
| Chiave TEXT assente · P95 | µs | 1,750 → 1,834 | 1.027× [0.815, 1.190] | 1,792 → 2,166 | 1.050× [0.981, 1.511] | 4,917 |
| Chiave TEXT assente · P99 | µs | 6,500 → 2,625 | 0.333× [0.226, 2.111] | 2,792 → 3,167 | 1.053× [0.563, 2.239] | 6,458 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,333 → 1,291 | 0.968× [0.968, 1.001] | 1,291 → 1,291 | 1.000× [1.000, 1.033] | 4,083 |
| Chiave TEXT assente · massimo dei campioni | µs | 187,250 → 183,750 | 0.970× [0.808, 1.187] | 192,750 → 229,792 | 1.117× [0.973, 1.192] | 7,959 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 40,041 → 40,270 | 1.002× [0.997, 1.015] | 40,187 → 40,667 | 1.007× [0.999, 1.016] | 15,917 |
| Intervallo TEXT · P95 | µs | 52,875 → 58,875 | 1.010× [0.985, 1.130] | 57,833 → 61,417 | 1.142× [0.875, 1.215] | 17,750 |
| Intervallo TEXT · P99 | µs | 59,209 → 60 | 1.061× [0.848, 1.254] | 58,958 → 70,708 | 1.291× [0.958, 1.503] | 26,083 |
| Intervallo TEXT · minimo dei campioni | µs | 38,917 → 39 | 1.000× [0.998, 1.006] | 39,208 → 39,167 | 0.999× [0.992, 1.024] | 15,083 |
| Intervallo TEXT · massimo dei campioni | µs | 70,375 → 71,667 | 0.990× [0.832, 1.202] | 68,875 → 91,584 | 1.161× [0.974, 1.400] | 28,709 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 13,982 → 14,135 | 0.997× [0.990, 1.015] | 13,974 → 13,913 | 0.996× [0.991, 1.037] | 11,943 |
| UPDATE TEXT · P95 | ms | 16,740 → 16,833 | 1.006× [0.953, 1.065] | 16,844 → 16,635 | 0.988× [0.939, 1.058] | 12,041 |
| UPDATE TEXT · P99 | ms | 17,562 → 19,448 | 1.092× [1.013, 1.162] | 17,666 → 17,767 | 1.006× [0.999, 1.055] | 12,187 |
| UPDATE TEXT · minimo dei campioni | ms | 10,931 → 10,978 | 1.002× [1.000, 1.015] | 11,438 → 10,959 | 0.958× [0.924, 1.097] | 10,002 |
| UPDATE TEXT · massimo dei campioni | ms | 18,784 → 21,912 | 1.218× [1.068, 1.237] | 17,722 → 18,923 | 1.068× [1.051, 1.104] | 16,112 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 11,616 → 11,749 | 1.007× [0.993, 1.021] | 11,750 → 11,568 | 0.984× [0.956, 1.026] | 11,924 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 13,057 → 12,884 | 0.996× [0.964, 1.018] | 12,803 → 12,911 | 1.008× [0.978, 1.017] | 12,015 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 13,284 → 14,704 | 1.106× [1.008, 1.159] | 13,107 → 13,245 | 0.994× [0.981, 1.038] | 12,178 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 9,399 → 9,033 | 0.961× [0.902, 1.127] | 9,415 → 9,404 | 0.990× [0.936, 0.999] | 9,944 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 13,530 → 19,472 | 1.496× [1.079, 1.532] | 13,139 → 16,691 | 1.259× [1.052, 1.270] | 16,097 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,440 → 2,418 | 0.989× [0.886, 1.058] | 2,327 → 2,294 | 0.970× [0.929, 1.090] | 0,019 |
| UPDATE TEXT, esecuzione · P95 | ms | 4,606 → 4,679 | 1.026× [0.952, 1.123] | 4,507 → 4,097 | 1.025× [0.730, 1.050] | 0,028 |
| UPDATE TEXT, esecuzione · P99 | ms | 5,253 → 5,197 | 0.989× [0.968, 1.012] | 5,102 → 4,926 | 0.966× [0.923, 1.101] | 0,034 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,486 → 1,486 | 1.000× [0.990, 1.010] | 1,511 → 1,509 | 0.998× [0.991, 1.060] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,545 → 5,517 | 0.995× [0.904, 1.115] | 5,382 → 5,565 | 1.013× [0.982, 1.130] | 0,054 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,562 → 10,375 | 0.991× [0.982, 0.991] | 10,766 → 10,766 | 1.009× [0.983, 1.009] | 0,266 |
| File principale | MiB | 9,844 → 9,844 | 1.000× [1.000, 1.000] | 10,141 → 10,141 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,056 → 3,056 | 1.000× [0.995, 1.000] | 3,012 → 3,012 | 1.000× [1.000, 1.000] | 14,113 |
| Potenza media attribuita | W | 0,1430 → 0,1391 | 0.983× [0.862, 1.061] | 0,1392 → 0,1455 | 1.080× [0.812, 1.119] | 0,0338 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.438 → 1.437 | 1.002× [0.992, 1.004] | 1.439 → 1.432 | 0.996× [0.985, 1.000] | 1.297 |
| CPU di sistema | ms | 179,665 → 190,666 | 1.003× [0.855, 1.098] | 177,095 → 174,989 | 0.956× [0.954, 1.141] | 52,687 |
| CPU totale | ms | 378,454 → 391,328 | 1.000× [0.919, 1.077] | 375,828 → 369,938 | 0.972× [0.966, 1.103] | 85,606 |
| CPU utente | ms | 198,789 → 200,662 | 0.997× [0.991, 1.057] | 197,632 → 194,949 | 0.986× [0.977, 1.069] | 32,919 |
| Occupazione CPU del processo | % | 25,68 → 26,30 | 0.997× [0.940, 1.049] | 25,65 → 25,44 | 1.002× [0.979, 1.046] | 7,04 |
| RSS corrente a fine telemetria | MiB | 10,078 → 10,031 | 0.994× [0.988, 1.002] | 10,141 → 10,141 | 0.997× [0.997, 1.002] | 7,750 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 30,078 → 30,078 | 1.000× [0.995, 1.000] | 30,547 → 30,547 | 1.000× [1.000, 1.000] | 2,922 |
| Velocità di scrittura attribuita | MiB/s | 20,410 → 20,106 | 0.997× [0.974, 1.017] | 20,855 → 21,011 | 1.013× [0.948, 1.031] | 2,420 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 209,503 → 206,942 | 0.986× [0.885, 1.038] | 203,895 → 211,467 | 1.048× [0.857, 1.104] | 40,762 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 92 → 90 | 0.900× [0.878, 1.033] | 93 → 95 | 1.022× [0.937, 1.055] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,078 → 10,031 | 0.994× [0.988, 1.002] | 10,141 → 10,141 | 0.997× [0.997, 1.002] | 7,750 |
| Intervallo wall della telemetria | s | 1,474 → 1,488 | 1.003× [0.978, 1.027] | 1,465 → 1,454 | 0.987× [0.970, 1.055] | 1,207 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,778 → 11,499 | 0.935× [0.917, 0.981] | 0 |
| Commit in preparazione | ms | 24,577 → 25,331 | 0.981× [0.960, 1.045] | 25,482 → 25,677 | 1.007× [0.992, 1.063] | 17,558 |
| Caricamento in preparazione | ms | 12,168 → 12,135 | 0.983× [0.968, 1.000] | 12,186 → 12,021 | 0.986× [0.963, 1.028] | 11,408 |
| Preparazione | ms | 58,582 → 58,982 | 1.001× [0.990, 1.007] | 70,686 → 70,102 | 0.992× [0.969, 1.022] | 38,014 |
| Apertura e schema in preparazione | ms | 21,128 → 21,328 | 1.014× [0.960, 1.063] | 21,572 → 21,967 | 1.021× [0.923, 1.034] | 9,167 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 1.052,86 → 1.050,26 | 0.998× [0.984, 1.000] | 1.056,42 → 1.048,96 | 0.995× [0.993, 1.006] | 1.988,89 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 576,37 → 576,82 | 1.004× [1.001, 1.005] | 581,21 → 566,41 | 0.985× [0.975, 0.986] | 1.020,83 |
| Chiave TEXT presente · frequenza di servizio | op/s | 32.268,89 → 32.646,24 | 1.008× [0.970, 1.089] | 32.971,69 → 33.521,89 | 1.017× [1.016, 1.032] | 113.663,49 |
| Chiave TEXT assente · frequenza di servizio | op/s | 14.705,00 → 14.925,36 | 1.001× [0.989, 1.053] | 14.467,01 → 16.145,32 | 1.116× [1.029, 1.124] | 194.800,77 |
| Intervallo TEXT · frequenza di servizio | op/s | 21.962,94 → 22.192,39 | 1.014× [0.974, 1.026] | 22.262,39 → 21.929,87 | 0.983× [0.972, 0.999] | 53.356,67 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 81,32 → 82,75 | 1.026× [1.018, 1.033] | 78,17 → 80,83 | 1.013× [0.978, 1.034] | 87,47 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 91,43 → 92,08 | 1.007× [0.991, 1.026] | 91,88 → 90,77 | 0.986× [0.967, 0.993] | 117.647,06 |
| UPDATE TEXT · frequenza di servizio | op/s | 42,89 → 43,82 | 1.020× [1.009, 1.022] | 42,23 → 42,79 | 0.991× [0.982, 1.015] | 87,40 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 946,021 → 949,312 | 1.003× [1.003, 1.008] | 944,333 → 950,812 | 1.005× [0.999, 1.007] | 504,583 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 962 → 971,042 | 1.002× [1.001, 1.054] | 954,333 → 967,541 | 1.014× [0.988, 1.017] | 516,750 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 940,167 → 941,958 | 1.002× [1.001, 1.006] | 937,583 → 941,875 | 1.001× [0.996, 1.005] | 454,458 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 0,996 → 0,986 | 0.990× [0.986, 1.101] | 1,006 → 0,981 | 0.984× [0.951, 0.991] | 0,596 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 1,719 → 1,725 | 0.996× [0.990, 1.004] | 1,710 → 1,759 | 1.016× [1.013, 1.029] | 0,972 |
| LIKE TEXT non indicizzato · P95 | ms | 1,791 → 1,754 | 0.989× [0.979, 1.052] | 1,739 → 1,795 | 1.030× [1.029, 1.032] | 0,995 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 1,708 → 1,713 | 0.991× [0.983, 1.003] | 1,697 → 1,733 | 1.011× [1.007, 1.021] | 0,952 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 1,902 → 1,901 | 1.028× [0.981, 1.052] | 1,875 → 1,871 | 0.992× [0.985, 1.015] | 1,104 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 26,375 → 26,146 | 1.006× [0.981, 1.016] | 26,083 → 25,604 | 0.972× [0.962, 1.002] | 7,479 |
| Chiave TEXT presente · P95 | µs | 32,042 → 30,083 | 0.939× [0.884, 1.074] | 31,584 → 30,042 | 0.959× [0.891, 0.982] | 10,833 |
| Chiave TEXT presente · minimo dei campioni | µs | 16,708 → 16,250 | 0.987× [0.968, 1.037] | 16,625 → 16,750 | 1.008× [0.993, 1.211] | 6,875 |
| Chiave TEXT presente · massimo dei campioni | µs | 138 → 135,042 | 0.979× [0.810, 1.010] | 124,917 → 115,417 | 0.923× [0.903, 1.027] | 26,833 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 1,646 → 1,709 | 1.051× [1.012, 1.052] | 1,646 → 1,792 | 1.088× [1.000, 1.132] | 4,584 |
| Chiave TEXT assente · P95 | µs | 9,041 → 7,625 | 0.876× [0.843, 0.878] | 8,542 → 7,500 | 0.844× [0.815, 0.892] | 6,333 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,500 → 1,500 | 1.000× [1.000, 1.088] | 1,458 → 1,583 | 1.086× [1.056, 1.115] | 4,334 |
| Chiave TEXT assente · massimo dei campioni | ms | 1,320 → 1,296 | 0.999× [0.947, 1.009] | 1,344 → 1,198 | 0.892× [0.886, 0.974] | 0,009 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 42,354 → 42,083 | 0.994× [0.985, 1.030] | 41,812 → 43,250 | 1.034× [1.000, 1.052] | 18,021 |
| Intervallo TEXT · P95 | µs | 60,584 → 60,459 | 1.005× [0.959, 1.030] | 60,167 → 59,833 | 1.011× [0.984, 1.024] | 21,250 |
| Intervallo TEXT · minimo dei campioni | µs | 27,041 → 27,208 | 1.019× [0.975, 1.122] | 27,125 → 27,291 | 1.005× [1.005, 1.028] | 16,291 |
| Intervallo TEXT · massimo dei campioni | µs | 72,625 → 71,333 | 0.982× [0.823, 1.033] | 72,834 → 72 | 1.015× [0.964, 1.055] | 31,167 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 23,031 → 22,943 | 0.992× [0.981, 0.998] | 22,937 → 22,919 | 1.022× [0.997, 1.039] | 11,129 |
| UPDATE TEXT · P95 | ms | 24,071 → 23,975 | 0.998× [0.972, 1.005] | 24,871 → 23,996 | 0.960× [0.857, 1.003] | 11,946 |
| UPDATE TEXT · minimo dei campioni | ms | 22,008 → 20,956 | 0.989× [0.918, 0.995] | 21,050 → 21,047 | 1.000× [1.000, 1.005] | 10,906 |
| UPDATE TEXT · massimo dei campioni | ms | 24,983 → 24,917 | 0.997× [0.971, 1.034] | 34,913 → 34,930 | 1.000× [0.983, 1.028] | 12,000 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 12,160 → 12,090 | 0.983× [0.970, 0.999] | 12,090 → 11,904 | 1.009× [0.978, 1.045] | 11,118 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 13,071 → 13,074 | 1.000× [0.983, 1.002] | 13,685 → 12,941 | 0.945× [0.724, 0.999] | 11,939 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 11,048 → 9,996 | 0.988× [0.840, 1.032] | 10,273 → 9,893 | 0.994× [0.932, 1.007] | 10,898 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 14,029 → 13,881 | 0.987× [0.981, 1.060] | 23,810 → 23,664 | 0.991× [0.983, 1.040] | 11,991 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,957 → 10,864 | 0.992× [0.982, 1.013] | 10,851 → 11,076 | 1.019× [1.008, 1.049] | 0,007 |
| UPDATE TEXT, esecuzione · P95 | ms | 11,090 → 11,087 | 1.000× [0.973, 1.014] | 11,147 → 11,215 | 1.010× [0.988, 1.036] | 0,016 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,739 → 10,621 | 0.993× [0.965, 0.993] | 10,639 → 10,806 | 1.018× [0.989, 1.028] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 11,118 → 11,107 | 0.999× [0.959, 1.018] | 11,305 → 11,464 | 1.025× [0.998, 1.026] | 0,019 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,500 → 4,500 | 1.000× [1.000, 1.000] | 6,953 → 6,953 | 1.000× [1.000, 1.000] | 1,926 |
| File principale | MiB | 4,500 → 4,500 | 1.000× [1.000, 1.000] | 6,953 → 6,953 | 1.000× [1.000, 1.000] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,571 → 8,571 | 1.000× [1.000, 1.000] | 6,253 → 6,253 | 1.000× [1.000, 1.000] | 0,284 |
| Potenza media attribuita | W | 0,7106 → 0,7252 | 1.017× [1.009, 1.021] | 0,7281 → 0,7362 | 1.001× [0.994, 1.011] | 0,2075 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 343 → 347 | 1.009× [1.006, 1.015] | 353 → 349 | 0.983× [0.978, 0.997] | 242 |
| CPU di sistema | ms | 66,248 → 63,837 | 0.964× [0.954, 0.980] | 68,060 → 68,464 | 1.006× [0.983, 1.051] | 5,904 |
| CPU totale | ms | 302,899 → 301,390 | 0.995× [0.981, 1.011] | 312,663 → 315,041 | 1.011× [1.008, 1.027] | 51,604 |
| CPU utente | ms | 237,455 → 237,553 | 1.004× [0.989, 1.020] | 245,115 → 247,928 | 1.019× [0.996, 1.033] | 45,700 |
| Occupazione CPU del processo | % | 56,69 → 56,76 | 1.013× [1.000, 1.018] | 57,36 → 58,41 | 1.018× [0.994, 1.019] | 18,77 |
| RSS corrente a fine telemetria | MiB | 18,375 → 18,469 | 1.002× [1.000, 1.007] | 18,500 → 18,625 | 1.006× [1.004, 1.007] | 12,859 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 38,570 → 38,570 | 1.000× [1.000, 1.000] | 43,480 → 43,480 | 1.000× [1.000, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 71,546 → 72,874 | 1.018× [1.006, 1.019] | 79,714 → 80,608 | 0.991× [0.983, 1.011] | 1,974 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 384,065 → 383,812 | 1.002× [0.999, 1.003] | 396,472 → 399,696 | 1.010× [1.000, 1.012] | 57,062 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 231 → 235 | 1.017× [1.004, 1.022] | 232 → 240 | 1.034× [1.030, 1.048] | 220 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,375 → 18,469 | 1.002× [1.000, 1.007] | 18,500 → 18,625 | 1.006× [1.004, 1.007] | 12,859 |
| Intervallo wall della telemetria | ms | 539,101 → 529,277 | 0.982× [0.982, 0.994] | 545,456 → 539,406 | 1.009× [0.989, 1.017] | 277,068 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 94,206 → 86,247 | 0.916× [0.916, 0.916] | 74,137 → 93,062 | 1.255× [1.255, 1.255] | 83,193 |
| Consolidamento | ms | 0 → 0 | — | 10,417 → 12,374 | 1.188× [1.188, 1.188] | 0 |
| Caricamento SQL | ms | 33,403 → 28,918 | 0.866× [0.866, 0.866] | 24,631 → 28,544 | 1.159× [1.159, 1.159] | 108,382 |
| Durata totale del caricamento | ms | 149,474 → 138,481 | 0.926× [0.926, 0.926] | 130,996 → 154,151 | 1.177× [1.177, 1.177] | 201,905 |
| Lettura del payload logico | GiB/s | 2,415 → 3,299 | 1.366× [1.366, 1.366] | 2,439 → 2,478 | 1.016× [1.016, 1.016] | 2,397 |
| Lettura logica con aperture e verifica | GiB/s | 1,946 → 2,660 | 1.367× [1.367, 1.367] | 1,969 → 1,987 | 1.009× [1.009, 1.009] | 1,873 |
| Scansione e materializzazione | ms | 12,940 → 9,474 | 0.732× [0.732, 0.732] | 12,813 → 12,609 | 0.984× [0.984, 0.984] | 13,039 |
| Aperture durante scansione | µs | 328,458 → 240,542 | 0.732× [0.732, 0.732] | 290,167 → 280 | 0.965× [0.965, 0.965] | 579,958 |
| Durata totale della scansione | ms | 16,059 → 11,749 | 0.732× [0.732, 0.732] | 15,875 → 15,727 | 0.991× [0.991, 0.991] | 16,689 |
| Preparazione | ms | 21,754 → 23,248 | 1.069× [1.069, 1.069] | 21,738 → 20,095 | 0.924× [0.924, 0.924] | 9,814 |
| Verifica dei risultati | ms | 2,707 → 1,991 | 0.736× [0.736, 0.736] | 2,686 → 2,759 | 1.027× [1.027, 1.027] | 2,593 |
| Durata totale del carico | ms | 165,532 → 150,230 | 0.908× [0.908, 0.908] | 146,870 → 169,878 | 1.157× [1.157, 1.157] | 218,594 |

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
| Potenza media attribuita | W | 0,4638 → 0,6086 | 1.312× [1.312, 1.312] | 0,5820 → 0,5295 | 0.910× [0.910, 0.910] | 1,0905 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 49 → 51 | 1.041× [1.041, 1.041] | 61 → 61 | 1.000× [1.000, 1.000] | 30 |
| CPU totale per riga logica del carico | ns/riga | 491.125 → 408.933,59 | 0.833× [0.833, 0.833] | 370.753,91 → 459.636,72 | 1.240× [1.240, 1.240] | 753.953,12 |
| CPU di sistema | ms | 81,412 → 63,162 | 0.776× [0.776, 0.776] | 53,465 → 75,024 | 1.403× [1.403, 1.403] | 169,267 |
| CPU totale | ms | 125,728 → 104,687 | 0.833× [0.833, 0.833] | 94,913 → 117,667 | 1.240× [1.240, 1.240] | 193,012 |
| CPU utente | ms | 44,316 → 41,525 | 0.937× [0.937, 0.937] | 41,448 → 42,643 | 1.029× [1.029, 1.029] | 23,745 |
| Occupazione CPU del processo | % | 75,95 → 69,68 | 0.917× [0.917, 0.917] | 64,62 → 69,27 | 1.072× [1.072, 1.072] | 88,30 |
| RSS corrente a fine telemetria | MiB | 56,484 → 55,750 | 0.987× [0.987, 0.987] | 55,656 → 55,766 | 1.002× [1.002, 1.002] | 45,281 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 140,430 → 140,430 | 1.000× [1.000, 1.000] | 140,512 → 140,512 | 1.000× [1.000, 1.000] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 848,352 → 934,762 | 1.102× [1.102, 1.102] | 956,706 → 827,132 | 0.865× [0.865, 0.865] | 297,963 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,457 → 2,926 | 1.191× [1.191, 1.191] | 2,735 → 2,879 | 1.052× [1.052, 1.052] | 7,628 |
| Energia attribuita | mJ | 76,770 → 91,423 | 1.191× [1.191, 1.191] | 85,480 → 89,957 | 1.052× [1.052, 1.052] | 238,377 |
| Energia attribuita per riga logica del carico | nJ/riga | 299.882,25 → 357.121,33 | 1.191× [1.191, 1.191] | 333.904,77 → 351.394,89 | 1.052× [1.052, 1.052] | 931.161,77 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.272 → 3.222 | 0.985× [0.985, 0.985] | 3.219 → 3.223 | 1.001× [1.001, 1.001] | 2.565 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 56,484 → 55,750 | 0.987× [0.987, 0.987] | 55,656 → 55,766 | 1.002× [1.002, 1.002] | 45,297 |
| Intervallo wall della telemetria | ms | 165,532 → 150,230 | 0.908× [0.908, 0.908] | 146,870 → 169,878 | 1.157× [1.157, 1.157] | 218,594 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 2,827 → 5,711 | 2.020× [2.020, 2.020] | 5,750 → 5,642 | 0.981× [0.981, 0.981] | 3,061 |
| Consolidamento | ms | 0 → 0 | — | 470,848 → 493,731 | 1.049× [1.049, 1.049] | 0 |
| Caricamento SQL | s | 0,873 → 0,896 | 1.026× [1.026, 1.026] | 0,874 → 0,892 | 1.020× [1.020, 1.020] | 3,296 |
| Durata totale del caricamento | s | 4,366 → 7,410 | 1.697× [1.697, 1.697] | 7,756 → 7,728 | 0.996× [0.996, 0.996] | 6,691 |
| Lettura del payload logico | GiB/s | 3,623 → 3,174 | 0.876× [0.876, 0.876] | 3,324 → 3,442 | 1.036× [1.036, 1.036] | 3,379 |
| Lettura logica con aperture e verifica | GiB/s | 2,772 → 2,428 | 0.876× [0.876, 0.876] | 2,548 → 2,629 | 1.032× [1.032, 1.032] | 2,517 |
| Scansione e materializzazione | ms | 276,017 → 315,089 | 1.142× [1.142, 1.142] | 300,879 → 290,512 | 0.966× [0.966, 0.966] | 295,986 |
| Aperture durante scansione | ms | 8,081 → 9,321 | 1.153× [1.153, 1.153] | 9,006 → 8,484 | 0.942× [0.942, 0.942] | 16,017 |
| Durata totale della scansione | ms | 360,736 → 411,889 | 1.142× [1.142, 1.142] | 392,517 → 380,325 | 0.969× [0.969, 0.969] | 397,286 |
| Preparazione | ms | 664,759 → 801,737 | 1.206× [1.206, 1.206] | 658,767 → 698,950 | 1.061× [1.061, 1.061] | 318,306 |
| Verifica dei risultati | ms | 74,703 → 84,919 | 1.137× [1.137, 1.137] | 80,343 → 79,067 | 0.984× [0.984, 0.984] | 73,620 |
| Durata totale del carico | s | 4,727 → 7,822 | 1.655× [1.655, 1.655] | 8,148 → 8,108 | 0.995× [0.995, 0.995] | 7,089 |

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
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,870 → 3,875 | 1.001× [1.001, 1.001] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,386 → 4,391 | 1.001× [1.001, 1.001] | 2,035 |
| Potenza media attribuita | W | 0,5741 → 0,3499 | 0.609× [0.609, 0.609] | 0,3346 → 0,3383 | 1.011× [1.011, 1.011] | 1,0221 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.651 → 1.580 | 0.957× [0.957, 0.957] | 2.088 → 2.058 | 0.986× [0.986, 0.986] | 980 |
| CPU totale per riga logica del carico | ns/riga | 413.235,35 → 421.069,58 | 1.019× [1.019, 1.019] | 412.256,47 → 419.519,29 | 1.018× [1.018, 1.018] | 700.218,51 |
| CPU di sistema | s | 2,079 → 2,111 | 1.015× [1.015, 1.015] | 2,052 → 2,106 | 1.026× [1.026, 1.026] | 5,016 |
| CPU totale | s | 3,385 → 3,449 | 1.019× [1.019, 1.019] | 3,377 → 3,437 | 1.018× [1.018, 1.018] | 5,736 |
| CPU utente | s | 1,306 → 1,339 | 1.025× [1.025, 1.025] | 1,326 → 1,331 | 1.004× [1.004, 1.004] | 0,720 |
| Occupazione CPU del processo | % | 71,61 → 44,10 | 0.616× [0.616, 0.616] | 41,45 → 42,38 | 1.023× [1.023, 1.023] | 80,92 |
| RSS corrente a fine telemetria | MiB | 56,484 → 56,531 | 1.001× [1.001, 1.001] | 59,547 → 56,844 | 0.955× [0.955, 0.955] | 45,656 |
| Byte letti attribuiti dal sistema | KiB | 128 → 0 | 0.000× [0.000, 0.000] | 0 → 0 | — | 52 |
| Velocità di lettura attribuita | KiB/s | 27,078 → 0 | 0.000× [0.000, 0.000] | 0 → 0 | — | 7,336 |
| Byte scritti attribuiti dal sistema | GiB | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,386 → 4,391 | 1.001× [1.001, 1.001] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 950,640 → 574,480 | 0.604× [0.604, 0.604] | 551,142 → 554,527 | 1.006× [1.006, 1.006] | 294,022 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,714 → 2,737 | 1.009× [1.009, 1.009] | 2,727 → 2,743 | 1.006× [1.006, 1.006] | 7,246 |
| Energia attribuita | J | 2,714 → 2,737 | 1.009× [1.009, 1.009] | 2,727 → 2,743 | 1.006× [1.006, 1.006] | 7,246 |
| Energia attribuita per riga logica del carico | nJ/riga | 331.296,44 → 334.125,70 | 1.009× [1.009, 1.009] | 332.831,17 → 334.811,61 | 1.006× [1.006, 1.006] | 884.486,31 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.272 → 3.272 | 1.000× [1.000, 1.000] | 3.468 → 3.292 | 0.949× [0.949, 0.949] | 2.868 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 7 |
| Picco RSS del processo a fine telemetria | MiB | 56,484 → 56,531 | 1.001× [1.001, 1.001] | 59,547 → 56,844 | 0.955× [0.955, 0.955] | 45,672 |
| Intervallo wall della telemetria | s | 4,727 → 7,822 | 1.655× [1.655, 1.655] | 8,148 → 8,108 | 0.995× [0.995, 0.995] | 7,089 |


## Campagne dedicate

613 osservazioni accettate: 355 nella matrice generale e 258 nelle quattro campagne dedicate. Altre otto osservazioni diagnostiche alternano l'ordine del carico delta da 1 GiB, per 621 osservazioni totali. I diversi confini di misura sono documentati in ogni rapporto.

## Bulk durable acknowledgement and explicit retirement

Matched single-writer transactions on 30 nonnullable integer columns. Each source and option
has three fresh-process observations at each of 10,000, 100,000 and 1,000,000 rows.
All cells are checked after the explicit checkpoint and reopen. The external reference uses
its existing matched durable WAL setup. The prior and candidate use identical option sets.
Times and memory are medians, with acknowledgement and checkpoint shown independently.
The complete durable interval includes both operations and their intervening extent check.
RSS is the process high-water mark at the end of the timed interval, including setup; verification
and reopen occur afterward. Requested retirement remains part of the complete durable cost.

| Rows | Arm | Load (ms) | Acknowledgement (ms) | Checkpoint (ms) | Durable (ms) | Total (ms) | Reopen (ms) |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 10,000 | prior-deferred | 30.287 | 23.303 | 0.000 | 23.311 | 53.609 | 0.203 |
| 10,000 | candidate-deferred | 30.815 | 18.901 | 3.348 | 22.195 | 52.949 | 0.195 |
| 10,000 | prior-cow-deferred | 30.267 | 22.354 | 0.000 | 22.358 | 52.787 | 0.199 |
| 10,000 | candidate-cow-deferred | 31.040 | 18.611 | 4.135 | 21.802 | 52.867 | 0.192 |
| 10,000 | reference | 29.778 | 11.288 | 5.131 | 16.454 | 46.191 | 0.468 |
| 100,000 | prior-deferred | 285.361 | 83.092 | 0.001 | 83.100 | 369.908 | 0.242 |
| 100,000 | candidate-deferred | 288.629 | 75.313 | 3.674 | 80.280 | 367.907 | 0.269 |
| 100,000 | prior-cow-deferred | 287.398 | 75.479 | 0.001 | 75.504 | 362.921 | 0.282 |
| 100,000 | candidate-cow-deferred | 290.268 | 71.767 | 4.608 | 75.594 | 365.884 | 0.275 |
| 100,000 | reference | 331.831 | 8.566 | 26.063 | 34.564 | 366.420 | 0.594 |
| 1,000,000 | prior-deferred | 2,797.560 | 620.329 | 0.001 | 620.361 | 3,410.119 | 0.328 |
| 1,000,000 | candidate-deferred | 2,852.589 | 626.249 | 7.045 | 633.318 | 3,503.573 | 0.277 |
| 1,000,000 | prior-cow-deferred | 2,812.630 | 570.377 | 0.001 | 570.401 | 3,357.290 | 0.291 |
| 1,000,000 | candidate-cow-deferred | 2,851.957 | 557.513 | 4.343 | 561.878 | 3,408.925 | 0.259 |
| 1,000,000 | reference | 3,313.643 | 8.611 | 146.113 | 154.749 | 3,468.418 | 0.653 |

| Rows | Arm | Peak RSS (MiB) | Retained WAL (bytes) | Process-attributed durable interval writes (MiB) | Main file (MiB) |
| ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | prior-deferred | 11.516 | 0 | 5.512 | 1.453 |
| 10,000 | candidate-deferred | 11.562 | 1,411,248 | 5.512 | 1.453 |
| 10,000 | prior-cow-deferred | 11.531 | 0 | 4.168 | 1.453 |
| 10,000 | candidate-cow-deferred | 11.547 | 160 | 4.168 | 1.453 |
| 10,000 | reference | 8.062 | 968,232 | 1.848 | 0.918 |
| 100,000 | prior-deferred | 13.906 | 0 | 52.902 | 16.344 |
| 100,000 | candidate-deferred | 13.938 | 17,048,072 | 52.902 | 16.344 |
| 100,000 | prior-cow-deferred | 13.906 | 0 | 36.645 | 16.344 |
| 100,000 | candidate-cow-deferred | 13.906 | 160 | 36.645 | 16.344 |
| 100,000 | reference | 9.422 | 11,840,912 | 14.520 | 11.227 |
| 1,000,000 | prior-deferred | 14.000 | 0 | 547.191 | 178.422 |
| 1,000,000 | candidate-deferred | 14.000 | 187,248,256 | 547.191 | 178.422 |
| 1,000,000 | prior-cow-deferred | 14.031 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-cow-deferred | 13.984 | 160 | 368.617 | 178.422 |
| 1,000,000 | reference | 9.609 | 128,008,432 | 123.469 | 121.367 |

| Rows | Candidate arm | Paired acknowledgement ratio | Paired durable ratio | Paired peak RSS ratio |
| ---: | --- | ---: | ---: | ---: |
| 10,000 | candidate-deferred | 0.821 | 0.993 | 1.005 |
| 10,000 | candidate-cow-deferred | 0.840 | 0.983 | 1.001 |
| 100,000 | candidate-deferred | 0.887 | 0.945 | 1.002 |
| 100,000 | candidate-cow-deferred | 0.929 | 0.978 | 1.000 |
| 1,000,000 | candidate-deferred | 1.010 | 1.021 | 1.000 |
| 1,000,000 | candidate-cow-deferred | 1.015 | 1.023 | 0.997 |

Ratios are medians of repetition-matched candidate divided by prior observations.
Raw observations, exact commands, executable identities and native environment are retained.
This campaign covers the optional deferred profile and its COW combination. Physical media
durability qualification is independent of these local performance observations.

## Pubblicazione tra tabelle indipendenti e variazioni di cardinalità

Due tabelle di tre BIGINT, 32 UPDATE su intervalli disgiunti di sei chiavi (tre presenti e tre assenti), 3 ripetizioni appaiate.
La tabella riporta le mediane delle osservazioni e dei quantili calcolati per ripetizione.
I retry sono serializzati e misurati dopo il completamento di tutti i primi tentativi.
I writer alternano tabella. Lo scenario stale inserisce in A e cancella in B una riga indipendente
dopo ogni tornata di preparazione, prima del commit. Il riferimento usa il proprio gate di scrittura
seriale; le mutazioni e gli oracoli restano equivalenti. Le misure iniziano su catalogo riaperto e
comprendono la preparazione, le mutazioni strutturali, l'acknowledgement e il checkpoint finale.
Il profilo group-deferred abilita anche COW per il fallback fuori dalla finestra del redo differito.
RSS di picco del processo fino al checkpoint, inclusa la costruzione del fixture; la verifica completa
di entrambe le tabelle avviene fuori dal tempo misurato e viene ripetuta dopo riapertura.

| Righe/tabella | Writer | Scenario | Profilo | Submission→ack P50 (ms) | Commit P95 (ms) | Update/s prima del checkpoint | Update/s completi | Checkpoint (ms) | RSS picco (MiB) | Conflitti | Generazioni UPDATE | WAL pre-checkpoint (KiB) |
| ---: | ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10000 | 1 | steady | prior-group-cow | 10.810 | 12.873 | 85.33 | 85.32 | 0.001 | 12.02 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-cow | 11.766 | 12.645 | 83.79 | 83.79 | 0.002 | 11.94 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-deferred | 4.756 | 13.904 | 175.85 | 165.06 | 10.886 | 11.89 | 0 | 32 | 256.00 |
| 10000 | 1 | steady | reference | 4.000 | 4.090 | 245.94 | 236.62 | 4.176 | 7.28 | 0 | — | 136.83 |
| 10000 | 1 | stale | prior-group-cow | 12.916 | 13.265 | 26.85 | 26.85 | 0.001 | 12.31 | 32 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-cow | 12.970 | 14.012 | 27.44 | 27.44 | 0.002 | 12.25 | 0 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-deferred | 5.096 | 5.992 | 54.04 | 53.07 | 10.841 | 12.28 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | reference | 3.940 | 4.014 | 88.16 | 87.35 | 3.078 | 7.25 | 0 | — | 394.33 |
| 10000 | 8 | steady | prior-group-cow | 47.556 | 92.843 | 85.57 | 85.56 | 0.001 | 12.89 | 24 | 32 | 0.00 |
| 10000 | 8 | steady | candidate-group-cow | 12.232 | 17.822 | 507.55 | 507.50 | 0.001 | 12.44 | 0 | 4 | 0.00 |
| 10000 | 8 | steady | candidate-group-deferred | 6.117 | 17.166 | 694.71 | 603.71 | 6.899 | 12.45 | 0 | 4 | 144.00 |
| 10000 | 8 | steady | reference | 28.871 | 4.038 | 270.61 | 262.41 | 3.691 | 7.92 | 0 | — | 136.83 |
| 10000 | 8 | stale | prior-group-cow | 48.973 | 94.936 | 66.79 | 66.78 | 0.001 | 13.06 | 32 | 32 | 0.00 |
| 10000 | 8 | stale | candidate-group-cow | 15.097 | 16.099 | 202.32 | 202.27 | 0.001 | 12.62 | 0 | 4 | 0.00 |
| 10000 | 8 | stale | candidate-group-deferred | 8.957 | 20.078 | 319.48 | 290.83 | 9.862 | 12.72 | 0 | 4 | 192.00 |
| 10000 | 8 | stale | reference | 29.978 | 4.001 | 206.49 | 204.29 | 2.858 | 7.98 | 0 | — | 169.02 |
| 100000 | 1 | steady | prior-group-cow | 10.858 | 12.745 | 85.78 | 85.77 | 0.001 | 14.61 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-cow | 11.818 | 12.859 | 73.53 | 73.52 | 0.001 | 14.47 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-deferred | 4.761 | 14.946 | 141.57 | 134.51 | 10.941 | 14.34 | 0 | 32 | 256.00 |
| 100000 | 1 | steady | reference | 3.916 | 4.029 | 258.77 | 250.11 | 5.067 | 9.31 | 0 | — | 128.78 |
| 100000 | 1 | stale | prior-group-cow | 11.149 | 13.021 | 30.44 | 30.43 | 0.001 | 14.94 | 32 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-cow | 13.001 | 14.009 | 26.19 | 26.19 | 0.001 | 14.88 | 0 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-deferred | 4.877 | 6.001 | 59.38 | 58.20 | 10.898 | 14.80 | 0 | 32 | 256.00 |
| 100000 | 1 | stale | reference | 3.962 | 4.015 | 95.02 | 93.60 | 5.096 | 9.36 | 0 | — | 394.33 |
| 100000 | 8 | steady | prior-group-cow | 51.833 | 95.266 | 76.01 | 76.00 | 0.001 | 15.50 | 24 | 32 | 0.00 |
| 100000 | 8 | steady | candidate-group-cow | 12.193 | 17.794 | 310.75 | 310.71 | 0.000 | 15.09 | 0 | 4 | 0.00 |
| 100000 | 8 | steady | candidate-group-deferred | 5.349 | 15.162 | 398.44 | 367.52 | 6.746 | 15.06 | 0 | 4 | 144.00 |
| 100000 | 8 | steady | reference | 29.856 | 4.024 | 260.06 | 254.43 | 4.777 | 10.00 | 0 | — | 128.78 |
| 100000 | 8 | stale | prior-group-cow | 49.056 | 95.888 | 62.12 | 62.11 | 0.001 | 15.78 | 32 | 32 | 0.00 |
| 100000 | 8 | stale | candidate-group-cow | 15.990 | 17.106 | 158.99 | 158.98 | 0.001 | 15.38 | 0 | 4 | 0.00 |
| 100000 | 8 | stale | candidate-group-deferred | 9.045 | 18.118 | 236.09 | 218.63 | 10.814 | 15.33 | 0 | 4 | 192.00 |
| 100000 | 8 | stale | reference | 27.080 | 3.994 | 213.64 | 206.99 | 4.686 | 10.02 | 0 | — | 160.97 |

Le generazioni UPDATE escludono le due mutazioni strutturali di ogni tornata stale. Il throughput
dei soli UPDATE comprende comunque quelle mutazioni; la tabella CSV riporta anche il throughput di
tutte le mutazioni. Le latenze per commit del riferimento e di GlifiStore hanno confini distinti
perché il riferimento esegue il proprio BEGIN/UPDATE dentro l'attesa serializzata di submission.
Il rapporto appaiato usa ogni osservazione con la stessa coordinata e ripetizione.

## Checked BIGINT-pair index refinement

27 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these three scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

### 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 13.9407 | 13.0988 | 11.2092 | 0.9413 | 1.2106 |
| reopen_ms | 0.2736 | 0.2090 | 0.4609 | 1.0354 | 0.4863 |
| hit_us | 25.5000 | 15.1040 | 5.7080 | 0.5705 | 2.6655 |
| miss_ms | 0.1551 | 0.0029 | 0.0051 | 0.0189 | 0.6077 |
| first_miss_ms | 0.1695 | 0.0788 | 0.0052 | 0.4648 | 15.1261 |
| later_miss_us | 155.0410 | 2.1670 | 5.0000 | 0.0119 | 0.4522 |
| update_prepare_ms | 1.7135 | 1.6042 | 0.0151 | 0.9362 | 115.1733 |
| update_durable_ms | 15.6672 | 15.0623 | 10.9560 | 0.9909 | 1.4170 |
| delete_prepare_ms | 1.2384 | 1.2527 | 0.0169 | 0.9863 | 72.3827 |
| delete_durable_ms | 10.8613 | 9.9825 | 10.9868 | 0.9191 | 0.9086 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.6406 | 0.5625 | 0.0391 | 0.8780 | 14.4000 |
| peak_rss_mib | 8.4062 | 8.6094 | 7.0938 | 1.0260 | 1.2137 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 1.0547 | 0.9258 | 0.2070 | 0.8778 | 4.4717 |

### 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 22.2150 | 22.2534 | 18.6959 | 1.0017 | 1.1576 |
| reopen_ms | 0.2092 | 0.2090 | 0.4358 | 0.9978 | 0.4772 |
| hit_us | 26.8960 | 16.1665 | 6.8960 | 0.5843 | 2.3443 |
| miss_ms | 1.2875 | 0.0022 | 0.0050 | 0.0017 | 0.4435 |
| first_miss_ms | 1.3279 | 0.5988 | 0.0054 | 0.4504 | 109.7089 |
| later_miss_us | 1,284.9170 | 1.6670 | 4.9170 | 0.0013 | 0.3419 |
| update_prepare_ms | 11.7405 | 11.7548 | 0.0174 | 1.0134 | 689.7674 |
| update_durable_ms | 17.8605 | 18.6298 | 9.9594 | 1.0431 | 1.8943 |
| delete_prepare_ms | 7.7699 | 8.0059 | 0.0185 | 1.0123 | 433.1216 |
| delete_durable_ms | 13.1207 | 14.0886 | 10.8988 | 1.1305 | 1.2938 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 2.8906 | 2.0625 | 0.2617 | 0.7135 | 7.8806 |
| peak_rss_mib | 10.2812 | 10.5000 | 7.4062 | 1.0213 | 1.4237 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 7.2812 | 5.5312 | 0.6367 | 0.7597 | 8.6871 |

### 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 100.9419 | 100.7887 | 75.6671 | 1.0249 | 1.3316 |
| reopen_ms | 0.2752 | 0.2816 | 0.4963 | 1.0428 | 0.5689 |
| hit_us | 27.6040 | 15.7085 | 7.1040 | 0.5690 | 2.2111 |
| miss_ms | 12.7964 | 0.0027 | 0.0052 | 0.0002 | 0.5218 |
| first_miss_ms | 13.2449 | 5.7215 | 0.0077 | 0.4299 | 742.2861 |
| later_miss_us | 12,663.4580 | 1.6250 | 5.0840 | 0.0001 | 0.3250 |
| update_prepare_ms | 111.6583 | 112.2493 | 0.0191 | 1.0029 | 6,111.7574 |
| update_durable_ms | 45.6040 | 49.1596 | 11.7801 | 1.0780 | 4.1731 |
| delete_prepare_ms | 72.2365 | 72.6057 | 0.0184 | 1.0051 | 3,971.5027 |
| delete_durable_ms | 48.4854 | 54.1071 | 9.9250 | 1.1127 | 5.4651 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 25.3906 | 17.0625 | 2.8750 | 0.6720 | 5.9348 |
| peak_rss_mib | 14.1406 | 14.3594 | 9.5312 | 1.0176 | 1.5066 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 90.5195 | 65.7695 | 5.9141 | 0.7266 | 11.1209 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).

## Independent dense JOIN pipeline

Three paired fresh read processes for each shape and arm. Fixture setup runs in separate processes.
Each read checks every ordered emitted BIGINT pair against its independent formula.
The first query is the first call on a newly opened owner; the host page cache is not cleared.
Warm latency is the median of seven calls per process, then the median of three process observations.
The narrow window returns 32 rows at varying input coordinates. The broad window returns every source row.
The six-lane derived input is joined to two two-lane dimensions. The final result projects two lanes.
Peak RSS is measured within the read subprocess. I/O includes query scratch and other attributed writes.
Ratios are medians of the three paired ratios; lower latency, RSS and I/O ratios indicate smaller cost.

| Source rows | Shape | Indicator | Prior delta | Candidate delta | Reference | Candidate consolidated | Prior consolidated | Delta ratio | Consolidated ratio |
| ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1000 | narrow | cold_ms | 0.336959 | 0.3305 | 0.076875 | 0.514667 | 0.514417 | 1.0253 | 1.001 |
| 1000 | narrow | warm_ms | 0.043 | 0.041834 | 0.027625 | 0.200542 | 0.198125 | 0.954442 | 1.0122 |
| 1000 | narrow | reopen_ms | 0.232917 | 0.230791 | 0.682458 | 0.231958 | 0.226083 | 1.02573 | 1.02565 |
| 1000 | narrow | peak_rss_mib | 7.29688 | 7.375 | 6.54688 | 7.60938 | 7.60938 | 1.00428 | 1.00205 |
| 1000 | narrow | current_rss_mib | 7.29688 | 7.375 | 6.54688 | 7.60938 | 7.60938 | 1.00428 | 1.00205 |
| 1000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | broad | cold_ms | 1.54696 | 1.52921 | 0.413708 | 1.72421 | 1.68921 | 0.988526 | 0.992992 |
| 1000 | broad | warm_ms | 1.11413 | 1.11275 | 0.313375 | 1.19396 | 1.19783 | 1.00138 | 1.01142 |
| 1000 | broad | reopen_ms | 0.316208 | 0.315875 | 0.765292 | 0.330041 | 0.306791 | 1.06312 | 1.01773 |
| 1000 | broad | peak_rss_mib | 8.23438 | 8.3125 | 6.70312 | 8.54688 | 8.46875 | 1.00762 | 1.00923 |
| 1000 | broad | current_rss_mib | 8.23438 | 8.3125 | 6.70312 | 8.54688 | 8.46875 | 1.00762 | 1.00923 |
| 1000 | broad | disk_write_mib | 0.5 | 0.5 | 0 | 0.5 | 0.5 | 1 | 1 |
| 1000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | cold_ms | 0.90925 | 0.931666 | 0.076417 | 1.75246 | 1.74275 | 0.999727 | 0.98503 |
| 10000 | narrow | warm_ms | 0.041792 | 0.041875 | 0.030625 | 1.38492 | 1.39975 | 1.00199 | 0.993632 |
| 10000 | narrow | reopen_ms | 0.226917 | 0.237792 | 0.678292 | 0.247625 | 0.256292 | 1.02305 | 0.950904 |
| 10000 | narrow | peak_rss_mib | 7.29688 | 7.375 | 6.54688 | 7.60938 | 7.60938 | 1.00858 | 1 |
| 10000 | narrow | current_rss_mib | 7.29688 | 7.375 | 6.54688 | 7.60938 | 7.60938 | 1.00858 | 1 |
| 10000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | broad | cold_ms | 14.0256 | 10.8328 | 3.38662 | 11.2733 | 14.4658 | 0.779193 | 0.82066 |
| 10000 | broad | warm_ms | 13.0983 | 10.0331 | 2.93042 | 10.5653 | 13.7674 | 0.769338 | 0.781592 |
| 10000 | broad | reopen_ms | 0.293625 | 0.31575 | 0.795417 | 0.321333 | 0.30475 | 1.07535 | 1.04744 |
| 10000 | broad | peak_rss_mib | 9.42188 | 9.42188 | 8.1875 | 9.60938 | 9.64062 | 0.996683 | 0.996759 |
| 10000 | broad | current_rss_mib | 9.42188 | 9.42188 | 8.1875 | 9.60938 | 9.64062 | 0.996683 | 0.996759 |
| 10000 | broad | disk_write_mib | 20.0938 | 10.2812 | 0 | 10.2812 | 20.0938 | 0.511664 | 0.511664 |
| 10000 | broad | disk_read_mib | 0.00390625 | 0 | 0 | 0 | 0.0078125 | — | — |
| 100000 | narrow | cold_ms | 6.77371 | 6.59371 | 0.085875 | 14.5875 | 14.4633 | 0.973427 | 0.984005 |
| 100000 | narrow | warm_ms | 0.044291 | 0.042583 | 0.030292 | 13.5495 | 13.5496 | 0.948274 | 1.0014 |
| 100000 | narrow | reopen_ms | 0.296917 | 0.285292 | 0.782208 | 0.291541 | 0.272667 | 0.919732 | 1.06922 |
| 100000 | narrow | peak_rss_mib | 7.375 | 7.35938 | 6.57812 | 7.5625 | 7.59375 | 0.997881 | 0.995885 |
| 100000 | narrow | current_rss_mib | 7.375 | 7.35938 | 6.57812 | 7.5625 | 7.59375 | 0.997881 | 0.995885 |
| 100000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | broad | cold_ms | 116.509 | 88.5243 | 31.5304 | 93.9633 | 123.432 | 0.769094 | 0.761258 |
| 100000 | broad | warm_ms | 112.357 | 83.9024 | 30.313 | 89.4176 | 117.917 | 0.746211 | 0.76571 |
| 100000 | broad | reopen_ms | 0.313625 | 0.347167 | 0.72075 | 0.35475 | 0.333875 | 0.982463 | 1.09853 |
| 100000 | broad | peak_rss_mib | 18.6406 | 18.4688 | 20.375 | 18.6406 | 18.8594 | 0.99078 | 0.988401 |
| 100000 | broad | current_rss_mib | 18.6406 | 18.4688 | 20.375 | 18.6406 | 18.8594 | 0.99078 | 0.988401 |
| 100000 | broad | disk_write_mib | 203.312 | 105.312 | 0 | 105.312 | 203.312 | 0.517983 | 0.517983 |
| 100000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |

## Diagnostica del caricamento delta da 1 GiB

Quattro coppie aggiuntive, alternando precedente e candidato, sul medesimo ingresso e sullo stesso confine Release. Il singolo risultato della matrice generale resta conservato.

| Indicatore | Mediana precedente | Mediana candidata | Rapporto appaiato candidato/precedente | Intervallo |
| --- | ---: | ---: | ---: | ---: |
| Inserimento (ms) | 886.326 | 888.932 | 1.002 | 0.998–1.013 |
| Commit e checkpoint (ms) | 4814.515 | 4244.526 | 0.993 | 0.710–1.005 |
| Caricamento totale (ms) | 6450.991 | 5872.714 | 0.997 | 0.789–1.008 |
| Scansione (ms) | 383.906 | 404.305 | 1.026 | 0.980–1.182 |
| CPU totale (ms) | 3413.820 | 3416.999 | 1.002 | 0.993–1.009 |
| Scritture (MiB) | 4493.750 | 4493.750 | 1.000 | 1.000–1.000 |
| Picco RSS (MiB) | 56.531 | 56.539 | 1.002 | 0.997–1.004 |

Il rapporto appaiato del caricamento totale è 0,997; le scritture attribuite sono identiche in tutte le coppie. La variazione del singolo risultato da 4,366 a 7,410 s non si è riprodotta sistematicamente nelle quattro coppie diagnostiche. La qualifica protetta e le cause della variabilità di sincronizzazione restano aperte.

[Dati e statistiche](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/large-diagnostic-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/large-diagnostic-raw.jsonl) · [Comandi](large-diagnostic-commands.jsonl).
