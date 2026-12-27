# Qualificazione appaiata di concorrenza, commit e letture V3

355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `4cf2405963b5f9bee1638f368d498d20704279dd`. Manifesto candidato `e09013a0a47f134c63c341ff4b1ebe2ed74ae6a97ca7031f5c4db53e9e0fe2a8`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 446.398,02 → 455.828,69 | 1.020× [1.019, 1.030] | 368.232,14 → 355.967,58 | 0.970× [0.951, 0.981] | 354.675,58 |
| Lettura completata · P50 | µs | 18,416 → 18,084 | 0.977× [0.971, 0.982] | 24,667 → 24,834 | 1.008× [1.007, 1.013] | 15,396 |
| Lettura completata · P99 | µs | 57,625 → 57,792 | 0.971× [0.965, 1.034] | 86,958 → 89,541 | 1.030× [0.917, 1.103] | 87,083 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 708,29 → 706,27 | 0.994× [0.989, 0.997] | 739,00 → 730,88 | 0.988× [0.975, 0.991] | 614,08 |
| Picco RSS del processo a fine telemetria | MiB | 10,969 → 11,125 | 1.014× [0.997, 1.019] | 12,438 → 12,422 | 0.999× [0.996, 1.004] | 8,203 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 85,65 → 87,99 | 1.027× [1.009, 1.033] | 93,26 → 85,67 | 0.967× [0.899, 0.992] | 251,88 |
| Operazioni completate, checkpoint finale incluso | op/s | 685,19 → 703,89 | 1.027× [1.009, 1.033] | 746,08 → 685,35 | 0.967× [0.899, 0.992] | 2.015,04 |
| Letture completate | op/s | 599,54 → 615,90 | 1.027× [1.009, 1.033] | 652,82 → 599,68 | 0.967× [0.899, 0.992] | 1.809,31 |
| Scrittura completata · P95 | ms | 12,880 → 12,958 | 1.000× [0.963, 1.008] | 11,902 → 12,931 | 1.011× [1.005, 1.170] | 4,024 |
| Lettura completata · P99 | µs | 349,750 → 384,750 | 1.100× [1.015, 1.144] | 459,583 → 526,417 | 1.145× [1.026, 1.267] | 149,667 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 10,27 → 7,64 | 1.011× [0.737, 1.025] | 9,39 → 10,50 | 1.070× [0.941, 1.142] | 7,01 |
| Picco RSS del processo a fine telemetria | MiB | 10,766 → 10,844 | 1.006× [1.003, 1.007] | 11,953 → 12,062 | 1.009× [0.997, 1.021] | 7,750 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 351.745,5 → 353.613,4 | 1.015× [0.995, 1.022] | 353.586,8 → 353.685,0 | 0.996× [0.996, 1.000] | 310.299,3 |
| Commit e checkpoint | ms | 575,243 → 574,638 | 0.999× [0.982, 1.002] | 580,937 → 584,374 | 0.997× [0.994, 1.135] | 113,792 |
| Righe durevoli | righe/s | 290.909,0 → 294.372,5 | 1.012× [0.999, 1.019] | 292.724,9 → 293.104,8 | 0.997× [0.974, 1.001] | 299.688,0 |
| Righe, tutte le fasi previste | righe/s | 290.909,0 → 294.372,5 | 1.012× [0.999, 1.019] | 217.960,2 → 217.342,5 | 0.992× [0.967, 1.000] | 299.688,0 |
| File principale | MiB | 129,797 → 129,812 | 1.000× [1.000, 1.000] | 240,469 → 240,500 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,905 | 0.988× [0.974, 1.000] | 5,631 → 5,632 | 1.000× [1.000, 1.000] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 15,203 → 14,984 | 0.983× [0.983, 0.995] | 15,844 → 15,609 | 0.988× [0.985, 0.988] | 11,953 |
| Riapertura | ms | 0,385 → 0,380 | 0.986× [0.699, 1.178] | 0,374 → 0,398 | 0.973× [0.958, 1.205] | 1,052 |
| SUM filtrata · prima chiamata | ms | 82,871 → 82,889 | 0.992× [0.972, 1.028] | 78,047 → 77,738 | 1.003× [0.962, 1.078] | 57,720 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 178,167 → 175 | 0.982× [0.858, 1.183] | 375,291 → 355,833 | 1.023× [0.910, 1.063] | 193,333 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,292 → 2,583 | 1.127× [0.893, 1.170] | 2,250 → 2,250 | 1.000× [0.962, 1.015] | 21,958 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 10,486 → 10,550 | 1.013× [0.953, 1.038] | 12,884 → 12,949 | 1.003× [0.999, 1.005] | 11,198 |
| Ordinamento non indicizzato · P50 | ms | 22,986 → 23,281 | 1.013× [0.982, 1.099] | 25,266 → 25,382 | 1.011× [1.005, 1.015] | 34,309 |
| JOIN e aggregazione · P50 | ms | 20,646 → 20,064 | 0.977× [0.961, 1.196] | 22,992 → 21,432 | 0.955× [0.897, 0.986] | 23,555 |
| JOIN di tre tabelle · P50 | µs | 117,500 → 92,833 | 0.898× [0.702, 0.902] | 132,666 → 130,417 | 0.970× [0.839, 1.102] | 66,291 |
| Funzione finestra di rango · P50 | µs | 99,625 → 101,833 | 1.022× [0.997, 1.052] | 126,875 → 126,750 | 0.999× [0.990, 1.063] | 140,875 |
| Picco RSS del processo a fine telemetria | MiB | 37,250 → 37,391 | 1.003× [1.002, 1.004] | 37,500 → 37,594 | 1.002× [0.998, 1.003] | 26,562 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 4,584 → 4,625 | 1.009× [1.009, 1.009] | 5,491 → 7,774 | 1.416× [1.416, 1.416] | 6,858 |
| Durata totale della scansione | ms | 400,172 → 406,598 | 1.016× [1.016, 1.016] | 414,083 → 360,384 | 0.870× [0.870, 0.870] | 473,776 |
| Lettura logica con aperture e verifica | GiB/s | 2,499 → 2,459 | 0.984× [0.984, 0.984] | 2,415 → 2,775 | 1.149× [1.149, 1.149] | 2,111 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,133 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,384 | 0.998× [0.998, 0.998] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 56,312 → 56,453 | 1.002× [1.002, 1.002] | 56,328 → 56,641 | 1.006× [1.006, 1.006] | 46,406 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,753 → 2,746 | 0.997× [0.997, 0.997] | 2,751 → 2,734 | 0.994× [0.994, 0.994] | 7,296 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 12,458 |
| Operazioni completate (totale) | op/s | 142.456,33 → 140.714,08 | 0.987× [0.979, 1.011] | 81.742,34 → 81.488,64 | 0.997× [0.986, 1.020] | 248.372,72 |
| Letture completate | op/s | 142.456,33 → 140.714,08 | 0.987× [0.979, 1.011] | 81.742,34 → 81.488,64 | 0.997× [0.986, 1.020] | 248.372,72 |
| Lettura completata · frequenza di servizio | op/s | 146.557,98 → 144.711,50 | 0.988× [0.980, 1.009] | 83.025,80 → 82.874,88 | 0.998× [0.987, 1.019] | 263.794,06 |
| Preparazione | ms | 29,301 → 28,470 | 1.009× [0.862, 1.086] | 46,068 → 45,571 | 0.989× [0.960, 1.128] | 19,063 |
| Durata totale del carico | ms | 1,797 → 1,819 | 1.013× [0.989, 1.022] | 3,132 → 3,142 | 1.003× [0.981, 1.015] | 1,031 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 11,354 → 11,375 | 0.993× [0.991, 1.015] | 19,646 → 19,333 | 0.960× [0.957, 1.092] | 3,667 |
| Lettura completata · P95 | µs | 13,917 → 14,208 | 1.039× [0.921, 1.089] | 25,042 → 24,834 | 0.990× [0.928, 1.055] | 4,042 |
| Lettura completata · P99 | µs | 20,833 → 19,791 | 0.954× [0.950, 1.070] | 39,125 → 36,459 | 1.007× [0.880, 1.011] | 6,709 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,917 | 1.046× [1.000, 1.048] | 0,875 → 0,958 | 1.000× [1.000, 1.095] | 3,500 |
| Lettura completata · massimo dei campioni | µs | 38,959 → 34,792 | 0.958× [0.890, 0.964] | 68,375 → 71,667 | 1.013× [1.003, 1.048] | 14,209 |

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
| Picco RSS | MiB | 9,469 → 9,484 | 1.002× [0.998, 1.002] | 9,906 → 9,906 | 1.000× [1.000, 1.003] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1036 → 1,1167 | 1.007× [1.002, 1.089] | 1,1060 → 1,1163 | 1.013× [0.999, 1.028] | 1,3998 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2 → 1 | 1.000× [0.500, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 1 |
| CPU di sistema | µs | 400 → 411 | 1.028× [0.905, 1.087] | 332 → 326 | 1.000× [0.970, 1.018] | 322 |
| CPU totale | ms | 1,830 → 1,851 | 1.013× [0.982, 1.020] | 3,163 → 3,176 | 1.002× [0.986, 1.014] | 1,061 |
| CPU utente | ms | 1,449 → 1,455 | 1.004× [0.993, 1.017] | 2,872 → 2,868 | 1.002× [0.988, 1.013] | 0,731 |
| Occupazione CPU del processo | % | 101,84 → 101,65 | 0.998× [0.992, 1.000] | 100,85 → 100,90 | 0.999× [0.999, 1.005] | 102,38 |
| RSS corrente a fine telemetria | MiB | 9,375 → 9,391 | 1.002× [0.998, 1.002] | 9,797 → 9,797 | 1.000× [1.000, 1.003] | 6,828 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 1,983 → 2,040 | 1.029× [1.015, 1.078] | 3,471 → 3,518 | 1.013× [1.008, 1.016] | 1,426 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 16 → 20 | 1.200× [1.111, 1.250] | 24 → 23 | 0.958× [0.917, 1.136] | 4 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,469 → 9,484 | 1.002× [0.998, 1.002] | 9,906 → 9,906 | 1.000× [1.000, 1.003] | 6,859 |
| Intervallo wall della telemetria | ms | 1,797 → 1,819 | 1.013× [0.989, 1.022] | 3,132 → 3,142 | 1.003× [0.981, 1.015] | 1,031 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 10,833 |
| Operazioni completate (totale) | op/s | 244.542,22 → 242.903,49 | 0.993× [0.987, 1.001] | 154.575,74 → 154.139,52 | 0.993× [0.990, 1.008] | 328.723,08 |
| Letture completate | op/s | 244.542,22 → 242.903,49 | 0.993× [0.987, 1.001] | 154.575,74 → 154.139,52 | 0.993× [0.990, 1.008] | 328.723,08 |
| Lettura completata · frequenza di servizio | op/s | 125.521,64 → 125.995,91 | 0.996× [0.991, 1.004] | 79.183,35 → 79.112,47 | 0.994× [0.994, 1.002] | 177.821,06 |
| Preparazione | ms | 28,029 → 29,191 | 1.044× [0.994, 1.071] | 47,570 → 45,918 | 0.954× [0.948, 1.075] | 18,395 |
| Durata totale del carico | ms | 2,094 → 2,108 | 1.007× [0.999, 1.014] | 3,312 → 3,322 | 1.007× [0.992, 1.010] | 1,558 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 12,479 → 12,604 | 0.978× [0.976, 1.012] | 21,250 → 21,292 | 0.999× [0.993, 1.008] | 4,166 |
| Lettura completata · P95 | µs | 16,500 → 15,916 | 0.960× [0.907, 1.048] | 25,750 → 25,959 | 1.003× [0.987, 1.011] | 11,375 |
| Lettura completata · P99 | µs | 30,333 → 27,125 | 0.989× [0.793, 1.092] | 40,458 → 40,833 | 1.018× [0.851, 1.022] | 16,542 |
| Lettura completata · minimo dei campioni | µs | 0,917 → 0,959 | 1.047× [0.957, 1.091] | 0,917 → 0,875 | 1.000× [0.954, 1.045] | 2,250 |
| Lettura completata · massimo dei campioni | µs | 83,041 → 77,541 | 0.953× [0.918, 1.004] | 115,334 → 110,792 | 0.959× [0.954, 1.015] | 31,167 |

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
| Picco RSS | MiB | 9,672 → 9,672 | 1.002× [0.997, 1.002] | 10,234 → 10,203 | 0.995× [0.995, 0.998] | 7,016 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 2,0269 → 1,7336 | 0.855× [0.842, 1.016] | 2,1090 → 2,1246 | 1.020× [1.002, 1.919] | 1,9562 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 7 → 7 | 1.000× [0.700, 2.000] | 5 → 5 | 1.000× [0.800, 1.250] | 113 |
| CPU di sistema | ms | 1,080 → 1,058 | 0.991× [0.949, 1.010] | 0,701 → 0,721 | 0.992× [0.986, 1.064] | 1,026 |
| CPU totale | ms | 4,186 → 4,170 | 1.003× [0.996, 1.003] | 6,592 → 6,587 | 1.005× [0.996, 1.007] | 2,890 |
| CPU utente | ms | 3,106 → 3,140 | 1.008× [1.001, 1.013] | 5,891 → 5,877 | 0.998× [0.998, 1.009] | 1,860 |
| Occupazione CPU del processo | % | 199,93 → 198,20 | 0.990× [0.990, 1.004] | 199,18 → 199,77 | 1.000× [0.996, 1.005] | 181,30 |
| RSS corrente a fine telemetria | MiB | 9,469 → 9,469 | 1.002× [0.997, 1.002] | 10,016 → 9,984 | 0.995× [0.995, 0.998] | 6,969 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,247 → 3,690 | 0.867× [0.848, 1.015] | 6,991 → 7,072 | 1.012× [1.009, 1.938] | 3,199 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 29 → 29 | 1.000× [0.938, 1.000] | 44 → 42 | 0.932× [0.913, 1.024] | 11 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,672 → 9,672 | 1.002× [0.997, 1.002] | 10,234 → 10,203 | 0.995× [0.995, 0.998] | 7,016 |
| Intervallo wall della telemetria | ms | 2,094 → 2,108 | 1.007× [0.999, 1.014] | 3,312 → 3,322 | 1.007× [0.992, 1.010] | 1,558 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 13,125 |
| Operazioni completate (totale) | op/s | 430.169,32 → 424.228,94 | 0.984× [0.833, 1.102] | 288.681,08 → 286.928,53 | 0.992× [0.983, 0.994] | 423.833,69 |
| Letture completate | op/s | 430.169,32 → 424.228,94 | 0.984× [0.833, 1.102] | 288.681,08 → 286.928,53 | 0.992× [0.983, 0.994] | 423.833,69 |
| Lettura completata · frequenza di servizio | op/s | 111.345,86 → 109.697,35 | 0.977× [0.846, 1.066] | 74.703,25 → 73.676,89 | 0.988× [0.964, 0.996] | 116.160,01 |
| Preparazione | ms | 26,789 → 24,755 | 0.988× [0.844, 1.042] | 44,299 → 42,449 | 0.989× [0.958, 0.994] | 17,966 |
| Durata totale del carico | ms | 2,380 → 2,414 | 1.017× [0.907, 1.201] | 3,547 → 3,569 | 1.008× [1.006, 1.017] | 2,416 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 13,625 → 13,584 | 1.002× [0.989, 1.006] | 21,938 → 22,083 | 1.004× [0.995, 1.017] | 6,854 |
| Lettura completata · P95 | µs | 18,583 → 18,416 | 0.969× [0.934, 1.557] | 27,584 → 27,458 | 1.015× [0.995, 1.050] | 19,750 |
| Lettura completata · P99 | µs | 34,333 → 31,584 | 1.008× [0.860, 1.124] | 61,917 → 64,958 | 1.093× [0.972, 1.094] | 27,250 |
| Lettura completata · minimo dei campioni | µs | 1 → 1,042 | 1.042× [1.000, 1.083] | 0,958 → 1 | 1.044× [0.958, 1.091] | 2,375 |
| Lettura completata · massimo dei campioni | µs | 90,500 → 86,667 | 0.971× [0.892, 1.488] | 125,208 → 120,500 | 0.962× [0.944, 1.090] | 43,292 |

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
| Picco RSS | MiB | 10,109 → 10,094 | 0.998× [0.998, 1.003] | 10,938 → 10,906 | 0.996× [0.996, 0.999] | 7,406 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,8696 → 3,9447 | 1.019× [0.797, 1.072] | 4,0999 → 4,1419 | 1.010× [1.006, 1.018] | 3,2993 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 36 → 34 | 0.750× [0.479, 3.517] | 21 → 25 | 1.190× [1.040, 1.235] | 610 |
| CPU di sistema | ms | 2,519 → 2,457 | 1.002× [0.913, 1.274] | 1,609 → 1,671 | 1.034× [1.027, 1.080] | 3,355 |
| CPU totale | ms | 9,437 → 9,511 | 1.022× [0.949, 1.145] | 13,905 → 14,126 | 1.009× [1.006, 1.034] | 7,520 |
| CPU utente | ms | 6,918 → 7,054 | 1.029× [0.962, 1.098] | 12,296 → 12,455 | 1.006× [1.002, 1.028] | 4,167 |
| Occupazione CPU del processo | % | 392,06 → 393,62 | 1.005× [0.954, 1.046] | 393,38 → 393,65 | 1.001× [1.000, 1.017] | 317,13 |
| RSS corrente a fine telemetria | MiB | 9,688 → 9,672 | 0.998× [0.998, 1.003] | 10,500 → 10,469 | 0.996× [0.996, 0.999] | 7,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,317 → 9,138 | 0.973× [0.956, 1.036] | 14,510 → 14,825 | 1.018× [1.012, 1.035] | 8,063 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 53 → 54 | 1.019× [0.965, 1.019] | 83 → 83 | 1.012× [0.922, 1.036] | 23 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,109 → 10,094 | 0.998× [0.998, 1.003] | 10,938 → 10,906 | 0.996× [0.996, 0.999] | 7,406 |
| Intervallo wall della telemetria | ms | 2,380 → 2,414 | 1.017× [0.907, 1.201] | 3,547 → 3,569 | 1.008× [1.006, 1.017] | 2,416 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 10,333 |
| Operazioni completate (totale) | op/s | 446.398,02 → 455.828,69 | 1.020× [1.019, 1.030] | 368.232,14 → 355.967,58 | 0.970× [0.951, 0.981] | 354.675,58 |
| Letture completate | op/s | 446.398,02 → 455.828,69 | 1.020× [1.019, 1.030] | 368.232,14 → 355.967,58 | 0.970× [0.951, 0.981] | 354.675,58 |
| Lettura completata · frequenza di servizio | op/s | 58.182,35 → 60.501,51 | 1.037× [1.023, 1.040] | 48.448,89 → 48.479,92 | 0.995× [0.959, 1.001] | 46.962,46 |
| Preparazione | ms | 24,664 → 25,258 | 0.975× [0.900, 1.024] | 45,981 → 43,838 | 0.985× [0.899, 0.995] | 18,855 |
| Durata totale del carico | ms | 4,588 → 4,493 | 0.981× [0.971, 0.981] | 5,562 → 5,753 | 1.031× [1.019, 1.052] | 5,774 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 18,416 → 18,084 | 0.977× [0.971, 0.982] | 24,667 → 24,834 | 1.008× [1.007, 1.013] | 15,396 |
| Lettura completata · P95 | µs | 39,667 → 37,541 | 0.962× [0.925, 1.019] | 46,750 → 47,209 | 1.011× [1.006, 1.053] | 59,917 |
| Lettura completata · P99 | µs | 57,625 → 57,792 | 0.971× [0.965, 1.034] | 86,958 → 89,541 | 1.030× [0.917, 1.103] | 87,083 |
| Lettura completata · minimo dei campioni | µs | 1,125 → 1,208 | 1.074× [0.923, 1.111] | 1,084 → 1,041 | 0.965× [0.960, 1.000] | 2,333 |
| Lettura completata · massimo dei campioni | µs | 179,708 → 171,167 | 0.952× [0.882, 1.157] | 222,500 → 244,375 | 1.098× [0.813, 1.161] | 135,500 |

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
| Picco RSS | MiB | 10,969 → 11,125 | 1.014× [0.997, 1.019] | 12,438 → 12,422 | 0.999× [0.996, 1.004] | 8,203 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,3377 → 4,3628 | 1.005× [0.926, 1.014] | 4,9645 → 4,9531 | 0.992× [0.983, 0.999] | 3,2609 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 821 → 760 | 0.906× [0.842, 1.055] | 505 → 460 | 0.987× [0.893, 1.000] | 1.797 |
| CPU di sistema | ms | 12,607 → 12,074 | 0.972× [0.944, 0.972] | 8,909 → 9,202 | 1.044× [1.000, 1.056] | 22,911 |
| CPU totale | ms | 32,495 → 31,614 | 0.970× [0.968, 0.975] | 41,151 → 41,464 | 1.010× [1.005, 1.039] | 35,197 |
| CPU utente | ms | 20 → 19,543 | 0.977× [0.968, 0.983] | 32,196 → 32,557 | 1.007× [1.001, 1.034] | 12,227 |
| Occupazione CPU del processo | % | 708,29 → 706,27 | 0.994× [0.989, 0.997] | 739,00 → 730,88 | 0.988× [0.975, 0.991] | 614,08 |
| RSS corrente a fine telemetria | MiB | 10,125 → 10,266 | 1.014× [0.997, 1.020] | 11,562 → 11,547 | 0.999× [0.996, 1.004] | 8,078 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,891 → 19,602 | 0.986× [0.899, 0.995] | 27,580 → 28,079 | 1.018× [1.013, 1.044] | 18,829 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 107 → 116 | 1.075× [0.983, 1.123] | 179 → 179 | 1.000× [1.000, 1.000] | 48 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,969 → 11,125 | 1.014× [0.997, 1.019] | 12,438 → 12,422 | 0.999× [0.996, 1.004] | 8,203 |
| Intervallo wall della telemetria | ms | 4,588 → 4,493 | 0.981× [0.971, 0.981] | 5,562 → 5,753 | 1.031× [1.019, 1.052] | 5,774 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,213 |
| Operazioni completate (totale) | op/s | 170,94 → 164,33 | 0.952× [0.939, 1.021] | 169,09 → 168,17 | 0.995× [0.922, 1.040] | 521,16 |
| Operazioni completate, checkpoint finale incluso | op/s | 170,94 → 164,33 | 0.952× [0.939, 1.021] | 169,09 → 168,17 | 0.995× [0.922, 1.040] | 504,67 |
| Scritture completate, checkpoint finale incluso | op/s | 85,47 → 82,16 | 0.952× [0.939, 1.021] | 84,55 → 84,09 | 0.995× [0.922, 1.040] | 252,33 |
| Letture completate | op/s | 85,47 → 82,16 | 0.952× [0.939, 1.021] | 84,55 → 84,09 | 0.995× [0.922, 1.040] | 260,58 |
| Lettura completata · frequenza di servizio | op/s | 45.524,45 → 58.461,05 | 1.151× [0.941, 1.366] | 35.504,59 → 40.198,83 | 1.025× [1.006, 1.137] | 160.400,20 |
| Preparazione | ms | 30,235 → 27,984 | 0.963× [0.868, 1.129] | 47,717 → 46,948 | 0.984× [0.929, 0.985] | 21,734 |
| Durata totale del carico | ms | 374,393 → 389,462 | 1.050× [0.980, 1.064] | 378,487 → 380,560 | 1.005× [0.961, 1.085] | 122,803 |
| Scritture completate | op/s | 85,47 → 82,16 | 0.952× [0.939, 1.021] | 84,55 → 84,09 | 0.995× [0.922, 1.040] | 260,58 |
| Scrittura completata · frequenza di servizio | op/s | 85,49 → 82,18 | 0.952× [0.939, 1.021] | 84,56 → 84,10 | 0.995× [0.922, 1.040] | 260,78 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 16,334 → 12,125 | 0.855× [0.734, 0.966] | 24,875 → 21,479 | 0.863× [0.820, 0.991] | 4,750 |
| Lettura completata · P95 | µs | 104,042 → 80,125 | 0.866× [0.731, 2.125] | 108,125 → 107,542 | 0.981× [0.859, 1.393] | 13,042 |
| Lettura completata · minimo dei campioni | µs | 1,375 → 1,083 | 0.879× [0.743, 1.083] | 1,167 → 1,167 | 1.000× [0.806, 1.080] | 4,250 |
| Lettura completata · massimo dei campioni | µs | 280,333 → 227,459 | 0.875× [0.723, 1.041] | 277,750 → 265,334 | 0.940× [0.878, 1.259] | 30,500 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,964 → 12,022 | 1.005× [0.997, 1.009] | 11,989 → 11,975 | 0.999× [0.993, 1.084] | 3,966 |
| Scrittura completata · P95 | ms | 12,994 → 12,992 | 1.000× [0.994, 1.011] | 12,935 → 13,017 | 1.007× [0.995, 1.009] | 4,039 |
| Scrittura completata · minimo dei campioni | ms | 10,047 → 10,980 | 1.091× [1.002, 1.110] | 10,051 → 10,862 | 1.085× [0.999, 1.189] | 2,991 |
| Scrittura completata · massimo dei campioni | ms | 13,012 → 13,005 | 0.994× [0.928, 1.464] | 14,006 → 13,023 | 0.929× [0.699, 1.006] | 8,531 |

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
| Picco RSS | MiB | 9,984 → 10,078 | 1.009× [1.000, 1.021] | 10,359 → 10,453 | 1.012× [1.008, 1.012] | 6,953 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0122 → 0,0127 | 1.013× [0.533, 1.289] | 0,0118 → 0,0148 | 1.258× [0.575, 1.346] | 0,0149 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 440 → 441 | 1.007× [0.971, 1.011] | 442 → 442 | 1.000× [0.991, 1.002] | 144 |
| CPU di sistema | ms | 20,486 → 20,845 | 1.018× [0.880, 1.341] | 21,866 → 21,359 | 0.977× [0.895, 1.145] | 5,959 |
| CPU totale | ms | 31,927 → 32,980 | 1.033× [0.880, 1.321] | 34,378 → 31,822 | 0.923× [0.893, 1.175] | 6,826 |
| CPU utente | ms | 11,441 → 11,624 | 1.061× [0.881, 1.286] | 12,512 → 11,371 | 0.891× [0.828, 1.230] | 0,867 |
| Occupazione CPU del processo | % | 8,28 → 8,52 | 1.055× [0.827, 1.258] | 9,08 → 8,33 | 0.929× [0.918, 1.083] | 5,66 |
| RSS corrente a fine telemetria | MiB | 9,812 → 9,906 | 1.010× [1.000, 1.021] | 10,188 → 10,281 | 1.012× [1.008, 1.012] | 6,906 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,353 → 11,875 | 0.952× [0.939, 1.021] | 12,220 → 12,153 | 0.995× [0.922, 1.040] | 3,594 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,712 → 4,939 | 0.993× [0.560, 1.372] | 4,453 → 5,514 | 1.265× [0.624, 1.294] | 1,835 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 54 → 61 | 1.130× [1.000, 1.283] | 55 → 63 | 1.145× [1.050, 1.260] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,984 → 10,078 | 1.009× [1.000, 1.021] | 10,359 → 10,453 | 1.012× [1.008, 1.012] | 6,953 |
| Intervallo wall della telemetria | ms | 374,393 → 389,462 | 1.050× [0.980, 1.064] | 378,487 → 380,560 | 1.005× [0.961, 1.085] | 122,803 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,418 |
| Operazioni completate (totale) | op/s | 355,04 → 352,19 | 0.992× [0.977, 1.054] | 331,95 → 342,62 | 1.070× [0.975, 1.088] | 1.089,77 |
| Operazioni completate, checkpoint finale incluso | op/s | 355,04 → 352,19 | 0.992× [0.977, 1.054] | 331,95 → 342,62 | 1.070× [0.975, 1.088] | 1.051,19 |
| Scritture completate, checkpoint finale incluso | op/s | 88,76 → 88,05 | 0.992× [0.977, 1.054] | 82,99 → 85,65 | 1.070× [0.975, 1.088] | 262,80 |
| Letture completate | op/s | 266,28 → 264,14 | 0.992× [0.977, 1.054] | 248,97 → 256,96 | 1.070× [0.975, 1.088] | 817,33 |
| Lettura completata · frequenza di servizio | op/s | 47.105,03 → 39.926,54 | 0.820× [0.723, 1.038] | 37.374,75 → 36.655,79 | 1.048× [0.865, 1.410] | 91.994,91 |
| Preparazione | ms | 28,691 → 30,360 | 1.014× [0.989, 1.058] | 46,684 → 44,997 | 0.964× [0.893, 1.028] | 19,797 |
| Durata totale del carico | ms | 360,522 → 363,445 | 1.008× [0.949, 1.024] | 385,596 → 373,593 | 0.934× [0.919, 1.026] | 117,456 |
| Scritture completate | op/s | 88,76 → 88,05 | 0.992× [0.977, 1.054] | 82,99 → 85,65 | 1.070× [0.975, 1.088] | 272,44 |
| Scrittura completata · frequenza di servizio | op/s | 88,79 → 88,07 | 0.992× [0.977, 1.054] | 83,01 → 85,68 | 1.070× [0.975, 1.088] | 272,66 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 13,688 → 19,104 | 1.200× [0.995, 1.397] | 22,562 → 22,270 | 0.986× [0.901, 1.139] | 7,583 |
| Lettura completata · P95 | µs | 81,167 → 102,458 | 1.034× [1.009, 1.564] | 119,375 → 127,125 | 0.988× [0.696, 1.136] | 31,125 |
| Lettura completata · minimo dei campioni | µs | 1,042 → 1,375 | 1.138× [1.000, 1.519] | 1,084 → 1 | 1.038× [0.800, 1.091] | 2,541 |
| Lettura completata · massimo dei campioni | µs | 250,333 → 321,541 | 1.345× [1.104, 1.462] | 292,875 → 300,459 | 0.920× [0.598, 1.174] | 45,959 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,082 → 11,108 | 1.002× [0.927, 1.005] | 12,014 → 11,893 | 0.919× [0.915, 1.006] | 3,870 |
| Scrittura completata · P95 | ms | 12,009 → 12,129 | 0.999× [0.984, 1.010] | 12,990 → 12,873 | 0.993× [0.922, 1.001] | 4,068 |
| Scrittura completata · minimo dei campioni | ms | 9,128 → 10,021 | 1.046× [0.913, 1.098] | 10,014 → 9,911 | 0.959× [0.898, 1.101] | 2,934 |
| Scrittura completata · massimo dei campioni | ms | 12,017 → 13,027 | 1.073× [0.997, 1.457] | 14,025 → 13,025 | 0.865× [0.773, 1.002] | 8,277 |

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
| Picco RSS | MiB | 10,188 → 10,203 | 1.002× [0.994, 1.006] | 10,797 → 10,844 | 1.004× [1.001, 1.004] | 7,234 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0136 → 0,0132 | 0.967× [0.913, 0.993] | 0,0163 → 0,0178 | 1.124× [0.849, 1.333] | 0,0259 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 455 → 448 | 0.982× [0.980, 1.000] | 452 → 451 | 0.998× [0.934, 1.013] | 198 |
| CPU di sistema | ms | 22,019 → 22,426 | 1.021× [1.018, 1.044] | 21,367 → 20,545 | 0.962× [0.849, 1.016] | 4,669 |
| CPU totale | ms | 35,035 → 35,677 | 1.028× [1.017, 1.035] | 34,444 → 33,424 | 0.970× [0.872, 1.033] | 5,744 |
| CPU utente | ms | 12,771 → 12,913 | 1.021× [1.011, 1.044] | 13,077 → 12,879 | 0.985× [0.909, 1.061] | 1,075 |
| Occupazione CPU del processo | % | 8,56 → 9,18 | 1.020× [1.011, 1.072] | 8,79 → 8,95 | 1.007× [0.933, 1.056] | 4,89 |
| RSS corrente a fine telemetria | MiB | 9,984 → 9,875 | 1.002× [0.981, 1.005] | 10,594 → 10,641 | 1.004× [1.001, 1.004] | 7,156 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,829 → 12,725 | 0.992× [0.977, 1.054] | 11,994 → 12,380 | 1.070× [0.975, 1.088] | 3,758 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,581 → 4,835 | 0.974× [0.866, 1.016] | 6,441 → 6,654 | 1.033× [0.871, 1.246] | 3,037 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 77 → 72 | 0.987× [0.863, 1.143] | 100 → 98 | 0.980× [0.950, 1.118] | 9 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,188 → 10,203 | 1.002× [0.994, 1.006] | 10,797 → 10,844 | 1.004× [1.001, 1.004] | 7,234 |
| Intervallo wall della telemetria | ms | 360,522 → 363,445 | 1.008× [0.949, 1.024] | 385,596 → 373,593 | 0.934× [0.919, 1.026] | 117,456 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,170 |
| Operazioni completate (totale) | op/s | 685,19 → 703,89 | 1.027× [1.009, 1.033] | 746,08 → 685,35 | 0.967× [0.899, 0.992] | 2.067,78 |
| Operazioni completate, checkpoint finale incluso | op/s | 685,19 → 703,89 | 1.027× [1.009, 1.033] | 746,08 → 685,35 | 0.967× [0.899, 0.992] | 2.015,04 |
| Scritture completate, checkpoint finale incluso | op/s | 85,65 → 87,99 | 1.027× [1.009, 1.033] | 93,26 → 85,67 | 0.967× [0.899, 0.992] | 251,88 |
| Letture completate | op/s | 599,54 → 615,90 | 1.027× [1.009, 1.033] | 652,82 → 599,68 | 0.967× [0.899, 0.992] | 1.809,31 |
| Lettura completata · frequenza di servizio | op/s | 28.310,93 → 29.147,39 | 0.972× [0.884, 1.067] | 21.768,12 → 24.031,51 | 1.046× [1.036, 1.122] | 43.661,95 |
| Preparazione | ms | 26,769 → 29,394 | 0.996× [0.915, 1.098] | 47,013 → 45,630 | 0.967× [0.887, 1.095] | 19,642 |
| Durata totale del carico | ms | 373,619 → 363,695 | 0.973× [0.968, 0.992] | 343,125 → 373,530 | 1.034× [1.008, 1.113] | 123,804 |
| Scritture completate | op/s | 85,65 → 87,99 | 1.027× [1.009, 1.033] | 93,26 → 85,67 | 0.967× [0.899, 0.992] | 258,47 |
| Scrittura completata · frequenza di servizio | op/s | 85,68 → 88,02 | 1.027× [1.009, 1.033] | 93,28 → 85,70 | 0.967× [0.899, 0.992] | 258,74 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 21,646 → 19,542 | 0.967× [0.857, 1.167] | 29,334 → 26,521 | 0.992× [0.904, 0.994] | 13,208 |
| Lettura completata · P95 | µs | 129,292 → 129,875 | 1.005× [0.647, 1.470] | 198,083 → 159,958 | 0.808× [0.624, 0.875] | 69,166 |
| Lettura completata · P99 | µs | 349,750 → 384,750 | 1.100× [1.015, 1.144] | 459,583 → 526,417 | 1.145× [1.026, 1.267] | 149,667 |
| Lettura completata · minimo dei campioni | µs | 1,375 → 1,208 | 1.036× [0.879, 1.545] | 1,417 → 1,542 | 0.999× [0.735, 1.371] | 2,375 |
| Lettura completata · massimo dei campioni | µs | 402,459 → 450,958 | 1.053× [1.013, 1.214] | 468,500 → 569,584 | 1.216× [1.061, 1.261] | 167,500 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,928 → 11,007 | 0.924× [0.918, 0.999] | 10,836 → 11,424 | 1.016× [1.007, 1.136] | 3,949 |
| Scrittura completata · P95 | ms | 12,880 → 12,958 | 1.000× [0.963, 1.008] | 11,902 → 12,931 | 1.011× [1.005, 1.170] | 4,024 |
| Scrittura completata · minimo dei campioni | ms | 9,975 → 9,982 | 1.004× [0.900, 1.010] | 9,860 → 10,037 | 1.018× [0.999, 1.065] | 3,057 |
| Scrittura completata · massimo dei campioni | ms | 12,888 → 14,012 | 1.081× [0.960, 1.466] | 12,887 → 12,980 | 1.089× [1.007, 1.350] | 7,775 |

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
| Picco RSS | MiB | 10,766 → 10,844 | 1.006× [1.003, 1.007] | 11,953 → 12,062 | 1.009× [0.997, 1.021] | 7,750 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0198 → 0,0363 | 1.134× [1.025, 2.012] | 0,0385 → 0,0252 | 0.886× [0.574, 0.957] | 0,0399 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 562 → 561 | 1.028× [0.965, 1.039] | 553 → 534 | 0.972× [0.966, 1.000] | 329 |
| CPU di sistema | ms | 23,860 → 16,808 | 0.974× [0.704, 1.019] | 18,164 → 23,600 | 1.088× [0.961, 1.299] | 6,581 |
| CPU totale | ms | 38,383 → 27,899 | 0.984× [0.714, 1.016] | 31,680 → 39,233 | 1.079× [0.972, 1.270] | 8,684 |
| CPU utente | ms | 14,435 → 11,091 | 1.001× [0.728, 1.012] | 13,516 → 15,548 | 1.065× [0.987, 1.231] | 2,103 |
| Occupazione CPU del processo | % | 10,27 → 7,64 | 1.011× [0.737, 1.025] | 9,39 → 10,50 | 1.070× [0.941, 1.142] | 7,01 |
| RSS corrente a fine telemetria | MiB | 10,156 → 10,188 | 1.008× [0.994, 1.009] | 11,344 → 11,469 | 1.011× [0.997, 1.023] | 7,594 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,379 → 12,717 | 1.027× [1.009, 1.033] | 13,479 → 12,382 | 0.967× [0.899, 0.992] | 3,565 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,415 → 13,281 | 1.104× [1.017, 1.947] | 13,003 → 9,404 | 0.894× [0.639, 0.989] | 4,984 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 113 → 121 | 1.106× [0.983, 1.110] | 168 → 178 | 1.051× [1.043, 1.060] | 18 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,766 → 10,844 | 1.006× [1.003, 1.007] | 11,953 → 12,062 | 1.009× [0.997, 1.021] | 7,750 |
| Intervallo wall della telemetria | ms | 373,619 → 363,695 | 0.973× [0.968, 0.992] | 343,125 → 373,530 | 1.034× [1.008, 1.113] | 123,804 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,600 |
| Operazioni completate (totale) | op/s | 171,05 → 177,94 | 1.040× [0.998, 1.045] | 174,92 → 175,63 | 1.004× [0.988, 1.023] | 536,07 |
| Operazioni completate, checkpoint finale incluso | op/s | 171,05 → 177,94 | 1.040× [0.998, 1.045] | 174,92 → 175,63 | 1.004× [0.988, 1.023] | 531,30 |
| Scritture completate, checkpoint finale incluso | op/s | 85,52 → 88,97 | 1.040× [0.998, 1.045] | 87,46 → 87,82 | 1.004× [0.988, 1.023] | 265,65 |
| Letture completate | op/s | 85,52 → 88,97 | 1.040× [0.998, 1.045] | 87,46 → 87,82 | 1.004× [0.988, 1.023] | 268,03 |
| Lettura completata · frequenza di servizio | op/s | 95.067,34 → 85.537,54 | 0.928× [0.795, 0.995] | 53.759,92 → 49.026,25 | 0.905× [0.766, 1.221] | 178.004,24 |
| Preparazione | ms | 24,940 → 22,170 | 0.947× [0.821, 1.015] | 35,533 → 36,319 | 1.028× [0.913, 1.034] | 15,638 |
| Durata totale del carico | s | 1,497 → 1,439 | 0.961× [0.957, 1.002] | 1,464 → 1,458 | 0.996× [0.978, 1.012] | 0,478 |
| Scritture completate | op/s | 85,52 → 88,97 | 1.040× [0.998, 1.045] | 87,46 → 87,82 | 1.004× [0.988, 1.023] | 268,03 |
| Scrittura completata · frequenza di servizio | op/s | 85,53 → 88,97 | 1.040× [0.998, 1.045] | 87,47 → 87,82 | 1.004× [0.988, 1.023] | 268,10 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 12,480 → 13,896 | 1.140× [1.000, 1.279] | 25,854 → 28,730 | 1.133× [0.696, 1.449] | 5,042 |
| Lettura completata · P95 | µs | 19,750 → 19,958 | 1.102× [1.011, 1.116] | 34,500 → 35,416 | 1.052× [1.024, 1.172] | 8,333 |
| Lettura completata · P99 | µs | 93,208 → 89,833 | 0.951× [0.905, 2.986] | 107,166 → 148,041 | 1.433× [0.680, 1.576] | 13,625 |
| Lettura completata · minimo dei campioni | µs | 1,291 → 1,208 | 1.041× [0.906, 1.162] | 1,333 → 1,291 | 0.968× [0.775, 1.100] | 4,750 |
| Lettura completata · massimo dei campioni | µs | 252,917 → 262,959 | 1.002× [0.967, 1.423] | 314,334 → 370,750 | 1.204× [0.832, 1.207] | 35,250 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 11,921 → 11,030 | 0.927× [0.925, 0.996] | 11,160 → 11,091 | 0.995× [0.994, 0.999] | 3,956 |
| Scrittura completata · P95 | ms | 12,959 → 12,106 | 0.935× [0.927, 1.003] | 12,899 → 12,131 | 0.938× [0.929, 1.077] | 4,032 |
| Scrittura completata · P99 | ms | 13,912 → 13,035 | 0.917× [0.865, 1.004] | 12,995 → 13,012 | 0.998× [0.927, 1.153] | 4,139 |
| Scrittura completata · minimo dei campioni | ms | 9,069 → 9,948 | 1.090× [0.997, 1.113] | 9,926 → 9,133 | 0.920× [0.811, 0.972] | 2,905 |
| Scrittura completata · massimo dei campioni | ms | 17,713 → 16,776 | 0.841× [0.729, 1.420] | 13,037 → 18,679 | 1.457× [1.331, 1.541] | 7,557 |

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
| Spazio allocato dal filesystem | MiB | 13,047 → 12,953 | 0.993× [0.959, 1.014] | 13,359 → 13,172 | 0.986× [0.946, 1.000] | 0,020 |
| File principale | MiB | 12,266 → 12,266 | 1.000× [1.000, 1.000] | 12,484 → 12,484 | 1.000× [1.000, 1.000] | 0,020 |
| Picco RSS | MiB | 8,766 → 8,812 | 1.005× [1.004, 1.007] | 9,109 → 9,172 | 1.014× [1.002, 1.015] | 6,844 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,508 → 1,508 | 1.000× [1.000, 1.000] | 1,482 → 1,482 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0098 → 0,0092 | 0.954× [0.937, 1.003] | 0,0129 → 0,0139 | 0.885× [0.818, 1.823] | 0,0072 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.757 → 1.733 | 0.996× [0.976, 0.998] | 1.747 → 1.733 | 0.992× [0.987, 1.002] | 555 |
| CPU di sistema | ms | 92,804 → 88,696 | 1.033× [0.948, 1.123] | 79,773 → 80,955 | 1.015× [0.855, 1.059] | 26,977 |
| CPU totale | ms | 141,239 → 140,399 | 1.026× [0.969, 1.102] | 126,271 → 127,755 | 1.028× [0.853, 1.047] | 30,412 |
| CPU utente | ms | 49,606 → 51,471 | 1.015× [1.007, 1.063] | 46,498 → 44,659 | 1.026× [0.849, 1.049] | 3,435 |
| Occupazione CPU del processo | % | 9,44 → 9,80 | 1.024× [1.012, 1.146] | 8,63 → 8,90 | 1.032× [0.842, 1.071] | 6,37 |
| RSS corrente a fine telemetria | MiB | 8,594 → 8,641 | 1.005× [1.004, 1.007] | 8,938 → 9 | 1.014× [1.002, 1.016] | 6,797 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 12,361 → 12,859 | 1.040× [0.998, 1.045] | 12,641 → 12,692 | 1.004× [0.988, 1.023] | 3,673 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,721 → 13,824 | 0.939× [0.917, 0.960] | 18,809 → 19,523 | 0.882× [0.799, 1.846] | 3,540 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 64 → 66 | 1.031× [0.841, 1.062] | 63 → 68 | 1.095× [0.794, 1.153] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,766 → 8,812 | 1.005× [1.004, 1.007] | 9,109 → 9,172 | 1.014× [1.002, 1.015] | 6,844 |
| Intervallo wall della telemetria | s | 1,497 → 1,439 | 0.961× [0.957, 1.002] | 1,464 → 1,458 | 0.996× [0.978, 1.012] | 0,478 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 12,690 → 12,819 | 1.079× [0.934, 1.183] | 12,766 → 10,744 | 0.843× [0.842, 1.041] | 8,427 |
| Commit | ms | 12,690 → 12,819 | 1.079× [0.934, 1.183] | 12,766 → 10,744 | 0.843× [0.842, 1.041] | 4,353 |
| Caricamento con tutte le fasi previste | ms | 14,069 → 15,071 | 1.071× [0.996, 1.162] | 26,058 → 24,164 | 0.958× [0.894, 1.002] | 8,935 |
| Righe, tutte le fasi previste | righe/s | 71.078,5 → 66.353,7 | 0.934× [0.860, 1.004] | 38.375,3 → 41.383,9 | 1.044× [0.998, 1.119] | 111.923,1 |
| Consolidamento | ms | — | — | 11,093 → 11,971 | 0.996× [0.931, 1.087] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 370.315,51 → 384.585,80 | 1.039× [0.648, 1.068] | 393.421,98 → 379.708,38 | 1.078× [0.962, 1.289] | 261.424,24 |
| Caricamento durevole | ms | 14,069 → 15,071 | 1.071× [0.996, 1.162] | 14,163 → 12,151 | 0.860× [0.857, 1.006] | 8,935 |
| Righe durevoli | righe/s | 71.078,5 → 66.353,7 | 0.934× [0.860, 1.004] | 70.606,1 → 82.296,6 | 1.163× [0.994, 1.167] | 111.923,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 41.096,12 → 49.220,35 | 1.198× [0.498, 1.201] | 47.638,56 → 47.657,17 | 1.098× [0.935, 1.427] | 55.582,11 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 337.086,23 → 300.012,00 | 0.873× [0.474, 0.890] | 353.957,24 → 277.146,50 | 0.894× [0.783, 1.207] | 28.901,90 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 195.740,68 → 195.763,67 | 1.020× [0.279, 1.286] | 209.065,06 → 181.554,10 | 0.938× [0.728, 1.023] | 7.560,96 |
| Caricamento SQL | ms | 1,435 → 1,446 | 1.008× [1.002, 1.349] | 1,432 → 1,407 | 0.981× [0.771, 1.032] | 0,508 |
| Righe caricate | righe/s | 696.965,6 → 691.344,0 | 0.992× [0.741, 0.998] | 698.080,3 → 710.753,3 | 1.019× [0.969, 1.297] | 1.970.121,1 |
| Apertura e DDL | ms | 21,495 → 21,666 | 1.015× [1.008, 1.122] | 21,289 → 19,892 | 0.927× [0.892, 0.941] | 8,886 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 409.567,50 → 521.757,28 | 1.026× [0.673, 1.274] | 353.982,30 → 495.834,99 | 1.192× [1.030, 1.401] | 230.319,22 |
| Riapertura | µs | 230,250 → 223,500 | 0.971× [0.921, 1.269] | 231,083 → 241,292 | 0.941× [0.756, 1.082] | 667,833 |
| Transazione con rollback | µs | 35,541 → 39,500 | 1.111× [1.093, 1.650] | 33,666 → 37,375 | 1.031× [0.758, 1.110] | 13,125 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 85.836,91 → 88.428,28 | 1.030× [0.422, 1.148] | 86.893,05 → 78.533,62 | 0.912× [0.904, 1.047] | 32.940,03 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 71,667 → 69,167 | 0.965× [0.958, 1.494] | 70,792 → 67,083 | 0.852× [0.631, 1.272] | 14,166 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,084 → 1,167 | 1.077× [1.042, 1.852] | 1,042 → 1,167 | 1.039× [0.940, 1.120] | 3,750 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,917 → 0,917 | 1.000× [0.954, 1.875] | 0,959 → 0,917 | 0.955× [0.893, 0.956] | 3,167 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 9,042 → 8,542 | 0.945× [0.904, 1.424] | 8,333 → 8,792 | 0.895× [0.721, 1.055] | 4,958 |
| Equi-JOIN · prima chiamata | µs | 71,083 → 70,625 | 1.009× [0.993, 3.069] | 74,083 → 75,750 | 1.018× [0.834, 1.214] | 38,333 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 22,834 → 19,583 | 0.858× [0.744, 2.186] | 19,791 → 15,125 | 0.764× [0.752, 0.784] | 17,625 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 16,208 → 12,916 | 0.812× [0.767, 1.470] | 14,083 → 13,542 | 0.884× [0.753, 0.962] | 14,750 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 34,625 → 31,959 | 1.054× [0.799, 2.446] | 34,333 → 39,791 | 1.088× [0.713, 1.476] | 21,500 |
| SUM filtrata · prima chiamata | µs | 111,458 → 108,333 | 0.972× [0.963, 1.720] | 138,167 → 133,084 | 0.963× [0.794, 0.988] | 43 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,833 → 1,750 | 0.975× [0.955, 2.432] | 1,875 → 1,958 | 1.000× [0.814, 1.044] | 34,292 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,583 → 1,583 | 1.000× [0.973, 2.585] | 1,750 → 1,625 | 0.929× [0.867, 1.056] | 33,791 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,958 → 9,792 | 1.311× [1.230, 1.765] | 6,584 → 8,291 | 1.256× [0.835, 1.259] | 36,083 |
| GROUP BY COUNT · prima chiamata | µs | 203,125 → 207,416 | 1.041× [1.008, 2.352] | 223,833 → 230,334 | 1.022× [0.865, 1.048] | 155 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 3,792 → 3,458 | 0.910× [0.761, 5.021] | 2,958 → 3,916 | 1.071× [0.941, 1.343] | 131,167 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 3,209 → 2,875 | 0.957× [0.862, 2.883] | 2,750 → 3,167 | 1.016× [0.894, 1.152] | 127,416 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 8,792 → 10,583 | 1.204× [0.618, 3.148] | 11,875 → 12,250 | 1.112× [0.823, 1.515] | 140,958 |
| Ricerca puntuale · prima chiamata | µs | 43,500 → 43,750 | 1.006× [0.981, 2.114] | 71,125 → 71,042 | 0.996× [0.863, 1.068] | 8,416 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,458 → 1,333 | 0.967× [0.914, 1.760] | 1,500 → 1,292 | 0.861× [0.789, 0.940] | 4,292 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,250 → 1,166 | 1.000× [0.933, 2.401] | 1,166 → 1,125 | 0.929× [0.689, 1.000] | 3,959 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,083 → 4,459 | 0.964× [0.877, 1.573] | 6,500 → 5 | 0.881× [0.769, 1.045] | 5,166 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 71,625 → 64,167 | 0.986× [0.896, 3.013] | 109,375 → 109,375 | 1.000× [0.890, 1.043] | 36,209 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 11,166 → 11,542 | 1.194× [0.892, 2.149] | 11,416 → 10,916 | 1.066× [0.916, 1.212] | 29,666 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,542 → 8,292 | 0.961× [0.939, 2.693] | 8,709 → 9,458 | 0.981× [0.861, 1.201] | 25,125 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 16,792 → 14,167 | 0.907× [0.740, 2.352] | 15,917 → 20,625 | 1.037× [0.893, 1.324] | 35,625 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 544 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 7,969 → 7,953 | 0.998× [0.996, 1.002] | 7,969 → 7,953 | 0.998× [0.979, 1.000] | 6,641 |
| Picco RSS, consolidamento | MiB | — | — | 8,172 → 8,141 | 0.996× [0.983, 1.000] | — |
| Picco RSS, caricamento sql | MiB | 7,344 → 7,391 | 1.004× [1.004, 1.009] | 7,391 → 7,406 | 1.000× [0.992, 1.002] | 6,641 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 544 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 557,06 → 557,06 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,547 → 6,469 | 0.988× [0.988, 0.993] | 6,547 → 6,469 | 0.988× [0.988, 0.988] | 6,531 |
| Picco RSS | MiB | 8,938 → 8,828 | 0.988× [0.974, 0.995] | 9,094 → 9,125 | 1.005× [0.988, 1.007] | 6,906 |
| Picco RSS, riapertura | MiB | 8,938 → 8,828 | 0.988× [0.972, 0.995] | 9,094 → 9,125 | 1.005× [0.988, 1.007] | 6,906 |
| Picco RSS, transazione con rollback | MiB | 8,922 → 8,812 | 0.988× [0.984, 0.995] | 9,078 → 9,109 | 1.005× [0.986, 1.005] | 6,891 |
| RSS corrente | MiB | 8,938 → 8,828 | 0.988× [0.974, 0.995] | 9,094 → 9,125 | 1.005× [0.988, 1.007] | 6,906 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,475 → 1,475 | 1.000× [1.000, 1.000] | 1,500 → 1,500 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 20,139 → 20,139 | 1.000× [1.000, 1.000] | 34,816 → 34,816 | 1.000× [1.000, 1.000] | 6,144 |
| Potenza media attribuita | W | 0,2546 → 0,2456 | 0.896× [0.272, 0.965] | 0,2202 → 0,2396 | 1.098× [1.048, 2.305] | 0,5163 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 33 → 33 | 1.000× [0.943, 1.094] | 47 → 50 | 1.064× [1.000, 1.064] | 21 |
| CPU totale per riga logica del carico | ns/riga | 5.282 → 5.286 | 1.001× [0.989, 1.403] | 6.744 → 6.923 | 0.988× [0.767, 1.039] | 4.654 |
| CPU di sistema | ms | 3,443 → 3,480 | 1.011× [0.994, 1.332] | 4,336 → 4,458 | 0.993× [0.736, 1.028] | 2,341 |
| CPU totale | ms | 5,282 → 5,286 | 1.001× [0.989, 1.403] | 6,744 → 6,923 | 0.988× [0.767, 1.039] | 4,654 |
| CPU utente | ms | 1,862 → 1,824 | 0.982× [0.980, 1.631] | 2,454 → 2,465 | 0.980× [0.828, 1.058] | 2,313 |
| Occupazione CPU del processo | % | 16,66 → 14,73 | 0.960× [0.884, 1.336] | 14,12 → 15,18 | 1.047× [0.811, 1.131] | 23,74 |
| RSS corrente a fine telemetria | MiB | 8,938 → 8,828 | 0.988× [0.974, 0.995] | 9,094 → 9,125 | 1.005× [0.988, 1.007] | 6,891 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 472 → 472 | 1.000× [1.000, 1.000] | 816 → 816 | 1.000× [1.000, 1.000] | 144 |
| Velocità di scrittura attribuita | MiB/s | 12,518 → 12,153 | 0.952× [0.884, 0.971] | 16,048 → 17,469 | 1.059× [1.058, 1.088] | 7,108 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,374 → 9,316 | 0.994× [0.285, 1.015] | 10,920 → 11,026 | 1.009× [0.990, 2.179] | 10,105 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.373,99 → 9.316,29 | 0.994× [0.285, 1.015] | 10.920,18 → 11.025,70 | 1.009× [0.990, 2.179] | 10.105,20 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 230 → 222 | 0.965× [0.932, 0.982] | 240 → 241 | 1.008× [0.968, 1.012] | 105 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,938 → 8,828 | 0.988× [0.974, 0.995] | 9,094 → 9,125 | 1.005× [0.988, 1.007] | 6,906 |
| Intervallo wall della telemetria | ms | 36,822 → 37,928 | 1.050× [1.030, 1.132] | 49,655 → 45,618 | 0.944× [0.919, 0.945] | 19,784 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 15,706 → 15,889 | 1.007× [1.002, 1.070] | 13,988 → 15,605 | 1.076× [0.984, 1.123] | 8,243 |
| Commit | ms | 15,706 → 15,889 | 1.007× [1.002, 1.070] | 13,988 → 15,605 | 1.076× [0.984, 1.123] | 4,223 |
| Caricamento con tutte le fasi previste | ms | 19,244 → 19,376 | 1.003× [1.001, 1.053] | 34,234 → 36,331 | 1.033× [0.975, 1.089] | 12,937 |
| Righe, tutte le fasi previste | righe/s | 519.652,6 → 516.098,0 | 0.997× [0.950, 0.999] | 292.111,2 → 275.248,9 | 0.968× [0.919, 1.025] | 772.946,9 |
| Consolidamento | ms | — | — | 17,080 → 17,046 | 0.995× [0.951, 1.073] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 421.052,63 → 410.947,65 | 0.976× [0.927, 1.004] | 401.348,53 → 394.757,62 | 1.049× [0.781, 1.049] | 210.517,45 |
| Caricamento durevole | ms | 19,244 → 19,376 | 1.003× [1.001, 1.053] | 17,399 → 19,199 | 1.071× [0.998, 1.103] | 12,937 |
| Righe durevoli | righe/s | 519.652,6 → 516.098,0 | 0.997× [0.950, 0.999] | 574.744,3 → 520.850,3 | 0.934× [0.906, 1.002] | 772.946,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 48.115,79 → 52.677,60 | 1.151× [1.079, 1.165] | 46.565,77 → 54.694,42 | 1.184× [1.007, 1.200] | 53.787,73 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 343.831,66 → 354.987,58 | 1.032× [0.885, 1.176] | 337.108,95 → 297.743,11 | 0.872× [0.864, 0.933] | 3.343,46 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 191.990,17 → 184.040,05 | 0.945× [0.890, 1.231] | 186.330,77 → 188.686,37 | 1.013× [0.829, 1.176] | 764,19 |
| Caricamento SQL | ms | 3,530 → 3,487 | 0.988× [0.977, 0.999] | 3,411 → 3,577 | 1.051× [1.023, 1.062] | 4,723 |
| Righe caricate | righe/s | 2.832.928,6 → 2.867.520,8 | 1.012× [1.001, 1.023] | 2.931.584,2 → 2.795.899,9 | 0.951× [0.942, 0.977] | 2.117.223,5 |
| Apertura e DDL | ms | 22,111 → 21,072 | 0.909× [0.907, 1.020] | 20,703 → 19,640 | 1.015× [0.944, 1.280] | 10,016 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 406.801,72 → 491.883,92 | 1.271× [1.035, 1.274] | 495.884,16 → 497.958,37 | 0.962× [0.953, 1.511] | 184.053,60 |
| Riapertura | µs | 218,917 → 222,542 | 1.009× [1.001, 1.017] | 225,459 → 230,208 | 1.005× [0.932, 1.159] | 712,084 |
| Transazione con rollback | µs | 34,500 → 37,416 | 1.085× [1.031, 1.213] | 34,875 → 41,458 | 1.219× [1.056, 1.311] | 36,375 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 80.376,81 → 90.360,36 | 1.079× [1.001, 1.162] | 84.092,97 → 89.554,38 | 1.117× [1.014, 1.134] | 32.751,23 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 70,292 → 60,500 | 0.956× [0.861, 1.009] | 69,750 → 68,458 | 1.060× [0.939, 1.222] | 16,166 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1 → 1,042 | 1.000× [0.926, 1.173] | 1,042 → 1,083 | 1.040× [0.960, 1.080] | 4,542 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,916 → 0,875 | 0.959× [0.955, 0.999] | 0,916 → 0,875 | 1.000× [0.833, 1.000] | 4,083 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 7,875 → 8,084 | 1.027× [0.962, 1.109] | 8,333 → 8,333 | 0.943× [0.925, 1.418] | 6,084 |
| Equi-JOIN · prima chiamata | µs | 69,750 → 72,542 | 1.040× [0.973, 1.093] | 71,291 → 73,208 | 1.125× [1.025, 1.226] | 40,292 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 18,625 → 14,750 | 0.846× [0.592, 0.941] | 17,542 → 15,375 | 0.818× [0.810, 1.199] | 17,792 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,959 → 12,583 | 0.884× [0.872, 0.932] | 13,833 → 12,625 | 0.904× [0.840, 0.921] | 14,917 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,750 → 34,958 | 1.101× [0.926, 1.250] | 34,583 → 34,875 | 0.935× [0.928, 1.089] | 22,208 |
| SUM filtrata · prima chiamata | µs | 687,250 → 684 | 0.995× [0.950, 0.998] | 811,458 → 815,584 | 1.005× [1.004, 1.006] | 312,875 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,833 → 1,708 | 0.932× [0.911, 0.953] | 1,667 → 1,667 | 1.052× [0.909, 1.075] | 298,583 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,583 → 1,500 | 0.948× [0.946, 1.026] | 1,500 → 1,584 | 1.056× [0.948, 1.086] | 297,667 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,416 → 7,208 | 0.955× [0.786, 1.288] | 7,708 → 9,625 | 1.292× [1.090, 1.330] | 301,666 |
| GROUP BY COUNT · prima chiamata | ms | 1,574 → 1,643 | 1.041× [1.024, 1.044] | 1,683 → 1,752 | 1.044× [1.032, 1.047] | 1,372 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,005 → 0,004 | 0.850× [0.720, 1.494] | 0,003 → 0,003 | 0.891× [0.623, 1.037] | 1,307 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.971× [0.962, 1.106] | 0,003 → 0,003 | 1.030× [0.917, 1.030] | 1,290 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,010 → 0,009 | 1.020× [0.773, 1.033] | 0,010 → 0,012 | 1.113× [0.927, 1.369] | 1,328 |
| Ricerca puntuale · prima chiamata | µs | 43,208 → 41,958 | 0.971× [0.970, 1.010] | 69,500 → 73,500 | 1.044× [0.948, 1.063] | 9,292 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,333 → 1,333 | 1.000× [0.941, 1.000] | 1,333 → 1,208 | 0.935× [0.718, 0.969] | 4,625 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,166 → 1,125 | 1.000× [0.930, 1.036] | 1,166 → 1,083 | 0.963× [0.838, 1.000] | 4,084 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 7,167 → 4,958 | 0.977× [0.643, 0.982] | 4,959 → 5,250 | 1.101× [0.969, 1.151] | 8,208 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 67,459 → 68,625 | 1.041× [1.017, 1.135] | 97,542 → 101 | 1.046× [0.992, 1.070] | 39,209 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 13 → 11,167 | 0.951× [0.859, 1.006] | 9,416 → 10,958 | 1.223× [0.926, 1.425] | 27,125 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,292 → 8,792 | 1.019× [0.965, 1.060] | 8,875 → 8,625 | 0.995× [0.934, 1.019] | 25,958 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 15,959 → 14,375 | 0.817× [0.693, 1.114] | 18,541 → 14,875 | 0.802× [0.617, 0.834] | 37,125 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,953 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 9,219 → 9,203 | 0.998× [0.998, 1.008] | 9,203 → 9,203 | 0.998× [0.998, 1.002] | 6,734 |
| Picco RSS, consolidamento | MiB | — | — | 9,469 → 9,438 | 0.995× [0.992, 0.998] | — |
| Picco RSS, caricamento sql | MiB | 7,438 → 7,484 | 1.008× [1.004, 1.017] | 7,422 → 7,438 | 1.000× [0.996, 1.011] | 6,734 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,953 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 204,80 → 204,80 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,484 | 0.993× [0.990, 0.995] | 6,531 → 6,484 | 0.993× [0.990, 0.995] | 6,500 |
| Picco RSS | MiB | 10,141 → 10,094 | 0.995× [0.986, 1.003] | 10,469 → 10,391 | 0.993× [0.990, 1.000] | 7,312 |
| Picco RSS, riapertura | MiB | 10,125 → 10,094 | 0.997× [0.986, 1.002] | 10,469 → 10,391 | 0.993× [0.990, 1.000] | 7,234 |
| Picco RSS, transazione con rollback | MiB | 10,109 → 10,078 | 0.997× [0.986, 1.002] | 10,453 → 10,375 | 0.993× [0.987, 1.000] | 7,234 |
| RSS corrente | MiB | 10,141 → 10,094 | 0.995× [0.986, 1.003] | 10,469 → 10,391 | 0.993× [0.990, 1.000] | 7,312 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,421 → 2,421 | 1.000× [1.000, 1.000] | 2,484 → 2,484 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,411 → 10,411 | 1.000× [1.000, 1.000] | 21,197 → 21,197 | 1.000× [1.000, 1.000] | 1,502 |
| Potenza media attribuita | W | 0,3523 → 0,3648 | 1.048× [0.981, 1.059] | 0,3918 → 0,3819 | 0.975× [0.923, 0.986] | 0,8741 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 34 → 35 | 1.000× [0.971, 1.059] | 50 → 51 | 1.020× [0.962, 1.060] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.224,80 → 1.215,60 | 1.000× [0.992, 1.009] | 1.788,40 → 1.829,90 | 1.018× [1.013, 1.032] | 1.815,90 |
| CPU di sistema | ms | 5,068 → 4,932 | 0.980× [0.973, 1.003] | 7,186 → 7,348 | 1.019× [0.992, 1.067] | 2,961 |
| CPU totale | ms | 12,248 → 12,156 | 1.000× [0.992, 1.009] | 17,884 → 18,299 | 1.018× [1.013, 1.032] | 18,159 |
| CPU utente | ms | 7,180 → 7,224 | 1.014× [1.006, 1.015] | 10,847 → 10,990 | 1.017× [1.009, 1.027] | 15,195 |
| Occupazione CPU del processo | % | 27,31 → 27,38 | 1.037× [0.967, 1.059] | 30,55 → 29,94 | 0.980× [0.941, 1.006] | 54,70 |
| RSS corrente a fine telemetria | MiB | 10,141 → 10,094 | 0.995× [0.986, 1.003] | 10,469 → 10,391 | 0.993× [0.990, 1.000] | 7,297 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,383 → 2,383 | 1.000× [1.000, 1.000] | 4,852 → 4,852 | 1.000× [1.000, 1.000] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 53,140 → 54,729 | 1.045× [0.967, 1.049] | 82,878 → 80,158 | 0.967× [0.924, 0.975] | 10,261 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,798 → 15,885 | 1.010× [1.003, 1.015] | 22,972 → 23,112 | 1.008× [0.998, 1.011] | 29,048 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.579,79 → 1.588,47 | 1.010× [1.003, 1.015] | 2.297,21 → 2.311,16 | 1.008× [0.998, 1.011] | 2.904,84 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 307 → 303 | 0.987× [0.968, 1.003] | 328 → 322 | 0.982× [0.976, 0.997] | 132 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 10,141 → 10,094 | 0.995× [0.986, 1.003] | 10,469 → 10,391 | 0.993× [0.990, 1.000] | 7,312 |
| Intervallo wall della telemetria | ms | 44,840 → 43,538 | 0.957× [0.953, 1.035] | 58,538 → 60,525 | 1.034× [1.025, 1.082] | 33,502 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 19,196 → 18,097 | 0.903× [0.900, 1.016] | 18,808 → 18,596 | 0.989× [0.855, 1.105] | 12,051 |
| Commit | ms | 19,196 → 18,097 | 0.903× [0.900, 1.016] | 18,808 → 18,596 | 0.989× [0.855, 1.105] | 6,097 |
| Caricamento con tutte le fasi previste | ms | 50,852 → 49,784 | 0.982× [0.960, 0.998] | 73,827 → 73,929 | 1.014× [1.001, 1.030] | 41,981 |
| Righe, tutte le fasi previste | righe/s | 196.649,1 → 200.868,8 | 1.018× [1.002, 1.042] | 135.452,4 → 135.265,3 | 0.986× [0.971, 0.999] | 238.204,9 |
| Consolidamento | ms | — | — | 23,975 → 24,089 | 1.007× [1.003, 1.043] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 571.428,57 → 566.059,10 | 0.995× [0.948, 1.023] | 510.673,07 → 533.333,33 | 1.067× [0.964, 1.073] | 77.070,10 |
| Caricamento durevole | ms | 50,852 → 49,784 | 0.982× [0.960, 0.998] | 49,809 → 49,840 | 1.001× [1.001, 1.042] | 41,981 |
| Righe durevoli | righe/s | 196.649,1 → 200.868,8 | 1.018× [1.002, 1.042] | 200.765,9 → 200.641,7 | 0.999× [0.960, 0.999] | 238.204,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 48.484,85 → 56.578,37 | 1.167× [1.119, 1.310] | 49.180,17 → 55.737,01 | 1.142× [1.100, 1.150] | 54.619,14 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 368.053,00 → 376.194,42 | 1.022× [0.994, 1.048] | 380.923,36 → 340.924,59 | 0.963× [0.884, 1.023] | 3.137,59 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 224.315,84 → 248.447,20 | 1.012× [0.962, 1.148] | 223.473,67 → 224.729,20 | 1.006× [0.776, 1.176] | 777,35 |
| Caricamento SQL | ms | 31,697 → 31,491 | 0.995× [0.988, 1.034] | 30,795 → 31,244 | 1.008× [1.006, 1.095] | 29,908 |
| Righe caricate | righe/s | 315.482,7 → 317.551,9 | 1.005× [0.967, 1.013] | 324.725,8 → 320.064,4 | 0.992× [0.913, 0.994] | 334.361,0 |
| Apertura e DDL | ms | 20,787 → 20,215 | 0.982× [0.937, 0.992] | 21,978 → 21,160 | 0.963× [0.796, 1.029] | 9,409 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 320.841,89 → 322.601,46 | 1.005× [0.803, 1.149] | 317.440,16 → 320.862,48 | 0.997× [0.835, 1.019] | 42.268,29 |
| Riapertura | µs | 240,708 → 249,500 | 1.042× [0.913, 1.048] | 234,083 → 250,458 | 1.014× [1.000, 1.136] | 723,583 |
| Transazione con rollback | µs | 44,125 → 45,208 | 1.030× [0.932, 1.043] | 42,959 → 44,750 | 1.075× [0.985, 1.198] | 17,583 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 25.712,49 → 29.426,13 | 1.149× [1.033, 1.171] | 27.913,62 → 28.832,40 | 1.040× [1.015, 1.118] | 7.356,98 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 80,083 → 74,750 | 0.984× [0.637, 0.984] | 77,167 → 80,459 | 1.043× [0.891, 1.083] | 25,709 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1 → 1,084 | 1.084× [0.961, 1.125] | 1,166 → 1,125 | 1.001× [0.863, 1.039] | 12,834 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 → 0,875 | 1.000× [0.913, 1.000] | 0,917 → 0,875 | 0.905× [0.808, 1.000] | 12,084 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,625 → 4,583 | 1.000× [0.991, 1.059] | 5,167 → 5,084 | 1.008× [0.903, 1.099] | 14,292 |
| Equi-JOIN · prima chiamata | µs | 69,750 → 74,625 | 1.076× [0.777, 1.084] | 69,417 → 71,875 | 1.083× [0.960, 1.245] | 40,833 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 18,583 → 16,416 | 0.883× [0.692, 0.928] | 18,125 → 15,208 | 0.841× [0.839, 0.858] | 17 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,875 → 12,791 | 0.955× [0.856, 0.956] | 14,250 → 12,541 | 0.895× [0.880, 0.941] | 15,667 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 32,125 → 29,875 | 0.865× [0.833, 0.968] | 30,750 → 32 | 1.065× [0.945, 1.076] | 22,417 |
| SUM filtrata · prima chiamata | µs | 778,541 → 760,417 | 0.983× [0.921, 0.991] | 771,667 → 767,958 | 1.007× [0.976, 1.014] | 327,250 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,584 | 0.905× [0.863, 0.951] | 1,667 → 1,708 | 0.950× [0.872, 1.077] | 317,333 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,500 → 1,458 | 0.972× [0.945, 1.000] | 1,541 → 1,500 | 0.970× [0.923, 1.027] | 316,583 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,542 → 6,625 | 1.032× [0.975, 1.053] | 6,458 → 7,583 | 1.180× [1.007, 1.213] | 321,541 |
| GROUP BY COUNT · prima chiamata | ms | 1,653 → 1,686 | 1.008× [0.986, 1.060] | 1,655 → 1,703 | 1.033× [0.993, 1.048] | 1,348 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.000× [0.857, 1.831] | 0,003 → 0,003 | 1.067× [0.874, 1.718] | 1,286 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.000× [0.941, 1.076] | 0,003 → 0,003 | 0.984× [0.957, 1.111] | 1,267 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 → 0,008 | 0.979× [0.866, 0.985] | 0,008 → 0,009 | 1.133× [0.945, 1.140] | 1,301 |
| Ricerca puntuale · prima chiamata | µs | 48,625 → 48,792 | 1.038× [0.762, 1.044] | 102,958 → 107,292 | 1.050× [1.042, 1.103] | 33,625 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,334 → 2,291 | 1.038× [0.897, 1.821] | 2,209 → 2,292 | 1.019× [1.000, 1.208] | 22,375 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,084 | 1.000× [0.961, 1.041] | 1,958 → 2,125 | 1.085× [0.961, 1.149] | 19,667 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,375 → 6,042 | 1.007× [0.779, 1.014] | 6,375 → 6,458 | 1.000× [0.993, 1.027] | 28,875 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 151,500 → 165,417 | 1.101× [0.807, 1.151] | 249,541 → 263,666 | 1.064× [0.958, 1.068] | 163,500 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 35,333 → 32,667 | 0.921× [0.896, 1.063] | 32,792 → 34,292 | 1.000× [0.996, 1.046] | 135,417 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,916 → 31,542 | 0.990× [0.966, 1.013] | 31,791 → 31,709 | 0.986× [0.973, 1.037] | 131,667 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 53,167 → 38,666 | 0.712× [0.680, 0.788] | 48,833 → 41,834 | 0.863× [0.681, 0.882] | 144,500 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 11,531 → 11,484 | 0.997× [0.991, 0.999] | 11,516 → 11,484 | 0.995× [0.995, 1.007] | 7,953 |
| Picco RSS, consolidamento | MiB | — | — | 13,047 → 12,969 | 0.993× [0.990, 1.002] | — |
| Picco RSS, caricamento sql | MiB | 8,141 → 8,109 | 0.998× [0.994, 1.000] | 8,109 → 8,078 | 0.996× [0.992, 1.012] | 7,953 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 280,17 → 280,17 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,594 → 6,516 | 0.988× [0.983, 0.993] | 6,562 → 6,500 | 0.990× [0.986, 0.990] | 6,500 |
| Picco RSS | MiB | 12,578 → 12,422 | 0.988× [0.972, 1.001] | 14,094 → 14,172 | 1.000× [0.985, 1.014] | 8,734 |
| Picco RSS, riapertura | MiB | 12,578 → 12,422 | 0.988× [0.972, 1.001] | 14,094 → 14,172 | 1.000× [0.985, 1.014] | 8,641 |
| Picco RSS, transazione con rollback | MiB | 12,562 → 12,406 | 0.988× [0.969, 1.001] | 14,094 → 14,125 | 0.997× [0.982, 1.012] | 8,625 |
| RSS corrente | MiB | 12,578 → 12,422 | 0.988× [0.972, 1.001] | 14,094 → 14,172 | 1.000× [0.985, 1.014] | 8,734 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,925 → 3,925 | 1.000× [1.000, 1.000] | 4,114 → 4,114 | 1.000× [1.000, 1.000] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,492 → 2,492 | 1.000× [1.000, 1.000] | 4,803 → 4,803 | 1.000× [1.000, 1.000] | 0,828 |
| Potenza media attribuita | W | 0,7618 → 0,7723 | 1.014× [1.005, 1.048] | 0,7132 → 0,7108 | 0.997× [0.983, 1.047] | 1,0714 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 40 → 40 | 1.026× [1.000, 1.100] | 60 → 61 | 1.017× [1.016, 1.017] | 24 |
| CPU totale per riga logica del carico | ns/riga | 4.264,30 → 4.243 | 0.999× [0.976, 1.023] | 5.284,40 → 5.368,10 | 1.025× [1.009, 1.061] | 4.781,80 |
| CPU di sistema | ms | 8,060 → 7,816 | 0.972× [0.937, 0.992] | 12,437 → 12,738 | 1.025× [1.024, 1.121] | 6,432 |
| CPU totale | ms | 42,643 → 42,430 | 0.999× [0.976, 1.023] | 52,844 → 53,681 | 1.025× [1.009, 1.061] | 47,818 |
| CPU utente | ms | 34,593 → 34,614 | 1.001× [0.985, 1.035] | 40,508 → 40,868 | 1.004× [0.998, 1.073] | 41,454 |
| Occupazione CPU del processo | % | 56,25 → 58,18 | 1.038× [0.985, 1.044] | 52,90 → 53,78 | 1.010× [1.001, 1.106] | 75,96 |
| RSS corrente a fine telemetria | MiB | 12,578 → 12,422 | 0.988× [0.972, 1.001] | 14,094 → 14,172 | 1.000× [0.985, 1.014] | 8,719 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,703 → 5,703 | 1.000× [1.000, 1.000] | 10,992 → 10,992 | 1.000× [1.000, 1.000] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 75,532 → 76,621 | 1.015× [1.010, 1.044] | 110,948 → 110,129 | 0.993× [0.985, 1.042] | 29,988 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 57,448 → 57,565 | 0.999× [0.996, 1.003] | 70,767 → 70,947 | 1.004× [0.998, 1.005] | 67,687 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.744,80 → 5.756,46 | 0.999× [0.996, 1.003] | 7.076,66 → 7.094,67 | 1.004× [0.998, 1.005] | 6.768,75 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 463 → 452 | 0.976× [0.950, 1.000] | 560 → 564 | 0.998× [0.974, 1.021] | 222 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 12,578 → 12,422 | 0.988× [0.972, 1.001] | 14,094 → 14,172 | 1.000× [0.985, 1.014] | 8,734 |
| Intervallo wall della telemetria | ms | 75,506 → 74,433 | 0.985× [0.957, 0.990] | 99,075 → 99,812 | 1.007× [0.960, 1.015] | 63,177 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 67,555 → 73,740 | 1.092× [0.877, 1.169] | 66,782 → 73,793 | 1.127× [0.990, 1.132] | 30,035 |
| Commit | ms | 67,555 → 73,740 | 1.092× [0.877, 1.169] | 66,782 → 73,793 | 1.127× [0.990, 1.132] | 8,800 |
| Caricamento con tutte le fasi previste | ms | 359,925 → 363,318 | 1.015× [0.907, 1.023] | 490,281 → 494,165 | 1.008× [0.996, 1.019] | 351,744 |
| Righe, tutte le fasi previste | righe/s | 277.835,8 → 275.241,0 | 0.985× [0.977, 1.102] | 203.964,5 → 202.361,6 | 0.992× [0.981, 1.004] | 284.297,8 |
| Consolidamento | ms | — | — | 128,946 → 129,717 | 0.999× [0.999, 1.069] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 521.648,41 → 538.097,29 | 1.066× [1.032, 1.090] | 545.434,71 → 540.540,54 | 0.974× [0.973, 1.033] | 517,81 |
| Caricamento durevole | ms | 359,925 → 363,318 | 1.015× [0.907, 1.023] | 360,495 → 364,447 | 1.003× [0.995, 1.011] | 351,744 |
| Righe durevoli | righe/s | 277.835,8 → 275.241,0 | 0.985× [0.977, 1.102] | 277.396,5 → 274.388,0 | 0.997× [0.989, 1.005] | 284.297,8 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.589,88 → 55.427,46 | 1.103× [1.052, 1.217] | 47.337,73 → 58.281,85 | 1.275× [1.162, 1.308] | 55.096,42 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 213.529,21 → 196.070,74 | 0.930× [0.693, 1.203] | 202.028,36 → 218.188,17 | 0.974× [0.842, 1.291] | 190,43 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 191.080,37 → 224.709,00 | 1.249× [1.176, 1.311] | 223.035,06 → 209.775,54 | 0.941× [0.713, 0.989] | 50,82 |
| Caricamento SQL | ms | 295,962 → 289,578 | 0.982× [0.915, 1.007] | 294,864 → 290,598 | 0.974× [0.966, 1.016] | 321,799 |
| Righe caricate | righe/s | 337.880,6 → 345.330,4 | 1.018× [0.993, 1.093] | 339.139,9 → 344.118,5 | 1.027× [0.984, 1.035] | 310.752,7 |
| Apertura e DDL | ms | 20,684 → 20,478 | 0.971× [0.960, 0.990] | 21,589 → 21,475 | 0.995× [0.941, 1.099] | 10,088 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 306.899,09 → 275.877,29 | 0.858× [0.790, 1.074] | 281.040,98 → 335.188,04 | 1.200× [1.011, 1.285] | 47.095,61 |
| Riapertura | µs | 291,750 → 282,375 | 1.037× [0.844, 1.086] | 286,375 → 290,292 | 1.014× [0.869, 1.160] | 871,417 |
| Transazione con rollback | µs | 58,125 → 57,208 | 1.078× [0.840, 1.158] | 53,500 → 59,375 | 1.178× [1.025, 1.198] | 24,875 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.732,11 → 28.860,03 | 1.084× [1.080, 1.109] | 26.893,72 → 28.957,64 | 1.077× [0.872, 1.138] | 7.104,78 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,111 → 0,103 | 0.925× [0.752, 1.390] | 0,114 → 0,104 | 0.919× [0.878, 0.983] | 2,475 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.040× [0.961, 1.125] | 0,001 → 0,001 | 1.000× [0.959, 1.167] | 1,918 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000958 → 0,000875 | 0.912× [0.870, 0.955] | 0,000958 → 0,000917 | 0.957× [0.913, 0.957] | 1,899 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 0.868× [0.846, 0.960] | 0,005 → 0,005 | 0.984× [0.967, 1.090] | 1,984 |
| Equi-JOIN · prima chiamata | µs | 72,834 → 76,166 | 1.047× [0.763, 1.192] | 73,208 → 74,834 | 1.047× [1.022, 1.069] | 44,958 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,334 → 14,250 | 0.903× [0.755, 1.066] | 18,625 → 14,458 | 0.749× [0.670, 0.813] | 17,833 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,792 → 12,500 | 0.913× [0.893, 0.918] | 13,959 → 12,791 | 0.916× [0.893, 0.945] | 15,209 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 30,583 → 27,958 | 0.871× [0.866, 1.000] | 31,375 → 27,250 | 0.878× [0.725, 0.894] | 21,708 |
| SUM filtrata · prima chiamata | ms | 8,394 → 8,293 | 0.987× [0.915, 1.089] | 8,071 → 7,802 | 0.969× [0.956, 0.976] | 5,241 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.953× [0.849, 1.000] | 0,002 → 0,002 | 0.958× [0.787, 1.097] | 5,245 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,001 | 0.947× [0.897, 1.000] | 0,002 → 0,002 | 0.947× [0.923, 0.971] | 5,225 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,012 → 0,018 | 1.095× [1.034, 1.711] | 0,016 → 0,015 | 1.064× [0.756, 1.193] | 5,276 |
| GROUP BY COUNT · prima chiamata | ms | 8,522 → 8,439 | 0.978× [0.899, 1.078] | 7,835 → 7,850 | 1.000× [0.957, 1.008] | 20,126 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 → 0,003 | 0.756× [0.727, 0.802] | 0,003 → 0,003 | 0.975× [0.934, 2.328] | 19,710 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.861× [0.833, 0.877] | 0,003 → 0,003 | 1.030× [0.955, 1.062] | 19,380 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,010 → 0,011 | 0.866× [0.856, 1.166] | 0,010 → 0,010 | 1.066× [0.859, 1.169] | 19,884 |
| Ricerca puntuale · prima chiamata | µs | 53,917 → 53 | 0.983× [0.775, 1.382] | 110,667 → 116,667 | 1.035× [1.024, 1.110] | 55,042 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,375 → 2,625 | 1.000× [0.927, 1.140] | 2,292 → 2,167 | 0.945× [0.926, 0.983] | 21,583 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,125 | 1.020× [0.961, 1.122] | 2,042 → 1,958 | 0.959× [0.941, 0.959] | 19,667 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,958 → 6,333 | 0.993× [0.910, 1.332] | 8,791 → 6,208 | 0.706× [0.615, 1.034] | 22,792 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 146,166 → 169,375 | 1.088× [1.033, 1.233] | 251,166 → 265,833 | 1.058× [0.945, 1.258] | 186,667 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 35,292 → 32,667 | 0.956× [0.902, 0.999] | 34,542 → 32,375 | 0.964× [0.929, 0.984] | 139,500 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,916 → 31,708 | 0.992× [0.990, 0.997] | 31,666 → 31,416 | 0.993× [0.979, 1.003] | 133,875 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 50,708 → 41,375 | 0.752× [0.739, 0.816] | 50,667 → 41,542 | 0.825× [0.668, 1.581] | 144,709 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 13,875 → 13,969 | 1.009× [0.992, 1.012] | 13,953 → 13,906 | 0.997× [0.992, 1.009] | 9,359 |
| Picco RSS, consolidamento | MiB | — | — | 14,703 → 14,609 | 0.993× [0.986, 1.004] | — |
| Picco RSS, caricamento sql | MiB | 8,109 → 8,203 | 1.013× [0.989, 1.021] | 8,156 → 8,125 | 0.990× [0.985, 1.017] | 9,359 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 252,64 → 252,64 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,562 → 6,516 | 0.990× [0.988, 0.995] | 6,562 → 6,500 | 0.990× [0.988, 0.993] | 6,547 |
| Picco RSS | MiB | 14,906 → 14,922 | 1.003× [0.983, 1.007] | 15,922 → 15,797 | 0.992× [0.978, 0.999] | 11,688 |
| Picco RSS, riapertura | MiB | 14,906 → 14,922 | 1.003× [0.983, 1.007] | 15,922 → 15,797 | 0.992× [0.977, 0.999] | 11,688 |
| Picco RSS, transazione con rollback | MiB | 14,891 → 14,906 | 1.004× [0.982, 1.006] | 15,891 → 15,766 | 0.992× [0.976, 1.000] | 11,688 |
| RSS corrente | MiB | 14,906 → 14,922 | 1.003× [0.983, 1.007] | 15,922 → 15,797 | 0.992× [0.978, 0.999] | 11,688 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,123 → 5,123 | 1.000× [1.000, 1.000] | 5,315 → 5,315 | 1.000× [1.000, 1.000] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,896 → 2,896 | 1.000× [1.000, 1.000] | 5,594 → 5,594 | 1.000× [1.000, 1.000] | 0,885 |
| Potenza media attribuita | W | 1,2872 → 1,2666 | 0.984× [0.980, 1.083] | 1,2057 → 1,2047 | 0.991× [0.988, 1.009] | 1,2870 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 58 → 56 | 0.982× [0.663, 1.017] | 148 → 130 | 0.872× [0.783, 0.992] | 39 |
| CPU totale per riga logica del carico | ns/riga | 3.631,93 → 3.692,86 | 1.021× [0.901, 1.024] | 4.697,09 → 4.811,02 | 1.019× [1.010, 1.030] | 5.116,54 |
| CPU di sistema | ms | 50,067 → 58,957 | 1.196× [0.737, 1.233] | 91,451 → 105,741 | 1.156× [1.050, 1.196] | 81,057 |
| CPU totale | ms | 363,193 → 369,286 | 1.021× [0.901, 1.024] | 469,709 → 481,102 | 1.019× [1.010, 1.030] | 511,654 |
| CPU utente | ms | 315,393 → 309,397 | 0.989× [0.931, 0.996] | 375,560 → 374,210 | 0.999× [0.979, 0.999] | 430,708 |
| Occupazione CPU del processo | % | 90,88 → 91,02 | 1.004× [0.989, 1.006] | 89,73 → 89,89 | 1.005× [1.000, 1.034] | 96,65 |
| RSS corrente a fine telemetria | MiB | 14,906 → 14,922 | 1.003× [0.983, 1.007] | 15,922 → 15,797 | 0.992× [0.978, 0.999] | 11,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,285 → 66,285 | 1.000× [1.000, 1.000] | 128,047 → 128,047 | 1.000× [1.000, 1.000] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 165,854 → 163,372 | 0.983× [0.983, 1.099] | 240,735 → 238,994 | 0.990× [0.985, 1.004] | 38,297 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 514,700 → 512,962 | 0.997× [0.985, 1.001] | 641,298 → 641,994 | 1.003× [1.001, 1.005] | 682,509 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.147,00 → 5.129,62 | 0.997× [0.985, 1.001] | 6.412,98 → 6.419,94 | 1.003× [1.001, 1.005] | 6.825,09 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 611 → 613 | 1.007× [0.974, 1.011] | 676 → 668 | 0.988× [0.967, 0.999] | 410 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,906 → 14,922 | 1.003× [0.983, 1.007] | 15,922 → 15,797 | 0.992× [0.978, 0.999] | 11,688 |
| Intervallo wall della telemetria | ms | 399,659 → 405,731 | 1.017× [0.910, 1.018] | 531,900 → 535,774 | 1.010× [0.996, 1.015] | 528,664 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 575,243 → 574,638 | 0.999× [0.982, 1.002] | 580,937 → 584,374 | 0.997× [0.994, 1.135] | 113,792 |
| Commit | ms | 575,243 → 574,638 | 0.999× [0.982, 1.002] | 580,937 → 584,374 | 0.997× [0.994, 1.135] | 8,982 |
| Caricamento con tutte le fasi previste | s | 3,438 → 3,397 | 0.988× [0.982, 1.001] | 4,588 → 4,601 | 1.008× [1.000, 1.035] | 3,337 |
| Righe, tutte le fasi previste | righe/s | 290.909,0 → 294.372,5 | 1.012× [0.999, 1.019] | 217.960,2 → 217.342,5 | 0.992× [0.967, 1.000] | 299.688,0 |
| Consolidamento | s | — | — | 1,172 → 1,200 | 1.024× [1.003, 1.058] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 553.097,35 → 493.875,94 | 0.893× [0.832, 1.022] | 545.434,71 → 493.778,39 | 0.972× [0.905, 0.991] | 42,21 |
| Caricamento durevole | s | 3,438 → 3,397 | 0.988× [0.982, 1.001] | 3,416 → 3,412 | 1.003× [0.999, 1.026] | 3,337 |
| Righe durevoli | righe/s | 290.909,0 → 294.372,5 | 1.012× [0.999, 1.019] | 292.724,9 → 293.104,8 | 0.997× [0.974, 1.001] | 299.688,0 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 49.813,20 → 60.151,10 | 1.243× [0.957, 1.255] | 49.648,49 → 56.100,98 | 1.130× [0.738, 1.539] | 52.242,24 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 95.087,77 → 106.664,39 | 1.207× [0.825, 1.366] | 134.985,56 → 114.721,00 | 0.834× [0.730, 0.980] | 17,01 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 97.244,10 → 115.048,32 | 1.007× [1.003, 1.314] | 99.996,00 → 122.576,06 | 1.177× [1.076, 1.331] | 4,74 |
| Caricamento SQL | s | 2,843 → 2,828 | 0.986× [0.978, 1.005] | 2,828 → 2,827 | 1.004× [1.000, 1.004] | 3,223 |
| Righe caricate | righe/s | 351.745,5 → 353.613,4 | 1.015× [0.995, 1.022] | 353.586,8 → 353.685,0 | 0.996× [0.996, 1.000] | 310.299,3 |
| Apertura e DDL | ms | 19,933 → 23,800 | 1.272× [0.890, 1.407] | 23,437 → 24,420 | 1.051× [0.910, 1.130] | 11,890 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 308.508,67 → 280.363,35 | 0.890× [0.596, 1.300] | 320.862,48 → 198.672,87 | 0.910× [0.619, 1.011] | 45.011,39 |
| Riapertura | ms | 0,385 → 0,380 | 0.986× [0.699, 1.178] | 0,374 → 0,398 | 0.973× [0.958, 1.205] | 1,052 |
| Transazione con rollback | µs | 62,875 → 74,333 | 1.182× [0.737, 1.370] | 65 → 71,916 | 1.106× [1.047, 1.275] | 23,833 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.229,51 → 29.725,28 | 1.117× [1.116, 1.133] | 26.815,69 → 27.855,31 | 1.025× [1.012, 1.067] | 7.146,69 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,116 → 0,117 | 1.099× [0.959, 1.389] | 0,121 → 0,117 | 0.958× [0.935, 0.964] | 24,719 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.217× [1.041, 1.417] | 0,001 → 0,001 | 1.088× [1.000, 1.208] | 23,580 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000875 → 0,000875 | 0.953× [0.913, 1.000] | 0,000916 → 0,000833 | 0.999× [0.864, 1.001] | 23,483 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,006 | 1.149× [0.962, 1.235] | 0,005 → 0,006 | 1.036× [1.034, 1.134] | 24,283 |
| Equi-JOIN · prima chiamata | µs | 77,125 → 82,417 | 1.069× [0.615, 1.172] | 79,500 → 78,709 | 0.990× [0.927, 1.292] | 42,042 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,667 → 13 | 0.851× [0.765, 0.993] | 18,500 → 15,500 | 0.838× [0.556, 0.991] | 20 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14 → 12,208 | 0.893× [0.832, 0.920] | 14,833 → 12,542 | 0.857× [0.805, 0.883] | 15,458 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 32,875 → 31,458 | 0.881× [0.853, 1.029] | 29,833 → 30,250 | 1.158× [0.772, 2.015] | 22,209 |
| SUM filtrata · prima chiamata | ms | 82,871 → 82,889 | 0.992× [0.972, 1.028] | 78,047 → 77,738 | 1.003× [0.962, 1.078] | 57,720 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.958× [0.690, 1.200] | 0,002 → 0,002 | 1.001× [1.001, 1.125] | 60,059 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,001 | 0.892× [0.854, 0.973] | 0,001 → 0,002 | 1.029× [0.892, 1.086] | 56,265 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,035 → 0,039 | 0.901× [0.822, 1.225] | 0,030 → 0,036 | 1.202× [1.020, 1.482] | 60,490 |
| GROUP BY COUNT · prima chiamata | ms | 87,346 → 86,218 | 0.982× [0.947, 1.040] | 81,709 → 83,486 | 1.008× [0.982, 1.094] | 212,617 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,004 | 1.118× [0.893, 1.119] | 0,004 → 0,003 | 0.837× [0.793, 0.899] | 212,060 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.985× [0.954, 1.108] | 0,003 → 0,003 | 0.927× [0.897, 0.938] | 208,383 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,031 → 0,027 | 0.947× [0.757, 1.039] | 0,026 → 0,029 | 1.174× [0.845, 1.488] | 213,335 |
| Ricerca puntuale · prima chiamata | µs | 80,250 → 79,709 | 1.198× [0.715, 1.222] | 142,291 → 150,875 | 1.074× [1.040, 1.144] | 88,709 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,292 → 2,583 | 1.127× [0.893, 1.170] | 2,250 → 2,250 | 1.000× [0.962, 1.015] | 21,958 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,209 | 1.060× [0.981, 1.145] | 2,083 → 2 | 1.000× [0.960, 1.038] | 20,166 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,958 → 7,292 | 0.964× [0.931, 1.928] | 6,583 → 11,666 | 1.244× [1.013, 2.484] | 24,083 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 178,167 → 175 | 0.982× [0.858, 1.183] | 375,291 → 355,833 | 1.023× [0.910, 1.063] | 193,333 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 34,834 → 32,875 | 0.949× [0.944, 1.000] | 32,375 → 35,708 | 1.103× [1.016, 1.149] | 139,958 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,833 → 31,375 | 0.992× [0.983, 0.994] | 31,500 → 31,542 | 1.001× [0.983, 1.003] | 135,375 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 56,125 → 37,542 | 0.690× [0.655, 0.708] | 53,583 → 42,167 | 0.787× [0.779, 0.810] | 145,958 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 256,109 → 256,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 14 → 14,031 | 1.002× [1.002, 1.003] | 13,984 → 14,016 | 1.003× [0.997, 1.004] | 9,516 |
| Picco RSS, consolidamento | MiB | — | — | 14,391 → 14,312 | 0.996× [0.986, 0.996] | — |
| Picco RSS, caricamento sql | MiB | 8,109 → 8,203 | 1.008× [1.008, 1.012] | 8,125 → 8,172 | 1.006× [0.996, 1.014] | 9,516 |
| File principale | MiB | 129,797 → 129,812 | 1.000× [1.000, 1.000] | 240,469 → 240,500 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 136,10 → 136,12 | 1.000× [1.000, 1.000] | 252,15 → 252,18 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,562 → 6,500 | 0.993× [0.990, 0.993] | 6,562 → 6,500 | 0.990× [0.986, 0.993] | 6,547 |
| Picco RSS | MiB | 15,203 → 14,984 | 0.983× [0.983, 0.995] | 15,844 → 15,609 | 0.988× [0.985, 0.988] | 11,953 |
| Picco RSS, riapertura | MiB | 15,203 → 14,984 | 0.983× [0.983, 0.995] | 15,844 → 15,609 | 0.988× [0.985, 0.988] | 11,953 |
| Picco RSS, transazione con rollback | MiB | 15,172 → 14,969 | 0.984× [0.984, 0.996] | 15,828 → 15,562 | 0.986× [0.983, 0.987] | 11,953 |
| RSS corrente | MiB | 15,203 → 14,984 | 0.983× [0.983, 0.995] | 15,844 → 15,609 | 0.988× [0.985, 0.988] | 11,797 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,186 → 5,123 | 0.988× [0.974, 1.000] | 5,360 → 5,360 | 1.000× [1.000, 1.000] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,905 | 0.988× [0.974, 1.000] | 5,631 → 5,632 | 1.000× [1.000, 1.000] | 0,881 |
| Potenza media attribuita | W | 1,3725 → 1,3817 | 1.007× [0.992, 1.008] | 1,3004 → 1,2950 | 0.995× [0.966, 0.999] | 1,3029 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 110 → 132 | 1.162× [0.947, 1.200] | 614 → 639 | 1.046× [0.851, 1.081] | 105 |
| CPU totale per riga logica del carico | ns/riga | 3.603,63 → 3.544,99 | 0.984× [0.981, 1.001] | 4.672,15 → 4.708,65 | 1.005× [0.996, 1.012] | 5.103,07 |
| CPU di sistema | ms | 508,424 → 476,028 | 0.953× [0.920, 0.981] | 971,530 → 988,037 | 1.022× [0.964, 1.024] | 739,634 |
| CPU totale | s | 3,604 → 3,545 | 0.984× [0.981, 1.001] | 4,672 → 4,709 | 1.005× [0.996, 1.012] | 5,103 |
| CPU utente | s | 3,082 → 3,069 | 0.991× [0.989, 1.005] | 3,707 → 3,716 | 1.005× [1.000, 1.009] | 4,363 |
| Occupazione CPU del processo | % | 98,58 → 98,25 | 0.997× [0.995, 0.999] | 97,64 → 97,80 | 1.002× [0.965, 1.004] | 99,28 |
| RSS corrente a fine telemetria | MiB | 15,203 → 14,984 | 0.983× [0.983, 0.995] | 15,844 → 15,609 | 0.988× [0.985, 0.988] | 11,781 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,657 → 0,649 | 0.988× [0.974, 1.000] | 1,259 → 1,259 | 1.000× [1.000, 1.000] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 184,156 → 181,554 | 0.986× [0.984, 1.018] | 269,362 → 267,744 | 0.992× [0.968, 0.998] | 38,924 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 5,006 → 4,971 | 0.995× [0.990, 0.996] | 6,223 → 6,235 | 1.001× [0.998, 1.003] | 6,708 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.006,25 → 4.970,98 | 0.995× [0.990, 0.996] | 6.222,77 → 6.234,62 | 1.001× [0.998, 1.003] | 6.708,11 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 630 → 616 | 0.973× [0.973, 0.992] | 671 → 656 | 0.982× [0.978, 0.982] | 427 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 15,203 → 14,984 | 0.983× [0.983, 0.995] | 15,844 → 15,609 | 0.988× [0.985, 0.988] | 11,953 |
| Intervallo wall della telemetria | s | 3,656 → 3,613 | 0.988× [0.982, 1.004] | 4,785 → 4,814 | 1.008× [1.002, 1.033] | 5,142 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 120,98 → 118,26 | 0.998× [0.881, 1.255] | 121,95 → 117,21 | 0.986× [0.915, 1.032] | 102,84 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.160,80 → 1.266,87 | 1.091× [0.980, 1.224] | 1.213,78 → 1.212,56 | 0.999× [0.928, 1.001] | 51.722,97 |
| DELETE batch · frequenza di servizio | op/s | 110,17 → 108,64 | 0.997× [0.897, 1.252] | 110,75 → 107,49 | 0.987× [0.916, 1.029] | 102,62 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 138,49 → 150,38 | 1.030× [0.909, 1.355] | 142,66 → 143,96 | 0.987× [0.944, 1.029] | 102,08 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.381,46 → 3.480,77 | 1.029× [1.015, 1.127] | 3.579,26 → 3.542,16 | 0.982× [0.946, 1.089] | 17.940,02 |
| INSERT batch · frequenza di servizio | op/s | 133,04 → 144,58 | 1.029× [0.913, 1.346] | 136,93 → 138,08 | 0.990× [0.946, 1.026] | 101,45 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 97,50 → 109,22 | 1.120× [0.875, 1.223] | 109,68 → 108,06 | 0.917× [0.893, 1.002] | 96,94 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 958,02 → 693,62 | 0.737× [0.684, 0.798] | 996,95 → 682,90 | 0.682× [0.549, 0.685] | 30.907,48 |
| UPDATE batch · frequenza di servizio | op/s | 88,34 → 94,36 | 1.068× [0.851, 1.168] | 98,22 → 93,51 | 0.867× [0.865, 0.958] | 96,59 |
| Consolidamento | ms | 0 → 0 | — | 12,963 → 10,052 | 0.773× [0.674, 0.929] | 0 |
| Commit in preparazione | ms | 11,091 → 11,112 | 1.002× [0.809, 1.897] | 11,354 → 10,550 | 0.929× [0.767, 1.189] | 9,560 |
| Caricamento in preparazione | ms | 1,983 → 1,491 | 0.834× [0.515, 0.964] | 1,560 → 1,513 | 0.939× [0.882, 1.138] | 0,514 |
| Preparazione | ms | 33,476 → 32,242 | 0.998× [0.846, 1.332] | 43,262 → 40,437 | 0.931× [0.864, 1.051] | 20,007 |
| Apertura e schema in preparazione | ms | 20,402 → 20,048 | 1.000× [0.873, 1.272] | 18,108 → 19,300 | 1.061× [1.027, 1.066] | 10,059 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 134,05 → 137,11 | 1.092× [0.831, 1.324] | 136,13 → 136,49 | 1.055× [0.908, 1.081] | 104,07 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 26.709,64 → 27.222,28 | 1.027× [0.933, 1.057] | 20.288,62 → 20.888,82 | 1.043× [0.980, 1.071] | 91.676,34 |
| DELETE singolo · frequenza di servizio | op/s | 133,38 → 136,41 | 1.092× [0.831, 1.322] | 135,21 → 135,56 | 1.055× [0.908, 1.081] | 103,94 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 139,24 → 144,76 | 0.984× [0.904, 1.325] | 146,01 → 145,99 | 1.024× [0.919, 1.070] | 104,00 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 17.959,62 → 18.557,31 | 1.001× [0.968, 1.071] | 18.046,45 → 19.057,46 | 1.047× [0.973, 1.146] | 73.381,14 |
| INSERT singolo · frequenza di servizio | op/s | 138,19 → 143,66 | 0.985× [0.905, 1.322] | 144,83 → 144,91 | 1.024× [0.921, 1.070] | 103,84 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 120,88 → 135,04 | 1.117× [0.850, 1.157] | 138,60 → 136,19 | 0.983× [0.863, 1.028] | 97,36 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 15.059,39 → 12.612,59 | 0.854× [0.838, 0.883] | 15.004,42 → 12.537,56 | 0.836× [0.824, 0.913] | 60.212,27 |
| UPDATE singolo · frequenza di servizio | op/s | 119,92 → 133,63 | 1.114× [0.850, 1.154] | 137,23 → 134,74 | 0.982× [0.863, 1.026] | 97,17 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 8,517 → 8,621 | 0.985× [0.705, 1.153] | 8,439 → 8,610 | 1.020× [0.959, 1.098] | 10,908 |
| DELETE batch · P95 | ms | 14,011 → 14,426 | 1.030× [0.857, 1.070] | 13,509 → 13,921 | 1.031× [0.983, 1.135] | 11,912 |
| DELETE batch · P99 | ms | 15,288 → 15,032 | 0.983× [0.867, 1.143] | 14,131 → 15,894 | 1.065× [1.023, 1.133] | 12,699 |
| DELETE batch · minimo dei campioni | ms | 5,636 → 5,497 | 0.980× [0.961, 1.005] | 5,461 → 5,672 | 1.037× [1.020, 1.091] | 3,503 |
| DELETE batch · massimo dei campioni | ms | 16,609 → 16,634 | 0.958× [0.952, 1.098] | 16,038 → 16,726 | 1.052× [0.967, 1.448] | 17,978 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 7,530 → 7,942 | 1.002× [0.692, 1.194] | 7,447 → 7,711 | 1.010× [0.961, 1.102] | 10,883 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,195 → 13,402 | 1.016× [0.881, 1.083] | 12,770 → 13,121 | 1.028× [0.984, 1.170] | 11,889 |
| DELETE batch, commit e checkpoint · P99 | ms | 13,894 → 14,268 | 1.008× [0.903, 1.111] | 13,547 → 14,399 | 1.045× [1.016, 1.107] | 12,674 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 5,054 → 4,918 | 0.975× [0.961, 0.993] | 4,892 → 5,085 | 1.039× [1.009, 1.100] | 3,491 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 15,133 → 15,143 | 0.953× [0.945, 1.117] | 14,946 → 15,249 | 1.006× [0.920, 1.514] | 17,955 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | µs | 754,438 → 737,729 | 0.978× [0.884, 1.015] | 740,812 → 746,270 | 1.007× [1.004, 1.229] | 21,312 |
| DELETE batch, esecuzione · P95 | ms | 1,486 → 1,492 | 0.986× [0.777, 1.029] | 1,413 → 1,482 | 1.049× [1.011, 1.326] | 0,024 |
| DELETE batch, esecuzione · P99 | ms | 1,503 → 1,509 | 1.004× [0.989, 1.046] | 1,496 → 1,504 | 1.002× [0.986, 1.013] | 0,025 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 582,500 → 571,750 | 0.970× [0.964, 1.001] | 568,667 → 579,250 | 1.023× [1.013, 1.030] | 8,042 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,510 → 1,524 | 1.004× [0.952, 1.061] | 1,530 → 1,523 | 0.996× [0.995, 1.016] | 0,026 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 7,126 → 6,228 | 0.955× [0.566, 1.094] | 6,626 → 6,549 | 0.988× [0.933, 1.050] | 10,950 |
| INSERT batch · P95 | ms | 11,407 → 11,699 | 1.019× [0.927, 1.109] | 11,834 → 11,695 | 0.988× [0.962, 1.041] | 11,689 |
| INSERT batch · P99 | ms | 12,382 → 12,346 | 1.004× [0.937, 1.071] | 12,395 → 12,469 | 0.977× [0.933, 1.095] | 13,318 |
| INSERT batch · minimo dei campioni | ms | 4,054 → 4,049 | 0.987× [0.981, 1.031] | 4,073 → 3,963 | 0.987× [0.970, 1.029] | 3,539 |
| INSERT batch · massimo dei campioni | ms | 12,699 → 12,487 | 0.984× [0.923, 2.243] | 13,794 → 14,598 | 1.193× [0.626, 1.257] | 18,001 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 6,866 → 5,946 | 0.967× [0.555, 1.091] | 6,418 → 6,215 | 0.968× [0.914, 1.059] | 10,888 |
| INSERT batch, commit e checkpoint · P95 | ms | 11,137 → 11,278 | 1.007× [0.915, 1.122] | 11,584 → 11,475 | 0.991× [0.965, 1.053] | 11,624 |
| INSERT batch, commit e checkpoint · P99 | ms | 12,126 → 12,058 | 0.998× [0.945, 1.071] | 12,149 → 12,251 | 0.969× [0.956, 1.120] | 13,256 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 3,823 → 3,772 | 0.983× [0.976, 1.029] | 3,824 → 3,727 | 0.991× [0.969, 1.027] | 3,496 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,446 → 12,258 | 0.986× [0.944, 2.265] | 13,386 → 14,353 | 1.208× [0.617, 1.284] | 17,934 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | µs | 282,708 → 269,416 | 0.953× [0.925, 0.979] | 278,708 → 283,750 | 1.018× [0.969, 1.150] | 58,750 |
| INSERT batch, esecuzione · P95 | µs | 494,167 → 408,292 | 0.826× [0.594, 1.058] | 358,291 → 344,166 | 0.961× [0.592, 1.611] | 69,125 |
| INSERT batch, esecuzione · P99 | µs | 566,250 → 560,584 | 0.974× [0.750, 1.019] | 564,708 → 563,250 | 0.951× [0.713, 1.372] | 73,916 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 209,500 → 212,250 | 0.995× [0.993, 1.027] | 206,250 → 212,500 | 1.030× [1.026, 1.043] | 22,041 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 574,209 → 561,667 | 0.965× [0.964, 1.051] | 567,042 → 564,667 | 0.950× [0.761, 1.046] | 75,917 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 10,468 → 9,751 | 0.932× [0.730, 1.176] | 9,292 → 10,037 | 1.156× [1.072, 1.158] | 11,871 |
| UPDATE batch · P95 | ms | 15,944 → 16,703 | 1.019× [1.011, 1.133] | 15,642 → 15,930 | 1.101× [0.994, 1.109] | 12,000 |
| UPDATE batch · P99 | ms | 16,678 → 17,326 | 1.039× [0.891, 1.117] | 16,525 → 17,459 | 1.078× [1.003, 1.123] | 12,095 |
| UPDATE batch · minimo dei campioni | ms | 5,798 → 5,973 | 0.991× [0.826, 1.071] | 5,700 → 6,031 | 1.035× [1.026, 1.093] | 3,427 |
| UPDATE batch · massimo dei campioni | ms | 18,758 → 17,701 | 0.935× [0.908, 1.116] | 16,882 → 17,831 | 1.056× [1.026, 1.080] | 15,892 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 9,330 → 8,448 | 0.905× [0.679, 1.095] | 8,322 → 8,633 | 1.079× [1.015, 1.124] | 11,835 |
| UPDATE batch, commit e checkpoint · P95 | ms | 14,398 → 14,400 | 0.974× [0.970, 1.092] | 14,096 → 13,736 | 1.027× [0.949, 1.065] | 11,966 |
| UPDATE batch, commit e checkpoint · P99 | ms | 15,095 → 14,987 | 0.993× [0.824, 1.077] | 14,957 → 15,132 | 1.032× [0.953, 1.038] | 12,062 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 5,112 → 5,067 | 0.952× [0.773, 1.015] | 5,105 → 5,028 | 0.989× [0.982, 1.025] | 3,402 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 18,055 → 15,363 | 0.842× [0.831, 1.075] | 15,336 → 15,520 | 1.012× [0.978, 1.036] | 15,854 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 0,817 → 1,176 | 1.418× [1.413, 1.439] | 0,792 → 1,173 | 1.479× [1.364, 1.864] | 0,033 |
| UPDATE batch, esecuzione · P95 | ms | 1,566 → 2,334 | 1.486× [1.485, 1.497] | 1,558 → 2,328 | 1.500× [1.484, 1.510] | 0,041 |
| UPDATE batch, esecuzione · P99 | ms | 1,585 → 2,346 | 1.476× [1.475, 1.488] | 1,568 → 2,357 | 1.500× [1.465, 1.520] | 0,044 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 603,542 → 901,291 | 1.460× [1.458, 1.512] | 609,875 → 892,167 | 1.498× [1.463, 1.516] | 15,083 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 1,591 → 2,371 | 1.490× [1.474, 1.496] | 1,574 → 2,381 | 1.502× [1.366, 1.530] | 0,061 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 7,496 → 6,600 | 0.791× [0.605, 1.290] | 6,764 → 6,806 | 0.976× [0.808, 1.188] | 10,903 |
| DELETE singolo · P95 | ms | 11,799 → 11,904 | 1.009× [0.925, 1.092] | 12,166 → 11,811 | 0.981× [0.954, 0.998] | 11,401 |
| DELETE singolo · P99 | ms | 11,930 → 13,033 | 1.052× [0.805, 1.345] | 12,817 → 12,802 | 0.999× [0.997, 1.003] | 11,951 |
| DELETE singolo · minimo dei campioni | ms | 3,757 → 3,697 | 0.988× [0.970, 0.991] | 3,775 → 3,825 | 1.003× [0.998, 1.108] | 3,472 |
| DELETE singolo · massimo dei campioni | ms | 17,916 → 16,079 | 0.932× [0.897, 0.996] | 12,848 → 14,139 | 1.098× [1.009, 1.541] | 12,009 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 7,461 → 6,571 | 0.790× [0.605, 1.290] | 6,737 → 6,774 | 0.977× [0.807, 1.190] | 10,886 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,739 → 11,877 | 1.009× [0.927, 1.092] | 12,106 → 11,752 | 0.981× [0.954, 1.022] | 11,388 |
| DELETE singolo, commit e checkpoint · P99 | ms | 11,897 → 12,974 | 1.050× [0.803, 1.346] | 12,758 → 12,743 | 0.999× [0.997, 1.004] | 11,935 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 3,728 → 3,671 | 0.986× [0.971, 0.992] | 3,748 → 3,798 | 1.002× [0.999, 1.108] | 3,459 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 17,849 → 16,047 | 0.933× [0.899, 0.996] | 12,790 → 12,910 | 1.013× [1.007, 1.543] | 11,994 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | µs | 30,521 → 31,272 | 1.026× [0.988, 1.057] | 31,208 → 31,312 | 1.003× [0.979, 1.036] | 11,459 |
| DELETE singolo, esecuzione · P95 | µs | 61,375 → 61,125 | 1.001× [0.961, 1.019] | 59,583 → 59,667 | 1.006× [0.946, 1.032] | 14,167 |
| DELETE singolo, esecuzione · P99 | µs | 66,542 → 64,958 | 0.971× [0.948, 1.183] | 66,208 → 64,708 | 1.004× [0.849, 1.022] | 15,500 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,167 → 24,083 | 1.078× [1.054, 1.093] | 23 → 23,875 | 1.038× [1.021, 1.055] | 4,750 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,072 → 0,070 | 0.973× [0.873, 1.195] | 1,317 → 1,226 | 0.930× [0.822, 1.063] | 0,018 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 6,120 → 6,431 | 1.043× [0.589, 1.229] | 6,017 → 6,029 | 1.002× [0.945, 1.119] | 10,951 |
| INSERT singolo · P95 | ms | 11,879 → 11,403 | 0.958× [0.891, 1.067] | 11,637 → 11,406 | 0.980× [0.922, 1.083] | 11,830 |
| INSERT singolo · P99 | ms | 12,488 → 12,414 | 0.980× [0.956, 1.068] | 12,246 → 11,748 | 0.959× [0.937, 1.035] | 14,053 |
| INSERT singolo · minimo dei campioni | ms | 3,905 → 3,777 | 0.963× [0.957, 1.022] | 3,809 → 3,823 | 1.005× [0.956, 1.007] | 3,460 |
| INSERT singolo · massimo dei campioni | ms | 13,044 → 13,200 | 1.008× [0.966, 1.024] | 13,395 → 12,539 | 0.936× [0.675, 0.972] | 17,830 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 6,075 → 6,360 | 1.042× [0.586, 1.230] | 5,954 → 5,983 | 1.002× [0.946, 1.123] | 10,933 |
| INSERT singolo, commit e checkpoint · P95 | ms | 11,791 → 11,339 | 0.954× [0.892, 1.070] | 11,554 → 11,355 | 0.983× [0.919, 1.079] | 11,807 |
| INSERT singolo, commit e checkpoint · P99 | ms | 12,407 → 12,380 | 0.981× [0.959, 1.066] | 12,216 → 11,706 | 0.958× [0.941, 1.037] | 14,035 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 3,862 → 3,739 | 0.963× [0.958, 1.021] | 3,764 → 3,774 | 1.003× [0.951, 1.008] | 3,450 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,934 → 13,107 | 1.008× [0.968, 1.026] | 13,343 → 12,503 | 0.937× [0.674, 0.974] | 17,812 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | µs | 48,729 → 49,438 | 1.008× [0.995, 1.145] | 49,376 → 49,376 | 0.964× [0.918, 1.039] | 14,146 |
| INSERT singolo, esecuzione · P95 | µs | 89,625 → 89,583 | 1.000× [0.891, 1.059] | 87,500 → 85,959 | 0.982× [0.788, 1.050] | 18,125 |
| INSERT singolo, esecuzione · P99 | µs | 96,833 → 99,833 | 1.004× [0.949, 1.120] | 97,792 → 98,250 | 0.988× [0.827, 1.059] | 21 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 31,541 → 33,916 | 1.082× [1.037, 1.098] | 29,958 → 33,417 | 1.115× [1.084, 1.178] | 5,959 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 102,709 → 104,292 | 0.968× [0.949, 1.063] | 124,208 → 108 | 0.872× [0.865, 0.990] | 23,917 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 7,747 → 6,831 | 0.853× [0.690, 1.133] | 6,669 → 6,768 | 1.006× [0.930, 1.206] | 11,884 |
| UPDATE singolo · P95 | ms | 11,790 → 12,151 | 1.031× [0.967, 1.068] | 11,910 → 11,926 | 1.013× [1.001, 1.093] | 12,063 |
| UPDATE singolo · P99 | ms | 12,403 → 12,829 | 1.034× [0.980, 1.183] | 12,465 → 12,629 | 1.023× [0.986, 1.027] | 15,892 |
| UPDATE singolo · minimo dei campioni | ms | 3,821 → 3,837 | 1.002× [0.941, 1.004] | 3,799 → 3,894 | 1.015× [0.983, 1.120] | 3,488 |
| UPDATE singolo · massimo dei campioni | ms | 12,822 → 12,857 | 1.023× [0.980, 1.228] | 16,147 → 12,826 | 0.778× [0.695, 1.006] | 15,948 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 7,693 → 6,737 | 0.849× [0.685, 1.124] | 6,610 → 6,691 | 1.005× [0.928, 1.206] | 11,861 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 11,711 → 12,084 | 1.032× [0.964, 1.074] | 11,853 → 11,863 | 1.010× [1.001, 1.086] | 12,045 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 12,350 → 12,695 | 1.028× [0.980, 1.184] | 12,386 → 12,478 | 1.019× [0.986, 1.024] | 15,872 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 3,768 → 3,769 | 1.000× [0.933, 1.003] | 3,742 → 3,825 | 1.014× [0.979, 1.117] | 3,473 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,768 → 12,780 | 1.021× [0.979, 1.228] | 16,083 → 12,707 | 0.777× [0.689, 1.004] | 15,930 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | µs | 63,854 → 76,750 | 1.212× [1.202, 1.237] | 62,146 → 75,396 | 1.216× [1.160, 1.227] | 16,854 |
| UPDATE singolo, esecuzione · P95 | µs | 94,958 → 115,125 | 1.089× [0.972, 1.212] | 106,125 → 110,250 | 1.217× [0.904, 1.324] | 25,208 |
| UPDATE singolo, esecuzione · P99 | µs | 126,500 → 130,542 | 0.948× [0.897, 1.215] | 122,083 → 151,375 | 1.240× [1.034, 1.291] | 28,500 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 44,666 → 55,042 | 1.232× [1.153, 1.273] | 45,667 → 54,792 | 1.250× [1.200, 1.255] | 7,125 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 153,583 → 156,083 | 0.940× [0.532, 1.215] | 184,333 → 164,958 | 0.968× [0.879, 1.031] | 31,125 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,719 → 80,562 | 0.996× [0.994, 1.002] | 80,328 → 80,656 | 1.004× [1.002, 1.004] | 0,020 |
| File principale | MiB | 66,125 → 66,125 | 1.000× [1.000, 1.000] | 66,422 → 66,422 | 1.000× [1.000, 1.000] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,430 → 1,431 | 1.000× [1.000, 1.000] | 1,427 → 1,427 | 1.000× [1.000, 1.000] | 600,800 |
| Potenza media attribuita | W | 0,0632 → 0,0734 | 1.162× [0.975, 1.389] | 0,0665 → 0,0733 | 1.026× [0.955, 1.102] | 0,0068 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 7.981 → 7.997 | 1.002× [0.994, 1.006] | 8.012 → 8.009 | 0.999× [0.998, 1.002] | 8.005 |
| CPU di sistema | ms | 651,076 → 639,822 | 0.974× [0.970, 0.989] | 643,742 → 621,838 | 0.975× [0.925, 1.015] | 315,079 |
| CPU totale | s | 1,427 → 1,424 | 0.998× [0.939, 1.018] | 1,409 → 1,397 | 1.033× [0.992, 1.036] | 0,359 |
| CPU utente | ms | 775,775 → 790,010 | 1.018× [0.914, 1.041] | 770,996 → 775,346 | 1.053× [1.006, 1.140] | 44,145 |
| Occupazione CPU del processo | % | 26,14 → 26,72 | 1.044× [0.896, 1.166] | 26,83 → 26,57 | 0.999× [0.961, 1.015] | 6,09 |
| RSS corrente a fine telemetria | MiB | 9,859 → 10,078 | 1.022× [1.014, 1.024] | 10,062 → 10,359 | 1.030× [1.025, 1.038] | 7,125 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 94,590 → 94,602 | 1.000× [1.000, 1.000] | 94,754 → 94,770 | 1.000× [1.000, 1.000] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 17,328 → 18,129 | 1.046× [0.881, 1.242] | 17,865 → 17,781 | 0.965× [0.930, 1.023] | 1,971 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 355,501 → 393,567 | 1.111× [1.107, 1.119] | 357,604 → 385,414 | 1.063× [1.027, 1.078] | 40,041 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 123 → 133 | 1.081× [1.031, 1.098] | 123 → 137 | 1.114× [1.105, 1.186] | 34 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,859 → 10,078 | 1.022× [1.014, 1.024] | 10,062 → 10,359 | 1.030× [1.025, 1.038] | 7,125 |
| Intervallo wall della telemetria | s | 5,459 → 5,218 | 0.956× [0.805, 1.135] | 5,304 → 5,330 | 1.036× [0.978, 1.075] | 5,952 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 99,51 → 90,77 | 0.919× [0.873, 1.058] | 90,18 → 93,70 | 1.035× [1.011, 1.071] | 88,33 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.282,32 → 1.278,30 | 1.017× [0.960, 1.025] | 1.323,51 → 1.287,86 | 0.963× [0.943, 0.978] | 47.742,38 |
| DELETE batch · frequenza di servizio | op/s | 92,21 → 84,54 | 0.921× [0.882, 1.054] | 84,30 → 87,34 | 1.029× [1.008, 1.065] | 88,16 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 115,31 → 105,52 | 0.940× [0.906, 1.029] | 100,12 → 105,96 | 1.058× [1.007, 1.222] | 89,27 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.729,95 → 3.664,32 | 1.008× [0.936, 1.030] | 3.617,67 → 3.717,99 | 1.028× [0.937, 1.037] | 16.777,34 |
| INSERT batch · frequenza di servizio | op/s | 111,69 → 102,64 | 0.940× [0.909, 1.029] | 97,35 → 102,65 | 1.054× [1.008, 1.216] | 88,76 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 92,93 → 89,24 | 0.960× [0.844, 1.014] | 81,54 → 88,83 | 1.056× [1.042, 1.298] | 89,23 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.147,25 → 842,45 | 0.717× [0.688, 0.794] | 1.126,15 → 741,95 | 0.659× [0.656, 0.715] | 27.934,52 |
| UPDATE batch · frequenza di servizio | op/s | 85,54 → 80,80 | 0.945× [0.833, 0.980] | 75,86 → 79,33 | 1.013× [1.001, 1.235] | 88,93 |
| Consolidamento | ms | 0 → 0 | — | 18,062 → 19,104 | 1.061× [0.998, 1.103] | 0 |
| Commit in preparazione | ms | 17,739 → 17,360 | 0.979× [0.970, 1.147] | 16,261 → 17,652 | 1.075× [0.999, 1.086] | 8,338 |
| Caricamento in preparazione | ms | 3,654 → 4,017 | 1.093× [1.074, 1.317] | 3,829 → 4,181 | 1.021× [0.995, 1.216] | 4,799 |
| Preparazione | ms | 43,918 → 41,550 | 0.986× [0.720, 1.024] | 60,918 → 63,564 | 1.012× [0.912, 1.096] | 23,278 |
| Apertura e schema in preparazione | ms | 22,525 → 20,295 | 0.808× [0.560, 1.052] | 21,694 → 23,196 | 1.031× [0.729, 1.085] | 10,163 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 106,82 → 106,36 | 0.974× [0.964, 1.005] | 98,06 → 99,00 | 1.010× [0.967, 1.154] | 87,57 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 26.595,78 → 27.734,52 | 1.049× [1.021, 1.248] | 3.355,33 → 2.826,79 | 0.868× [0.842, 0.912] | 82.361,81 |
| DELETE singolo · frequenza di servizio | op/s | 106,38 → 106,02 | 0.975× [0.965, 1.005] | 95,27 → 95,81 | 1.004× [0.964, 1.144] | 87,45 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 109,24 → 109,66 | 1.004× [0.910, 1.122] | 103,63 → 112,48 | 1.103× [1.080, 1.171] | 86,02 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 20.007,46 → 20.153,71 | 0.990× [0.939, 1.214] | 21.226,69 → 18.803,64 | 0.886× [0.728, 0.983] | 72.007,72 |
| INSERT singolo · frequenza di servizio | op/s | 108,64 → 109,05 | 1.004× [0.912, 1.121] | 103,17 → 111,81 | 1.102× [1.079, 1.168] | 85,91 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 116,11 → 101,79 | 0.925× [0.839, 1.035] | 99,90 → 109,07 | 1.104× [1.039, 1.139] | 86,49 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 15.019,24 → 12.451,37 | 0.827× [0.819, 0.882] | 15.515,40 → 10.919,50 | 0.808× [0.694, 0.821] | 46.278,09 |
| UPDATE singolo · frequenza di servizio | op/s | 115,19 → 101,01 | 0.925× [0.839, 1.033] | 99,26 → 107,98 | 1.102× [1.037, 1.134] | 86,31 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 9,888 → 11,251 | 1.138× [0.964, 1.165] | 11,092 → 10,486 | 0.922× [0.825, 0.959] | 11,960 |
| DELETE batch · P95 | ms | 14,330 → 15,123 | 1.055× [1.024, 1.115] | 15,031 → 15,059 | 1.006× [1.002, 1.039] | 12,459 |
| DELETE batch · minimo dei campioni | ms | 8,946 → 9,028 | 1.010× [0.999, 1.018] | 9,052 → 8,983 | 0.992× [0.938, 1.031] | 6,925 |
| DELETE batch · massimo dei campioni | ms | 14,965 → 16,958 | 1.133× [1.082, 1.350] | 15,115 → 17,503 | 1.105× [1.040, 1.419] | 12,545 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 8,958 → 10,502 | 1.147× [0.978, 1.178] | 10,416 → 9,667 | 0.893× [0.823, 0.929] | 11,936 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,735 → 14,298 | 1.041× [1.032, 1.052] | 14,208 → 14,219 | 1.017× [1.001, 1.024] | 12,435 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 8,325 → 8,315 | 0.998× [0.995, 1.021] | 8,378 → 8,354 | 0.997× [0.940, 1.016] | 6,912 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 14,148 → 15,472 | 1.093× [1.037, 1.370] | 14,290 → 15,946 | 1.111× [0.997, 1.445] | 12,517 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | µs | 742,938 → 719,896 | 1.008× [0.961, 1.014] | 746,042 → 716,520 | 1.003× [0.925, 1.047] | 21,562 |
| DELETE batch, esecuzione · P95 | ms | 1,123 → 1,087 | 0.845× [0.816, 1.404] | 0,985 → 1,120 | 1.137× [1.089, 1.288] | 0,026 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 595,125 → 594,375 | 0.999× [0.987, 1.009] | 584,833 → 596,167 | 1.011× [1.007, 1.044] | 10,583 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,498 → 1,486 | 0.987× [0.890, 1.022] | 1,484 → 1,466 | 0.988× [0.879, 1.044] | 0,027 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 7,793 → 9,354 | 1.203× [0.993, 1.235] | 10,946 → 7,876 | 0.720× [0.621, 1.038] | 11,908 |
| INSERT batch · P95 | ms | 12,902 → 12,966 | 1.002× [0.856, 1.051] | 13,042 → 13,011 | 1.003× [0.940, 1.010] | 12,764 |
| INSERT batch · minimo dei campioni | ms | 7,285 → 7,255 | 1.001× [0.973, 1.012] | 7,238 → 7,273 | 0.985× [0.981, 1.005] | 6,826 |
| INSERT batch · massimo dei campioni | ms | 13,138 → 13,146 | 1.005× [0.922, 1.108] | 13,260 → 13,061 | 0.985× [0.902, 1.774] | 14,275 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 7,504 → 9,075 | 1.211× [1.000, 1.249] | 10,657 → 7,445 | 0.699× [0.609, 1.048] | 11,843 |
| INSERT batch, commit e checkpoint · P95 | ms | 12,646 → 12,710 | 1.004× [0.856, 1.049] | 12,776 → 12,714 | 0.996× [0.940, 1.009] | 12,683 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 7,034 → 6,972 | 0.996× [0.971, 1.012] | 6,976 → 7,031 | 0.986× [0.985, 1.008] | 6,790 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,839 → 12,887 | 1.006× [0.917, 1.089] | 13,033 → 12,844 | 0.986× [0.924, 1.781] | 14,211 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | µs | 266,334 → 277,187 | 1.041× [0.907, 1.105] | 251,896 → 269,126 | 1.009× [0.994, 1.068] | 62,333 |
| INSERT batch, esecuzione · P95 | µs | 309,791 → 317,875 | 1.026× [0.835, 1.156] | 324,833 → 312,958 | 1.039× [0.739, 1.716] | 69,125 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 215,375 → 218,042 | 1.017× [0.970, 1.026] | 205,208 → 217,459 | 1.082× [0.982, 1.091] | 27,041 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 327 → 335,459 | 1.026× [0.545, 1.898] | 566,584 → 413,500 | 0.745× [0.576, 0.988] | 78,209 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 10,177 → 12,751 | 1.253× [1.010, 1.313] | 13,783 → 11,143 | 0.808× [0.713, 0.952] | 11,931 |
| UPDATE batch · P95 | ms | 15,364 → 15,647 | 1.018× [0.963, 1.340] | 16,992 → 17,061 | 1.004× [0.912, 1.110] | 12,425 |
| UPDATE batch · minimo dei campioni | ms | 8,941 → 9,503 | 1.059× [1.050, 1.072] | 9,078 → 9,447 | 0.999× [0.970, 1.043] | 6,982 |
| UPDATE batch · massimo dei campioni | ms | 16,444 → 16,388 | 0.952× [0.886, 2.021] | 18,525 → 17,172 | 0.927× [0.603, 1.005] | 12,519 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 9,390 → 11,823 | 1.259× [0.944, 1.340] | 13,161 → 9,960 | 0.757× [0.659, 0.910] | 11,894 |
| UPDATE batch, commit e checkpoint · P95 | ms | 14,444 → 14,063 | 0.974× [0.932, 1.276] | 15,445 → 14,867 | 0.963× [0.910, 1.039] | 12,389 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 8,259 → 8,487 | 1.025× [1.015, 1.028] | 8,392 → 8,439 | 0.972× [0.941, 1.008] | 6,923 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 14,892 → 14,328 | 0.958× [0.802, 2.142] | 17,683 → 15,219 | 0.876× [0.550, 0.957] | 12,484 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 0,787 → 1,162 | 1.478× [1.399, 1.479] | 0,783 → 1,155 | 1.503× [1.475, 1.518] | 0,034 |
| UPDATE batch, esecuzione · P95 | ms | 1,554 → 1,666 | 1.064× [1.037, 1.121] | 1,545 → 2,305 | 1.478× [1.316, 1.561] | 0,042 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 597,917 → 905,917 | 1.515× [1.484, 1.571] | 617,584 → 926,167 | 1.494× [1.487, 1.630] | 20,875 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 1,558 → 2,324 | 1.492× [1.394, 1.504] | 1,561 → 2,309 | 1.478× [1.472, 1.499] | 0,066 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 8,979 → 9,057 | 1.009× [0.980, 1.033] | 10,894 → 8,701 | 0.799× [0.698, 1.018] | 11,928 |
| DELETE singolo · P95 | ms | 12,822 → 12,979 | 1.010× [1.006, 1.050] | 13,992 → 12,925 | 0.993× [0.924, 1.158] | 12,558 |
| DELETE singolo · minimo dei campioni | ms | 7,092 → 7,065 | 0.996× [0.994, 1.004] | 6,987 → 6,926 | 0.962× [0.954, 1.021] | 6,933 |
| DELETE singolo · massimo dei campioni | ms | 12,874 → 13,942 | 1.085× [1.017, 1.354] | 21,238 → 24,143 | 1.095× [1.052, 1.137] | 12,993 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 8,946 → 9,022 | 1.009× [0.981, 1.033] | 10,850 → 8,670 | 0.799× [0.695, 1.018] | 11,912 |
| DELETE singolo, commit e checkpoint · P95 | ms | 12,761 → 12,950 | 1.013× [1.008, 1.052] | 13,960 → 12,865 | 0.991× [0.922, 1.157] | 12,543 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 7,065 → 7,034 | 0.995× [0.994, 1.004] | 6,961 → 6,900 | 0.963× [0.954, 1.020] | 6,924 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 12,817 → 13,912 | 1.088× [1.017, 1.357] | 16,118 → 17,619 | 1.070× [1.039, 1.114] | 12,980 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | µs | 33,624 → 30,958 | 0.969× [0.912, 0.986] | 31,792 → 31,438 | 1.036× [0.986, 1.080] | 12,042 |
| DELETE singolo, esecuzione · P95 | µs | 58,250 → 58,541 | 0.968× [0.625, 1.041] | 60,459 → 64,208 | 1.086× [0.783, 1.090] | 16,750 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 25,208 → 23,709 | 0.941× [0.932, 1.030] | 22,416 → 25,208 | 1.040× [1.031, 1.125] | 6,250 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,059 → 0,059 | 0.973× [0.720, 1.262] | 5,269 → 6,356 | 1.175× [1.086, 1.206] | 0,022 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 7,726 → 8,088 | 0.968× [0.933, 1.163] | 8,833 → 8,236 | 0.863× [0.859, 0.932] | 11,966 |
| INSERT singolo · P95 | ms | 12,099 → 12,216 | 0.997× [0.976, 1.096] | 12,929 → 12,262 | 0.914× [0.847, 0.998] | 12,168 |
| INSERT singolo · minimo dei campioni | ms | 7,120 → 7,090 | 0.996× [0.987, 0.998] | 7,129 → 6,940 | 0.974× [0.957, 0.983] | 6,875 |
| INSERT singolo · massimo dei campioni | ms | 12,533 → 12,301 | 0.982× [0.559, 1.062] | 13,374 → 12,802 | 0.912× [0.683, 1.011] | 22,766 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 7,677 → 8,025 | 0.967× [0.931, 1.166] | 8,787 → 8,189 | 0.861× [0.858, 0.932] | 11,947 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,038 → 12,176 | 0.999× [0.977, 1.100] | 12,889 → 12,232 | 0.910× [0.847, 0.998] | 12,152 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 7,076 → 7,048 | 0.996× [0.986, 0.998] | 7,082 → 6,902 | 0.975× [0.958, 0.983] | 6,866 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,483 → 12,255 | 0.982× [0.558, 1.061] | 13,344 → 12,753 | 0.911× [0.685, 1.011] | 22,747 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | µs | 45,938 → 46,292 | 1.008× [0.881, 1.089] | 44,730 → 46,042 | 1.029× [0.949, 1.105] | 14,146 |
| INSERT singolo, esecuzione · P95 | µs | 80,875 → 70,166 | 0.894× [0.665, 1.349] | 82,500 → 88,667 | 1.219× [0.980, 1.465] | 17,334 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 34,542 → 35,500 | 0.992× [0.977, 1.028] | 32,375 → 30,041 | 1.029× [0.918, 1.063] | 7,458 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 82 → 74,708 | 0.911× [0.700, 1.353] | 85,958 → 102,333 | 1.191× [0.850, 2.786] | 20,208 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 7,473 → 7,538 | 1.033× [0.989, 1.316] | 9,645 → 8,617 | 0.901× [0.806, 0.972] | 11,932 |
| UPDATE singolo · P95 | ms | 12,581 → 12,871 | 1.027× [1.023, 1.071] | 12,788 → 12,684 | 0.998× [0.978, 1.000] | 12,767 |
| UPDATE singolo · minimo dei campioni | ms | 7,064 → 7,100 | 1.001× [0.984, 1.008] | 7,086 → 7,102 | 1.007× [0.946, 1.007] | 6,817 |
| UPDATE singolo · massimo dei campioni | ms | 16,392 → 12,960 | 1.009× [0.548, 1.448] | 13,173 → 13,222 | 1.017× [0.671, 1.018] | 16,041 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 7,403 → 7,465 | 1.033× [0.987, 1.319] | 9,582 → 8,519 | 0.898× [0.802, 0.967] | 11,902 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,466 → 12,755 | 1.027× [1.023, 1.074] | 12,742 → 12,529 | 0.992× [0.968, 0.996] | 12,753 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 7,003 → 7,029 | 0.999× [0.983, 1.005] | 7,027 → 7,029 | 1.005× [0.946, 1.005] | 6,802 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 16,300 → 12,873 | 1.010× [0.546, 1.452] | 13,081 → 13,157 | 1.019× [0.668, 1.022] | 16,016 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | µs | 63,521 → 78,604 | 1.238× [1.168, 1.251] | 61,146 → 80,770 | 1.284× [1.260, 1.321] | 19,604 |
| UPDATE singolo, esecuzione · P95 | µs | 75,542 → 101,791 | 1.305× [0.977, 1.378] | 91,125 → 149,083 | 1.276× [1.016, 1.661] | 45,042 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 49,458 → 59,125 | 1.180× [1.116, 1.323] | 45,875 → 55,750 | 1.240× [1.203, 1.267] | 10,167 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 120,416 → 117,041 | 1.005× [0.972, 1.173] | 141,084 → 154,625 | 1.061× [0.879, 1.351] | 49,084 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 14,422 → 14,875 | 1.031× [0.963, 1.047] | 15,938 → 16,359 | 1.026× [1.000, 1.035] | 0,133 |
| File principale | MiB | 14,141 → 14,141 | 1.000× [1.000, 1.000] | 15,859 → 15,859 | 1.000× [1.000, 1.000] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,345 → 1,345 | 1.000× [1.000, 1.000] | 1,332 → 1,332 | 1.000× [1.000, 1.000] | 26,088 |
| Potenza media attribuita | W | 0,0883 → 0,1081 | 1.219× [1.008, 1.256] | 0,1120 → 0,1044 | 0.933× [0.871, 1.183] | 0,0055 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.598 → 1.606 | 1.004× [0.999, 1.021] | 1.611 → 1.600 | 1.001× [0.987, 1.002] | 1.554 |
| CPU di sistema | ms | 104,666 → 104,444 | 1.017× [0.953, 1.025] | 100,722 → 104,850 | 1.092× [1.034, 1.116] | 67,735 |
| CPU totale | ms | 362,898 → 345,642 | 0.952× [0.937, 1.013] | 354,992 → 374,574 | 1.055× [1.049, 1.107] | 82,026 |
| CPU utente | ms | 260,196 → 241,198 | 0.931× [0.927, 1.009] | 254,270 → 270,412 | 1.063× [1.033, 1.103] | 13,722 |
| Occupazione CPU del processo | % | 26,75 → 24,09 | 0.900× [0.880, 1.046] | 24,09 → 27,07 | 1.131× [1.073, 1.191] | 5,90 |
| RSS corrente a fine telemetria | MiB | 11,891 → 12 | 0.995× [0.995, 1.024] | 12,406 → 12,438 | 1.010× [0.991, 1.031] | 8,688 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 19,020 → 19,023 | 1.000× [1.000, 1.000] | 21,117 → 21,125 | 1.000× [1.000, 1.000] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 13,985 → 13,258 | 0.946× [0.939, 1.033] | 14,286 → 14,612 | 1.023× [1.017, 1.135] | 2,500 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 120,621 → 155,688 | 1.298× [0.976, 1.328] | 164,537 → 150,982 | 0.918× [0.852, 1.042] | 7,600 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 170 → 175 | 0.962× [0.929, 1.100] | 183 → 185 | 1.049× [0.926, 1.108] | 125 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,891 → 12 | 0.995× [0.995, 1.024] | 12,406 → 12,438 | 1.010× [0.991, 1.031] | 8,688 |
| Intervallo wall della telemetria | s | 1,360 → 1,435 | 1.058× [0.968, 1.065] | 1,478 → 1,446 | 0.978× [0.881, 0.984] | 1,386 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 70,64 → 75,10 | 1.066× [0.919, 1.159] | 75,41 → 73,92 | 0.980× [0.612, 0.985] | 83,11 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.617,72 → 1.619,94 | 0.998× [0.996, 1.022] | 1.628,22 → 1.616,02 | 0.993× [0.975, 0.995] | 105.726,87 |
| DELETE batch · frequenza di servizio | op/s | 67,68 → 71,78 | 1.063× [0.922, 1.153] | 72,07 → 70,64 | 0.980× [0.623, 0.986] | 83,03 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 79,09 → 78,92 | 1.002× [0.998, 1.055] | 79,52 → 81,13 | 1.033× [1.003, 1.034] | 83,84 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 4.429,40 → 4.463,18 | 1.013× [0.980, 1.042] | 4.467,61 → 4.370,79 | 0.978× [0.971, 1.015] | 32.549,61 |
| INSERT batch · frequenza di servizio | op/s | 77,70 → 77,56 | 1.001× [0.998, 1.055] | 78,12 → 79,67 | 1.031× [1.002, 1.033] | 83,61 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 71,72 → 71,74 | 1.000× [0.846, 1.037] | 72,05 → 72,39 | 1.004× [0.993, 1.005] | 81,24 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.578,12 → 1.067,82 | 0.678× [0.666, 0.678] | 1.583,78 → 1.060,82 | 0.670× [0.657, 0.681] | 26.499,89 |
| UPDATE batch · frequenza di servizio | op/s | 68,63 → 67,20 | 0.979× [0.838, 1.013] | 68,87 → 67,77 | 0.981× [0.973, 0.984] | 80,99 |
| Consolidamento | ms | 0 → 0 | — | 83,286 → 87,130 | 0.997× [0.991, 1.110] | 0 |
| Commit in preparazione | ms | 63,229 → 65,798 | 1.041× [0.867, 1.133] | 66,739 → 64,732 | 0.970× [0.964, 1.109] | 15,200 |
| Caricamento in preparazione | ms | 20,818 → 21,212 | 1.023× [1.014, 1.040] | 21,285 → 21,217 | 1.003× [0.974, 1.012] | 48,701 |
| Preparazione | ms | 107,932 → 110,335 | 1.022× [0.929, 1.086] | 193,117 → 195,546 | 0.990× [0.978, 1.104] | 73,658 |
| Apertura e schema in preparazione | ms | 21,707 → 22,119 | 0.999× [0.973, 1.045] | 21,798 → 22,026 | 1.010× [0.976, 1.162] | 9,852 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 83,76 → 77,29 | 0.921× [0.860, 1.007] | 34,26 → 33,21 | 0.966× [0.957, 0.997] | 83,53 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 38.626,94 → 38.751,18 | 1.030× [0.955, 1.076] | 69,20 → 66,89 | 0.976× [0.926, 1.002] | 109.090,91 |
| DELETE singolo · frequenza di servizio | op/s | 83,57 → 77,14 | 0.921× [0.860, 1.007] | 22,92 → 22,19 | 0.963× [0.952, 0.998] | 83,46 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 78,85 → 80,87 | 1.036× [0.956, 1.057] | 80,90 → 76,58 | 0.957× [0.814, 0.995] | 83,42 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 27.303,75 → 25.917,93 | 0.915× [0.909, 1.071] | 24.015,95 → 26.162,94 | 1.109× [1.089, 1.197] | 167.448,09 |
| INSERT singolo · frequenza di servizio | op/s | 78,62 → 80,61 | 1.036× [0.956, 1.056] | 80,59 → 76,36 | 0.957× [0.814, 0.996] | 83,37 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 61,96 → 60,94 | 0.980× [0.965, 1.136] | 60,33 → 60,12 | 1.040× [0.914, 1.066] | 81,71 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 12.303,45 → 11.192,32 | 0.910× [0.797, 1.168] | 10.350,79 → 10.046,04 | 0.916× [0.902, 1.068] | 91.717,88 |
| UPDATE singolo · frequenza di servizio | op/s | 61,64 → 60,61 | 0.979× [0.965, 1.136] | 59,98 → 59,77 | 1.040× [0.914, 1.065] | 81,63 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 14,737 → 13,919 | 0.945× [0.874, 1.053] | 13,912 → 14,046 | 1.010× [1.005, 1.433] | 12,073 |
| DELETE batch · minimo dei campioni | ms | 13,876 → 13,823 | 0.996× [0.889, 1.076] | 13,795 → 13,854 | 1.003× [0.997, 1.260] | 11,853 |
| DELETE batch · massimo dei campioni | ms | 15,713 → 14,095 | 0.887× [0.842, 1.124] | 13,942 → 14,687 | 1.053× [1.037, 2.087] | 12,100 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 14,110 → 13,294 | 0.942× [0.869, 1.054] | 13,299 → 13,435 | 1.010× [1.005, 1.453] | 12,064 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 13,270 → 13,204 | 0.995× [0.885, 1.081] | 13,176 → 13,235 | 1.001× [0.997, 1.274] | 11,845 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 15,091 → 13,478 | 0.883× [0.837, 1.129] | 13,330 → 14,057 | 1.055× [1.038, 2.135] | 12,085 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | µs | 621,750 → 617,500 | 0.995× [0.978, 1.011] | 612,583 → 618,875 | 1.010× [1.006, 1.029] | 8,917 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 606,334 → 615,292 | 1.012× [1.005, 1.015] | 610,375 → 614,084 | 1.006× [0.996, 1.016] | 7,875 |
| DELETE batch, esecuzione · massimo dei campioni | µs | 628,334 → 620,541 | 0.988× [0.954, 0.998] | 618,875 → 625,917 | 1.011× [0.997, 1.041] | 11,541 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 12,885 → 12,818 | 0.995× [0.936, 0.999] | 12,888 → 12,655 | 0.978× [0.926, 0.991] | 11,992 |
| INSERT batch · minimo dei campioni | ms | 12,795 → 12,740 | 1.002× [0.984, 1.002] | 12,587 → 12,039 | 0.990× [0.935, 1.008] | 11,890 |
| INSERT batch · massimo dei campioni | ms | 12,927 → 13,018 | 0.996× [0.926, 1.009] | 12,926 → 12,859 | 0.995× [0.988, 0.996] | 11,997 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 12,667 → 12,596 | 0.994× [0.934, 0.998] | 12,668 → 12,431 | 0.976× [0.926, 0.991] | 11,955 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 12,564 → 12,504 | 1.002× [0.983, 1.002] | 12,366 → 11,816 | 0.990× [0.933, 1.007] | 11,861 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,698 → 12,803 | 0.995× [0.927, 1.010] | 12,694 → 12,629 | 0.995× [0.988, 0.995] | 11,968 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | µs | 227,584 → 221,375 | 0.973× [0.967, 1.041] | 220,583 → 227,916 | 1.029× [0.995, 1.040] | 28,375 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 218,625 → 218,209 | 0.990× [0.983, 1.008] | 219,833 → 222,666 | 1.013× [1.008, 1.037] | 24,250 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 233,666 → 235,916 | 0.987× [0.928, 1.029] | 231,084 → 233,917 | 1.021× [0.952, 1.025] | 37,875 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 14,629 → 14,889 | 1.024× [0.995, 1.048] | 14,117 → 14,603 | 1.041× [1.028, 1.041] | 12,029 |
| UPDATE batch · minimo dei campioni | ms | 14,096 → 14,641 | 1.028× [0.929, 1.040] | 14,008 → 14,499 | 1.026× [1.023, 1.037] | 11,931 |
| UPDATE batch · massimo dei campioni | ms | 15,252 → 15,016 | 1.012× [0.984, 1.423] | 14,920 → 15,166 | 1.005× [0.975, 1.021] | 13,891 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 13,995 → 13,950 | 1.003× [0.976, 1.029] | 13,496 → 13,645 | 1.019× [1.007, 1.020] | 11,988 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 13,467 → 13,689 | 1.005× [0.902, 1.019] | 13,385 → 13,566 | 1.005× [0.998, 1.016] | 11,914 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 14,623 → 14,086 | 0.991× [0.963, 1.420] | 14,262 → 14,233 | 0.978× [0.956, 1.003] | 13,825 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | µs | 628 → 939,375 | 1.495× [1.490, 1.509] | 623,208 → 929,958 | 1.487× [1.482, 1.500] | 38,209 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 624,625 → 928,333 | 1.485× [1.482, 1.494] | 620,750 → 924,250 | 1.494× [1.482, 1.496] | 12,625 |
| UPDATE batch, esecuzione · massimo dei campioni | µs | 648,208 → 945,417 | 1.452× [1.450, 1.502] | 656,791 → 973,792 | 1.483× [1.430, 1.597] | 61,208 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 11,963 → 12,819 | 1.067× [0.993, 1.085] | 11,974 → 12,853 | 1.073× [1.008, 1.157] | 11,955 |
| DELETE singolo · minimo dei campioni | ms | 11,924 → 11,892 | 0.995× [0.994, 1.086] | 11,895 → 11,919 | 0.996× [0.914, 1.006] | 11,954 |
| DELETE singolo · massimo dei campioni | ms | 12,014 → 12,992 | 1.086× [0.990, 1.407] | 106,934 → 111,115 | 1.039× [1.000, 1.054] | 12,035 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 11,939 → 12,789 | 1.067× [0.992, 1.085] | 11,952 → 12,821 | 1.073× [1.007, 1.157] | 11,950 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 11,895 → 11,869 | 0.995× [0.994, 1.087] | 11,872 → 11,895 | 0.996× [0.914, 1.006] | 11,935 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 11,983 → 12,965 | 1.086× [0.990, 1.408] | 63,673 → 66,411 | 1.035× [1.002, 1.049] | 12,029 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | µs | 23,875 → 26,459 | 1.076× [1.007, 1.108] | 23,750 → 32,250 | 1.392× [0.958, 1.539] | 5,250 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,250 → 22,084 | 0.993× [0.945, 1.024] | 22,750 → 23,792 | 1.066× [0.991, 1.077] | 4,208 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,031 → 0,028 | 0.902× [0.832, 1.014] | 43,302 → 44,787 | 1.024× [0.998, 1.080] | 0,018 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 12,784 → 12,378 | 0.968× [0.931, 1.044] | 12,250 → 12,872 | 1.016× [1.002, 1.071] | 11,977 |
| INSERT singolo · minimo dei campioni | ms | 11,972 → 11,966 | 1.055× [0.941, 1.058] | 11,986 → 12,829 | 1.071× [1.009, 1.076] | 11,957 |
| INSERT singolo · massimo dei campioni | ms | 13,853 → 12,910 | 0.932× [0.924, 1.036] | 12,861 → 13,456 | 1.043× [1.003, 1.534] | 12,049 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 12,749 → 12,332 | 0.967× [0.932, 1.045] | 12,180 → 12,840 | 1.017× [1.004, 1.072] | 11,970 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 11,942 → 11,935 | 1.057× [0.941, 1.057] | 11,951 → 12,798 | 1.071× [1.009, 1.077] | 11,952 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 13,814 → 12,872 | 0.932× [0.923, 1.035] | 12,822 → 13,411 | 1.043× [1.003, 1.537] | 12,043 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | µs | 34,833 → 38,625 | 1.109× [0.873, 1.136] | 38 → 38,583 | 1.015× [0.874, 1.133] | 6,125 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 31 → 31,125 | 1.004× [0.965, 1.186] | 34,542 → 31,375 | 0.913× [0.830, 0.951] | 4,875 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 42,916 → 45,542 | 0.999× [0.935, 1.207] | 55,250 → 44,375 | 0.784× [0.681, 0.985] | 6,916 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 12,945 → 12,946 | 1.002× [0.719, 1.022] | 12,580 → 12,567 | 1.000× [0.969, 1.120] | 12,004 |
| UPDATE singolo · minimo dei campioni | ms | 12,270 → 12,642 | 1.030× [0.767, 1.059] | 12,169 → 12,480 | 0.970× [0.914, 1.042] | 11,952 |
| UPDATE singolo · massimo dei campioni | ms | 23,355 → 24,578 | 1.047× [1.012, 1.079] | 25,616 → 25,146 | 0.953× [0.922, 1.107] | 12,770 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 12,894 → 12,889 | 1.002× [0.719, 1.022] | 12,531 → 12,500 | 0.999× [0.967, 1.120] | 11,993 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 12,225 → 12,578 | 1.029× [0.765, 1.058] | 12,123 → 12,424 | 0.969× [0.912, 1.041] | 11,942 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 23,243 → 24,454 | 1.047× [1.010, 1.081] | 25,419 → 24,979 | 0.955× [0.922, 1.108] | 12,751 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | µs | 52,542 → 63,333 | 1.205× [0.769, 1.291] | 49,250 → 63,958 | 1.299× [1.189, 1.320] | 8,959 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 46,625 → 56,125 | 1.231× [1.094, 1.274] | 45,875 → 56,250 | 1.226× [1.185, 1.291] | 8,875 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 149,917 → 147,541 | 0.984× [0.788, 1.350] | 195,250 → 184,500 | 1.019× [0.788, 1.031] | 14,875 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 9,766 → 9,766 | 1.000× [1.000, 1.000] | 25,828 → 25,828 | 1.000× [1.000, 1.000] | 1,195 |
| File principale | MiB | 9,766 → 9,766 | 1.000× [1.000, 1.000] | 25,828 → 25,828 | 1.000× [1.000, 1.000] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,314 → 0,317 | 1.010× [1.010, 1.010] | 1,181 → 1,183 | 1.001× [1.001, 1.001] | 0,399 |
| Potenza media attribuita | W | 0,6165 → 0,6348 | 1.015× [0.949, 1.063] | 0,7067 → 0,6962 | 0.989× [0.947, 1.011] | 0,0373 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 245 → 235 | 0.976× [0.936, 0.992] | 288 → 293 | 1.003× [1.000, 1.063] | 226 |
| CPU di sistema | ms | 19,725 → 20,885 | 0.991× [0.991, 1.092] | 36,477 → 36,925 | 1.011× [1.008, 1.149] | 7,046 |
| CPU totale | ms | 175,327 → 177,750 | 1.005× [1.004, 1.025] | 251,568 → 255,956 | 1.017× [0.998, 1.029] | 26,645 |
| CPU utente | ms | 155,794 → 156,865 | 1.007× [1.006, 1.017] | 217,039 → 219,198 | 1.011× [0.996, 1.019] | 19,599 |
| Occupazione CPU del processo | % | 42,84 → 43,65 | 1.004× [0.964, 1.046] | 50,71 → 50,03 | 0.986× [0.945, 1.023] | 11,79 |
| RSS corrente a fine telemetria | MiB | 25,672 → 25,812 | 1.005× [1.004, 1.009] | 25,938 → 26,188 | 1.010× [1.007, 1.010] | 23,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,066 → 3,098 | 1.010× [1.010, 1.010] | 30,516 → 30,551 | 1.001× [1.001, 1.001] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 7,524 → 7,607 | 1.009× [0.950, 1.053] | 61,630 → 59,775 | 0.989× [0.930, 0.995] | 1,980 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 251,264 → 253,655 | 1.016× [1.010, 1.020] | 350,429 → 355,824 | 1.017× [1.001, 1.020] | 8,985 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 791 → 805 | 1.016× [1.015, 1.023] | 794 → 812 | 1.021× [1.015, 1.025] | 991 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,672 → 25,812 | 1.005× [1.004, 1.009] | 25,938 → 26,188 | 1.010× [1.007, 1.010] | 23,625 |
| Intervallo wall della telemetria | ms | 407,567 → 407,212 | 1.001× [0.960, 1.064] | 495,144 → 511,093 | 1.012× [1.006, 1.077] | 240,720 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,812 |
| Preparazione e interruzione del processo figlio | ms | 43,452 → 42,955 | 0.986× [0.977, 0.989] | 57,662 → 59,376 | 1.030× [1.000, 6.258] | 29,182 |
| Riapertura | µs | 276 → 270,666 | 0.978× [0.855, 0.992] | 277,833 → 277,167 | 0.998× [0.967, 3.774] | 577,083 |
| Preparazione | ms | 43,452 → 42,955 | 0.986× [0.977, 0.989] | 57,662 → 59,376 | 1.030× [1.000, 6.258] | 29,182 |
| Verifica dei risultati | µs | 307,292 → 268,917 | 0.875× [0.794, 1.015] | 341,875 → 341,250 | 1.002× [0.995, 1.997] | 189,083 |
| Durata totale del recupero nel processo padre | ms | 0,593 → 0,559 | 0.882× [0.869, 0.996] | 0,636 → 0,637 | 0.997× [0.985, 2.815] | 9,838 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 6,891 → 6,859 | 0.995× [0.993, 1.000] | 7,109 → 7,078 | 0.996× [0.996, 0.998] | 6,688 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,1029 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 357 → 310 | 0.868× [0.818, 1.003] | 342 → 337 | 0.985× [0.962, 3.997] | 776 |
| CPU totale | ms | 0,601 → 0,567 | 0.882× [0.871, 0.996] | 0,644 → 0,643 | 0.995× [0.987, 2.866] | 1,105 |
| CPU utente | µs | 256 → 253 | 0.975× [0.874, 0.988] | 302 → 306 | 1.017× [1.007, 1.586] | 329 |
| Occupazione CPU del processo | % | 101,42 → 101,46 | 1.000× [1.000, 1.002] | 101,20 → 101,39 | 1.003× [0.998, 1.018] | 12,07 |
| RSS corrente a fine telemetria | MiB | 6,891 → 6,859 | 0.995× [0.993, 1.000] | 7,109 → 7,078 | 0.996× [0.996, 0.998] | 6,672 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,588 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 6,353 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 0 → 0 | — | 0 → 0 | — | 987,777 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 95 → 94 | 0.989× [0.989, 1.000] | 108 → 107 | 0.991× [0.982, 1.000] | 85 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,891 → 6,859 | 0.995× [0.993, 1.000] | 7,109 → 7,078 | 0.996× [0.996, 0.998] | 6,688 |
| Intervallo wall della telemetria | ms | 0,593 → 0,559 | 0.882× [0.869, 0.996] | 0,636 → 0,637 | 0.997× [0.985, 2.815] | 9,838 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,272 |
| Preparazione e interruzione del processo figlio | ms | 53,349 → 53,425 | 1.001× [0.988, 1.045] | 71,713 → 71,419 | 0.999× [0.987, 1.010] | 33,017 |
| Riapertura | µs | 284,917 → 282,334 | 0.991× [0.926, 0.997] | 285,416 → 277,625 | 0.962× [0.961, 0.973] | 573,208 |
| Preparazione | ms | 53,349 → 53,425 | 1.001× [0.988, 1.045] | 71,713 → 71,419 | 0.999× [0.987, 1.010] | 33,017 |
| Verifica dei risultati | ms | 1,637 → 1,672 | 1.008× [0.995, 1.079] | 1,862 → 1,881 | 1.010× [0.953, 1.021] | 1,652 |
| Durata totale del recupero nel processo padre | ms | 1,952 → 1,966 | 0.996× [0.995, 1.067] | 2,159 → 2,167 | 1.004× [0.955, 1.012] | 10,739 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,297 → 8,266 | 0.996× [0.991, 0.998] | 8,500 → 8,453 | 0.996× [0.991, 0.996] | 8,188 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,2708 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 533 → 526 | 1.000× [0.987, 1.063] | 559 → 558 | 0.995× [0.873, 1.077] | 979 |
| CPU totale | ms | 1,961 → 1,975 | 0.996× [0.994, 1.067] | 2,171 → 2,177 | 1.003× [0.954, 1.011] | 2,540 |
| CPU utente | ms | 1,428 → 1,428 | 1.000× [0.992, 1.068] | 1,610 → 1,602 | 0.988× [0.981, 1.006] | 1,561 |
| Occupazione CPU del processo | % | 100,44 → 100,44 | 1.000× [1.000, 1.000] | 100,55 → 100,44 | 0.999× [0.999, 0.999] | 23,78 |
| RSS corrente a fine telemetria | MiB | 8,297 → 8,266 | 0.996× [0.991, 0.998] | 8,500 → 8,453 | 0.996× [0.991, 0.996] | 8,156 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,455 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 5,820 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0 → 0 | — | 0 → 0 | — | 2,908 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 185 → 183 | 0.989× [0.978, 0.995] | 198 → 196 | 0.990× [0.985, 0.995] | 180 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,297 → 8,266 | 0.996× [0.991, 0.998] | 8,500 → 8,453 | 0.996× [0.991, 0.996] | 8,188 |
| Intervallo wall della telemetria | ms | 1,952 → 1,966 | 0.996× [0.995, 1.067] | 2,159 → 2,167 | 1.004× [0.955, 1.012] | 10,739 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 14,996 → 14,942 | 1.016× [0.995, 1.064] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.216,77 → 9.198,05 | 0.996× [0.989, 1.005] | 6.839,37 → 6.861,26 | 1.003× [0.956, 1.024] | 8.637,45 |
| JOIN e aggregazione · frequenza di servizio | op/s | 5.056,84 → 6.931,11 | 1.366× [1.345, 1.426] | 4.356,43 → 5.670,54 | 1.289× [1.289, 1.325] | 5.312,85 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 5.012,11 → 5.064,52 | 1.015× [1.001, 1.017] | 4.191,89 → 4.261,10 | 1.019× [0.969, 1.026] | 4.533,99 |
| Commit in preparazione | ms | 14,643 → 14,648 | 1.004× [0.995, 1.018] | 14,661 → 14,553 | 0.992× [0.930, 1.001] | 8,536 |
| Caricamento in preparazione | ms | 1,570 → 1,533 | 0.977× [0.848, 1.058] | 1,477 → 1,531 | 1.048× [0.995, 1.093] | 0,533 |
| Preparazione | ms | 62,502 → 62,879 | 1.005× [1.000, 1.037] | 77,798 → 77,766 | 0.991× [0.934, 1.000] | 28,022 |
| Apertura e schema in preparazione | ms | 46,258 → 46,698 | 1.010× [0.999, 1.047] | 46,829 → 46,740 | 0.980× [0.878, 1.023] | 19,072 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 19.898,91 → 22.146,33 | 1.118× [1.098, 1.144] | 12.628,90 → 13.581,94 | 1.075× [1.057, 1.083] | 48.217,17 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.341,89 → 12.291,63 | 0.996× [0.991, 1.013] | 9.285,59 → 9.292,23 | 1.001× [0.986, 1.007] | 10.513,19 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 103,500 → 102,792 | 0.996× [0.993, 0.999] | 141,208 → 138,604 | 0.982× [0.975, 1.051] | 113,520 |
| Scansione completa · P95 | µs | 109,375 → 108,708 | 0.994× [0.963, 1.003] | 148 → 149,542 | 1.005× [0.999, 1.056] | 118,666 |
| Scansione completa · minimo dei campioni | µs | 102,208 → 101,375 | 0.993× [0.992, 0.997] | 139,792 → 137,250 | 0.982× [0.974, 1.064] | 112,458 |
| Scansione completa · massimo dei campioni | µs | 190,584 → 205,416 | 1.078× [1.023, 1.109] | 246,417 → 258,750 | 1.019× [0.995, 1.114] | 150,333 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 188,188 → 137,584 | 0.726× [0.710, 0.740] | 218,791 → 167,208 | 0.764× [0.748, 0.771] | 186,354 |
| JOIN e aggregazione · P95 | µs | 204,166 → 153,041 | 0.764× [0.750, 0.778] | 236 → 187,250 | 0.795× [0.761, 0.807] | 196,459 |
| JOIN e aggregazione · minimo dei campioni | µs | 184,583 → 135,541 | 0.726× [0.718, 0.734] | 216,041 → 164,750 | 0.763× [0.750, 0.788] | 183,583 |
| JOIN e aggregazione · massimo dei campioni | µs | 317,250 → 252,667 | 0.779× [0.564, 0.797] | 391,542 → 315,458 | 0.819× [0.793, 0.854] | 216,583 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 194,730 → 192,374 | 0.990× [0.981, 0.999] | 233,354 → 230,750 | 0.986× [0.973, 1.036] | 217,750 |
| Ordinamento non indicizzato · P95 | µs | 217,958 → 217,709 | 0.993× [0.970, 0.999] | 254,834 → 252,375 | 0.990× [0.985, 1.061] | 228,125 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 192,458 → 189,208 | 0.987× [0.982, 0.996] | 230,209 → 228,625 | 0.992× [0.979, 1.028] | 214,917 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 242,084 → 242 | 1.016× [0.988, 1.018] | 285,459 → 284,583 | 1.025× [0.974, 1.030] | 261,667 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 46,374 → 40,500 | 0.871× [0.865, 0.875] | 72,271 → 68,020 | 0.941× [0.896, 0.956] | 18,750 |
| JOIN di tre tabelle · P95 | µs | 62,833 → 52,542 | 0.832× [0.776, 0.911] | 91,750 → 82,500 | 0.865× [0.853, 0.972] | 26 |
| JOIN di tre tabelle · minimo dei campioni | µs | 41,750 → 36,333 | 0.870× [0.858, 0.881] | 68,250 → 62,500 | 0.916× [0.915, 0.928] | 18,250 |
| JOIN di tre tabelle · massimo dei campioni | µs | 116,166 → 112,208 | 0.966× [0.907, 0.982] | 179,791 → 168,792 | 0.955× [0.929, 0.959] | 40,708 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 79,270 → 77,708 | 0.983× [0.977, 0.995] | 105,375 → 104,563 | 0.989× [0.977, 1.007] | 90,979 |
| Funzione finestra di rango · P95 | µs | 90,917 → 94,541 | 1.042× [1.038, 1.053] | 112,291 → 116,708 | 1.017× [0.965, 1.040] | 107,167 |
| Funzione finestra di rango · minimo dei campioni | µs | 78 → 76,917 | 0.988× [0.975, 0.990] | 104,459 → 103,584 | 0.990× [0.976, 1.000] | 89,416 |
| Funzione finestra di rango · massimo dei campioni | µs | 105,666 → 104,708 | 0.951× [0.875, 1.027] | 127,583 → 133,583 | 1.047× [1.043, 1.054] | 133,750 |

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
| Potenza media attribuita | W | 1,0390 → 1,1505 | 1.107× [1.093, 1.132] | 0,7788 → 0,8453 | 1.085× [1.039, 1.102] | 0,9590 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,819 → 0,824 | 0.985× [0.843, 1.017] | 1,473 → 1,456 | 0.984× [0.971, 0.991] | 0,251 |
| CPU totale | ms | 13,884 → 12,662 | 0.912× [0.900, 0.920] | 17,174 → 15,901 | 0.926× [0.917, 0.950] | 14,099 |
| CPU utente | ms | 13,065 → 11,829 | 0.905× [0.905, 0.916] | 15,675 → 14,445 | 0.922× [0.911, 0.946] | 13,835 |
| Occupazione CPU del processo | % | 100,11 → 100,09 | 1.000× [1.000, 1.000] | 100,06 → 100,07 | 1.000× [1.000, 1.000] | 100,06 |
| RSS corrente a fine telemetria | MiB | 9,625 → 9,703 | 1.005× [0.995, 1.013] | 9,969 → 9,922 | 1.005× [0.987, 1.008] | 7,219 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,415 → 14,539 | 1.010× [1.006, 1.019] | 13,367 → 13,434 | 1.005× [0.988, 1.011] | 13,563 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 79 → 80 | 1.025× [0.930, 1.026] | 89 → 84 | 0.978× [0.910, 1.050] | 35 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,625 → 9,703 | 1.005× [0.995, 1.013] | 9,969 → 9,922 | 1.005× [0.987, 1.008] | 7,219 |
| Intervallo wall della telemetria | ms | 13,874 → 12,649 | 0.912× [0.901, 0.920] | 17,164 → 15,892 | 0.926× [0.917, 0.950] | 14,091 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 20,058 → 19,999 | 0.996× [0.967, 0.997] | 0 |
| Scansione completa · frequenza di servizio | op/s | 1.017,10 → 1.024,74 | 1.008× [1.002, 1.021] | 824,56 → 839,67 | 1.019× [1.017, 1.025] | 915,06 |
| JOIN e aggregazione · frequenza di servizio | op/s | 367,91 → 381,07 | 1.026× [1.018, 1.065] | 338,46 → 357,13 | 1.055× [0.851, 1.084] | 543,48 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 374,94 → 377,41 | 1.009× [0.991, 1.015] | 348,62 → 349,48 | 1.004× [1.001, 1.022] | 410,25 |
| Commit in preparazione | ms | 18,695 → 18,583 | 0.997× [0.980, 1.005] | 18,663 → 18,666 | 1.005× [0.890, 1.046] | 9,173 |
| Caricamento in preparazione | ms | 3,654 → 3,713 | 0.999× [0.990, 1.107] | 3,624 → 3,628 | 1.001× [0.972, 1.041] | 4,757 |
| Preparazione | ms | 69,464 → 68,161 | 0.993× [0.884, 1.158] | 88,806 → 88,837 | 1.011× [0.974, 1.017] | 31,943 |
| Apertura e schema in preparazione | ms | 47,108 → 45,865 | 0.989× [0.831, 1.256] | 47,051 → 47,371 | 1.010× [1.001, 1.033] | 18,361 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 14.872,18 → 17.584,08 | 1.182× [1.009, 1.262] | 10.309,30 → 11.735,94 | 1.138× [1.099, 1.161] | 41.086,96 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.642,71 → 11.620,86 | 0.994× [0.981, 1.009] | 8.908,29 → 8.815,83 | 0.990× [0.954, 1.003] | 9.827,53 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,947 → 0,944 | 0.994× [0.987, 1.004] | 1,177 → 1,164 | 0.984× [0.976, 0.997] | 1,058 |
| Scansione completa · minimo dei campioni | ms | 0,934 → 0,933 | 0.997× [0.993, 1.001] | 1,167 → 1,152 | 0.974× [0.973, 0.998] | 1,052 |
| Scansione completa · massimo dei campioni | ms | 1,222 → 1,189 | 0.973× [0.928, 0.991] | 1,504 → 1,362 | 0.906× [0.861, 1.013] | 1,290 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 2,682 → 2,613 | 0.960× [0.947, 0.987] | 2,928 → 2,783 | 0.936× [0.924, 0.951] | 1,841 |
| JOIN e aggregazione · minimo dei campioni | ms | 2,661 → 2,563 | 0.962× [0.938, 0.988] | 2,881 → 2,711 | 0.943× [0.929, 0.948] | 1,821 |
| JOIN e aggregazione · massimo dei campioni | ms | 2,850 → 2,730 | 0.958× [0.942, 1.032] | 3,119 → 2,945 | 0.954× [0.906, 2.633] | 1,866 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,655 → 2,610 | 0.982× [0.968, 1.024] | 2,857 → 2,849 | 1.000× [0.968, 1.001] | 2,420 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,587 → 2,570 | 0.994× [0.979, 1.006] | 2,774 → 2,767 | 0.994× [0.968, 1.029] | 2,384 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,754 → 2,777 | 1.007× [0.997, 1.012] | 3,008 → 2,988 | 0.998× [0.973, 1.000] | 2,519 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 57,584 → 48,458 | 0.853× [0.712, 0.943] | 84,271 → 73,688 | 0.913× [0.874, 0.917] | 20,729 |
| JOIN di tre tabelle · minimo dei campioni | µs | 48,291 → 42,166 | 0.871× [0.837, 0.894] | 75,708 → 69,750 | 0.920× [0.909, 0.922] | 16,667 |
| JOIN di tre tabelle · massimo dei campioni | µs | 116,416 → 110,042 | 0.940× [0.910, 0.945] | 177,542 → 158,750 | 0.849× [0.773, 0.943] | 43,667 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 84,730 → 84,583 | 0.998× [0.988, 1.031] | 109,625 → 111,292 | 1.015× [0.993, 1.028] | 95,354 |
| Funzione finestra di rango · minimo dei campioni | µs | 80,125 → 78,459 | 0.980× [0.969, 1.012] | 107,334 → 106,750 | 0.995× [0.991, 1.008] | 91,958 |
| Funzione finestra di rango · massimo dei campioni | µs | 97,542 → 99,041 | 1.015× [1.007, 1.053] | 127,084 → 130,416 | 1.026× [1.022, 1.134] | 137,125 |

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
| Potenza media attribuita | W | 1,4234 → 1,4221 | 1.005× [0.995, 1.012] | 1,3658 → 1,3767 | 1.008× [0.923, 1.019] | 1,1610 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [1.000, 1.000] | 16 → 16 | 1.000× [1.000, 1.579] | 0 |
| CPU di sistema | ms | 10,873 → 10,751 | 1.003× [0.949, 1.007] | 12,107 → 11,580 | 0.972× [0.908, 0.973] | 0,483 |
| CPU totale | ms | 56,170 → 55,539 | 0.982× [0.975, 0.999] | 62,516 → 60,497 | 0.968× [0.968, 0.971] | 48,935 |
| CPU utente | ms | 45,297 → 44,451 | 0.981× [0.975, 0.997] | 50,284 → 48,917 | 0.971× [0.966, 0.983] | 48,416 |
| Occupazione CPU del processo | % | 98,74 → 98,76 | 1.000× [0.999, 1.002] | 98,90 → 98,80 | 0.999× [0.915, 1.001] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,750 → 11,766 | 1.001× [0.996, 1.001] | 12,031 → 11,984 | 0.996× [0.986, 1.017] | 9,375 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 35,156 → 35,565 | 1.018× [1.001, 1.028] | 31,642 → 32,663 | 1.032× [0.942, 1.034] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 80,975 → 79,974 | 0.987× [0.985, 0.994] | 86,329 → 84,567 | 0.980× [0.976, 0.985] | 56,478 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 133 → 130 | 0.977× [0.948, 0.992] | 136 → 129 | 0.949× [0.928, 1.095] | 166 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,750 → 11,766 | 1.001× [0.996, 1.001] | 12,031 → 11,984 | 0.996× [0.986, 1.017] | 9,375 |
| Intervallo wall della telemetria | ms | 56,889 → 56,235 | 0.982× [0.973, 0.999] | 63,206 → 61,231 | 0.969× [0.967, 1.062] | 48,927 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 90,023 → 91,056 | 0.924× [0.820, 1.091] | 0 |
| Scansione completa · frequenza di servizio | op/s | 95,65 → 95,54 | 0.993× [0.976, 1.027] | 77,91 → 79,38 | 1.009× [1.006, 1.019] | 86,74 |
| JOIN e aggregazione · frequenza di servizio | op/s | 48,49 → 49,70 | 1.022× [0.771, 1.041] | 43,51 → 46,19 | 1.044× [1.015, 1.108] | 42,37 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 43,66 → 43,35 | 0.990× [0.560, 1.021] | 40,11 → 39,94 | 0.996× [0.994, 1.002] | 28,98 |
| Commit in preparazione | ms | 65,620 → 66,543 | 1.014× [0.946, 1.179] | 62,777 → 67,092 | 1.099× [0.984, 1.100] | 15,291 |
| Caricamento in preparazione | ms | 21,337 → 21,543 | 0.997× [0.997, 1.048] | 21,146 → 21,238 | 1.004× [0.885, 1.015] | 48,871 |
| Preparazione | ms | 133,715 → 137,542 | 1.012× [0.996, 1.119] | 221,721 → 225,498 | 0.975× [0.907, 1.071] | 82,048 |
| Apertura e schema in preparazione | ms | 46,486 → 48,922 | 1.068× [0.970, 1.114] | 48,608 → 47,247 | 0.960× [0.951, 1.023] | 17,919 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 8.033,03 → 9.496,20 | 1.140× [1.073, 1.182] | 6.425,70 → 6.579,55 | 1.074× [0.984, 1.089] | 14.495,69 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.029,25 → 9.849,53 | 0.979× [0.968, 0.995] | 7.820,14 → 7.690,67 | 0.990× [0.936, 0.990] | 7.064,36 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 10,486 → 10,550 | 1.013× [0.953, 1.038] | 12,884 → 12,949 | 1.003× [0.999, 1.005] | 11,198 |
| Scansione completa · minimo dei campioni | ms | 9,503 → 9,511 | 1.022× [0.976, 1.027] | 11,979 → 11,556 | 0.990× [0.953, 0.990] | 11,044 |
| Scansione completa · massimo dei campioni | ms | 10,970 → 10,939 | 0.993× [0.962, 1.038] | 13,432 → 13,147 | 0.983× [0.979, 0.995] | 12,250 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 20,646 → 20,064 | 0.977× [0.961, 1.196] | 22,992 → 21,432 | 0.955× [0.897, 0.986] | 23,555 |
| JOIN e aggregazione · minimo dei campioni | ms | 20,427 → 19,989 | 0.979× [0.954, 1.115] | 22,382 → 21,398 | 0.956× [0.899, 1.012] | 23,457 |
| JOIN e aggregazione · massimo dei campioni | ms | 20,894 → 20,305 | 0.980× [0.966, 1.571] | 23,644 → 22,677 | 0.959× [0.911, 0.963] | 23,797 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 22,986 → 23,281 | 1.013× [0.982, 1.099] | 25,266 → 25,382 | 1.011× [1.005, 1.015] | 34,309 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,157 → 22,221 | 1.014× [0.963, 1.039] | 24,241 → 24,260 | 1.002× [0.983, 1.009] | 33,785 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 23,623 → 23,708 | 1.004× [0.992, 3.128] | 25,489 → 25,473 | 0.999× [0.998, 1.000] | 35,434 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 117,500 → 92,833 | 0.898× [0.702, 0.902] | 132,666 → 130,417 | 0.970× [0.839, 1.102] | 66,291 |
| JOIN di tre tabelle · minimo dei campioni | µs | 84,750 → 84,125 | 0.906× [0.857, 0.993] | 121,292 → 124,583 | 1.090× [0.828, 1.109] | 52,500 |
| JOIN di tre tabelle · massimo dei campioni | µs | 152,667 → 138,958 | 0.889× [0.872, 0.966] | 209,292 → 200,958 | 0.909× [0.835, 1.022] | 80,666 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 99,625 → 101,833 | 1.022× [0.997, 1.052] | 126,875 → 126,750 | 0.999× [0.990, 1.063] | 140,875 |
| Funzione finestra di rango · minimo dei campioni | µs | 92,334 → 95,791 | 1.037× [1.035, 1.048] | 121,542 → 123,708 | 1.018× [0.997, 1.098] | 127,334 |
| Funzione finestra di rango · massimo dei campioni | µs | 106,500 → 104,792 | 0.996× [0.984, 1.015] | 134,708 → 139,625 | 1.041× [1.013, 1.044] | 158,916 |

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
| Potenza media attribuita | W | 1,3932 → 1,3947 | 0.995× [0.706, 1.019] | 1,3348 → 1,3664 | 1.007× [1.005, 1.029] | 1,3748 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 14 → 14 | 1.000× [1.000, 10.250] | 16 → 16 | 1.000× [0.346, 1.000] | 10 |
| CPU di sistema | ms | 29,970 → 29,088 | 1.012× [0.910, 1.081] | 34,480 → 31,388 | 0.959× [0.894, 1.005] | 12,814 |
| CPU totale | ms | 190,688 → 188,389 | 1.000× [0.969, 1.024] | 211,072 → 205,107 | 0.988× [0.957, 0.992] | 235,092 |
| CPU utente | ms | 160,474 → 159,301 | 0.997× [0.980, 1.013] | 176,592 → 174,496 | 0.990× [0.970, 0.993] | 222,278 |
| Occupazione CPU del processo | % | 99,01 → 98,98 | 1.000× [0.748, 1.000] | 98,97 → 99,14 | 1.002× [1.000, 1.002] | 99,37 |
| RSS corrente a fine telemetria | MiB | 36,359 → 36,297 | 0.999× [0.997, 0.999] | 36,656 → 36,609 | 0.999× [0.993, 1.000] | 26,562 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 46,914 → 47,478 | 1.001× [0.730, 1.031] | 42,390 → 43,692 | 1.015× [1.008, 1.046] | 20,238 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 267,462 → 265,155 | 0.988× [0.967, 0.994] | 285,779 → 283,566 | 0.992× [0.983, 0.997] | 324,801 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.727 → 1.715 | 0.994× [0.992, 0.994] | 1.719 → 1.712 | 0.997× [0.995, 0.997] | 1.176 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 37,250 → 37,391 | 1.003× [1.002, 1.004] | 37,500 → 37,594 | 1.002× [0.998, 1.003] | 26,562 |
| Intervallo wall della telemetria | ms | 192,588 → 190,301 | 0.999× [0.970, 1.369] | 213,146 → 206,792 | 0.985× [0.956, 0.992] | 236,249 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,893 → 11,811 | 0.858× [0.763, 0.993] | 0 |
| Commit in preparazione | ms | 14,289 → 15,655 | 1.066× [1.024, 1.379] | 14,678 → 14,687 | 1.001× [0.804, 1.099] | 9,835 |
| Caricamento in preparazione | ms | 2,007 → 2,292 | 1.142× [0.995, 1.348] | 2,055 → 2,208 | 1.001× [0.888, 1.192] | 1,263 |
| Preparazione | ms | 39,604 → 44,486 | 1.152× [0.951, 1.334] | 51,925 → 52,802 | 1.017× [0.885, 1.066] | 24,635 |
| Apertura e schema in preparazione | ms | 22,493 → 26,539 | 1.224× [0.881, 1.328] | 22,899 → 23,836 | 1.041× [1.024, 1.149] | 13,581 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 9.510,67 → 9.192,51 | 0.961× [0.948, 1.019] | 9.413,42 → 9.093,53 | 0.969× [0.966, 0.969] | 16.913,56 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 5.345,66 → 5.260,43 | 0.985× [0.957, 0.987] | 5.330,18 → 5.111,46 | 0.978× [0.959, 0.983] | 8.672,34 |
| Chiave TEXT presente · frequenza di servizio | op/s | 56.518,47 → 53.912,16 | 0.947× [0.936, 1.007] | 56.460,05 → 53.132,45 | 0.945× [0.941, 0.983] | 164.769,35 |
| Chiave TEXT assente · frequenza di servizio | op/s | 296.080,49 → 270.544,47 | 0.923× [0.826, 0.981] | 304.645,85 → 263.212,62 | 0.919× [0.864, 0.957] | 227.922,83 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.988,09 → 22.261,18 | 0.963× [0.952, 1.007] | 22.719,10 → 21.997,53 | 0.968× [0.954, 0.984] | 60.969,14 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 85,12 → 77,50 | 1.014× [0.693, 1.091] | 85,16 → 94,97 | 1.082× [1.056, 1.160] | 80,72 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 361,52 → 383,69 | 1.085× [0.937, 1.102] | 384,32 → 369,49 | 0.957× [0.900, 1.021] | 56.745,70 |
| UPDATE TEXT · frequenza di servizio | op/s | 67,72 → 64,87 | 1.029× [0.731, 1.090] | 70,53 → 75,48 | 1.070× [1.026, 1.118] | 80,59 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 102,875 → 103,417 | 1.003× [0.997, 1.013] | 103,292 → 103,667 | 1.004× [1.000, 1.062] | 58,770 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 110,041 → 139,084 | 1.264× [0.848, 1.377] | 120,500 → 126,500 | 1.066× [1.050, 1.102] | 64,083 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 118,875 → 145,584 | 1.225× [0.851, 1.374] | 135,083 → 160,708 | 1.085× [0.841, 1.413] | 69,125 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 101,833 → 102,500 | 1.007× [1.003, 1.011] | 102,541 → 102,209 | 0.997× [0.996, 0.999] | 54,167 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 144,708 → 154,541 | 1.068× [0.970, 1.386] | 174,500 → 164,166 | 0.845× [0.721, 1.829] | 75,917 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 180,667 → 181,250 | 1.003× [0.982, 1.039] | 182,666 → 185,208 | 1.016× [0.988, 1.032] | 113,896 |
| LIKE TEXT non indicizzato · P95 | µs | 198,250 → 217,375 | 1.096× [0.893, 1.384] | 215,500 → 234,666 | 1.088× [1.029, 1.089] | 123,125 |
| LIKE TEXT non indicizzato · P99 | µs | 269,083 → 272,291 | 1.016× [0.855, 1.405] | 231,125 → 294,750 | 1.032× [1.000, 1.283] | 145,708 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 178,125 → 179,541 | 1.000× [0.985, 1.047] | 180 → 180,834 | 1.007× [0.986, 1.018] | 110,125 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 299,500 → 274,166 | 0.915× [0.911, 1.151] | 259,042 → 306,292 | 1.048× [0.996, 1.229] | 169,250 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 15,958 → 16,125 | 1.011× [1.000, 1.024] | 16,042 → 16,458 | 1.026× [1.008, 1.063] | 5,792 |
| Chiave TEXT presente · P95 | µs | 22,500 → 22,416 | 0.964× [0.743, 1.382] | 18,958 → 22,875 | 1.114× [1.032, 1.257] | 6,541 |
| Chiave TEXT presente · P99 | µs | 27,750 → 28,333 | 1.003× [0.653, 1.066] | 27,250 → 32 | 1.123× [1.096, 1.174] | 8,958 |
| Chiave TEXT presente · minimo dei campioni | µs | 15,542 → 15,708 | 1.005× [1.005, 1.013] | 15,625 → 15,667 | 1.005× [0.995, 1.032] | 5,500 |
| Chiave TEXT presente · massimo dei campioni | µs | 135,292 → 158,709 | 1.173× [1.068, 1.844] | 130,792 → 159,209 | 1.217× [0.959, 1.256] | 26,208 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 1,458 → 1,458 | 1.000× [1.000, 1.029] | 1,417 → 1,458 | 1.029× [1.028, 1.031] | 4,333 |
| Chiave TEXT assente · P95 | µs | 1,792 → 1,917 | 1.209× [0.932, 1.210] | 1,709 → 2,166 | 1.167× [1.051, 1.267] | 4,583 |
| Chiave TEXT assente · P99 | µs | 4,875 → 6,083 | 1.410× [0.985, 1.896] | 3,834 → 5,167 | 0.932× [0.880, 3.426] | 5,416 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,250 → 1,292 | 1.033× [1.033, 1.034] | 1,333 → 1,292 | 0.969× [0.969, 1.033] | 4,125 |
| Chiave TEXT assente · massimo dei campioni | µs | 189,125 → 212,750 | 1.125× [1.009, 1.345] | 186,417 → 219,916 | 1.164× [1.034, 1.180] | 8,708 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 40 → 40,750 | 1.006× [0.979, 1.022] | 40,354 → 42,917 | 1.063× [1.004, 1.140] | 16,104 |
| Intervallo TEXT · P95 | µs | 50,916 → 59 | 1.159× [0.906, 1.204] | 57,041 → 59 | 1.034× [1.032, 1.081] | 17,792 |
| Intervallo TEXT · P99 | µs | 54,208 → 64,208 | 1.254× [0.866, 1.358] | 59,458 → 71,458 | 1.072× [1.052, 1.202] | 23,166 |
| Intervallo TEXT · minimo dei campioni | µs | 38,791 → 38,958 | 1.009× [0.989, 1.024] | 38,959 → 39,333 | 1.007× [0.999, 1.017] | 15,041 |
| Intervallo TEXT · massimo dei campioni | µs | 67,500 → 82,250 | 1.299× [1.065, 1.324] | 67,458 → 87,333 | 1.146× [0.971, 1.338] | 34,250 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 14,647 → 14,950 | 0.997× [0.882, 1.395] | 13,949 → 12,769 | 0.913× [0.866, 1.004] | 11,978 |
| UPDATE TEXT · P95 | ms | 18,165 → 17,898 | 0.985× [0.907, 1.299] | 17,894 → 16,873 | 0.941× [0.939, 0.943] | 17,797 |
| UPDATE TEXT · P99 | ms | 19,501 → 18,842 | 0.966× [0.855, 1.693] | 20,623 → 18,688 | 0.906× [0.735, 1.000] | 19,744 |
| UPDATE TEXT · minimo dei campioni | ms | 10,902 → 11,184 | 1.005× [0.933, 1.179] | 10,084 → 9,547 | 0.956× [0.886, 0.980] | 6,786 |
| UPDATE TEXT · massimo dei campioni | ms | 21,358 → 25,927 | 0.918× [0.902, 1.863] | 25,677 → 18,874 | 0.727× [0.649, 0.903] | 23,899 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 12,219 → 12,640 | 0.994× [0.821, 1.459] | 11,969 → 9,877 | 0.860× [0.815, 0.972] | 11,965 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 14,598 → 14,748 | 1.007× [0.942, 1.256] | 14,465 → 13,353 | 0.930× [0.923, 0.987] | 17,755 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 17,039 → 16,223 | 0.901× [0.815, 1.994] | 18,445 → 15,148 | 0.789× [0.693, 1.045] | 19,708 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 8,055 → 9,120 | 1.003× [0.938, 1.228] | 7,863 → 7,409 | 0.956× [0.873, 0.972] | 6,775 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 19,795 → 22,251 | 0.840× [0.785, 1.911] | 23,086 → 17,095 | 0.679× [0.630, 0.895] | 23,874 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,477 → 2,410 | 0.973× [0.873, 0.975] | 2,480 → 2,603 | 1.050× [0.948, 1.099] | 0,018 |
| UPDATE TEXT, esecuzione · P95 | ms | 4,363 → 4,229 | 0.967× [0.834, 1.236] | 4,259 → 4,053 | 0.977× [0.895, 1.186] | 0,026 |
| UPDATE TEXT, esecuzione · P99 | ms | 4,642 → 5,100 | 1.036× [0.968, 1.148] | 4,922 → 4,678 | 1.007× [0.893, 1.054] | 0,045 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,426 → 1,412 | 0.980× [0.971, 1.003] | 1,410 → 1,435 | 1.000× [0.994, 1.050] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 4,935 → 5,264 | 1.003× [0.990, 1.096] | 5,125 → 5,040 | 0.983× [0.886, 1.056] | 0,056 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,188 → 10,281 | 1.009× [1.009, 1.021] | 10,391 → 10,672 | 1.028× [0.974, 1.063] | 0,266 |
| File principale | MiB | 9,844 → 9,844 | 1.000× [1.000, 1.000] | 10,141 → 10,141 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,056 → 3,056 | 1.000× [1.000, 1.000] | 3,012 → 3,012 | 1.000× [1.000, 1.000] | 14,113 |
| Potenza media attribuita | W | 0,1061 → 0,1153 | 1.087× [0.778, 1.191] | 0,1130 → 0,1223 | 1.071× [0.843, 1.144] | 0,0350 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.443 → 1.443 | 1.006× [1.000, 1.072] | 1.462 → 1.473 | 0.995× [0.942, 1.011] | 1.330 |
| CPU di sistema | ms | 196,932 → 194,224 | 0.890× [0.889, 1.066] | 196,882 → 200,837 | 1.027× [0.968, 1.082] | 52,754 |
| CPU totale | ms | 411,597 → 404,191 | 0.922× [0.915, 1.078] | 404,818 → 414,079 | 1.023× [0.984, 1.076] | 86,296 |
| CPU utente | ms | 214,665 → 209,967 | 0.961× [0.938, 1.090] | 209,307 → 211,396 | 1.019× [0.999, 1.070] | 33,542 |
| Occupazione CPU del processo | % | 29,42 → 23,62 | 0.940× [0.796, 1.002] | 27,04 → 29,76 | 1.101× [1.049, 1.138] | 6,60 |
| RSS corrente a fine telemetria | MiB | 10,016 → 10,062 | 1.005× [0.977, 1.006] | 10,109 → 10,031 | 0.994× [0.985, 0.995] | 7,750 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 30,078 → 30,078 | 1.000× [1.000, 1.000] | 30,547 → 30,547 | 1.000× [1.000, 1.000] | 2,922 |
| Velocità di scrittura attribuita | MiB/s | 19,575 → 18,865 | 1.028× [0.738, 1.086] | 20,736 → 22,122 | 1.066× [1.023, 1.112] | 2,298 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 164,814 → 187,166 | 1.055× [1.000, 1.159] | 171,396 → 173,804 | 0.963× [0.825, 1.073] | 44,291 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 90 → 85 | 0.914× [0.800, 0.967] | 95 → 86 | 0.905× [0.788, 0.957] | 39 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,016 → 10,062 | 1.005× [0.977, 1.006] | 10,109 → 10,031 | 0.994× [0.985, 0.995] | 7,750 |
| Intervallo wall della telemetria | s | 1,537 → 1,594 | 0.973× [0.920, 1.356] | 1,473 → 1,381 | 0.938× [0.899, 0.978] | 1,272 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 12,380 → 12,360 | 0.992× [0.992, 0.999] | 0 |
| Commit in preparazione | ms | 27,144 → 27,556 | 1.029× [1.015, 1.118] | 27,572 → 27,365 | 1.022× [0.986, 1.119] | 18,260 |
| Caricamento in preparazione | ms | 13,402 → 12,151 | 0.901× [0.845, 1.018] | 11,980 → 12,322 | 1.036× [0.961, 1.039] | 11,334 |
| Preparazione | ms | 62,333 → 63,258 | 1.015× [1.002, 1.021] | 74,205 → 76,117 | 1.036× [0.984, 1.042] | 39,948 |
| Apertura e schema in preparazione | ms | 21,787 → 23,629 | 1.014× [0.963, 1.085] | 22,191 → 24,065 | 0.999× [0.950, 1.091] | 10,189 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 1.066,08 → 1.057,46 | 0.992× [0.989, 0.992] | 1.058,41 → 1.058,82 | 1.000× [0.997, 1.005] | 1.985,47 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 571,79 → 577,96 | 1.011× [0.998, 1.026] | 577,05 → 576,50 | 1.004× [0.988, 1.016] | 1.024,22 |
| Chiave TEXT presente · frequenza di servizio | op/s | 33.893,31 → 33.291,61 | 0.971× [0.940, 0.982] | 34.093,16 → 34.629,58 | 1.013× [1.007, 1.017] | 118.548,02 |
| Chiave TEXT assente · frequenza di servizio | op/s | 15.398,46 → 15.491,89 | 0.995× [0.916, 1.022] | 14.652,91 → 14.450,84 | 0.985× [0.977, 0.987] | 205.212,39 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.303,80 → 22.368,26 | 1.003× [0.995, 1.012] | 22.381,75 → 22.203,67 | 0.992× [0.984, 1.000] | 53.896,01 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 74,76 → 74,19 | 0.972× [0.935, 1.006] | 69,25 → 70,57 | 1.016× [0.989, 1.103] | 85,06 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 91,94 → 91,66 | 1.000× [0.994, 1.009] | 91,75 → 93,27 | 1.013× [1.011, 1.018] | 99.277,26 |
| UPDATE TEXT · frequenza di servizio | op/s | 41,28 → 41,05 | 0.984× [0.965, 1.001] | 39,46 → 40,17 | 1.017× [0.999, 1.063] | 84,98 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 934,812 → 942,604 | 1.008× [1.006, 1.010] | 937,771 → 940 | 1.003× [0.998, 1.010] | 506,166 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 952,167 → 963,041 | 1.021× [1.000, 1.025] | 949,875 → 961,875 | 0.998× [0.969, 1.013] | 518,417 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 929,208 → 937,958 | 1.008× [1.007, 1.010] | 932,625 → 935,250 | 1.004× [0.996, 1.009] | 456,292 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 0,959 → 0,979 | 1.020× [0.990, 1.039] | 1,004 → 0,995 | 0.968× [0.937, 0.991] | 0,621 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 1,733 → 1,720 | 0.992× [0.968, 1.000] | 1,725 → 1,722 | 0.991× [0.985, 1.010] | 0,970 |
| LIKE TEXT non indicizzato · P95 | ms | 1,786 → 1,767 | 0.989× [0.978, 1.002] | 1,744 → 1,763 | 1.011× [0.937, 1.027] | 1,003 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 1,715 → 1,713 | 0.999× [0.973, 1.004] | 1,716 → 1,711 | 0.988× [0.988, 1.020] | 0,953 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 1,867 → 1,858 | 0.995× [0.965, 1.021] | 1,873 → 1,889 | 1.003× [0.979, 1.020] | 1,101 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 24,229 → 24,042 | 0.996× [0.992, 1.003] | 24,375 → 24,208 | 0.982× [0.981, 1.032] | 7,230 |
| Chiave TEXT presente · P95 | µs | 31,084 → 30,958 | 0.996× [0.967, 1.101] | 30,250 → 31,666 | 1.058× [0.949, 1.090] | 10,334 |
| Chiave TEXT presente · minimo dei campioni | µs | 16,500 → 16,750 | 1.007× [0.980, 1.018] | 16,584 → 16,417 | 0.983× [0.977, 1.000] | 6,792 |
| Chiave TEXT presente · massimo dei campioni | µs | 129,333 → 138,625 | 1.126× [1.072, 1.324] | 128,875 → 123,250 | 0.933× [0.914, 1.043] | 24,875 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 1,708 → 1,604 | 0.963× [0.939, 0.974] | 1,584 → 1,646 | 1.014× [1.000, 1.039] | 4,604 |
| Chiave TEXT assente · P95 | µs | 7 → 7,375 | 1.006× [0.952, 1.079] | 6,833 → 7,458 | 1.119× [0.983, 1.165] | 5,542 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,541 → 1,458 | 0.973× [0.946, 1.000] | 1,500 → 1,458 | 0.972× [0.972, 1.028] | 4,417 |
| Chiave TEXT assente · massimo dei campioni | ms | 1,259 → 1,252 | 1.008× [0.979, 1.095] | 1,327 → 1,345 | 1.015× [1.014, 1.026] | 0,008 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 42,687 → 41,229 | 0.978× [0.948, 0.997] | 42,604 → 41,417 | 0.972× [0.959, 1.025] | 17,521 |
| Intervallo TEXT · P95 | µs | 58,208 → 59,459 | 1.026× [1.010, 1.059] | 58,333 → 58,583 | 1.009× [1.001, 1.010] | 20,166 |
| Intervallo TEXT · minimo dei campioni | µs | 26,875 → 29 | 1.051× [1.009, 1.139] | 27,083 → 30 | 1.115× [1.008, 1.137] | 15,083 |
| Intervallo TEXT · massimo dei campioni | µs | 66,125 → 72,250 | 1.067× [1.003, 1.111] | 71,250 → 73,042 | 1.027× [1.001, 1.113] | 34,334 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 23,952 → 24,039 | 1.004× [1.000, 1.013] | 23,991 → 23,961 | 0.999× [0.924, 1.001] | 11,970 |
| UPDATE TEXT · P95 | ms | 24,963 → 25,047 | 1.005× [1.000, 1.183] | 27,957 → 25,890 | 0.896× [0.811, 1.023] | 14,590 |
| UPDATE TEXT · minimo dei campioni | ms | 23,856 → 23,832 | 1.039× [0.998, 1.132] | 23,891 → 23,764 | 0.997× [0.956, 1.001] | 6,828 |
| UPDATE TEXT · massimo dei campioni | ms | 25,016 → 25,898 | 1.038× [0.998, 1.220] | 37,961 → 38,821 | 1.033× [0.971, 1.065] | 17,997 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 13,248 → 13,282 | 1.010× [0.988, 1.022] | 13,275 → 13,175 | 0.996× [0.877, 1.000] | 11,962 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 14,075 → 14,124 | 1.024× [1.002, 1.333] | 16,824 → 15,268 | 0.835× [0.728, 1.054] | 14,563 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 12,887 → 12,849 | 1.066× [0.993, 1.279] | 12,860 → 12,806 | 0.991× [0.939, 1.013] | 6,814 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 14,179 → 15,126 | 1.083× [0.996, 1.348] | 27,399 → 28,008 | 1.042× [0.961, 1.088] | 17,984 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,930 → 10,901 | 0.998× [0.995, 1.008] | 10,906 → 10,787 | 0.991× [0.979, 0.992] | 0,008 |
| UPDATE TEXT, esecuzione · P95 | ms | 11,193 → 11,087 | 0.990× [0.966, 0.991] | 11,133 → 10,966 | 0.986× [0.955, 0.993] | 0,019 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,593 → 10,640 | 1.018× [0.989, 1.027] | 10,640 → 10,360 | 0.974× [0.969, 1.002] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 11,227 → 11,115 | 0.989× [0.975, 0.992] | 11,182 → 11,024 | 0.986× [0.955, 1.003] | 0,025 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,500 → 4,500 | 1.000× [1.000, 1.000] | 6,953 → 6,953 | 1.000× [1.000, 1.000] | 1,926 |
| File principale | MiB | 4,500 → 4,500 | 1.000× [1.000, 1.000] | 6,953 → 6,953 | 1.000× [1.000, 1.000] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,571 → 8,571 | 1.000× [0.954, 1.000] | 6,253 → 6,253 | 1.000× [1.000, 1.000] | 0,284 |
| Potenza media attribuita | W | 0,6835 → 0,6858 | 1.001× [0.980, 1.009] | 0,6871 → 0,6927 | 1.004× [1.002, 1.056] | 0,2142 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 343 → 345 | 1.006× [0.983, 1.056] | 353 → 349 | 0.989× [0.980, 1.009] | 243 |
| CPU di sistema | ms | 63,191 → 64,036 | 1.019× [1.008, 1.031] | 65,155 → 65,538 | 1.007× [0.953, 1.009] | 7,250 |
| CPU totale | ms | 301,829 → 302,531 | 0.997× [0.993, 1.005] | 311,876 → 308,319 | 0.990× [0.986, 0.995] | 54,961 |
| CPU utente | ms | 239,693 → 236,976 | 0.989× [0.986, 1.004] | 246,721 → 244,807 | 0.992× [0.979, 1.000] | 47,453 |
| Occupazione CPU del processo | % | 54,10 → 53,92 | 0.985× [0.964, 1.005] | 54,03 → 54,18 | 1.001× [0.990, 1.050] | 19,01 |
| RSS corrente a fine telemetria | MiB | 18,188 → 18,297 | 1.008× [1.006, 1.009] | 18,469 → 18,422 | 0.999× [0.997, 1.005] | 12,828 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 38,570 → 38,570 | 1.000× [0.954, 1.000] | 43,480 → 43,480 | 1.000× [1.000, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 69,317 → 69,087 | 0.988× [0.926, 1.000] | 75,096 → 76,413 | 1.016× [1.000, 1.055] | 1,936 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 380,322 → 383,754 | 1.010× [1.009, 1.013] | 395,683 → 394,166 | 1.001× [0.987, 1.004] | 56,656 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 225 → 229 | 1.018× [0.961, 1.040] | 233 → 235 | 0.971× [0.931, 1.009] | 221 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,188 → 18,297 | 1.008× [1.006, 1.009] | 18,469 → 18,422 | 0.999× [0.997, 1.005] | 12,828 |
| Intervallo wall della telemetria | ms | 556,432 → 558,288 | 1.012× [1.000, 1.030] | 578,999 → 569,022 | 0.985× [0.948, 1.000] | 282,406 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 104,609 → 80,465 | 0.769× [0.769, 0.769] | 80,307 → 94,870 | 1.181× [1.181, 1.181] | 83,748 |
| Consolidamento | ms | 0 → 0 | — | 12,436 → 11,441 | 0.920× [0.920, 0.920] | 0 |
| Caricamento SQL | ms | 34,014 → 28,673 | 0.843× [0.843, 0.843] | 25,236 → 28,685 | 1.137× [1.137, 1.137] | 103,675 |
| Durata totale del caricamento | ms | 161,514 → 128,061 | 0.793× [0.793, 0.793] | 134,536 → 152,548 | 1.134× [1.134, 1.134] | 194,606 |
| Lettura del payload logico | GiB/s | 2,361 → 3,350 | 1.419× [1.419, 1.419] | 2,469 → 2,443 | 0.989× [0.989, 0.989] | 2,410 |
| Lettura logica con aperture e verifica | GiB/s | 1,872 → 2,653 | 1.417× [1.417, 1.417] | 1,945 → 1,927 | 0.991× [0.991, 0.991] | 1,848 |
| Scansione e materializzazione | ms | 13,236 → 9,329 | 0.705× [0.705, 0.705] | 12,655 → 12,794 | 1.011× [1.011, 1.011] | 12,966 |
| Aperture durante scansione | µs | 334,291 → 250,208 | 0.748× [0.748, 0.748] | 280,375 → 296,291 | 1.057× [1.057, 1.057] | 607,417 |
| Durata totale della scansione | ms | 16,696 → 11,781 | 0.706× [0.706, 0.706] | 16,068 → 16,220 | 1.009× [1.009, 1.009] | 16,908 |
| Preparazione | ms | 22,791 → 18,872 | 0.828× [0.828, 0.828] | 16,486 → 17,486 | 1.061× [1.061, 1.061] | 6,677 |
| Verifica dei risultati | ms | 3,033 → 2,155 | 0.711× [0.711, 0.711] | 3,048 → 3,045 | 0.999× [0.999, 0.999] | 2,851 |
| Durata totale del carico | ms | 178,210 → 139,843 | 0.785× [0.785, 0.785] | 150,605 → 168,769 | 1.121× [1.121, 1.121] | 211,514 |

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
| Potenza media attribuita | W | 0,4288 → 0,6372 | 1.486× [1.486, 1.486] | 0,5757 → 0,5335 | 0.927× [0.927, 0.927] | 1,1088 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 49 → 56 | 1.143× [1.143, 1.143] | 62 → 63 | 1.016× [1.016, 1.016] | 30 |
| CPU totale per riga logica del carico | ns/riga | 496.136,72 → 379.609,38 | 0.765× [0.765, 0.765] | 393.578,12 → 463.929,69 | 1.179× [1.179, 1.179] | 731.714,84 |
| CPU di sistema | ms | 82,094 → 55,246 | 0.673× [0.673, 0.673] | 58,425 → 75,868 | 1.299× [1.299, 1.299] | 163,443 |
| CPU totale | ms | 127,011 → 97,180 | 0.765× [0.765, 0.765] | 100,756 → 118,766 | 1.179× [1.179, 1.179] | 187,319 |
| CPU utente | ms | 44,917 → 41,934 | 0.934× [0.934, 0.934] | 42,331 → 42,898 | 1.013× [1.013, 1.013] | 23,876 |
| Occupazione CPU del processo | % | 71,27 → 69,49 | 0.975× [0.975, 0.975] | 66,90 → 70,37 | 1.052× [1.052, 1.052] | 88,56 |
| RSS corrente a fine telemetria | MiB | 56,422 → 55,609 | 0.986× [0.986, 0.986] | 55,562 → 55,641 | 1.001× [1.001, 1.001] | 45,266 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 140,430 → 140,430 | 1.000× [1.000, 1.000] | 140,512 → 140,512 | 1.000× [1.000, 1.000] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 788,002 → 1.004,198 | 1.274× [1.274, 1.274] | 932,984 → 832,569 | 0.892× [0.892, 0.892] | 307,937 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,445 → 2,851 | 1.166× [1.166, 1.166] | 2,775 → 2,881 | 1.039× [1.039, 1.039] | 7,505 |
| Energia attribuita | mJ | 76,420 → 89,104 | 1.166× [1.166, 1.166] | 86,704 → 90,044 | 1.039× [1.039, 1.039] | 234,527 |
| Energia attribuita per riga logica del carico | nJ/riga | 298.514,78 → 348.064,21 | 1.166× [1.166, 1.166] | 338.688,98 → 351.734,24 | 1.039× [1.039, 1.039] | 916.122,85 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.267 → 3.213 | 0.983× [0.983, 0.983] | 3.212 → 3.215 | 1.001× [1.001, 1.001] | 2.563 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 56,422 → 55,609 | 0.986× [0.986, 0.986] | 55,562 → 55,641 | 1.001× [1.001, 1.001] | 45,281 |
| Intervallo wall della telemetria | ms | 178,210 → 139,843 | 0.785× [0.785, 0.785] | 150,605 → 168,769 | 1.121× [1.121, 1.121] | 211,514 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 3,025 → 3,036 | 1.004× [1.004, 1.004] | 3,532 → 5,680 | 1.608× [1.608, 1.608] | 3,183 |
| Consolidamento | ms | 0 → 0 | — | 395,244 → 494,546 | 1.251× [1.251, 1.251] | 0 |
| Caricamento SQL | s | 0,892 → 0,900 | 1.009× [1.009, 1.009] | 0,890 → 0,894 | 1.004× [1.004, 1.004] | 3,357 |
| Durata totale del caricamento | s | 4,584 → 4,625 | 1.009× [1.009, 1.009] | 5,491 → 7,774 | 1.416× [1.416, 1.416] | 6,858 |
| Lettura del payload logico | GiB/s | 3,269 → 3,223 | 0.986× [0.986, 0.986] | 3,170 → 3,635 | 1.147× [1.147, 1.147] | 2,881 |
| Lettura logica con aperture e verifica | GiB/s | 2,499 → 2,459 | 0.984× [0.984, 0.984] | 2,415 → 2,775 | 1.149× [1.149, 1.149] | 2,111 |
| Scansione e materializzazione | ms | 305,939 → 310,267 | 1.014× [1.014, 1.014] | 315,499 → 275,136 | 0.872× [0.872, 0.872] | 347,053 |
| Aperture durante scansione | ms | 8,752 → 9,131 | 1.043× [1.043, 1.043] | 8,988 → 8,277 | 0.921× [0.921, 0.921] | 18,090 |
| Durata totale della scansione | ms | 400,172 → 406,598 | 1.016× [1.016, 1.016] | 414,083 → 360,384 | 0.870× [0.870, 0.870] | 473,776 |
| Preparazione | ms | 665,003 → 686,835 | 1.033× [1.033, 1.033] | 671,242 → 704,066 | 1.049× [1.049, 1.049] | 303,384 |
| Verifica dei risultati | ms | 83,186 → 84,780 | 1.019× [1.019, 1.019] | 87,120 → 75,074 | 0.862× [0.862, 0.862] | 94,549 |
| Durata totale del carico | s | 4,984 → 5,032 | 1.010× [1.010, 1.010] | 5,905 → 8,135 | 1.378× [1.378, 1.378] | 7,332 |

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
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,875 → 3,868 | 0.998× [0.998, 0.998] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,384 | 0.998× [0.998, 0.998] | 2,035 |
| Potenza media attribuita | W | 0,5524 → 0,5457 | 0.988× [0.988, 0.988] | 0,4658 → 0,3361 | 0.722× [0.722, 0.722] | 0,9951 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.635 → 1.585 | 0.969× [0.969, 0.969] | 2.042 → 2.059 | 1.008× [1.008, 1.008] | 3.921 |
| CPU totale per riga logica del carico | ns/riga | 431.676,15 → 432.921,39 | 1.003× [1.003, 1.003] | 428.139,28 → 417.154,30 | 0.974× [0.974, 0.974] | 720.437,62 |
| CPU di sistema | s | 2,201 → 2,212 | 1.005× [1.005, 1.005] | 2,168 → 2,096 | 0.967× [0.967, 0.967] | 5,154 |
| CPU totale | s | 3,536 → 3,546 | 1.003× [1.003, 1.003] | 3,507 → 3,417 | 0.974× [0.974, 0.974] | 5,902 |
| CPU utente | s | 1,335 → 1,335 | 1.000× [1.000, 1.000] | 1,340 → 1,321 | 0.986× [0.986, 0.986] | 0,748 |
| Occupazione CPU del processo | % | 70,95 → 70,48 | 0.993× [0.993, 0.993] | 59,39 → 42,01 | 0.707× [0.707, 0.707] | 80,50 |
| RSS corrente a fine telemetria | MiB | 56,312 → 56,453 | 1.002× [1.002, 1.002] | 56,328 → 56,641 | 1.006× [1.006, 1.006] | 46,391 |
| Byte letti attribuiti dal sistema | KiB | 100 → 0 | 0.000× [0.000, 0.000] | 16 → 0 | 0.000× [0.000, 0.000] | 56 |
| Velocità di lettura attribuita | KiB/s | 20,063 → 0 | 0.000× [0.000, 0.000] | 2,709 → 0 | 0.000× [0.000, 0.000] | 7,638 |
| Byte scritti attribuiti dal sistema | GiB | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,384 | 0.998× [0.998, 0.998] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 901,563 → 893,060 | 0.991× [0.991, 0.991] | 761,430 → 551,825 | 0.725× [0.725, 0.725] | 284,278 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,753 → 2,746 | 0.997× [0.997, 0.997] | 2,751 → 2,734 | 0.994× [0.994, 0.994] | 7,296 |
| Energia attribuita | J | 2,753 → 2,746 | 0.997× [0.997, 0.997] | 2,751 → 2,734 | 0.994× [0.994, 0.994] | 7,296 |
| Energia attribuita per riga logica del carico | nJ/riga | 336.076,28 → 335.186,41 | 0.997× [0.997, 0.997] | 335.775,08 → 333.799,13 | 0.994× [0.994, 0.994] | 890.632,35 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.260 → 3.267 | 1.002× [1.002, 1.002] | 3.261 → 3.279 | 1.006× [1.006, 1.006] | 2.914 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 7 |
| Picco RSS del processo a fine telemetria | MiB | 56,312 → 56,453 | 1.002× [1.002, 1.002] | 56,328 → 56,641 | 1.006× [1.006, 1.006] | 46,406 |
| Intervallo wall della telemetria | s | 4,984 → 5,032 | 1.010× [1.010, 1.010] | 5,905 → 8,135 | 1.378× [1.378, 1.378] | 7,332 |

## Campagne specifiche dedicate

Le campagne dedicate aggiungono 360 osservazioni accettate alle 355 di sistema; tutte le 715 osservazioni temporali sono state indipendentemente validate. I testimoni I/O nativi sono controlli separati.

[Dati grezzi cold writer](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/cold-writer-raw.jsonl) · [CSV cold writer](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/cold-writer-summary.csv) · [Ambiente cold writer](cold-writer-environment.json) · [Comandi cold writer](cold-writer-commands.jsonl)

## Prima preparazione a catalogo freddo e scritture raggruppate

Confronto appaiato sulle stesse modalità fisiche, con 5 ripetizioni, 64 aggiornamenti e oracoli
completi sulle celle e sulla riapertura. La prima tornata comprende esattamente il numero di
writer ammessi; la mediana delle tornate successive esclude quella preparazione iniziale.
Il throughput completo comprende la preparazione, la pubblicazione e il checkpoint.

| Righe | Writer | Modalità | Preparazione fredda max mediana (ms) | Preparazione calda P50 (µs) | Op/s | RSS picco (MiB) | Generazioni |
| ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 10000 | 1 | prior-ordinary | 82.362 | 171.958 | 73.78 | 10.000 | 64 |
| 10000 | 1 | candidate-ordinary | 2.316 | 184.250 | 75.44 | 10.031 | 64 |
| 10000 | 1 | prior-group-cow | 80.885 | 170.750 | 71.69 | 10.016 | 64 |
| 10000 | 1 | candidate-group-cow | 2.394 | 180.959 | 75.97 | 10.016 | 64 |
| 10000 | 1 | reference | 0.021 | 23.250 | 264.77 | 7.047 | — |
| 10000 | 8 | prior-ordinary | 81.372 | 387.750 | 69.15 | 11.172 | 64 |
| 10000 | 8 | candidate-ordinary | 2.469 | 439.167 | 73.44 | 11.219 | 64 |
| 10000 | 8 | prior-group-cow | 81.181 | 183.709 | 336.04 | 10.547 | 8 |
| 10000 | 8 | candidate-group-cow | 2.462 | 191.417 | 559.92 | 10.734 | 8 |
| 10000 | 8 | reference | 31.818 | 14013.709 | 235.40 | 7.719 | — |
| 100000 | 1 | prior-ordinary | 818.061 | 175.083 | 40.99 | 14.062 | 64 |
| 100000 | 1 | candidate-ordinary | 20.324 | 177.000 | 84.58 | 14.109 | 64 |
| 100000 | 1 | prior-group-cow | 817.340 | 108.250 | 42.77 | 14.047 | 64 |
| 100000 | 1 | candidate-group-cow | 20.280 | 178.750 | 80.88 | 14.094 | 64 |
| 100000 | 1 | reference | 0.021 | 12.625 | 261.59 | 8.812 | — |
| 100000 | 8 | prior-ordinary | 818.851 | 370.959 | 41.28 | 15.219 | 64 |
| 100000 | 8 | candidate-ordinary | 21.064 | 385.791 | 86.29 | 15.312 | 64 |
| 100000 | 8 | prior-group-cow | 818.365 | 190.625 | 69.91 | 14.688 | 8 |
| 100000 | 8 | candidate-group-cow | 20.378 | 181.667 | 544.31 | 14.781 | 8 |
| 100000 | 8 | reference | 29.729 | 11981.375 | 249.77 | 9.469 | — |

Le modalità ordinary e group-cow conservano lo stesso significato in entrambe le versioni.
La latenza di preparazione del riferimento comprende il suo gate di scrittura; la metrica di
throughput completo conserva i confini equivalenti. Lo stato di cache iniziale descrive un
catalogo appena aperto, senza pretendere di svuotare le cache del sistema operativo.
Le osservazioni grezze mantengono tutte le distribuzioni, gli esiti e la telemetria di processo.

## Reclamation incrementale per sottografo immutato

[CSV completo](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/reclamation-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/reclamation-raw.jsonl) · [Comandi](reclamation-commands.jsonl) · [Identità probe](reclamation-probe-identity.json)

Ogni coppia parte dalla copia byte per byte dello stesso file precedente, con 30 colonne. Il primo censimento recupera 255 pagine; una successiva INSERT disgiunta da 1 MiB consuma crediti, quindi il secondo censimento misura il riuso della prova completa di un sottografo. Tutte le celle e il payload sono verificati dopo riapertura, con file finale e WAL identici. Le metriche di I/O sono attribuite al processo, e il picco RSS include la storia del processo. Il riferimento è la stessa operazione sulla revisione precedente.

40 osservazioni native accettate. Le due fasi temporizzate sono distinte.

| Righe | Freddo prima (ms) | Freddo dopo (ms) | Dopo modifica prima (ms) | Dopo modifica dopo (ms) | Pagine recuperate nel secondo censimento |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 128 | 21,507 | 19,212 | 12,735 | 13,537 | 73 |
| 10,000 | 24,149 | 24,142 | 16,651 | 12,642 | 73 |
| 100,000 | 56,354 | 59,512 | 51,593 | 14,565 | 73 |
| 999,999 | 398,238 | 392,235 | 392,098 | 13,655 | 73 |

### 128 righe — Primo censimento a freddo

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 21,507 | 19,212 | 0,917 [0,872; 1,000] |
| CPU | ms | 3,245 | 3,281 | 1,006 [0,969; 1,095] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 8,023 | 8,023 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 10,156 | 10,156 | 1,000 [0,998; 1,002] |

### 128 righe — Censimento dopo modifica disgiunta

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 12,735 | 13,537 | 0,998 [0,990; 1,086] |
| CPU | ms | 2,087 | 2,174 | 1,033 [0,980; 1,065] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 2,332 | 2,332 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 18,078 | 18,125 | 1,002 [1,001; 1,003] |

### 10,000 righe — Primo censimento a freddo

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 24,149 | 24,142 | 0,980 [0,782; 1,070] |
| CPU | ms | 6,968 | 7,022 | 1,027 [0,900; 1,158] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 8,023 | 8,023 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 10,188 | 10,203 | 1,002 [1,002; 1,002] |

### 10,000 righe — Censimento dopo modifica disgiunta

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 16,651 | 12,642 | 0,760 [0,699; 0,805] |
| CPU | ms | 5,732 | 2,027 | 0,360 [0,335; 0,390] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 2,332 | 2,332 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 18,125 | 18,172 | 1,003 [1,002; 1,003] |

### 100,000 righe — Primo censimento a freddo

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 56,354 | 59,512 | 1,044 [0,947; 1,083] |
| CPU | ms | 40,697 | 40,628 | 0,997 [0,925; 1,048] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 8,023 | 8,023 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 10,188 | 10,203 | 1,002 [1,000; 1,003] |

### 100,000 righe — Censimento dopo modifica disgiunta

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 51,593 | 14,565 | 0,273 [0,259; 0,293] |
| CPU | ms | 39,507 | 2,068 | 0,051 [0,048; 0,057] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 2,332 | 2,332 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 18,125 | 18,172 | 1,003 [1,001; 1,003] |

### 999,999 righe — Primo censimento a freddo

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 398,238 | 392,235 | 0,987 [0,959; 1,023] |
| CPU | ms | 379,660 | 372,692 | 0,986 [0,954; 1,017] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 8,023 | 8,023 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 10,219 | 10,266 | 1,005 [1,002; 1,006] |

### 999,999 righe — Censimento dopo modifica disgiunta

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 392,098 | 13,655 | 0,035 [0,031; 0,041] |
| CPU | ms | 379,971 | 2,141 | 0,006 [0,006; 0,006] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 2,344 | 2,332 | 0,995 [0,995; 0,995] |
| Picco RSS processo | MiB | 18,156 | 18,250 | 1,005 [1,001; 1,007] |

## JOIN a tre relazioni con intermedi BIGINT nativi

Revisione precedente `4cf2405963b5f9bee1638f368d498d20704279dd`.
Manifesto candidato misurato `e09013a0a47f134c63c341ff4b1ebe2ed74ae6a97ca7031f5c4db53e9e0fe2a8`.

Le misure utilizzano copie esatte del database preparato e chiuso da un processo separato.
La query restituisce gli identificativi della relazione principale e due fattori delle
dimensioni, con ordinamento per identificativo. Il probe verifica ciascuna cella e
ciascuna etichetta attraverso una formula indipendente. Il profilo `nullable` contiene
un'espressione CASE di controllo che conserva la descrizione nullable del risultato
derivato. Gli altri profili proiettano direttamente colonne BIGINT nonnullable.

Ogni osservazione misura l'apertura, la prima query, due riscaldamenti verificati
e una serie di chiamate ripetute con gli stessi parametri. Il tempo di esecuzione
termina quando il risultato owning è disponibile. La verifica del risultato avviene
dopo il cronometro. Il picco RSS è quello dell'intero processo di query, che include
l'apertura e la validazione della risposta. Le scritture attribuite comprendono l'intera
sequenza di query e verifiche dopo l'apertura. I file di setup sono esclusi da questo
processo. Ogni profilo contiene cinque serie appaiate con ordine di esecuzione ruotato.

La mediana dei tempi warm di ciascuna serie precede la mediana delle cinque serie.
Minimo e massimo descrivono la dispersione delle mediane per serie. La velocità relativa
è la mediana dei rapporti appaiati precedente/candidato per la stessa rappresentazione.
Il riferimento usa il proprio adapter con preparazione nativa per ciascuna chiamata.

[Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/packed-join-raw.jsonl) · [Tabella numerica](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/packed-join-summary.csv) ·
[Comandi](packed-join-commands.jsonl) · [Ambiente e digest](packed-join-environment.json)

| Righe sorgente | Profilo | Revisione | Layout | Apertura µs | Prima query µs | Warm µs, mediana | Min–max µs | Picco RSS MiB | Crescita picco MiB | Scritture MiB | Accelerazione appaiata |
| ---: | --- | --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| 128 | narrow | prior | delta | 251.667 | 340.458 | 23.208 | 22.500–24.958 | 7.344 | 1.406 | 0.000 | — |
| 128 | narrow | candidate | delta | 252.584 | 321.583 | 15.833 | 15.458–20.542 | 7.406 | 1.406 | 0.000 | 1.424× |
| 128 | narrow | prior | consolidated | 244.250 | 433.167 | 22.500 | 22.333–23.250 | 7.578 | 1.641 | 0.000 | — |
| 128 | narrow | candidate | consolidated | 248.875 | 425.625 | 15.750 | 15.416–16.333 | 7.641 | 1.641 | 0.000 | 1.429× |
| 128 | narrow | reference | reference | 765.875 | 65.916 | 17.375 | 17.000–18.167 | 6.547 | 0.125 | 0.000 | — |
| 128 | nullable | prior | delta | 234.125 | 337.833 | 37.708 | 37.625–40.375 | 7.406 | 1.484 | 0.000 | — |
| 128 | nullable | candidate | delta | 243.959 | 357.750 | 33.625 | 33.250–34.958 | 7.594 | 1.578 | 0.000 | 1.123× |
| 128 | nullable | prior | consolidated | 233.500 | 452.708 | 38.084 | 37.375–40.000 | 7.703 | 1.781 | 0.000 | — |
| 128 | nullable | candidate | consolidated | 241.542 | 428.834 | 33.250 | 32.000–34.542 | 7.859 | 1.859 | 0.000 | 1.175× |
| 128 | nullable | reference | reference | 764.458 | 67.167 | 18.958 | 18.875–19.083 | 6.547 | 0.125 | 0.000 | — |
| 10000 | narrow | prior | delta | 258.000 | 1012.875 | 22.375 | 22.208–22.791 | 7.344 | 1.422 | 0.000 | — |
| 10000 | narrow | candidate | delta | 263.042 | 981.708 | 15.625 | 15.250–16.084 | 7.422 | 1.422 | 0.000 | 1.421× |
| 10000 | narrow | prior | consolidated | 257.000 | 1376.834 | 22.375 | 22.333–22.542 | 7.578 | 1.656 | 0.000 | — |
| 10000 | narrow | candidate | consolidated | 260.291 | 1341.625 | 15.500 | 15.333–15.791 | 7.641 | 1.641 | 0.000 | 1.451× |
| 10000 | narrow | reference | reference | 793.500 | 68.708 | 17.500 | 17.333–17.667 | 6.562 | 0.125 | 0.000 | — |
| 10000 | medium | prior | delta | 254.708 | 1327.750 | 886.625 | 873.500–893.292 | 7.703 | 1.781 | 0.000 | — |
| 10000 | medium | candidate | delta | 265.167 | 1202.291 | 808.084 | 801.500–813.375 | 7.719 | 1.703 | 0.000 | 1.091× |
| 10000 | medium | prior | consolidated | 264.417 | 1673.584 | 1126.791 | 1106.750–1146.209 | 7.875 | 1.953 | 0.000 | — |
| 10000 | medium | candidate | consolidated | 279.125 | 1558.750 | 1035.250 | 1022.750–1036.208 | 7.984 | 1.984 | 0.000 | 1.087× |
| 10000 | medium | reference | reference | 792.917 | 172.583 | 103.334 | 99.542–106.208 | 6.672 | 0.234 | 0.000 | — |
| 10000 | wide | prior | delta | 243.750 | 7882.459 | 7495.708 | 7243.625–7559.208 | 8.781 | 2.844 | 6.562 | — |
| 10000 | wide | candidate | delta | 268.042 | 5191.541 | 4508.875 | 4384.916–4614.375 | 8.812 | 2.797 | 4.297 | 1.650× |
| 10000 | wide | prior | consolidated | 235.917 | 8163.292 | 7549.167 | 7484.291–7699.708 | 8.922 | 3.000 | 6.562 | — |
| 10000 | wide | candidate | consolidated | 239.792 | 5451.542 | 4691.583 | 4657.709–4810.500 | 8.984 | 2.969 | 4.297 | 1.604× |
| 10000 | wide | reference | reference | 804.875 | 884.833 | 726.166 | 721.916–731.667 | 7.172 | 0.766 | 0.000 | — |
| 100000 | narrow | prior | delta | 264.667 | 6858.667 | 22.709 | 22.084–23.833 | 7.344 | 1.422 | 0.000 | — |
| 100000 | narrow | candidate | delta | 276.708 | 6788.584 | 15.625 | 15.417–16.209 | 7.422 | 1.406 | 0.000 | 1.445× |
| 100000 | narrow | prior | consolidated | 275.625 | 9789.667 | 22.417 | 21.917–22.709 | 7.578 | 1.641 | 0.000 | — |
| 100000 | narrow | candidate | consolidated | 282.375 | 9655.500 | 15.666 | 15.542–16.250 | 7.688 | 1.672 | 0.000 | 1.412× |
| 100000 | narrow | reference | reference | 806.042 | 66.334 | 17.625 | 17.250–17.917 | 6.547 | 0.125 | 0.000 | — |
| 100000 | wide | prior | delta | 272.708 | 14389.834 | 12826.250 | 12749.708–13305.833 | 8.719 | 2.797 | 5.250 | — |
| 100000 | wide | candidate | delta | 283.958 | 11649.208 | 10336.625 | 10053.417–10404.125 | 8.641 | 2.656 | 3.438 | 1.276× |
| 100000 | wide | prior | consolidated | 267.416 | 17330.041 | 15867.625 | 15448.000–16285.042 | 8.906 | 2.969 | 5.250 | — |
| 100000 | wide | candidate | consolidated | 286.333 | 14224.375 | 12599.584 | 12372.250–12908.625 | 8.859 | 2.859 | 3.438 | 1.243× |
| 100000 | wide | reference | reference | 812.500 | 895.833 | 726.334 | 709.875–742.709 | 7.172 | 0.750 | 0.000 | — |

Le osservazioni delimitano il beneficio del nuovo proprietario fisico e
dell'esecuzione tipizzata nelle forme ammesse. Il confronto integrato comprende
anche gli altri cambiamenti della stessa revisione. Il profilo a parametri ripetuti
mantiene distinti il riutilizzo del range verificato, la prima lettura e l'esecuzione
su intervalli più ampi. La pianificazione generale e il riordino delle JOIN rimangono
obblighi separati.

## Counted row-directory native UPDATE comparison

45 exact independently verified observations, 5 matched triplets per admitted row extent. Three nonnullable BIGINT columns. Five tombstones are established before timing. Each observation measures four point and four short-range variable-work UPDATEs on one warm owner. Each operation begins a transaction, executes its SQL, commits durably and performs an explicit checkpoint. The whole reopened relation is checked against an independent cell oracle in key windows of at most 100,000 rows outside the measured intervals. Process RSS includes the seed and timed phases; write and read bytes are attributed counters, and the main extent is a file size, not physical allocation.

Preparation and durable times are medians of the four operations in each observation. The table uses medians across the paired observations, with independent matched ratios and observed spread. The raw records retain each operation's exact timing, setup cost and process counters.

### 10,000 input rows, point

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 5.392 | 0.088 | 0.012 | 0.017 | 7.310 |
| durable_commit_checkpoint | ms | 12.195 | 10.864 | 11.968 | 0.938 | 0.908 |
| total | ms | 69.269 | 42.980 | 46.988 | 0.651 | 0.915 |
| main_growth | bytes | 393,216 | 393,216 | 0 | 1.000 | — |
| peak_rss | MiB | 9.953 | 10.031 | 7.047 | 1.008 | 1.420 |
| process_disk_writes | bytes | 2,621,440 | 606,208 | 114,688 | 0.231 | 5.286 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

### 10,000 input rows, range

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 7.089 | 0.190 | 0.014 | 0.027 | 13.805 |
| durable_commit_checkpoint | ms | 15.195 | 11.287 | 11.969 | 0.698 | 0.942 |
| total | ms | 89.900 | 44.942 | 47.016 | 0.504 | 0.957 |
| main_growth | bytes | 3,604,480 | 393,216 | 0 | 0.109 | — |
| peak_rss | MiB | 10.203 | 10.156 | 7.062 | 0.994 | 1.438 |
| process_disk_writes | bytes | 9,453,568 | 606,208 | 114,688 | 0.064 | 5.286 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

### 100,000 input rows, point

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 45.680 | 0.091 | 0.013 | 0.002 | 6.688 |
| durable_commit_checkpoint | ms | 12.940 | 11.425 | 11.976 | 0.878 | 0.952 |
| total | ms | 235.313 | 46.018 | 47.963 | 0.195 | 0.960 |
| main_growth | bytes | 393,216 | 393,216 | 0 | 1.000 | — |
| peak_rss | MiB | 14.031 | 14.109 | 8.766 | 1.004 | 1.609 |
| process_disk_writes | bytes | 22,495,232 | 622,592 | 114,688 | 0.028 | 5.429 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

### 100,000 input rows, range

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 64.034 | 0.174 | 0.015 | 0.003 | 11.628 |
| durable_commit_checkpoint | ms | 49.912 | 11.823 | 11.991 | 0.238 | 0.986 |
| total | ms | 450.763 | 47.870 | 48.010 | 0.106 | 0.997 |
| main_growth | bytes | 32,178,176 | 393,216 | 0 | 0.012 | — |
| peak_rss | MiB | 14.250 | 14.250 | 8.766 | 1.000 | 1.625 |
| process_disk_writes | bytes | 115,867,648 | 622,592 | 114,688 | 0.005 | 5.429 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

### 1,000,000 input rows, point

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 460.006 | 0.101 | 0.013 | 0.000 | 7.360 |
| durable_commit_checkpoint | ms | 15.096 | 10.979 | 11.920 | 0.751 | 0.917 |
| total | ms | 1,947.637 | 44.995 | 46.790 | 0.023 | 0.962 |
| main_growth | bytes | 458,752 | 458,752 | 0 | 1.000 | — |
| peak_rss | MiB | 14.234 | 14.281 | 9.359 | 1.003 | 1.519 |
| process_disk_writes | bytes | 220,692,480 | 737,280 | 114,688 | 0.003 | 6.429 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

### 1,000,000 input rows, range

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 636.942 | 0.220 | 0.018 | 0.000 | 12.678 |
| durable_commit_checkpoint | ms | 364.382 | 11.230 | 11.960 | 0.031 | 0.939 |
| total | ms | 3,986.541 | 45.922 | 48.013 | 0.012 | 0.957 |
| main_growth | bytes | 318,701,568 | 458,752 | 0 | 0.001 | — |
| peak_rss | MiB | 14.438 | 14.438 | 9.359 | 0.999 | 1.536 |
| process_disk_writes | bytes | 1,172,996,096 | 737,280 | 114,688 | 0.001 | 6.429 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

[Raw accepted records](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/rank-raw.jsonl) · [Complete paired statistics](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/rank-summary.csv) · [Commands](rank-commands.jsonl) · [Environment and binary digests](rank-environment.json).
