# Qualificazione appaiata di concorrenza, commit e letture V3

355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `b8a1b470f6a4288131d9521fc84cdfb6b6864d5b`. Manifesto candidato `cad0479de3be8c8f68fb798027a8ddf314024215370670ebfb8c35d2357d5cec`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 447.536,21 → 462.050,39 | 1.032× [1.026, 1.037] | 370.622,85 → 371.230,24 | 1.010× [0.985, 1.010] | 351.281,45 |
| Lettura completata · P50 | µs | 18,208 → 18,104 | 0.991× [0.990, 1.011] | 24,500 → 24,791 | 1.005× [1.002, 1.022] | 15,896 |
| Lettura completata · P99 | µs | 56,583 → 54,583 | 0.965× [0.916, 1.002] | 93,250 → 90,541 | 0.971× [0.914, 1.150] | 87,958 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 700,76 → 706,17 | 1.008× [1.002, 1.030] | 736,22 → 739,61 | 1.008× [0.994, 1.019] | 619,25 |
| Picco RSS del processo a fine telemetria | MiB | 11,031 → 11,031 | 1.000× [0.997, 1.006] | 13,078 → 12,406 | 0.950× [0.949, 0.956] | 8,250 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 87,31 → 88,26 | 0.983× [0.958, 1.085] | 85,87 → 85,05 | 0.998× [0.985, 1.022] | 246,10 |
| Operazioni completate, checkpoint finale incluso | op/s | 698,49 → 706,05 | 0.983× [0.958, 1.085] | 686,98 → 680,40 | 0.998× [0.985, 1.022] | 1.968,83 |
| Letture completate | op/s | 611,18 → 617,79 | 0.983× [0.958, 1.085] | 601,10 → 595,35 | 0.998× [0.985, 1.022] | 1.782,30 |
| Scrittura completata · P95 | ms | 12,072 → 12,983 | 1.077× [0.920, 1.079] | 13,002 → 12,995 | 0.999× [0.987, 1.001] | 4,042 |
| Lettura completata · P99 | µs | 342,292 → 376,042 | 1.109× [1.038, 1.180] | 467,875 → 458,958 | 0.828× [0.769, 1.562] | 122,833 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 10,03 → 10,28 | 0.921× [0.825, 1.025] | 9,55 → 11,06 | 1.132× [0.983, 1.296] | 8,42 |
| Picco RSS del processo a fine telemetria | MiB | 10,750 → 10,812 | 1.006× [1.006, 1.006] | 12,766 → 11,922 | 0.939× [0.934, 0.949] | 7,781 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 348.099,4 → 348.205,5 | 1.000× [0.979, 1.059] | 348.063,6 → 351.519,1 | 1.013× [0.927, 1.014] | 311.477,2 |
| Commit e checkpoint | ms | 543,376 → 572,138 | 1.066× [0.987, 1.085] | 572,998 → 556,251 | 0.971× [0.963, 0.977] | 113,245 |
| Righe durevoli | righe/s | 294.105,2 → 291.006,7 | 0.989× [0.985, 1.035] | 290.318,7 → 292.721,6 | 1.015× [0.942, 1.018] | 300.057,1 |
| Righe, tutte le fasi previste | righe/s | 294.105,2 → 291.006,7 | 0.989× [0.985, 1.035] | 205.871,0 → 219.382,8 | 1.066× [1.035, 1.066] | 300.057,1 |
| File principale | MiB | 129,797 → 129,797 | 1.000× [1.000, 1.000] | 259,734 → 240,469 | 0.926× [0.926, 0.926] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,899 → 2,941 | 1.014× [1.000, 1.015] | 5,883 → 5,631 | 0.957× [0.953, 0.957] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 15,031 → 15,062 | 1.002× [1.000, 1.004] | 15,641 → 15,578 | 0.999× [0.996, 1.000] | 11,969 |
| Riapertura | ms | 0,367 → 0,377 | 1.027× [0.937, 1.126] | 0,389 → 0,392 | 1.010× [0.785, 1.230] | 1,075 |
| SUM filtrata · prima chiamata | ms | 81,566 → 85,732 | 1.051× [1.032, 1.051] | 75,286 → 73,704 | 1.033× [0.979, 1.070] | 57,277 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 191,042 → 178,917 | 0.940× [0.823, 0.969] | 350,417 → 336,375 | 0.965× [0.835, 1.042] | 182,750 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,209 → 2,792 | 1.263× [1.254, 1.264] | 2,292 → 2,708 | 1.140× [1.127, 1.378] | 20,833 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 10,502 → 10,524 | 1.002× [0.981, 1.120] | 12,029 → 12,974 | 1.077× [1.030, 1.078] | 10,627 |
| Ordinamento non indicizzato · P50 | ms | 22,884 → 23,349 | 1.019× [1.017, 1.049] | 24,856 → 25,202 | 1.023× [1.003, 1.036] | 33,516 |
| JOIN e aggregazione · P50 | ms | 24,356 → 20,223 | 0.830× [0.809, 0.853] | 26,409 → 22,442 | 0.846× [0.828, 0.873] | 23,493 |
| JOIN di tre tabelle · P50 | µs | 93,209 → 83,917 | 0.956× [0.755, 1.384] | 127,625 → 120,667 | 0.936× [0.920, 0.945] | 45,916 |
| Funzione finestra di rango · P50 | µs | 93,666 → 96,791 | 1.075× [1.026, 1.088] | 122,334 → 125,417 | 1.020× [1.017, 1.097] | 123,708 |
| Picco RSS del processo a fine telemetria | MiB | 37,172 → 37,172 | 1.001× [1.000, 1.302] | 28,875 → 37,422 | 1.296× [1.001, 1.297] | 26,547 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 6,635 → 4,534 | 0.683× [0.683, 0.683] | 4,994 → 5,160 | 1.033× [1.033, 1.033] | 6,592 |
| Durata totale della scansione | ms | 404,834 → 344,936 | 0.852× [0.852, 0.852] | 406,824 → 408,525 | 1.004× [1.004, 1.004] | 421,252 |
| Lettura logica con aperture e verifica | GiB/s | 2,470 → 2,899 | 1.174× [1.174, 1.174] | 2,458 → 2,448 | 0.996× [0.996, 0.996] | 2,374 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,133 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,387 → 4,391 | 1.001× [1.001, 1.001] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 57,422 → 56,359 | 0.981× [0.981, 0.981] | 56,219 → 56,344 | 1.002× [1.002, 1.002] | 45,688 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,721 → 2,714 | 0.998× [0.998, 0.998] | 2,749 → 2,745 | 0.999× [0.999, 0.999] | 7,162 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 10,958 |
| Operazioni completate (totale) | op/s | 143.601,68 → 141.192,69 | 1.007× [0.971, 1.243] | 81.071,46 → 82.576,20 | 1.019× [0.981, 1.042] | 257.286,43 |
| Letture completate | op/s | 143.601,68 → 141.192,69 | 1.007× [0.971, 1.243] | 81.071,46 → 82.576,20 | 1.019× [0.981, 1.042] | 257.286,43 |
| Lettura completata · frequenza di servizio | op/s | 148.024,11 → 145.348,18 | 1.006× [0.968, 1.246] | 82.232,59 → 83.976,88 | 1.021× [0.982, 1.042] | 273.042,49 |
| Preparazione | ms | 29,308 → 28,356 | 0.968× [0.815, 1.050] | 47,940 → 43,654 | 0.911× [0.859, 0.973] | 18,688 |
| Durata totale del carico | ms | 1,783 → 1,813 | 0.993× [0.805, 1.030] | 3,158 → 3,100 | 0.982× [0.959, 1.019] | 0,995 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 11,354 → 11,354 | 0.993× [0.835, 1.006] | 18,708 → 18,354 | 0.976× [0.974, 1.058] | 3,583 |
| Lettura completata · P95 | µs | 12,583 → 13,916 | 1.000× [0.751, 1.110] | 26,167 → 24,458 | 0.933× [0.932, 1.005] | 3,958 |
| Lettura completata · P99 | µs | 17,875 → 19,958 | 1.086× [0.739, 1.149] | 38,959 → 34,625 | 0.882× [0.871, 1.025] | 6,250 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,916 | 0.955× [0.600, 1.047] | 0,875 → 0,875 | 1.000× [1.000, 1.046] | 3,375 |
| Lettura completata · massimo dei campioni | µs | 34,750 → 38,334 | 1.086× [1.046, 1.103] | 74,333 → 73,417 | 0.985× [0.860, 1.135] | 14,292 |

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
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 1,906 | 0.897× [0.897, 0.897] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 1,906 | 0.897× [0.897, 0.897] | 0,121 |
| Picco RSS | MiB | 9,438 → 9,438 | 1.003× [0.997, 1.005] | 10,578 → 9,906 | 0.936× [0.935, 0.949] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1094 → 1,0969 | 1.004× [0.982, 436.120] | 1,0894 → 1,1123 | 1.021× [0.987, 1.028] | 1,3921 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1 → 2 | 2.000× [1.000, 2.000] | 1 → 1 | 1.000× [1.000, 2.000] | 1 |
| CPU di sistema | µs | 366 → 400 | 1.003× [0.693, 1.093] | 333 → 304 | 0.927× [0.866, 1.039] | 316 |
| CPU totale | ms | 1,803 → 1,836 | 0.995× [0.802, 1.027] | 3,185 → 3,130 | 0.983× [0.959, 1.017] | 1,021 |
| CPU utente | ms | 1,438 → 1,436 | 0.993× [0.838, 1.011] | 2,868 → 2,836 | 0.989× [0.971, 1.014] | 0,710 |
| Occupazione CPU del processo | % | 101,52 → 101,30 | 0.997× [0.996, 1.002] | 101,03 → 100,96 | 1.000× [0.998, 1.001] | 102,26 |
| RSS corrente a fine telemetria | MiB | 9,344 → 9,344 | 1.003× [0.997, 1.005] | 10,469 → 9,797 | 0.936× [0.934, 0.949] | 6,828 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 1,966 → 1,972 | 1.011× [0.997, 350.925] | 3,440 → 3,431 | 1.002× [0.986, 1.006] | 1,385 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 18 → 15 | 0.833× [0.789, 0.944] | 25 → 23 | 0.880× [0.852, 1.174] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,438 → 9,438 | 1.003× [0.997, 1.005] | 10,578 → 9,906 | 0.936× [0.935, 0.949] | 6,859 |
| Intervallo wall della telemetria | ms | 1,783 → 1,813 | 0.993× [0.805, 1.030] | 3,158 → 3,100 | 0.982× [0.959, 1.019] | 0,995 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,250 |
| Operazioni completate (totale) | op/s | 244.201,99 → 248.956,52 | 1.023× [1.008, 1.026] | 153.360,36 → 153.251,34 | 1.004× [0.999, 1.018] | 320.475,71 |
| Letture completate | op/s | 244.201,99 → 248.956,52 | 1.023× [1.008, 1.026] | 153.360,36 → 153.251,34 | 1.004× [0.999, 1.018] | 320.475,71 |
| Lettura completata · frequenza di servizio | op/s | 125.501,52 → 127.860,79 | 1.020× [1.007, 1.029] | 77.975,50 → 77.868,61 | 1.004× [0.999, 1.011] | 176.007,92 |
| Preparazione | ms | 28,039 → 28,020 | 0.973× [0.919, 1.050] | 48,426 → 46,549 | 0.949× [0.919, 0.961] | 19,550 |
| Durata totale del carico | ms | 2,097 → 2,057 | 0.978× [0.975, 0.992] | 3,339 → 3,341 | 0.996× [0.983, 1.001] | 1,598 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 12,750 → 12,416 | 0.977× [0.969, 0.977] | 21,458 → 21,437 | 0.993× [0.990, 1.009] | 4,167 |
| Lettura completata · P95 | µs | 16,250 → 15,625 | 0.949× [0.945, 0.982] | 25,834 → 26,458 | 0.998× [0.992, 1.024] | 11,917 |
| Lettura completata · P99 | µs | 26,625 → 30,792 | 1.157× [0.947, 1.303] | 42 → 46,041 | 1.096× [0.982, 1.136] | 17,042 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,875 | 0.955× [0.954, 1.046] | 0,917 → 0,916 | 0.999× [0.956, 1.000] | 2,292 |
| Lettura completata · massimo dei campioni | µs | 78,084 → 78,792 | 1.014× [0.952, 1.034] | 112 → 109,166 | 0.967× [0.956, 1.034] | 30,625 |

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
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 1,906 | 0.897× [0.897, 0.897] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 1,906 | 0.897× [0.897, 0.897] | 0,121 |
| Picco RSS | MiB | 9,625 → 9,688 | 1.006× [1.003, 1.008] | 10,875 → 10,266 | 0.941× [0.940, 0.947] | 7,047 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,9533 → 2,0241 | 1.041× [0.924, 1.041] | 2,0788 → 1,2769 | 0.999× [0.546, 1.205] | 1,9596 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 7 → 7 | 1.286× [0.625, 1.400] | 4 → 6 | 1.500× [0.750, 1.667] | 124 |
| CPU di sistema | ms | 1,088 → 1,056 | 0.971× [0.949, 0.986] | 0,734 → 0,732 | 0.997× [0.963, 1.010] | 1,052 |
| CPU totale | ms | 4,186 → 4,111 | 0.977× [0.976, 0.992] | 6,709 → 6,687 | 0.996× [0.986, 0.997] | 2,874 |
| CPU utente | ms | 3,108 → 3,055 | 0.985× [0.979, 0.995] | 5,975 → 5,955 | 0.994× [0.989, 0.997] | 1,859 |
| Occupazione CPU del processo | % | 199,65 → 199,79 | 1.000× [0.999, 1.001] | 198,84 → 199,50 | 1.000× [0.996, 1.003] | 182,42 |
| RSS corrente a fine telemetria | MiB | 9,422 → 9,484 | 1.007× [1.003, 1.008] | 10,656 → 10,047 | 0.940× [0.939, 0.946] | 7 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,095 → 4,155 | 1.015× [0.917, 1.018] | 7,013 → 4,210 | 1.000× [0.537, 1.201] | 3,110 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 31 → 29 | 0.906× [0.871, 1.034] | 43 → 44 | 1.000× [1.000, 1.023] | 11 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,625 → 9,688 | 1.006× [1.003, 1.008] | 10,875 → 10,266 | 0.941× [0.940, 0.947] | 7,047 |
| Intervallo wall della telemetria | ms | 2,097 → 2,057 | 0.978× [0.975, 0.992] | 3,339 → 3,341 | 0.996× [0.983, 1.001] | 1,598 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 12,417 |
| Operazioni completate (totale) | op/s | 428.855,62 → 435.351,01 | 1.015× [1.012, 1.015] | 291.602,89 → 285.983,59 | 0.980× [0.979, 0.981] | 422.159,24 |
| Letture completate | op/s | 428.855,62 → 435.351,01 | 1.015× [1.012, 1.015] | 291.602,89 → 285.983,59 | 0.980× [0.979, 0.981] | 422.159,24 |
| Lettura completata · frequenza di servizio | op/s | 112.404,86 → 112.984,80 | 1.005× [1.001, 1.011] | 75.103,16 → 74.155,98 | 0.987× [0.975, 0.992] | 114.407,14 |
| Preparazione | ms | 27,127 → 25,687 | 0.932× [0.923, 1.162] | 46,748 → 42,985 | 0.920× [0.912, 0.999] | 17,887 |
| Durata totale del carico | ms | 2,388 → 2,352 | 0.985× [0.985, 0.988] | 3,512 → 3,581 | 1.021× [1.020, 1.022] | 2,426 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 13,542 → 13,604 | 1.002× [0.995, 1.009] | 21,833 → 21,875 | 1.003× [0.991, 1.005] | 6,792 |
| Lettura completata · P95 | µs | 18,333 → 17,167 | 0.963× [0.902, 0.978] | 26,958 → 27,750 | 1.049× [1.009, 1.055] | 19,750 |
| Lettura completata · P99 | µs | 31,583 → 30,916 | 0.951× [0.916, 1.003] | 61,125 → 63,083 | 1.027× [0.998, 1.032] | 26,833 |
| Lettura completata · minimo dei campioni | µs | 0,959 → 1 | 1.043× [1.000, 1.091] | 0,958 → 0,916 | 0.956× [0.916, 1.000] | 2,333 |
| Lettura completata · massimo dei campioni | µs | 85,042 → 83,834 | 0.986× [0.943, 1.066] | 121,833 → 116,625 | 0.982× [0.747, 1.017] | 46,125 |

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
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 1,906 | 0.897× [0.897, 0.897] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 1,906 | 0.897× [0.897, 0.897] | 0,121 |
| Picco RSS | MiB | 10,047 → 10,109 | 1.006× [1.000, 1.006] | 11,562 → 10,938 | 0.946× [0.943, 0.947] | 7,422 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,8398 → 3,8653 | 1.010× [1.003, 1.026] | 4,0933 → 4,0671 | 0.993× [0.974, 1.004] | 3,3156 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 42 → 33 | 0.857× [0.767, 0.857] | 18 → 23 | 1.278× [1.273, 1.438] | 614 |
| CPU di sistema | ms | 2,477 → 2,466 | 0.996× [0.962, 1.001] | 1,579 → 1,690 | 1.041× [1.036, 1.087] | 3,419 |
| CPU totale | ms | 9,319 → 9,260 | 0.994× [0.987, 0.995] | 13,854 → 14,013 | 1.011× [1.006, 1.025] | 7,593 |
| CPU utente | ms | 6,852 → 6,794 | 0.993× [0.982, 1.007] | 12,275 → 12,369 | 1.008× [1.002, 1.017] | 4,174 |
| Occupazione CPU del processo | % | 390,28 → 393,15 | 1.009× [0.999, 1.010] | 394,52 → 391,36 | 0.992× [0.986, 1.003] | 313,51 |
| RSS corrente a fine telemetria | MiB | 9,625 → 9,688 | 1.006× [1.000, 1.006] | 11,125 → 10,500 | 0.944× [0.941, 0.945] | 7,359 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,168 → 9,126 | 0.995× [0.991, 1.011] | 14,381 → 14,563 | 1.013× [0.994, 1.026] | 7,944 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 55 → 50 | 0.962× [0.875, 0.982] | 84 → 84 | 0.988× [0.966, 1.000] | 27 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,047 → 10,109 | 1.006× [1.000, 1.006] | 11,562 → 10,938 | 0.946× [0.943, 0.947] | 7,422 |
| Intervallo wall della telemetria | ms | 2,388 → 2,352 | 0.985× [0.985, 0.988] | 3,512 → 3,581 | 1.021× [1.020, 1.022] | 2,426 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 14,334 |
| Operazioni completate (totale) | op/s | 447.536,21 → 462.050,39 | 1.032× [1.026, 1.037] | 370.622,85 → 371.230,24 | 1.010× [0.985, 1.010] | 351.281,45 |
| Letture completate | op/s | 447.536,21 → 462.050,39 | 1.032× [1.026, 1.037] | 370.622,85 → 371.230,24 | 1.010× [0.985, 1.010] | 351.281,45 |
| Lettura completata · frequenza di servizio | op/s | 59.516,73 → 61.085,35 | 1.027× [0.986, 1.031] | 48.855,66 → 49.077,68 | 1.005× [0.964, 1.014] | 46.297,09 |
| Preparazione | ms | 27,120 → 26,179 | 0.963× [0.947, 0.978] | 45,800 → 43,896 | 0.958× [0.944, 0.959] | 18,501 |
| Durata totale del carico | ms | 4,576 → 4,432 | 0.969× [0.965, 0.974] | 5,526 → 5,517 | 0.991× [0.990, 1.015] | 5,830 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 18,208 → 18,104 | 0.991× [0.990, 1.011] | 24,500 → 24,791 | 1.005× [1.002, 1.022] | 15,896 |
| Lettura completata · P95 | µs | 39 → 38,791 | 0.982× [0.973, 1.050] | 47 → 46,917 | 0.998× [0.963, 1.048] | 60 |
| Lettura completata · P99 | µs | 56,583 → 54,583 | 0.965× [0.916, 1.002] | 93,250 → 90,541 | 0.971× [0.914, 1.150] | 87,958 |
| Lettura completata · minimo dei campioni | µs | 1 → 1,083 | 1.083× [1.042, 1.129] | 1 → 0,959 | 0.959× [0.822, 1.000] | 2,250 |
| Lettura completata · massimo dei campioni | µs | 173,833 → 170,208 | 0.971× [0.897, 0.979] | 220,291 → 209,750 | 0.931× [0.923, 1.005] | 146,917 |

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
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 1,906 | 0.897× [0.897, 0.897] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 1,906 | 0.897× [0.897, 0.897] | 0,121 |
| Picco RSS | MiB | 11,031 → 11,031 | 1.000× [0.997, 1.006] | 13,078 → 12,406 | 0.950× [0.949, 0.956] | 8,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,2607 → 4,3404 | 1.019× [1.014, 1.023] | 4,9251 → 4,9633 | 1.008× [0.999, 1.024] | 3,2498 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 801 → 778 | 1.025× [0.971, 1.095] | 447 → 453 | 0.950× [0.919, 1.143] | 1.879 |
| CPU di sistema | ms | 11,941 → 12,273 | 1.028× [0.998, 1.049] | 8,753 → 8,918 | 1.011× [0.989, 1.066] | 23,665 |
| CPU totale | ms | 32,180 → 31,415 | 0.972× [0.971, 1.004] | 40,872 → 40,921 | 0.998× [0.985, 1.035] | 35,864 |
| CPU utente | ms | 20,039 → 19,155 | 0.956× [0.937, 0.977] | 32,119 → 31,992 | 0.994× [0.984, 1.026] | 12,321 |
| Occupazione CPU del processo | % | 700,76 → 706,17 | 1.008× [1.002, 1.030] | 736,22 → 739,61 | 1.008× [0.994, 1.019] | 619,25 |
| RSS corrente a fine telemetria | MiB | 10,172 → 10,188 | 1.002× [0.998, 1.006] | 12,203 → 11,531 | 0.946× [0.945, 0.953] | 8,109 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,490 → 19,238 | 0.987× [0.978, 0.997] | 27,314 → 27,400 | 0.999× [0.990, 1.040] | 18,960 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 114 → 113 | 0.991× [0.949, 1.055] | 181 → 181 | 1.000× [0.973, 1.039] | 49 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,031 → 11,031 | 1.000× [0.997, 1.006] | 13,078 → 12,406 | 0.950× [0.949, 0.956] | 8,250 |
| Intervallo wall della telemetria | ms | 4,576 → 4,432 | 0.969× [0.965, 0.974] | 5,526 → 5,517 | 0.991× [0.990, 1.015] | 5,830 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,374 |
| Operazioni completate (totale) | op/s | 172,77 → 173,18 | 1.000× [0.983, 1.003] | 179,01 → 174,22 | 0.986× [0.909, 0.993] | 505,47 |
| Operazioni completate, checkpoint finale incluso | op/s | 172,77 → 173,18 | 1.000× [0.983, 1.003] | 179,01 → 174,22 | 0.986× [0.909, 0.993] | 492,35 |
| Scritture completate, checkpoint finale incluso | op/s | 86,39 → 86,59 | 1.000× [0.983, 1.003] | 89,50 → 87,11 | 0.986× [0.909, 0.993] | 246,18 |
| Letture completate | op/s | 86,39 → 86,59 | 1.000× [0.983, 1.003] | 89,50 → 87,11 | 0.986× [0.909, 0.993] | 252,73 |
| Lettura completata · frequenza di servizio | op/s | 59.761,81 → 60.112,97 | 0.911× [0.877, 1.099] | 40.864,07 → 34.990,12 | 0.856× [0.718, 0.980] | 175.099,72 |
| Preparazione | ms | 30,289 → 29,740 | 0.986× [0.970, 1.086] | 50,136 → 48,740 | 0.972× [0.925, 1.028] | 19,998 |
| Durata totale del carico | ms | 370,431 → 369,558 | 1.000× [0.997, 1.018] | 357,526 → 367,341 | 1.014× [1.007, 1.100] | 126,615 |
| Scritture completate | op/s | 86,39 → 86,59 | 1.000× [0.983, 1.003] | 89,50 → 87,11 | 0.986× [0.909, 0.993] | 252,73 |
| Scrittura completata · frequenza di servizio | op/s | 86,40 → 86,60 | 1.000× [0.983, 1.003] | 89,52 → 87,13 | 0.986× [0.909, 0.993] | 252,87 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 12 → 12,354 | 1.055× [0.979, 1.141] | 21,438 → 25,376 | 1.180× [1.016, 1.415] | 4,021 |
| Lettura completata · P95 | µs | 75,166 → 81,750 | 1.083× [0.544, 2.000] | 104,875 → 121,416 | 1.091× [1.037, 1.457] | 11,167 |
| Lettura completata · minimo dei campioni | µs | 1 → 1,042 | 1.081× [1.000, 1.088] | 1 → 1,291 | 1.240× [1.041, 1.333] | 3,667 |
| Lettura completata · massimo dei campioni | µs | 209,458 → 217,458 | 1.173× [0.773, 1.204] | 265,916 → 310,917 | 1.169× [0.977, 1.368] | 38,292 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,034 → 11,107 | 1.008× [0.931, 1.078] | 11,002 → 11,113 | 1.002× [0.969, 1.011] | 3,991 |
| Scrittura completata · P95 | ms | 12,056 → 12,997 | 1.000× [0.994, 1.080] | 12,894 → 12,982 | 1.007× [1.001, 1.082] | 4,172 |
| Scrittura completata · minimo dei campioni | ms | 9,042 → 9,944 | 1.000× [0.953, 1.105] | 9,060 → 9,883 | 1.092× [0.997, 1.097] | 3,029 |
| Scrittura completata · massimo dei campioni | ms | 13,016 → 13,008 | 0.933× [0.735, 1.002] | 12,926 → 13,005 | 1.006× [1.000, 1.571] | 8,592 |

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
| Spazio allocato dal filesystem | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 4,906 | 0.957× [0.957, 0.957] | 0,121 |
| File principale | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 4,906 | 0.957× [0.957, 0.957] | 0,121 |
| Picco RSS | MiB | 10 → 10,016 | 1.003× [1.002, 1.006] | 11,031 → 10,422 | 0.945× [0.934, 0.947] | 7 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,902 → 0,943 | 1.045× [1.045, 1.045] | 3,645 |
| Potenza media attribuita | W | 0,0220 → 0,0138 | 0.865× [0.444, 0.932] | 0,0212 → 0,0121 | 0.505× [0.414, 0.796] | 0,0126 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 438 → 433 | 0.998× [0.986, 1.012] | 434 → 435 | 1.002× [0.998, 1.028] | 141 |
| CPU di sistema | ms | 15,798 → 20,116 | 1.184× [0.979, 1.386] | 16,707 → 21,139 | 1.316× [1.064, 1.698] | 4,906 |
| CPU totale | ms | 24,969 → 31,799 | 1.169× [0.998, 1.407] | 26,188 → 33,459 | 1.331× [1.073, 1.676] | 5,749 |
| CPU utente | ms | 9,171 → 11,683 | 1.143× [1.032, 1.444] | 9,481 → 12,320 | 1.357× [1.088, 1.639] | 0,843 |
| Occupazione CPU del processo | % | 6,74 → 8,97 | 1.172× [0.999, 1.382] | 7,18 → 9,23 | 1.321× [1.058, 1.524] | 4,54 |
| RSS corrente a fine telemetria | MiB | 9,828 → 9,844 | 1.003× [1.002, 1.006] | 10,859 → 10,250 | 0.944× [0.933, 0.947] | 6,953 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,485 → 12,515 | 1.000× [0.983, 1.003] | 12,936 → 12,590 | 0.986× [0.909, 0.993] | 3,486 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 8,157 → 4,905 | 0.865× [0.452, 0.930] | 7,738 → 4,398 | 0.508× [0.456, 0.807] | 1,599 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 56 → 56 | 0.982× [0.946, 1.094] | 58 → 56 | 0.966× [0.836, 1.000] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10 → 10,016 | 1.003× [1.002, 1.006] | 11,031 → 10,422 | 0.945× [0.934, 0.947] | 7 |
| Intervallo wall della telemetria | ms | 370,431 → 369,558 | 1.000× [0.997, 1.018] | 357,526 → 367,341 | 1.014× [1.007, 1.100] | 126,615 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,247 |
| Operazioni completate (totale) | op/s | 356,91 → 355,00 | 1.014× [0.995, 1.038] | 362,12 → 347,40 | 0.967× [0.959, 0.989] | 1.036,43 |
| Operazioni completate, checkpoint finale incluso | op/s | 356,91 → 355,00 | 1.014× [0.995, 1.038] | 362,12 → 347,40 | 0.967× [0.959, 0.989] | 1.001,65 |
| Scritture completate, checkpoint finale incluso | op/s | 89,23 → 88,75 | 1.014× [0.995, 1.038] | 90,53 → 86,85 | 0.967× [0.959, 0.989] | 250,41 |
| Letture completate | op/s | 267,68 → 266,25 | 1.014× [0.995, 1.038] | 271,59 → 260,55 | 0.967× [0.959, 0.989] | 777,32 |
| Lettura completata · frequenza di servizio | op/s | 52.748,56 → 53.691,16 | 0.995× [0.983, 1.018] | 37.441,50 → 32.724,93 | 0.874× [0.733, 1.058] | 93.154,68 |
| Preparazione | ms | 29,244 → 28,243 | 0.963× [0.946, 1.103] | 51,200 → 50,092 | 0.988× [0.949, 0.998] | 19,227 |
| Durata totale del carico | ms | 358,632 → 360,565 | 0.986× [0.963, 1.005] | 353,473 → 368,452 | 1.034× [1.011, 1.042] | 123,501 |
| Scritture completate | op/s | 89,23 → 88,75 | 1.014× [0.995, 1.038] | 90,53 → 86,85 | 0.967× [0.959, 0.989] | 259,11 |
| Scrittura completata · frequenza di servizio | op/s | 89,25 → 88,77 | 1.014× [0.995, 1.038] | 90,55 → 86,87 | 0.967× [0.959, 0.990] | 259,31 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 13,750 → 13,354 | 0.989× [0.953, 1.016] | 22,104 → 25,542 | 1.145× [0.983, 1.220] | 7,042 |
| Lettura completata · P95 | µs | 85,667 → 90,375 | 1.001× [0.990, 1.082] | 122,542 → 148,417 | 1.211× [0.934, 1.322] | 32,667 |
| Lettura completata · minimo dei campioni | µs | 1,041 → 1,041 | 1.036× [0.920, 1.041] | 0,958 → 1,125 | 1.217× [0.833, 1.228] | 2,583 |
| Lettura completata · massimo dei campioni | µs | 238,958 → 249,833 | 1.000× [0.955, 1.127] | 294,541 → 340,125 | 1.182× [0.904, 1.353] | 48,125 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,052 → 11,054 | 1.000× [0.998, 1.002] | 11,073 → 11,664 | 1.028× [1.022, 1.053] | 3,970 |
| Scrittura completata · P95 | ms | 13,008 → 12,942 | 0.995× [0.866, 0.996] | 12,941 → 13,005 | 1.005× [1.000, 1.048] | 4,100 |
| Scrittura completata · minimo dei campioni | ms | 9,984 → 9,044 | 0.909× [0.906, 0.997] | 9,047 → 9,872 | 1.081× [1.014, 1.113] | 2,988 |
| Scrittura completata · massimo dei campioni | ms | 13,128 → 12,979 | 0.989× [0.766, 0.996] | 12,975 → 13,021 | 1.003× [0.935, 1.310] | 7,528 |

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
| Spazio allocato dal filesystem | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 4,906 | 0.957× [0.957, 0.957] | 0,121 |
| File principale | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 4,906 | 0.957× [0.957, 0.957] | 0,121 |
| Picco RSS | MiB | 10,156 → 10,188 | 1.003× [0.991, 1.006] | 11,469 → 10,828 | 0.944× [0.942, 0.944] | 7,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,902 → 0,943 | 1.045× [1.045, 1.045] | 3,645 |
| Potenza media attribuita | W | 0,0186 → 0,0150 | 1.038× [0.806, 1.929] | 0,0197 → 0,0155 | 0.786× [0.565, 1.106] | 0,0236 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 447 → 443 | 0.991× [0.991, 1.000] | 452 → 447 | 0.996× [0.989, 1.004] | 197 |
| CPU di sistema | ms | 19,685 → 20,892 | 0.995× [0.596, 1.061] | 20,364 → 21,366 | 1.049× [0.968, 1.231] | 4,733 |
| CPU totale | ms | 31,285 → 33,456 | 0.988× [0.633, 1.069] | 32,800 → 35,028 | 1.068× [0.954, 1.236] | 5,833 |
| CPU utente | ms | 11,600 → 12,542 | 0.977× [0.699, 1.083] | 12,436 → 13,508 | 1.099× [0.932, 1.244] | 1,100 |
| Occupazione CPU del processo | % | 8,72 → 9,28 | 1.001× [0.657, 1.064] | 9,31 → 9,54 | 1.033× [0.944, 1.186] | 4,72 |
| RSS corrente a fine telemetria | MiB | 9,953 → 9,984 | 1.003× [0.983, 1.006] | 11,266 → 10,625 | 0.943× [0.941, 0.943] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,896 → 12,827 | 1.014× [0.995, 1.038] | 13,084 → 12,553 | 0.967× [0.959, 0.989] | 3,574 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 6,676 → 5,412 | 1.024× [0.811, 1.858] | 6,944 → 5,641 | 0.812× [0.589, 1.118] | 2,912 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 76 → 77 | 1.027× [0.882, 1.052] | 96 → 93 | 0.927× [0.922, 0.979] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,156 → 10,188 | 1.003× [0.991, 1.006] | 11,469 → 10,828 | 0.944× [0.942, 0.944] | 7,250 |
| Intervallo wall della telemetria | ms | 358,632 → 360,565 | 0.986× [0.963, 1.005] | 353,473 → 368,452 | 1.034× [1.011, 1.042] | 123,501 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,422 |
| Operazioni completate (totale) | op/s | 698,49 → 706,05 | 0.983× [0.958, 1.085] | 686,98 → 680,40 | 0.998× [0.985, 1.022] | 2.036,91 |
| Operazioni completate, checkpoint finale incluso | op/s | 698,49 → 706,05 | 0.983× [0.958, 1.085] | 686,98 → 680,40 | 0.998× [0.985, 1.022] | 1.968,83 |
| Scritture completate, checkpoint finale incluso | op/s | 87,31 → 88,26 | 0.983× [0.958, 1.085] | 85,87 → 85,05 | 0.998× [0.985, 1.022] | 246,10 |
| Letture completate | op/s | 611,18 → 617,79 | 0.983× [0.958, 1.085] | 601,10 → 595,35 | 0.998× [0.985, 1.022] | 1.782,30 |
| Lettura completata · frequenza di servizio | op/s | 28.594,27 → 28.159,87 | 0.954× [0.941, 1.038] | 23.801,40 → 23.331,60 | 0.988× [0.695, 1.023] | 42.068,74 |
| Preparazione | ms | 27,282 → 30,026 | 1.080× [1.030, 1.163] | 46,259 → 50,291 | 1.087× [0.987, 1.221] | 20,060 |
| Durata totale del carico | ms | 366,504 → 362,583 | 1.017× [0.922, 1.044] | 372,647 → 376,251 | 1.002× [0.978, 1.015] | 125,680 |
| Scritture completate | op/s | 87,31 → 88,26 | 0.983× [0.958, 1.085] | 85,87 → 85,05 | 0.998× [0.985, 1.022] | 254,61 |
| Scrittura completata · frequenza di servizio | op/s | 87,35 → 88,29 | 0.983× [0.958, 1.084] | 85,91 → 85,08 | 0.998× [0.985, 1.022] | 254,86 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 20,542 → 21,125 | 1.020× [0.958, 1.089] | 25,312 → 29,021 | 1.139× [1.037, 1.303] | 13,708 |
| Lettura completata · P95 | µs | 122,958 → 103,959 | 1.072× [0.743, 1.173] | 177,375 → 233,416 | 1.286× [1.179, 1.791] | 73,583 |
| Lettura completata · P99 | µs | 342,292 → 376,042 | 1.109× [1.038, 1.180] | 467,875 → 458,958 | 0.828× [0.769, 1.562] | 122,833 |
| Lettura completata · minimo dei campioni | µs | 1,208 → 1,333 | 1.138× [0.938, 1.142] | 1,084 → 1,375 | 1.375× [0.960, 1.587] | 2,584 |
| Lettura completata · massimo dei campioni | µs | 375,291 → 514,084 | 1.150× [1.029, 1.370] | 474,959 → 478,417 | 0.821× [0.789, 1.537] | 156,625 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,742 → 11,053 | 0.979× [0.922, 1.023] | 11,925 → 11,927 | 0.999× [0.993, 1.001] | 3,987 |
| Scrittura completata · P95 | ms | 12,072 → 12,983 | 1.077× [0.920, 1.079] | 13,002 → 12,995 | 0.999× [0.987, 1.001] | 4,042 |
| Scrittura completata · minimo dei campioni | ms | 9,906 → 9,955 | 1.006× [0.918, 1.093] | 9,990 → 9,175 | 0.996× [0.918, 1.005] | 3,003 |
| Scrittura completata · massimo dei campioni | ms | 12,929 → 13,007 | 1.006× [0.714, 1.029] | 13,011 → 13,029 | 1.003× [0.999, 1.496] | 7,605 |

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
| Spazio allocato dal filesystem | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 4,906 | 0.957× [0.957, 0.957] | 0,121 |
| File principale | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 4,906 | 0.957× [0.957, 0.957] | 0,121 |
| Picco RSS | MiB | 10,750 → 10,812 | 1.006× [1.006, 1.006] | 12,766 → 11,922 | 0.939× [0.934, 0.949] | 7,781 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,902 → 0,943 | 1.045× [1.045, 1.045] | 3,645 |
| Potenza media attribuita | W | 0,0209 → 0,0186 | 0.890× [0.784, 1.914] | 0,0293 → 0,0207 | 0.707× [0.622, 1.224] | 0,0320 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 576 → 566 | 1.002× [0.957, 1.004] | 551 → 537 | 0.975× [0.956, 1.005] | 329 |
| CPU di sistema | ms | 23,638 → 23,978 | 0.891× [0.751, 1.055] | 21,251 → 25,308 | 1.127× [0.987, 1.303] | 7,868 |
| CPU totale | ms | 38,333 → 39,314 | 0.936× [0.760, 1.070] | 35,860 → 40,666 | 1.134× [0.962, 1.316] | 10,347 |
| CPU utente | ms | 14,695 → 15,336 | 1.018× [0.775, 1.094] | 14,609 → 16,722 | 1.145× [0.921, 1.336] | 2,426 |
| Occupazione CPU del processo | % | 10,03 → 10,28 | 0.921× [0.825, 1.025] | 9,55 → 11,06 | 1.132× [0.983, 1.296] | 8,42 |
| RSS corrente a fine telemetria | MiB | 10,141 → 10,281 | 1.009× [1.008, 1.014] | 12,156 → 11,328 | 0.932× [0.928, 0.945] | 7,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,619 → 12,756 | 0.983× [0.958, 1.085] | 12,411 → 12,292 | 0.998× [0.985, 1.022] | 3,512 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,459 → 6,755 | 0.906× [0.818, 1.765] | 10,995 → 7,789 | 0.708× [0.631, 1.197] | 4,026 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 114 → 120 | 1.053× [1.027, 1.059] | 176 → 163 | 0.932× [0.920, 0.964] | 23 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,750 → 10,812 | 1.006× [1.006, 1.006] | 12,766 → 11,922 | 0.939× [0.934, 0.949] | 7,781 |
| Intervallo wall della telemetria | ms | 366,504 → 362,583 | 1.017× [0.922, 1.044] | 372,647 → 376,251 | 1.002× [0.978, 1.015] | 125,680 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,968 |
| Operazioni completate (totale) | op/s | 168,00 → 172,08 | 1.035× [0.993, 1.050] | 168,00 → 168,25 | 0.990× [0.970, 1.009] | 539,50 |
| Operazioni completate, checkpoint finale incluso | op/s | 168,00 → 172,08 | 1.035× [0.993, 1.050] | 168,00 → 168,25 | 0.990× [0.970, 1.009] | 533,77 |
| Scritture completate, checkpoint finale incluso | op/s | 84,00 → 86,04 | 1.035× [0.993, 1.050] | 84,00 → 84,12 | 0.990× [0.970, 1.009] | 266,88 |
| Letture completate | op/s | 84,00 → 86,04 | 1.035× [0.993, 1.050] | 84,00 → 84,12 | 0.990× [0.970, 1.009] | 269,75 |
| Lettura completata · frequenza di servizio | op/s | 95.519,47 → 95.930,59 | 1.007× [0.933, 1.039] | 56.684,17 → 58.287,90 | 0.987× [0.863, 1.203] | 202.998,99 |
| Preparazione | ms | 22,516 → 23,712 | 1.087× [0.998, 1.091] | 38,051 → 38,272 | 1.010× [1.006, 1.062] | 15,005 |
| Durata totale del carico | s | 1,524 → 1,488 | 0.966× [0.952, 1.007] | 1,524 → 1,522 | 1.010× [0.991, 1.030] | 0,475 |
| Scritture completate | op/s | 84,00 → 86,04 | 1.035× [0.993, 1.050] | 84,00 → 84,12 | 0.990× [0.970, 1.009] | 269,75 |
| Scrittura completata · frequenza di servizio | op/s | 84,01 → 86,04 | 1.035× [0.993, 1.050] | 84,01 → 84,13 | 0.990× [0.970, 1.009] | 269,82 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 12,230 → 13,292 | 0.995× [0.981, 1.094] | 21,625 → 20,813 | 0.922× [0.766, 1.049] | 4,292 |
| Lettura completata · P95 | µs | 18,833 → 15,750 | 0.836× [0.816, 1.005] | 26,500 → 34,542 | 1.082× [0.961, 1.615] | 7,125 |
| Lettura completata · P99 | µs | 74,791 → 94,834 | 1.251× [1.057, 2.797] | 143,459 → 119,250 | 0.813× [0.805, 0.836] | 12,417 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 1,042 | 0.857× [0.807, 1.000] | 1,291 → 1,333 | 1.097× [1.001, 1.454] | 4,042 |
| Lettura completata · massimo dei campioni | µs | 244,291 → 256,416 | 1.018× [1.010, 1.236] | 366,875 → 326,625 | 0.890× [0.747, 1.114] | 39,958 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 11,948 → 11,936 | 0.992× [0.929, 1.004] | 11,976 → 11,981 | 1.003× [0.999, 1.011] | 3,922 |
| Scrittura completata · P95 | ms | 12,998 → 12,998 | 1.000× [0.994, 1.002] | 13,007 → 12,987 | 1.001× [0.997, 1.001] | 4,029 |
| Scrittura completata · P99 | ms | 13,092 → 13,964 | 0.992× [0.696, 1.138] | 13,021 → 13,916 | 1.003× [1.001, 1.069] | 4,960 |
| Scrittura completata · minimo dei campioni | ms | 9,943 → 9,884 | 0.976× [0.915, 1.102] | 9,967 → 9,963 | 0.995× [0.991, 1.109] | 2,929 |
| Scrittura completata · massimo dei campioni | ms | 19,971 → 18,902 | 0.953× [0.560, 0.961] | 13,040 → 18,908 | 1.384× [1.179, 1.516] | 8,582 |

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
| Spazio allocato dal filesystem | MiB | 13,047 → 12,516 | 0.946× [0.945, 0.993] | 13,125 → 13,078 | 0.989× [0.982, 1.038] | 0,020 |
| File principale | MiB | 12,266 → 12,266 | 1.000× [1.000, 1.000] | 12,531 → 12,484 | 0.996× [0.996, 0.996] | 0,020 |
| Picco RSS | MiB | 8,734 → 8,812 | 1.005× [1.002, 1.009] | 9,250 → 9,141 | 0.995× [0.983, 0.998] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,508 → 1,508 | 1.000× [1.000, 1.000] | 1,476 → 1,482 | 1.004× [1.004, 1.004] | 89,800 |
| Potenza media attribuita | W | 0,0094 → 0,0133 | 1.437× [0.694, 1.531] | 0,0102 → 0,0109 | 1.075× [0.887, 1.280] | 0,0094 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.766 → 1.746 | 0.989× [0.983, 0.989] | 1.742 → 1.737 | 0.995× [0.993, 1.023] | 560 |
| CPU di sistema | ms | 87,517 → 82,317 | 0.941× [0.887, 1.540] | 86,811 → 82,353 | 0.968× [0.937, 1.334] | 29,676 |
| CPU totale | ms | 137,242 → 128,678 | 0.938× [0.896, 1.403] | 137,455 → 130,209 | 0.968× [0.938, 1.268] | 33,585 |
| CPU utente | ms | 49,725 → 46,361 | 0.932× [0.911, 1.163] | 50,586 → 47,856 | 0.969× [0.939, 1.136] | 3,909 |
| Occupazione CPU del processo | % | 8,78 → 8,65 | 0.985× [0.927, 1.393] | 9,31 → 8,62 | 0.977× [0.910, 1.255] | 7,06 |
| RSS corrente a fine telemetria | MiB | 8,562 → 8,641 | 1.005× [1.002, 1.009] | 9,078 → 8,969 | 0.995× [0.983, 0.998] | 6,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 12,141 → 12,435 | 1.035× [0.993, 1.050] | 12,141 → 12,158 | 0.990× [0.970, 1.009] | 3,696 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,506 → 19,840 | 1.368× [0.699, 1.479] | 15,487 → 16,786 | 1.066× [0.897, 1.319] | 4,458 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 60 → 64 | 1.067× [1.066, 1.067] | 65 → 63 | 0.969× [0.828, 1.000] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,734 → 8,812 | 1.005× [1.002, 1.009] | 9,250 → 9,141 | 0.995× [0.983, 0.998] | 6,859 |
| Intervallo wall della telemetria | s | 1,524 → 1,488 | 0.966× [0.952, 1.007] | 1,524 → 1,522 | 1.010× [0.991, 1.030] | 0,475 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 12,673 → 11,822 | 0.930× [0.847, 1.035] | 11,721 → 12,694 | 1.010× [1.002, 1.083] | 7,522 |
| Commit | ms | 12,673 → 11,822 | 0.930× [0.847, 1.035] | 11,721 → 12,694 | 1.010× [1.002, 1.083] | 4,379 |
| Caricamento con tutte le fasi previste | ms | 14,160 → 13,204 | 0.933× [0.863, 0.995] | 26,207 → 25,106 | 0.963× [0.927, 1.037] | 8,035 |
| Righe, tutte le fasi previste | righe/s | 70.623,8 → 75.733,9 | 1.072× [1.005, 1.158] | 38.157,7 → 39.830,7 | 1.039× [0.964, 1.079] | 124.448,4 |
| Consolidamento | ms | — | — | 13,904 → 12,124 | 0.928× [0.788, 1.098] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 422.511,41 → 361.454,49 | 0.937× [0.852, 1.595] | 369.248,95 → 346.812,79 | 0.942× [0.834, 0.960] | 266.084,83 |
| Caricamento durevole | ms | 14,160 → 13,204 | 0.933× [0.863, 0.995] | 13,093 → 14,076 | 1.003× [0.993, 1.075] | 8,035 |
| Righe durevoli | righe/s | 70.623,8 → 75.733,9 | 1.072× [1.005, 1.158] | 76.377,7 → 71.042,5 | 0.997× [0.930, 1.007] | 124.448,4 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 45.130,02 → 44.149,72 | 1.119× [0.900, 1.539] | 45.454,55 → 39.854,29 | 0.878× [0.796, 0.989] | 56.129,32 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 377.386,97 → 294.117,65 | 0.813× [0.774, 1.761] | 336.111,86 → 295.560,68 | 0.860× [0.844, 1.120] | 28.929,83 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 179.642,87 → 183.479,51 | 1.108× [0.927, 1.438] | 178.037,32 → 150.195,25 | 0.797× [0.593, 1.041] | 7.610,35 |
| Caricamento SQL | ms | 1,454 → 1,405 | 0.951× [0.853, 1.013] | 1,372 → 1,382 | 1.008× [0.868, 1.012] | 0,502 |
| Righe caricate | righe/s | 687.876,2 → 711.827,9 | 1.051× [0.987, 1.173] | 729.039,9 → 723.349,3 | 0.992× [0.989, 1.152] | 1.993.187,3 |
| Apertura e DDL | ms | 21,497 → 20,756 | 1.017× [0.962, 1.059] | 21,829 → 21,688 | 0.994× [0.984, 0.999] | 9,115 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 392.126,11 → 449.438,20 | 1.146× [1.004, 1.648] | 463.306,15 → 361.480,62 | 0.714× [0.687, 1.068] | 226.428,77 |
| Riapertura | µs | 225,500 → 224,208 | 0.979× [0.605, 1.028] | 254,416 → 258,708 | 1.008× [0.792, 1.176] | 654,083 |
| Transazione con rollback | µs | 37,750 → 34,125 | 0.875× [0.426, 0.915] | 42,416 → 40 | 0.919× [0.892, 1.103] | 13,042 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 92.237,31 → 90.361,99 | 0.980× [0.948, 1.728] | 77.620,47 → 81.744,76 | 0.951× [0.905, 1.162] | 33.566,51 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 68,209 → 73,625 | 1.001× [0.716, 1.079] | 73,959 → 79,125 | 0.973× [0.786, 1.421] | 14 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,083 → 1,125 | 1.000× [0.557, 1.039] | 1,167 → 1,209 | 1.034× [1.000, 1.075] | 3,458 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 → 0,959 | 1.048× [0.578, 1.096] | 1,041 → 1,083 | 1.040× [0.999, 1.132] | 3,166 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 7,708 → 9,375 | 1.092× [0.665, 1.257] | 8,792 → 9,625 | 1.065× [1.052, 1.252] | 5 |
| Equi-JOIN · prima chiamata | µs | 79,334 → 67,917 | 0.799× [0.445, 0.929] | 80,708 → 79,833 | 0.939× [0.914, 1.269] | 37 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 18,333 → 17,917 | 0.836× [0.700, 1.156] | 16,417 → 20,250 | 1.233× [0.899, 1.606] | 16,459 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,833 → 15,250 | 0.982× [0.743, 1.116] | 15,291 → 16,500 | 1.117× [1.013, 1.194] | 15,041 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 38,625 → 33,417 | 0.865× [0.505, 0.967] | 41,917 → 41,583 | 0.998× [0.898, 1.012] | 21,125 |
| SUM filtrata · prima chiamata | µs | 148,917 → 108,583 | 0.713× [0.701, 0.729] | 144,375 → 145,459 | 1.008× [0.887, 1.286] | 44,292 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,792 | 1.023× [0.571, 1.049] | 1,917 → 2,041 | 1.021× [0.943, 1.166] | 34,250 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,625 → 1,667 | 0.973× [0.575, 1.026] | 1,750 → 1,875 | 1.070× [1.000, 1.154] | 33,833 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,333 → 9,375 | 1.480× [0.566, 1.605] | 7,292 → 8,792 | 1.192× [1.111, 1.337] | 36,125 |
| GROUP BY COUNT · prima chiamata | µs | 206,792 → 205,084 | 0.949× [0.596, 0.994] | 249,041 → 259,208 | 1.049× [0.975, 1.148] | 152,333 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 3,208 → 4,083 | 1.133× [0.651, 1.273] | 4,083 → 4,583 | 1.325× [0.908, 1.714] | 128,709 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 2,833 → 3,042 | 1.059× [0.586, 1.074] | 3,292 → 3,625 | 1.115× [1.037, 1.126] | 127,250 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 15 → 10,917 | 0.753× [0.728, 0.855] | 12,041 → 12,125 | 0.986× [0.973, 1.585] | 136,375 |
| Ricerca puntuale · prima chiamata | µs | 42,041 → 42,709 | 1.016× [0.981, 1.083] | 75,916 → 77,834 | 1.079× [1.001, 1.178] | 8,375 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,417 → 1,333 | 0.941× [0.627, 1.034] | 1,417 → 1,500 | 1.129× [1.000, 1.265] | 4,166 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,250 → 1,166 | 0.900× [0.595, 1.000] | 1,250 → 1,375 | 1.185× [1.032, 1.267] | 4 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 7,042 → 5,833 | 0.828× [0.619, 0.964] | 5,167 → 6,333 | 1.226× [0.898, 1.643] | 5,334 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 68,833 → 71 | 0.975× [0.550, 1.047] | 103,666 → 113,084 | 1.091× [1.031, 1.189] | 37,041 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 9,125 → 9,250 | 0.995× [0.560, 1.057] | 9,042 → 10,041 | 1.121× [0.745, 1.410] | 29,709 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,375 → 8,917 | 1.010× [0.580, 1.103] | 8,625 → 9,792 | 1.116× [1.059, 1.287] | 26,875 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 16,041 → 17,375 | 1.083× [0.556, 1.100] | 19,500 → 18,292 | 0.863× [0.744, 1.039] | 33,167 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 592 → 544 | 0.919× [0.919, 0.919] | 20 |
| Picco RSS, commit | MiB | 7,891 → 7,922 | 1.004× [1.002, 1.004] | 7,891 → 7,922 | 1.004× [1.004, 1.010] | 6,609 |
| Picco RSS, consolidamento | MiB | — | — | 8,203 → 8,141 | 0.990× [0.952, 0.996] | — |
| Picco RSS, caricamento sql | MiB | 7,328 → 7,375 | 1.006× [1.004, 1.006] | 7,344 → 7,391 | 1.009× [1.004, 1.011] | 6,609 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 592 → 544 | 0.919× [0.919, 0.919] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 606,21 → 557,06 | 0.919× [0.919, 0.919] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,469 → 6,547 | 1.012× [1.007, 1.015] | 6,453 → 6,547 | 1.015× [1.015, 1.019] | 6,516 |
| Picco RSS | MiB | 8,797 → 8,812 | 1.002× [1.000, 1.014] | 9,125 → 9,016 | 0.988× [0.952, 0.991] | 6,891 |
| Picco RSS, riapertura | MiB | 8,781 → 8,812 | 1.002× [1.000, 1.014] | 9,094 → 9 | 0.990× [0.954, 0.993] | 6,891 |
| Picco RSS, transazione con rollback | MiB | 8,766 → 8,797 | 1.002× [0.998, 1.013] | 9,078 → 8,984 | 0.988× [0.954, 0.993] | 6,859 |
| RSS corrente | MiB | 8,797 → 8,812 | 1.002× [1.000, 1.014] | 9,125 → 9,016 | 0.988× [0.952, 0.991] | 6,891 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,475 → 1,475 | 1.000× [1.000, 1.000] | 1,500 → 1,500 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 20,139 → 20,139 | 1.000× [1.000, 1.000] | 37,888 → 34,816 | 0.919× [0.919, 0.919] | 6,144 |
| Potenza media attribuita | W | 0,2548 → 0,2686 | 1.097× [1.008, 1.100] | 0,2261 → 0,2255 | 0.997× [0.970, 1.423] | 0,5145 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 33 → 33 | 1.000× [0.943, 1.030] | 50 → 49 | 1.000× [0.961, 1.000] | 22 |
| CPU totale per riga logica del carico | ns/riga | 5.419 → 5.211 | 0.962× [0.821, 0.992] | 7.467 → 6.998 | 0.924× [0.782, 0.973] | 4.592 |
| CPU di sistema | ms | 3,540 → 3,386 | 0.956× [0.859, 0.996] | 4,751 → 4,443 | 0.920× [0.736, 0.938] | 2,303 |
| CPU totale | ms | 5,419 → 5,211 | 0.962× [0.821, 0.992] | 7,467 → 6,998 | 0.924× [0.782, 0.973] | 4,592 |
| CPU utente | ms | 1,879 → 1,827 | 0.972× [0.725, 0.984] | 2,716 → 2,555 | 0.930× [0.877, 1.040] | 2,292 |
| Occupazione CPU del processo | % | 15,11 → 15,31 | 0.981× [0.830, 1.073] | 15,66 → 14,86 | 0.949× [0.770, 1.011] | 23,53 |
| RSS corrente a fine telemetria | MiB | 8,797 → 8,812 | 1.002× [1.000, 1.014] | 9,125 → 9,016 | 0.988× [0.952, 0.991] | 6,875 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 472 → 472 | 1.000× [1.000, 1.000] | 888 → 816 | 0.919× [0.919, 0.919] | 144 |
| Velocità di scrittura attribuita | MiB/s | 12,524 → 13,102 | 1.020× [1.011, 1.082] | 17,346 → 16,473 | 0.945× [0.904, 0.954] | 7,207 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,379 → 9,450 | 1.017× [0.989, 1.084] | 11,362 → 10,857 | 0.960× [0.943, 1.446] | 10,042 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.378,78 → 9.449,86 | 1.017× [0.989, 1.084] | 11.362,10 → 10.857,17 | 0.960× [0.943, 1.446] | 10.041,98 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 220 → 220 | 1.000× [0.995, 1.032] | 241 → 233 | 0.967× [0.885, 0.975] | 103 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,797 → 8,812 | 1.002× [1.000, 1.014] | 9,125 → 9,016 | 0.988× [0.952, 0.991] | 6,891 |
| Intervallo wall della telemetria | ms | 36,804 → 35,180 | 0.981× [0.924, 0.989] | 49,993 → 48,374 | 0.973× [0.963, 1.016] | 19,513 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 15,862 → 14,823 | 0.996× [0.929, 1.003] | 14,962 → 16,797 | 1.123× [1.120, 1.127] | 9,217 |
| Commit | ms | 15,862 → 14,823 | 0.996× [0.929, 1.003] | 14,962 → 16,797 | 1.123× [1.120, 1.127] | 4,147 |
| Caricamento con tutte le fasi previste | ms | 19,378 → 18,386 | 0.995× [0.949, 1.001] | 39,308 → 37,409 | 0.976× [0.952, 0.996] | 13,949 |
| Righe, tutte le fasi previste | righe/s | 516.060,2 → 543.882,2 | 1.005× [0.999, 1.054] | 254.404,1 → 267.317,1 | 1.024× [1.004, 1.051] | 716.914,4 |
| Consolidamento | ms | — | — | 19,981 → 17,108 | 0.856× [0.818, 0.894] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 416.701,39 → 389.620,51 | 0.929× [0.899, 0.935] | 415.213,42 → 415.247,90 | 0.986× [0.986, 1.011] | 217.779,52 |
| Caricamento durevole | ms | 19,378 → 18,386 | 0.995× [0.949, 1.001] | 18,378 → 20,286 | 1.104× [1.100, 1.107] | 13,949 |
| Righe durevoli | righe/s | 516.060,2 → 543.882,2 | 1.005× [0.999, 1.054] | 544.138,7 → 492.941,7 | 0.906× [0.903, 0.909] | 716.914,4 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.505,05 → 48.116,25 | 0.953× [0.875, 1.052] | 53.859,00 → 47.599,55 | 0.902× [0.880, 0.935] | 50.399,16 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 326.094,05 → 377.386,97 | 1.076× [0.909, 1.384] | 323.436,19 → 347.826,09 | 1.067× [1.028, 1.201] | 3.357,30 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 162.374,57 → 195.114,34 | 1.253× [0.908, 1.406] | 236.216,75 → 216.225,57 | 0.906× [0.744, 1.207] | 777,56 |
| Caricamento SQL | ms | 3,526 → 3,501 | 0.992× [0.987, 1.037] | 3,416 → 3,481 | 1.022× [1.008, 1.024] | 4,732 |
| Righe caricate | righe/s | 2.836.007,3 → 2.856.701,3 | 1.008× [0.965, 1.013] | 2.927.329,3 → 2.872.497,6 | 0.979× [0.977, 0.992] | 2.113.271,3 |
| Apertura e DDL | ms | 20,704 → 19,739 | 0.953× [0.863, 1.065] | 20,681 → 20,258 | 0.957× [0.949, 0.986] | 9,295 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 489.907,90 → 510.673,07 | 1.043× [1.004, 1.051] | 502.058,44 → 466.897,00 | 0.926× [0.869, 1.339] | 225.550,34 |
| Riapertura | µs | 215,166 → 222,291 | 1.024× [0.909, 1.237] | 233,500 → 212,583 | 0.905× [0.902, 1.026] | 679,375 |
| Transazione con rollback | µs | 38,500 → 34,958 | 0.908× [0.834, 1.041] | 36,500 → 33,083 | 0.926× [0.850, 0.957] | 29,459 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 85.107,83 → 91.046,49 | 1.146× [0.889, 1.198] | 94.636,03 → 96.616,49 | 1.058× [0.953, 1.094] | 34.275,92 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 68,792 → 72,875 | 1.059× [0.970, 1.164] | 61,334 → 68,875 | 1.114× [0.998, 1.146] | 16,292 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,041 → 1,167 | 1.042× [1.001, 1.321] | 1 → 1 | 1.000× [0.959, 1.043] | 4,333 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,916 → 0,916 | 1.000× [0.999, 1.047] | 0,875 → 0,875 | 1.000× [0.954, 1.047] | 4,041 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 7,458 → 8,291 | 1.101× [0.957, 1.112] | 7,791 → 7,916 | 1.044× [0.948, 1.048] | 5,750 |
| Equi-JOIN · prima chiamata | µs | 74,625 → 68,500 | 0.916× [0.878, 0.994] | 69,333 → 69,166 | 0.970× [0.876, 1.002] | 34,834 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 15,042 → 19,625 | 1.180× [1.019, 1.366] | 16 → 17,459 | 1.091× [0.895, 1.299] | 20,042 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,417 → 13,708 | 1.006× [0.991, 1.035] | 13,959 → 13,625 | 0.982× [0.942, 1.022] | 15,125 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 36,167 → 33,708 | 0.932× [0.802, 1.160] | 30,917 → 34,417 | 1.113× [0.983, 1.284] | 24,333 |
| SUM filtrata · prima chiamata | ms | 1,163 → 0,695 | 0.602× [0.596, 0.616] | 0,752 → 0,819 | 1.089× [1.062, 1.090] | 0,312 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,625 | 0.929× [0.887, 1.000] | 1,584 → 1,791 | 1.105× [0.999, 1.131] | 297,709 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,583 → 1,542 | 1.000× [0.900, 1.027] | 1,459 → 1,541 | 1.028× [0.925, 1.057] | 295,125 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,209 → 6,666 | 0.935× [0.615, 1.208] | 8,833 → 7 | 0.826× [0.675, 1.020] | 299,709 |
| GROUP BY COUNT · prima chiamata | ms | 1,639 → 1,597 | 0.989× [0.953, 0.997] | 1,713 → 1,707 | 0.996× [0.979, 1.028] | 1,362 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,005 → 0,004 | 0.709× [0.685, 0.846] | 0,003 → 0,003 | 1.000× [0.780, 1.444] | 1,285 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.933× [0.834, 0.972] | 0,003 → 0,003 | 0.985× [0.970, 1.121] | 1,280 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,011 → 0,013 | 0.874× [0.691, 1.427] | 0,009 → 0,011 | 1.230× [0.807, 1.344] | 1,295 |
| Ricerca puntuale · prima chiamata | µs | 41,875 → 44,292 | 1.058× [0.948, 1.083] | 68,042 → 70,125 | 1.036× [1.021, 1.047] | 8,917 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,333 → 1,333 | 0.999× [0.969, 1.001] | 1,334 → 1,333 | 0.875× [0.842, 1.066] | 4,209 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,166 → 1,166 | 1.000× [0.900, 1.001] | 1,125 → 1,083 | 0.925× [0.812, 1.191] | 3,917 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,875 → 4,625 | 0.949× [0.917, 0.983] | 4,916 → 4,541 | 0.924× [0.886, 1.255] | 5,416 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 68,875 → 70,417 | 1.028× [0.955, 1.084] | 94,916 → 96,125 | 1.068× [0.985, 1.083] | 36,542 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 9,208 → 11,375 | 0.982× [0.922, 1.383] | 9,167 → 8,667 | 0.953× [0.932, 0.968] | 29,083 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,625 → 8,292 | 0.934× [0.932, 1.069] | 8,167 → 8,250 | 1.010× [1.005, 1.041] | 26,084 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 18,334 → 16,125 | 0.848× [0.780, 0.880] | 17,375 → 14,542 | 0.819× [0.784, 1.271] | 33,083 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 2,172 → 1,953 | 0.899× [0.899, 0.899] | 0,121 |
| Picco RSS, commit | MiB | 9,156 → 9,203 | 1.003× [1.002, 1.005] | 9,156 → 9,188 | 1.003× [1.003, 1.009] | 6,766 |
| Picco RSS, consolidamento | MiB | — | — | 10,125 → 9,453 | 0.932× [0.928, 0.937] | — |
| Picco RSS, caricamento sql | MiB | 7,391 → 7,469 | 1.006× [1.004, 1.013] | 7,391 → 7,453 | 1.008× [1.004, 1.015] | 6,766 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 2,172 → 1,953 | 0.899× [0.899, 0.899] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 227,74 → 204,80 | 0.899× [0.899, 0.899] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,453 → 6,547 | 1.015× [1.012, 1.015] | 6,469 → 6,547 | 1.010× [1.010, 1.015] | 6,531 |
| Picco RSS | MiB | 10,016 → 10,078 | 1.005× [1.000, 1.008] | 11,016 → 10,297 | 0.935× [0.935, 0.942] | 7,359 |
| Picco RSS, riapertura | MiB | 10,016 → 10,062 | 1.005× [1.000, 1.006] | 11 → 10,297 | 0.936× [0.936, 0.942] | 7,281 |
| Picco RSS, transazione con rollback | MiB | 10 → 10,047 | 1.005× [1.000, 1.005] | 10,984 → 10,281 | 0.936× [0.934, 0.941] | 7,266 |
| RSS corrente | MiB | 10,016 → 10,078 | 1.005× [1.000, 1.008] | 11,016 → 10,297 | 0.935× [0.935, 0.942] | 7,359 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,421 → 2,421 | 1.000× [1.000, 1.000] | 2,437 → 2,484 | 1.019× [1.019, 1.019] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,411 → 10,411 | 1.000× [1.000, 1.000] | 23,125 → 21,197 | 0.917× [0.917, 0.917] | 1,502 |
| Potenza media attribuita | W | 0,3675 → 0,3779 | 1.028× [0.994, 1.128] | 0,4035 → 0,3746 | 0.916× [0.904, 0.946] | 0,8396 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 35 → 35 | 0.972× [0.971, 1.029] | 55 → 53 | 0.964× [0.929, 0.981] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.272,70 → 1.237,40 | 0.963× [0.958, 0.990] | 1.984,50 → 1.799,90 | 0.909× [0.900, 0.919] | 1.789 |
| CPU di sistema | ms | 5,052 → 5,080 | 1.009× [0.982, 1.015] | 7,912 → 7,119 | 0.914× [0.900, 0.950] | 2,831 |
| CPU totale | ms | 12,727 → 12,374 | 0.963× [0.958, 0.990] | 19,845 → 17,999 | 0.909× [0.900, 0.919] | 17,890 |
| CPU utente | ms | 7,675 → 7,306 | 0.942× [0.933, 0.974] | 11,933 → 10,800 | 0.901× [0.899, 0.905] | 15,074 |
| Occupazione CPU del processo | % | 29,54 → 29,45 | 0.997× [0.943, 1.099] | 31,38 → 29,13 | 0.925× [0.925, 0.953] | 52,87 |
| RSS corrente a fine telemetria | MiB | 10,016 → 10,078 | 1.005× [1.000, 1.008] | 11,016 → 10,297 | 0.935× [0.935, 0.942] | 7,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,383 → 2,383 | 1.000× [1.000, 1.000] | 5,293 → 4,852 | 0.917× [0.917, 0.917] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 55,393 → 57,359 | 1.036× [0.984, 1.111] | 83,315 → 79,073 | 0.942× [0.922, 0.961] | 10,159 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,750 → 15,814 | 1.010× [0.993, 1.016] | 25,482 → 22,840 | 0.899× [0.891, 0.902] | 28,435 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.575,05 → 1.581,39 | 1.010× [0.993, 1.016] | 2.548,24 → 2.284,02 | 0.899× [0.891, 0.902] | 2.843,47 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 298 → 301 | 1.007× [0.997, 1.013] | 362 → 315 | 0.870× [0.869, 0.885] | 133 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 10,016 → 10,078 | 1.005× [1.000, 1.008] | 11,016 → 10,297 | 0.935× [0.935, 0.942] | 7,359 |
| Intervallo wall della telemetria | ms | 43,017 → 41,542 | 0.966× [0.900, 1.016] | 63,530 → 61,355 | 0.973× [0.954, 0.994] | 33,837 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 19,056 → 18,142 | 0.944× [0.913, 1.282] | 16,261 → 18,824 | 1.188× [0.850, 1.329] | 10,966 |
| Commit | ms | 19,056 → 18,142 | 0.944× [0.913, 1.282] | 16,261 → 18,824 | 1.188× [0.850, 1.329] | 5,856 |
| Caricamento con tutte le fasi previste | ms | 49,880 → 48,937 | 0.981× [0.980, 1.090] | 72,692 → 71,767 | 0.987× [0.858, 1.001] | 41,137 |
| Righe, tutte le fasi previste | righe/s | 200.480,6 → 204.345,9 | 1.019× [0.918, 1.020] | 137.567,1 → 139.339,9 | 1.013× [0.999, 1.166] | 243.091,4 |
| Consolidamento | ms | — | — | 26,993 → 21,911 | 0.814× [0.702, 0.847] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 594.035,88 → 550.297,16 | 1.027× [0.841, 1.063] | 565.995,02 → 519.534,50 | 0.914× [0.905, 1.202] | 76.725,95 |
| Caricamento durevole | ms | 49,880 → 48,937 | 0.981× [0.980, 1.090] | 46,834 → 49,856 | 1.065× [0.942, 1.114] | 41,137 |
| Righe durevoli | righe/s | 200.480,6 → 204.345,9 | 1.019× [0.918, 1.020] | 213.520,7 → 200.576,8 | 0.939× [0.898, 1.061] | 243.091,4 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.314,47 → 48.800,48 | 0.998× [0.903, 0.999] | 57.335,50 → 49.301,40 | 0.838× [0.803, 0.916] | 55.325,03 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 329.663,08 → 366.999,41 | 1.134× [0.963, 1.143] | 383.406,18 → 345.829,30 | 0.878× [0.876, 0.948] | 3.146,71 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 245.893,58 → 220.594,72 | 0.978× [0.886, 1.066] | 260.865,03 → 236.216,75 | 0.886× [0.855, 0.983] | 776,92 |
| Caricamento SQL | ms | 30,824 → 30,939 | 1.004× [1.000, 1.023] | 30,675 → 30,906 | 0.999× [0.999, 1.015] | 29,657 |
| Righe caricate | righe/s | 324.419,0 → 323.212,7 | 0.996× [0.978, 1.000] | 325.999,7 → 323.563,9 | 1.001× [0.985, 1.001] | 337.188,0 |
| Apertura e DDL | ms | 20,368 → 20,578 | 1.010× [0.885, 1.454] | 19,578 → 21,016 | 1.062× [1.048, 1.073] | 8,889 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 326.115,31 → 269.658,07 | 0.830× [0.827, 0.839] | 317.460,32 → 275.846,85 | 0.918× [0.799, 0.929] | 44.659,21 |
| Riapertura | µs | 249,291 → 244,167 | 0.979× [0.901, 1.096] | 237,250 → 236,292 | 1.006× [0.986, 1.053] | 720,875 |
| Transazione con rollback | µs | 47,542 → 45 | 0.958× [0.801, 1.087] | 41,292 → 40,542 | 1.059× [0.868, 1.060] | 15,334 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.310,02 → 27.991,60 | 1.031× [0.937, 1.038] | 27.881,09 → 28.742,57 | 1.014× [1.000, 1.086] | 7.247,69 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 75,958 → 80,916 | 1.065× [0.823, 1.277] | 72,834 → 78,875 | 1.146× [0.985, 1.204] | 25,875 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,042 → 1,084 | 1.040× [0.999, 1.240] | 1,042 → 1,041 | 0.999× [0.852, 1.125] | 12,542 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,958 → 1,042 | 1.130× [0.871, 1.251] | 0,917 → 0,917 | 1.000× [0.833, 1.047] | 12,333 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,333 → 4,459 | 0.914× [0.877, 1.180] | 4,708 → 5,125 | 1.089× [0.791, 1.185] | 14,792 |
| Equi-JOIN · prima chiamata | µs | 74,875 → 70,166 | 0.937× [0.919, 1.118] | 71,042 → 64,417 | 0.969× [0.907, 1.026] | 35,083 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,583 → 18,625 | 1.277× [1.065, 1.443] | 14,041 → 17,750 | 1.264× [1.208, 1.368] | 17,125 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,167 → 13,458 | 1.029× [1.016, 1.076] | 13,083 → 14,042 | 1.050× [1.029, 1.084] | 15,333 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 35,459 → 32,458 | 0.864× [0.860, 1.044] | 29,791 → 31,584 | 1.060× [1.035, 1.407] | 21,292 |
| SUM filtrata · prima chiamata | ms | 1,266 → 0,783 | 0.625× [0.556, 0.637] | 0,737 → 0,768 | 1.062× [1.042, 1.069] | 0,331 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,625 → 1,791 | 1.075× [1.026, 1.161] | 1,583 → 1,791 | 1.161× [1.080, 1.237] | 317,917 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,500 → 1,625 | 1.054× [1.000, 1.219] | 1,375 → 1,542 | 1.060× [1.054, 1.121] | 314,625 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,334 → 6,625 | 0.795× [0.741, 1.000] | 6,583 → 7,375 | 1.089× [1.011, 1.180] | 321,375 |
| GROUP BY COUNT · prima chiamata | ms | 1,741 → 1,655 | 0.950× [0.949, 0.978] | 1,649 → 1,658 | 1.003× [1.000, 1.040] | 1,339 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.955× [0.844, 1.092] | 0,003 → 0,003 | 1.048× [1.030, 2.223] | 1,287 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.984× [0.953, 1.083] | 0,002 → 0,003 | 1.034× [0.984, 1.067] | 1,281 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 → 0,011 | 1.182× [0.900, 1.318] | 0,008 → 0,008 | 1.038× [0.708, 1.251] | 1,293 |
| Ricerca puntuale · prima chiamata | µs | 42,541 → 46,042 | 1.110× [1.082, 1.121] | 93,834 → 105,958 | 1.103× [1.052, 1.129] | 31,792 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,208 → 2,750 | 1.245× [1.241, 1.255] | 2,209 → 2,667 | 1.189× [1.176, 1.207] | 21,667 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2 → 2,042 | 1.043× [1.021, 1.061] | 2 → 2,083 | 1.021× [0.980, 1.109] | 18,375 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,541 → 6,625 | 0.994× [0.885, 1.112] | 6,416 → 6,667 | 0.961× [0.838, 1.072] | 24,875 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 166,416 → 167,167 | 1.005× [0.964, 1.084] | 244,208 → 246,083 | 1.053× [1.008, 1.074] | 162,583 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,583 → 34,166 | 1.028× [0.996, 1.088] | 31,875 → 32,958 | 1.026× [0.975, 1.057] | 138,708 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,250 → 31,583 | 1.017× [0.980, 1.020] | 31,750 → 31,875 | 1.004× [1.004, 1.009] | 135,917 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 48,750 → 46,792 | 0.927× [0.900, 1.231] | 50,083 → 43,500 | 0.880× [0.834, 0.968] | 144,709 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,891 → 2,672 | 0.924× [0.924, 0.924] | 0,895 |
| Picco RSS, commit | MiB | 11,406 → 11,469 | 1.007× [1.001, 1.011] | 11,438 → 11,484 | 1.003× [1.001, 1.015] | 7,953 |
| Picco RSS, consolidamento | MiB | — | — | 13,172 → 13 | 0.986× [0.982, 0.993] | — |
| Picco RSS, caricamento sql | MiB | 8,016 → 8,125 | 1.016× [1.010, 1.018] | 8,047 → 8,141 | 1.012× [1.004, 1.018] | 7,953 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,891 → 2,672 | 0.924× [0.924, 0.924] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 303,10 → 280,17 | 0.924× [0.924, 0.924] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,500 → 6,578 | 1.014× [1.012, 1.014] | 6,484 → 6,578 | 1.014× [1.014, 1.024] | 6,516 |
| Picco RSS | MiB | 12,500 → 12,594 | 1.008× [1.006, 1.009] | 14,391 → 14,203 | 0.988× [0.987, 0.989] | 8,766 |
| Picco RSS, riapertura | MiB | 12,500 → 12,594 | 1.008× [1.006, 1.009] | 14,375 → 14,203 | 0.989× [0.988, 0.990] | 8,672 |
| Picco RSS, transazione con rollback | MiB | 12,484 → 12,578 | 1.008× [1.006, 1.009] | 14,359 → 14,203 | 0.989× [0.989, 0.990] | 8,641 |
| RSS corrente | MiB | 12,500 → 12,594 | 1.008× [1.006, 1.009] | 14,391 → 14,203 | 0.988× [0.987, 0.989] | 8,766 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,925 → 3,925 | 1.000× [1.000, 1.000] | 3,955 → 4,114 | 1.040× [1.040, 1.040] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,492 → 2,492 | 1.000× [1.000, 1.000] | 4,995 → 4,803 | 0.961× [0.961, 0.961] | 0,828 |
| Potenza media attribuita | W | 0,7815 → 0,7786 | 0.948× [0.897, 1.054] | 0,7566 → 0,7315 | 0.959× [0.951, 1.058] | 1,0937 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 42 → 40 | 0.951× [0.891, 0.952] | 63 → 62 | 0.984× [0.968, 1.000] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.228 → 4.184,20 | 0.993× [0.990, 1.000] | 5.513,20 → 5.290,90 | 0.958× [0.956, 0.965] | 4.763,20 |
| CPU di sistema | ms | 7,929 → 7,882 | 0.994× [0.989, 1.059] | 13,204 → 12,072 | 0.925× [0.914, 0.926] | 5,985 |
| CPU totale | ms | 42,280 → 41,842 | 0.993× [0.990, 1.000] | 55,132 → 52,909 | 0.958× [0.956, 0.965] | 47,632 |
| CPU utente | ms | 34,351 → 33,960 | 0.989× [0.979, 1.002] | 41,759 → 40,831 | 0.969× [0.968, 0.978] | 41,424 |
| Occupazione CPU del processo | % | 56,73 → 56,27 | 0.941× [0.900, 1.056] | 55,84 → 54,08 | 0.955× [0.953, 1.055] | 76,96 |
| RSS corrente a fine telemetria | MiB | 12,500 → 12,594 | 1.008× [1.006, 1.009] | 14,391 → 14,203 | 0.988× [0.987, 0.989] | 8,750 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,703 → 5,703 | 1.000× [1.000, 1.000] | 11,434 → 10,992 | 0.961× [0.961, 0.961] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 76,527 → 77,814 | 0.948× [0.910, 1.056] | 117,682 → 113,949 | 0.958× [0.949, 1.061] | 30,531 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 57,326 → 57,226 | 0.998× [0.986, 1.000] | 73,507 → 70,761 | 0.962× [0.958, 0.963] | 67,424 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.732,64 → 5.722,58 | 0.998× [0.986, 1.000] | 7.350,68 → 7.076,08 | 0.962× [0.958, 0.963] | 6.742,39 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 457 → 462 | 1.011× [1.009, 1.013] | 579 → 565 | 0.979× [0.976, 0.981] | 223 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 12,500 → 12,594 | 1.008× [1.006, 1.009] | 14,391 → 14,203 | 0.988× [0.987, 0.989] | 8,766 |
| Intervallo wall della telemetria | ms | 74,524 → 73,292 | 1.055× [0.947, 1.099] | 97,157 → 96,466 | 1.004× [0.906, 1.013] | 62,053 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 72,133 → 64,437 | 0.920× [0.893, 0.997] | 73,962 → 66,271 | 0.886× [0.846, 0.983] | 32,024 |
| Commit | ms | 72,133 → 64,437 | 0.920× [0.893, 0.997] | 73,962 → 66,271 | 0.886× [0.846, 0.983] | 8,769 |
| Caricamento con tutte le fasi previste | ms | 359,222 → 352,977 | 0.983× [0.972, 0.997] | 510,534 → 480,986 | 0.933× [0.928, 0.955] | 355,606 |
| Righe, tutte le fasi previste | righe/s | 278.379,3 → 283.304,3 | 1.018× [1.003, 1.029] | 195.873,3 → 207.906,1 | 1.072× [1.047, 1.077] | 281.209,9 |
| Consolidamento | ms | — | — | 148,422 → 120,343 | 0.805× [0.788, 0.852] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 510.673,07 → 524.109,01 | 1.009× [0.877, 1.044] | 538.097,29 → 506.380,39 | 1.032× [0.899, 1.096] | 513,53 |
| Caricamento durevole | ms | 359,222 → 352,977 | 0.983× [0.972, 0.997] | 362,137 → 359,231 | 0.992× [0.981, 0.996] | 355,606 |
| Righe durevoli | righe/s | 278.379,3 → 283.304,3 | 1.018× [1.003, 1.029] | 276.138,7 → 278.372,7 | 1.008× [1.004, 1.020] | 281.209,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 57.360,50 → 51.106,98 | 0.926× [0.829, 0.974] | 57.415,17 → 51.150,37 | 0.875× [0.743, 0.980] | 53.884,54 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 242.424,24 → 234.852,04 | 0.863× [0.805, 1.179] | 192.938,45 → 206.543,29 | 1.102× [0.950, 1.563] | 191,28 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 211.990,16 → 153.841,42 | 0.750× [0.557, 0.888] | 242.907,11 → 236.227,91 | 0.965× [0.935, 1.056] | 50,51 |
| Caricamento SQL | ms | 289,890 → 288,540 | 0.997× [0.985, 1.005] | 288,510 → 291,636 | 1.005× [0.994, 1.034] | 322,974 |
| Righe caricate | righe/s | 344.958,2 → 346.572,4 | 1.003× [0.995, 1.016] | 346.609,0 → 342.892,9 | 0.995× [0.967, 1.006] | 309.622,6 |
| Apertura e DDL | ms | 22,525 → 21,363 | 0.948× [0.838, 0.987] | 20,094 → 21,413 | 1.118× [0.991, 1.153] | 9,467 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 337.086,23 → 241.429,26 | 0.797× [0.622, 0.836] | 336.089,27 → 281.056,77 | 0.836× [0.716, 0.916] | 46.260,74 |
| Riapertura | µs | 266,333 → 267,833 | 1.049× [0.905, 1.107] | 273,084 → 263,875 | 0.901× [0.840, 1.121] | 867,584 |
| Transazione con rollback | µs | 58,875 → 52,917 | 0.977× [0.737, 1.038] | 53,125 → 53,208 | 0.812× [0.806, 1.246] | 27,792 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.816,57 → 28.449,50 | 0.996× [0.972, 1.140] | 26.132,31 → 27.771,14 | 1.063× [1.008, 1.114] | 7.029,46 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,108 → 0,092 | 1.000× [0.725, 1.134] | 0,109 → 0,107 | 0.975× [0.708, 1.184] | 2,486 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.218× [1.142, 1.240] | 0,001 → 0,001 | 1.080× [1.042, 1.125] | 1,920 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000916 → 0,001 | 1.150× [1.087, 1.365] | 0,000875 → 0,000958 | 1.047× [1.000, 1.199] | 1,905 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 0.877× [0.875, 1.062] | 0,005 → 0,005 | 0.918× [0.825, 1.104] | 2,012 |
| Equi-JOIN · prima chiamata | µs | 75,500 → 63,042 | 0.911× [0.762, 0.967] | 75,167 → 67,834 | 0.850× [0.700, 1.034] | 40,708 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,208 → 17,834 | 1.259× [1.226, 1.337] | 14,084 → 17 | 1.212× [1.186, 1.290] | 18,584 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,125 → 13,375 | 1.019× [1.003, 1.083] | 13,292 → 13,500 | 1.015× [1.012, 1.025] | 15,667 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,584 → 30,917 | 0.979× [0.898, 1.010] | 29,584 → 31,042 | 1.049× [0.841, 1.482] | 21,625 |
| SUM filtrata · prima chiamata | ms | 13,286 → 7,805 | 0.612× [0.576, 0.632] | 7,634 → 8,076 | 1.050× [0.948, 1.098] | 5,264 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.068× [1.000, 1.128] | 0,002 → 0,002 | 1.046× [0.887, 1.195] | 5,217 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,001 → 0,002 | 1.080× [1.030, 1.176] | 0,001 → 0,002 | 1.028× [1.000, 1.029] | 5,203 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,014 → 0,014 | 1.164× [0.763, 1.357] | 0,018 → 0,014 | 0.856× [0.542, 0.876] | 5,262 |
| GROUP BY COUNT · prima chiamata | ms | 8,456 → 8,056 | 1.012× [0.914, 1.018] | 7,868 → 8,121 | 1.030× [0.940, 1.091] | 20,195 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.103× [1.071, 1.972] | 0,003 → 0,003 | 0.985× [0.955, 1.000] | 19,840 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.000× [0.970, 1.241] | 0,002 → 0,002 | 1.000× [0.967, 1.051] | 19,574 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,010 → 0,018 | 1.441× [1.172, 2.543] | 0,010 → 0,010 | 1.110× [0.876, 1.146] | 20,014 |
| Ricerca puntuale · prima chiamata | µs | 45,709 → 47,500 | 1.092× [0.920, 1.190] | 112,750 → 117,292 | 1.012× [0.872, 1.155] | 53,375 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,167 → 2,792 | 1.269× [1.176, 2.327] | 2,167 → 2,750 | 1.245× [1.173, 1.294] | 22,292 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2 → 2,292 | 1.123× [1.042, 1.218] | 1,959 → 2,084 | 1.063× [1.041, 1.064] | 18,583 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,875 → 6,667 | 1.071× [1.030, 1.168] | 6,167 → 6,333 | 1.027× [0.935, 1.120] | 23,625 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 165,209 → 153,291 | 0.962× [0.891, 0.991] | 253,167 → 248,666 | 0.982× [0.870, 1.107] | 175,125 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,541 → 33,750 | 1.031× [0.987, 1.051] | 34,542 → 33,292 | 0.940× [0.898, 1.041] | 143,750 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 32 → 31,791 | 0.993× [0.986, 1.021] | 31,583 → 31,542 | 0.990× [0.984, 0.999] | 137,750 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 46,917 → 42,416 | 0.904× [0.672, 1.156] | 49,500 → 48,333 | 0.976× [0.780, 1.025] | 154,292 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 26,031 → 24,094 | 0.926× [0.926, 0.926] | 8,969 |
| Picco RSS, commit | MiB | 13,797 → 13,875 | 1.005× [1.005, 1.008] | 13,812 → 13,891 | 1.007× [1.003, 1.009] | 9,328 |
| Picco RSS, consolidamento | MiB | — | — | 14,609 → 14,656 | 1.001× [1.001, 1.003] | — |
| Picco RSS, caricamento sql | MiB | 8,016 → 8,141 | 1.016× [1.010, 1.016] | 8,031 → 8,141 | 1.014× [1.012, 1.016] | 9,328 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 26,031 → 24,094 | 0.926× [0.926, 0.926] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 272,96 → 252,64 | 0.926× [0.926, 0.926] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,484 → 6,578 | 1.012× [1.012, 1.014] | 6,500 → 6,562 | 1.010× [1.010, 1.017] | 6,531 |
| Picco RSS | MiB | 14,938 → 14,969 | 1.002× [0.996, 1.006] | 15,828 → 15,812 | 0.998× [0.996, 1.000] | 11,625 |
| Picco RSS, riapertura | MiB | 14,922 → 14,969 | 1.003× [0.996, 1.006] | 15,828 → 15,812 | 0.999× [0.996, 1.000] | 11,625 |
| Picco RSS, transazione con rollback | MiB | 14,922 → 14,938 | 1.001× [0.995, 1.007] | 15,812 → 15,812 | 0.998× [0.997, 1.001] | 11,625 |
| RSS corrente | MiB | 14,938 → 14,969 | 1.002× [0.996, 1.006] | 15,828 → 15,812 | 0.998× [0.996, 1.000] | 11,625 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,123 → 5,123 | 1.000× [1.000, 1.000] | 5,145 → 5,315 | 1.033× [1.033, 1.033] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,896 → 2,896 | 1.000× [1.000, 1.000] | 5,851 → 5,594 | 0.956× [0.956, 0.956] | 0,885 |
| Potenza media attribuita | W | 1,2715 → 1,2998 | 1.035× [1.008, 1.037] | 1,2203 → 1,2200 | 1.016× [0.990, 1.025] | 1,2827 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 56 → 55 | 0.981× [0.948, 1.143] | 136 → 126 | 0.910× [0.904, 0.933] | 32 |
| CPU totale per riga logica del carico | ns/riga | 3.714,14 → 3.590,83 | 0.965× [0.962, 0.984] | 4.987,51 → 4.674,38 | 0.935× [0.928, 0.958] | 5.103,89 |
| CPU di sistema | ms | 55,473 → 44,867 | 0.862× [0.803, 0.906] | 106,531 → 91,199 | 0.809× [0.808, 0.856] | 80,360 |
| CPU totale | ms | 371,414 → 359,083 | 0.965× [0.962, 0.984] | 498,751 → 467,438 | 0.935× [0.928, 0.958] | 510,389 |
| CPU utente | ms | 316,598 → 312,537 | 0.990× [0.983, 0.996] | 392,209 → 377,561 | 0.963× [0.957, 0.997] | 430,514 |
| Occupazione CPU del processo | % | 91,04 → 91,13 | 1.003× [0.998, 1.005] | 89,97 → 89,40 | 0.994× [0.991, 0.996] | 96,49 |
| RSS corrente a fine telemetria | MiB | 14,938 → 14,969 | 1.002× [0.996, 1.006] | 15,828 → 15,812 | 0.998× [0.996, 1.000] | 11,609 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,285 → 66,285 | 1.000× [1.000, 1.000] | 133,930 → 128,047 | 0.956× [0.956, 0.956] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 163,123 → 168,227 | 1.042× [1.015, 1.042] | 244,675 → 244,268 | 1.018× [0.989, 1.024] | 38,181 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 516,677 → 513,079 | 0.993× [0.993, 0.995] | 667,969 → 637,323 | 0.957× [0.954, 0.958] | 679,255 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.166,77 → 5.130,79 | 0.993× [0.993, 0.995] | 6.679,69 → 6.373,23 | 0.957× [0.954, 0.958] | 6.792,55 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 613 → 614 | 1.002× [0.992, 1.008] | 670 → 668 | 0.996× [0.993, 0.999] | 406 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,938 → 14,969 | 1.002× [0.996, 1.006] | 15,828 → 15,812 | 0.998× [0.996, 1.000] | 11,625 |
| Intervallo wall della telemetria | ms | 406,350 → 394,021 | 0.960× [0.959, 0.985] | 547,378 → 524,207 | 0.939× [0.934, 0.967] | 530,269 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 543,376 → 572,138 | 1.066× [0.987, 1.085] | 572,998 → 556,251 | 0.971× [0.963, 0.977] | 113,245 |
| Commit | ms | 543,376 → 572,138 | 1.066× [0.987, 1.085] | 572,998 → 556,251 | 0.971× [0.963, 0.977] | 8,963 |
| Caricamento con tutte le fasi previste | s | 3,400 → 3,436 | 1.011× [0.966, 1.015] | 4,857 → 4,558 | 0.938× [0.938, 0.966] | 3,333 |
| Righe, tutte le fasi previste | righe/s | 294.105,2 → 291.006,7 | 0.989× [0.985, 1.035] | 205.871,0 → 219.382,8 | 1.066× [1.035, 1.066] | 300.057,1 |
| Consolidamento | s | — | — | 1,417 → 1,142 | 0.824× [0.736, 0.828] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 517.223,54 → 491.787,15 | 0.928× [0.922, 1.009] | 512.820,51 → 521.811,73 | 0.996× [0.949, 1.059] | 42,98 |
| Caricamento durevole | s | 3,400 → 3,436 | 1.011× [0.966, 1.015] | 3,444 → 3,416 | 0.986× [0.982, 1.061] | 3,333 |
| Righe durevoli | righe/s | 294.105,2 → 291.006,7 | 0.989× [0.985, 1.035] | 290.318,7 → 292.721,6 | 1.015× [0.942, 1.018] | 300.057,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 54.472,16 → 49.463,81 | 0.908× [0.898, 1.039] | 56.391,40 → 51.216,39 | 0.922× [0.867, 1.006] | 49.979,01 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 120.965,79 → 131.728,01 | 1.069× [1.052, 1.214] | 134.527,94 → 105.077,34 | 0.704× [0.677, 0.864] | 17,21 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 117.186,58 → 88.824,15 | 0.987× [0.672, 1.064] | 118.231,26 → 113.530,57 | 0.960× [0.785, 1.263] | 4,80 |
| Caricamento SQL | s | 2,873 → 2,872 | 1.000× [0.944, 1.021] | 2,873 → 2,845 | 0.987× [0.986, 1.079] | 3,211 |
| Righe caricate | righe/s | 348.099,4 → 348.205,5 | 1.000× [0.979, 1.059] | 348.063,6 → 351.519,1 | 1.013× [0.927, 1.014] | 311.477,2 |
| Apertura e DDL | ms | 20,636 → 24,706 | 1.197× [0.964, 1.232] | 25,387 → 26,502 | 1.079× [0.992, 1.298] | 10,899 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 279.064,58 → 223.074,86 | 0.874× [0.595, 0.879] | 326.115,31 → 248.447,20 | 0.760× [0.709, 0.895] | 45.749,42 |
| Riapertura | ms | 0,367 → 0,377 | 1.027× [0.937, 1.126] | 0,389 → 0,392 | 1.010× [0.785, 1.230] | 1,075 |
| Transazione con rollback | µs | 69,083 → 67,791 | 0.981× [0.921, 1.050] | 64,584 → 64,625 | 1.109× [0.758, 1.230] | 23,917 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.960,28 → 27.447,49 | 0.994× [0.985, 1.018] | 27.959,05 → 27.353,35 | 0.978× [0.969, 1.074] | 7.306,38 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,102 → 0,129 | 1.276× [1.084, 1.342] | 0,118 → 0,131 | 1.046× [0.866, 1.231] | 23,996 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.159× [0.960, 1.160] | 0,001 → 0,001 | 1.001× [0.999, 1.041] | 23,258 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000916 → 0,000959 | 1.096× [0.875, 1.138] | 0,000875 → 0,000916 | 1.047× [1.000, 1.088] | 20,530 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,006 | 1.038× [1.030, 1.049] | 0,005 → 0,005 | 0.961× [0.915, 1.059] | 23,935 |
| Equi-JOIN · prima chiamata | µs | 73,250 → 81,292 | 1.050× [0.927, 1.121] | 79,708 → 73,666 | 0.924× [0.760, 1.206] | 38,959 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14 → 18,584 | 1.063× [0.959, 1.327] | 14,083 → 17,959 | 1.273× [1.047, 1.291] | 19,250 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,958 → 13,584 | 1.047× [1.023, 1.048] | 13,208 → 13,666 | 1.035× [1.016, 1.041] | 16,125 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 35,833 → 33,042 | 0.941× [0.852, 1.008] | 32,750 → 32,167 | 1.022× [0.906, 1.053] | 25,166 |
| SUM filtrata · prima chiamata | ms | 81,566 → 85,732 | 1.051× [1.032, 1.051] | 75,286 → 73,704 | 1.033× [0.979, 1.070] | 57,277 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.976× [0.851, 1.026] | 0,002 → 0,002 | 1.095× [1.000, 1.556] | 58,770 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,001 → 0,002 | 1.060× [1.027, 1.117] | 0,002 → 0,002 | 1.029× [1.000, 1.111] | 55,655 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,035 → 0,031 | 0.912× [0.819, 0.934] | 0,030 → 0,040 | 1.296× [1.151, 1.503] | 59,760 |
| GROUP BY COUNT · prima chiamata | ms | 92,398 → 93,009 | 1.010× [0.963, 1.091] | 76,810 → 78,602 | 1.020× [1.008, 1.023] | 209,885 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.090× [1.042, 1.375] | 0,003 → 0,003 | 0.859× [0.846, 1.169] | 209,499 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.984× [0.937, 1.017] | 0,003 → 0,002 | 0.922× [0.908, 1.048] | 205,789 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,031 → 0,039 | 0.921× [0.919, 1.666] | 0,025 → 0,030 | 0.989× [0.962, 1.892] | 210,668 |
| Ricerca puntuale · prima chiamata | µs | 91,292 → 82,541 | 0.904× [0.859, 1.071] | 147,583 → 143,542 | 0.954× [0.853, 1.196] | 87,125 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,209 → 2,792 | 1.263× [1.254, 1.264] | 2,292 → 2,708 | 1.140× [1.127, 1.378] | 20,833 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,084 → 2,166 | 1.083× [0.979, 1.098] | 2,125 → 2,083 | 0.980× [0.961, 1.149] | 18,584 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 8,584 → 7,875 | 0.903× [0.756, 1.839] | 6,292 → 7,083 | 1.156× [0.932, 1.576] | 24,875 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 191,042 → 178,917 | 0.940× [0.823, 0.969] | 350,417 → 336,375 | 0.965× [0.835, 1.042] | 182,750 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,542 → 34,250 | 1.059× [1.022, 1.074] | 32,166 → 34,417 | 1.056× [1.026, 1.084] | 136,292 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,875 → 31,750 | 0.996× [0.991, 1.016] | 31,458 → 31,417 | 0.992× [0.969, 1.004] | 130,958 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 48,916 → 47,958 | 1.023× [0.980, 1.070] | 49,541 → 49,417 | 0.997× [0.814, 1.146] | 142,959 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 272,109 → 256,109 | 0.941× [0.941, 0.941] | 96,062 |
| Picco RSS, commit | MiB | 13,953 → 13,984 | 1.002× [1.001, 1.002] | 13,859 → 13,984 | 1.009× [1.001, 1.017] | 9,594 |
| Picco RSS, consolidamento | MiB | — | — | 14,266 → 14,328 | 1.003× [1.002, 1.011] | — |
| Picco RSS, caricamento sql | MiB | 8,094 → 8,125 | 1.008× [1.002, 1.008] | 8,047 → 8,141 | 1.012× [1.004, 1.027] | 9,594 |
| File principale | MiB | 129,797 → 129,797 | 1.000× [1.000, 1.000] | 259,734 → 240,469 | 0.926× [0.926, 0.926] | 89,723 |
| File principale per riga | B/riga | 136,10 → 136,10 | 1.000× [1.000, 1.000] | 272,35 → 252,15 | 0.926× [0.926, 0.926] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,516 → 6,547 | 1.005× [1.005, 1.014] | 6,484 → 6,578 | 1.014× [1.012, 1.017] | 6,516 |
| Picco RSS | MiB | 15,031 → 15,062 | 1.002× [1.000, 1.004] | 15,641 → 15,578 | 0.999× [0.996, 1.000] | 11,969 |
| Picco RSS, riapertura | MiB | 15,031 → 15,062 | 1.002× [1.001, 1.004] | 15,625 → 15,578 | 1.000× [0.996, 1.001] | 11,969 |
| Picco RSS, transazione con rollback | MiB | 15,016 → 15,047 | 1.002× [1.001, 1.003] | 15,609 → 15,562 | 1.000× [0.996, 1.002] | 11,953 |
| RSS corrente | MiB | 15,031 → 15,062 | 1.002× [1.000, 1.004] | 15,641 → 15,578 | 0.999× [0.996, 1.000] | 11,812 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,112 → 5,186 | 1.014× [1.000, 1.015] | 5,184 → 5,360 | 1.034× [1.029, 1.034] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,899 → 2,941 | 1.014× [1.000, 1.015] | 5,883 → 5,631 | 0.957× [0.953, 0.957] | 0,881 |
| Potenza media attribuita | W | 1,3740 → 1,3673 | 0.995× [0.988, 1.028] | 1,2840 → 1,3089 | 1.016× [0.977, 1.019] | 1,3023 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 141 → 111 | 0.787× [0.689, 1.146] | 714 → 622 | 0.901× [0.829, 4.087] | 189 |
| CPU totale per riga logica del carico | ns/riga | 3.553,05 → 3.601,28 | 1.010× [1.007, 1.018] | 4.950,85 → 4.649,24 | 0.940× [0.939, 0.943] | 5.074,58 |
| CPU di sistema | s | 0,481 → 0,495 | 1.059× [1.024, 1.110] | 1,041 → 0,900 | 0.864× [0.787, 0.872] | 0,723 |
| CPU totale | s | 3,553 → 3,601 | 1.010× [1.007, 1.018] | 4,951 → 4,649 | 0.940× [0.939, 0.943] | 5,075 |
| CPU utente | s | 3,086 → 3,110 | 1.002× [0.993, 1.017] | 3,901 → 3,749 | 0.962× [0.959, 0.981] | 4,354 |
| Occupazione CPU del processo | % | 97,97 → 98,35 | 0.999× [0.997, 1.042] | 97,70 → 97,66 | 0.997× [0.970, 1.002] | 99,08 |
| RSS corrente a fine telemetria | MiB | 15,031 → 15,062 | 1.002× [1.000, 1.004] | 15,641 → 15,578 | 0.999× [0.996, 1.000] | 11,797 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 4 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 810,188 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,648 → 0,657 | 1.014× [1.000, 1.015] | 1,315 → 1,259 | 0.957× [0.953, 0.957] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 182,946 → 183,898 | 1.005× [0.981, 1.047] | 266,355 → 269,533 | 1.012× [0.987, 1.017] | 39,386 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 4,997 → 5,024 | 0.998× [0.996, 1.014] | 6,494 → 6,228 | 0.957× [0.947, 0.959] | 6,678 |
| Energia attribuita per riga logica del carico | nJ/riga | 4.997,03 → 5.023,99 | 0.998× [0.996, 1.014] | 6.494,24 → 6.227,67 | 0.957× [0.947, 0.959] | 6.677,71 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 619 → 620 | 1.002× [0.998, 1.005] | 658 → 653 | 0.997× [0.992, 0.998] | 428 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 15,031 → 15,062 | 1.002× [1.000, 1.004] | 15,641 → 15,578 | 0.999× [0.996, 1.000] | 11,969 |
| Intervallo wall della telemetria | s | 3,625 → 3,661 | 1.010× [0.969, 1.019] | 5,056 → 4,760 | 0.942× [0.941, 0.969] | 5,121 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 82,07 → 76,82 | 0.933× [0.932, 0.994] | 81,31 → 77,60 | 0.953× [0.928, 0.975] | 94,09 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 592,56 → 1.088,76 | 1.847× [1.787, 1.925] | 567,13 → 1.006,74 | 1.775× [1.657, 1.896] | 50.018,83 |
| DELETE batch · frequenza di servizio | op/s | 72,26 → 71,97 | 0.995× [0.988, 1.053] | 71,03 → 72,21 | 1.017× [0.989, 1.025] | 93,90 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 71,82 → 89,58 | 1.263× [1.215, 1.315] | 72,49 → 91,93 | 1.268× [1.261, 1.302] | 94,52 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 2.994,73 → 3.231,04 | 1.097× [0.999, 1.158] | 3.088,41 → 3.080,82 | 1.013× [0.982, 1.071] | 17.520,93 |
| INSERT batch · frequenza di servizio | op/s | 70,11 → 87,32 | 1.259× [1.209, 1.311] | 70,77 → 89,22 | 1.261× [1.255, 1.293] | 94,03 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 77,12 → 76,22 | 0.988× [0.964, 1.037] | 77,13 → 76,32 | 1.016× [0.969, 1.026] | 93,13 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 895,20 → 912,58 | 1.014× [0.994, 1.143] | 883,40 → 862,29 | 0.976× [0.974, 1.009] | 31.503,12 |
| UPDATE batch · frequenza di servizio | op/s | 70,90 → 70,21 | 0.990× [0.966, 1.045] | 70,91 → 70,46 | 1.013× [0.969, 1.025] | 92,83 |
| Consolidamento | ms | 0 → 0 | — | 14,024 → 12,018 | 0.857× [0.789, 1.001] | 0 |
| Commit in preparazione | ms | 13,137 → 11,689 | 0.892× [0.872, 0.892] | 11,528 → 12,671 | 1.104× [1.076, 1.226] | 9,456 |
| Caricamento in preparazione | ms | 2,028 → 1,396 | 0.731× [0.428, 0.762] | 1,601 → 1,402 | 0.879× [0.860, 0.986] | 0,520 |
| Preparazione | ms | 37,006 → 34,082 | 0.897× [0.819, 0.921] | 45,136 → 47,058 | 1.051× [0.998, 1.060] | 19,926 |
| Apertura e schema in preparazione | ms | 20,820 → 19,947 | 0.926× [0.832, 0.958] | 19,978 → 20,930 | 1.048× [1.018, 1.277] | 9,950 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 91,09 → 88,81 | 1.007× [0.975, 1.024] | 90,21 → 89,67 | 1.010× [0.978, 1.013] | 93,12 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 23.748,26 → 24.036,77 | 1.031× [0.962, 1.149] | 17.410,48 → 17.391,80 | 0.971× [0.910, 1.050] | 90.638,00 |
| DELETE singolo · frequenza di servizio | op/s | 90,73 → 88,48 | 1.007× [0.975, 1.024] | 89,72 → 89,23 | 1.010× [0.978, 1.012] | 93,01 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 93,33 → 89,13 | 0.968× [0.953, 1.002] | 93,68 → 89,79 | 0.986× [0.936, 1.052] | 91,98 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 16.919,14 → 17.351,06 | 1.076× [0.986, 1.102] | 17.167,87 → 15.608,84 | 0.906× [0.888, 0.951] | 73.882,25 |
| INSERT singolo · frequenza di servizio | op/s | 92,79 → 88,72 | 0.968× [0.953, 1.002] | 93,15 → 89,30 | 0.985× [0.936, 1.052] | 91,85 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 86,89 → 89,24 | 1.018× [0.997, 1.027] | 89,01 → 88,17 | 1.022× [0.979, 1.023] | 89,32 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 13.056,19 → 14.102,71 | 1.080× [1.041, 1.176] | 12.952,59 → 12.951,13 | 1.019× [0.981, 1.045] | 59.981,74 |
| UPDATE singolo · frequenza di servizio | op/s | 86,32 → 88,69 | 1.018× [0.997, 1.028] | 88,38 → 87,60 | 1.022× [0.979, 1.023] | 89,17 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 13,839 → 13,680 | 0.990× [0.960, 0.994] | 13,864 → 13,599 | 0.981× [0.974, 0.993] | 10,898 |
| DELETE batch · P95 | ms | 16,536 → 16,456 | 0.995× [0.895, 1.054] | 15,906 → 16,137 | 1.014× [1.006, 1.028] | 11,043 |
| DELETE batch · P99 | ms | 17,524 → 17,218 | 0.975× [0.893, 1.173] | 16,620 → 18,048 | 1.028× [0.984, 1.170] | 11,964 |
| DELETE batch · minimo dei campioni | ms | 10,813 → 10,983 | 1.016× [0.892, 1.037] | 10,808 → 10,708 | 0.986× [0.911, 1.013] | 9,877 |
| DELETE batch · massimo dei campioni | ms | 20,794 → 17,432 | 0.983× [0.769, 1.006] | 16,822 → 20,254 | 1.204× [0.999, 1.297] | 13,977 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 12,180 → 12,918 | 1.051× [1.020, 1.069] | 12,423 → 12,725 | 1.025× [1.007, 1.087] | 10,874 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,796 → 14,956 | 1.084× [0.985, 1.111] | 13,888 → 14,642 | 1.059× [1.054, 1.061] | 11,019 |
| DELETE batch, commit e checkpoint · P99 | ms | 14,543 → 15,733 | 1.067× [0.975, 1.325] | 14,540 → 16,468 | 1.133× [1.088, 1.232] | 11,940 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 9,146 → 10,380 | 1.147× [0.975, 1.154] | 8,444 → 10,056 | 1.065× [0.981, 1.224] | 9,848 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 19,325 → 15,959 | 1.047× [0.783, 1.078] | 14,552 → 19,579 | 1.340× [1.105, 1.516] | 13,959 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | ms | 1,523 → 0,749 | 0.497× [0.477, 0.509] | 1,559 → 0,797 | 0.508× [0.505, 0.539] | 0,021 |
| DELETE batch, esecuzione · P95 | ms | 2,958 → 1,487 | 0.503× [0.497, 0.503] | 2,973 → 1,485 | 0.500× [0.496, 0.515] | 0,024 |
| DELETE batch, esecuzione · P99 | ms | 3,014 → 1,493 | 0.495× [0.488, 0.496] | 3,024 → 1,519 | 0.504× [0.484, 0.508] | 0,026 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 1,050 → 0,583 | 0.556× [0.550, 0.563] | 1,046 → 0,585 | 0.559× [0.554, 0.566] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 3,066 → 1,510 | 0.491× [0.486, 0.504] | 3,043 → 1,555 | 0.511× [0.490, 0.521] | 0,026 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 13,977 → 11,515 | 0.807× [0.776, 0.824] | 14,040 → 11,307 | 0.787× [0.779, 0.805] | 10,902 |
| INSERT batch · P95 | ms | 16,774 → 12,794 | 0.763× [0.715, 0.802] | 16,050 → 12,643 | 0.783× [0.727, 0.788] | 11,847 |
| INSERT batch · P99 | ms | 17,834 → 13,452 | 0.735× [0.678, 0.981] | 16,773 → 13,131 | 0.780× [0.737, 0.790] | 12,165 |
| INSERT batch · minimo dei campioni | ms | 11,000 → 9,210 | 0.837× [0.742, 0.842] | 11,859 → 9,116 | 0.801× [0.762, 0.803] | 9,803 |
| INSERT batch · massimo dei campioni | ms | 21,778 → 18,615 | 0.855× [0.636, 0.929] | 17,876 → 14,087 | 0.770× [0.640, 1.036] | 13,956 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 13,700 → 11,200 | 0.801× [0.769, 0.819] | 13,739 → 10,985 | 0.781× [0.771, 0.800] | 10,839 |
| INSERT batch, commit e checkpoint · P95 | ms | 16,219 → 12,498 | 0.771× [0.720, 0.806] | 15,723 → 12,388 | 0.788× [0.729, 0.790] | 11,788 |
| INSERT batch, commit e checkpoint · P99 | ms | 17,286 → 12,894 | 0.733× [0.660, 0.994] | 16,220 → 12,839 | 0.788× [0.743, 0.801] | 12,105 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 10,716 → 8,920 | 0.833× [0.735, 0.837] | 11,568 → 8,874 | 0.793× [0.756, 0.797] | 9,759 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 21,498 → 18,313 | 0.852× [0.618, 0.917] | 17,330 → 13,795 | 0.776× [0.635, 1.052] | 13,889 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | µs | 291,812 → 277,896 | 0.952× [0.903, 0.972] | 286,917 → 290,896 | 0.982× [0.975, 1.029] | 58,146 |
| INSERT batch, esecuzione · P95 | µs | 555 → 562,709 | 1.014× [0.978, 1.045] | 552,541 → 559,792 | 1.005× [1.004, 1.020] | 68,250 |
| INSERT batch, esecuzione · P99 | µs | 559,959 → 569,042 | 1.019× [1.007, 1.046] | 562,291 → 568,542 | 1.011× [1.006, 1.044] | 75,375 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 206,625 → 203,541 | 0.979× [0.963, 1.002] | 205,375 → 208,458 | 1.015× [0.978, 1.054] | 22,500 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 571,709 → 586 | 1.025× [0.970, 1.040] | 570,833 → 586,916 | 1.020× [1.002, 1.032] | 76,458 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 14,047 → 14,115 | 1.005× [0.956, 1.051] | 13,733 → 14,083 | 0.991× [0.970, 1.045] | 10,911 |
| UPDATE batch · P95 | ms | 16,396 → 16,458 | 1.004× [0.965, 1.020] | 16,353 → 16,208 | 0.992× [0.935, 0.992] | 11,997 |
| UPDATE batch · P99 | ms | 16,486 → 17,058 | 1.035× [0.981, 1.061] | 16,812 → 16,849 | 1.002× [0.997, 1.002] | 14,917 |
| UPDATE batch · minimo dei campioni | ms | 11,635 → 11,856 | 1.012× [0.998, 1.027] | 11,736 → 11,501 | 0.991× [0.980, 0.993] | 9,774 |
| UPDATE batch · massimo dei campioni | ms | 17,433 → 18,382 | 1.060× [0.981, 1.119] | 19,513 → 17,207 | 0.878× [0.803, 0.995] | 15,922 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,897 → 12,936 | 1.003× [0.978, 1.046] | 12,861 → 13,118 | 0.991× [0.984, 1.022] | 10,874 |
| UPDATE batch, commit e checkpoint · P95 | ms | 14,857 → 14,910 | 1.004× [0.959, 1.020] | 14,806 → 14,626 | 0.988× [0.928, 0.993] | 11,986 |
| UPDATE batch, commit e checkpoint · P99 | ms | 14,949 → 15,527 | 1.039× [0.976, 1.067] | 15,815 → 15,313 | 0.994× [0.952, 1.002] | 14,874 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 10,940 → 10,967 | 1.003× [0.986, 1.032] | 11,048 → 10,589 | 0.991× [0.956, 0.999] | 9,737 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 15,896 → 16,822 | 1.064× [0.979, 1.130] | 18,738 → 15,660 | 0.832× [0.788, 0.992] | 15,890 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 0,905 → 0,919 | 0.994× [0.884, 1.064] | 0,904 → 1,178 | 1.303× [1.031, 1.334] | 0,031 |
| UPDATE batch, esecuzione · P95 | ms | 1,549 → 1,567 | 1.011× [1.010, 1.012] | 1,558 → 1,566 | 1.008× [1.003, 1.012] | 0,041 |
| UPDATE batch, esecuzione · P99 | ms | 1,561 → 1,578 | 1.012× [1.010, 1.012] | 1,570 → 1,583 | 1.012× [1.004, 1.015] | 0,044 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 606,917 → 608,708 | 1.000× [0.998, 1.004] | 608,792 → 607,584 | 0.998× [0.989, 1.006] | 11,292 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 1,581 → 1,582 | 1.001× [0.999, 1.012] | 1,592 → 1,590 | 0.996× [0.978, 1.008] | 0,049 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 10,921 → 10,962 | 0.999× [0.986, 1.007] | 10,898 → 10,937 | 1.000× [0.995, 1.004] | 10,912 |
| DELETE singolo · P95 | ms | 12,728 → 12,845 | 1.000× [0.937, 1.076] | 12,784 → 12,827 | 0.997× [0.946, 1.005] | 11,870 |
| DELETE singolo · P99 | ms | 12,848 → 12,893 | 1.003× [1.003, 1.370] | 14,084 → 13,872 | 1.064× [0.870, 1.078] | 12,917 |
| DELETE singolo · minimo dei campioni | ms | 9,705 → 8,950 | 0.922× [0.901, 0.940] | 9,848 → 8,946 | 0.912× [0.901, 0.913] | 9,892 |
| DELETE singolo · massimo dei campioni | ms | 12,866 → 13,860 | 1.077× [1.001, 1.458] | 17,918 → 15,075 | 0.841× [0.805, 0.848] | 15,056 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,865 → 10,934 | 0.996× [0.986, 1.009] | 10,856 → 10,899 | 0.998× [0.993, 1.004] | 10,899 |
| DELETE singolo, commit e checkpoint · P95 | ms | 12,670 → 12,785 | 1.000× [0.939, 1.075] | 12,720 → 12,687 | 0.998× [0.947, 1.000] | 11,857 |
| DELETE singolo, commit e checkpoint · P99 | ms | 12,782 → 12,856 | 1.006× [1.003, 1.374] | 12,847 → 12,863 | 1.002× [0.962, 1.041] | 12,904 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 9,678 → 8,918 | 0.922× [0.900, 0.938] | 9,814 → 8,923 | 0.914× [0.901, 0.915] | 9,882 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 12,805 → 13,818 | 1.079× [1.001, 1.463] | 17,853 → 15,039 | 0.842× [0.804, 0.845] | 15,047 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | µs | 33,770 → 34,667 | 1.027× [0.835, 1.127] | 35,396 → 38,104 | 1.116× [1.024, 1.585] | 11,208 |
| DELETE singolo, esecuzione · P95 | µs | 61,834 → 61,084 | 0.988× [0.972, 1.013] | 65,250 → 68,042 | 1.044× [1.021, 1.052] | 13,667 |
| DELETE singolo, esecuzione · P99 | µs | 65,125 → 63,791 | 0.985× [0.919, 1.045] | 68,083 → 75,750 | 1.116× [1.098, 1.127] | 16,042 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,250 → 22,666 | 1.015× [0.973, 1.092] | 22,250 → 22,250 | 0.994× [0.980, 1.004] | 4,042 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,068 → 0,064 | 0.973× [0.909, 0.975] | 1,562 → 1,288 | 1.025× [0.646, 1.487] | 0,017 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 10,797 → 11,346 | 1.037× [0.989, 1.058] | 10,756 → 11,082 | 1.015× [0.945, 1.039] | 10,954 |
| INSERT singolo · P95 | ms | 12,581 → 12,571 | 0.988× [0.970, 0.999] | 11,893 → 12,759 | 1.004× [1.001, 1.088] | 11,947 |
| INSERT singolo · P99 | ms | 12,696 → 12,934 | 1.004× [0.995, 1.024] | 12,610 → 14,755 | 1.152× [1.062, 1.284] | 13,962 |
| INSERT singolo · minimo dei campioni | ms | 8,803 → 8,709 | 0.989× [0.985, 1.040] | 8,861 → 8,983 | 0.976× [0.898, 1.039] | 9,841 |
| INSERT singolo · massimo dei campioni | ms | 12,733 → 13,041 | 1.009× [0.941, 1.026] | 12,744 → 19,825 | 1.563× [0.994, 1.577] | 18,912 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,727 → 11,299 | 1.039× [0.992, 1.059] | 10,682 → 11,012 | 1.015× [0.943, 1.041] | 10,938 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,501 → 12,488 | 0.988× [0.973, 0.999] | 11,859 → 12,699 | 1.006× [0.997, 1.087] | 11,928 |
| INSERT singolo, commit e checkpoint · P99 | ms | 12,614 → 12,845 | 1.001× [0.998, 1.023] | 12,526 → 14,686 | 1.149× [1.059, 1.286] | 13,946 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,756 → 8,664 | 0.989× [0.981, 1.038] | 8,815 → 8,902 | 0.976× [0.893, 1.035] | 9,823 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,665 → 12,953 | 1.009× [0.937, 1.024] | 12,688 → 19,732 | 1.567× [0.993, 1.579] | 18,893 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | µs | 49,125 → 52,042 | 0.960× [0.930, 1.104] | 49,833 → 61,062 | 1.219× [1.108, 1.475] | 13,666 |
| INSERT singolo, esecuzione · P95 | µs | 88,833 → 89,875 | 1.005× [1.001, 1.012] | 94,416 → 96,916 | 1.025× [1.022, 1.026] | 17,083 |
| INSERT singolo, esecuzione · P99 | µs | 99,125 → 94,333 | 0.981× [0.939, 1.034] | 98,875 → 105,916 | 1.071× [1.046, 1.104] | 19,125 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 29,834 → 30,625 | 1.025× [0.969, 1.031] | 30,041 → 29,083 | 0.964× [0.954, 1.107] | 5 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 105,625 → 95,042 | 0.923× [0.837, 1.014] | 101,750 → 114,083 | 1.136× [1.054, 1.148] | 22,292 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 11,542 → 11,331 | 0.987× [0.975, 0.989] | 11,426 → 11,178 | 0.964× [0.952, 1.013] | 10,980 |
| UPDATE singolo · P95 | ms | 12,708 → 12,556 | 0.987× [0.967, 0.997] | 12,577 → 12,547 | 0.998× [0.997, 1.005] | 12,054 |
| UPDATE singolo · P99 | ms | 13,182 → 12,683 | 0.960× [0.930, 0.996] | 12,675 → 17,725 | 1.389× [1.003, 1.398] | 17,975 |
| UPDATE singolo · minimo dei campioni | ms | 9,506 → 9,765 | 1.048× [1.027, 1.116] | 9,313 → 9,407 | 0.985× [0.942, 1.109] | 9,941 |
| UPDATE singolo · massimo dei campioni | ms | 14,044 → 12,819 | 0.908× [0.692, 1.038] | 13,137 → 18,756 | 1.259× [1.080, 1.434] | 18,936 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,477 → 11,271 | 0.987× [0.973, 0.990] | 11,353 → 11,113 | 0.964× [0.947, 1.016] | 10,964 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,662 → 12,491 | 0.986× [0.968, 0.995] | 12,514 → 12,463 | 0.996× [0.996, 1.004] | 12,035 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 13,097 → 12,610 | 0.963× [0.928, 0.994] | 12,619 → 17,603 | 1.395× [1.002, 1.395] | 17,957 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,303 → 9,686 | 1.051× [1.041, 1.117] | 9,218 → 9,326 | 0.984× [0.945, 1.110] | 9,914 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 13,917 → 12,704 | 0.913× [0.688, 1.043] | 13,016 → 18,683 | 1.261× [1.079, 1.442] | 18,918 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | µs | 65,062 → 66,104 | 0.964× [0.927, 1.033] | 66,667 → 68,562 | 1.026× [0.993, 1.054] | 15,958 |
| UPDATE singolo, esecuzione · P95 | µs | 126,833 → 118,791 | 0.937× [0.919, 0.946] | 126,166 → 123,709 | 0.980× [0.959, 1.015] | 24,125 |
| UPDATE singolo, esecuzione · P99 | µs | 140,125 → 125,166 | 0.891× [0.866, 0.893] | 137,208 → 143,792 | 1.038× [0.941, 1.064] | 28,292 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 45,333 → 44 | 0.998× [0.909, 1.006] | 44,584 → 44,291 | 1.002× [0.989, 1.006] | 5,917 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 152,791 → 128,875 | 0.863× [0.354, 0.891] | 187,417 → 164,500 | 0.910× [0.680, 1.077] | 29,666 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,297 → 80,734 | 1.000× [0.997, 1.005] | 80,547 → 80,484 | 0.996× [0.994, 1.003] | 0,020 |
| File principale | MiB | 80 → 66,125 | 0.827× [0.827, 0.827] | 80,344 → 66,422 | 0.827× [0.827, 0.827] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,600 → 1,430 | 0.894× [0.894, 0.894] | 1,595 → 1,427 | 0.894× [0.894, 0.894] | 600,800 |
| Potenza media attribuita | W | 0,0572 → 0,0564 | 0.987× [0.913, 1.090] | 0,0554 → 0,0507 | 0.905× [0.808, 0.916] | 0,0057 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 8.516 → 8.089 | 0.948× [0.945, 0.952] | 8.505 → 8.072 | 0.947× [0.946, 0.949] | 7.478 |
| CPU di sistema | ms | 745,659 → 648,056 | 0.869× [0.818, 0.899] | 760,742 → 703,572 | 0.925× [0.900, 0.937] | 308,410 |
| CPU totale | s | 1,475 → 1,466 | 0.997× [0.948, 1.023] | 1,494 → 1,559 | 1.050× [1.029, 1.058] | 0,353 |
| CPU utente | ms | 732,582 → 818,147 | 1.128× [1.081, 1.149] | 745,275 → 863,840 | 1.182× [1.159, 1.183] | 43,993 |
| Occupazione CPU del processo | % | 19,16 → 18,65 | 0.974× [0.967, 1.023] | 19,65 → 19,88 | 1.050× [1.004, 1.072] | 5,44 |
| RSS corrente a fine telemetria | MiB | 9,828 → 9,938 | 1.010× [1.008, 1.016] | 10,109 → 10,234 | 1.012× [0.992, 1.014] | 7,141 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 127,984 → 94,590 | 0.739× [0.739, 0.739] | 128,168 → 94,754 | 0.739× [0.739, 0.739] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 16,671 → 12,178 | 0.739× [0.722, 0.754] | 16,764 → 12,159 | 0.734× [0.721, 0.755] | 1,809 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 438,770 → 443,253 | 1.010× [0.913, 1.068] | 420,958 → 395,201 | 0.887× [0.814, 0.939] | 37,111 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 125 → 132 | 1.048× [1.031, 1.140] | 123 → 143 | 1.171× [1.032, 1.192] | 34 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,828 → 9,938 | 1.010× [1.008, 1.016] | 10,109 → 10,234 | 1.012× [0.992, 1.014] | 7,141 |
| Intervallo wall della telemetria | s | 7,677 → 7,767 | 1.000× [0.980, 1.024] | 7,646 → 7,793 | 1.007× [0.979, 1.025] | 6,486 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 63,70 → 79,91 | 1.254× [1.230, 1.320] | 63,51 → 80,51 | 1.245× [1.243, 1.284] | 85,58 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 142,98 → 1.264,03 | 8.841× [8.115, 9.042] | 141,43 → 1.080,31 | 7.638× [7.373, 7.713] | 48.894,73 |
| DELETE batch · frequenza di servizio | op/s | 43,45 → 74,54 | 1.715× [1.665, 1.792] | 44,08 → 74,92 | 1.687× [1.674, 1.724] | 85,42 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 45,71 → 90,88 | 1.972× [1.934, 2.086] | 45,76 → 93,62 | 2.033× [1.875, 2.102] | 84,31 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.999,57 → 3.647,75 | 0.923× [0.835, 0.979] | 4.212,60 → 3.430,68 | 0.821× [0.812, 0.824] | 16.946,77 |
| INSERT batch · frequenza di servizio | op/s | 45,20 → 88,63 | 1.944× [1.910, 2.060] | 45,27 → 91,13 | 2.001× [1.849, 2.069] | 83,88 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 77,52 → 77,21 | 1.022× [0.976, 1.027] | 77,04 → 74,70 | 0.959× [0.954, 0.987] | 86,71 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.403,36 → 1.078,79 | 0.782× [0.716, 0.813] | 1.510,44 → 1.087,54 | 0.720× [0.682, 0.753] | 26.672,68 |
| UPDATE batch · frequenza di servizio | op/s | 73,53 → 72,32 | 1.005× [0.963, 1.009] | 73,27 → 69,72 | 0.944× [0.936, 0.972] | 86,41 |
| Consolidamento | ms | 0 → 0 | — | 19,803 → 18,178 | 0.918× [0.762, 0.949] | 0 |
| Commit in preparazione | ms | 16,720 → 16,730 | 1.057× [0.839, 1.190] | 16,538 → 15,715 | 0.941× [0.935, 0.951] | 9,257 |
| Caricamento in preparazione | ms | 3,605 → 3,533 | 1.006× [0.971, 1.010] | 3,600 → 3,526 | 0.961× [0.723, 1.019] | 4,789 |
| Preparazione | ms | 39,105 → 41,634 | 1.096× [0.984, 1.134] | 62,961 → 56,796 | 0.902× [0.889, 0.962] | 23,757 |
| Apertura e schema in preparazione | ms | 19,152 → 21,542 | 1.118× [1.116, 1.147] | 22,580 → 21,541 | 0.954× [0.890, 0.986] | 9,729 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 93,36 → 94,32 | 1.010× [0.965, 1.013] | 91,55 → 89,66 | 0.984× [0.979, 1.002] | 84,42 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 41.439,96 → 26.597,09 | 0.642× [0.616, 0.722] | 3.394,84 → 3.383,09 | 0.997× [0.963, 1.171] | 83.945,44 |
| DELETE singolo · frequenza di servizio | op/s | 93,15 → 93,98 | 1.009× [0.964, 1.012] | 89,15 → 87,35 | 0.983× [0.980, 1.006] | 84,32 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 85,52 → 91,82 | 1.060× [1.007, 1.075] | 86,10 → 93,20 | 1.072× [1.016, 1.087] | 85,71 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 31.229,80 → 19.906,28 | 0.643× [0.623, 0.747] | 30.739,44 → 20.174,00 | 0.638× [0.604, 0.727] | 72.815,98 |
| INSERT singolo · frequenza di servizio | op/s | 85,29 → 91,39 | 1.059× [1.005, 1.073] | 85,85 → 92,81 | 1.070× [1.014, 1.085] | 85,59 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 87,12 → 88,10 | 1.017× [1.004, 1.052] | 86,40 → 84,46 | 1.002× [0.937, 1.007] | 84,86 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 19.891,39 → 15.814,45 | 0.771× [0.674, 0.841] | 19.253,15 → 14.706,30 | 0.764× [0.721, 0.774] | 45.666,48 |
| UPDATE singolo · frequenza di servizio | op/s | 86,73 → 87,63 | 1.016× [1.003, 1.050] | 86,01 → 83,99 | 1.001× [0.935, 1.006] | 84,70 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 22,840 → 13,388 | 0.578× [0.548, 0.604] | 22,518 → 13,062 | 0.580× [0.576, 0.606] | 11,931 |
| DELETE batch · P95 | ms | 24,250 → 15,152 | 0.611× [0.600, 0.683] | 23,455 → 15,832 | 0.675× [0.653, 0.677] | 12,953 |
| DELETE batch · minimo dei campioni | ms | 21,295 → 11,024 | 0.518× [0.470, 0.563] | 21,271 → 10,982 | 0.509× [0.498, 0.538] | 10,972 |
| DELETE batch · massimo dei campioni | ms | 24,322 → 16,703 | 0.651× [0.616, 0.805] | 24,357 → 16,346 | 0.675× [0.628, 0.691] | 12,977 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 15,745 → 12,523 | 0.793× [0.751, 0.818] | 15,690 → 12,434 | 0.796× [0.792, 0.830] | 11,908 |
| DELETE batch, commit e checkpoint · P95 | ms | 17,173 → 14,228 | 0.798× [0.773, 0.875] | 16,651 → 14,346 | 0.861× [0.840, 0.881] | 12,927 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 14,058 → 10,373 | 0.742× [0.658, 0.803] | 14,366 → 10,314 | 0.703× [0.684, 0.773] | 10,946 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 17,240 → 15,181 | 0.833× [0.759, 1.062] | 17,224 → 14,853 | 0.877× [0.833, 0.887] | 12,954 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | ms | 6,905 → 0,702 | 0.102× [0.094, 0.110] | 7,053 → 0,816 | 0.114× [0.097, 0.116] | 0,021 |
| DELETE batch, esecuzione · P95 | ms | 7,697 → 1,484 | 0.195× [0.176, 0.196] | 7,314 → 1,492 | 0.204× [0.189, 0.205] | 0,025 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 6,687 → 0,582 | 0.087× [0.083, 0.087] | 6,879 → 0,586 | 0.086× [0.084, 0.087] | 0,009 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 7,799 → 1,521 | 0.191× [0.182, 0.195] | 7,330 → 1,497 | 0.204× [0.188, 0.205] | 0,026 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 22,070 → 11,353 | 0.524× [0.490, 0.525] | 22,345 → 11,203 | 0.507× [0.484, 0.539] | 11,935 |
| INSERT batch · P95 | ms | 24,410 → 12,776 | 0.527× [0.481, 0.544] | 23,561 → 12,825 | 0.544× [0.515, 0.548] | 12,971 |
| INSERT batch · minimo dei campioni | ms | 19,771 → 9,859 | 0.499× [0.448, 0.558] | 20,517 → 8,980 | 0.436× [0.406, 0.541] | 11,774 |
| INSERT batch · massimo dei campioni | ms | 24,447 → 12,964 | 0.508× [0.489, 0.533] | 23,572 → 12,971 | 0.550× [0.519, 0.554] | 15,908 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 21,827 → 11,069 | 0.516× [0.483, 0.518] | 22,091 → 10,970 | 0.502× [0.476, 0.534] | 11,870 |
| INSERT batch, commit e checkpoint · P95 | ms | 24,144 → 12,490 | 0.520× [0.472, 0.537] | 23,284 → 12,476 | 0.536× [0.506, 0.541] | 12,909 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 19,563 → 9,598 | 0.491× [0.443, 0.550] | 20,267 → 8,730 | 0.428× [0.401, 0.531] | 11,730 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 24,157 → 12,673 | 0.503× [0.483, 0.527] | 23,307 → 12,675 | 0.544× [0.510, 0.549] | 15,841 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | µs | 243,646 → 277,750 | 1.140× [1.010, 1.179] | 239,104 → 280,438 | 1.173× [1.103, 1.231] | 60,979 |
| INSERT batch, esecuzione · P95 | µs | 288,875 → 347,084 | 1.230× [1.141, 1.391] | 253,334 → 409,916 | 1.415× [1.396, 1.632] | 72,542 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 210 → 206,750 | 0.984× [0.978, 0.997] | 207,166 → 204,250 | 0.990× [0.984, 1.026] | 28,708 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 289,458 → 401,875 | 1.435× [1.165, 1.558] | 289,375 → 554,625 | 1.917× [1.844, 2.259] | 74,417 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 13,617 → 13,473 | 0.989× [0.976, 1.017] | 13,372 → 14,053 | 1.057× [1.035, 1.062] | 11,953 |
| UPDATE batch · P95 | ms | 14,490 → 15,375 | 1.073× [1.052, 1.089] | 14,439 → 17,131 | 1.203× [1.108, 1.227] | 11,998 |
| UPDATE batch · minimo dei campioni | ms | 12,248 → 11,770 | 0.975× [0.958, 1.027] | 12,379 → 12,459 | 0.996× [0.989, 1.016] | 9,967 |
| UPDATE batch · massimo dei campioni | ms | 15,138 → 16,013 | 1.058× [0.809, 1.073] | 14,915 → 17,322 | 1.194× [0.873, 1.444] | 12,005 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,922 → 12,777 | 0.989× [0.963, 1.008] | 12,662 → 13,174 | 1.043× [1.021, 1.056] | 11,901 |
| UPDATE batch, commit e checkpoint · P95 | ms | 13,877 → 14,012 | 1.016× [1.010, 1.045] | 13,826 → 15,589 | 1.144× [1.046, 1.171] | 11,965 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 11,540 → 11,159 | 0.969× [0.963, 1.037] | 11,702 → 11,731 | 0.989× [0.986, 1.017] | 9,921 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 14,250 → 14,464 | 1.007× [0.755, 1.015] | 14,076 → 15,775 | 1.136× [0.824, 1.474] | 11,966 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | µs | 707,646 → 790,812 | 1.143× [1.005, 1.165] | 635,542 → 791,083 | 1.240× [1.133, 1.273] | 36,083 |
| UPDATE batch, esecuzione · P95 | ms | 0,838 → 1,549 | 1.836× [1.832, 2.171] | 0,711 → 1,546 | 2.168× [2.157, 2.177] | 0,053 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 609,959 → 610,750 | 1.001× [0.992, 1.023] | 605,875 → 619,875 | 1.023× [1.019, 1.033] | 16,750 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 0,850 → 1,553 | 1.816× [1.749, 2.119] | 0,718 → 1,552 | 2.163× [1.845, 2.177] | 0,056 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 10,955 → 10,852 | 0.991× [0.916, 1.075] | 10,901 → 10,915 | 1.001× [0.998, 1.076] | 11,955 |
| DELETE singolo · P95 | ms | 11,917 → 12,773 | 1.072× [1.002, 1.079] | 11,960 → 12,813 | 0.998× [0.997, 1.077] | 12,078 |
| DELETE singolo · minimo dei campioni | ms | 8,973 → 8,936 | 0.993× [0.901, 1.098] | 9,911 → 8,848 | 0.903× [0.893, 0.988] | 10,923 |
| DELETE singolo · massimo dei campioni | ms | 11,962 → 13,795 | 1.076× [0.774, 1.243] | 21,221 → 21,176 | 0.996× [0.909, 1.044] | 12,208 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,932 → 10,818 | 0.990× [0.915, 1.075] | 10,877 → 10,883 | 1.001× [0.997, 1.076] | 11,942 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,891 → 12,716 | 1.069× [1.001, 1.078] | 11,937 → 12,755 | 0.996× [0.996, 1.074] | 12,069 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,948 → 8,905 | 0.992× [0.900, 1.097] | 9,886 → 8,815 | 0.903× [0.892, 0.986] | 10,914 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 11,937 → 13,737 | 1.073× [0.772, 1.243] | 15,084 → 15,936 | 1.007× [0.950, 1.060] | 12,197 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | µs | 22,521 → 30,708 | 1.362× [1.343, 1.364] | 22,584 → 31,333 | 1.342× [1.342, 1.404] | 11,812 |
| DELETE singolo, esecuzione · P95 | µs | 28,708 → 59,958 | 1.974× [1.862, 2.347] | 27,416 → 61,125 | 2.230× [2.018, 2.297] | 16,792 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 21,333 → 21,375 | 1.018× [1.000, 1.190] | 21,375 → 21,875 | 1.023× [0.979, 1.063] | 5,292 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,029 → 0,066 | 1.959× [1.899, 2.352] | 5,437 → 5,240 | 0.964× [0.815, 0.999] | 0,019 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 11,405 → 10,939 | 0.961× [0.911, 0.972] | 11,393 → 10,923 | 0.954× [0.928, 0.970] | 11,959 |
| INSERT singolo · P95 | ms | 12,347 → 12,487 | 1.009× [0.976, 1.020] | 12,340 → 12,625 | 1.023× [0.964, 1.024] | 12,099 |
| INSERT singolo · minimo dei campioni | ms | 10,283 → 9,325 | 0.907× [0.888, 0.950] | 10,369 → 9,193 | 0.885× [0.849, 0.993] | 10,882 |
| INSERT singolo · massimo dei campioni | ms | 12,382 → 12,972 | 1.025× [0.755, 1.413] | 12,395 → 12,736 | 1.031× [0.963, 1.443] | 14,998 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 11,372 → 10,889 | 0.959× [0.911, 0.968] | 11,362 → 10,875 | 0.953× [0.925, 0.966] | 11,945 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,316 → 12,438 | 1.008× [0.975, 1.017] | 12,308 → 12,536 | 1.020× [0.963, 1.022] | 12,084 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 10,246 → 9,295 | 0.907× [0.888, 0.948] | 10,338 → 9,159 | 0.885× [0.847, 0.991] | 10,863 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,349 → 12,887 | 1.024× [0.752, 1.413] | 12,362 → 12,644 | 1.026× [0.963, 1.444] | 14,977 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | µs | 30,979 → 45,438 | 1.465× [1.339, 1.528] | 31,376 → 46,770 | 1.490× [1.382, 1.531] | 13,875 |
| INSERT singolo, esecuzione · P95 | µs | 37,292 → 84,833 | 2.225× [1.539, 2.287] | 39,333 → 88,125 | 2.240× [1.564, 2.304] | 17,625 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 28,208 → 29,292 | 1.038× [1.000, 1.250] | 28,458 → 30,667 | 1.060× [1.019, 1.119] | 5,791 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 40,750 → 88,833 | 2.021× [1.868, 2.343] | 43,792 → 90,917 | 2.076× [2.067, 2.109] | 19,250 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 11,275 → 11,478 | 1.023× [0.962, 1.023] | 11,929 → 11,585 | 0.971× [0.961, 1.066] | 11,941 |
| UPDATE singolo · P95 | ms | 12,394 → 12,512 | 1.010× [0.947, 1.019] | 12,192 → 12,430 | 1.012× [0.964, 1.057] | 11,994 |
| UPDATE singolo · minimo dei campioni | ms | 10,064 → 9,866 | 1.003× [0.929, 1.091] | 10,152 → 10,603 | 1.052× [0.899, 1.063] | 10,954 |
| UPDATE singolo · massimo dei campioni | ms | 15,179 → 12,588 | 0.829× [0.829, 0.981] | 12,905 → 13,060 | 1.061× [0.961, 1.765] | 12,022 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,229 → 11,424 | 1.022× [0.959, 1.023] | 11,879 → 11,512 | 0.969× [0.956, 1.064] | 11,925 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,344 → 12,446 | 1.008× [0.945, 1.018] | 12,133 → 12,382 | 1.006× [0.964, 1.056] | 11,987 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 10,015 → 9,807 | 1.002× [0.927, 1.092] | 10,109 → 10,538 | 1.051× [0.896, 1.061] | 10,939 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 15,121 → 12,494 | 0.825× [0.824, 0.982] | 12,861 → 12,997 | 1.060× [0.961, 1.766] | 12,005 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | µs | 46,209 → 61,521 | 1.360× [1.203, 1.438] | 46 → 63,750 | 1.386× [1.363, 1.392] | 19,292 |
| UPDATE singolo, esecuzione · P95 | µs | 53,875 → 78,833 | 1.568× [1.386, 1.810] | 56,958 → 119,708 | 2.008× [1.617, 2.102] | 44,875 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 43,917 → 45,375 | 1.062× [1.009, 1.193] | 43,375 → 45,333 | 1.041× [1.009, 1.045] | 7,292 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 108,292 → 115,584 | 1.087× [0.995, 1.177] | 147,375 → 154,333 | 1.047× [1.023, 1.049] | 49,791 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 44,812 → 14,531 | 0.324× [0.318, 0.334] | 46,656 → 16,609 | 0.356× [0.346, 0.360] | 0,133 |
| File principale | MiB | 44,109 → 14,141 | 0.321× [0.321, 0.321] | 46,047 → 15,859 | 0.344× [0.344, 0.344] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,337 → 1,345 | 0.576× [0.576, 0.576] | 2,284 → 1,332 | 0.583× [0.583, 0.583] | 26,088 |
| Potenza media attribuita | W | 0,3620 → 0,0967 | 0.273× [0.223, 0.317] | 0,3798 → 0,1020 | 0.277× [0.224, 0.291] | 0,0071 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.773 → 1.608 | 0.906× [0.905, 0.917] | 1.777 → 1.611 | 0.904× [0.902, 0.908] | 1.550 |
| CPU di sistema | ms | 149,276 → 101,582 | 0.669× [0.621, 0.728] | 149,673 → 103,086 | 0.690× [0.687, 0.738] | 65,664 |
| CPU totale | ms | 605,119 → 358,528 | 0.589× [0.537, 0.625] | 604,206 → 362,630 | 0.600× [0.591, 0.658] | 79,298 |
| CPU utente | ms | 455,843 → 256,946 | 0.562× [0.509, 0.591] | 454,121 → 260,127 | 0.572× [0.560, 0.631] | 13,634 |
| Occupazione CPU del processo | % | 30,70 → 21,40 | 0.699× [0.676, 0.763] | 30,66 → 22,52 | 0.734× [0.721, 0.761] | 5,52 |
| RSS corrente a fine telemetria | MiB | 12,234 → 11,844 | 0.969× [0.967, 0.994] | 12,422 → 12,266 | 0.987× [0.934, 1.008] | 8,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 103,062 → 19,020 | 0.185× [0.185, 0.185] | 105,176 → 21,117 | 0.201× [0.201, 0.201] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 52,638 → 11,872 | 0.226× [0.219, 0.232] | 53,573 → 13,051 | 0.245× [0.232, 0.245] | 2,422 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 708,806 → 161,947 | 0.230× [0.183, 0.252] | 745,704 → 164,976 | 0.226× [0.194, 0.238] | 10,163 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 197 → 173 | 0.873× [0.869, 0.995] | 142 → 181 | 1.302× [0.961, 1.380] | 125 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 12,234 → 11,844 | 0.969× [0.967, 0.994] | 12,422 → 12,266 | 0.987× [0.934, 1.008] | 8,672 |
| Intervallo wall della telemetria | s | 1,958 → 1,602 | 0.818× [0.794, 0.842] | 1,963 → 1,618 | 0.819× [0.818, 0.865] | 1,431 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 19,55 → 76,96 | 3.922× [3.628, 4.432] | 19,02 → 79,10 | 4.159× [4.116, 4.194] | 83,44 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 16,32 → 1.607,86 | 98.521× [98.002, 105.861] | 15,69 → 1.628,33 | 104.345× [103.796, 107.749] | 95.745,70 |
| DELETE batch · frequenza di servizio | op/s | 8,89 → 73,45 | 8.227× [7.940, 9.377] | 8,60 → 75,44 | 8.866× [8.774, 8.914] | 83,36 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 9,60 → 83,84 | 8.592× [7.764, 8.991] | 9,74 → 86,52 | 8.833× [8.349, 9.064] | 83,98 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 4.434,87 → 4.398,56 | 0.997× [0.982, 1.006] | 4.354,40 → 4.495,22 | 1.032× [1.004, 1.041] | 29.605,36 |
| INSERT batch · frequenza di servizio | op/s | 9,58 → 82,30 | 8.453× [7.651, 8.836] | 9,72 → 84,89 | 8.686× [8.217, 8.911] | 83,68 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 75,54 → 76,65 | 1.003× [1.000, 1.181] | 81,43 → 78,89 | 0.969× [0.934, 1.026] | 83,67 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.585,45 → 1.548,22 | 0.986× [0.975, 0.998] | 1.568,49 → 1.574,63 | 1.008× [1.003, 1.016] | 47.524,75 |
| UPDATE batch · frequenza di servizio | op/s | 72,07 → 73,03 | 1.002× [0.999, 1.171] | 77,41 → 75,15 | 0.971× [0.937, 1.025] | 83,42 |
| Consolidamento | ms | 0 → 0 | — | 85,764 → 69,973 | 0.819× [0.798, 0.890] | 0 |
| Commit in preparazione | ms | 51,806 → 51,613 | 0.950× [0.939, 0.998] | 51,861 → 51,843 | 1.000× [0.960, 1.059] | 13,175 |
| Caricamento in preparazione | ms | 21,046 → 21,147 | 0.996× [0.973, 1.023] | 21,216 → 21,210 | 1.005× [0.995, 1.047] | 48,787 |
| Preparazione | ms | 94,341 → 92,767 | 0.978× [0.943, 0.986] | 178,473 → 165,173 | 0.926× [0.906, 0.970] | 71,444 |
| Apertura e schema in preparazione | ms | 21,016 → 20,896 | 0.948× [0.899, 1.036] | 19,622 → 22,011 | 1.082× [1.036, 1.125] | 9,481 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 91,68 → 86,49 | 0.943× [0.898, 1.034] | 40,12 → 40,25 | 1.003× [1.002, 1.051] | 83,55 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 36.162,88 → 40.495,12 | 1.133× [0.861, 1.138] | 64,06 → 65,95 | 1.029× [1.029, 1.032] | 110.257,64 |
| DELETE singolo · frequenza di servizio | op/s | 91,44 → 86,30 | 0.944× [0.898, 1.035] | 24,67 → 24,99 | 1.013× [1.013, 1.043] | 83,49 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 87,70 → 86,02 | 0.952× [0.932, 1.061] | 86,81 → 89,45 | 1.049× [0.966, 1.076] | 88,34 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 22.058,82 → 25.378,78 | 1.172× [0.922, 1.175] | 21.058,84 → 24.708,24 | 1.166× [0.974, 1.272] | 165.892,50 |
| INSERT singolo · frequenza di servizio | op/s | 87,35 → 85,73 | 0.953× [0.932, 1.061] | 86,45 → 89,13 | 1.048× [0.967, 1.077] | 88,29 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 86,22 → 88,40 | 1.036× [0.952, 1.088] | 86,02 → 85,45 | 0.985× [0.975, 1.042] | 86,12 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 10.789,78 → 11.283,46 | 1.075× [0.989, 1.182] | 8.991,00 → 9.958,47 | 1.078× [1.074, 1.226] | 104.191,99 |
| UPDATE singolo · frequenza di servizio | op/s | 85,52 → 87,67 | 1.037× [0.953, 1.087] | 85,11 → 84,72 | 0.987× [0.976, 1.043] | 86,04 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 112,489 → 13,619 | 0.121× [0.109, 0.128] | 116,940 → 13,625 | 0.114× [0.110, 0.119] | 11,970 |
| DELETE batch · minimo dei campioni | ms | 108,015 → 12,516 | 0.117× [0.103, 0.125] | 115,569 → 12,039 | 0.103× [0.103, 0.116] | 11,917 |
| DELETE batch · massimo dei campioni | ms | 116,810 → 13,890 | 0.119× [0.107, 0.133] | 117,931 → 13,988 | 0.120× [0.110, 0.121] | 12,020 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 51,456 → 12,992 | 0.252× [0.232, 0.281] | 52,964 → 13,005 | 0.245× [0.234, 0.250] | 11,962 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 47,663 → 11,906 | 0.262× [0.215, 0.270] | 51,658 → 11,427 | 0.221× [0.219, 0.252] | 11,901 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 53,965 → 13,276 | 0.244× [0.229, 0.284] | 53,503 → 13,375 | 0.252× [0.231, 0.262] | 12,009 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | ms | 61,114 → 0,613 | 0.010× [0.009423, 0.010] | 64,294 → 0,613 | 0.009486× [0.009315, 0.009633] | 0,008 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 60,351 → 0,610 | 0.010× [0.009663, 0.010] | 62,604 → 0,612 | 0.009755× [0.009347, 0.00977] | 0,007 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 62,440 → 0,627 | 0.010× [0.009265, 0.010] | 64,981 → 0,618 | 0.009504× [0.009183, 0.009515] | 0,015 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 104,281 → 12,744 | 0.121× [0.110, 0.124] | 102,634 → 11,966 | 0.116× [0.115, 0.124] | 11,960 |
| INSERT batch · minimo dei campioni | ms | 103,381 → 11,240 | 0.108× [0.108, 0.112] | 101,760 → 11,669 | 0.116× [0.107, 0.117] | 11,901 |
| INSERT batch · massimo dei campioni | ms | 105,200 → 12,864 | 0.123× [0.121, 0.158] | 104,227 → 12,037 | 0.114× [0.114, 0.124] | 12,003 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 104,049 → 12,510 | 0.119× [0.108, 0.122] | 102,402 → 11,749 | 0.114× [0.114, 0.122] | 11,919 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 103,152 → 11,017 | 0.106× [0.106, 0.110] | 101,541 → 11,448 | 0.114× [0.105, 0.115] | 11,851 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 104,976 → 12,639 | 0.121× [0.119, 0.157] | 103,996 → 11,814 | 0.112× [0.112, 0.122] | 11,977 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | µs | 223,916 → 226,958 | 1.012× [0.990, 1.018] | 228,500 → 222,375 | 0.981× [0.962, 0.984] | 25,792 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 221,458 → 221,792 | 1.002× [0.983, 1.009] | 224,375 → 220,458 | 0.968× [0.965, 1.020] | 23,333 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 229,541 → 233,291 | 1.016× [0.988, 1.027] | 234,958 → 227,750 | 0.957× [0.955, 0.985] | 47,916 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 13,702 → 13,145 | 0.989× [0.904, 0.998] | 12,801 → 13,395 | 1.050× [0.950, 1.082] | 11,987 |
| UPDATE batch · minimo dei campioni | ms | 13,396 → 12,995 | 0.987× [0.960, 1.019] | 12,235 → 12,990 | 1.065× [0.984, 1.071] | 11,945 |
| UPDATE batch · massimo dei campioni | ms | 14,525 → 14,765 | 0.985× [0.746, 1.017] | 13,765 → 14,031 | 0.991× [0.980, 1.048] | 12,005 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 13,055 → 12,521 | 0.988× [0.900, 0.998] | 12,173 → 12,768 | 1.052× [0.948, 1.087] | 11,960 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 12,764 → 12,340 | 0.986× [0.956, 1.019] | 11,574 → 12,334 | 1.072× [0.984, 1.076] | 11,878 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 13,894 → 14,106 | 0.985× [0.736, 1.015] | 13,136 → 13,408 | 0.990× [0.978, 1.052] | 11,990 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | µs | 629,709 → 646,083 | 1.021× [1.007, 1.040] | 628 → 627,083 | 0.999× [0.973, 1.000] | 15 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 627,542 → 628,416 | 1.005× [0.995, 1.016] | 625,125 → 624,917 | 1.001× [0.993, 1.010] | 13,958 |
| UPDATE batch, esecuzione · massimo dei campioni | µs | 647,125 → 657,542 | 1.016× [0.983, 1.044] | 660,625 → 654,375 | 0.987× [0.970, 0.992] | 35,291 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 10,910 → 11,878 | 1.089× [0.927, 1.167] | 11,857 → 11,874 | 0.997× [0.923, 1.011] | 11,970 |
| DELETE singolo · minimo dei campioni | ms | 10,016 → 10,907 | 0.998× [0.989, 1.092] | 10,022 → 10,012 | 0.989× [0.925, 1.191] | 11,959 |
| DELETE singolo · massimo dei campioni | ms | 10,996 → 11,951 | 1.006× [0.985, 1.173] | 99,664 → 97,772 | 0.967× [0.964, 0.986] | 12,021 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,882 → 11,850 | 1.089× [0.927, 1.167] | 11,832 → 11,851 | 0.997× [0.923, 1.011] | 11,965 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 9,989 → 10,884 | 0.998× [0.989, 1.092] | 9,996 → 9,989 | 0.989× [0.925, 1.192] | 11,941 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 10,968 → 11,925 | 1.006× [0.985, 1.173] | 52,886 → 51,905 | 0.963× [0.959, 0.998] | 12,015 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | µs | 26,125 → 25,041 | 0.922× [0.877, 1.150] | 25,500 → 23,333 | 0.899× [0.897, 0.916] | 5,584 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 25,250 → 22,917 | 0.879× [0.853, 0.975] | 24,875 → 22,917 | 0.918× [0.918, 0.942] | 4,125 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,030 → 0,029 | 0.912× [0.841, 1.331] | 46,777 → 45,443 | 0.971× [0.969, 0.972] | 0,018 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 11,390 → 11,540 | 1.063× [0.968, 1.099] | 11,804 → 10,988 | 0.941× [0.907, 1.000] | 11,908 |
| INSERT singolo · minimo dei campioni | ms | 10,966 → 10,616 | 0.980× [0.906, 1.136] | 10,547 → 10,951 | 1.015× [0.960, 1.057] | 10,082 |
| INSERT singolo · massimo dei campioni | ms | 11,988 → 12,839 | 0.997× [0.952, 1.101] | 12,249 → 11,721 | 0.922× [0.915, 1.047] | 11,984 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 11,338 → 11,495 | 1.063× [0.969, 1.099] | 11,747 → 10,940 | 0.940× [0.907, 1.001] | 11,902 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 10,926 → 10,574 | 0.980× [0.905, 1.136] | 10,503 → 10,913 | 1.015× [0.961, 1.057] | 10,075 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 11,942 → 12,805 | 0.996× [0.952, 1.103] | 12,203 → 11,684 | 0.922× [0.915, 1.048] | 11,976 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | µs | 43,458 → 41,042 | 0.944× [0.849, 1.142] | 46,375 → 37,250 | 0.785× [0.759, 0.923] | 6,125 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 39,042 → 32,792 | 0.840× [0.819, 0.935] | 42,750 → 36,833 | 0.869× [0.785, 1.020] | 5,334 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 52,208 → 45,250 | 0.867× [0.800, 1.144] | 50,958 → 46,792 | 0.918× [0.812, 1.133] | 7,042 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 11,768 → 11,452 | 0.928× [0.917, 1.048] | 11,848 → 11,580 | 0.992× [0.963, 1.004] | 11,899 |
| UPDATE singolo · minimo dei campioni | ms | 11,114 → 11,144 | 0.937× [0.920, 1.017] | 11,107 → 11,383 | 1.023× [1.012, 1.025] | 11,041 |
| UPDATE singolo · massimo dei campioni | ms | 12,267 → 12,759 | 1.041× [0.907, 1.079] | 11,955 → 12,613 | 1.022× [0.905, 1.056] | 12,010 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,619 → 11,384 | 0.926× [0.915, 1.050] | 11,686 → 11,530 | 0.995× [0.966, 1.013] | 11,892 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 11,035 → 11,096 | 0.939× [0.921, 1.020] | 11,034 → 11,334 | 1.024× [1.002, 1.027] | 11,034 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,192 → 12,634 | 1.042× [0.905, 1.081] | 11,796 → 12,412 | 1.030× [0.903, 1.053] | 12,002 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | µs | 73,875 → 55,834 | 0.756× [0.715, 1.038] | 81,750 → 52,917 | 0.606× [0.595, 0.772] | 7,584 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 62,875 → 49,292 | 0.793× [0.781, 0.825] | 72,292 → 48,750 | 0.649× [0.633, 0.726] | 6,708 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 148,875 → 160,750 | 1.068× [0.949, 1.080] | 186,916 → 199,417 | 1.067× [0.973, 1.234] | 14,709 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 55,422 → 9,766 | 0.176× [0.176, 0.176] | 80,750 → 25,828 | 0.320× [0.320, 0.320] | 1,195 |
| File principale | MiB | 55,094 → 9,766 | 0.177× [0.177, 0.177] | 73,094 → 25,828 | 0.353× [0.353, 0.353] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,044 → 0,314 | 0.103× [0.103, 0.103] | 2,670 → 1,181 | 0.442× [0.442, 0.442] | 0,399 |
| Potenza media attribuita | W | 1,0073 → 0,6766 | 0.672× [0.645, 0.712] | 1,0167 → 0,7712 | 0.757× [0.742, 0.781] | 0,0439 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 554 → 241 | 0.435× [0.427, 0.451] | 604 → 288 | 0.472× [0.455, 0.477] | 222 |
| CPU di sistema | ms | 115,689 → 20,743 | 0.179× [0.179, 0.213] | 138,727 → 39,802 | 0.280× [0.270, 0.301] | 8,208 |
| CPU totale | ms | 705,325 → 177,796 | 0.255× [0.248, 0.255] | 799,461 → 255,986 | 0.322× [0.320, 0.323] | 28,877 |
| CPU utente | ms | 589,252 → 156,283 | 0.263× [0.262, 0.269] | 653,873 → 216,123 | 0.331× [0.323, 0.335] | 20,669 |
| Occupazione CPU del processo | % | 74,24 → 46,95 | 0.632× [0.621, 0.650] | 75,81 → 55,66 | 0.737× [0.721, 0.739] | 12,31 |
| RSS corrente a fine telemetria | MiB | 25,719 → 25,812 | 1.004× [0.998, 1.005] | 25,922 → 25,938 | 1.001× [0.999, 1.001] | 23,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 167,719 → 3,066 | 0.018× [0.018, 0.018] | 195,180 → 30,516 | 0.156× [0.156, 0.156] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 176,584 → 8,007 | 0.045× [0.045, 0.048] | 185,879 → 66,353 | 0.359× [0.349, 0.360] | 2,032 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 0,957 → 0,259 | 0.271× [0.265, 0.272] | 1,065 → 0,354 | 0.333× [0.330, 0.339] | 0,010 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 803 → 807 | 1.007× [0.998, 1.009] | 796 → 802 | 1.006× [1.003, 1.010] | 991 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,719 → 25,812 | 1.004× [0.998, 1.005] | 25,922 → 25,938 | 1.001× [0.999, 1.001] | 23,625 |
| Intervallo wall della telemetria | s | 0,950 → 0,383 | 0.403× [0.382, 0.411] | 1,050 → 0,460 | 0.435× [0.434, 0.448] | 0,235 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 6,715 |
| Preparazione e interruzione del processo figlio | ms | 40,711 → 38,662 | 0.974× [0.950, 1.012] | 52,157 → 55,480 | 1.064× [1.035, 1.072] | 26,698 |
| Riapertura | µs | 265,583 → 270,500 | 1.028× [1.006, 1.037] | 267,708 → 281,416 | 0.997× [0.984, 1.105] | 565,792 |
| Preparazione | ms | 40,711 → 38,662 | 0.974× [0.950, 1.012] | 52,157 → 55,480 | 1.064× [1.035, 1.072] | 26,698 |
| Verifica dei risultati | µs | 274,958 → 273 | 1.007× [0.794, 1.012] | 355,042 → 355,542 | 1.001× [0.936, 1.035] | 186,542 |
| Durata totale del recupero nel processo padre | ms | 0,553 → 0,564 | 1.008× [0.900, 1.026] | 0,638 → 0,640 | 1.024× [0.960, 1.045] | 7,681 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 640 → 592 | 0.925× [0.925, 0.925] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 640 → 592 | 0.925× [0.925, 0.925] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 640 → 592 | 0.925× [0.925, 0.925] | 20 |
| Picco RSS | MiB | 6,859 → 6,891 | 1.007× [1.002, 1.007] | 7,031 → 7,062 | 1.004× [0.998, 1.007] | 6,703 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,1257 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 308 → 313 | 1.016× [0.822, 1.026] | 350 → 346 | 1.012× [0.953, 1.023] | 736 |
| CPU totale | ms | 0,562 → 0,573 | 1.004× [0.902, 1.029] | 0,647 → 0,646 | 1.021× [0.961, 1.048] | 1,060 |
| CPU utente | µs | 252 → 258 | 1.024× [0.977, 1.044] | 297 → 303 | 1.031× [0.970, 1.077] | 323 |
| Occupazione CPU del processo | % | 101,36 → 101,32 | 1.002× [0.996, 1.002] | 101,35 → 101,44 | 1.001× [0.996, 1.003] | 13,80 |
| RSS corrente a fine telemetria | MiB | 6,859 → 6,891 | 1.007× [1.002, 1.007] | 7,031 → 7,062 | 1.004× [0.998, 1.007] | 6,688 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 2,034 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 8,137 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 0 → 0 | — | 0 → 0 | — | 970,224 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 93 → 94 | 1.000× [1.000, 1.022] | 104 → 105 | 1.000× [1.000, 1.019] | 85 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,859 → 6,891 | 1.007× [1.002, 1.007] | 7,031 → 7,062 | 1.004× [0.998, 1.007] | 6,703 |
| Intervallo wall della telemetria | ms | 0,553 → 0,564 | 1.008× [0.900, 1.026] | 0,638 → 0,640 | 1.024× [0.960, 1.045] | 7,681 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,236 |
| Preparazione e interruzione del processo figlio | ms | 49,725 → 51,177 | 1.030× [1.025, 1.059] | 70,512 → 69,179 | 0.985× [0.961, 0.987] | 33,377 |
| Riapertura | µs | 272,292 → 275,458 | 1.027× [0.976, 1.133] | 280,417 → 274,083 | 0.965× [0.965, 0.978] | 562,250 |
| Preparazione | ms | 49,725 → 51,177 | 1.030× [1.025, 1.059] | 70,512 → 69,179 | 0.985× [0.961, 0.987] | 33,377 |
| Verifica dei risultati | ms | 1,736 → 1,744 | 1.005× [1.004, 1.023] | 2,036 → 1,907 | 0.958× [0.886, 0.987] | 1,653 |
| Durata totale del recupero nel processo padre | ms | 2,019 → 2,020 | 1.023× [1.001, 1.023] | 2,328 → 2,191 | 0.958× [0.896, 0.986] | 10,693 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,219 → 2 | 0.901× [0.901, 0.901] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,219 → 2 | 0.901× [0.901, 0.901] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,219 → 2 | 0.901× [0.901, 0.901] | 0,121 |
| Picco RSS | MiB | 8,250 → 8,281 | 1.004× [1.000, 1.006] | 8,438 → 8,453 | 1.002× [1.000, 1.007] | 8,188 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,2705 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 10 |
| CPU di sistema | µs | 543 → 581 | 1.108× [1.052, 1.146] | 621 → 586 | 0.944× [0.883, 1.002] | 970 |
| CPU totale | ms | 2,028 → 2,029 | 1.023× [1.000, 1.026] | 2,337 → 2,201 | 0.958× [0.895, 0.987] | 2,519 |
| CPU utente | ms | 1,459 → 1,449 | 0.982× [0.979, 0.993] | 1,716 → 1,618 | 0.963× [0.900, 0.982] | 1,568 |
| Occupazione CPU del processo | % | 100,45 → 100,46 | 1.000× [0.999, 1.003] | 100,40 → 100,46 | 1.000× [0.999, 1.001] | 23,56 |
| RSS corrente a fine telemetria | MiB | 8,250 → 8,281 | 1.004× [1.000, 1.006] | 8,438 → 8,453 | 1.002× [1.000, 1.007] | 8,156 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,461 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 5,845 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0 → 0 | — | 0 → 0 | — | 2,893 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 182 → 183 | 1.005× [0.995, 1.011] | 194 → 194 | 0.995× [0.995, 1.010] | 180 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,250 → 8,281 | 1.004× [1.000, 1.006] | 8,438 → 8,453 | 1.002× [1.000, 1.007] | 8,188 |
| Intervallo wall della telemetria | ms | 2,019 → 2,020 | 1.023× [1.001, 1.023] | 2,328 → 2,191 | 0.958× [0.896, 0.986] | 10,693 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 13,946 → 12,068 | 0.872× [0.790, 0.936] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.240,18 → 9.275,90 | 1.004× [0.999, 1.009] | 6.836,63 → 6.814,02 | 1.000× [0.989, 1.003] | 8.701,49 |
| JOIN e aggregazione · frequenza di servizio | op/s | 5.254,06 → 5.235,94 | 0.995× [0.994, 1.005] | 4.579,50 → 4.420,09 | 0.966× [0.965, 0.970] | 5.314,91 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.954,99 → 5.082,92 | 1.026× [1.021, 1.036] | 4.223,53 → 4.187,39 | 0.998× [0.991, 0.999] | 4.500,62 |
| Commit in preparazione | ms | 12,718 → 12,515 | 0.990× [0.921, 1.001] | 12,618 → 12,521 | 1.054× [0.843, 1.071] | 7,519 |
| Caricamento in preparazione | ms | 1,467 → 1,493 | 1.004× [0.989, 1.048] | 1,457 → 1,475 | 1.013× [0.958, 1.045] | 0,538 |
| Preparazione | ms | 56,103 → 54,583 | 0.973× [0.940, 1.208] | 70,477 → 66,665 | 0.959× [0.916, 1.044] | 24,472 |
| Apertura e schema in preparazione | ms | 41,969 → 40,575 | 0.967× [0.944, 1.283] | 42,296 → 40,597 | 0.960× [0.929, 1.120] | 16,415 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 19.570,24 → 19.680,16 | 1.016× [1.006, 1.040] | 12.732,41 → 12.292,23 | 0.965× [0.964, 0.995] | 48.028,66 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.410,15 → 12.581,92 | 1.014× [1.006, 1.031] | 9.474,74 → 9.418,05 | 0.988× [0.986, 0.994] | 10.533,70 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 102,292 → 101,875 | 0.995× [0.994, 0.998] | 140,458 → 140,834 | 1.007× [0.999, 1.010] | 112,228 |
| Scansione completa · P95 | µs | 111,792 → 106,250 | 0.951× [0.937, 0.953] | 150,042 → 147,167 | 0.981× [0.956, 1.011] | 118,500 |
| Scansione completa · minimo dei campioni | µs | 101,250 → 101,167 | 0.996× [0.994, 1.015] | 137,917 → 138,625 | 1.010× [1.000, 1.020] | 110,958 |
| Scansione completa · massimo dei campioni | µs | 200,917 → 215,292 | 1.027× [0.952, 1.081] | 252,708 → 263,584 | 1.041× [0.919, 1.043] | 147,875 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 182,042 → 181,688 | 1.003× [0.998, 1.027] | 210,688 → 216,562 | 1.028× [1.027, 1.041] | 184,750 |
| JOIN e aggregazione · P95 | µs | 193,583 → 197,541 | 1.010× [0.951, 1.020] | 230,833 → 233,541 | 1.024× [1.012, 1.037] | 196,625 |
| JOIN e aggregazione · minimo dei campioni | µs | 180,292 → 179,167 | 0.998× [0.994, 1.035] | 207,375 → 213,333 | 1.032× [1.029, 1.032] | 182,875 |
| JOIN e aggregazione · massimo dei campioni | µs | 310,042 → 310,583 | 1.004× [0.702, 1.118] | 365,834 → 392,333 | 1.072× [1.049, 1.121] | 223,041 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 197,250 → 190,812 | 0.966× [0.964, 0.978] | 231,374 → 233,708 | 1.007× [1.005, 1.010] | 219,541 |
| Ordinamento non indicizzato · P95 | µs | 217,458 → 213,917 | 0.984× [0.957, 0.989] | 256,500 → 255,250 | 0.986× [0.985, 0.995] | 226,417 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 195,042 → 189,292 | 0.971× [0.965, 0.973] | 228,333 → 231,292 | 1.008× [1.004, 1.016] | 216,833 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 250,208 → 241,417 | 0.966× [0.938, 0.996] | 281,666 → 290,459 | 0.994× [0.959, 1.031] | 258,750 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 47,250 → 46,188 | 0.991× [0.978, 0.995] | 71,938 → 76,562 | 1.041× [1.036, 1.064] | 18,750 |
| JOIN di tre tabelle · P95 | µs | 60,958 → 58,500 | 0.977× [0.813, 0.978] | 85,625 → 86,250 | 0.988× [0.930, 1.160] | 27,709 |
| JOIN di tre tabelle · minimo dei campioni | µs | 42,125 → 41,500 | 0.985× [0.982, 0.997] | 66,792 → 68,542 | 1.017× [1.011, 1.026] | 18,125 |
| JOIN di tre tabelle · massimo dei campioni | µs | 114,625 → 120 | 0.986× [0.984, 1.056] | 169,875 → 179,334 | 1.081× [0.959, 1.105] | 42,458 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 77,250 → 77,750 | 1.009× [0.967, 1.011] | 103,333 → 104,042 | 1.005× [1.004, 1.011] | 90,812 |
| Funzione finestra di rango · P95 | µs | 86,584 → 89,333 | 1.023× [1.012, 1.037] | 110,417 → 117,584 | 1.047× [1.004, 1.078] | 107,333 |
| Funzione finestra di rango · minimo dei campioni | µs | 76,208 → 77,083 | 1.014× [0.967, 1.015] | 101,792 → 102,375 | 1.005× [1.004, 1.006] | 89,666 |
| Funzione finestra di rango · massimo dei campioni | µs | 110,084 → 98,375 | 0.882× [0.738, 1.002] | 129,125 → 132,375 | 0.995× [0.985, 1.047] | 133,292 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,562 → 0,562 | 1.000× [1.000, 1.000] | 1,078 → 1 | 0.928× [0.928, 0.928] | 0,027 |
| File principale | MiB | 0,562 → 0,562 | 1.000× [1.000, 1.000] | 1,078 → 1 | 0.928× [0.928, 0.928] | 0,027 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,0071 → 1,0528 | 1.048× [1.035, 1.048] | 0,7931 → 0,7767 | 0.979× [0.976, 0.995] | 0,9611 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,836 → 0,813 | 0.972× [0.787, 1.021] | 1,462 → 1,512 | 1.030× [0.975, 1.040] | 0,273 |
| CPU totale | ms | 13,998 → 13,714 | 0.977× [0.976, 0.983] | 16,863 → 17,139 | 1.016× [1.008, 1.017] | 14,065 |
| CPU utente | ms | 13,162 → 12,874 | 0.984× [0.973, 0.991] | 15,401 → 15,618 | 1.014× [1.011, 1.016] | 13,812 |
| Occupazione CPU del processo | % | 100,09 → 100,07 | 1.000× [1.000, 1.001] | 100,07 → 100,07 | 1.000× [1.000, 1.000] | 100,07 |
| RSS corrente a fine telemetria | MiB | 9,406 → 9,703 | 1.032× [1.015, 1.035] | 10,078 → 9,828 | 0.977× [0.971, 0.986] | 7,219 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,102 → 14,427 | 1.023× [1.017, 1.024] | 13,359 → 13,302 | 0.996× [0.992, 1.003] | 13,565 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 71 → 92 | 1.296× [1.156, 1.343] | 75 → 90 | 1.280× [1.158, 1.304] | 37 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,406 → 9,703 | 1.032× [1.015, 1.035] | 10,078 → 9,828 | 0.977× [0.971, 0.986] | 7,219 |
| Intervallo wall della telemetria | ms | 13,987 → 13,704 | 0.977× [0.976, 0.982] | 16,844 → 17,126 | 1.017× [1.008, 1.017] | 14,055 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 20,960 → 19,085 | 0.914× [0.864, 0.957] | 0 |
| Scansione completa · frequenza di servizio | op/s | 1.032,92 → 1.033,54 | 1.001× [0.995, 1.027] | 814,16 → 819,88 | 1.005× [1.003, 1.007] | 900,11 |
| JOIN e aggregazione · frequenza di servizio | op/s | 322,91 → 376,62 | 1.166× [1.165, 1.173] | 303,40 → 342,09 | 1.128× [1.110, 1.130] | 539,60 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 373,48 → 378,82 | 1.000× [0.999, 1.014] | 346,98 → 342,92 | 0.989× [0.972, 1.003] | 406,08 |
| Commit in preparazione | ms | 17,700 → 15,642 | 0.904× [0.879, 1.065] | 16,876 → 17,613 | 1.052× [0.992, 1.110] | 8,079 |
| Caricamento in preparazione | ms | 3,641 → 3,698 | 1.003× [0.985, 1.016] | 3,603 → 3,635 | 0.998× [0.991, 1.081] | 4,822 |
| Preparazione | ms | 64,904 → 63,220 | 0.983× [0.974, 1.001] | 85,461 → 81,189 | 0.971× [0.950, 1.004] | 31,450 |
| Apertura e schema in preparazione | ms | 43,563 → 43,962 | 1.009× [0.978, 1.016] | 43,071 → 41,832 | 0.971× [0.967, 0.981] | 18,729 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 15.163,49 → 15.920,43 | 1.002× [0.973, 1.107] | 10.641,84 → 10.205,71 | 0.963× [0.930, 0.987] | 40.781,79 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.781,30 → 11.811,76 | 0.999× [0.976, 1.003] | 8.883,12 → 8.863,86 | 0.991× [0.962, 0.999] | 9.932,22 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,933 → 0,934 | 0.995× [0.993, 1.010] | 1,183 → 1,176 | 0.995× [0.968, 0.997] | 1,086 |
| Scansione completa · minimo dei campioni | ms | 0,923 → 0,919 | 0.997× [0.989, 1.005] | 1,169 → 1,163 | 0.998× [0.987, 1.005] | 1,060 |
| Scansione completa · massimo dei campioni | ms | 1,233 → 1,244 | 0.997× [0.898, 1.047] | 1,507 → 1,548 | 0.994× [0.976, 1.129] | 1,310 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 3,068 → 2,625 | 0.861× [0.853, 0.861] | 3,253 → 2,895 | 0.890× [0.885, 0.900] | 1,854 |
| JOIN e aggregazione · minimo dei campioni | ms | 3,039 → 2,582 | 0.850× [0.841, 0.860] | 3,216 → 2,848 | 0.883× [0.876, 0.886] | 1,835 |
| JOIN e aggregazione · massimo dei campioni | ms | 3,304 → 2,850 | 0.846× [0.831, 0.887] | 3,597 → 3,104 | 0.871× [0.863, 0.905] | 1,871 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,679 → 2,621 | 0.996× [0.974, 1.007] | 2,897 → 2,920 | 1.008× [1.003, 1.037] | 2,458 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,583 → 2,552 | 0.992× [0.988, 0.997] | 2,790 → 2,841 | 1.007× [0.999, 1.044] | 2,428 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,763 → 2,771 | 1.001× [0.998, 1.015] | 2,999 → 3,001 | 1.001× [0.991, 1.008] | 2,532 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 57,938 → 55,500 | 1.003× [0.932, 1.005] | 78,708 → 84,166 | 1.058× [1.057, 1.069] | 20,625 |
| JOIN di tre tabelle · minimo dei campioni | µs | 50,500 → 49,250 | 0.975× [0.968, 1.030] | 76,959 → 76,167 | 0.999× [0.938, 1.040] | 16,792 |
| JOIN di tre tabelle · massimo dei campioni | µs | 120,042 → 122,875 | 1.034× [0.846, 1.035] | 171,292 → 187,250 | 1.059× [0.977, 1.093] | 43 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 82,250 → 82,625 | 0.992× [0.984, 1.030] | 109,042 → 110,208 | 1.033× [1.004, 1.040] | 94,292 |
| Funzione finestra di rango · minimo dei campioni | µs | 79,958 → 80,583 | 1.008× [0.996, 1.027] | 106,834 → 106,209 | 0.996× [0.994, 1.021] | 90,500 |
| Funzione finestra di rango · massimo dei campioni | µs | 98,167 → 98,334 | 0.988× [0.974, 1.010] | 127,875 → 126,250 | 1.003× [0.987, 1.007] | 137,334 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,234 → 1,234 | 1.000× [1.000, 1.000] | 2,672 → 2,422 | 0.906× [0.906, 0.906] | 0,129 |
| File principale | MiB | 1,234 → 1,234 | 1.000× [1.000, 1.000] | 2,672 → 2,422 | 0.906× [0.906, 0.906] | 0,129 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,456 → 1,620 | 0.660× [0.660, 0.660] | 1,135 → 0,826 | 0.728× [0.728, 0.728] | 0 |
| Potenza media attribuita | W | 1,4193 → 1,4225 | 1.002× [0.999, 1.011] | 1,3792 → 1,3593 | 0.986× [0.982, 0.999] | 1,1368 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [1.000, 1.000] | 17 → 16 | 0.941× [0.941, 0.941] | 0 |
| CPU di sistema | ms | 9,854 → 10,771 | 1.076× [1.055, 1.093] | 10,898 → 11,999 | 1.094× [1.093, 1.181] | 0,488 |
| CPU totale | ms | 59,359 → 55,748 | 0.945× [0.939, 0.949] | 64,732 → 62,490 | 0.962× [0.955, 0.970] | 49,339 |
| CPU utente | ms | 49,428 → 45,083 | 0.923× [0.909, 0.923] | 54,496 → 50,491 | 0.927× [0.920, 0.945] | 48,875 |
| Occupazione CPU del processo | % | 98,56 → 98,98 | 1.003× [1.002, 1.005] | 98,70 → 98,92 | 1.002× [1.002, 1.002] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,469 → 11,672 | 1.016× [1.005, 1.023] | 13,297 → 11,922 | 0.896× [0.893, 0.901] | 9,375 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,031 → 2 | 0.660× [0.660, 0.660] | 3,031 → 2 | 0.660× [0.660, 0.660] | 0 |
| Velocità di scrittura attribuita | MiB/s | 50,419 → 35,511 | 0.702× [0.697, 0.704] | 46,226 → 31,658 | 0.688× [0.682, 0.693] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 85,166 → 80,514 | 0.946× [0.939, 0.951] | 90,148 → 85,677 | 0.951× [0.942, 0.954] | 56,077 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 121 → 138 | 1.140× [1.091, 1.149] | 124 → 137 | 1.105× [1.065, 1.130] | 167 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,469 → 11,672 | 1.016× [1.005, 1.023] | 13,297 → 11,922 | 0.896× [0.893, 0.901] | 9,375 |
| Intervallo wall della telemetria | ms | 60,122 → 56,320 | 0.940× [0.937, 0.947] | 65,575 → 63,175 | 0.959× [0.952, 0.968] | 49,330 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 84,973 → 68,204 | 0.817× [0.803, 0.825] | 0 |
| Scansione completa · frequenza di servizio | op/s | 99,04 → 97,23 | 0.982× [0.943, 1.015] | 80,99 → 78,37 | 0.975× [0.942, 0.976] | 89,88 |
| JOIN e aggregazione · frequenza di servizio | op/s | 41,30 → 49,28 | 1.181× [1.176, 1.237] | 38,07 → 44,39 | 1.176× [1.145, 1.189] | 42,64 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 44,07 → 43,46 | 0.986× [0.958, 1.000] | 40,08 → 39,98 | 0.990× [0.976, 1.000] | 29,96 |
| Commit in preparazione | ms | 51,042 → 49,680 | 0.964× [0.951, 1.060] | 52,357 → 52,391 | 1.001× [0.992, 1.034] | 11,503 |
| Caricamento in preparazione | ms | 21,226 → 21,056 | 0.992× [0.986, 1.005] | 21,548 → 21,484 | 0.997× [0.964, 1.019] | 48,723 |
| Preparazione | ms | 115,333 → 110,363 | 0.957× [0.944, 1.027] | 199,698 → 185,431 | 0.919× [0.912, 1.069] | 78,047 |
| Apertura e schema in preparazione | ms | 41,505 → 40,102 | 0.949× [0.899, 0.998] | 40,809 → 43,338 | 0.980× [0.978, 2.274] | 18,230 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 9.089,75 → 9.820,00 | 1.038× [0.820, 1.115] | 6.904,49 → 6.645,12 | 1.025× [0.928, 1.030] | 22.360,19 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.608,50 → 10.106,73 | 0.958× [0.915, 0.966] | 8.124,55 → 7.874,86 | 0.958× [0.947, 1.011] | 7.789,70 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 10,502 → 10,524 | 1.002× [0.981, 1.120] | 12,029 → 12,974 | 1.077× [1.030, 1.078] | 10,627 |
| Scansione completa · minimo dei campioni | ms | 9,368 → 9,436 | 1.024× [0.974, 1.025] | 11,780 → 11,922 | 1.019× [0.979, 1.030] | 10,541 |
| Scansione completa · massimo dei campioni | ms | 10,741 → 10,957 | 1.029× [0.999, 1.040] | 13,319 → 13,552 | 1.028× [1.017, 1.073] | 12,274 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 24,356 → 20,223 | 0.830× [0.809, 0.853] | 26,409 → 22,442 | 0.846× [0.828, 0.873] | 23,493 |
| JOIN e aggregazione · minimo dei campioni | ms | 23,816 → 20,216 | 0.853× [0.800, 0.875] | 25,895 → 22,231 | 0.846× [0.840, 0.892] | 23,347 |
| JOIN e aggregazione · massimo dei campioni | ms | 24,612 → 20,443 | 0.837× [0.817, 0.845] | 26,645 → 22,842 | 0.857× [0.855, 0.859] | 23,607 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 22,884 → 23,349 | 1.019× [1.017, 1.049] | 24,856 → 25,202 | 1.023× [1.003, 1.036] | 33,516 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,132 → 22,320 | 1.025× [0.976, 1.035] | 24,326 → 24,166 | 0.993× [0.980, 1.016] | 32,949 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 23,407 → 23,590 | 1.007× [0.999, 1.047] | 25,467 → 25,672 | 1.016× [0.994, 1.045] | 33,655 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 93,209 → 83,917 | 0.956× [0.755, 1.384] | 127,625 → 120,667 | 0.936× [0.920, 0.945] | 45,916 |
| JOIN di tre tabelle · minimo dei campioni | µs | 79,458 → 75,291 | 1.091× [0.780, 1.524] | 117,209 → 114,333 | 0.943× [0.891, 1.045] | 35,917 |
| JOIN di tre tabelle · massimo dei campioni | µs | 157,375 → 152,167 | 0.967× [0.913, 1.060] | 197,583 → 211,458 | 1.058× [1.002, 1.207] | 52,334 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 93,666 → 96,791 | 1.075× [1.026, 1.088] | 122,334 → 125,417 | 1.020× [1.017, 1.097] | 123,708 |
| Funzione finestra di rango · minimo dei campioni | µs | 87,584 → 93,041 | 1.080× [1.007, 1.159] | 117,833 → 122,583 | 1.049× [0.983, 1.066] | 111,208 |
| Funzione finestra di rango · massimo dei campioni | µs | 101,542 → 105,750 | 1.041× [0.986, 1.069] | 131,084 → 132,250 | 1.009× [0.966, 1.066] | 139,833 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 8,047 → 8,047 | 1.000× [1.000, 1.000] | 18,734 → 16,766 | 0.895× [0.895, 0.895] | 1,199 |
| File principale | MiB | 8,047 → 8,047 | 1.000× [1.000, 1.000] | 18,734 → 16,766 | 0.895× [0.895, 0.895] | 1,199 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,651 → 1,123 | 0.680× [0.680, 0.680] | 0,709 → 0,539 | 0.760× [0.760, 0.760] | 3,987 |
| Potenza media attribuita | W | 1,4180 → 1,3917 | 0.978× [0.963, 1.001] | 1,3544 → 1,3351 | 0.983× [0.962, 0.999] | 1,3910 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 15 → 12 | 0.800× [0.750, 0.867] | 15 → 14 | 0.933× [0.800, 1.000] | 6 |
| CPU di sistema | ms | 23,114 → 28,706 | 1.242× [1.119, 1.405] | 26,349 → 32,964 | 1.174× [1.127, 1.423] | 12,079 |
| CPU totale | ms | 196,678 → 188,212 | 0.957× [0.934, 0.988] | 217,690 → 209,309 | 0.959× [0.954, 0.989] | 231,477 |
| CPU utente | ms | 173,564 → 159,506 | 0.919× [0.908, 0.936] | 189,713 → 176,726 | 0.932× [0.924, 0.936] | 219,375 |
| Occupazione CPU del processo | % | 98,63 → 99,05 | 1.005× [1.001, 1.005] | 98,74 → 99,06 | 1.003× [1.003, 1.003] | 99,44 |
| RSS corrente a fine telemetria | MiB | 36,062 → 36,234 | 1.008× [1.003, 1.270] | 28,875 → 36,547 | 1.266× [1.004, 1.267] | 26,547 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 13,289 → 9,035 | 0.680× [0.680, 0.680] | 13,289 → 9,035 | 0.680× [0.680, 0.680] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 66,788 → 47,519 | 0.711× [0.691, 0.732] | 60,277 → 42,740 | 0.711× [0.689, 0.715] | 20,540 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 282,294 → 264,613 | 0.935× [0.931, 0.947] | 298,594 → 282,420 | 0.948× [0.939, 0.950] | 323,732 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.709 → 1.723 | 1.013× [1.005, 1.776] | 969 → 1.721 | 1.776× [1.006, 1.789] | 1.177 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 37,172 → 37,172 | 1.001× [1.000, 1.302] | 28,875 → 37,422 | 1.296× [1.001, 1.297] | 26,547 |
| Intervallo wall della telemetria | ms | 198,973 → 190,138 | 0.956× [0.929, 0.984] | 220,465 → 211,398 | 0.956× [0.951, 0.986] | 232,778 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 10,854 → 9,887 | 0.909× [0.842, 1.104] | 0 |
| Commit in preparazione | ms | 9,027 → 13,628 | 1.335× [0.987, 1.781] | 12,948 → 11,308 | 0.873× [0.699, 0.960] | 9,561 |
| Caricamento in preparazione | ms | 2,174 → 2,123 | 1.042× [0.976, 1.112] | 2,151 → 2,061 | 0.949× [0.873, 1.284] | 1,250 |
| Preparazione | ms | 31,841 → 36,093 | 1.113× [0.995, 1.160] | 45,651 → 46,438 | 0.928× [0.834, 1.050] | 18,187 |
| Apertura e schema in preparazione | ms | 20,210 → 20,013 | 0.990× [0.955, 1.024] | 21,842 → 22,422 | 1.017× [0.870, 1.060] | 7,825 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 9.575,49 → 9.448,26 | 1.009× [0.984, 1.009] | 9.240,97 → 9.279,34 | 1.022× [0.962, 1.042] | 16.942,81 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 5.420,74 → 5.422,33 | 1.028× [0.999, 1.029] | 5.183,42 → 5.372,97 | 1.037× [0.971, 1.089] | 8.569,56 |
| Chiave TEXT presente · frequenza di servizio | op/s | 56.352,66 → 56.428,03 | 1.001× [0.976, 1.041] | 54.395,72 → 56.824,90 | 1.045× [0.950, 1.102] | 167.237,78 |
| Chiave TEXT assente · frequenza di servizio | op/s | 301.400,91 → 298.098,13 | 0.992× [0.894, 0.992] | 266.727,84 → 294.803,50 | 1.117× [0.871, 1.173] | 231.881,91 |
| Intervallo TEXT · frequenza di servizio | op/s | 23.018,47 → 22.683,44 | 0.997× [0.985, 1.009] | 22.491,51 → 22.675,07 | 1.010× [0.952, 1.062] | 61.999,51 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 120,60 → 116,88 | 0.969× [0.945, 0.970] | 90,33 → 115,93 | 1.222× [0.937, 1.482] | 106,83 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 416,15 → 378,20 | 0.929× [0.883, 1.014] | 402,39 → 400,14 | 0.984× [0.942, 1.105] | 60.261,95 |
| UPDATE TEXT · frequenza di servizio | op/s | 93,50 → 91,16 | 0.963× [0.930, 0.979] | 73,73 → 91,94 | 1.170× [0.972, 1.351] | 106,62 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 102,604 → 102,521 | 1.003× [0.982, 1.009] | 102,500 → 103,416 | 1.010× [1.004, 1.015] | 58,396 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 119,167 → 119,709 | 1.005× [1.001, 1.026] | 124 → 122,083 | 0.977× [0.848, 1.194] | 66,375 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 122,625 → 121,792 | 0.993× [0.969, 1.105] | 147,208 → 124,917 | 0.840× [0.817, 1.197] | 69,750 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 101,541 → 101,584 | 1.005× [0.986, 1.012] | 101,500 → 102,416 | 1.009× [1.007, 1.021] | 53,333 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 138,125 → 133,750 | 0.968× [0.913, 1.141] | 161,459 → 136,875 | 0.848× [0.729, 1.163] | 70,250 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 181,730 → 178,208 | 0.987× [0.967, 0.991] | 181,916 → 180,792 | 0.994× [0.974, 0.996] | 113,604 |
| LIKE TEXT non indicizzato · P95 | µs | 215,166 → 211,959 | 0.978× [0.968, 0.985] | 223,792 → 218,334 | 0.976× [0.822, 1.179] | 125,375 |
| LIKE TEXT non indicizzato · P99 | µs | 238,250 → 229,375 | 0.963× [0.956, 1.124] | 270,416 → 233,209 | 0.862× [0.786, 1.180] | 137,125 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 179,542 → 176,875 | 0.987× [0.967, 0.993] | 180,334 → 178,959 | 0.994× [0.976, 0.997] | 109,667 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 275,500 → 256,417 | 1.005× [0.917, 1.049] | 301,083 → 256,750 | 0.853× [0.812, 1.165] | 152,083 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 15,834 → 15,792 | 0.993× [0.984, 1.003] | 15,980 → 15,792 | 0.991× [0.969, 0.995] | 5,667 |
| Chiave TEXT presente · P95 | µs | 19,208 → 18,958 | 0.987× [0.935, 1.145] | 19,333 → 19,417 | 1.004× [0.812, 1.179] | 6,583 |
| Chiave TEXT presente · P99 | µs | 28,375 → 28,375 | 1.003× [0.596, 1.018] | 31,167 → 25,667 | 0.824× [0.752, 1.000] | 9 |
| Chiave TEXT presente · minimo dei campioni | µs | 15,583 → 15,500 | 0.992× [0.987, 1.003] | 15,584 → 15,459 | 0.992× [0.974, 0.995] | 5,375 |
| Chiave TEXT presente · massimo dei campioni | µs | 137,166 → 143,583 | 1.047× [0.833, 1.411] | 151,333 → 141,916 | 0.894× [0.794, 1.418] | 25,583 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 1,375 → 1,334 | 0.970× [0.969, 0.985] | 1,375 → 1,334 | 0.970× [0.942, 1.000] | 4,250 |
| Chiave TEXT assente · P95 | µs | 1,750 → 1,875 | 1.071× [0.854, 1.195] | 1,959 → 1,792 | 0.851× [0.827, 1.166] | 4,583 |
| Chiave TEXT assente · P99 | µs | 3,041 → 4,958 | 1.630× [0.720, 1.930] | 5,291 → 5,042 | 0.953× [0.731, 1.279] | 5,250 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,250 → 1,250 | 0.999× [0.966, 1.000] | 1,250 → 1,250 | 1.000× [0.967, 1.000] | 4,083 |
| Chiave TEXT assente · massimo dei campioni | µs | 186,334 → 197,125 | 1.073× [1.019, 1.204] | 226,833 → 197,208 | 0.861× [0.805, 1.263] | 8,667 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 39,979 → 39,917 | 0.999× [0.998, 1.011] | 39,917 → 40,271 | 1.007× [0.973, 1.012] | 15,834 |
| Intervallo TEXT · P95 | µs | 51,250 → 57,667 | 1.004× [0.852, 1.125] | 58,708 → 58,250 | 0.943× [0.839, 1.194] | 17,625 |
| Intervallo TEXT · P99 | µs | 59,417 → 59,125 | 0.995× [0.892, 1.002] | 70,875 → 59,500 | 0.840× [0.835, 1.202] | 23,250 |
| Intervallo TEXT · minimo dei campioni | µs | 38,875 → 38,959 | 1.001× [1.001, 1.013] | 38,667 → 39,250 | 1.013× [1.001, 1.018] | 14,917 |
| Intervallo TEXT · massimo dei campioni | µs | 71,458 → 71,375 | 1.086× [0.986, 1.186] | 75,667 → 72,667 | 0.903× [0.858, 1.227] | 27,792 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 10,792 → 10,948 | 1.012× [1.008, 1.086] | 13,759 → 10,973 | 0.866× [0.739, 1.096] | 11,016 |
| UPDATE TEXT · P95 | ms | 14,020 → 14,785 | 1.051× [1.028, 1.063] | 16,655 → 14,010 | 0.935× [0.819, 0.938] | 11,981 |
| UPDATE TEXT · P99 | ms | 15,643 → 16,750 | 1.054× [0.946, 1.071] | 16,878 → 14,955 | 0.940× [0.779, 0.994] | 12,443 |
| UPDATE TEXT · minimo dei campioni | ms | 6,516 → 6,635 | 1.060× [0.995, 1.096] | 10,893 → 6,183 | 0.601× [0.559, 0.962] | 3,490 |
| UPDATE TEXT · massimo dei campioni | ms | 18,762 → 16,816 | 0.940× [0.805, 0.950] | 19,525 → 16,559 | 0.848× [0.699, 1.117] | 13,933 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 8,222 → 8,504 | 1.034× [1.018, 1.052] | 11,033 → 8,525 | 0.868× [0.663, 1.144] | 11,003 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 11,981 → 11,977 | 1.001× [0.996, 1.002] | 12,457 → 12,138 | 0.997× [0.890, 1.041] | 11,966 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 12,554 → 12,871 | 0.996× [0.957, 1.050] | 13,407 → 13,083 | 0.976× [0.900, 1.106] | 12,422 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 4,353 → 4,456 | 1.056× [0.991, 1.167] | 9,031 → 4,240 | 0.489× [0.451, 0.954] | 3,481 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 17,334 → 13,031 | 0.752× [0.684, 0.983] | 16,748 → 13,508 | 0.807× [0.649, 1.341] | 13,920 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,347 → 2,398 | 1.046× [0.967, 1.107] | 2,343 → 2,405 | 1.071× [0.923, 1.083] | 0,017 |
| UPDATE TEXT, esecuzione · P95 | ms | 3,288 → 4,139 | 1.142× [1.065, 1.305] | 4,304 → 3,884 | 0.852× [0.818, 0.929] | 0,023 |
| UPDATE TEXT, esecuzione · P99 | ms | 4,455 → 4,895 | 1.095× [0.922, 1.246] | 5,044 → 4,649 | 0.922× [0.716, 0.960] | 0,037 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,425 → 1,410 | 0.989× [0.975, 0.993] | 1,402 → 1,447 | 1.032× [1.002, 1.034] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 4,800 → 5,350 | 1.033× [0.994, 1.118] | 5,375 → 4,859 | 0.911× [0.876, 0.965] | 0,038 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,750 → 10,438 | 0.974× [0.957, 1.000] | 10,922 → 10,703 | 0.974× [0.969, 1.015] | 0,207 |
| File principale | MiB | 9,844 → 9,844 | 1.000× [1.000, 1.000] | 10,141 → 10,141 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,056 → 3,056 | 1.000× [1.000, 1.005] | 3,012 → 3,012 | 1.000× [1.000, 1.000] | 14,057 |
| Potenza media attribuita | W | 0,1539 → 0,1328 | 0.837× [0.815, 1.031] | 0,1389 → 0,1464 | 1.058× [0.976, 1.147] | 0,0427 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.427 → 1.422 | 0.994× [0.983, 0.999] | 1.434 → 1.427 | 0.994× [0.989, 0.997] | 1.225 |
| CPU di sistema | ms | 172,408 → 187,986 | 1.099× [0.948, 1.102] | 173,398 → 181,300 | 1.046× [0.895, 1.106] | 45,913 |
| CPU totale | ms | 367,850 → 393,035 | 1.068× [0.970, 1.105] | 374,585 → 379,460 | 1.024× [0.917, 1.053] | 77,592 |
| CPU utente | ms | 192,486 → 205,049 | 1.039× [0.990, 1.111] | 199,366 → 197,273 | 1.006× [0.937, 1.009] | 31,679 |
| Occupazione CPU del processo | % | 32,97 → 31,39 | 1.030× [0.952, 1.030] | 26,61 → 31,67 | 1.190× [0.894, 1.409] | 8,14 |
| RSS corrente a fine telemetria | MiB | 9,953 → 10,016 | 1.002× [0.997, 1.006] | 10,016 → 10,094 | 1.008× [1.006, 1.008] | 7,703 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 30,078 → 30,078 | 1.000× [1.000, 1.005] | 30,547 → 30,547 | 1.000× [1.000, 1.000] | 2,910 |
| Velocità di scrittura attribuita | MiB/s | 26,633 → 26,179 | 0.964× [0.932, 0.987] | 21,696 → 26,829 | 1.162× [0.975, 1.338] | 3,004 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 172,936 → 166,802 | 0.898× [0.846, 1.050] | 195,572 → 164,268 | 0.840× [0.791, 1.177] | 40,640 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 86 → 94 | 1.105× [1.011, 1.292] | 87 → 101 | 1.161× [1.101, 1.174] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,953 → 10,016 | 1.002× [0.997, 1.006] | 10,016 → 10,094 | 1.008× [1.006, 1.008] | 7,703 |
| Intervallo wall della telemetria | s | 1,123 → 1,149 | 1.038× [1.018, 1.073] | 1,408 → 1,139 | 0.861× [0.748, 1.026] | 0,969 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 10,233 → 10,345 | 1.011× [0.903, 1.236] | 0 |
| Commit in preparazione | ms | 25,111 → 23,706 | 0.977× [0.936, 1.008] | 22,743 → 23,850 | 0.995× [0.967, 1.114] | 13,686 |
| Caricamento in preparazione | ms | 12,262 → 11,882 | 0.969× [0.955, 1.059] | 12,021 → 11,953 | 0.995× [0.983, 1.030] | 11,384 |
| Preparazione | ms | 58,256 → 53,111 | 1.012× [0.912, 1.029] | 64,840 → 64,375 | 0.993× [0.933, 1.066] | 34,793 |
| Apertura e schema in preparazione | ms | 20,593 → 19,324 | 1.037× [0.848, 1.096] | 20,701 → 19,447 | 0.963× [0.880, 0.980] | 9,643 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 1.064,05 → 1.059,96 | 0.996× [0.995, 1.001] | 1.058,67 → 1.062,65 | 1.002× [0.995, 1.005] | 1.970,52 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 576,13 → 581,91 | 1.016× [1.004, 1.018] | 577,98 → 583,73 | 1.015× [1.003, 1.023] | 1.028,13 |
| Chiave TEXT presente · frequenza di servizio | op/s | 33.585,28 → 35.118,53 | 1.034× [1.024, 1.051] | 34.064,35 → 34.241,83 | 0.996× [0.993, 1.023] | 112.385,44 |
| Chiave TEXT assente · frequenza di servizio | op/s | 14.956,07 → 15.725,34 | 1.054× [1.004, 1.065] | 14.644,45 → 14.456,52 | 0.987× [0.971, 0.998] | 203.134,36 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.420,47 → 22.258,23 | 0.997× [0.976, 1.004] | 22.555,44 → 22.254,14 | 0.994× [0.984, 0.994] | 54.989,17 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 85,31 → 83,06 | 0.991× [0.973, 1.005] | 81,84 → 83,25 | 1.019× [0.991, 1.030] | 88,50 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 93,22 → 92,86 | 0.998× [0.981, 1.005] | 93,15 → 91,68 | 0.986× [0.963, 0.991] | 111.730,60 |
| UPDATE TEXT · frequenza di servizio | op/s | 44,56 → 43,74 | 0.994× [0.977, 1.005] | 43,63 → 43,46 | 0.993× [0.991, 1.009] | 88,42 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 936,375 → 939,167 | 1.004× [1.002, 1.005] | 940,729 → 938,084 | 0.999× [0.994, 1.003] | 509,354 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 969,458 → 951,042 | 0.988× [0.962, 1.000] | 955,166 → 948,750 | 0.993× [0.988, 1.009] | 521 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 930,292 → 934,625 | 1.006× [1.003, 1.007] | 934,500 → 934,542 | 1.000× [0.994, 1.006] | 460,750 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 982,209 → 977,792 | 0.983× [0.980, 1.017] | 985,125 → 984,625 | 1.000× [0.999, 1.008] | 610,750 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 1,725 → 1,707 | 0.986× [0.984, 0.996] | 1,720 → 1,704 | 0.986× [0.978, 0.999] | 0,971 |
| LIKE TEXT non indicizzato · P95 | ms | 1,786 → 1,751 | 0.976× [0.972, 1.007] | 1,770 → 1,736 | 0.973× [0.968, 0.999] | 0,990 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 1,709 → 1,699 | 0.992× [0.989, 1.001] | 1,708 → 1,693 | 0.992× [0.985, 0.992] | 0,950 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 1,890 → 1,812 | 0.958× [0.954, 0.989] | 1,878 → 1,839 | 0.979× [0.969, 1.000] | 1,085 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 24,458 → 23,875 | 0.979× [0.964, 0.993] | 24,520 → 24,062 | 0.981× [0.969, 1.031] | 7,188 |
| Chiave TEXT presente · P95 | µs | 32,458 → 30,792 | 0.920× [0.906, 1.011] | 31,208 → 31,250 | 1.001× [0.822, 1.115] | 10,584 |
| Chiave TEXT presente · minimo dei campioni | µs | 16,708 → 17,042 | 1.020× [0.990, 1.056] | 16,625 → 16,417 | 0.993× [0.985, 0.995] | 6,750 |
| Chiave TEXT presente · massimo dei campioni | µs | 135,375 → 115,875 | 0.856× [0.838, 0.971] | 125 → 127,708 | 1.023× [0.982, 1.103] | 30,084 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 1,750 → 1,667 | 0.953× [0.942, 0.999] | 1,583 → 1,625 | 1.014× [0.976, 1.027] | 4,562 |
| Chiave TEXT assente · P95 | µs | 7,292 → 6,875 | 0.943× [0.885, 0.970] | 6,625 → 7,417 | 1.057× [1.006, 1.132] | 5,750 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,625 → 1,459 | 0.923× [0.898, 1.029] | 1,417 → 1,417 | 1.000× [1.000, 1.001] | 4,333 |
| Chiave TEXT assente · massimo dei campioni | ms | 1,300 → 1,234 | 0.949× [0.937, 0.997] | 1,328 → 1,345 | 1.014× [1.001, 1.030] | 0,010 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 41,834 → 41,917 | 1.000× [0.993, 1.024] | 41,312 → 41,854 | 1.012× [1.006, 1.016] | 17,562 |
| Intervallo TEXT · P95 | µs | 58,292 → 59,208 | 1.006× [1.005, 1.016] | 58,166 → 58,417 | 1.001× [0.998, 1.015] | 20,584 |
| Intervallo TEXT · minimo dei campioni | µs | 26,791 → 27,625 | 1.039× [1.009, 1.054] | 26,791 → 26,875 | 1.008× [1.003, 1.011] | 15,292 |
| Intervallo TEXT · massimo dei campioni | µs | 70,042 → 67,417 | 0.963× [0.960, 0.978] | 72,417 → 72,125 | 1.009× [0.975, 1.053] | 33,542 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 22,838 → 22,926 | 1.006× [0.999, 1.034] | 22,063 → 22,077 | 0.999× [0.983, 1.001] | 11,051 |
| UPDATE TEXT · P95 | ms | 23,878 → 23,904 | 0.999× [0.999, 1.043] | 24,855 → 24,843 | 0.965× [0.824, 1.054] | 11,960 |
| UPDATE TEXT · minimo dei campioni | ms | 20,987 → 20,692 | 0.973× [0.944, 0.986] | 20,931 → 20,944 | 1.001× [0.995, 1.051] | 10,069 |
| UPDATE TEXT · massimo dei campioni | ms | 23,882 → 23,942 | 0.999× [0.966, 1.081] | 33,678 → 33,261 | 1.027× [0.977, 1.035] | 12,540 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 11,980 → 12,111 | 1.001× [0.998, 1.048] | 11,591 → 11,152 | 0.982× [0.962, 0.983] | 11,042 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 13,087 → 12,969 | 0.991× [0.985, 1.054] | 13,893 → 13,774 | 0.933× [0.712, 1.050] | 11,954 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 10,406 → 9,977 | 0.959× [0.906, 0.981] | 10,216 → 10,014 | 0.984× [0.968, 1.085] | 10,054 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 13,452 → 13,244 | 0.960× [0.943, 1.109] | 23,043 → 22,507 | 1.027× [0.957, 1.048] | 12,527 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,752 → 10,787 | 1.004× [0.996, 1.020] | 10,726 → 10,919 | 1.016× [1.014, 1.042] | 0,008 |
| UPDATE TEXT, esecuzione · P95 | ms | 10,908 → 11,043 | 1.010× [1.009, 1.012] | 11,052 → 11,030 | 0.997× [0.996, 1.026] | 0,016 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,430 → 10,392 | 0.996× [0.980, 1.029] | 10,415 → 10,737 | 1.033× [1.020, 1.038] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 10,934 → 11,069 | 1.010× [1.008, 1.012] | 11,128 → 11,189 | 1.006× [0.990, 1.022] | 0,019 |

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
| Potenza media attribuita | W | 0,7275 → 0,7214 | 0.996× [0.990, 0.998] | 0,7411 → 0,7444 | 1.002× [0.996, 1.007] | 0,2089 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 344 → 344 | 1.000× [1.000, 1.003] | 351 → 349 | 0.997× [0.983, 1.006] | 242 |
| CPU di sistema | ms | 62,680 → 61,856 | 0.990× [0.979, 1.012] | 64,438 → 65,614 | 1.020× [0.998, 1.062] | 5,828 |
| CPU totale | ms | 298,120 → 298,613 | 1.002× [0.994, 1.011] | 309,010 → 311,702 | 1.007× [1.005, 1.025] | 50,428 |
| CPU utente | ms | 234,544 → 236,757 | 1.009× [0.989, 1.017] | 244,382 → 246,088 | 1.007× [1.004, 1.016] | 44,600 |
| Occupazione CPU del processo | % | 57,18 → 56,85 | 0.996× [0.992, 0.999] | 58,21 → 58,94 | 1.016× [0.998, 1.019] | 19,16 |
| RSS corrente a fine telemetria | MiB | 18,328 → 18,109 | 0.991× [0.986, 0.998] | 18,531 → 18,375 | 0.992× [0.982, 1.000] | 12,766 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 38,570 → 38,570 | 1.000× [1.000, 1.000] | 43,480 → 43,480 | 1.000× [1.000, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 74,134 → 72,988 | 0.994× [0.981, 1.006] | 82,057 → 81,872 | 0.994× [0.993, 1.009] | 2,003 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 378,964 → 380,455 | 1.002× [0.992, 1.010] | 392,713 → 393,940 | 1.003× [0.998, 1.008] | 56,936 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 229 → 218 | 0.956× [0.943, 1.009] | 237 → 236 | 0.983× [0.966, 1.004] | 217 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,328 → 18,109 | 0.991× [0.986, 0.998] | 18,531 → 18,375 | 0.992× [0.982, 1.000] | 12,766 |
| Intervallo wall della telemetria | ms | 520,276 → 528,450 | 1.006× [0.995, 1.019] | 529,884 → 531,076 | 1.006× [0.991, 1.007] | 273,063 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 93,239 → 94,209 | 1.010× [1.010, 1.010] | 95,728 → 94,738 | 0.990× [0.990, 0.990] | 78,417 |
| Consolidamento | ms | 0 → 0 | — | 11,466 → 10,619 | 0.926× [0.926, 0.926] | 0 |
| Caricamento SQL | ms | 32,497 → 28,268 | 0.870× [0.870, 0.870] | 28,769 → 28,841 | 1.002× [1.002, 1.002] | 104,094 |
| Durata totale del caricamento | ms | 136,072 → 144,933 | 1.065× [1.065, 1.065] | 160,040 → 155,113 | 0.969× [0.969, 0.969] | 193,181 |
| Lettura del payload logico | GiB/s | 2,454 → 2,499 | 1.018× [1.018, 1.018] | 2,462 → 2,485 | 1.009× [1.009, 1.009] | 2,474 |
| Lettura logica con aperture e verifica | GiB/s | 1,971 → 1,978 | 1.003× [1.003, 1.003] | 1,978 → 1,993 | 1.008× [1.008, 1.008] | 1,915 |
| Scansione e materializzazione | ms | 12,734 → 12,507 | 0.982× [0.982, 0.982] | 12,692 → 12,574 | 0.991× [0.991, 0.991] | 12,632 |
| Aperture durante scansione | µs | 335,292 → 329,292 | 0.982× [0.982, 0.982] | 308,500 → 308,542 | 1.000× [1.000, 1.000] | 584,667 |
| Durata totale della scansione | ms | 15,852 → 15,800 | 0.997× [0.997, 0.997] | 15,798 → 15,680 | 0.993× [0.993, 0.993] | 16,314 |
| Preparazione | ms | 10,231 → 22,378 | 2.187× [2.187, 2.187] | 24,001 → 20,843 | 0.868× [0.868, 0.868] | 10,173 |
| Verifica dei risultati | ms | 2,686 → 2,873 | 1.069× [1.069, 1.069] | 2,718 → 2,716 | 0.999× [0.999, 0.999] | 2,616 |
| Durata totale del carico | ms | 151,924 → 160,733 | 1.058× [1.058, 1.058] | 175,838 → 170,793 | 0.971× [0.971, 0.971] | 209,496 |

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
| Potenza media attribuita | W | 0,5160 → 0,5567 | 1.079× [1.079, 1.079] | 0,5160 → 0,5282 | 1.024× [1.024, 1.024] | 1,1045 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 51 → 47 | 0.922× [0.922, 0.922] | 86 → 63 | 0.733× [0.733, 0.733] | 30 |
| CPU totale per riga logica del carico | ns/riga | 485.351,56 → 456.234,38 | 0.940× [0.940, 0.940] | 467.546,88 → 462.562,50 | 0.989× [0.989, 0.989] | 716.695,31 |
| CPU di sistema | ms | 80,145 → 73,897 | 0.922× [0.922, 0.922] | 76,509 → 75,558 | 0.988× [0.988, 0.988] | 159,972 |
| CPU totale | ms | 124,250 → 116,796 | 0.940× [0.940, 0.940] | 119,692 → 118,416 | 0.989× [0.989, 0.989] | 183,474 |
| CPU utente | ms | 44,105 → 42,899 | 0.973× [0.973, 0.973] | 43,183 → 42,858 | 0.992× [0.992, 0.992] | 23,502 |
| Occupazione CPU del processo | % | 81,78 → 72,66 | 0.888× [0.888, 0.888] | 68,07 → 69,33 | 1.019× [1.019, 1.019] | 87,58 |
| RSS corrente a fine telemetria | MiB | 56,344 → 55,562 | 0.986× [0.986, 0.986] | 55,656 → 55,547 | 0.998× [0.998, 0.998] | 45,297 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 140,430 → 140,430 | 1.000× [1.000, 1.000] | 140,512 → 140,512 | 1.000× [1.000, 1.000] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 924,345 → 873,683 | 0.945× [0.945, 0.945] | 799,096 → 822,701 | 1.030× [1.030, 1.030] | 310,902 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,509 → 2,863 | 1.141× [1.141, 1.141] | 2,903 → 2,887 | 0.994× [0.994, 0.994] | 7,405 |
| Energia attribuita | mJ | 78,391 → 89,476 | 1.141× [1.141, 1.141] | 90,728 → 90,219 | 0.994× [0.994, 0.994] | 231,395 |
| Energia attribuita per riga logica del carico | nJ/riga | 306.216,26 → 349.514,43 | 1.141× [1.141, 1.141] | 354.407,85 → 352.417,70 | 0.994× [0.994, 0.994] | 903.887,32 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.262 → 3.213 | 0.985× [0.985, 0.985] | 3.218 → 3.212 | 0.998× [0.998, 0.998] | 2.565 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 56,344 → 55,562 | 0.986× [0.986, 0.986] | 55,656 → 55,547 | 0.998× [0.998, 0.998] | 45,312 |
| Intervallo wall della telemetria | ms | 151,924 → 160,733 | 1.058× [1.058, 1.058] | 175,838 → 170,793 | 0.971× [0.971, 0.971] | 209,496 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 4,983 → 2,994 | 0.601× [0.601, 0.601] | 3,053 → 3,210 | 1.052× [1.052, 1.052] | 2,989 |
| Consolidamento | ms | 0 → 0 | — | 380,780 → 391,472 | 1.028× [1.028, 1.028] | 0 |
| Caricamento SQL | s | 0,895 → 0,884 | 0.987× [0.987, 0.987] | 0,892 → 0,888 | 0.995× [0.995, 0.995] | 3,285 |
| Durata totale del caricamento | s | 6,635 → 4,534 | 0.683× [0.683, 0.683] | 4,994 → 5,160 | 1.033× [1.033, 1.033] | 6,592 |
| Lettura del payload logico | GiB/s | 3,236 → 3,807 | 1.176× [1.176, 1.176] | 3,215 → 3,206 | 0.997× [0.997, 0.997] | 3,219 |
| Lettura logica con aperture e verifica | GiB/s | 2,470 → 2,899 | 1.174× [1.174, 1.174] | 2,458 → 2,448 | 0.996× [0.996, 0.996] | 2,374 |
| Scansione e materializzazione | ms | 309,033 → 262,686 | 0.850× [0.850, 0.850] | 311,036 → 311,886 | 1.003× [1.003, 1.003] | 310,663 |
| Aperture durante scansione | ms | 8,856 → 7,897 | 0.892× [0.892, 0.892] | 8,943 → 8,964 | 1.002× [1.002, 1.002] | 16,030 |
| Durata totale della scansione | ms | 404,834 → 344,936 | 0.852× [0.852, 0.852] | 406,824 → 408,525 | 1.004× [1.004, 1.004] | 421,252 |
| Preparazione | ms | 754,536 → 653,875 | 0.867× [0.867, 0.867] | 666,483 → 668,744 | 1.003× [1.003, 1.003] | 301,751 |
| Verifica dei risultati | ms | 84,395 → 72,670 | 0.861× [0.861, 0.861] | 84,362 → 85,157 | 1.009× [1.009, 1.009] | 82,030 |
| Durata totale del carico | s | 7,040 → 4,879 | 0.693× [0.693, 0.693] | 5,401 → 5,569 | 1.031× [1.031, 1.031] | 7,013 |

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
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,871 → 3,875 | 1.001× [1.001, 1.001] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,387 → 4,391 | 1.001× [1.001, 1.001] | 2,035 |
| Potenza media attribuita | W | 0,3864 → 0,5563 | 1.440× [1.440, 1.440] | 0,5089 → 0,4930 | 0.969× [0.969, 0.969] | 1,0212 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.609 → 1.578 | 0.981× [0.981, 0.981] | 2.044 → 2.037 | 0.997× [0.997, 0.997] | 965 |
| CPU totale per riga logica del carico | ns/riga | 423.052,73 → 416.194,09 | 0.984× [0.984, 0.984] | 432.124,88 → 430.611,08 | 0.996× [0.996, 0.996] | 694.465,58 |
| CPU di sistema | s | 2,130 → 2,103 | 0.987× [0.987, 0.987] | 2,204 → 2,193 | 0.995× [0.995, 0.995] | 4,957 |
| CPU totale | s | 3,466 → 3,409 | 0.984× [0.984, 0.984] | 3,540 → 3,528 | 0.996× [0.996, 0.996] | 5,689 |
| CPU utente | s | 1,336 → 1,306 | 0.978× [0.978, 0.978] | 1,336 → 1,334 | 0.998× [0.998, 0.998] | 0,732 |
| Occupazione CPU del processo | % | 49,23 → 69,89 | 1.420× [1.420, 1.420] | 65,55 → 63,35 | 0.966× [0.966, 0.966] | 81,12 |
| RSS corrente a fine telemetria | MiB | 57,422 → 56,359 | 0.981× [0.981, 0.981] | 56,219 → 56,344 | 1.002× [1.002, 1.002] | 45,672 |
| Byte letti attribuiti dal sistema | KiB | 168 → 0 | 0.000× [0.000, 0.000] | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | KiB/s | 23,864 → 0 | 0.000× [0.000, 0.000] | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,387 → 4,391 | 1.001× [1.001, 1.001] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 638,326 → 921,102 | 1.443× [1.443, 1.443] | 831,794 → 807,436 | 0.971× [0.971, 0.971] | 297,205 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,721 → 2,714 | 0.998× [0.998, 0.998] | 2,749 → 2,745 | 0.999× [0.999, 0.999] | 7,162 |
| Energia attribuita | J | 2,721 → 2,714 | 0.998× [0.998, 0.998] | 2,749 → 2,745 | 0.999× [0.999, 0.999] | 7,162 |
| Energia attribuita per riga logica del carico | nJ/riga | 332.099,97 → 331.328,48 | 0.998× [0.998, 0.998] | 335.511,46 → 335.102,16 | 0.999× [0.999, 0.999] | 874.218,36 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.331 → 3.264 | 0.980× [0.980, 0.980] | 3.254 → 3.263 | 1.003× [1.003, 1.003] | 2.868 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 57,422 → 56,359 | 0.981× [0.981, 0.981] | 56,219 → 56,344 | 1.002× [1.002, 1.002] | 45,688 |
| Intervallo wall della telemetria | s | 7,040 → 4,879 | 0.693× [0.693, 0.693] | 5,401 → 5,569 | 1.031× [1.031, 1.031] | 7,013 |

## Campagne specifiche di durabilità e layout

Le tabelle riportano le mediane dei bracci e i rapporti appaiati verificati. Ogni durata è convertita dalle osservazioni in nanosecondi. I rapporti mantengono la direzione candidato/precedente. I checkpoint su WAL già vuoto possono avere durata nulla o vicina alla risoluzione del timer; i rapporti su questi intervalli descrivono il confronto delle durate osservate.

### Piccoli commit durevoli

Transazioni puntuali, checkpoint finale incluso. Il prefisso trattenuto è opzionale. Le conferme successive utilizzano un WAL sincronizzato e pagine home installate.

[CSV verificato](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/durable-summary.csv) · [Osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/durable-raw.jsonl)

#### 128 righe × 8 operazioni

| Indicatore | Unità | V3 prima | V3 dopo | Prefisso trattenuto | Riferimento | Trattenuto/prima | Trattenuto/dopo |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Conferma P50 | ms | 10,965 | 10,928 | 6,977 | 3,947 | 0,636× | 0,641× |
| Conferma P95 | ms | 12,751 | 12,747 | 8,838 | 7,815 | 0,692× | 0,695× |
| Conferma P99 | ms | 12,751 | 12,747 | 8,838 | 7,815 | 0,692× | 0,695× |
| Preparazione P50 | µs | 129,875 | 138,542 | 113,125 | 18,125 | 0,952× | 0,884× |
| Durata totale | ms | 89,008 | 91,023 | 63,902 | 38,936 | 0,707× | 0,710× |
| Operazioni completate | op/s | 89,880 | 87,890 | 125,191 | 205,466 | 1,415× | 1,408× |
| Checkpoint finale | ms | 0,000 | 0,001 | 3,936 | 4,082 | — | 7.676,084× |
| Riapertura | µs | 618,000 | 624,542 | 629,833 | 717,625 | 1,027× | 1,069× |
| Byte scritti attribuiti dal sistema | MiB | 0,938 | 0,938 | 1,000 | 0,121 | 1,067× | 1,067× |
| Byte letti attribuiti dal sistema | MiB | 0,000 | 0,000 | 0,000 | 0,000 | — | — |
| Picco RSS | MiB | 7,547 | 7,719 | 7,688 | 6,594 | 1,006× | 1,002× |
| File principale | MiB | 0,797 | 0,797 | 0,797 | 0,008 | 1,000× | 1,000× |
| WAL prima del checkpoint | MiB | 0,000 | 0,000 | 0,125 | 0,031 | — | — |

#### 10.000 righe × 64 operazioni

| Indicatore | Unità | V3 prima | V3 dopo | Prefisso trattenuto | Riferimento | Trattenuto/prima | Trattenuto/dopo |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Conferma P50 | ms | 11,691 | 10,949 | 7,846 | 3,964 | 0,716× | 0,720× |
| Conferma P95 | ms | 12,821 | 12,821 | 11,809 | 4,027 | 0,921× | 0,922× |
| Conferma P99 | ms | 13,042 | 12,860 | 12,822 | 7,024 | 0,983× | 1,000× |
| Preparazione P50 | µs | 172,708 | 170,750 | 165,833 | 22,750 | 0,952× | 0,988× |
| Durata totale | ms | 739,681 | 732,823 | 529,936 | 251,254 | 0,720× | 0,728× |
| Operazioni completate | op/s | 86,524 | 87,333 | 120,769 | 254,723 | 1,390× | 1,374× |
| Checkpoint finale | ms | 0,000 | 0,001 | 3,923 | 4,461 | 47.201,301× | 5.545,315× |
| Riapertura | µs | 446,958 | 292,291 | 452,083 | 661,625 | 0,986× | 1,018× |
| Byte scritti attribuiti dal sistema | MiB | 9,250 | 9,250 | 10,000 | 1,012 | 1,081× | 1,081× |
| Byte letti attribuiti dal sistema | MiB | 0,000 | 0,000 | 0,000 | 0,000 | — | — |
| Picco RSS | MiB | 9,703 | 9,719 | 9,766 | 6,844 | 1,008× | 1,006× |
| File principale | MiB | 6,938 | 6,938 | 6,938 | 0,133 | 1,000× | 1,000× |
| WAL prima del checkpoint | MiB | 0,000 | 0,000 | 0,250 | 0,251 | — | — |

#### 100.000 righe × 64 operazioni

| Indicatore | Unità | V3 prima | V3 dopo | Prefisso trattenuto | Riferimento | Trattenuto/prima | Trattenuto/dopo |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Conferma P50 | ms | 11,800 | 11,752 | 7,693 | 3,946 | 0,655× | 0,661× |
| Conferma P95 | ms | 12,820 | 12,814 | 10,928 | 4,026 | 0,853× | 0,854× |
| Conferma P99 | ms | 12,900 | 12,839 | 12,812 | 8,841 | 0,986× | 0,933× |
| Preparazione P50 | µs | 176,500 | 176,459 | 127,291 | 8,875 | 0,946× | 0,721× |
| Durata totale | ms | 755,838 | 748,858 | 516,101 | 251,492 | 0,683× | 0,684× |
| Operazioni completate | op/s | 84,674 | 85,463 | 124,007 | 254,481 | 1,465× | 1,462× |
| Checkpoint finale | ms | 0,000 | 0,001 | 3,669 | 5,492 | — | 5.443,503× |
| Riapertura | µs | 296,250 | 292,583 | 300,042 | 514,375 | 1,010× | 1,031× |
| Byte scritti attribuiti dal sistema | MiB | 9,500 | 9,500 | 10,000 | 1,816 | 1,053× | 1,053× |
| Byte letti attribuiti dal sistema | MiB | 0,000 | 0,000 | 0,000 | 0,000 | — | — |
| Picco RSS | MiB | 14,391 | 14,453 | 14,484 | 9,281 | 1,005× | 1,001× |
| File principale | MiB | 13,750 | 13,750 | 13,750 | 1,477 | 1,000× | 1,000× |
| WAL prima del checkpoint | MiB | 0,000 | 0,000 | 0,250 | 0,251 | — | — |

### Transazioni preparate sullo stesso snapshot

Quattro preparazioni per gruppo, pubblicazione in ordine fisso, ripetizione delle transazioni respinte fino a ottenere gli stessi effetti. Il confronto misura le due revisioni GlifiStore.

[CSV verificato](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/prepared-summary.csv) · [Osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/prepared-raw.jsonl)

#### 10.000 righe × 64 operazioni

| Indicatore | Unità | V3 prima | V3 dopo | Dopo/prima |
| --- | --- | ---: | ---: | ---: |
| Conflitti | unità | 48 | 0 | 0,000× |
| Successi al primo tentativo | unità | 16 | 64 | 4,000× |
| Preparazione | ms | 85,808 | 86,009 | 1,002× |
| Commit al primo tentativo | ms | 173,763 | 694,262 | 4,009× |
| Ripetizione | ms | 504,277 | 0,000 | 0,000× |
| Durata totale | ms | 764,325 | 780,309 | 1,014× |
| Operazioni completate | op/s | 83,734 | 82,019 | 0,986× |
| Byte scritti attribuiti dal sistema | MiB | 9,250 | 9,250 | 1,000× |
| Picco RSS | MiB | 9,719 | 9,812 | 1,013× |
| File principale | MiB | 7,438 | 7,688 | 1,034× |
| Riapertura | µs | 355,875 | 212,917 | 0,529× |

#### 100.000 righe × 64 operazioni

| Indicatore | Unità | V3 prima | V3 dopo | Dopo/prima |
| --- | --- | ---: | ---: | ---: |
| Conflitti | unità | 48 | 0 | 0,000× |
| Successi al primo tentativo | unità | 16 | 64 | 4,000× |
| Preparazione | ms | 825,138 | 826,018 | 1,001× |
| Commit al primo tentativo | ms | 185,813 | 744,164 | 3,890× |
| Ripetizione | ms | 559,225 | 0,000 | 0,000× |
| Durata totale | ms | 1.572,901 | 1.568,895 | 0,995× |
| Operazioni completate | op/s | 40,689 | 40,793 | 1,005× |
| Byte scritti attribuiti dal sistema | MiB | 9,500 | 9,500 | 1,000× |
| Picco RSS | MiB | 13,781 | 13,906 | 1,009× |
| File principale | MiB | 14,250 | 14,500 | 1,018× |
| Riapertura | µs | 229,167 | 230,375 | 0,914× |

### Commit di estensioni fresche

Il nuovo intento sigillato è opzionale e viene ammesso solo nella geometria grande verificata. I due profili minori controllano il fallback. Il caricamento e il commit hanno intervalli separati.

[CSV verificato](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/bulk-summary.csv) · [Osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/bulk-raw.jsonl)

#### 128 righe × 3 colonne

| Indicatore | Unità | V3 prima | V3 dopo | Intento sigillato | Riferimento | Intento/prima | Intento/dopo |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Caricamento | ms | 0,217 | 0,217 | 0,213 | 0,096 | 0,955× | 0,943× |
| Commit | ms | 11,773 | 12,761 | 12,765 | 7,818 | 1,079× | 1,002× |
| Checkpoint finale | ms | 0,000 | 0,000 | 0,000 | 4,041 | — | 0,858× |
| Commit e checkpoint | ms | 11,776 | 12,765 | 12,771 | 11,861 | 1,079× | 1,002× |
| Durata totale | ms | 11,998 | 12,982 | 13,007 | 11,963 | 1,079× | 1,000× |
| Righe durevoli | righe/s | 10.668,482 | 9.859,679 | 9.840,981 | 10.699,807 | 0,927× | 1,000× |
| Scrittura attribuita durante commit | MiB | 0,137 | 0,137 | 0,137 | 0,020 | 1,000× | 1,000× |
| Lettura attribuita durante commit | MiB | 0,000 | 0,000 | 0,000 | 0,000 | — | — |
| CPU durante commit | ms | 0,931 | 0,937 | 0,974 | 0,280 | 0,998× | 0,955× |
| Picco RSS | MiB | 7,266 | 7,297 | 7,281 | 6,578 | 1,002× | 0,994× |
| File principale | MiB | 0,219 | 0,219 | 0,219 | 0,008 | 1,000× | 1,000× |
| WAL prima del checkpoint | MiB | 0,000 | 0,000 | 0,000 | 0,004 | — | — |
| Riapertura | µs | 202,166 | 194,959 | 195,500 | 474,958 | 0,962× | 1,003× |

#### 100.000 righe × 30 colonne

| Indicatore | Unità | V3 prima | V3 dopo | Intento sigillato | Riferimento | Intento/prima | Intento/dopo |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Caricamento | ms | 290,797 | 284,674 | 286,667 | 331,941 | 0,986× | 1,007× |
| Commit | ms | 76,683 | 77,895 | 70,015 | 8,443 | 0,889× | 0,916× |
| Checkpoint finale | ms | 0,000 | 0,001 | 0,001 | 26,089 | — | 1,200× |
| Commit e checkpoint | ms | 76,709 | 77,918 | 70,031 | 35,320 | 0,889× | 0,916× |
| Durata totale | ms | 369,749 | 361,075 | 361,443 | 367,159 | 0,978× | 0,992× |
| Righe durevoli | righe/s | 270.453,435 | 276.950,549 | 276.668,925 | 272.361,410 | 1,023× | 1,008× |
| Scrittura attribuita durante commit | MiB | 52,902 | 52,902 | 52,902 | 14,520 | 1,000× | 1,000× |
| Lettura attribuita durante commit | MiB | 0,000 | 0,000 | 0,000 | 0,000 | — | — |
| CPU durante commit | ms | 58,754 | 60,901 | 53,116 | 23,884 | 0,873× | 0,872× |
| Picco RSS | MiB | 13,781 | 13,781 | 13,734 | 9,469 | 0,998× | 0,997× |
| File principale | MiB | 16,344 | 16,344 | 16,344 | 11,227 | 1,000× | 1,000× |
| WAL prima del checkpoint | MiB | 0,000 | 0,000 | 0,000 | 11,292 | — | — |
| Riapertura | µs | 281,875 | 297,666 | 269,166 | 542,583 | 0,921× | 0,950× |

#### 1.000.000 righe × 30 colonne

| Indicatore | Unità | V3 prima | V3 dopo | Intento sigillato | Riferimento | Intento/prima | Intento/dopo |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Caricamento | ms | 2.838,617 | 2.790,773 | 2.799,333 | 3.269,682 | 0,984× | 1,003× |
| Commit | ms | 655,975 | 659,370 | 573,336 | 9,662 | 0,875× | 0,870× |
| Checkpoint finale | ms | 0,000 | 0,001 | 0,001 | 143,104 | — | 1,114× |
| Commit e checkpoint | ms | 656,001 | 659,394 | 573,361 | 152,791 | 0,875× | 0,870× |
| Durata totale | ms | 3.510,003 | 3.450,193 | 3.374,336 | 3.421,533 | 0,962× | 0,979× |
| Righe durevoli | righe/s | 284.900,041 | 289.838,851 | 296.354,583 | 292.266,639 | 1,040× | 1,021× |
| Scrittura attribuita durante commit | MiB | 547,160 | 547,160 | 368,617 | 123,469 | 0,674× | 0,674× |
| Lettura attribuita durante commit | MiB | 0,000 | 0,000 | 0,000 | 0,000 | — | — |
| CPU durante commit | ms | 635,135 | 637,274 | 547,007 | 141,975 | 0,864× | 0,856× |
| Picco RSS | MiB | 13,906 | 13,906 | 13,891 | 9,672 | 1,002× | 0,998× |
| File principale | MiB | 178,406 | 178,406 | 178,406 | 121,367 | 1,000× | 1,000× |
| WAL prima del checkpoint | MiB | 0,000 | 0,000 | 0,000 | 122,078 | — | — |
| Riapertura | µs | 333,875 | 323,375 | 308,417 | 657,084 | 0,958× | 1,002× |

### Consolidamento di dieci tipi esatti

Ogni braccio verifica tutte le celle dopo riapertura, con NULL e scala DECIMAL. Il precedente consolidamento misto conserva le righe. Le misure si riferiscono a cinque coppie per profilo.

[CSV verificato](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/typed-summary.csv) · [Osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/typed-raw.jsonl)

#### 1.000 righe × 10 colonne

| Indicatore | Unità | Delta prima | Consolidato prima | Delta dopo | Consolidato dopo | Delta dopo/prima | Consolidato dopo/prima |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Caricamento | ms | 2,564 | 2,553 | 2,540 | 2,550 | 0,998× | 1,010× |
| Commit | ms | 12,614 | 12,535 | 13,538 | 12,604 | 1,025× | 1,018× |
| Consolidamento | ms | 0,000 | 9,907 | 0,000 | 14,067 | — | 1,428× |
| File prima del consolidamento | MiB | 0,375 | 0,375 | 0,375 | 0,375 | 1,000× | 1,000× |
| File dopo il consolidamento | MiB | 0,375 | 0,422 | 0,375 | 0,703 | 1,000× | 1,667× |
| Scritture del consolidamento | MiB | 0,000 | 0,082 | 0,000 | 0,512 | — | 6,238× |
| Riapertura | µs | 207,042 | 193,958 | 206,458 | 206,333 | 0,997× | 1,052× |
| Picco RSS | MiB | 8,594 | 8,594 | 8,656 | 9,203 | 1,007× | 1,075× |
| COUNT prima chiamata | ms | 0,590 | 0,562 | 0,595 | 0,654 | 0,999× | 1,171× |
| Intervallo prima chiamata | ms | 0,414 | 0,412 | 0,440 | 0,469 | 1,087× | 1,146× |
| Lookup prima chiamata | µs | 39,375 | 36,875 | 39,250 | 128,583 | 1,015× | 3,708× |
| COUNT caldo P50 | ms | 0,475 | 0,469 | 0,478 | 0,507 | 1,011× | 1,066× |
| Intervallo caldo P50 | ms | 0,380 | 0,377 | 0,396 | 0,427 | 1,038× | 1,128× |
| Lookup caldo P50 | µs | 24,895 | 22,958 | 26,646 | 109,771 | 1,100× | 4,844× |

#### 10.000 righe × 10 colonne

| Indicatore | Unità | Delta prima | Consolidato prima | Delta dopo | Consolidato dopo | Delta dopo/prima | Consolidato dopo/prima |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Caricamento | ms | 19,559 | 20,173 | 19,520 | 19,562 | 1,012× | 0,976× |
| Commit | ms | 22,776 | 22,330 | 22,007 | 22,629 | 0,992× | 1,024× |
| Consolidamento | ms | 0,000 | 10,746 | 0,000 | 28,134 | — | 2,508× |
| File prima del consolidamento | MiB | 1,562 | 1,562 | 1,562 | 1,562 | 1,000× | 1,000× |
| File dopo il consolidamento | MiB | 1,562 | 1,609 | 1,562 | 2,516 | 1,000× | 1,563× |
| Scritture del consolidamento | MiB | 0,000 | 0,082 | 0,000 | 2,859 | — | 34,857× |
| Riapertura | µs | 206,459 | 197,875 | 207,250 | 222,417 | 1,004× | 1,050× |
| Picco RSS | MiB | 11,594 | 11,625 | 11,641 | 12,000 | 1,004× | 1,032× |
| COUNT prima chiamata | ms | 4,760 | 4,842 | 4,906 | 4,599 | 1,029× | 0,970× |
| Intervallo prima chiamata | ms | 3,481 | 3,550 | 3,588 | 3,473 | 1,025× | 0,980× |
| Lookup prima chiamata | µs | 41,125 | 38,666 | 37,292 | 99,250 | 0,907× | 2,612× |
| COUNT caldo P50 | ms | 4,549 | 4,614 | 4,657 | 4,388 | 1,024× | 0,947× |
| Intervallo caldo P50 | ms | 3,400 | 3,489 | 3,548 | 3,433 | 1,047× | 0,985× |
| Lookup caldo P50 | µs | 23,604 | 23,646 | 25,125 | 80,791 | 1,088× | 3,476× |

#### 100.000 righe × 10 colonne

| Indicatore | Unità | Delta prima | Consolidato prima | Delta dopo | Consolidato dopo | Delta dopo/prima | Consolidato dopo/prima |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Caricamento | ms | 187,771 | 187,600 | 187,561 | 185,329 | 0,996× | 0,991× |
| Commit | ms | 116,551 | 114,823 | 113,297 | 112,810 | 0,941× | 0,979× |
| Consolidamento | ms | 0,000 | 12,145 | 0,000 | 178,375 | — | 14,955× |
| File prima del consolidamento | MiB | 13,484 | 13,484 | 13,484 | 13,484 | 1,000× | 1,000× |
| File dopo il consolidamento | MiB | 13,484 | 13,531 | 13,484 | 21,984 | 1,000× | 1,625× |
| Scritture del consolidamento | MiB | 0,000 | 0,082 | 0,000 | 34,480 | — | 420,333× |
| Riapertura | µs | 308,875 | 275,750 | 300,625 | 275,459 | 0,973× | 1,014× |
| Picco RSS | MiB | 13,859 | 13,922 | 14,016 | 14,531 | 1,010× | 1,044× |
| COUNT prima chiamata | ms | 47,442 | 47,401 | 48,871 | 45,077 | 1,026× | 0,953× |
| Intervallo prima chiamata | ms | 35,571 | 35,379 | 36,587 | 34,595 | 1,029× | 0,965× |
| Lookup prima chiamata | µs | 50,959 | 49,291 | 51,083 | 109,041 | 1,085× | 2,329× |
| COUNT caldo P50 | ms | 46,819 | 47,944 | 47,855 | 44,386 | 1,016× | 0,939× |
| Intervallo caldo P50 | ms | 34,282 | 34,506 | 36,134 | 33,595 | 1,042× | 0,975× |
| Lookup caldo P50 | µs | 35,396 | 35,251 | 39,562 | 95,438 | 1,171× | 2,758× |

### Verifica delle richieste I/O del protocollo

Le quattro esecuzioni native con fault engine verificano tutte le celle e registrano le richieste effettive di trasferimento e sincronizzazione. W indica il WAL e M il file principale. I byte richiesti non sono una misura di traffico fisico o di scritture attribuite dal sistema. [Testimone completo](durable-protocol-witness.json).

| Righe × colonne | Percorso | Pagine fresche | WAL (B) | File principale (B) | Privato (B) | Sync |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| 128 × 3 | fallback | 7 | 11242 | 131072 | 0 | WMW |
| 100000 × 30 | fallback | 1039 | 17048072 | 17039360 | 16785334 | WMW |
| 1000000 × 30 | ordinary | 11411 | 187231848 | 186974208 | 186727840 | WMW |
| 1000000 × 30 | intent | 11411 | 208 | 186974208 | 186727840 | WMWMW |


## Campagna specifica JOIN su chiavi composte

Otto profili con cinque osservazioni indipendenti per ciascun braccio delta e consolidato, precedente e candidato, e per il motore SQL di riferimento. Ogni query misurata restituisce sei celle ordinate per ogni coppia corrispondente e soddisfa l'oracolo indipendente completo di coppie e valori. I descrittori nativi vengono verificati dopo la misura per accertare la rappresentazione fisica.

La prima query segue la riapertura del database durevole. La popolazione dei campioni caldi esclude la prima query. Ogni latenza misura la chiamata pubblica di query, inclusi binding, letture delle sorgenti, JOIN, ordinamento richiesto e materializzazione. Le misure di processo nel ciclo comprendono la verifica indipendente dopo ogni chiamata. Il picco RSS include la preparazione e la riapertura, con una misura separata del picco precedente al ciclo.

Il piccolo profilo USING raggiunge la soglia di ammissione inline. Il piccolo profilo ON usa il comparatore ordinario. I profili USING/NATURAL inline e paginati esercitano tuple di interi con segno ripetute e sorgenti promosse. Il profilo ON selettivo si avvicina al limite del lavoro logico delle coppie nell'algoritmo ordinario. Il profilo ON skew presenta tuple destre ripetute. Le verifiche native di fallimento SQL avvengono fuori dagli intervalli misurati e comprendono errori di proiezione e precedenza del limite di lavoro ON. Il motore di riferimento adotta il proprio contratto per il limite di lavoro e la divisione.

[CSV completo](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/compound-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/compound-raw.jsonl) · [Ambiente](compound-environment.json) · [Comandi](compound-commands.jsonl)

### Mediana delle query calde

| Profilo | Sinistra × destra | Coppie | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Speedup delta | Speedup consolidato |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| using-small | 16 × 8 | 15 | 18,83 µs | 16,92 µs | 17,04 µs | 16,42 µs | 25,08 µs | 1,148× | 1,018× |
| using-inline | 4.096 × 64 | 7.710 | 4,093 ms | 2,794 ms | 4,135 ms | 2,900 ms | 3,178 ms | 1,457× | 1,425× |
| natural-inline | 4.096 × 64 | 7.710 | 4,085 ms | 2,809 ms | 4,140 ms | 2,892 ms | 3,135 ms | 1,450× | 1,434× |
| using-paged | 20.000 × 20.000 | 37.646 | 1.622,970 ms | 334,508 ms | 1.627,863 ms | 336,228 ms | 28,610 ms | 4,848× | 4,821× |
| natural-paged | 20.000 × 20.000 | 18.823 | 294,632 ms | 94,924 ms | 295,343 ms | 96,653 ms | 20,739 ms | 3,105× | 3,067× |
| on-small | 16 × 8 | 15 | 52,96 µs | 50,67 µs | 45,96 µs | 50,42 µs | 25,00 µs | 0,985× | 0,972× |
| on-selective | 1.024 × 1.024 | 963 | 316,732 ms | 628,58 µs | 315,106 ms | 708,58 µs | 960,08 µs | 505,429× | 444,705× |
| on-skew | 512 × 256 | 15.392 | 35,167 ms | 3,227 ms | 35,364 ms | 3,234 ms | 5,238 ms | 11,029× | 11,012× |

Lo speedup è l'inverso della mediana dei cinque rapporti appaiati candidato/precedente delle mediane calde. Valori superiori a uno indicano una riduzione della latenza.

### Picco della memoria residente fino alla fine delle query

| Profilo | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: |
| using-small | 7,859 MiB | 8,062 MiB | 8,578 MiB | 8,719 MiB | 6,797 MiB |
| using-inline | 10,328 MiB | 10,906 MiB | 10,719 MiB | 11,250 MiB | 9,141 MiB |
| natural-inline | 10,391 MiB | 10,906 MiB | 10,641 MiB | 11,266 MiB | 9,125 MiB |
| using-paged | 26,828 MiB | 24,406 MiB | 30,922 MiB | 28,453 MiB | 21,156 MiB |
| natural-paged | 22,953 MiB | 20,547 MiB | 27,094 MiB | 24,688 MiB | 13,766 MiB |
| on-small | 7,828 MiB | 8,062 MiB | 8,328 MiB | 8,797 MiB | 6,781 MiB |
| on-selective | 8,500 MiB | 8,984 MiB | 9,375 MiB | 9,875 MiB | 7,344 MiB |
| on-skew | 11,453 MiB | 12,016 MiB | 11,812 MiB | 12,375 MiB | 11,047 MiB |

### Risultati completi per profilo

Il rapporto candidato/precedente è la mediana dei rapporti delle singole osservazioni appaiate. Un trattino indica un rapporto indisponibile per un denominatore nullo. Il throughput usa la somma degli intervalli delle chiamate pubbliche di query. Un rapporto superiore a uno indica un aumento del throughput.

#### using-small · 16 × 8 righe sorgente · 15 coppie risultanti

32 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 244,08 µs | 270,12 µs | 399,38 µs | 401,54 µs | 90,04 µs | 1,107× | 1,080× |
| Query calda P50 | 18,83 µs | 16,92 µs | 17,04 µs | 16,42 µs | 25,08 µs | 0,871× | 0,983× |
| Query calda P95 | 29,58 µs | 32,17 µs | 32,46 µs | 35,79 µs | 37,50 µs | 1,087× | 1,100× |
| Somma delle durate delle query | 910,13 µs | 897,38 µs | 1,049 ms | 1,028 ms | 930,00 µs | 0,940× | 1,032× |
| Righe restituite/s | 527.399 | 534.892 | 457.378 | 466.719 | 516.130 | 1,063× | 0,969× |
| Preparazione durevole e chiusura | 44,282 ms | 45,063 ms | 59,626 ms | 59,017 ms | 20,984 ms | 1,018× | 0,990× |
| Riapertura | 276,38 µs | 302,92 µs | 387,21 µs | 480,29 µs | 572,29 µs | 1,082× | 1,060× |
| Ciclo di query compreso oracolo | 947,79 µs | 936,33 µs | 1,078 ms | 1,060 ms | 959,38 µs | 0,944× | 1,034× |
| CPU del processo nel ciclo di query | 958,00 µs | 949,00 µs | 1,116 ms | 1,093 ms | 992,00 µs | 0,952× | 1,032× |
| Picco RSS prima delle query | 7,109 MiB | 7,188 MiB | 7,719 MiB | 7,766 MiB | 6,609 MiB | 1,018× | 1,006× |
| Picco RSS fino alla fine delle query | 7,859 MiB | 8,062 MiB | 8,578 MiB | 8,719 MiB | 6,797 MiB | 1,032× | 1,016× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |

#### using-inline · 4.096 × 64 righe sorgente · 7.710 coppie risultanti

7 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 4,458 ms | 3,314 ms | 4,647 ms | 3,520 ms | 3,633 ms | 0,754× | 0,755× |
| Query calda P50 | 4,093 ms | 2,794 ms | 4,135 ms | 2,900 ms | 3,178 ms | 0,686× | 0,702× |
| Query calda P95 | 4,150 ms | 2,899 ms | 4,167 ms | 2,985 ms | 3,241 ms | 0,696× | 0,714× |
| Somma delle durate delle query | 28,964 ms | 20,146 ms | 29,510 ms | 21,008 ms | 22,518 ms | 0,697× | 0,712× |
| Righe restituite/s | 1.863.340 | 2.679.010 | 1.828.887 | 2.568.986 | 2.396.705 | 1,434× | 1,405× |
| Preparazione durevole e chiusura | 47,763 ms | 47,534 ms | 62,827 ms | 62,446 ms | 23,343 ms | 0,995× | 1,023× |
| Riapertura | 209,79 µs | 213,96 µs | 204,83 µs | 211,04 µs | 429,50 µs | 1,005× | 1,028× |
| Ciclo di query compreso oracolo | 31,371 ms | 22,559 ms | 31,889 ms | 23,389 ms | 24,929 ms | 0,720× | 0,734× |
| CPU del processo nel ciclo di query | 31,065 ms | 22,268 ms | 31,571 ms | 23,082 ms | 24,938 ms | 0,718× | 0,732× |
| Picco RSS prima delle query | 8,312 MiB | 8,438 MiB | 8,578 MiB | 8,688 MiB | 7,000 MiB | 1,015× | 1,013× |
| Picco RSS fino alla fine delle query | 10,328 MiB | 10,906 MiB | 10,719 MiB | 11,250 MiB | 9,141 MiB | 1,056× | 1,048× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 1,312 MiB | 0,902 MiB | 1,312 MiB | 0,902 MiB | 0,000 MiB | 0,688× | 0,688× |

#### natural-inline · 4.096 × 64 righe sorgente · 7.710 coppie risultanti

7 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 4,537 ms | 3,272 ms | 4,593 ms | 3,469 ms | 3,517 ms | 0,722× | 0,749× |
| Query calda P50 | 4,085 ms | 2,809 ms | 4,140 ms | 2,892 ms | 3,135 ms | 0,690× | 0,697× |
| Query calda P95 | 4,121 ms | 2,871 ms | 4,186 ms | 2,959 ms | 3,154 ms | 0,700× | 0,707× |
| Somma delle durate delle query | 29,068 ms | 20,164 ms | 29,459 ms | 20,940 ms | 22,315 ms | 0,694× | 0,711× |
| Righe restituite/s | 1.856.707 | 2.676.591 | 1.832.043 | 2.577.384 | 2.418.553 | 1,440× | 1,407× |
| Preparazione durevole e chiusura | 46,839 ms | 47,103 ms | 60,979 ms | 61,132 ms | 23,835 ms | 0,997× | 1,019× |
| Riapertura | 212,12 µs | 215,08 µs | 208,75 µs | 215,79 µs | 439,38 µs | 1,016× | 1,034× |
| Ciclo di query compreso oracolo | 31,492 ms | 22,586 ms | 31,827 ms | 23,394 ms | 24,691 ms | 0,717× | 0,732× |
| CPU del processo nel ciclo di query | 31,159 ms | 22,285 ms | 31,539 ms | 23,109 ms | 24,701 ms | 0,716× | 0,731× |
| Picco RSS prima delle query | 8,297 MiB | 8,438 MiB | 8,578 MiB | 8,672 MiB | 6,984 MiB | 1,019× | 1,015× |
| Picco RSS fino alla fine delle query | 10,391 MiB | 10,906 MiB | 10,641 MiB | 11,266 MiB | 9,125 MiB | 1,054× | 1,059× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 1,312 MiB | 0,902 MiB | 1,312 MiB | 0,902 MiB | 0,000 MiB | 0,688× | 0,688× |

#### using-paged · 20.000 × 20.000 righe sorgente · 37.646 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 1.622,901 ms | 336,062 ms | 1.625,262 ms | 337,466 ms | 30,700 ms | 0,207× | 0,207× |
| Query calda P50 | 1.622,970 ms | 334,508 ms | 1.627,863 ms | 336,228 ms | 28,610 ms | 0,206× | 0,207× |
| Query calda P95 | 1.634,043 ms | 335,772 ms | 1.647,892 ms | 341,127 ms | 28,755 ms | 0,205× | 0,206× |
| Somma delle durate delle query | 8.130,873 ms | 1.675,699 ms | 8.176,087 ms | 1.691,658 ms | 144,645 ms | 0,206× | 0,207× |
| Righe restituite/s | 23.150 | 112.329 | 23.022 | 111.270 | 1.301.322 | 4,845× | 4,833× |
| Preparazione durevole e chiusura | 72,942 ms | 75,931 ms | 102,725 ms | 100,504 ms | 43,812 ms | 1,021× | 0,984× |
| Riapertura | 235,83 µs | 240,25 µs | 251,79 µs | 275,54 µs | 490,33 µs | 1,017× | 1,063× |
| Ciclo di query compreso oracolo | 8.139,509 ms | 1.684,115 ms | 8.184,760 ms | 1.700,429 ms | 153,449 ms | 0,207× | 0,208× |
| CPU del processo nel ciclo di query | 8.128,736 ms | 1.677,581 ms | 8.168,765 ms | 1.689,449 ms | 153,466 ms | 0,207× | 0,207× |
| Picco RSS prima delle query | 12,609 MiB | 12,734 MiB | 18,172 MiB | 18,375 MiB | 7,766 MiB | 1,012× | 1,009× |
| Picco RSS fino alla fine delle query | 26,828 MiB | 24,406 MiB | 30,922 MiB | 28,453 MiB | 21,156 MiB | 0,908× | 0,920× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 25,859 MiB | 24,473 MiB | 25,859 MiB | 24,473 MiB | 0,000 MiB | 0,946× | 0,946× |

#### natural-paged · 20.000 × 20.000 righe sorgente · 18.823 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 297,199 ms | 96,420 ms | 296,609 ms | 97,186 ms | 22,726 ms | 0,324× | 0,328× |
| Query calda P50 | 294,632 ms | 94,924 ms | 295,343 ms | 96,653 ms | 20,739 ms | 0,322× | 0,326× |
| Query calda P95 | 297,146 ms | 95,197 ms | 296,265 ms | 97,006 ms | 21,313 ms | 0,321× | 0,328× |
| Somma delle durate delle query | 1.477,895 ms | 476,435 ms | 1.479,956 ms | 484,765 ms | 106,432 ms | 0,323× | 0,328× |
| Righe restituite/s | 63.682 | 197.540 | 63.593 | 194.146 | 884.272 | 3,098× | 3,053× |
| Preparazione durevole e chiusura | 72,542 ms | 74,726 ms | 99,265 ms | 98,992 ms | 44,792 ms | 1,016× | 1,034× |
| Riapertura | 248,67 µs | 237,08 µs | 247,12 µs | 246,29 µs | 448,67 µs | 1,065× | 1,020× |
| Ciclo di query compreso oracolo | 1.482,035 ms | 480,586 ms | 1.484,227 ms | 488,905 ms | 110,621 ms | 0,325× | 0,329× |
| CPU del processo nel ciclo di query | 1.475,040 ms | 474,799 ms | 1.476,625 ms | 483,037 ms | 110,637 ms | 0,322× | 0,327× |
| Picco RSS prima delle query | 12,594 MiB | 12,703 MiB | 18,156 MiB | 18,344 MiB | 7,766 MiB | 1,009× | 1,009× |
| Picco RSS fino alla fine delle query | 22,953 MiB | 20,547 MiB | 27,094 MiB | 24,688 MiB | 13,766 MiB | 0,896× | 0,913× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 16,504 MiB | 15,117 MiB | 16,504 MiB | 15,117 MiB | 0,000 MiB | 0,916× | 0,916× |

#### on-small · 16 × 8 righe sorgente · 15 coppie risultanti

32 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 253,08 µs | 262,04 µs | 406,21 µs | 420,54 µs | 82,17 µs | 1,040× | 1,055× |
| Query calda P50 | 52,96 µs | 50,67 µs | 45,96 µs | 50,42 µs | 25,00 µs | 1,015× | 1,029× |
| Query calda P95 | 63,50 µs | 63,04 µs | 57,88 µs | 64,42 µs | 35,33 µs | 1,069× | 1,032× |
| Somma delle durate delle query | 1,951 ms | 1,955 ms | 1,862 ms | 2,111 ms | 918,33 µs | 1,022× | 1,067× |
| Righe restituite/s | 246.032 | 245.519 | 257.840 | 227.349 | 522.688 | 0,978× | 0,937× |
| Preparazione durevole e chiusura | 44,560 ms | 44,128 ms | 55,069 ms | 55,393 ms | 21,028 ms | 0,990× | 1,017× |
| Riapertura | 262,21 µs | 243,17 µs | 372,62 µs | 336,17 µs | 482,38 µs | 1,002× | 0,942× |
| Ciclo di query compreso oracolo | 1,986 ms | 1,988 ms | 1,890 ms | 2,145 ms | 954,71 µs | 1,022× | 1,066× |
| CPU del processo nel ciclo di query | 1,998 ms | 1,998 ms | 1,918 ms | 2,177 ms | 968,00 µs | 1,021× | 1,066× |
| Picco RSS prima delle query | 7,094 MiB | 7,188 MiB | 7,500 MiB | 7,844 MiB | 6,594 MiB | 1,013× | 1,046× |
| Picco RSS fino alla fine delle query | 7,828 MiB | 8,062 MiB | 8,328 MiB | 8,797 MiB | 6,781 MiB | 1,030× | 1,054× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |

#### on-selective · 1.024 × 1.024 righe sorgente · 963 coppie risultanti

3 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 323,424 ms | 861,67 µs | 319,760 ms | 999,96 µs | 1,100 ms | 0,003× | 0,003× |
| Query calda P50 | 316,732 ms | 628,58 µs | 315,106 ms | 708,58 µs | 960,08 µs | 0,002× | 0,002× |
| Query calda P95 | 319,471 ms | 658,79 µs | 319,550 ms | 742,71 µs | 971,96 µs | 0,002× | 0,002× |
| Somma delle durate delle query | 958,473 ms | 2,140 ms | 955,555 ms | 2,449 ms | 3,023 ms | 0,002× | 0,003× |
| Righe restituite/s | 3.014 | 1.349.921 | 3.023 | 1.179.806 | 955.818 | 445,681× | 390,228× |
| Preparazione durevole e chiusura | 47,267 ms | 46,899 ms | 58,482 ms | 58,242 ms | 21,634 ms | 0,987× | 0,986× |
| Riapertura | 212,08 µs | 215,12 µs | 206,67 µs | 212,38 µs | 446,62 µs | 1,028× | 1,047× |
| Ciclo di query compreso oracolo | 958,604 ms | 2,274 ms | 955,685 ms | 2,582 ms | 3,153 ms | 0,002× | 0,003× |
| CPU del processo nel ciclo di query | 957,725 ms | 2,282 ms | 954,747 ms | 2,591 ms | 3,163 ms | 0,002× | 0,003× |
| Picco RSS prima delle query | 7,734 MiB | 7,844 MiB | 8,516 MiB | 8,641 MiB | 6,922 MiB | 1,016× | 1,015× |
| Picco RSS fino alla fine delle query | 8,500 MiB | 8,984 MiB | 9,375 MiB | 9,875 MiB | 7,344 MiB | 1,055× | 1,053× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,281 MiB | 0,000 MiB | 0,281 MiB | 0,000 MiB | 0,000 MiB | 0,000× | 0,000× |

#### on-skew · 512 × 256 righe sorgente · 15.392 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 36,108 ms | 3,925 ms | 36,105 ms | 3,889 ms | 5,822 ms | 0,109× | 0,110× |
| Query calda P50 | 35,167 ms | 3,227 ms | 35,364 ms | 3,234 ms | 5,238 ms | 0,091× | 0,091× |
| Query calda P95 | 36,600 ms | 3,301 ms | 35,787 ms | 3,293 ms | 5,256 ms | 0,090× | 0,092× |
| Somma delle durate delle query | 179,155 ms | 16,947 ms | 177,519 ms | 16,960 ms | 27,002 ms | 0,094× | 0,096× |
| Righe restituite/s | 429.573 | 4.541.106 | 433.531 | 4.537.725 | 2.850.111 | 10,658× | 10,447× |
| Preparazione durevole e chiusura | 43,835 ms | 42,934 ms | 55,762 ms | 55,351 ms | 21,963 ms | 1,005× | 0,979× |
| Riapertura | 206,79 µs | 215,25 µs | 216,88 µs | 213,58 µs | 436,33 µs | 1,041× | 1,023× |
| Ciclo di query compreso oracolo | 182,464 ms | 20,136 ms | 180,824 ms | 20,171 ms | 30,256 ms | 0,110× | 0,112× |
| CPU del processo nel ciclo di query | 182,209 ms | 19,949 ms | 180,593 ms | 20,026 ms | 30,266 ms | 0,109× | 0,111× |
| Picco RSS prima delle query | 7,641 MiB | 7,812 MiB | 8,297 MiB | 8,438 MiB | 6,844 MiB | 1,022× | 1,017× |
| Picco RSS fino alla fine delle query | 11,453 MiB | 12,016 MiB | 11,812 MiB | 12,375 MiB | 11,047 MiB | 1,049× | 1,048× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,605 MiB | 0,605 MiB | 0,605 MiB | 0,605 MiB | 0,000 MiB | 1,000× | 1,000× |

