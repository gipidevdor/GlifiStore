# Qualificazione appaiata di concorrenza, commit e letture V3

355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `44b885394fc28fb303d2b00d9f654b9938e2e2eb`. Manifesto candidato `86ff91fc93eede87fb14e508849500ccdbb99b86996bfc824f88c236402b5d9f`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 452.234,40 → 447.813,44 | 1.000× [0.982, 1.004] | 366.609,01 → 362.568,81 | 0.989× [0.975, 1.007] | 363.048,15 |
| Lettura completata · P50 | µs | 18,167 → 18,208 | 1.005× [0.991, 1.012] | 25,042 → 25,083 | 1.003× [0.992, 1.007] | 15,334 |
| Lettura completata · P99 | µs | 55,708 → 56,459 | 1.008× [0.968, 1.026] | 84,459 → 93,791 | 1.110× [1.068, 1.170] | 79,792 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 704,43 → 701,70 | 0.996× [0.983, 1.015] | 745,22 → 732,31 | 0.979× [0.978, 1.002] | 615,06 |
| Picco RSS del processo a fine telemetria | MiB | 11,062 → 11,156 | 1.006× [1.004, 1.014] | 12,422 → 12,594 | 1.014× [1.008, 1.015] | 8,172 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 91,31 → 91,28 | 1.000× [0.984, 1.003] | 90,27 → 92,61 | 1.026× [0.986, 1.126] | 250,23 |
| Operazioni completate, checkpoint finale incluso | op/s | 730,49 → 730,26 | 1.000× [0.984, 1.003] | 722,18 → 740,86 | 1.026× [0.986, 1.126] | 2.001,88 |
| Letture completate | op/s | 639,18 → 638,98 | 1.000× [0.984, 1.003] | 631,90 → 648,25 | 1.026× [0.986, 1.126] | 1.795,53 |
| Scrittura completata · P95 | ms | 12,007 → 11,994 | 0.999× [0.924, 1.009] | 12,122 → 11,054 | 0.989× [0.857, 0.997] | 4,039 |
| Lettura completata · P99 | µs | 327,375 → 344,875 | 1.053× [0.738, 1.068] | 458,208 → 426,750 | 0.959× [0.694, 1.024] | 110,417 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 10,62 → 10,90 | 1.017× [0.969, 1.027] | 11,16 → 8,88 | 0.808× [0.733, 1.001] | 7,10 |
| Picco RSS del processo a fine telemetria | MiB | 10,812 → 10,906 | 1.009× [1.006, 1.013] | 12,016 → 12,156 | 1.012× [0.996, 1.017] | 7,781 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 351.289,0 → 357.604,3 | 1.018× [0.993, 1.030] | 350.235,9 → 357.346,4 | 1.011× [0.992, 1.023] | 313.203,8 |
| Commit e checkpoint | ms | 565,312 → 577,641 | 1.022× [0.973, 1.029] | 585,811 → 594,486 | 1.015× [0.988, 1.072] | 114,163 |
| Righe durevoli | righe/s | 291.479,5 → 296.381,7 | 1.020× [0.989, 1.021] | 291.868,9 → 295.046,5 | 1.011× [0.982, 1.016] | 302.627,6 |
| Righe, tutte le fasi previste | righe/s | 291.479,5 → 296.381,7 | 1.020× [0.989, 1.021] | 218.091,9 → 219.771,2 | 1.007× [1.000, 1.011] | 302.627,6 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,500 → 240,500 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,941 | 1.000× [1.000, 1.000] | 5,632 → 5,632 | 1.000× [1.000, 1.012] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 14,906 → 15 | 1.007× [0.997, 1.009] | 15,562 → 15,594 | 1.005× [0.998, 1.009] | 11,891 |
| Riapertura | µs | 380,333 → 374,458 | 0.985× [0.798, 1.171] | 381,208 → 330,416 | 0.867× [0.835, 0.970] | 952,334 |
| SUM filtrata · prima chiamata | ms | 84,118 → 82,829 | 0.978× [0.915, 1.046] | 78,101 → 75,197 | 0.950× [0.928, 1.041] | 59,850 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 169,958 → 164,792 | 0.960× [0.875, 1.306] | 365,125 → 316,750 | 0.922× [0.868, 0.970] | 164,666 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,209 → 2,250 | 1.019× [0.825, 1.077] | 2,167 → 2,209 | 1.040× [0.768, 1.115] | 21,459 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 10,590 → 10,257 | 0.999× [0.969, 1.053] | 13,004 → 12,997 | 0.996× [0.971, 1.019] | 11,111 |
| Ordinamento non indicizzato · P50 | ms | 22,860 → 22,927 | 1.010× [1.002, 1.017] | 25,216 → 25,203 | 0.998× [0.997, 1.013] | 33,852 |
| JOIN e aggregazione · P50 | ms | 19,944 → 19,586 | 0.979× [0.974, 1.000] | 22,139 → 22,363 | 1.010× [1.007, 1.021] | 23,627 |
| JOIN di tre tabelle · P50 | µs | 81,042 → 85,917 | 1.059× [0.913, 1.173] | 122,375 → 120,583 | 0.960× [0.943, 0.985] | 48,250 |
| Funzione finestra di rango · P50 | µs | 96,250 → 100,833 | 1.048× [0.954, 1.089] | 125,125 → 129,750 | 1.039× [1.029, 1.053] | 135,833 |
| Picco RSS del processo a fine telemetria | MiB | 37,281 → 37,438 | 1.004× [1.003, 1.300] | 37,594 → 37,703 | 1.003× [1.002, 1.004] | 26,547 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 4,562 → 4,532 | 0.993× [0.993, 0.993] | 4,896 → 7,323 | 1.496× [1.496, 1.496] | 6,730 |
| Durata totale della scansione | ms | 401,729 → 400,451 | 0.997× [0.997, 0.997] | 396,080 → 399,082 | 1.008× [1.008, 1.008] | 426,773 |
| Lettura logica con aperture e verifica | GiB/s | 2,489 → 2,497 | 1.003× [1.003, 1.003] | 2,525 → 2,506 | 0.992× [0.992, 0.992] | 2,343 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,133 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,384 | 0.999× [0.999, 0.999] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 56,609 → 56,562 | 0.999× [0.999, 0.999] | 56,469 → 56,484 | 1.000× [1.000, 1.000] | 45,703 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,718 → 2,733 | 1.006× [1.006, 1.006] | 2,730 → 2,741 | 1.004× [1.004, 1.004] | 7,217 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,542 |
| Operazioni completate (totale) | op/s | 138.359,68 → 139.807,97 | 1.011× [1.010, 1.388] | 80.932,62 → 80.460,99 | 0.994× [0.984, 1.006] | 246.450,06 |
| Letture completate | op/s | 138.359,68 → 139.807,97 | 1.011× [1.010, 1.388] | 80.932,62 → 80.460,99 | 0.994× [0.984, 1.006] | 246.450,06 |
| Lettura completata · frequenza di servizio | op/s | 142.628,40 → 144.154,70 | 1.013× [1.011, 1.381] | 82.358,15 → 81.864,36 | 0.994× [0.986, 1.008] | 262.003,55 |
| Preparazione | ms | 28,965 → 29,694 | 0.992× [0.892, 1.064] | 48,402 → 45,134 | 0.932× [0.930, 0.961] | 18,998 |
| Durata totale del carico | ms | 1,850 → 1,831 | 0.989× [0.720, 0.990] | 3,163 → 3,182 | 1.006× [0.994, 1.016] | 1,039 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 11,458 → 11,333 | 0.989× [0.726, 0.996] | 20,437 → 19,479 | 0.953× [0.927, 1.032] | 3,667 |
| Lettura completata · P95 | µs | 14,125 → 14,292 | 0.991× [0.650, 1.045] | 25,541 → 26,333 | 1.031× [1.002, 1.038] | 4,125 |
| Lettura completata · P99 | µs | 28,958 → 22 | 0.756× [0.685, 1.058] | 39,125 → 39,708 | 1.015× [1.014, 1.019] | 6,917 |
| Lettura completata · minimo dei campioni | µs | 0,958 → 0,916 | 0.956× [0.550, 1.000] | 0,875 → 0,916 | 1.000× [0.956, 1.048] | 3,459 |
| Lettura completata · massimo dei campioni | µs | 37,917 → 34,459 | 0.983× [0.900, 1.086] | 69,500 → 68,209 | 0.957× [0.947, 1.048] | 21,334 |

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
| Picco RSS | MiB | 9,453 → 9,578 | 1.010× [1.007, 1.017] | 9,906 → 10,016 | 1.011× [1.006, 1.013] | 6,891 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1057 → 1,1142 | 1.010× [1.006, 4.075] | 1,0957 → 1,1041 | 1.006× [0.998, 1.047] | 1,3850 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1 → 2 | 2.000× [0.667, 2.000] | 2 → 2 | 1.000× [1.000, 1.000] | 1 |
| CPU di sistema | µs | 426 → 413 | 0.944× [0.640, 1.043] | 326 → 340 | 1.046× [0.956, 1.049] | 329 |
| CPU totale | ms | 1,876 → 1,857 | 0.985× [0.717, 0.990] | 3,185 → 3,211 | 1.008× [0.995, 1.013] | 1,073 |
| CPU utente | ms | 1,479 → 1,445 | 0.976× [0.746, 0.997] | 2,860 → 2,875 | 1.004× [0.989, 1.020] | 0,735 |
| Occupazione CPU del processo | % | 101,74 → 101,42 | 0.995× [0.995, 1.001] | 100,79 → 100,86 | 1.001× [0.997, 1.002] | 103,09 |
| RSS corrente a fine telemetria | MiB | 9,359 → 9,500 | 1.012× [1.008, 1.018] | 9,797 → 9,906 | 1.011× [1.006, 1.013] | 6,859 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 2,042 → 2,032 | 0.999× [0.995, 2.936] | 3,468 → 3,515 | 1.014× [1.000, 1.053] | 1,412 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 17 → 17 | 1.000× [0.762, 1.059] | 23 → 24 | 1.043× [0.960, 1.143] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,453 → 9,578 | 1.010× [1.007, 1.017] | 9,906 → 10,016 | 1.011× [1.006, 1.013] | 6,891 |
| Intervallo wall della telemetria | ms | 1,850 → 1,831 | 0.989× [0.720, 0.990] | 3,163 → 3,182 | 1.006× [0.994, 1.016] | 1,039 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,750 |
| Operazioni completate (totale) | op/s | 240.690,97 → 246.593,45 | 1.025× [0.995, 1.049] | 154.788,00 → 153.923,21 | 0.995× [0.974, 0.997] | 324.641,36 |
| Letture completate | op/s | 240.690,97 → 246.593,45 | 1.025× [0.995, 1.049] | 154.788,00 → 153.923,21 | 0.995× [0.974, 0.997] | 324.641,36 |
| Lettura completata · frequenza di servizio | op/s | 123.587,26 → 127.443,71 | 1.031× [1.005, 1.048] | 78.714,32 → 78.583,93 | 1.000× [0.984, 1.002] | 175.364,51 |
| Preparazione | ms | 30,198 → 29,248 | 0.990× [0.916, 1.024] | 48,081 → 46,999 | 0.968× [0.955, 0.993] | 18,778 |
| Durata totale del carico | ms | 2,127 → 2,076 | 0.976× [0.954, 1.005] | 3,308 → 3,326 | 1.005× [1.003, 1.027] | 1,577 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 12,542 → 12,458 | 0.990× [0.987, 0.995] | 21,208 → 21,354 | 1.007× [0.999, 1.024] | 4,209 |
| Lettura completata · P95 | µs | 16,667 → 15,583 | 0.930× [0.923, 0.992] | 26 → 26,250 | 0.998× [0.990, 1.018] | 11,917 |
| Lettura completata · P99 | µs | 25,916 → 24,583 | 0.949× [0.898, 1.092] | 49 → 41,417 | 0.864× [0.845, 0.919] | 16,625 |
| Lettura completata · minimo dei campioni | µs | 1 → 0,958 | 0.958× [0.917, 0.958] | 0,958 → 0,916 | 0.956× [0.916, 0.956] | 2,291 |
| Lettura completata · massimo dei campioni | µs | 77,125 → 78,084 | 1.008× [0.939, 1.035] | 111,583 → 116,500 | 1.015× [0.945, 1.079] | 32,291 |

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
| Picco RSS | MiB | 9,672 → 9,797 | 1.013× [1.002, 1.016] | 10,203 → 10,359 | 1.015× [1.014, 1.018] | 7,031 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 2,0275 → 2,0196 | 0.996× [0.972, 1.358] | 1,4928 → 2,0704 | 1.027× [0.828, 1.887] | 2,1178 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 7 → 6 | 0.714× [0.500, 1.400] | 7 → 6 | 0.857× [0.714, 1.200] | 111 |
| CPU di sistema | ms | 1,082 → 1,035 | 0.957× [0.947, 0.975] | 0,732 → 0,751 | 1.026× [0.993, 1.050] | 1,036 |
| CPU totale | ms | 4,244 → 4,148 | 0.978× [0.957, 0.998] | 6,622 → 6,657 | 1.004× [0.998, 1.016] | 2,901 |
| CPU utente | ms | 3,167 → 3,102 | 0.979× [0.957, 1.015] | 5,898 → 5,906 | 1.001× [0.999, 1.012] | 1,858 |
| Occupazione CPU del processo | % | 199,51 → 199,83 | 1.002× [0.993, 1.003] | 199,96 → 198,88 | 0.993× [0.990, 1.001] | 183,94 |
| RSS corrente a fine telemetria | MiB | 9,469 → 9,609 | 1.015× [1.003, 1.018] | 9,984 → 10,141 | 1.016× [1.014, 1.019] | 6,984 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,282 → 4,182 | 0.977× [0.950, 1.325] | 4,928 → 6,881 | 1.030× [0.850, 1.896] | 3,285 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 30 → 28 | 0.935× [0.900, 0.966] | 41 → 43 | 1.049× [1.024, 1.122] | 9 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,672 → 9,797 | 1.013× [1.002, 1.016] | 10,203 → 10,359 | 1.015× [1.014, 1.018] | 7,031 |
| Intervallo wall della telemetria | ms | 2,127 → 2,076 | 0.976× [0.954, 1.005] | 3,308 → 3,326 | 1.005× [1.003, 1.027] | 1,577 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 15,750 |
| Operazioni completate (totale) | op/s | 427.416,07 → 430.757,25 | 1.003× [0.954, 1.009] | 286.858,12 → 283.725,28 | 0.989× [0.977, 1.001] | 418.058,84 |
| Letture completate | op/s | 427.416,07 → 430.757,25 | 1.003× [0.954, 1.009] | 286.858,12 → 283.725,28 | 0.989× [0.977, 1.001] | 418.058,84 |
| Lettura completata · frequenza di servizio | op/s | 111.454,78 → 112.653,04 | 1.007× [0.978, 1.013] | 74.135,53 → 73.578,72 | 0.995× [0.991, 0.997] | 112.795,84 |
| Preparazione | ms | 27,654 → 28,011 | 1.006× [0.996, 1.094] | 43,060 → 43,845 | 1.018× [0.980, 1.041] | 17,971 |
| Durata totale del carico | ms | 2,396 → 2,377 | 0.997× [0.991, 1.049] | 3,570 → 3,609 | 1.011× [0.999, 1.024] | 2,449 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 13,583 → 13,583 | 1.003× [0.997, 1.009] | 22,042 → 22,020 | 1.002× [0.997, 1.002] | 6,792 |
| Lettura completata · P95 | µs | 18,875 → 18,250 | 0.967× [0.931, 1.004] | 27,375 → 27,208 | 1.002× [0.994, 1.018] | 21,334 |
| Lettura completata · P99 | µs | 32,250 → 33,291 | 1.033× [0.957, 1.039] | 62,125 → 62,792 | 0.978× [0.962, 1.011] | 29,291 |
| Lettura completata · minimo dei campioni | µs | 1 → 0,958 | 0.958× [0.852, 1.041] | 1,041 → 1 | 1.000× [0.921, 1.041] | 2,333 |
| Lettura completata · massimo dei campioni | µs | 86 → 82,875 | 1.008× [0.933, 1.694] | 119,084 → 119,250 | 0.984× [0.974, 1.063] | 49,542 |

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
| Picco RSS | MiB | 10,125 → 10,234 | 1.011× [1.009, 1.015] | 10,906 → 11,047 | 1.010× [1.007, 1.013] | 7,453 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,8746 → 3,9195 | 1.006× [0.939, 1.012] | 4,1074 → 4,0923 | 0.996× [0.989, 1.005] | 3,0961 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 41 → 30 | 0.750× [0.732, 1.019] | 16 → 20 | 0.875× [0.688, 1.538] | 628 |
| CPU di sistema | ms | 2,467 → 2,496 | 1.012× [0.999, 1.015] | 1,608 → 1,638 | 1.024× [0.998, 1.049] | 3,528 |
| CPU totale | ms | 9,383 → 9,292 | 0.999× [0.987, 1.024] | 14,032 → 14,159 | 1.005× [1.004, 1.012] | 7,710 |
| CPU utente | ms | 6,926 → 6,796 | 0.994× [0.977, 1.035] | 12,470 → 12,554 | 1.003× [0.999, 1.013] | 4,182 |
| Occupazione CPU del processo | % | 390,61 → 389,45 | 0.990× [0.977, 1.008] | 393,09 → 390,48 | 0.993× [0.988, 1.007] | 314,77 |
| RSS corrente a fine telemetria | MiB | 9,703 → 9,828 | 1.013× [1.011, 1.018] | 10,469 → 10,609 | 1.010× [1.007, 1.013] | 7,391 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,242 → 9,315 | 0.997× [0.985, 1.008] | 14,695 → 14,880 | 1.007× [1.003, 1.013] | 7,584 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 53 → 54 | 1.038× [1.000, 1.055] | 83 → 82 | 0.988× [0.943, 1.024] | 22 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,125 → 10,234 | 1.011× [1.009, 1.015] | 10,906 → 11,047 | 1.010× [1.007, 1.013] | 7,453 |
| Intervallo wall della telemetria | ms | 2,396 → 2,377 | 0.997× [0.991, 1.049] | 3,570 → 3,609 | 1.011× [0.999, 1.024] | 2,449 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,125 |
| Operazioni completate (totale) | op/s | 452.234,40 → 447.813,44 | 1.000× [0.982, 1.004] | 366.609,01 → 362.568,81 | 0.989× [0.975, 1.007] | 363.048,15 |
| Letture completate | op/s | 452.234,40 → 447.813,44 | 1.000× [0.982, 1.004] | 366.609,01 → 362.568,81 | 0.989× [0.975, 1.007] | 363.048,15 |
| Lettura completata · frequenza di servizio | op/s | 59.009,40 → 59.546,59 | 1.006× [0.976, 1.009] | 48.348,12 → 48.032,04 | 0.989× [0.986, 1.020] | 48.241,98 |
| Preparazione | ms | 27,693 → 28,009 | 1.025× [0.916, 1.085] | 45,697 → 42,886 | 0.938× [0.918, 1.012] | 18,353 |
| Durata totale del carico | ms | 4,529 → 4,573 | 1.000× [0.996, 1.019] | 5,586 → 5,649 | 1.011× [0.993, 1.026] | 5,641 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 18,167 → 18,208 | 1.005× [0.991, 1.012] | 25,042 → 25,083 | 1.003× [0.992, 1.007] | 15,334 |
| Lettura completata · P95 | µs | 38,375 → 39 | 1.031× [1.003, 1.049] | 47,208 → 47 | 0.987× [0.972, 1.018] | 58,667 |
| Lettura completata · P99 | µs | 55,708 → 56,459 | 1.008× [0.968, 1.026] | 84,459 → 93,791 | 1.110× [1.068, 1.170] | 79,792 |
| Lettura completata · minimo dei campioni | µs | 1,042 → 1,042 | 0.960× [0.807, 1.201] | 1,084 → 1 | 0.923× [0.828, 1.000] | 2,209 |
| Lettura completata · massimo dei campioni | µs | 182,208 → 187,041 | 1.027× [0.855, 1.078] | 237,833 → 212,375 | 0.911× [0.891, 1.027] | 129,709 |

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
| Picco RSS | MiB | 11,062 → 11,156 | 1.006× [1.004, 1.014] | 12,422 → 12,594 | 1.014× [1.008, 1.015] | 8,172 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,3872 → 4,3676 | 1.002× [0.986, 1.008] | 5,0212 → 4,9602 | 0.985× [0.983, 1.007] | 3,2961 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 841 → 794 | 0.972× [0.944, 1.162] | 456 → 486 | 1.099× [0.938, 1.110] | 1.775 |
| CPU di sistema | ms | 12,442 → 12,262 | 0.986× [0.984, 1.001] | 8,919 → 8,860 | 0.993× [0.952, 1.030] | 22,714 |
| CPU totale | ms | 32,285 → 32,091 | 1.001× [0.993, 1.015] | 41,266 → 41,479 | 1.004× [0.971, 1.013] | 34,793 |
| CPU utente | ms | 19,741 → 19,845 | 1.013× [0.997, 1.024] | 32,425 → 32,596 | 0.997× [0.976, 1.018] | 12,157 |
| Occupazione CPU del processo | % | 704,43 → 701,70 | 0.996× [0.983, 1.015] | 745,22 → 732,31 | 0.979× [0.978, 1.002] | 615,06 |
| RSS corrente a fine telemetria | MiB | 10,203 → 10,312 | 1.008× [1.005, 1.017] | 11,547 → 11,719 | 1.015× [1.008, 1.016] | 8,016 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,997 → 19,975 | 1.005× [0.999, 1.008] | 27,665 → 27,945 | 1.010× [0.976, 1.018] | 18,594 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 116 → 114 | 0.974× [0.966, 1.018] | 178 → 183 | 1.028× [1.016, 1.040] | 45 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,062 → 11,156 | 1.006× [1.004, 1.014] | 12,422 → 12,594 | 1.014× [1.008, 1.015] | 8,172 |
| Intervallo wall della telemetria | ms | 4,529 → 4,573 | 1.000× [0.996, 1.019] | 5,586 → 5,649 | 1.011× [0.993, 1.026] | 5,641 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,081 |
| Operazioni completate (totale) | op/s | 168,65 → 169,04 | 0.982× [0.968, 1.070] | 170,92 → 174,12 | 1.019× [0.984, 1.075] | 517,40 |
| Operazioni completate, checkpoint finale incluso | op/s | 168,65 → 169,04 | 0.982× [0.968, 1.070] | 170,92 → 174,12 | 1.019× [0.984, 1.075] | 500,68 |
| Scritture completate, checkpoint finale incluso | op/s | 84,33 → 84,52 | 0.982× [0.968, 1.070] | 85,46 → 87,06 | 1.019× [0.984, 1.075] | 250,34 |
| Letture completate | op/s | 84,33 → 84,52 | 0.982× [0.968, 1.070] | 85,46 → 87,06 | 1.019× [0.984, 1.075] | 258,70 |
| Lettura completata · frequenza di servizio | op/s | 52.127,88 → 54.425,84 | 1.011× [1.010, 1.167] | 35.601,68 → 35.676,30 | 1.026× [1.002, 1.095] | 178.894,88 |
| Preparazione | ms | 30,890 → 30,272 | 0.980× [0.895, 1.123] | 49,738 → 48,570 | 0.977× [0.919, 1.012] | 19,373 |
| Durata totale del carico | ms | 379,481 → 378,603 | 1.018× [0.935, 1.033] | 374,444 → 367,553 | 0.982× [0.931, 1.016] | 123,696 |
| Scritture completate | op/s | 84,33 → 84,52 | 0.982× [0.968, 1.070] | 85,46 → 87,06 | 1.019× [0.984, 1.075] | 258,70 |
| Scrittura completata · frequenza di servizio | op/s | 84,34 → 84,54 | 0.982× [0.968, 1.070] | 85,48 → 87,08 | 1.019× [0.984, 1.075] | 258,85 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 13,938 → 11,958 | 0.885× [0.733, 1.016] | 24,916 → 25,124 | 1.008× [0.986, 1.023] | 4,146 |
| Lettura completata · P95 | µs | 92,708 → 79,667 | 1.052× [0.841, 1.058] | 123,917 → 120,083 | 0.950× [0.906, 1.019] | 10,334 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 1,041 | 0.833× [0.742, 1.087] | 1,208 → 1,166 | 0.965× [0.649, 0.965] | 3,666 |
| Lettura completata · massimo dei campioni | µs | 258,250 → 238 | 0.840× [0.806, 1.096] | 295,792 → 300,833 | 0.949× [0.860, 1.023] | 35,292 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,850 → 11,009 | 0.957× [0.927, 1.008] | 11,968 → 11,676 | 0.976× [0.918, 1.003] | 3,945 |
| Scrittura completata · P95 | ms | 13,016 → 12,110 | 0.939× [0.924, 1.011] | 12,937 → 12,900 | 1.000× [0.922, 1.002] | 4,163 |
| Scrittura completata · minimo dei campioni | ms | 10,164 → 9,950 | 0.976× [0.915, 0.997] | 10,143 → 10,062 | 0.981× [0.917, 1.004] | 2,973 |
| Scrittura completata · massimo dei campioni | ms | 16,877 → 18,979 | 1.117× [0.824, 3.027] | 13,025 → 13,912 | 1.068× [0.926, 1.083] | 6,849 |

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
| Picco RSS | MiB | 10,031 → 10,172 | 1.016× [1.008, 1.017] | 10,438 → 10,562 | 1.012× [1.007, 1.018] | 6,969 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0141 → 0,0148 | 1.447× [0.628, 1.479] | 0,0123 → 0,0117 | 0.907× [0.853, 1.849] | 0,0137 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 437 → 442 | 1.000× [0.991, 1.014] | 442 → 442 | 1.002× [0.986, 1.005] | 139 |
| CPU di sistema | ms | 20,161 → 20,113 | 1.078× [0.913, 1.260] | 21,754 → 21,306 | 0.997× [0.865, 1.020] | 5,177 |
| CPU totale | ms | 31,649 → 31,591 | 1.034× [0.915, 1.258] | 33,792 → 33,852 | 1.001× [0.880, 1.042] | 6,080 |
| CPU utente | ms | 11,488 → 11,478 | 0.955× [0.919, 1.254] | 12,038 → 12,546 | 1.009× [0.908, 1.081] | 0,903 |
| Occupazione CPU del processo | % | 8,34 → 8,34 | 1.015× [0.979, 1.218] | 9,03 → 9,05 | 0.986× [0.897, 1.119] | 4,84 |
| RSS corrente a fine telemetria | MiB | 9,859 → 10 | 1.016× [1.008, 1.017] | 10,266 → 10,391 | 1.012× [1.008, 1.018] | 6,922 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,188 → 12,216 | 0.982× [0.968, 1.070] | 12,352 → 12,583 | 1.019× [0.984, 1.075] | 3,568 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,340 → 5,927 | 1.353× [0.648, 1.505] | 4,616 → 4,255 | 0.922× [0.794, 1.815] | 1,692 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 56 → 59 | 1.054× [0.949, 1.109] | 62 → 60 | 0.968× [0.908, 1.143] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,031 → 10,172 | 1.016× [1.008, 1.017] | 10,438 → 10,562 | 1.012× [1.007, 1.018] | 6,969 |
| Intervallo wall della telemetria | ms | 379,481 → 378,603 | 1.018× [0.935, 1.033] | 374,444 → 367,553 | 0.982× [0.931, 1.016] | 123,696 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,131 |
| Operazioni completate (totale) | op/s | 354,12 → 343,63 | 0.967× [0.960, 1.049] | 349,28 → 362,09 | 1.034× [0.949, 1.037] | 1.036,77 |
| Operazioni completate, checkpoint finale incluso | op/s | 354,12 → 343,63 | 0.967× [0.960, 1.049] | 349,28 → 362,09 | 1.034× [0.949, 1.037] | 1.011,12 |
| Scritture completate, checkpoint finale incluso | op/s | 88,53 → 85,91 | 0.967× [0.960, 1.049] | 87,32 → 90,52 | 1.034× [0.949, 1.037] | 252,78 |
| Letture completate | op/s | 265,59 → 257,72 | 0.967× [0.960, 1.049] | 261,96 → 271,57 | 1.034× [0.949, 1.037] | 777,58 |
| Lettura completata · frequenza di servizio | op/s | 53.382,68 → 55.300,91 | 0.998× [0.750, 1.401] | 32.823,31 → 36.591,06 | 1.005× [0.916, 1.379] | 86.176,17 |
| Preparazione | ms | 30,320 → 28,966 | 1.019× [0.914, 1.082] | 45,968 → 48,735 | 1.060× [0.892, 1.090] | 20,411 |
| Durata totale del carico | ms | 361,461 → 372,491 | 1.034× [0.954, 1.042] | 366,470 → 353,500 | 0.967× [0.965, 1.054] | 123,460 |
| Scritture completate | op/s | 88,53 → 85,91 | 0.967× [0.960, 1.049] | 87,32 → 90,52 | 1.034× [0.949, 1.037] | 259,19 |
| Scrittura completata · frequenza di servizio | op/s | 88,55 → 85,93 | 0.967× [0.960, 1.049] | 87,34 → 90,54 | 1.034× [0.949, 1.037] | 259,39 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 13,833 → 13,416 | 0.992× [0.724, 1.336] | 25,688 → 22,396 | 0.978× [0.735, 1.007] | 7,896 |
| Lettura completata · P95 | µs | 88,083 → 86,708 | 1.195× [0.746, 1.309] | 137,958 → 123 | 1.002× [0.680, 1.029] | 31,584 |
| Lettura completata · minimo dei campioni | µs | 1,084 → 1 | 1.000× [0.658, 1.384] | 1,167 → 1,083 | 0.858× [0.765, 0.928] | 2,875 |
| Lettura completata · massimo dei campioni | µs | 246,292 → 236,084 | 0.984× [0.752, 1.269] | 344,667 → 304,375 | 1.082× [0.737, 1.196] | 45,125 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,084 → 11,883 | 1.003× [0.990, 1.082] | 11,215 → 10,995 | 0.977× [0.929, 1.093] | 3,974 |
| Scrittura completata · P95 | ms | 12,020 → 12,921 | 1.008× [0.691, 1.075] | 12,072 → 12,028 | 0.996× [0.925, 1.068] | 4,210 |
| Scrittura completata · minimo dei campioni | ms | 9,978 → 10,075 | 1.004× [0.941, 1.015] | 9,942 → 9,964 | 1.003× [0.913, 1.006] | 3,038 |
| Scrittura completata · massimo dei campioni | ms | 12,966 → 12,956 | 0.998× [0.687, 1.494] | 12,087 → 12,903 | 1.007× [0.991, 1.086] | 7,251 |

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
| Picco RSS | MiB | 10,219 → 10,359 | 1.014× [1.011, 1.015] | 10,844 → 11,016 | 1.019× [1.000, 1.105] | 7,234 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0154 → 0,0151 | 0.982× [0.918, 1.210] | 0,0257 → 0,0175 | 0.852× [0.583, 0.904] | 0,0209 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 452 → 450 | 1.007× [0.996, 1.009] | 444 → 451 | 1.023× [0.984, 1.027] | 195 |
| CPU di sistema | ms | 21,071 → 20,860 | 0.990× [0.967, 1.093] | 19,444 → 21,250 | 1.083× [1.007, 1.178] | 5,705 |
| CPU totale | ms | 33,368 → 33,495 | 1.004× [0.971, 1.079] | 29,976 → 34,423 | 1.096× [0.982, 1.242] | 7,101 |
| CPU utente | ms | 12,297 → 12,635 | 1.027× [0.978, 1.058] | 11,682 → 13,173 | 1.117× [0.945, 1.362] | 1,336 |
| Occupazione CPU del processo | % | 9,02 → 8,90 | 1.018× [0.964, 1.044] | 8,47 → 9,60 | 1.133× [1.018, 1.179] | 5,76 |
| RSS corrente a fine telemetria | MiB | 10,016 → 10,156 | 1.014× [1.011, 1.016] | 10,641 → 10,812 | 1.019× [1.000, 1.095] | 7,141 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,795 → 12,416 | 0.967× [0.960, 1.049] | 12,620 → 13,083 | 1.034× [0.949, 1.037] | 3,575 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,569 → 5,696 | 1.023× [0.949, 1.154] | 8,610 → 6,277 | 0.824× [0.614, 0.872] | 2,498 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 83 → 82 | 0.965× [0.916, 1.091] | 98 → 93 | 0.949× [0.845, 1.010] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,219 → 10,359 | 1.014× [1.011, 1.015] | 10,844 → 11,016 | 1.019× [1.000, 1.105] | 7,234 |
| Intervallo wall della telemetria | ms | 361,461 → 372,491 | 1.034× [0.954, 1.042] | 366,470 → 353,500 | 0.967× [0.965, 1.054] | 123,460 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,078 |
| Operazioni completate (totale) | op/s | 730,49 → 730,26 | 1.000× [0.984, 1.003] | 722,18 → 740,86 | 1.026× [0.986, 1.126] | 2.052,03 |
| Operazioni completate, checkpoint finale incluso | op/s | 730,49 → 730,26 | 1.000× [0.984, 1.003] | 722,18 → 740,86 | 1.026× [0.986, 1.126] | 2.001,88 |
| Scritture completate, checkpoint finale incluso | op/s | 91,31 → 91,28 | 1.000× [0.984, 1.003] | 90,27 → 92,61 | 1.026× [0.986, 1.126] | 250,23 |
| Letture completate | op/s | 639,18 → 638,98 | 1.000× [0.984, 1.003] | 631,90 → 648,25 | 1.026× [0.986, 1.126] | 1.795,53 |
| Lettura completata · frequenza di servizio | op/s | 29.600,10 → 28.328,59 | 0.957× [0.926, 1.073] | 21.949,93 → 23.762,17 | 1.004× [0.991, 1.266] | 42.255,24 |
| Preparazione | ms | 29,176 → 29,168 | 0.997× [0.975, 1.060] | 47,278 → 46,513 | 0.984× [0.918, 1.027] | 20,301 |
| Durata totale del carico | ms | 350,449 → 350,559 | 1.000× [0.997, 1.016] | 354,484 → 345,546 | 0.975× [0.888, 1.014] | 124,755 |
| Scritture completate | op/s | 91,31 → 91,28 | 1.000× [0.984, 1.003] | 90,27 → 92,61 | 1.026× [0.986, 1.126] | 256,50 |
| Scrittura completata · frequenza di servizio | op/s | 91,35 → 91,32 | 1.000× [0.984, 1.003] | 90,31 → 92,63 | 1.026× [0.986, 1.126] | 256,69 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 21,042 → 20,792 | 1.027× [0.948, 1.104] | 30,104 → 26,521 | 0.900× [0.775, 1.031] | 12,416 |
| Lettura completata · P95 | µs | 105,667 → 153,542 | 1.248× [0.853, 1.553] | 219,875 → 199,167 | 1.035× [0.873, 1.070] | 75,959 |
| Lettura completata · P99 | µs | 327,375 → 344,875 | 1.053× [0.738, 1.068] | 458,208 → 426,750 | 0.959× [0.694, 1.024] | 110,417 |
| Lettura completata · minimo dei campioni | µs | 1,209 → 1,333 | 1.103× [0.853, 1.308] | 1,333 → 1,125 | 0.782× [0.643, 1.032] | 2,334 |
| Lettura completata · massimo dei campioni | µs | 376,375 → 372,625 | 0.990× [0.758, 1.239] | 580,750 → 451,084 | 0.955× [0.761, 0.986] | 160,625 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 10,984 → 11,001 | 1.000× [0.998, 1.002] | 11,050 → 10,930 | 0.989× [0.903, 1.002] | 3,979 |
| Scrittura completata · P95 | ms | 12,007 → 11,994 | 0.999× [0.924, 1.009] | 12,122 → 11,054 | 0.989× [0.857, 0.997] | 4,039 |
| Scrittura completata · minimo dei campioni | ms | 9,941 → 9,969 | 1.055× [1.003, 1.082] | 9,534 → 9,935 | 1.045× [0.985, 1.053] | 3,061 |
| Scrittura completata · massimo dei campioni | ms | 12,990 → 12,024 | 0.918× [0.695, 1.387] | 12,916 → 12,872 | 0.996× [0.928, 1.168] | 7,711 |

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
| Picco RSS | MiB | 10,812 → 10,906 | 1.009× [1.006, 1.013] | 12,016 → 12,156 | 1.012× [0.996, 1.017] | 7,781 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0211 → 0,0215 | 1.044× [1.018, 1.057] | 0,0258 → 0,0395 | 1.529× [0.947, 2.263] | 0,0428 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 571 → 573 | 1.011× [0.981, 1.042] | 555 → 545 | 0.982× [0.952, 1.061] | 328 |
| CPU di sistema | ms | 23,008 → 23,178 | 1.007× [0.974, 1.021] | 22,516 → 17,562 | 0.780× [0.634, 1.004] | 6,656 |
| CPU totale | ms | 37,488 → 38,006 | 1.014× [0.985, 1.027] | 38,957 → 30,668 | 0.787× [0.651, 1.015] | 8,868 |
| CPU utente | ms | 14,480 → 14,828 | 1.024× [1.002, 1.037] | 16,444 → 13,106 | 0.797× [0.676, 1.029] | 2,212 |
| Occupazione CPU del processo | % | 10,62 → 10,90 | 1.017× [0.969, 1.027] | 11,16 → 8,88 | 0.808× [0.733, 1.001] | 7,10 |
| RSS corrente a fine telemetria | MiB | 10,250 → 10,375 | 1.012× [1.012, 1.020] | 11,422 → 11,562 | 1.012× [0.997, 1.021] | 7,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 13,197 → 13,193 | 1.000× [0.984, 1.003] | 13,047 → 13,385 | 1.026× [0.986, 1.126] | 3,538 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,408 → 7,805 | 1.054× [1.018, 1.061] | 9,151 → 13,639 | 1.490× [0.961, 2.010] | 5,343 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 121 → 119 | 0.983× [0.921, 1.008] | 175 → 174 | 1.012× [0.938, 1.029] | 20 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,812 → 10,906 | 1.009× [1.006, 1.013] | 12,016 → 12,156 | 1.012× [0.996, 1.017] | 7,781 |
| Intervallo wall della telemetria | ms | 350,449 → 350,559 | 1.000× [0.997, 1.016] | 354,484 → 345,546 | 0.975× [0.888, 1.014] | 124,755 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,503 |
| Operazioni completate (totale) | op/s | 174,55 → 172,41 | 1.029× [0.988, 1.032] | 169,79 → 171,97 | 1.013× [0.974, 1.031] | 528,24 |
| Operazioni completate, checkpoint finale incluso | op/s | 174,55 → 172,41 | 1.029× [0.988, 1.032] | 169,79 → 171,97 | 1.013× [0.974, 1.031] | 523,46 |
| Scritture completate, checkpoint finale incluso | op/s | 87,28 → 86,20 | 1.029× [0.988, 1.032] | 84,90 → 85,98 | 1.013× [0.974, 1.031] | 261,73 |
| Letture completate | op/s | 87,28 → 86,20 | 1.029× [0.988, 1.032] | 84,90 → 85,98 | 1.013× [0.974, 1.031] | 264,12 |
| Lettura completata · frequenza di servizio | op/s | 93.922,14 → 95.430,23 | 1.139× [1.016, 1.199] | 57.705,36 → 49.401,07 | 0.984× [0.831, 0.994] | 217.763,37 |
| Preparazione | ms | 22,791 → 22,022 | 0.934× [0.921, 1.020] | 35,941 → 35,242 | 0.967× [0.956, 0.991] | 14,194 |
| Durata totale del carico | s | 1,467 → 1,485 | 0.972× [0.969, 1.012] | 1,508 → 1,489 | 0.987× [0.970, 1.027] | 0,485 |
| Scritture completate | op/s | 87,28 → 86,20 | 1.029× [0.988, 1.032] | 84,90 → 85,98 | 1.013× [0.974, 1.031] | 264,12 |
| Scrittura completata · frequenza di servizio | op/s | 87,28 → 86,21 | 1.029× [0.988, 1.032] | 84,90 → 85,99 | 1.013× [0.974, 1.031] | 264,17 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 13,479 → 13,292 | 0.951× [0.849, 0.992] | 22,020 → 25,375 | 1.012× [0.941, 1.247] | 4,333 |
| Lettura completata · P95 | µs | 15,583 → 16,208 | 0.896× [0.675, 1.054] | 29,459 → 35,625 | 1.221× [0.994, 1.290] | 6,375 |
| Lettura completata · P99 | µs | 93,208 → 92,250 | 0.993× [0.849, 1.080] | 145,292 → 146,333 | 0.892× [0.709, 1.007] | 10,459 |
| Lettura completata · minimo dei campioni | µs | 1,167 → 1 | 0.785× [0.641, 0.923] | 1,333 → 1,333 | 0.969× [0.871, 1.094] | 4,083 |
| Lettura completata · massimo dei campioni | µs | 266,250 → 246,958 | 0.864× [0.757, 0.936] | 363,792 → 360,792 | 0.981× [0.952, 1.022] | 28,291 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 11,335 → 11,827 | 0.994× [0.983, 1.051] | 11,928 → 11,909 | 0.998× [0.997, 1.078] | 3,966 |
| Scrittura completata · P95 | ms | 12,740 → 12,916 | 1.014× [0.968, 1.075] | 12,933 → 12,114 | 0.938× [0.931, 1.001] | 4,030 |
| Scrittura completata · P99 | ms | 13,591 → 12,954 | 1.006× [0.953, 1.287] | 13,226 → 13,040 | 1.004× [0.918, 1.015] | 4,805 |
| Scrittura completata · minimo dei campioni | ms | 9,288 → 9,081 | 1.052× [0.907, 1.070] | 9,970 → 9,919 | 0.998× [0.914, 1.004] | 2,966 |
| Scrittura completata · massimo dei campioni | ms | 14,839 → 14,124 | 0.943× [0.745, 1.260] | 18,838 → 17,916 | 0.961× [0.905, 1.071] | 8,571 |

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
| Spazio allocato dal filesystem | MiB | 12,422 → 12,859 | 1.023× [1.015, 1.065] | 12,797 → 13,172 | 1.037× [1.007, 1.050] | 0,020 |
| File principale | MiB | 12,266 → 12,266 | 1.000× [1.000, 1.000] | 12,484 → 12,484 | 1.000× [1.000, 1.000] | 0,020 |
| Picco RSS | MiB | 8,812 → 8,969 | 1.018× [1.007, 1.018] | 9,172 → 9,234 | 1.005× [1.003, 1.015] | 6,828 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,508 → 1,508 | 1.000× [1.000, 1.000] | 1,482 → 1,482 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0129 → 0,0103 | 0.851× [0.802, 1.089] | 0,0093 → 0,0120 | 1.242× [0.945, 1.535] | 0,0085 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.745 → 1.736 | 0.993× [0.989, 1.005] | 1.750 → 1.722 | 0.986× [0.980, 0.990] | 542 |
| CPU di sistema | ms | 84,814 → 87,322 | 1.030× [0.800, 1.042] | 86,241 → 81,970 | 0.946× [0.921, 1.003] | 24,312 |
| CPU totale | ms | 134,972 → 138,350 | 1.025× [0.878, 1.049] | 136,540 → 131,541 | 0.943× [0.942, 1.012] | 27,649 |
| CPU utente | ms | 49,297 → 51,028 | 1.060× [1.017, 1.063] | 50,363 → 49,571 | 0.980× [0.935, 1.028] | 3,337 |
| Occupazione CPU del processo | % | 9,35 → 9,60 | 1.037× [0.906, 1.055] | 9,15 → 8,90 | 0.972× [0.954, 0.986] | 5,50 |
| RSS corrente a fine telemetria | MiB | 8,641 → 8,797 | 1.018× [1.007, 1.018] | 9 → 9,062 | 1.005× [1.003, 1.016] | 6,781 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 12,614 → 12,459 | 1.029× [0.988, 1.032] | 12,270 → 12,427 | 1.013× [0.974, 1.031] | 3,619 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 20,017 → 15,542 | 0.862× [0.776, 1.058] | 13,846 → 17,778 | 1.204× [0.970, 1.516] | 4,056 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 67 → 67 | 0.985× [0.970, 1.015] | 68 → 67 | 0.985× [0.882, 0.986] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,812 → 8,969 | 1.018× [1.007, 1.018] | 9,172 → 9,234 | 1.005× [1.003, 1.015] | 6,828 |
| Intervallo wall della telemetria | s | 1,467 → 1,485 | 0.972× [0.969, 1.012] | 1,508 → 1,489 | 0.987× [0.970, 1.027] | 0,485 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 12,284 → 12,697 | 1.113× [0.840, 1.177] | 12,658 → 13,588 | 1.073× [0.999, 1.162] | 8,430 |
| Commit | ms | 12,284 → 12,697 | 1.113× [0.840, 1.177] | 12,658 → 13,588 | 1.073× [0.999, 1.162] | 4,401 |
| Caricamento con tutte le fasi previste | ms | 14,153 → 14,154 | 1.146× [0.855, 1.162] | 26,050 → 27,182 | 1.043× [0.896, 1.080] | 8,939 |
| Righe, tutte le fasi previste | righe/s | 70.656,6 → 70.653,5 | 0.873× [0.860, 1.169] | 38.388,2 → 36.789,5 | 0.958× [0.926, 1.116] | 111.863,1 |
| Consolidamento | ms | — | — | 12,914 → 12,038 | 0.937× [0.794, 1.091] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 383.376,78 → 346.860,91 | 0.905× [0.827, 0.943] | 373.803,83 → 394.757,62 | 1.028× [0.970, 1.070] | 268.441,96 |
| Caricamento durevole | ms | 14,153 → 14,154 | 1.146× [0.855, 1.162] | 14,126 → 15,078 | 1.071× [0.997, 1.148] | 8,939 |
| Righe durevoli | righe/s | 70.656,6 → 70.653,5 | 0.873× [0.860, 1.169] | 70.789,2 → 66.322,7 | 0.934× [0.871, 1.003] | 111.863,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 54.175,88 → 47.355,66 | 1.035× [0.874, 1.055] | 53.308,88 → 46.011,71 | 0.855× [0.832, 1.073] | 53.740,33 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 320.841,89 → 275.254,61 | 0.858× [0.795, 0.971] | 340.924,59 → 327.890,35 | 0.912× [0.872, 1.137] | 28.915,61 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 149.075,73 → 186.344,66 | 1.075× [0.474, 1.393] | 171.927,65 → 207.262,48 | 1.219× [1.071, 1.249] | 7.527,76 |
| Caricamento SQL | ms | 1,408 → 1,457 | 1.047× [0.997, 1.285] | 1,434 → 1,407 | 1.023× [0.981, 1.051] | 0,509 |
| Righe caricate | righe/s | 710.479,6 → 686.459,6 | 0.956× [0.778, 1.003] | 697.329,6 → 710.605,8 | 0.978× [0.952, 1.019] | 1.965.922,7 |
| Apertura e DDL | ms | 20,316 → 21,025 | 1.035× [1.034, 1.037] | 20,847 → 20,889 | 0.992× [0.955, 1.067] | 8,873 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 495.884,16 → 515.092,20 | 1.039× [0.777, 1.101] | 508.491,81 → 528.597,10 | 1.040× [0.592, 1.049] | 227.283,06 |
| Riapertura | µs | 234,833 → 234,375 | 0.998× [0.915, 1.010] | 231,833 → 223,750 | 0.953× [0.940, 0.975] | 679,375 |
| Transazione con rollback | µs | 38,750 → 37,125 | 1.001× [0.923, 1.130] | 36,709 → 34,916 | 0.961× [0.951, 1.082] | 15,417 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 86.955,01 → 87.336,24 | 0.991× [0.983, 1.004] | 93.388,12 → 89.285,71 | 0.956× [0.940, 1.188] | 33.067,03 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 69,792 → 66,167 | 1.008× [0.948, 1.162] | 67,875 → 82,917 | 1.247× [0.989, 1.312] | 13,709 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,167 → 1,083 | 0.892× [0.849, 1.130] | 1,083 → 1,084 | 1.001× [0.962, 1.261] | 3,500 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 → 1 | 1.000× [0.812, 1.143] | 0,875 → 0,958 | 1.096× [1.095, 1.101] | 3,209 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,542 → 10,041 | 1.175× [1.037, 1.404] | 9,167 → 8,291 | 0.948× [0.854, 1.031] | 4,834 |
| Equi-JOIN · prima chiamata | µs | 77,042 → 80,334 | 1.043× [0.976, 1.077] | 76,291 → 78,584 | 1.033× [0.946, 1.068] | 37,791 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,083 → 17,458 | 0.910× [0.811, 1.236] | 14,500 → 18,541 | 1.279× [0.852, 1.608] | 17,917 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,958 → 15,084 | 0.968× [0.945, 1.179] | 13,125 → 13,042 | 1.058× [0.994, 1.314] | 15,208 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 33,625 → 32,042 | 0.954× [0.953, 1.022] | 33,667 → 36,417 | 1.040× [1.017, 1.209] | 24,333 |
| SUM filtrata · prima chiamata | µs | 108 → 118,500 | 1.101× [0.974, 1.106] | 133,083 → 135,083 | 1.016× [0.867, 1.017] | 44,292 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,958 | 0.977× [0.839, 1.119] | 1,667 → 1,792 | 1.075× [0.975, 1.150] | 34,292 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,542 → 1,584 | 0.973× [0.818, 1.086] | 1,541 → 1,584 | 1.028× [1.027, 1.143] | 33,917 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,625 → 8,458 | 1.047× [0.981, 1.646] | 8,041 → 8,375 | 1.057× [0.763, 1.280] | 36,166 |
| GROUP BY COUNT · prima chiamata | µs | 206,500 → 205,416 | 1.012× [0.995, 1.290] | 230,292 → 232,292 | 1.009× [0.966, 1.048] | 160,209 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 5,916 → 4,750 | 0.761× [0.630, 0.803] | 3,292 → 3,416 | 1.051× [1.000, 1.158] | 132,291 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 3,334 → 3,541 | 1.015× [0.908, 1.062] | 2,791 → 2,875 | 1.046× [1.030, 1.060] | 128,834 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 10,375 → 11,042 | 1.062× [0.714, 5.088] | 13,458 → 9,917 | 0.820× [0.517, 0.841] | 138,833 |
| Ricerca puntuale · prima chiamata | µs | 45,834 → 41,541 | 0.870× [0.862, 0.938] | 72,709 → 68,417 | 0.965× [0.913, 0.987] | 8,208 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,334 → 1,292 | 0.952× [0.937, 1.000] | 1,292 → 1,292 | 1.000× [0.938, 1.259] | 4,209 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,250 → 1,166 | 0.926× [0.833, 0.933] | 1,125 → 1,125 | 1.039× [1.000, 1.074] | 3,916 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,750 → 4,666 | 0.982× [0.909, 1.638] | 4,791 → 4,333 | 0.920× [0.896, 1.180] | 5,208 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 65,542 → 74,375 | 1.010× [0.892, 1.135] | 99,750 → 96 | 0.956× [0.948, 0.962] | 39,542 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 10,292 → 8,709 | 0.889× [0.810, 0.932] | 10,166 → 9,542 | 0.939× [0.829, 1.185] | 30,333 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 9,083 → 7,958 | 0.944× [0.876, 0.993] | 8,416 → 8,500 | 0.981× [0.956, 1.059] | 27,959 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 15,959 → 16,834 | 1.204× [1.055, 1.208] | 13,791 → 15,458 | 1.112× [0.873, 1.246] | 33,250 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 544 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 7,984 → 8,016 | 1.002× [0.990, 1.016] | 7,984 → 8,031 | 1.006× [1.000, 1.010] | 6,625 |
| Picco RSS, consolidamento | MiB | — | — | 8,188 → 8,250 | 1.008× [1.006, 1.015] | — |
| Picco RSS, caricamento sql | MiB | 7,422 → 7,406 | 0.998× [0.987, 1.011] | 7,453 → 7,438 | 0.998× [0.990, 1.006] | 6,625 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 544 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 557,06 → 557,06 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,484 → 6,500 | 1.005× [1.000, 1.005] | 6,500 → 6,516 | 1.002× [0.998, 1.007] | 6,500 |
| Picco RSS | MiB | 8,828 → 8,922 | 1.012× [1.005, 1.014] | 9,109 → 9,172 | 1.010× [1.005, 1.012] | 6,875 |
| Picco RSS, riapertura | MiB | 8,828 → 8,906 | 1.014× [1.005, 1.014] | 9,109 → 9,172 | 1.010× [1.005, 1.012] | 6,875 |
| Picco RSS, transazione con rollback | MiB | 8,812 → 8,891 | 1.014× [0.996, 1.014] | 9,078 → 9,156 | 1.012× [1.005, 1.012] | 6,859 |
| RSS corrente | MiB | 8,828 → 8,922 | 1.012× [1.005, 1.014] | 9,109 → 9,172 | 1.010× [1.005, 1.012] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,475 → 1,475 | 1.000× [1.000, 1.000] | 1,500 → 1,500 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 20,139 → 20,139 | 1.000× [1.000, 1.000] | 34,816 → 34,816 | 1.000× [1.000, 1.000] | 6,144 |
| Potenza media attribuita | W | 0,2600 → 0,2784 | 1.072× [0.981, 1.089] | 0,2309 → 0,2282 | 0.991× [0.974, 1.048] | 0,4997 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 32 → 34 | 1.062× [1.000, 1.094] | 48 → 50 | 1.021× [1.020, 1.042] | 21 |
| CPU totale per riga logica del carico | ns/riga | 5.269 → 5.366 | 1.031× [1.007, 1.175] | 6.768 → 6.817 | 1.007× [0.996, 1.057] | 4.743 |
| CPU di sistema | ms | 3,418 → 3,540 | 1.049× [1.015, 1.180] | 4,414 → 4,388 | 1.007× [0.994, 1.069] | 2,417 |
| CPU totale | ms | 5,269 → 5,366 | 1.031× [1.007, 1.175] | 6,768 → 6,817 | 1.007× [0.996, 1.057] | 4,743 |
| CPU utente | ms | 1,851 → 1,839 | 0.999× [0.994, 1.157] | 2,479 → 2,429 | 1.032× [0.977, 1.034] | 2,358 |
| Occupazione CPU del processo | % | 15,93 → 15,43 | 1.046× [0.954, 1.085] | 14,02 → 14,05 | 1.029× [0.987, 1.036] | 23,32 |
| RSS corrente a fine telemetria | MiB | 8,828 → 8,922 | 1.012× [1.005, 1.014] | 9,109 → 9,172 | 1.010× [1.005, 1.012] | 6,859 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 472 → 472 | 1.000× [1.000, 1.000] | 816 → 816 | 1.000× [1.000, 1.000] | 144 |
| Velocità di scrittura attribuita | MiB/s | 12,906 → 13,057 | 0.925× [0.924, 1.038] | 16,394 → 16,188 | 0.980× [0.980, 1.033] | 6,915 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,266 → 9,592 | 1.061× [1.033, 1.179] | 11,142 → 11,067 | 1.011× [0.993, 1.014] | 10,161 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.265,88 → 9.591,57 | 1.061× [1.033, 1.179] | 11.141,82 → 11.066,55 | 1.011× [0.993, 1.014] | 10.161,27 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 222 → 228 | 1.031× [1.014, 1.036] | 240 → 244 | 1.025× [1.012, 1.029] | 102 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,828 → 8,922 | 1.012× [1.005, 1.014] | 9,109 → 9,172 | 1.010× [1.005, 1.012] | 6,875 |
| Intervallo wall della telemetria | ms | 35,716 → 35,301 | 1.081× [0.963, 1.083] | 48,607 → 49,226 | 1.020× [0.968, 1.020] | 20,335 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 15,821 → 14,889 | 0.941× [0.882, 0.994] | 15,819 → 14,782 | 1.002× [0.800, 1.050] | 8,474 |
| Commit | ms | 15,821 → 14,889 | 0.941× [0.882, 0.994] | 15,819 → 14,782 | 1.002× [0.800, 1.050] | 4,312 |
| Caricamento con tutte le fasi previste | ms | 19,364 → 18,317 | 0.950× [0.892, 0.992] | 36,300 → 35,367 | 0.999× [0.891, 1.003] | 13,120 |
| Righe, tutte le fasi previste | righe/s | 516.428,9 → 545.950,9 | 1.053× [1.008, 1.121] | 275.483,7 → 282.749,1 | 1.001× [0.997, 1.123] | 762.183,0 |
| Consolidamento | ms | — | — | 16,967 → 16,133 | 0.952× [0.938, 1.010] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 405.482,12 → 406.768,63 | 1.003× [0.795, 1.072] | 409.500,41 → 359.298,65 | 0.865× [0.846, 0.919] | 214.288,78 |
| Caricamento durevole | ms | 19,364 → 18,317 | 0.950× [0.892, 0.992] | 19,335 → 18,119 | 0.996× [0.837, 1.053] | 13,120 |
| Righe durevoli | righe/s | 516.428,9 → 545.950,9 | 1.053× [1.008, 1.121] | 517.200,1 → 551.920,8 | 1.004× [0.950, 1.195] | 762.183,0 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.463,25 → 47.374,50 | 0.939× [0.884, 1.156] | 54.844,41 → 54.323,62 | 1.003× [0.981, 1.004] | 51.568,19 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 338.983,05 → 319.162,52 | 0.947× [0.876, 1.082] | 322.559,83 → 359.298,65 | 1.129× [0.791, 1.141] | 3.341,69 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 180.720,71 → 202.012,04 | 1.118× [0.959, 1.131] | 203.384,32 → 180.714,18 | 0.861× [0.860, 1.168] | 780,74 |
| Caricamento SQL | ms | 3,580 → 3,427 | 0.984× [0.938, 0.989] | 3,467 → 3,485 | 1.005× [0.973, 1.066] | 4,679 |
| Righe caricate | righe/s | 2.793.523,9 → 2.917.720,6 | 1.016× [1.011, 1.066] | 2.884.199,1 → 2.869.543,4 | 0.995× [0.938, 1.028] | 2.137.113,3 |
| Apertura e DDL | ms | 21,805 → 21,005 | 1.024× [0.948, 1.062] | 20,034 → 20,874 | 1.032× [1.021, 1.049] | 9,698 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 422.547,11 → 411.015,21 | 0.914× [0.798, 1.208] | 500.000 → 506.380,39 | 1.051× [1.000, 1.086] | 219.770,56 |
| Riapertura | µs | 225,125 → 224,750 | 0.987× [0.979, 1.097] | 228,458 → 222,917 | 0.977× [0.976, 1.135] | 677,958 |
| Transazione con rollback | µs | 37,458 → 39,250 | 0.978× [0.869, 1.246] | 36,833 → 40 | 1.021× [1.013, 1.086] | 32,583 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 89.821,43 → 104.802,03 | 1.167× [1.072, 1.181] | 94.788,53 → 105.916,50 | 1.080× [0.888, 1.221] | 33.946,17 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 65,958 → 64,709 | 1.028× [0.823, 1.113] | 57,084 → 68,916 | 1.049× [1.045, 1.207] | 16,209 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,042 → 0,959 | 0.921× [0.880, 0.930] | 1,084 → 1,042 | 1.000× [0.828, 1.038] | 4,375 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 → 0,958 | 1.095× [1.046, 1.105] | 0,875 → 0,917 | 0.957× [0.904, 1.095] | 4,083 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,125 → 7,917 | 0.974× [0.919, 1.347] | 7,917 → 9,791 | 1.257× [1.105, 1.295] | 5,917 |
| Equi-JOIN · prima chiamata | µs | 74,458 → 70,958 | 0.922× [0.774, 0.973] | 67,333 → 58,959 | 0.994× [0.818, 1.071] | 36 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,750 → 16,375 | 1.120× [0.763, 1.129] | 14,792 → 15,208 | 1.053× [0.895, 1.064] | 17,875 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,833 → 12,709 | 0.919× [0.884, 0.994] | 12,917 → 12,958 | 1.003× [0.981, 1.023] | 15,417 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,166 → 36,125 | 1.159× [0.997, 1.186] | 30,417 → 32,500 | 0.965× [0.948, 1.180] | 25,167 |
| SUM filtrata · prima chiamata | µs | 683,083 → 683,709 | 1.001× [0.998, 1.026] | 814,958 → 759,167 | 1.016× [0.928, 1.017] | 309,542 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 2,125 | 1.062× [0.929, 1.308] | 1,750 → 1,791 | 1.074× [0.930, 1.095] | 298,584 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,542 → 1,542 | 0.946× [0.926, 1.258] | 1,584 → 1,667 | 1.052× [0.949, 1.171] | 298,292 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,334 → 7,625 | 1.079× [0.859, 1.158] | 8,417 → 6,750 | 0.802× [0.761, 1.114] | 300,959 |
| GROUP BY COUNT · prima chiamata | ms | 1,639 → 1,626 | 0.999× [0.986, 1.005] | 1,729 → 1,731 | 1.020× [0.977, 1.029] | 1,359 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 → 0,004 | 0.968× [0.888, 1.127] | 0,003 → 0,005 | 1.287× [0.973, 1.418] | 1,283 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.045× [1.040, 1.058] | 0,003 → 0,003 | 1.076× [1.039, 1.121] | 1,273 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,009 | 0.973× [0.681, 1.156] | 0,012 → 0,011 | 0.919× [0.832, 1.066] | 1,290 |
| Ricerca puntuale · prima chiamata | µs | 45,125 → 43,709 | 0.969× [0.732, 1.052] | 71 → 67,334 | 0.961× [0.933, 0.972] | 9,292 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,250 → 1,333 | 1.066× [0.882, 1.208] | 1,250 → 1,333 | 1.000× [1.000, 1.066] | 4,250 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,125 → 1,208 | 1.036× [0.964, 1.111] | 1,208 → 1,166 | 0.965× [0.963, 0.967] | 4,041 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,750 → 4,917 | 1.027× [0.702, 1.447] | 5 → 4,625 | 0.902× [0.892, 1.009] | 5,542 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 68,292 → 65,667 | 0.962× [0.881, 1.050] | 96,875 → 96,584 | 1.012× [0.966, 1.071] | 38,209 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 11,125 → 8,292 | 0.903× [0.745, 0.942] | 10,458 → 8,292 | 0.769× [0.689, 1.139] | 28,667 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,542 → 7,875 | 0.927× [0.894, 0.940] | 8,500 → 7,834 | 0.915× [0.891, 1.064] | 25,875 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 14,416 → 12,583 | 0.941× [0.721, 1.064] | 13,083 → 14,917 | 1.105× [0.984, 1.177] | 34,833 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,953 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 9,250 → 9,266 | 1.002× [0.998, 1.002] | 9,203 → 9,312 | 1.012× [1.008, 1.019] | 6,750 |
| Picco RSS, consolidamento | MiB | — | — | 9,453 → 9,562 | 1.013× [1.007, 1.017] | — |
| Picco RSS, caricamento sql | MiB | 7,516 → 7,438 | 0.994× [0.986, 1.002] | 7,422 → 7,500 | 1.013× [1.004, 1.015] | 6,750 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,953 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 204,80 → 204,80 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,469 → 6,484 | 1.002× [1.000, 1.002] | 6,469 → 6,500 | 1.005× [1.005, 1.007] | 6,500 |
| Picco RSS | MiB | 10,125 → 10,156 | 0.998× [0.992, 1.006] | 10,375 → 10,438 | 1.005× [1.003, 1.014] | 7,328 |
| Picco RSS, riapertura | MiB | 10,109 → 10,156 | 0.998× [0.992, 1.006] | 10,375 → 10,438 | 1.005× [1.003, 1.014] | 7,250 |
| Picco RSS, transazione con rollback | MiB | 10,094 → 10,141 | 0.998× [0.994, 1.005] | 10,344 → 10,406 | 1.005× [1.005, 1.012] | 7,250 |
| RSS corrente | MiB | 10,125 → 10,156 | 0.998× [0.992, 1.006] | 10,375 → 10,438 | 1.005× [1.003, 1.014] | 7,328 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,421 → 2,421 | 1.000× [1.000, 1.000] | 2,484 → 2,484 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,411 → 10,411 | 1.000× [1.000, 1.000] | 21,197 → 21,197 | 1.000× [1.000, 1.000] | 1,502 |
| Potenza media attribuita | W | 0,3524 → 0,3677 | 0.989× [0.987, 1.079] | 0,3817 → 0,3839 | 1.006× [0.993, 1.058] | 0,8353 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 35 → 34 | 0.973× [0.943, 1.030] | 51 → 51 | 1.000× [1.000, 1.020] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.239,40 → 1.209,70 | 0.990× [0.954, 0.990] | 1.789,20 → 1.807,80 | 1.007× [0.992, 1.010] | 1.782,50 |
| CPU di sistema | ms | 5,032 → 4,941 | 0.978× [0.952, 0.996] | 7,124 → 7,123 | 1.000× [0.997, 1.007] | 2,828 |
| CPU totale | ms | 12,394 → 12,097 | 0.990× [0.954, 0.990] | 17,892 → 18,078 | 1.007× [0.992, 1.010] | 17,825 |
| CPU utente | ms | 7,264 → 7,156 | 0.985× [0.955, 0.999] | 10,799 → 10,904 | 1.012× [0.989, 1.013] | 14,997 |
| Occupazione CPU del processo | % | 27,83 → 28,37 | 0.983× [0.981, 1.031] | 29,80 → 29,87 | 0.993× [0.979, 1.072] | 52,88 |
| RSS corrente a fine telemetria | MiB | 10,125 → 10,156 | 0.998× [0.992, 1.006] | 10,375 → 10,438 | 1.005× [1.003, 1.014] | 7,312 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,383 → 2,383 | 1.000× [1.000, 1.000] | 4,852 → 4,852 | 1.000× [1.000, 1.000] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 53,415 → 56,023 | 0.994× [0.991, 1.080] | 80,882 → 80,660 | 0.987× [0.986, 1.061] | 9,979 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,738 → 15,690 | 0.998× [0.994, 0.999] | 22,895 → 22,843 | 1.007× [0.997, 1.020] | 28,775 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.573,85 → 1.569,01 | 0.998× [0.994, 0.999] | 2.289,54 → 2.284,35 | 1.007× [0.997, 1.020] | 2.877,49 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 305 → 307 | 0.997× [0.987, 1.013] | 321 → 325 | 1.009× [1.006, 1.025] | 131 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 10,125 → 10,156 | 0.998× [0.992, 1.006] | 10,375 → 10,438 | 1.005× [1.003, 1.014] | 7,328 |
| Intervallo wall della telemetria | ms | 44,609 → 42,533 | 1.006× [0.926, 1.009] | 59,983 → 60,149 | 1.013× [0.942, 1.015] | 34,448 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 19,134 → 19,323 | 1.018× [0.996, 1.062] | 17,820 → 18,236 | 0.982× [0.952, 1.032] | 11,361 |
| Commit | ms | 19,134 → 19,323 | 1.018× [0.996, 1.062] | 17,820 → 18,236 | 0.982× [0.952, 1.032] | 6,083 |
| Caricamento con tutte le fasi previste | ms | 49,846 → 49,689 | 1.004× [0.996, 1.023] | 72,698 → 71,827 | 0.988× [0.961, 1.044] | 41,030 |
| Righe, tutte le fasi previste | righe/s | 200.618,6 → 201.252,6 | 0.996× [0.978, 1.004] | 137.555,5 → 139.224,0 | 1.012× [0.958, 1.041] | 243.721,9 |
| Consolidamento | ms | — | — | 24,755 → 23,826 | 0.970× [0.925, 1.082] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 558.222,62 → 524.109,01 | 0.961× [0.860, 1.014] | 563.443,77 → 555.617,29 | 1.019× [0.944, 1.079] | 74.719,43 |
| Caricamento durevole | ms | 49,846 → 49,689 | 1.004× [0.996, 1.023] | 47,943 → 48,801 | 0.997× [0.979, 1.026] | 41,030 |
| Righe durevoli | righe/s | 200.618,6 → 201.252,6 | 0.996× [0.978, 1.004] | 208.580,1 → 204.915,1 | 1.003× [0.975, 1.022] | 243.721,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 60.514,37 → 61.129,18 | 1.002× [0.935, 1.095] | 57.443,53 → 53.738,02 | 0.902× [0.854, 1.097] | 54.769,31 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 379.737,22 → 347.826,09 | 0.945× [0.457, 0.950] | 375.009,38 → 357.168,37 | 0.949× [0.925, 1.021] | 3.151,26 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 260.321,76 → 202.020,20 | 0.751× [0.624, 0.994] | 250.513,55 → 242.424,24 | 0.973× [0.862, 1.194] | 761,65 |
| Caricamento SQL | ms | 30,467 → 30,366 | 0.997× [0.995, 1.000] | 30,123 → 30,394 | 1.007× [0.995, 1.022] | 29,865 |
| Righe caricate | righe/s | 328.223,1 → 329.318,8 | 1.003× [1.000, 1.005] | 331.971,8 → 329.009,1 | 0.993× [0.978, 1.005] | 334.838,7 |
| Apertura e DDL | ms | 20,537 → 20,401 | 1.040× [0.950, 1.044] | 19,826 → 21,897 | 1.097× [1.017, 1.109] | 8,578 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 331.455,09 → 332.424,71 | 1.003× [1.000, 1.006] | 333.333,33 → 341.856,97 | 1.011× [1.008, 1.289] | 47.280,88 |
| Riapertura | µs | 245,959 → 228,125 | 0.966× [0.874, 0.996] | 260,959 → 250,625 | 0.988× [0.862, 1.023] | 741,459 |
| Transazione con rollback | µs | 49,042 → 41,292 | 0.917× [0.721, 0.932] | 46,875 → 45,417 | 1.010× [0.847, 1.045] | 18,917 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 29.189,92 → 30.143,18 | 1.044× [1.017, 1.046] | 29.112,08 → 30.052,59 | 1.037× [0.987, 1.052] | 7.269,22 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 75,334 → 66,292 | 1.036× [0.698, 1.321] | 79,792 → 76,875 | 1.074× [0.799, 1.204] | 49,083 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,042 → 1,250 | 1.069× [1.039, 1.305] | 1 → 1,084 | 1.084× [1.000, 1.132] | 13,209 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 → 0,875 | 1.052× [1.000, 1.088] | 0,834 → 0,834 | 0.999× [0.909, 1.050] | 12,625 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,791 → 5,125 | 1.070× [0.932, 1.177] | 4,875 → 4,834 | 0.906× [0.886, 1.094] | 14,709 |
| Equi-JOIN · prima chiamata | µs | 71,542 → 59,584 | 0.987× [0.710, 1.019] | 67,625 → 71,042 | 1.042× [0.954, 1.091] | 36,750 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,584 → 13,167 | 1.019× [0.874, 1.026] | 15,583 → 15,334 | 1.088× [0.870, 1.180] | 17,375 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,833 → 12,417 | 0.977× [0.943, 1.028] | 12,625 → 12,667 | 1.003× [0.987, 1.090] | 15,291 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 29,750 → 28,542 | 0.959× [0.920, 1.192] | 28,875 → 31,334 | 1.135× [0.896, 1.265] | 23,459 |
| SUM filtrata · prima chiamata | µs | 771,625 → 740,917 | 1.036× [0.944, 1.109] | 750,875 → 777,417 | 1.035× [1.022, 1.056] | 336,584 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,625 → 1,750 | 1.135× [1.077, 1.699] | 1,625 → 1,708 | 1.000× [0.976, 1.103] | 316,709 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,375 → 1,625 | 1.125× [1.083, 1.182] | 1,458 → 1,583 | 1.085× [1.029, 1.151] | 315,458 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,542 → 7,250 | 1.012× [0.994, 2.583] | 7,125 → 7,292 | 1.023× [0.989, 1.089] | 319,667 |
| GROUP BY COUNT · prima chiamata | ms | 1,704 → 1,735 | 1.020× [0.971, 1.036] | 1,717 → 1,724 | 0.997× [0.984, 1.031] | 1,347 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,004 | 1.424× [1.028, 2.422] | 0,003 → 0,003 | 1.000× [0.598, 1.042] | 1,315 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.148× [0.984, 1.233] | 0,003 → 0,003 | 1.065× [0.940, 1.081] | 1,300 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 → 0,010 | 1.350× [1.036, 1.407] | 0,008 → 0,009 | 1.098× [0.979, 1.254] | 1,330 |
| Ricerca puntuale · prima chiamata | µs | 44,334 → 36,625 | 0.966× [0.738, 1.190] | 95,417 → 99,791 | 1.002× [0.983, 1.046] | 37,542 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,209 → 2,250 | 1.037× [0.947, 1.059] | 2,167 → 2,125 | 0.981× [0.750, 1.039] | 21,250 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,042 → 2,041 | 1.021× [0.960, 1.061] | 1,959 → 2 | 1.021× [0.889, 1.042] | 20,042 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,959 → 5,750 | 0.965× [0.924, 1.064] | 6,208 → 5,916 | 0.953× [0.904, 1.000] | 23,500 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 159 → 144,042 | 0.972× [0.879, 1.046] | 252 → 252,250 | 0.985× [0.948, 1.004] | 160,375 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,416 → 32,167 | 0.986× [0.925, 0.997] | 32,916 → 31,917 | 0.980× [0.941, 1.037] | 138,416 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,250 → 31,333 | 1.004× [1.003, 1.007] | 31,625 → 31,125 | 0.984× [0.983, 0.993] | 133,958 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 40,791 → 36,750 | 0.901× [0.858, 0.960] | 39,167 → 39,542 | 0.963× [0.893, 1.033] | 139,708 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 11,500 → 11,562 | 1.003× [0.997, 1.014] | 11,484 → 11,594 | 1.011× [1.008, 1.014] | 7,953 |
| Picco RSS, consolidamento | MiB | — | — | 12,969 → 13,125 | 1.010× [1.010, 1.016] | — |
| Picco RSS, caricamento sql | MiB | 8,109 → 8,156 | 1.006× [0.996, 1.013] | 8,094 → 8,188 | 1.006× [1.004, 1.012] | 7,953 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 280,17 → 280,17 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,500 → 6,516 | 1.002× [1.002, 1.005] | 6,516 → 6,547 | 1.007× [1.002, 1.007] | 6,500 |
| Picco RSS | MiB | 12,453 → 12,594 | 1.009× [0.996, 1.018] | 14,141 → 14,172 | 1.002× [0.997, 1.018] | 8,734 |
| Picco RSS, riapertura | MiB | 12,453 → 12,594 | 1.009× [0.996, 1.018] | 14,125 → 14,172 | 1.003× [0.997, 1.019] | 8,641 |
| Picco RSS, transazione con rollback | MiB | 12,438 → 12,562 | 1.008× [0.995, 1.018] | 14,109 → 14,156 | 1.003× [0.999, 1.018] | 8,609 |
| RSS corrente | MiB | 12,453 → 12,594 | 1.009× [0.996, 1.018] | 14,141 → 14,172 | 1.002× [0.997, 1.018] | 8,734 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,925 → 3,925 | 1.000× [1.000, 1.000] | 4,114 → 4,114 | 1.000× [1.000, 1.000] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,492 → 2,492 | 1.000× [1.000, 1.000] | 4,803 → 4,803 | 1.000× [1.000, 1.000] | 0,828 |
| Potenza media attribuita | W | 0,7598 → 0,7747 | 1.020× [1.000, 1.024] | 0,7271 → 0,7218 | 0.992× [0.964, 1.008] | 1,0915 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 40 → 40 | 1.000× [0.975, 1.079] | 60 → 61 | 1.017× [0.984, 1.068] | 25 |
| CPU totale per riga logica del carico | ns/riga | 4.150,20 → 4.086,90 | 0.993× [0.985, 0.999] | 5.178,70 → 5.267,80 | 1.009× [0.996, 1.024] | 4.804,70 |
| CPU di sistema | ms | 7,769 → 7,335 | 0.941× [0.923, 1.031] | 11,127 → 12,306 | 1.023× [1.009, 1.106] | 6,488 |
| CPU totale | ms | 41,502 → 40,869 | 0.993× [0.985, 0.999] | 51,787 → 52,678 | 1.009× [0.996, 1.024] | 48,047 |
| CPU utente | ms | 33,557 → 33,534 | 0.999× [0.992, 1.005] | 40,298 → 40,372 | 1.002× [0.993, 1.005] | 41,637 |
| Occupazione CPU del processo | % | 56,72 → 55,59 | 0.980× [0.966, 1.009] | 53,95 → 53,80 | 0.997× [0.988, 1.005] | 77,09 |
| RSS corrente a fine telemetria | MiB | 12,453 → 12,594 | 1.009× [0.996, 1.018] | 14,141 → 14,172 | 1.002× [0.997, 1.018] | 8,719 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,703 → 5,703 | 1.000× [1.000, 1.000] | 10,992 → 10,992 | 1.000× [1.000, 1.000] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 77,938 → 77,571 | 0.995× [0.973, 1.009] | 113,548 → 112,454 | 0.988× [0.965, 1.009] | 30,398 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 57,171 → 57,565 | 1.010× [1.005, 1.052] | 70,606 → 70,564 | 0.999× [0.999, 1.004] | 67,936 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.717,09 → 5.756,54 | 1.010× [1.005, 1.052] | 7.060,59 → 7.056,45 | 0.999× [0.999, 1.004] | 6.793,63 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 454 → 463 | 1.015× [0.993, 1.031] | 562 → 564 | 1.004× [0.995, 1.029] | 221 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 12,453 → 12,594 | 1.009× [0.996, 1.018] | 14,141 → 14,172 | 1.002× [0.997, 1.018] | 8,734 |
| Intervallo wall della telemetria | ms | 73,175 → 73,521 | 1.005× [0.991, 1.028] | 96,806 → 97,748 | 1.012× [0.991, 1.037] | 62,324 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 74,718 → 67,609 | 0.901× [0.875, 1.063] | 75,299 → 75,573 | 1.004× [0.981, 1.071] | 30,937 |
| Commit | ms | 74,718 → 67,609 | 0.901× [0.875, 1.063] | 75,299 → 75,573 | 1.004× [0.981, 1.071] | 9,807 |
| Caricamento con tutte le fasi previste | ms | 363,714 → 357,744 | 0.984× [0.934, 1.007] | 493,894 → 491,719 | 1.005× [0.979, 1.055] | 349,615 |
| Righe, tutte le fasi previste | righe/s | 274.941,2 → 279.529,2 | 1.017× [0.993, 1.070] | 202.472,4 → 203.368,3 | 0.995× [0.948, 1.022] | 286.028,7 |
| Consolidamento | ms | — | — | 130,646 → 130,813 | 1.004× [0.882, 1.014] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 502.008,03 → 519.480,52 | 1.035× [0.929, 1.140] | 579.777,37 → 521.702,84 | 0.900× [0.823, 0.908] | 520,87 |
| Caricamento durevole | ms | 363,714 → 357,744 | 0.984× [0.934, 1.007] | 361,371 → 366,350 | 1.014× [1.002, 1.073] | 349,615 |
| Righe durevoli | righe/s | 274.941,2 → 279.529,2 | 1.017× [0.993, 1.070] | 276.724,0 → 272.962,7 | 0.986× [0.932, 0.998] | 286.028,7 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 56.285,39 → 55.917,78 | 0.941× [0.929, 0.998] | 56.603,99 → 55.529,64 | 0.981× [0.919, 1.015] | 53.932,20 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 248.966,79 → 221.808,18 | 0.891× [0.674, 1.180] | 198.019,80 → 197.378,81 | 0.997× [0.702, 1.473] | 190,61 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 224.295,71 → 198.680,76 | 1.094× [0.856, 1.180] | 235.294,12 → 232.547,32 | 0.974× [0.959, 1.072] | 51,02 |
| Caricamento SQL | ms | 293,385 → 291,811 | 0.965× [0.949, 1.035] | 285,944 → 287,584 | 1.008× [0.999, 1.091] | 318,588 |
| Righe caricate | righe/s | 340.849,2 → 342.687,7 | 1.037× [0.966, 1.054] | 349.719,3 → 347.724,5 | 0.992× [0.916, 1.001] | 313.884,9 |
| Apertura e DDL | ms | 20,488 → 21,613 | 1.055× [0.959, 1.526] | 22,153 → 22,457 | 1.014× [0.982, 1.082] | 9,354 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 324.296,28 → 336.157,05 | 1.055× [0.969, 1.364] | 227.272,73 → 332.424,71 | 1.471× [0.941, 1.596] | 45.062,10 |
| Riapertura | µs | 245,959 → 286,834 | 1.053× [0.994, 1.207] | 282,834 → 278,375 | 1.014× [0.790, 1.034] | 827,208 |
| Transazione con rollback | µs | 48,917 → 63,500 | 1.040× [0.974, 1.355] | 56,791 → 54 | 0.984× [0.901, 1.008] | 26,292 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 29.666,20 → 28.971,40 | 1.004× [0.917, 1.019] | 29.097,85 → 29.651,95 | 1.022× [0.939, 1.030] | 7.362,43 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,115 → 0,098 | 0.851× [0.763, 1.587] | 0,106 → 0,108 | 1.017× [0.780, 1.065] | 2,457 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.919× [0.781, 0.931] | 0,001 → 0,001 | 1.043× [0.923, 1.375] | 1,911 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000875 → 0,000917 | 1.048× [0.951, 1.095] | 0,000833 → 0,001 | 1.200× [1.098, 1.264] | 1,888 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 0.968× [0.962, 1.107] | 0,005 → 0,005 | 1.165× [1.078, 1.218] | 1,976 |
| Equi-JOIN · prima chiamata | µs | 58,959 → 74,208 | 1.058× [1.035, 1.303] | 73,541 → 72,583 | 0.965× [0.866, 1.065] | 41,083 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,625 → 15,458 | 0.966× [0.938, 1.168] | 15,666 → 14,625 | 0.898× [0.862, 0.965] | 18,750 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,792 → 13,041 | 0.997× [0.975, 1.057] | 12,500 → 13,125 | 1.048× [1.019, 1.050] | 15,750 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 28,667 → 31,458 | 1.073× [1.005, 1.202] | 28,791 → 29,750 | 1.083× [0.941, 1.104] | 21,708 |
| SUM filtrata · prima chiamata | ms | 8,383 → 8,357 | 0.995× [0.935, 1.120] | 8,017 → 7,963 | 1.006× [0.925, 1.023] | 5,280 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.103× [0.953, 1.405] | 0,002 → 0,002 | 1.022× [0.976, 1.810] | 5,248 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 1.052× [1.028, 1.148] | 0,001 → 0,002 | 1.059× [1.029, 1.222] | 5,242 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,014 → 0,014 | 1.123× [0.826, 1.360] | 0,018 → 0,017 | 0.998× [0.568, 1.270] | 5,260 |
| GROUP BY COUNT · prima chiamata | ms | 8,266 → 8,598 | 1.034× [0.974, 1.147] | 7,827 → 8,158 | 1.044× [0.972, 1.050] | 20,384 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.942× [0.684, 1.138] | 0,003 → 0,003 | 1.046× [1.029, 1.089] | 19,624 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.937× [0.891, 0.968] | 0,003 → 0,003 | 1.066× [0.969, 1.081] | 19,487 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,011 → 0,012 | 0.976× [0.861, 1.257] | 0,010 → 0,010 | 0.982× [0.867, 1.030] | 19,740 |
| Ricerca puntuale · prima chiamata | µs | 43,417 → 51,583 | 1.028× [0.996, 1.323] | 115,750 → 120,458 | 1.044× [0.863, 1.055] | 51,584 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,334 → 2,208 | 0.910× [0.854, 0.964] | 4,666 → 2,250 | 0.482× [0.421, 1.000] | 22,292 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,084 → 2,041 | 0.980× [0.942, 1.000] | 2,125 → 2,083 | 0.943× [0.922, 1.000] | 19,417 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,042 → 5,833 | 0.959× [0.800, 1.104] | 6,958 → 6,250 | 0.898× [0.799, 1.136] | 24,708 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 150,167 → 160,459 | 1.069× [0.955, 1.149] | 259,500 → 253,375 | 0.962× [0.917, 1.037] | 174,292 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,875 → 32,541 | 0.990× [0.882, 1.012] | 33,416 → 32,375 | 0.969× [0.965, 0.970] | 136 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,417 → 31,583 | 1.005× [0.993, 1.030] | 31,500 → 31,583 | 1.003× [0.999, 1.020] | 133,042 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 38,542 → 39,042 | 1.013× [0.981, 1.296] | 38,709 → 36,708 | 0.948× [0.936, 1.160] | 139,875 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 13,969 → 14 | 1.002× [0.997, 1.009] | 13,938 → 13,984 | 1.003× [1.000, 1.010] | 9,297 |
| Picco RSS, consolidamento | MiB | — | — | 14,609 → 14,781 | 1.012× [1.006, 1.017] | — |
| Picco RSS, caricamento sql | MiB | 8,156 → 8,156 | 1.000× [0.992, 1.015] | 8,156 → 8,156 | 0.996× [0.996, 1.010] | 9,297 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 252,64 → 252,64 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,516 → 6,547 | 1.005× [1.000, 1.007] | 6,516 → 6,547 | 1.005× [1.002, 1.005] | 6,500 |
| Picco RSS | MiB | 14,938 → 14,922 | 0.996× [0.992, 1.009] | 15,766 → 15,844 | 1.005× [1.002, 1.009] | 11,703 |
| Picco RSS, riapertura | MiB | 14,938 → 14,922 | 0.996× [0.992, 1.009] | 15,766 → 15,844 | 1.005× [1.002, 1.008] | 11,703 |
| Picco RSS, transazione con rollback | MiB | 14,906 → 14,906 | 0.997× [0.993, 1.009] | 15,734 → 15,844 | 1.007× [1.004, 1.007] | 11,688 |
| RSS corrente | MiB | 14,938 → 14,922 | 0.996× [0.992, 1.009] | 15,766 → 15,844 | 1.005× [1.002, 1.009] | 11,703 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,123 → 5,123 | 1.000× [1.000, 1.000] | 5,315 → 5,315 | 1.000× [1.000, 1.000] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,896 → 2,896 | 1.000× [1.000, 1.000] | 5,594 → 5,594 | 1.000× [1.000, 1.000] | 0,885 |
| Potenza media attribuita | W | 1,2683 → 1,2730 | 1.004× [0.963, 1.059] | 1,2027 → 1,1987 | 0.996× [0.947, 1.016] | 1,2879 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 60 → 62 | 1.016× [1.000, 1.288] | 130 → 134 | 1.031× [0.964, 1.181] | 54 |
| CPU totale per riga logica del carico | ns/riga | 3.675,70 → 3.627,21 | 0.990× [0.930, 1.004] | 4.780,94 → 4.784,15 | 1.005× [0.946, 1.053] | 5.069,02 |
| CPU di sistema | ms | 56,696 → 50,940 | 0.898× [0.802, 1.048] | 101,364 → 104,158 | 1.013× [0.774, 1.030] | 78,341 |
| CPU totale | ms | 367,570 → 362,721 | 0.990× [0.930, 1.004] | 478,094 → 478,415 | 1.005× [0.946, 1.053] | 506,902 |
| CPU utente | ms | 313,735 → 313,952 | 0.981× [0.952, 1.023] | 376,730 → 374,257 | 0.999× [0.992, 1.064] | 428,561 |
| Occupazione CPU del processo | % | 91,13 → 90,35 | 0.988× [0.971, 1.002] | 89,54 → 89,59 | 0.999× [0.967, 1.001] | 96,46 |
| RSS corrente a fine telemetria | MiB | 14,938 → 14,922 | 0.996× [0.992, 1.009] | 15,766 → 15,844 | 1.005× [1.002, 1.009] | 11,688 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,285 → 66,285 | 1.000× [1.000, 1.000] | 128,047 → 128,047 | 1.000× [1.000, 1.000] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 164,163 → 166,030 | 1.011× [0.967, 1.062] | 239,017 → 239,794 | 0.995× [0.948, 1.022] | 38,426 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 511,574 → 509,180 | 0.995× [0.992, 0.997] | 639,841 → 640,081 | 0.999× [0.994, 1.000] | 678,551 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.115,74 → 5.091,80 | 0.995× [0.992, 0.997] | 6.398,41 → 6.400,81 | 0.999× [0.994, 1.000] | 6.785,51 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 613 → 612 | 0.993× [0.987, 1.015] | 666 → 671 | 1.008× [1.003, 1.013] | 411 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,938 → 14,922 | 0.996× [0.992, 1.009] | 15,766 → 15,844 | 1.005× [1.002, 1.009] | 11,703 |
| Intervallo wall della telemetria | ms | 403,777 → 399,237 | 0.989× [0.941, 1.034] | 535,722 → 533,986 | 1.005× [0.979, 1.055] | 526,881 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 565,312 → 577,641 | 1.022× [0.973, 1.029] | 585,811 → 594,486 | 1.015× [0.988, 1.072] | 114,163 |
| Commit | ms | 565,312 → 577,641 | 1.022× [0.973, 1.029] | 585,811 → 594,486 | 1.015× [0.988, 1.072] | 9,184 |
| Caricamento con tutte le fasi previste | s | 3,431 → 3,374 | 0.981× [0.979, 1.011] | 4,585 → 4,550 | 0.993× [0.989, 1.000] | 3,304 |
| Righe, tutte le fasi previste | righe/s | 291.479,5 → 296.381,7 | 1.020× [0.989, 1.021] | 218.091,9 → 219.771,2 | 1.007× [1.000, 1.011] | 302.627,6 |
| Consolidamento | s | — | — | 1,155 → 1,149 | 1.004× [0.949, 1.005] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 530.898,28 → 508.440,11 | 0.949× [0.934, 1.056] | 528.597,10 → 553.036,17 | 1.000× [0.991, 1.103] | 42,62 |
| Caricamento durevole | s | 3,431 → 3,374 | 0.981× [0.979, 1.011] | 3,426 → 3,389 | 0.989× [0.984, 1.018] | 3,304 |
| Righe durevoli | righe/s | 291.479,5 → 296.381,7 | 1.020× [0.989, 1.021] | 291.868,9 → 295.046,5 | 1.011× [0.982, 1.016] | 302.627,6 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 57.886,45 → 53.358,38 | 0.922× [0.904, 0.953] | 58.139,53 → 55.839,72 | 0.998× [0.896, 1.015] | 54.199,95 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 113.633,78 → 133.782,84 | 1.040× [0.952, 1.231] | 132.009,72 → 124.220,52 | 1.011× [0.919, 1.166] | 16,83 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 129.728,61 → 119.872,46 | 0.915× [0.807, 1.007] | 118.931,52 → 140.193,47 | 1.092× [0.864, 1.296] | 4,74 |
| Caricamento SQL | s | 2,847 → 2,796 | 0.982× [0.971, 1.007] | 2,855 → 2,798 | 0.990× [0.978, 1.008] | 3,193 |
| Righe caricate | righe/s | 351.289,0 → 357.604,3 | 1.018× [0.993, 1.030] | 350.235,9 → 357.346,4 | 1.011× [0.992, 1.023] | 313.203,8 |
| Apertura e DDL | ms | 22,423 → 23,326 | 1.003× [0.932, 1.130] | 25,898 → 25,456 | 0.983× [0.928, 1.079] | 10,761 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 318.309,14 → 327.890,35 | 1.030× [0.962, 1.591] | 310.115,98 → 338.960,07 | 1.093× [1.024, 1.943] | 46.029,92 |
| Riapertura | µs | 380,333 → 374,458 | 0.985× [0.798, 1.171] | 381,208 → 330,416 | 0.867× [0.835, 0.970] | 952,334 |
| Transazione con rollback | µs | 72,459 → 68,334 | 0.943× [0.753, 1.162] | 75,792 → 58,125 | 0.767× [0.765, 1.003] | 20,208 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 29.361,33 → 29.232,59 | 0.996× [0.968, 1.043] | 28.490,19 → 29.821,01 | 1.037× [1.020, 1.059] | 7.453,43 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,109 → 0,123 | 1.203× [1.121, 1.413] | 0,115 → 0,128 | 1.129× [1.076, 1.172] | 24,187 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.042× [1.038, 1.154] | 0,001 → 0,001 | 0.928× [0.889, 1.091] | 23,456 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000875 → 0,000917 | 1.048× [1.001, 1.199] | 0,000875 → 0,000959 | 1.047× [0.950, 1.143] | 23,387 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 1.033× [0.907, 1.057] | 0,005 → 0,005 | 0.975× [0.859, 0.983] | 23,529 |
| Equi-JOIN · prima chiamata | µs | 79,042 → 72,208 | 0.884× [0.786, 1.145] | 82,500 → 63,250 | 0.898× [0.767, 0.979] | 37,042 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,708 → 16,458 | 1.156× [1.116, 1.173] | 14,208 → 14,792 | 1.003× [0.921, 1.224] | 17,250 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,417 → 13 | 1.043× [1.035, 1.060] | 12,334 → 13 | 1.023× [1.000, 1.081] | 15,500 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 28,667 → 31,083 | 1.084× [1.004, 1.117] | 28,208 → 30,417 | 1.058× [1.050, 1.176] | 23,792 |
| SUM filtrata · prima chiamata | ms | 84,118 → 82,829 | 0.978× [0.915, 1.046] | 78,101 → 75,197 | 0.950× [0.928, 1.041] | 59,850 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.870× [0.786, 1.081] | 0,002 → 0,002 | 1.077× [0.913, 1.189] | 59,915 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 0.972× [0.887, 1.091] | 0,001 → 0,002 | 1.057× [0.948, 1.124] | 57,752 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,034 → 0,031 | 1.049× [0.798, 1.153] | 0,031 → 0,033 | 0.951× [0.870, 1.077] | 60,321 |
| GROUP BY COUNT · prima chiamata | ms | 90,281 → 90,202 | 0.999× [0.915, 1.051] | 81,726 → 83,036 | 1.017× [0.962, 1.030] | 212,930 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.985× [0.946, 1.013] | 0,003 → 0,003 | 1.000× [0.845, 1.319] | 211,252 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.016× [1.016, 1.032] | 0,003 → 0,003 | 1.000× [0.928, 1.064] | 208,335 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,027 → 0,030 | 1.132× [0.958, 1.377] | 0,026 → 0,024 | 0.884× [0.876, 0.927] | 211,821 |
| Ricerca puntuale · prima chiamata | µs | 83 → 73,833 | 0.890× [0.628, 1.200] | 154,042 → 119 | 0.861× [0.773, 0.864] | 69,333 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,209 → 2,250 | 1.019× [0.825, 1.077] | 2,167 → 2,209 | 1.040× [0.768, 1.115] | 21,459 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2 | 0.980× [0.868, 1.000] | 2 → 2 | 1.044× [0.836, 1.083] | 18,791 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,458 → 6,125 | 0.974× [0.634, 1.043] | 7,250 → 5,958 | 0.822× [0.418, 0.867] | 24,250 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 169,958 → 164,792 | 0.960× [0.875, 1.306] | 365,125 → 316,750 | 0.922× [0.868, 0.970] | 164,666 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,125 → 32,750 | 1.004× [0.962, 1.014] | 32,667 → 32,500 | 0.982× [0.980, 1.015] | 133,833 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,500 → 31,750 | 1.012× [0.995, 1.012] | 31,709 → 31,375 | 0.991× [0.980, 1.009] | 130,167 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 38,292 → 38,542 | 1.002× [0.880, 1.030] | 43,791 → 37,209 | 0.876× [0.804, 0.922] | 137,333 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 256,109 → 256,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 13,938 → 14,141 | 1.010× [1.004, 1.017] | 13,984 → 14,109 | 1.009× [1.000, 1.013] | 9,500 |
| Picco RSS, consolidamento | MiB | — | — | 14,312 → 14,453 | 1.011× [1.007, 1.016] | — |
| Picco RSS, caricamento sql | MiB | 8,094 → 8,188 | 1.008× [0.992, 1.017] | 8,172 → 8,203 | 1.004× [0.996, 1.012] | 9,500 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,500 → 240,500 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 136,12 → 136,12 | 1.000× [1.000, 1.000] | 252,18 → 252,18 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,500 → 6,531 | 1.007× [1.002, 1.007] | 6,516 → 6,516 | 1.000× [0.998, 1.007] | 6,516 |
| Picco RSS | MiB | 14,906 → 15 | 1.007× [0.997, 1.009] | 15,562 → 15,594 | 1.005× [0.998, 1.009] | 11,891 |
| Picco RSS, riapertura | MiB | 14,906 → 15 | 1.007× [0.997, 1.009] | 15,547 → 15,594 | 1.005× [0.999, 1.009] | 11,891 |
| Picco RSS, transazione con rollback | MiB | 14,859 → 14,984 | 1.008× [0.998, 1.012] | 15,516 → 15,578 | 1.006× [0.999, 1.008] | 11,891 |
| RSS corrente | MiB | 14,906 → 15 | 1.007× [0.997, 1.009] | 15,562 → 15,594 | 1.005× [0.998, 1.009] | 11,781 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,186 → 5,186 | 1.000× [1.000, 1.000] | 5,360 → 5,360 | 1.000× [1.000, 1.012] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,941 | 1.000× [1.000, 1.000] | 5,632 → 5,632 | 1.000× [1.000, 1.012] | 0,881 |
| Potenza media attribuita | W | 1,3625 → 1,3806 | 1.016× [0.996, 1.018] | 1,2999 → 1,3097 | 1.006× [0.999, 1.013] | 1,3093 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 141 → 129 | 0.974× [0.915, 0.981] | 647 → 631 | 0.975× [0.947, 0.998] | 94 |
| CPU totale per riga logica del carico | ns/riga | 3.599,23 → 3.533,08 | 0.982× [0.975, 1.013] | 4.684,46 → 4.647,32 | 0.992× [0.992, 1.007] | 5.076,34 |
| CPU di sistema | ms | 480,464 → 493,628 | 1.027× [0.936, 1.080] | 956,465 → 953,632 | 1.010× [0.983, 1.014] | 735,440 |
| CPU totale | s | 3,599 → 3,533 | 0.982× [0.975, 1.013] | 4,684 → 4,647 | 0.992× [0.992, 1.007] | 5,076 |
| CPU utente | s | 3,087 → 3,054 | 0.989× [0.967, 1.003] | 3,727 → 3,680 | 0.988× [0.986, 1.014] | 4,342 |
| Occupazione CPU del processo | % | 98,38 → 98,35 | 1.000× [1.000, 1.001] | 97,17 → 97,68 | 1.004× [1.000, 1.006] | 99,41 |
| RSS corrente a fine telemetria | MiB | 14,906 → 15 | 1.007× [0.997, 1.009] | 15,562 → 15,594 | 1.005× [0.998, 1.009] | 11,766 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 4 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 854,197 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,657 → 0,657 | 1.000× [1.000, 1.000] | 1,259 → 1,259 | 1.000× [1.000, 1.012] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 184,081 → 187,740 | 1.020× [0.987, 1.025] | 268,654 → 270,937 | 1.010× [1.008, 1.012] | 39,134 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 4,983 → 4,973 | 0.998× [0.991, 1.010] | 6,237 → 6,234 | 1.000× [0.998, 1.000] | 6,695 |
| Energia attribuita per riga logica del carico | nJ/riga | 4.982,94 → 4.972,85 | 0.998× [0.991, 1.010] | 6.237,01 → 6.233,67 | 1.000× [0.998, 1.000] | 6.694,97 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 611 → 617 | 1.012× [0.995, 1.015] | 653 → 656 | 1.009× [0.997, 1.014] | 428 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,906 → 15 | 1.007× [0.997, 1.009] | 15,562 → 15,594 | 1.005× [0.998, 1.009] | 11,891 |
| Intervallo wall della telemetria | s | 3,657 → 3,586 | 0.981× [0.975, 1.014] | 4,798 → 4,758 | 0.992× [0.988, 1.001] | 5,111 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 79,91 → 78,10 | 1.009× [0.949, 1.023] | 80,89 → 79,45 | 0.981× [0.958, 0.994] | 82,93 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.099,41 → 1.055,21 | 0.986× [0.960, 1.067] | 1.100,01 → 1.092,96 | 0.994× [0.921, 1.001] | 48.990,55 |
| DELETE batch · frequenza di servizio | op/s | 74,71 → 72,70 | 1.008× [0.957, 1.019] | 75,57 → 74,10 | 0.977× [0.961, 0.995] | 82,77 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 92,56 → 91,37 | 1.034× [0.965, 1.043] | 91,49 → 92,20 | 0.996× [0.936, 1.008] | 84,20 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.234,88 → 3.307,50 | 1.022× [1.021, 1.045] | 3.226,67 → 3.355,97 | 1.024× [1.019, 1.063] | 17.569,80 |
| INSERT batch · frequenza di servizio | op/s | 90,04 → 88,84 | 1.034× [0.967, 1.043] | 89,02 → 89,72 | 0.998× [0.938, 1.008] | 83,78 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 79,51 → 76,82 | 0.997× [0.947, 1.051] | 77,94 → 78,50 | 1.007× [0.993, 1.020] | 89,73 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 639,10 → 621,51 | 0.979× [0.972, 0.986] | 607,49 → 615,03 | 1.012× [1.012, 1.018] | 28.474,09 |
| UPDATE batch · frequenza di servizio | op/s | 70,29 → 68,47 | 0.994× [0.951, 1.043] | 69,08 → 69,61 | 1.008× [0.995, 1.019] | 89,43 |
| Consolidamento | ms | 0 → 0 | — | 12,027 → 12,968 | 1.066× [1.050, 1.161] | 0 |
| Commit in preparazione | ms | 12,699 → 12,637 | 0.980× [0.921, 1.231] | 12,568 → 12,556 | 1.004× [0.999, 1.244] | 9,504 |
| Caricamento in preparazione | ms | 1,684 → 1,908 | 1.004× [0.871, 1.133] | 1,462 → 1,569 | 1.073× [1.055, 1.088] | 0,518 |
| Preparazione | ms | 35,790 → 36,645 | 1.017× [1.006, 1.310] | 46,268 → 47,493 | 1.026× [0.942, 1.163] | 19,163 |
| Apertura e schema in preparazione | ms | 21,306 → 22,414 | 1.076× [1.013, 1.401] | 21,138 → 21,394 | 1.012× [0.786, 1.182] | 9,236 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 92,81 → 90,79 | 0.998× [0.951, 1.029] | 93,36 → 91,31 | 0.993× [0.949, 1.002] | 83,39 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 22.975,07 → 22.253,16 | 0.994× [0.942, 1.010] | 18.470,94 → 18.073,64 | 0.965× [0.945, 1.038] | 88.193,07 |
| DELETE singolo · frequenza di servizio | op/s | 92,44 → 90,42 | 0.998× [0.951, 1.029] | 92,89 → 90,83 | 0.993× [0.949, 1.001] | 83,30 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 92,98 → 90,49 | 1.022× [0.971, 1.036] | 92,17 → 93,02 | 0.975× [0.966, 1.021] | 83,78 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 15.069,58 → 15.473,11 | 1.013× [0.944, 1.098] | 15.787,08 → 16.671,99 | 1.091× [0.985, 1.097] | 68.461,83 |
| INSERT singolo · frequenza di servizio | op/s | 92,40 → 89,96 | 1.021× [0.971, 1.036] | 91,63 → 92,50 | 0.975× [0.967, 1.022] | 83,68 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 90,41 → 88,83 | 1.037× [0.955, 1.054] | 90,22 → 90,76 | 1.005× [0.981, 1.044] | 89,65 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 10.488,46 → 11.037,53 | 1.053× [0.922, 1.135] | 11.292,42 → 11.615,76 | 1.053× [0.998, 1.080] | 53.805,65 |
| UPDATE singolo · frequenza di servizio | op/s | 89,63 → 88,12 | 1.037× [0.956, 1.053] | 89,53 → 90,03 | 1.005× [0.981, 1.044] | 89,48 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 13,242 → 13,588 | 0.997× [0.986, 1.038] | 13,031 → 13,285 | 1.036× [1.014, 1.043] | 11,954 |
| DELETE batch · P95 | ms | 15,510 → 16,831 | 1.000× [0.985, 1.121] | 15,301 → 16,096 | 1.023× [1.007, 1.073] | 12,077 |
| DELETE batch · P99 | ms | 17,924 → 17,544 | 1.060× [0.894, 1.110] | 16,374 → 16,645 | 1.017× [0.827, 1.244] | 17,928 |
| DELETE batch · minimo dei campioni | ms | 10,550 → 10,914 | 1.020× [0.957, 1.051] | 10,750 → 10,733 | 0.978× [0.960, 1.219] | 10,449 |
| DELETE batch · massimo dei campioni | ms | 19,135 → 18,839 | 0.955× [0.842, 1.088] | 16,612 → 19,078 | 1.148× [0.773, 1.245] | 18,923 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 12,474 → 12,798 | 1.000× [0.991, 1.053] | 12,236 → 12,472 | 1.021× [1.017, 1.036] | 11,936 |
| DELETE batch, commit e checkpoint · P95 | ms | 14,080 → 15,389 | 1.001× [0.997, 1.114] | 14,069 → 14,621 | 1.030× [1.010, 1.072] | 12,055 |
| DELETE batch, commit e checkpoint · P99 | ms | 17,214 → 16,843 | 1.061× [0.845, 1.179] | 15,256 → 15,612 | 0.994× [0.811, 1.285] | 17,909 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 9,938 → 10,226 | 0.999× [0.961, 1.038] | 10,165 → 9,918 | 0.975× [0.945, 1.228] | 10,432 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 18,549 → 17,241 | 0.996× [0.787, 1.046] | 15,763 → 18,321 | 1.162× [0.757, 1.326] | 18,899 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | µs | 759,917 → 761,458 | 1.040× [0.898, 1.040] | 753,479 → 764,458 | 0.998× [0.996, 1.027] | 21,146 |
| DELETE batch, esecuzione · P95 | ms | 1,522 → 1,520 | 0.998× [0.992, 1.021] | 1,505 → 1,510 | 0.999× [0.996, 1.007] | 0,025 |
| DELETE batch, esecuzione · P99 | ms | 1,538 → 1,558 | 1.013× [0.987, 1.029] | 1,523 → 1,525 | 1.002× [0.982, 1.014] | 0,028 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 584,792 → 566,250 | 0.977× [0.950, 1.002] | 579,667 → 580,416 | 1.000× [0.997, 1.001] | 8,166 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,560 → 1,577 | 1.006× [0.976, 1.495] | 1,551 → 1,534 | 0.986× [0.978, 1.010] | 0,028 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 10,989 → 11,349 | 0.971× [0.964, 1.049] | 11,061 → 11,280 | 1.003× [0.999, 1.077] | 11,882 |
| INSERT batch · P95 | ms | 12,678 → 12,811 | 0.983× [0.950, 1.018] | 12,713 → 12,515 | 0.984× [0.957, 1.069] | 12,007 |
| INSERT batch · P99 | ms | 14,159 → 14,033 | 1.058× [0.721, 1.183] | 13,552 → 13,329 | 0.973× [0.940, 1.107] | 12,821 |
| INSERT batch · minimo dei campioni | ms | 9,146 → 9,106 | 0.980× [0.899, 1.015] | 9,116 → 9,314 | 1.037× [1.022, 1.045] | 10,879 |
| INSERT batch · massimo dei campioni | ms | 15,288 → 17,710 | 1.013× [0.979, 1.229] | 15,473 → 13,380 | 1.072× [0.708, 1.236] | 15,804 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,569 → 11,051 | 0.981× [0.977, 1.051] | 10,768 → 10,984 | 1.003× [0.995, 1.080] | 11,828 |
| INSERT batch, commit e checkpoint · P95 | ms | 12,464 → 12,519 | 0.980× [0.922, 1.041] | 12,420 → 12,232 | 0.985× [0.965, 1.072] | 11,975 |
| INSERT batch, commit e checkpoint · P99 | ms | 13,883 → 13,427 | 1.048× [0.711, 1.186] | 13,277 → 12,770 | 0.971× [0.940, 1.087] | 12,744 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 8,922 → 8,865 | 0.981× [0.890, 1.024] | 8,818 → 9,078 | 1.041× [1.030, 1.046] | 10,835 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 14,848 → 17,186 | 1.023× [0.963, 1.247] | 15,176 → 12,832 | 1.076× [0.703, 1.231] | 15,718 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | µs | 286,604 → 287,958 | 0.981× [0.971, 1.010] | 282,854 → 279,125 | 0.987× [0.964, 0.988] | 58,666 |
| INSERT batch, esecuzione · P95 | µs | 564,500 → 542,584 | 0.962× [0.813, 0.992] | 559,208 → 547,625 | 0.972× [0.968, 0.989] | 74 |
| INSERT batch, esecuzione · P99 | µs | 585,542 → 566,208 | 0.971× [0.958, 0.995] | 575,750 → 560,583 | 0.970× [0.957, 0.975] | 81,791 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 214,208 → 204,542 | 0.975× [0.942, 0.983] | 207,167 → 210,291 | 1.008× [1.003, 1.022] | 22,292 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 635,875 → 605,125 | 0.952× [0.736, 1.026] | 600,250 → 568,333 | 0.947× [0.922, 0.969] | 83,792 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 13,855 → 13,986 | 0.992× [0.926, 1.062] | 14,419 → 13,967 | 0.979× [0.963, 1.002] | 11,038 |
| UPDATE batch · P95 | ms | 16,778 → 17,358 | 1.005× [0.977, 1.054] | 16,666 → 16,955 | 1.022× [0.976, 1.027] | 11,846 |
| UPDATE batch · P99 | ms | 17,816 → 20,843 | 1.160× [1.074, 1.174] | 17,438 → 18,238 | 1.029× [1.014, 1.112] | 12,046 |
| UPDATE batch · minimo dei campioni | ms | 12,008 → 11,944 | 1.003× [0.963, 1.018] | 12,048 → 11,776 | 0.976× [0.968, 1.017] | 10,794 |
| UPDATE batch · massimo dei campioni | ms | 19,728 → 23,906 | 1.216× [1.212, 1.218] | 18,982 → 18,349 | 1.000× [0.933, 1.014] | 17,990 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,382 → 12,601 | 0.996× [0.938, 1.078] | 12,751 → 12,511 | 0.981× [0.975, 1.002] | 11,001 |
| UPDATE batch, commit e checkpoint · P95 | ms | 14,759 → 15,052 | 1.000× [0.970, 1.020] | 14,525 → 14,902 | 1.026× [0.976, 1.027] | 11,802 |
| UPDATE batch, commit e checkpoint · P99 | ms | 15,481 → 19,689 | 1.241× [1.135, 1.272] | 15,189 → 15,902 | 1.033× [1.012, 1.206] | 12,020 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 10,978 → 10,800 | 0.999× [0.967, 1.005] | 11,137 → 10,861 | 0.976× [0.971, 1.021] | 10,762 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 17,623 → 21,585 | 1.238× [1.225, 1.253] | 18,002 → 16,035 | 0.944× [0.887, 1.017] | 17,947 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,272 → 1,381 | 1.075× [0.957, 1.090] | 1,439 → 1,367 | 0.957× [0.899, 0.979] | 0,035 |
| UPDATE batch, esecuzione · P95 | ms | 2,345 → 2,336 | 0.995× [0.989, 1.002] | 2,334 → 2,333 | 0.999× [0.999, 1.000] | 0,044 |
| UPDATE batch, esecuzione · P99 | ms | 2,358 → 2,366 | 0.997× [0.996, 1.005] | 2,347 → 2,349 | 1.000× [1.000, 1.008] | 0,058 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 901,416 → 897,291 | 1.002× [0.984, 1.019] | 903,250 → 904,875 | 1.002× [1.001, 1.003] | 13,292 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,365 → 2,370 | 0.999× [0.995, 1.011] | 2,366 → 2,368 | 1.003× [0.994, 1.007] | 0,079 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 10,862 → 10,911 | 0.998× [0.926, 1.084] | 10,883 → 10,902 | 1.002× [1.002, 1.049] | 11,967 |
| DELETE singolo · P95 | ms | 12,781 → 12,835 | 0.998× [0.928, 1.084] | 12,010 → 12,844 | 1.067× [1.000, 1.082] | 12,068 |
| DELETE singolo · P99 | ms | 13,787 → 13,826 | 0.967× [0.864, 1.003] | 12,874 → 13,789 | 1.014× [0.974, 1.088] | 14,002 |
| DELETE singolo · minimo dei campioni | ms | 8,856 → 8,881 | 1.002× [1.001, 1.011] | 8,891 → 8,862 | 1.002× [0.990, 1.122] | 10,827 |
| DELETE singolo · massimo dei campioni | ms | 16,816 → 16,813 | 1.000× [0.886, 1.189] | 17,030 → 13,923 | 0.818× [0.728, 1.219] | 14,924 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,823 → 10,877 | 0.999× [0.928, 1.085] | 10,843 → 10,864 | 1.002× [1.002, 1.050] | 11,952 |
| DELETE singolo, commit e checkpoint · P95 | ms | 12,720 → 12,773 | 0.998× [0.928, 1.084] | 11,986 → 12,766 | 1.064× [0.999, 1.080] | 12,057 |
| DELETE singolo, commit e checkpoint · P99 | ms | 13,747 → 13,762 | 0.965× [0.867, 1.001] | 12,777 → 12,941 | 1.012× [0.974, 1.013] | 13,989 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,823 → 8,850 | 1.002× [1.001, 1.011] | 8,855 → 8,830 | 1.001× [0.991, 1.124] | 10,811 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 16,740 → 16,738 | 1.000× [0.886, 1.187] | 17,004 → 13,860 | 0.815× [0.724, 1.326] | 14,911 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | µs | 38,146 → 38,270 | 0.971× [0.924, 1.112] | 37,084 → 35,042 | 0.935× [0.912, 0.964] | 11,646 |
| DELETE singolo, esecuzione · P95 | µs | 65,417 → 66,416 | 0.981× [0.959, 1.055] | 62,083 → 63,583 | 1.024× [0.971, 1.045] | 13,833 |
| DELETE singolo, esecuzione · P99 | µs | 74,875 → 77,917 | 1.073× [0.854, 1.086] | 66,750 → 70,375 | 1.027× [0.626, 1.086] | 15,458 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 21,708 → 22,417 | 1.039× [0.962, 1.138] | 21,708 → 25,292 | 1.117× [1.042, 1.181] | 4,083 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,081 → 0,082 | 0.948× [0.927, 1.136] | 1,125 → 1,249 | 1.110× [0.904, 1.526] | 0,022 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 10,693 → 10,847 | 0.975× [0.939, 1.056] | 10,866 → 10,726 | 1.031× [0.987, 1.039] | 11,895 |
| INSERT singolo · P95 | ms | 12,160 → 12,456 | 1.024× [0.975, 1.090] | 12,203 → 12,283 | 1.000× [0.971, 1.036] | 12,037 |
| INSERT singolo · P99 | ms | 13,644 → 12,984 | 0.939× [0.762, 1.101] | 14,500 → 12,708 | 0.876× [0.730, 1.053] | 14,629 |
| INSERT singolo · minimo dei campioni | ms | 8,782 → 8,773 | 0.983× [0.929, 1.037] | 8,840 → 8,898 | 1.024× [0.957, 1.147] | 10,902 |
| INSERT singolo · massimo dei campioni | ms | 16,006 → 15,622 | 1.118× [0.722, 1.120] | 17,437 → 12,954 | 0.723× [0.719, 1.126] | 14,960 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,648 → 10,770 | 0.975× [0.936, 1.056] | 10,818 → 10,676 | 1.032× [0.987, 1.040] | 11,878 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,122 → 12,354 | 1.019× [0.977, 1.087] | 12,168 → 12,193 | 1.003× [0.979, 1.035] | 12,019 |
| INSERT singolo, commit e checkpoint · P99 | ms | 13,515 → 12,899 | 0.940× [0.760, 1.100] | 14,401 → 12,645 | 0.878× [0.730, 1.054] | 14,600 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,725 → 8,722 | 0.983× [0.928, 1.037] | 8,789 → 8,836 | 1.023× [0.959, 1.148] | 10,892 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 15,878 → 15,584 | 1.120× [0.718, 1.125] | 17,393 → 12,865 | 0.721× [0.715, 1.130] | 14,946 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | µs | 61,604 → 56,521 | 0.917× [0.915, 1.047] | 56,437 → 51,771 | 0.917× [0.905, 1.033] | 14,354 |
| INSERT singolo, esecuzione · P95 | µs | 102,375 → 101,167 | 1.005× [0.899, 1.034] | 95,208 → 93,833 | 0.971× [0.930, 1.024] | 19,208 |
| INSERT singolo, esecuzione · P99 | µs | 126,750 → 134,291 | 1.127× [0.828, 1.203] | 102,125 → 104,750 | 0.965× [0.874, 1.081] | 22,500 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 30,792 → 30,916 | 0.997× [0.951, 1.071] | 30,166 → 31,959 | 1.085× [0.967, 1.126] | 5 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 133,958 → 136,334 | 1.111× [0.804, 1.218] | 119,250 → 107,500 | 0.901× [0.461, 0.980] | 24 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 11,023 → 11,124 | 0.961× [0.922, 1.051] | 11,138 → 10,726 | 0.959× [0.950, 1.017] | 11,031 |
| UPDATE singolo · P95 | ms | 12,514 → 12,651 | 1.026× [0.938, 1.059] | 12,211 → 12,272 | 1.005× [0.945, 1.079] | 11,984 |
| UPDATE singolo · P99 | ms | 13,113 → 13,382 | 1.021× [0.947, 1.043] | 12,880 → 12,922 | 0.994× [0.972, 1.021] | 14,979 |
| UPDATE singolo · minimo dei campioni | ms | 9,809 → 9,720 | 0.982× [0.980, 1.026] | 9,710 → 9,677 | 0.990× [0.966, 0.997] | 9,994 |
| UPDATE singolo · massimo dei campioni | ms | 16,284 → 15,486 | 0.923× [0.802, 0.951] | 13,100 → 18,642 | 1.278× [0.969, 1.509] | 15,037 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,895 → 11,039 | 0.965× [0.921, 1.053] | 11,043 → 10,642 | 0.959× [0.952, 1.018] | 11,007 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,430 → 12,537 | 1.030× [0.937, 1.062] | 12,149 → 12,200 | 1.004× [0.950, 1.080] | 11,967 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 12,960 → 13,292 | 1.026× [0.953, 1.043] | 12,810 → 12,803 | 0.996× [0.972, 1.024] | 14,957 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,595 → 9,637 | 1.004× [0.982, 1.026] | 9,642 → 9,611 | 0.994× [0.964, 0.997] | 9,963 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 16,155 → 15,380 | 0.918× [0.795, 0.952] | 12,983 → 18,548 | 1.277× [0.972, 1.520] | 15,013 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | µs | 86,416 → 81,666 | 0.942× [0.914, 1.129] | 79,458 → 77,729 | 0.965× [0.965, 0.992] | 17,854 |
| UPDATE singolo, esecuzione · P95 | µs | 155,625 → 148,541 | 0.973× [0.883, 1.056] | 152,958 → 146,500 | 0.986× [0.940, 0.998] | 25,458 |
| UPDATE singolo, esecuzione · P99 | µs | 189 → 156,833 | 0.961× [0.829, 1.056] | 162,625 → 159,417 | 1.023× [0.980, 1.034] | 35,500 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 53,917 → 52,792 | 0.994× [0.964, 1.036] | 52,750 → 55,542 | 1.060× [0.970, 1.148] | 6,166 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 191,250 → 166,458 | 0.821× [0.796, 0.929] | 169,959 → 182,208 | 1.027× [1.001, 1.072] | 40,500 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,609 → 80,938 | 1.004× [0.996, 1.010] | 80,688 → 80,375 | 1.000× [0.993, 1.004] | 0,020 |
| File principale | MiB | 66,125 → 66,125 | 1.000× [1.000, 1.000] | 66,422 → 66,422 | 1.000× [1.000, 1.000] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,431 → 1,431 | 1.000× [1.000, 1.000] | 1,427 → 1,427 | 1.000× [1.000, 1.000] | 600,800 |
| Potenza media attribuita | W | 0,0555 → 0,0520 | 0.992× [0.908, 0.997] | 0,0562 → 0,0534 | 0.950× [0.939, 0.975] | 0,0054 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 8.150 → 8.199 | 0.996× [0.985, 1.006] | 8.125 → 8.169 | 1.001× [0.988, 1.005] | 8.093 |
| CPU di sistema | ms | 727,595 → 733,264 | 1.003× [0.926, 1.069] | 677,378 → 692,125 | 0.988× [0.986, 1.022] | 336,716 |
| CPU totale | s | 1,572 → 1,620 | 0.990× [0.978, 1.038] | 1,568 → 1,575 | 0.992× [0.992, 1.011] | 0,384 |
| CPU utente | ms | 868,169 → 878,929 | 1.012× [0.979, 1.023] | 877,373 → 873,593 | 0.997× [0.996, 1.004] | 47,398 |
| Occupazione CPU del processo | % | 20,64 → 20,52 | 0.994× [0.954, 1.066] | 20,58 → 20,54 | 0.996× [0.980, 0.998] | 5,44 |
| RSS corrente a fine telemetria | MiB | 10,094 → 9,969 | 0.989× [0.983, 0.994] | 10,312 → 10,203 | 0.989× [0.988, 0.991] | 7,188 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 94,602 → 94,602 | 1.000× [1.000, 1.000] | 94,770 → 94,770 | 1.000× [1.000, 1.000] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 12,424 → 12,071 | 1.016× [0.964, 1.027] | 12,368 → 12,358 | 1.003× [0.969, 1.006] | 1,663 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 422,987 → 410,109 | 0.981× [0.883, 1.029] | 419,877 → 411,561 | 0.972× [0.934, 0.980] | 38,073 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 137 → 128 | 0.942× [0.870, 0.962] | 135 → 127 | 0.941× [0.927, 0.947] | 35 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,094 → 9,969 | 0.989× [0.983, 0.994] | 10,312 → 10,203 | 0.989× [0.988, 0.991] | 7,188 |
| Intervallo wall della telemetria | s | 7,615 → 7,837 | 0.984× [0.973, 1.037] | 7,662 → 7,669 | 0.997× [0.994, 1.032] | 7,056 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 82,56 → 82,03 | 1.008× [0.926, 1.011] | 83,66 → 84,15 | 1.001× [0.969, 1.029] | 84,89 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.128,01 → 1.210,99 | 1.091× [0.857, 1.212] | 1.253,81 → 1.151,62 | 0.918× [0.821, 1.083] | 49.540,88 |
| DELETE batch · frequenza di servizio | op/s | 76,92 → 76,83 | 1.013× [0.921, 1.024] | 78,43 → 79,03 | 1.006× [0.965, 1.014] | 84,73 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 96,93 → 97,20 | 0.966× [0.945, 1.012] | 95,73 → 97,86 | 1.016× [0.988, 1.046] | 88,94 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.787,46 → 3.663,25 | 1.005× [0.880, 1.207] | 3.740,41 → 3.706,36 | 0.991× [0.976, 1.139] | 17.349,14 |
| INSERT batch · frequenza di servizio | op/s | 94,51 → 94,49 | 0.972× [0.943, 1.012] | 93,12 → 95,33 | 1.016× [0.988, 1.049] | 88,46 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 79,68 → 81,24 | 0.982× [0.968, 1.020] | 79,32 → 83,83 | 1.031× [0.980, 1.064] | 86,39 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 779,63 → 740,37 | 0.950× [0.814, 1.014] | 771,92 → 779,95 | 1.011× [0.904, 1.186] | 28.532,30 |
| UPDATE batch · frequenza di servizio | op/s | 72,48 → 73,20 | 0.972× [0.965, 1.013] | 71,92 → 75,38 | 1.029× [0.972, 1.074] | 86,11 |
| Consolidamento | ms | 0 → 0 | — | 17,099 → 16,995 | 0.998× [0.994, 0.999] | 0 |
| Commit in preparazione | ms | 16,242 → 15,817 | 0.899× [0.815, 1.245] | 15,726 → 14,774 | 0.940× [0.876, 0.968] | 8,314 |
| Caricamento in preparazione | ms | 3,735 → 4,423 | 1.184× [1.007, 1.221] | 3,598 → 3,688 | 1.010× [0.788, 1.151] | 4,728 |
| Preparazione | ms | 42,060 → 41,396 | 0.984× [0.954, 1.149] | 57,700 → 56,007 | 0.956× [0.952, 0.991] | 21,973 |
| Apertura e schema in preparazione | ms | 20,255 → 21,815 | 1.047× [1.004, 1.113] | 21,210 → 20,587 | 0.976× [0.929, 1.007] | 8,960 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 95,19 → 97,60 | 0.972× [0.972, 1.025] | 93,95 → 96,21 | 1.002× [0.967, 1.038] | 89,09 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 24.821,56 → 25.149,42 | 1.127× [0.945, 1.279] | 3.136,68 → 3.006,58 | 1.064× [0.932, 1.109] | 86.799,15 |
| DELETE singolo · frequenza di servizio | op/s | 94,82 → 97,26 | 0.973× [0.972, 1.026] | 91,21 → 93,19 | 1.004× [0.966, 1.040] | 88,99 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 95,04 → 97,55 | 1.014× [0.985, 1.026] | 97,90 → 97,62 | 1.011× [0.949, 1.026] | 86,52 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 20.353,62 → 17.919,14 | 0.892× [0.833, 1.394] | 18.587,36 → 20.024,19 | 1.072× [1.067, 1.327] | 71.090,64 |
| INSERT singolo · frequenza di servizio | op/s | 94,62 → 97,02 | 1.017× [0.985, 1.025] | 97,31 → 97,14 | 1.011× [0.949, 1.027] | 86,41 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 94,80 → 93,70 | 0.982× [0.947, 1.016] | 93,24 → 94,15 | 1.010× [1.003, 1.035] | 88,18 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 12.215,91 → 11.888,82 | 0.920× [0.903, 1.139] | 11.813,35 → 12.732,76 | 1.047× [1.040, 1.185] | 46.065,22 |
| UPDATE singolo · frequenza di servizio | op/s | 93,95 → 92,97 | 0.981× [0.949, 1.015] | 92,52 → 93,45 | 1.010× [1.003, 1.036] | 87,99 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 12,822 → 12,786 | 0.997× [0.979, 1.042] | 12,596 → 12,726 | 1.011× [0.996, 1.043] | 11,914 |
| DELETE batch · P95 | ms | 14,687 → 14,551 | 0.981× [0.967, 1.148] | 14,118 → 14,831 | 1.020× [0.998, 1.051] | 12,012 |
| DELETE batch · minimo dei campioni | ms | 11,186 → 11,580 | 0.988× [0.974, 1.084] | 10,904 → 10,705 | 0.984× [0.819, 1.100] | 10,901 |
| DELETE batch · massimo dei campioni | ms | 14,970 → 14,704 | 0.982× [0.947, 1.452] | 16,587 → 15,499 | 0.904× [0.848, 1.011] | 15,101 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 12,071 → 11,961 | 0.997× [0.989, 1.053] | 11,783 → 11,957 | 1.012× [0.997, 1.048] | 11,890 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,434 → 13,181 | 1.006× [0.925, 1.085] | 13,527 → 13,328 | 0.985× [0.967, 1.009] | 12,000 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,489 → 10,717 | 1.016× [0.975, 1.076] | 10,305 → 10,041 | 0.978× [0.792, 1.133] | 10,873 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 14,048 → 13,555 | 0.965× [0.922, 1.478] | 15,118 → 13,998 | 0.879× [0.848, 1.013] | 15,077 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | µs | 750,458 → 766,542 | 0.997× [0.737, 1.171] | 749,187 → 749,562 | 1.001× [0.802, 1.103] | 20,667 |
| DELETE batch, esecuzione · P95 | ms | 1,476 → 1,502 | 1.003× [1.003, 1.396] | 0,937 → 1,503 | 1.593× [1.000, 1.748] | 0,025 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 603,208 → 583,917 | 0.968× [0.944, 1.075] | 590,291 → 585,209 | 0.984× [0.969, 0.991] | 8,750 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,490 → 1,534 | 1.030× [0.998, 1.330] | 1,497 → 1,513 | 1.019× [0.996, 1.029] | 0,028 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 10,178 → 10,729 | 1.054× [1.037, 1.061] | 10,225 → 10,717 | 1.048× [0.950, 1.058] | 10,999 |
| INSERT batch · P95 | ms | 11,832 → 12,036 | 1.066× [0.944, 1.111] | 11,910 → 11,523 | 0.950× [0.791, 0.968] | 11,967 |
| INSERT batch · minimo dei campioni | ms | 9,002 → 8,868 | 0.977× [0.960, 0.985] | 8,218 → 8,933 | 1.097× [1.002, 1.146] | 10,909 |
| INSERT batch · massimo dei campioni | ms | 11,861 → 12,716 | 1.074× [0.942, 1.148] | 12,001 → 11,666 | 0.972× [0.754, 0.974] | 13,051 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 9,936 → 10,414 | 1.049× [1.048, 1.050] | 9,993 → 10,393 | 1.040× [0.955, 1.055] | 10,939 |
| INSERT batch, commit e checkpoint · P95 | ms | 11,533 → 11,781 | 1.074× [0.948, 1.119] | 11,661 → 11,198 | 0.955× [0.785, 0.960] | 11,898 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 8,762 → 8,607 | 0.972× [0.967, 0.982] | 7,981 → 8,703 | 1.097× [1.005, 1.144] | 10,850 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 11,576 → 12,425 | 1.078× [0.946, 1.149] | 11,710 → 11,377 | 0.972× [0.744, 0.992] | 12,990 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | µs | 255,625 → 273,834 | 1.006× [0.878, 1.113] | 259,604 → 270,812 | 1.057× [0.847, 1.077] | 59,583 |
| INSERT batch, esecuzione · P95 | µs | 337,417 → 335,750 | 0.962× [0.727, 1.135] | 312,750 → 295,792 | 0.931× [0.885, 1.070] | 70,084 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 215,500 → 214,792 | 0.973× [0.878, 1.107] | 215,792 → 206 | 0.990× [0.945, 1.010] | 23,750 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 343,709 → 350,125 | 0.954× [0.639, 1.788] | 333,833 → 326,709 | 0.979× [0.576, 1.063] | 72,292 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 13,603 → 13,465 | 1.024× [0.990, 1.050] | 13,467 → 13,153 | 0.974× [0.945, 1.045] | 11,879 |
| UPDATE batch · P95 | ms | 15,185 → 15,340 | 0.979× [0.941, 1.033] | 15,191 → 15,062 | 0.992× [0.810, 1.112] | 12,952 |
| UPDATE batch · minimo dei campioni | ms | 11,822 → 12,387 | 1.051× [1.048, 1.086] | 11,735 → 11,844 | 0.961× [0.942, 1.071] | 10,088 |
| UPDATE batch · massimo dei campioni | ms | 16,827 → 16,231 | 0.961× [0.859, 1.059] | 16,039 → 15,372 | 0.958× [0.663, 1.065] | 15,985 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,430 → 12,282 | 1.023× [0.988, 1.031] | 12,126 → 11,925 | 0.974× [0.963, 1.041] | 11,848 |
| UPDATE batch, commit e checkpoint · P95 | ms | 13,761 → 13,149 | 0.997× [0.914, 1.018] | 14,130 → 13,065 | 0.925× [0.854, 1.027] | 12,920 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 10,854 → 11,330 | 1.053× [1.035, 1.082] | 10,764 → 10,817 | 0.961× [0.935, 1.079] | 10,055 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 14,510 → 13,919 | 0.954× [0.789, 1.068] | 14,781 → 13,130 | 0.888× [0.636, 1.077] | 15,950 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 1,161 → 1,183 | 0.990× [0.946, 1.057] | 1,156 → 1,166 | 1.022× [0.906, 1.080] | 0,032 |
| UPDATE batch, esecuzione · P95 | ms | 2,300 → 2,302 | 0.998× [0.671, 1.721] | 2,303 → 2,302 | 1.000× [0.553, 1.180] | 0,048 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 915,417 → 945,375 | 1.040× [1.030, 1.097] | 923,750 → 919,875 | 0.996× [0.973, 1.007] | 15,417 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,316 → 2,323 | 1.003× [0.988, 1.717] | 2,313 → 2,309 | 0.994× [0.586, 0.998] | 0,067 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 10,430 → 10,429 | 1.003× [1.000, 1.005] | 10,300 → 9,947 | 0.966× [0.957, 1.005] | 11,028 |
| DELETE singolo · P95 | ms | 11,882 → 11,858 | 0.995× [0.976, 1.087] | 12,798 → 11,881 | 0.919× [0.818, 0.999] | 12,029 |
| DELETE singolo · minimo dei campioni | ms | 8,911 → 8,845 | 0.993× [0.895, 1.006] | 8,847 → 8,896 | 0.999× [0.775, 1.272] | 9,958 |
| DELETE singolo · massimo dei campioni | ms | 11,905 → 11,868 | 0.998× [0.997, 1.082] | 21,078 → 20,316 | 0.952× [0.918, 1.040] | 12,111 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,392 → 10,387 | 1.004× [1.000, 1.005] | 10,272 → 9,922 | 0.966× [0.958, 1.003] | 11,016 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,821 → 11,799 | 0.995× [0.978, 1.085] | 12,741 → 11,841 | 0.917× [0.852, 1.001] | 12,008 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,884 → 8,817 | 0.992× [0.895, 1.007] | 8,816 → 8,866 | 0.999× [0.769, 1.273] | 9,945 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 11,874 → 11,837 | 0.999× [0.997, 1.083] | 15,442 → 14,412 | 0.924× [0.919, 1.029] | 12,098 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | µs | 33,562 → 33,584 | 0.920× [0.635, 1.087] | 33,438 → 31,666 | 0.940× [0.918, 0.950] | 11,146 |
| DELETE singolo, esecuzione · P95 | µs | 60,417 → 59,667 | 0.988× [0.763, 0.988] | 60,958 → 73,875 | 1.196× [1.036, 1.247] | 15,667 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,958 → 22,042 | 0.951× [0.736, 1.238] | 22,459 → 24,917 | 1.037× [1.026, 1.109] | 6,250 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,074 → 0,061 | 0.830× [0.778, 0.999] | 5,635 → 5,903 | 0.934× [0.902, 1.071] | 0,017 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 10,628 → 10,209 | 0.989× [0.961, 1.026] | 10,093 → 10,190 | 1.014× [1.002, 1.077] | 11,896 |
| INSERT singolo · P95 | ms | 11,654 → 11,488 | 0.956× [0.944, 1.067] | 11,886 → 11,630 | 0.978× [0.908, 1.031] | 11,988 |
| INSERT singolo · minimo dei campioni | ms | 8,855 → 9,098 | 0.998× [0.945, 1.134] | 8,776 → 8,716 | 0.988× [0.983, 1.017] | 10,011 |
| INSERT singolo · massimo dei campioni | ms | 11,848 → 11,587 | 0.978× [0.792, 1.068] | 12,680 → 11,855 | 0.865× [0.780, 1.031] | 12,754 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,577 → 10,171 | 0.990× [0.962, 1.026] | 10,042 → 10,151 | 1.014× [1.001, 1.077] | 11,879 |
| INSERT singolo, commit e checkpoint · P95 | ms | 11,610 → 11,431 | 0.956× [0.943, 1.069] | 11,845 → 11,575 | 0.977× [0.908, 1.032] | 11,972 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,802 → 9,050 | 0.994× [0.945, 1.135] | 8,701 → 8,666 | 0.992× [0.983, 1.019] | 9,997 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 11,796 → 11,499 | 0.975× [0.791, 1.066] | 12,554 → 11,806 | 0.871× [0.778, 1.033] | 12,726 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | µs | 46,604 → 47,416 | 1.006× [0.618, 1.036] | 48,730 → 44,354 | 0.932× [0.810, 0.946] | 13,604 |
| INSERT singolo, esecuzione · P95 | µs | 82,208 → 85,875 | 1.045× [0.717, 1.913] | 89,583 → 83,625 | 0.916× [0.837, 0.982] | 20,666 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 29,750 → 30,375 | 1.021× [0.715, 1.418] | 30 → 32,208 | 1.059× [1.053, 1.157] | 6,208 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 91,042 → 89,875 | 0.987× [0.738, 1.255] | 96,291 → 84,792 | 0.900× [0.683, 0.927] | 21,542 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 10,474 → 10,590 | 1.023× [0.988, 1.080] | 10,776 → 10,797 | 1.002× [0.960, 1.007] | 11,022 |
| UPDATE singolo · P95 | ms | 11,661 → 11,870 | 1.035× [0.934, 1.050] | 11,592 → 11,483 | 0.992× [0.970, 0.999] | 12,029 |
| UPDATE singolo · minimo dei campioni | ms | 9,742 → 9,882 | 1.024× [0.990, 1.028] | 9,904 → 9,658 | 0.985× [0.862, 0.987] | 10,820 |
| UPDATE singolo · massimo dei campioni | ms | 13,176 → 12,038 | 0.914× [0.896, 1.023] | 11,954 → 11,611 | 0.986× [0.966, 1.039] | 12,165 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,384 → 10,496 | 1.023× [0.988, 1.082] | 10,679 → 10,717 | 1.004× [0.958, 1.010] | 11,003 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 11,547 → 11,795 | 1.034× [0.933, 1.053] | 11,498 → 11,402 | 0.992× [0.972, 0.999] | 11,972 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,650 → 9,813 | 1.026× [0.987, 1.027] | 9,826 → 9,583 | 0.986× [0.853, 0.988] | 10,797 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 13,112 → 11,961 | 0.912× [0.896, 1.028] | 11,856 → 11,526 | 0.985× [0.960, 1.042] | 12,145 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | µs | 77,125 → 80,167 | 1.039× [0.941, 1.083] | 78,708 → 74,771 | 0.951× [0.894, 0.959] | 19,167 |
| UPDATE singolo, esecuzione · P95 | µs | 126,417 → 109,500 | 1.073× [0.797, 1.152] | 113,375 → 107,708 | 0.838× [0.779, 1.000] | 43,584 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 55,625 → 58,708 | 1.007× [0.771, 1.288] | 55,542 → 54,541 | 0.965× [0.940, 1.017] | 7,750 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 147,375 → 143,958 | 1.007× [0.887, 1.336] | 150,541 → 147,042 | 0.945× [0.867, 1.086] | 47,417 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 14,547 → 14,312 | 1.000× [0.984, 1.000] | 16,703 → 16,703 | 1.000× [0.973, 1.000] | 0,133 |
| File principale | MiB | 14,141 → 14,141 | 1.000× [1.000, 1.000] | 15,859 → 15,859 | 1.000× [1.000, 1.000] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,345 → 1,345 | 1.000× [1.000, 1.000] | 1,332 → 1,332 | 1.000× [1.000, 1.000] | 26,088 |
| Potenza media attribuita | W | 0,0966 → 0,0877 | 1.131× [0.754, 1.349] | 0,1050 → 0,1069 | 0.963× [0.876, 1.510] | 0,0062 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.621 → 1.608 | 0.992× [0.982, 1.004] | 1.611 → 1.621 | 1.006× [0.984, 1.019] | 1.531 |
| CPU di sistema | ms | 101,974 → 110,844 | 0.988× [0.784, 1.123] | 107,162 → 105,053 | 1.009× [0.870, 1.017] | 62,855 |
| CPU totale | ms | 368,624 → 389,387 | 0.973× [0.882, 1.103] | 375,520 → 374,124 | 0.996× [0.828, 1.082] | 76,505 |
| CPU utente | ms | 266,650 → 278,543 | 0.968× [0.927, 1.095] | 268,358 → 265,969 | 0.991× [0.811, 1.110] | 12,890 |
| Occupazione CPU del processo | % | 24,29 → 24,03 | 0.993× [0.883, 1.052] | 24,10 → 23,88 | 0.991× [0.882, 1.066] | 5,45 |
| RSS corrente a fine telemetria | MiB | 12,172 → 12,031 | 0.988× [0.981, 0.989] | 12,500 → 12,203 | 0.985× [0.971, 0.993] | 8,719 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 19,023 → 19,023 | 1.000× [1.000, 1.000] | 21,125 → 21,125 | 1.000× [1.000, 1.000] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 12,105 → 12,244 | 1.002× [0.953, 1.020] | 13,558 → 13,684 | 0.994× [0.985, 1.065] | 2,484 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 151,294 → 142,098 | 1.109× [0.791, 1.347] | 163,592 → 165,020 | 0.969× [0.889, 1.417] | 8,703 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 189 → 174 | 0.921× [0.898, 0.963] | 189 → 173 | 0.928× [0.865, 0.952] | 126 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 12,172 → 12,031 | 0.988× [0.981, 0.989] | 12,500 → 12,203 | 0.985× [0.971, 0.993] | 8,719 |
| Intervallo wall della telemetria | s | 1,571 → 1,554 | 0.998× [0.980, 1.049] | 1,558 → 1,544 | 1.006× [0.939, 1.015] | 1,395 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 86,88 → 81,68 | 0.948× [0.940, 1.119] | 87,22 → 81,88 | 0.939× [0.815, 0.960] | 115,71 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.603,56 → 1.634,28 | 1.019× [1.013, 1.081] | 1.604,35 → 1.610,20 | 0.999× [0.998, 1.022] | 104.344,20 |
| DELETE batch · frequenza di servizio | op/s | 82,41 → 77,79 | 0.954× [0.944, 1.115] | 82,72 → 77,98 | 0.943× [0.823, 0.962] | 115,57 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 94,75 → 86,05 | 0.920× [0.805, 0.986] | 91,52 → 85,77 | 0.937× [0.863, 0.954] | 88,35 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 4.379,83 → 4.347,04 | 0.983× [0.976, 1.037] | 4.410,15 → 4.452,69 | 1.002× [0.949, 1.019] | 37.037,49 |
| INSERT batch · frequenza di servizio | op/s | 92,74 → 84,38 | 0.921× [0.809, 0.985] | 89,66 → 84,16 | 0.939× [0.865, 0.955] | 88,13 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 80,77 → 79,62 | 0.986× [0.981, 1.025] | 84,80 → 79,98 | 0.970× [0.634, 1.047] | 91,23 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.065,72 → 1.064,13 | 1.002× [0.998, 1.011] | 1.059,87 → 1.071,13 | 1.011× [0.982, 1.024] | 39.258,79 |
| UPDATE batch · frequenza di servizio | op/s | 75,09 → 74,08 | 0.987× [0.983, 1.023] | 78,46 → 74,42 | 0.974× [0.655, 1.045] | 90,90 |
| Consolidamento | ms | 0 → 0 | — | 68,999 → 65,553 | 0.950× [0.923, 0.980] | 0 |
| Commit in preparazione | ms | 51,708 → 45,640 | 0.933× [0.848, 1.022] | 50,142 → 46,473 | 0.920× [0.895, 0.927] | 14,605 |
| Caricamento in preparazione | ms | 21,361 → 21,258 | 0.995× [0.956, 1.018] | 20,998 → 20,666 | 0.984× [0.966, 1.012] | 48,396 |
| Preparazione | ms | 93,585 → 87,275 | 0.955× [0.925, 0.959] | 160,253 → 151,488 | 0.940× [0.935, 0.965] | 72,692 |
| Apertura e schema in preparazione | ms | 21,430 → 20,243 | 0.945× [0.817, 1.046] | 21,897 → 20,800 | 0.962× [0.941, 1.008] | 9,612 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 94,36 → 94,13 | 1.000× [0.963, 1.039] | 43,25 → 42,72 | 0.994× [0.841, 1.070] | 78,73 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 40.269,00 → 39.823,19 | 0.990× [0.977, 1.113] | 64,53 → 67,09 | 1.014× [1.000, 1.051] | 94.990,82 |
| DELETE singolo · frequenza di servizio | op/s | 94,11 → 93,91 | 1.000× [0.963, 1.039] | 26,34 → 26,10 | 1.002× [0.923, 1.041] | 78,65 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 99,23 → 90,86 | 0.906× [0.900, 1.120] | 96,50 → 94,85 | 0.983× [0.967, 1.188] | 81,31 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 25.677,90 → 25.352,18 | 1.004× [0.985, 1.127] | 25.026,07 → 25.577,19 | 1.050× [1.022, 1.056] | 149.372,63 |
| INSERT singolo · frequenza di servizio | op/s | 98,85 → 90,53 | 0.907× [0.901, 1.119] | 96,14 → 94,52 | 0.983× [0.967, 1.187] | 81,26 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 94,07 → 87,18 | 0.979× [0.894, 1.090] | 86,98 → 85,51 | 1.021× [0.973, 1.026] | 86,33 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 10.243,24 → 11.363,59 | 1.109× [1.007, 1.140] | 9.315,58 → 10.527,83 | 1.133× [0.975, 1.165] | 91.371,49 |
| UPDATE singolo · frequenza di servizio | op/s | 93,21 → 86,44 | 0.979× [0.895, 1.090] | 86,17 → 84,71 | 1.023× [0.974, 1.026] | 86,25 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 12,014 → 12,862 | 1.012× [0.938, 1.071] | 11,803 → 12,807 | 1.085× [0.995, 1.166] | 8,979 |
| DELETE batch · minimo dei campioni | ms | 11,819 → 12,707 | 1.074× [0.939, 1.075] | 11,720 → 11,924 | 1.054× [1.013, 1.089] | 5,813 |
| DELETE batch · massimo dei campioni | ms | 12,568 → 12,995 | 1.034× [0.825, 1.059] | 12,911 → 13,740 | 1.083× [0.936, 1.551] | 12,054 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 11,400 → 12,254 | 1.025× [0.936, 1.075] | 11,189 → 12,197 | 1.090× [0.994, 1.176] | 8,971 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 11,208 → 12,098 | 1.079× [0.936, 1.079] | 11,092 → 11,308 | 1.058× [1.014, 1.095] | 5,797 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 11,922 → 12,374 | 1.038× [0.819, 1.063] | 12,297 → 13,135 | 1.090× [0.933, 1.577] | 12,041 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | µs | 619,958 → 610,167 | 0.984× [0.980, 0.992] | 618,416 → 624,708 | 1.003× [0.987, 1.011] | 8,959 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 617,625 → 607,541 | 0.984× [0.983, 0.993] | 614,167 → 611,667 | 0.996× [0.986, 0.998] | 7,375 |
| DELETE batch, esecuzione · massimo dei campioni | µs | 645,875 → 619,958 | 0.960× [0.826, 0.999] | 630,083 → 626,042 | 0.997× [0.962, 1.003] | 13,084 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 10,811 → 11,724 | 1.084× [1.001, 1.125] | 11,039 → 11,887 | 1.077× [1.069, 1.398] | 11,880 |
| INSERT batch · minimo dei campioni | ms | 10,676 → 10,932 | 1.024× [0.979, 1.223] | 10,568 → 11,812 | 1.084× [1.067, 1.118] | 10,182 |
| INSERT batch · massimo dei campioni | ms | 10,911 → 12,481 | 1.147× [1.063, 1.353] | 11,854 → 11,947 | 1.008× [1.008, 1.020] | 11,938 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,590 → 11,488 | 1.084× [1.001, 1.128] | 10,810 → 11,671 | 1.080× [1.070, 1.409] | 11,858 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 10,448 → 10,703 | 1.024× [0.977, 1.231] | 10,345 → 11,586 | 1.081× [1.068, 1.120] | 10,150 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 10,683 → 12,264 | 1.151× [1.066, 1.362] | 11,625 → 11,719 | 1.009× [1.008, 1.021] | 11,912 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | µs | 227,666 → 229,500 | 1.008× [0.958, 1.028] | 228,208 → 225,625 | 1.001× [0.989, 1.028] | 24,416 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 221,208 → 216,708 | 0.979× [0.951, 1.036] | 221,250 → 223,250 | 1.010× [0.963, 1.031] | 22,500 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 230,125 → 238,542 | 1.010× [0.984, 1.061] | 229,500 → 226,916 | 0.993× [0.983, 1.100] | 30,916 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 13,526 → 13,853 | 1.024× [1.016, 1.024] | 13,254 → 13,148 | 1.002× [0.916, 1.148] | 11,041 |
| UPDATE batch · minimo dei campioni | ms | 12,531 → 12,147 | 0.993× [0.880, 1.018] | 11,486 → 11,959 | 1.050× [0.965, 1.597] | 10,056 |
| UPDATE batch · massimo dei campioni | ms | 13,897 → 13,895 | 1.032× [1.000, 1.033] | 13,498 → 14,891 | 1.103× [0.922, 1.825] | 11,948 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,594 → 12,924 | 1.026× [1.018, 1.027] | 12,321 → 12,226 | 1.001× [0.911, 1.160] | 11,029 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 11,597 → 11,221 | 0.994× [0.869, 1.016] | 10,550 → 11,011 | 1.055× [0.963, 1.685] | 10,042 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 12,950 → 12,967 | 1.035× [1.001, 1.036] | 12,506 → 13,962 | 1.116× [0.918, 1.888] | 11,885 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | µs | 939,542 → 929,584 | 0.989× [0.988, 0.996] | 936,209 → 928 | 0.991× [0.990, 1.020] | 23,583 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 932,667 → 927,541 | 0.995× [0.992, 0.998] | 926,291 → 921,667 | 0.995× [0.985, 1.027] | 11,916 |
| UPDATE batch, esecuzione · massimo dei campioni | µs | 946,833 → 959,667 | 1.009× [0.986, 1.016] | 970,792 → 955 | 0.984× [0.956, 1.009] | 42,208 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 10,877 → 10,903 | 1.002× [0.916, 1.104] | 10,073 → 10,911 | 1.077× [1.003, 1.094] | 11,997 |
| DELETE singolo · minimo dei campioni | ms | 10,035 → 9,882 | 0.985× [0.910, 0.993] | 9,908 → 10,048 | 1.001× [0.984, 1.442] | 11,876 |
| DELETE singolo · massimo dei campioni | ms | 10,935 → 11,054 | 1.005× [0.989, 1.094] | 94,014 → 94,797 | 0.990× [0.942, 1.065] | 14,225 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,850 → 10,880 | 1.003× [0.916, 1.104] | 10,047 → 10,887 | 1.077× [1.003, 1.094] | 11,992 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 10,009 → 9,855 | 0.985× [0.909, 0.993] | 9,883 → 10,012 | 1.001× [0.984, 1.442] | 11,856 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 10,906 → 11,029 | 1.005× [0.989, 1.094] | 49,520 → 50,141 | 0.994× [0.889, 1.192] | 14,202 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | µs | 24,333 → 24,750 | 0.995× [0.924, 1.017] | 24,292 → 28,834 | 1.187× [1.068, 1.402] | 5,208 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 23,166 → 22,917 | 0.989× [0.877, 1.034] | 23,209 → 23,083 | 1.041× [0.991, 1.054] | 4,542 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,027 → 0,027 | 1.020× [0.893, 1.041] | 46,445 → 44,655 | 0.986× [0.951, 1.000] | 0,021 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 10,012 → 10,999 | 1.099× [0.852, 1.114] | 11,711 → 10,848 | 1.034× [0.815, 1.054] | 11,933 |
| INSERT singolo · minimo dei campioni | ms | 9,857 → 10,848 | 1.107× [0.917, 1.138] | 9,928 → 9,033 | 0.910× [0.666, 1.001] | 11,556 |
| INSERT singolo · massimo dei campioni | ms | 10,617 → 11,658 | 1.075× [0.914, 1.110] | 12,240 → 11,860 | 1.063× [0.968, 1.080] | 13,498 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 9,979 → 10,963 | 1.099× [0.852, 1.114] | 11,676 → 10,807 | 1.034× [0.815, 1.054] | 11,926 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,825 → 10,810 | 1.106× [0.917, 1.140] | 9,891 → 8,995 | 0.909× [0.664, 1.001] | 11,551 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 10,565 → 11,621 | 1.076× [0.913, 1.112] | 12,193 → 11,828 | 1.063× [0.967, 1.080] | 13,485 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | µs | 36,083 → 37,250 | 1.032× [0.780, 1.090] | 37,500 → 37,542 | 1.001× [0.901, 1.135] | 6,542 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 32,500 → 31,458 | 0.956× [0.947, 1.057] | 32,333 → 32,125 | 1.008× [0.924, 1.095] | 5,292 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 51,250 → 49,875 | 0.949× [0.898, 1.043] | 47,125 → 41,792 | 0.864× [0.751, 1.084] | 8,250 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 11,048 → 11,646 | 1.054× [0.868, 1.127] | 11,605 → 11,407 | 1.014× [0.926, 1.132] | 11,775 |
| UPDATE singolo · minimo dei campioni | ms | 9,714 → 10,737 | 0.980× [0.888, 1.194] | 10,555 → 11,046 | 0.956× [0.870, 1.050] | 11,058 |
| UPDATE singolo · massimo dei campioni | ms | 11,908 → 11,861 | 1.029× [0.986, 1.042] | 12,461 → 12,898 | 1.019× [0.942, 1.040] | 12,773 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,985 → 11,589 | 1.055× [0.867, 1.128] | 11,550 → 11,203 | 1.012× [0.914, 1.122] | 11,743 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,565 → 10,561 | 0.979× [0.879, 1.201] | 10,489 → 10,988 | 0.956× [0.884, 1.051] | 11,049 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 11,746 → 11,794 | 1.029× [0.995, 1.041] | 12,260 → 12,742 | 1.023× [0.941, 1.052] | 12,759 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | µs | 62,708 → 60,959 | 0.972× [0.773, 1.121] | 63,083 → 69,709 | 1.105× [1.029, 1.114] | 8,666 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 55,167 → 56,292 | 1.027× [0.904, 1.032] | 55,958 → 57,333 | 1.041× [0.993, 1.077] | 8,250 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 161,667 → 148,292 | 0.917× [0.724, 1.033] | 202,750 → 155,167 | 0.765× [0.748, 1.011] | 16,041 |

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
| Potenza media attribuita | W | 0,7046 → 0,7058 | 0.992× [0.977, 1.011] | 0,7992 → 0,8027 | 0.985× [0.926, 1.004] | 0,0596 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 244 → 237 | 0.984× [0.948, 1.004] | 293 → 292 | 1.003× [0.997, 1.010] | 233 |
| CPU di sistema | ms | 20,040 → 20,017 | 0.999× [0.995, 1.027] | 37,330 → 37,585 | 1.009× [0.868, 1.067] | 6,839 |
| CPU totale | ms | 176,238 → 178,185 | 1.015× [1.011, 1.017] | 257,426 → 257,767 | 0.995× [0.991, 1.005] | 23,674 |
| CPU utente | ms | 156,198 → 158,680 | 1.013× [1.013, 1.019] | 218,113 → 220,182 | 1.004× [0.984, 1.011] | 16,835 |
| Occupazione CPU del processo | % | 49,23 → 48,48 | 0.980× [0.971, 1.030] | 57,45 → 56,41 | 0.982× [0.944, 0.983] | 10,96 |
| RSS corrente a fine telemetria | MiB | 25,875 → 25,812 | 0.999× [0.995, 0.999] | 26,234 → 26,078 | 0.995× [0.994, 0.998] | 23,641 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,098 → 3,098 | 1.000× [1.000, 1.000] | 30,551 → 30,551 | 1.000× [1.000, 1.000] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 8,728 → 8,333 | 0.970× [0.955, 1.015] | 68,817 → 68,209 | 0.978× [0.949, 0.991] | 2,136 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 250,414 → 256,117 | 1.023× [0.997, 1.024] | 355,634 → 359,388 | 1.007× [0.976, 1.013] | 12,665 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 804 → 797 | 0.989× [0.988, 0.991] | 813 → 795 | 0.983× [0.978, 0.984] | 992 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,875 → 25,812 | 0.999× [0.995, 0.999] | 26,234 → 26,078 | 0.995× [0.994, 0.998] | 23,641 |
| Intervallo wall della telemetria | ms | 354,905 → 371,725 | 1.031× [0.985, 1.047] | 443,945 → 447,899 | 1.023× [1.009, 1.054] | 223,113 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 6,751 |
| Preparazione e interruzione del processo figlio | ms | 38,886 → 37,695 | 0.969× [0.938, 1.061] | 50,426 → 49,591 | 0.979× [0.974, 1.036] | 26,776 |
| Riapertura | µs | 277,250 → 266,458 | 0.972× [0.914, 1.019] | 276,584 → 268,167 | 0.952× [0.947, 0.980] | 569,666 |
| Preparazione | ms | 38,886 → 37,695 | 0.969× [0.938, 1.061] | 50,426 → 49,591 | 0.979× [0.974, 1.036] | 26,776 |
| Verifica dei risultati | µs | 280,125 → 287,666 | 1.027× [0.982, 1.121] | 337,208 → 337,541 | 0.989× [0.982, 1.043] | 178,958 |
| Durata totale del recupero nel processo padre | ms | 0,575 → 0,588 | 1.023× [0.975, 1.024] | 0,633 → 0,622 | 0.982× [0.967, 1.000] | 7,733 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 6,875 → 6,906 | 1.005× [1.005, 1.007] | 7,078 → 7,125 | 1.007× [1.004, 1.009] | 6,688 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,1259 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 319 → 326 | 1.029× [0.966, 1.042] | 338 → 330 | 0.976× [0.939, 0.985] | 766 |
| CPU totale | ms | 0,583 → 0,596 | 1.022× [0.974, 1.022] | 0,643 → 0,630 | 0.980× [0.965, 0.998] | 1,087 |
| CPU utente | µs | 261 → 258 | 1.000× [0.985, 1.012] | 303 → 301 | 0.993× [0.984, 1.013] | 325 |
| Occupazione CPU del processo | % | 101,38 → 101,32 | 0.999× [0.998, 0.999] | 101,57 → 101,29 | 0.998× [0.997, 0.998] | 13,99 |
| RSS corrente a fine telemetria | MiB | 6,875 → 6,906 | 1.005× [1.005, 1.007] | 7,078 → 7,125 | 1.007× [1.004, 1.009] | 6,672 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 2,021 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 8,082 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 0 → 0 | — | 0 → 0 | — | 973,291 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 94 → 95 | 1.011× [1.000, 1.011] | 107 → 109 | 1.009× [1.009, 1.019] | 86 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,875 → 6,906 | 1.005× [1.005, 1.007] | 7,078 → 7,125 | 1.007× [1.004, 1.009] | 6,688 |
| Intervallo wall della telemetria | ms | 0,575 → 0,588 | 1.023× [0.975, 1.024] | 0,633 → 0,622 | 0.982× [0.967, 1.000] | 7,733 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 7,267 |
| Preparazione e interruzione del processo figlio | ms | 46,327 → 48,398 | 1.021× [1.014, 1.045] | 63,707 → 61,608 | 0.967× [0.903, 1.061] | 31,344 |
| Riapertura | µs | 276,125 → 272,333 | 0.986× [0.947, 1.023] | 272,917 → 287,666 | 1.049× [1.014, 1.124] | 566,750 |
| Preparazione | ms | 46,327 → 48,398 | 1.021× [1.014, 1.045] | 63,707 → 61,608 | 0.967× [0.903, 1.061] | 31,344 |
| Verifica dei risultati | ms | 1,632 → 1,721 | 1.070× [1.054, 1.091] | 1,938 → 1,998 | 1.032× [0.948, 1.111] | 1,600 |
| Durata totale del recupero nel processo padre | ms | 1,911 → 2,007 | 1.051× [1.051, 1.075] | 2,226 → 2,298 | 1.032× [0.957, 1.115] | 9,665 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,250 → 8,297 | 1.006× [1.004, 1.009] | 8,469 → 8,516 | 1.006× [1.004, 1.006] | 8,172 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,3007 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 501 → 511 | 1.138× [1.020, 1.160] | 575 → 627 | 1.090× [0.836, 1.296] | 971 |
| CPU totale | ms | 1,919 → 2,015 | 1.051× [1.050, 1.076] | 2,235 → 2,308 | 1.033× [0.957, 1.118] | 2,529 |
| CPU utente | ms | 1,424 → 1,449 | 1.019× [1.018, 1.095] | 1,642 → 1,681 | 1.013× [1.001, 1.064] | 1,560 |
| Occupazione CPU del processo | % | 100,44 → 100,47 | 1.000× [0.999, 1.001] | 100,38 → 100,44 | 1.000× [1.000, 1.003] | 25,75 |
| RSS corrente a fine telemetria | MiB | 8,250 → 8,297 | 1.006× [1.004, 1.009] | 8,469 → 8,516 | 1.006× [1.004, 1.006] | 8,141 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,617 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 6,467 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0 → 0 | — | 0 → 0 | — | 2,926 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 183 → 184 | 1.005× [1.005, 1.016] | 196 → 198 | 1.005× [1.005, 1.010] | 180 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,250 → 8,297 | 1.006× [1.004, 1.009] | 8,469 → 8,516 | 1.006× [1.004, 1.006] | 8,172 |
| Intervallo wall della telemetria | ms | 1,911 → 2,007 | 1.051× [1.051, 1.075] | 2,226 → 2,298 | 1.032× [0.957, 1.115] | 9,665 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 13,860 → 12,057 | 0.873× [0.857, 0.985] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.151,40 → 9.140,95 | 0.991× [0.986, 1.047] | 6.846,49 → 6.786,47 | 0.984× [0.975, 1.011] | 8.791,84 |
| JOIN e aggregazione · frequenza di servizio | op/s | 6.880,92 → 6.768,38 | 1.019× [0.973, 1.028] | 5.541,89 → 5.455,60 | 0.984× [0.976, 1.025] | 5.221,08 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.967,45 → 4.924,84 | 0.987× [0.978, 1.008] | 4.275,14 → 4.184,65 | 0.971× [0.970, 1.001] | 4.516,12 |
| Commit in preparazione | ms | 11,698 → 10,736 | 0.918× [0.638, 1.084] | 11,748 → 11,546 | 0.991× [0.849, 1.566] | 8,533 |
| Caricamento in preparazione | ms | 1,474 → 1,496 | 1.015× [0.956, 1.027] | 1,457 → 1,427 | 1.002× [0.961, 1.034] | 0,532 |
| Preparazione | ms | 54,293 → 52,693 | 0.971× [0.925, 0.997] | 67,036 → 66,382 | 1.002× [0.961, 1.045] | 26,653 |
| Apertura e schema in preparazione | ms | 41,312 → 40,651 | 0.986× [0.974, 1.016] | 40,001 → 41,253 | 1.023× [0.972, 1.058] | 17,588 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 21.670,33 → 22.270,65 | 1.028× [0.993, 1.049] | 13.565,82 → 13.736,70 | 1.004× [0.997, 1.047] | 48.212,17 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.140,82 → 12.278,73 | 1.011× [0.994, 1.037] | 9.341,07 → 9.298,18 | 0.995× [0.990, 1.011] | 10.481,26 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 103,416 → 105,062 | 1.021× [0.950, 1.021] | 139,500 → 141,604 | 1.025× [1.013, 1.027] | 111,854 |
| Scansione completa · P95 | µs | 114,458 → 109,750 | 0.961× [0.951, 0.999] | 151,041 → 150,916 | 0.986× [0.864, 1.037] | 116,042 |
| Scansione completa · minimo dei campioni | µs | 102 → 102,458 | 1.004× [0.960, 1.026] | 138,166 → 139,334 | 1.010× [1.004, 1.016] | 110,625 |
| Scansione completa · massimo dei campioni | µs | 200,958 → 191,792 | 0.956× [0.937, 0.977] | 247,041 → 251,292 | 1.024× [0.906, 1.036] | 142,541 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 138,146 → 136,604 | 0.984× [0.977, 1.031] | 170,875 → 173,166 | 1.005× [1.002, 1.035] | 189,750 |
| JOIN e aggregazione · P95 | µs | 155,125 → 154,042 | 0.998× [0.947, 1.035] | 192,125 → 185,292 | 0.982× [0.793, 0.997] | 195,042 |
| JOIN e aggregazione · minimo dei campioni | µs | 136,334 → 134,417 | 0.979× [0.974, 1.020] | 168,708 → 169,792 | 1.008× [1.006, 1.020] | 187,792 |
| JOIN e aggregazione · massimo dei campioni | µs | 252,166 → 245,417 | 0.966× [0.955, 0.996] | 310,958 → 312,584 | 1.005× [0.917, 1.088] | 215,708 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 195,750 → 199,458 | 1.021× [0.993, 1.026] | 229,708 → 235,042 | 1.022× [1.014, 1.038] | 219,146 |
| Ordinamento non indicizzato · P95 | µs | 213,416 → 216,209 | 1.007× [1.006, 1.013] | 256,625 → 256,375 | 0.997× [0.929, 1.033] | 227,667 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 193,917 → 195,375 | 1.017× [0.980, 1.020] | 227,583 → 232,333 | 1.023× [1.015, 1.025] | 216,750 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 247 → 238,833 | 0.988× [0.963, 0.990] | 282,166 → 290,375 | 1.036× [0.955, 1.059] | 257,833 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 41,020 → 41,562 | 1.013× [0.951, 1.024] | 67,750 → 68,270 | 1.009× [0.975, 1.015] | 18,708 |
| JOIN di tre tabelle · P95 | µs | 61,333 → 53,208 | 0.852× [0.840, 0.882] | 84,792 → 81,333 | 0.959× [0.763, 0.996] | 29,667 |
| JOIN di tre tabelle · minimo dei campioni | µs | 37,042 → 36,458 | 0.984× [0.964, 1.017] | 62,042 → 62,875 | 1.012× [1.007, 1.021] | 18,250 |
| JOIN di tre tabelle · massimo dei campioni | µs | 111 → 107,834 | 0.956× [0.956, 0.993] | 168,292 → 157,708 | 0.917× [0.905, 0.949] | 38,584 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 79,626 → 78,771 | 0.989× [0.963, 1.014] | 103,770 → 104,334 | 1.006× [0.996, 1.015] | 91,542 |
| Funzione finestra di rango · P95 | µs | 90,667 → 88,334 | 0.974× [0.900, 1.020] | 114,292 → 114,958 | 1.001× [0.858, 1.015] | 107,167 |
| Funzione finestra di rango · minimo dei campioni | µs | 78,416 → 77,083 | 0.989× [0.971, 1.006] | 102,417 → 103,291 | 1.009× [0.994, 1.020] | 90,625 |
| Funzione finestra di rango · massimo dei campioni | µs | 108,167 → 102,541 | 0.948× [0.899, 0.967] | 133,417 → 132,583 | 0.994× [0.910, 1.064] | 132,833 |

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
| Potenza media attribuita | W | 1,0983 → 1,1254 | 1.025× [0.994, 1.029] | 0,8487 → 0,8280 | 0.976× [0.680, 0.982] | 0,9673 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,787 → 0,794 | 0.985× [0.961, 1.031] | 1,458 → 1,429 | 0.980× [0.906, 1.024] | 0,253 |
| CPU totale | ms | 12,966 → 12,830 | 0.989× [0.987, 1.007] | 16,033 → 16,167 | 1.014× [0.990, 1.018] | 14,075 |
| CPU utente | ms | 12,174 → 12,041 | 0.989× [0.989, 1.006] | 14,595 → 14,738 | 1.013× [0.999, 1.022] | 13,816 |
| Occupazione CPU del processo | % | 100,07 → 100,07 | 1.000× [1.000, 1.000] | 100,06 → 100,07 | 1.000× [1.000, 1.002] | 100,06 |
| RSS corrente a fine telemetria | MiB | 9,719 → 9,672 | 0.990× [0.990, 0.997] | 9,922 → 9,984 | 1.006× [0.998, 1.008] | 7,234 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,231 → 14,419 | 1.013× [1.001, 1.016] | 13,472 → 13,377 | 0.993× [0.672, 0.995] | 13,615 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 82 → 78 | 0.950× [0.940, 0.963] | 84 → 84 | 0.976× [0.925, 1.012] | 37 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,719 → 9,672 | 0.990× [0.990, 0.997] | 9,922 → 9,984 | 1.006× [0.998, 1.008] | 7,234 |
| Intervallo wall della telemetria | ms | 12,957 → 12,821 | 0.989× [0.987, 1.007] | 16,024 → 16,156 | 1.013× [0.988, 1.018] | 14,067 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 19,010 → 18,090 | 0.710× [0.690, 0.955] | 0 |
| Scansione completa · frequenza di servizio | op/s | 1.019,80 → 1.027,63 | 1.011× [1.000, 1.011] | 826,17 → 799,52 | 0.978× [0.962, 1.000] | 917,75 |
| JOIN e aggregazione · frequenza di servizio | op/s | 381,18 → 382,34 | 1.006× [0.978, 1.008] | 353,19 → 362,81 | 1.023× [0.971, 1.042] | 536,47 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 370,60 → 371,79 | 1.000× [1.000, 1.011] | 343,22 → 342,21 | 0.997× [0.973, 1.009] | 407,50 |
| Commit in preparazione | ms | 13,736 → 16,734 | 1.000× [0.893, 1.436] | 13,866 → 13,751 | 0.995× [0.991, 1.060] | 8,216 |
| Caricamento in preparazione | ms | 3,666 → 3,598 | 0.989× [0.979, 1.004] | 3,608 → 3,464 | 0.969× [0.960, 0.998] | 4,768 |
| Preparazione | ms | 59,623 → 59,896 | 0.989× [0.935, 1.005] | 77,164 → 77,768 | 0.934× [0.893, 1.033] | 29,401 |
| Apertura e schema in preparazione | ms | 41,951 → 39,823 | 0.949× [0.884, 0.984] | 39,559 → 40,431 | 1.063× [0.948, 1.064] | 16,318 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 16.333,43 → 15.611,10 | 1.016× [0.950, 1.027] | 10.854,21 → 11.620,15 | 1.015× [1.004, 1.123] | 41.775,24 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.528,08 → 11.421,12 | 0.996× [0.973, 0.999] | 8.658,40 → 8.815,83 | 1.015× [0.995, 1.051] | 10.061,31 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,948 → 0,939 | 0.990× [0.985, 0.996] | 1,163 → 1,221 | 1.040× [1.019, 1.049] | 1,055 |
| Scansione completa · minimo dei campioni | ms | 0,935 → 0,936 | 1.003× [0.983, 1.003] | 1,150 → 1,181 | 1.023× [1.016, 1.037] | 1,047 |
| Scansione completa · massimo dei campioni | ms | 1,210 → 1,203 | 0.990× [0.989, 1.021] | 1,519 → 1,414 | 0.925× [0.918, 0.999] | 1,315 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 2,591 → 2,588 | 1.002× [0.999, 1.020] | 2,816 → 2,747 | 0.978× [0.970, 1.028] | 1,861 |
| JOIN e aggregazione · minimo dei campioni | ms | 2,571 → 2,567 | 1.005× [0.999, 1.020] | 2,709 → 2,723 | 1.014× [1.001, 1.039] | 1,841 |
| JOIN e aggregazione · massimo dei campioni | ms | 2,876 → 2,775 | 0.965× [0.959, 1.044] | 3,002 → 2,845 | 0.948× [0.905, 1.017] | 1,892 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,701 → 2,699 | 1.002× [0.986, 1.006] | 2,911 → 2,905 | 1.006× [0.992, 1.021] | 2,431 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,595 → 2,593 | 0.999× [0.989, 1.003] | 2,841 → 2,876 | 1.012× [0.988, 1.035] | 2,407 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,808 → 2,775 | 0.988× [0.981, 0.999] | 3,062 → 3,016 | 0.984× [0.984, 1.048] | 2,579 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 53,250 → 50,979 | 0.974× [0.852, 0.989] | 78,750 → 77,084 | 1.001× [0.887, 1.012] | 20,313 |
| JOIN di tre tabelle · minimo dei campioni | µs | 43,041 → 43,500 | 0.991× [0.987, 1.107] | 71,042 → 70,750 | 0.996× [0.958, 1.065] | 16,417 |
| JOIN di tre tabelle · massimo dei campioni | µs | 113,167 → 111,750 | 0.987× [0.945, 1.049] | 163,583 → 155,875 | 0.965× [0.845, 1.007] | 40,166 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 85,146 → 85,417 | 1.005× [0.999, 1.035] | 112,729 → 111,729 | 0.993× [0.943, 0.999] | 94,354 |
| Funzione finestra di rango · minimo dei campioni | µs | 79,875 → 81,375 | 1.006× [0.997, 1.033] | 108,583 → 108,250 | 0.991× [0.986, 1.027] | 90,625 |
| Funzione finestra di rango · massimo dei campioni | µs | 99,958 → 97,625 | 0.977× [0.973, 0.980] | 132,166 → 125,792 | 0.953× [0.945, 0.964] | 131,083 |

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
| Potenza media attribuita | W | 1,4195 → 1,4194 | 0.999× [0.994, 1.001] | 1,3588 → 1,3683 | 1.010× [0.988, 1.017] | 1,1419 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [1.000, 1.000] | 19 → 16 | 0.842× [0.800, 1.000] | 0 |
| CPU di sistema | ms | 10,936 → 10,910 | 0.998× [0.990, 1.034] | 11,875 → 11,112 | 0.936× [0.903, 1.002] | 0,445 |
| CPU totale | ms | 55,744 → 55,453 | 0.997× [0.991, 1.010] | 61,485 → 61,170 | 0.995× [0.978, 1.029] | 49,138 |
| CPU utente | ms | 44,808 → 44,627 | 0.997× [0.992, 1.004] | 49,610 → 50,058 | 1.009× [0.997, 1.035] | 48,722 |
| Occupazione CPU del processo | % | 98,79 → 98,81 | 1.000× [1.000, 1.001] | 98,88 → 98,92 | 1.001× [1.000, 1.001] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,781 → 11,734 | 0.996× [0.989, 1.000] | 12,078 → 12,031 | 0.997× [0.992, 1.008] | 9,375 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 35,443 → 35,626 | 1.004× [0.991, 1.008] | 32,161 → 32,344 | 1.006× [0.973, 1.022] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 80,011 → 79,732 | 0.995× [0.992, 1.003] | 84,783 → 84,798 | 1.005× [0.996, 1.016] | 56,099 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 134 → 129 | 0.963× [0.914, 1.000] | 136 → 132 | 0.993× [0.934, 1.031] | 167 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,781 → 11,734 | 0.996× [0.989, 1.000] | 12,078 → 12,031 | 0.997× [0.992, 1.008] | 9,375 |
| Intervallo wall della telemetria | ms | 56,428 → 56,139 | 0.996× [0.992, 1.009] | 62,187 → 61,835 | 0.994× [0.979, 1.028] | 49,128 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 71,160 → 63,417 | 0.879× [0.877, 1.047] | 0 |
| Scansione completa · frequenza di servizio | op/s | 96,83 → 96,53 | 0.997× [0.972, 0.998] | 79,25 → 78,79 | 1.002× [0.977, 1.014] | 87,85 |
| JOIN e aggregazione · frequenza di servizio | op/s | 50,36 → 51,22 | 1.021× [0.997, 1.023] | 44,95 → 44,62 | 0.999× [0.989, 1.005] | 42,34 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 44,11 → 43,54 | 0.987× [0.983, 0.993] | 40,11 → 39,91 | 0.995× [0.992, 1.001] | 29,58 |
| Commit in preparazione | ms | 51,550 → 51,841 | 1.003× [0.894, 1.056] | 52,584 → 50,489 | 0.970× [0.847, 1.031] | 12,009 |
| Caricamento in preparazione | ms | 21,457 → 21,456 | 1.011× [1.000, 1.023] | 21,284 → 21,567 | 1.013× [1.009, 1.031] | 48,702 |
| Preparazione | ms | 114,331 → 115,145 | 1.007× [0.948, 1.022] | 186,129 → 176,484 | 0.948× [0.912, 1.046] | 75,716 |
| Apertura e schema in preparazione | ms | 42,067 → 41,501 | 0.990× [0.987, 1.004] | 41,388 → 41,771 | 1.009× [1.000, 1.077] | 15,404 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 10.039,05 → 10.866,30 | 1.082× [0.910, 1.116] | 6.746,64 → 7.091,49 | 1.053× [1.026, 1.060] | 19.742,30 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.156,55 → 9.894,20 | 0.960× [0.956, 1.030] | 7.679,17 → 7.757,79 | 1.010× [0.977, 1.010] | 7.546,41 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 10,590 → 10,257 | 0.999× [0.969, 1.053] | 13,004 → 12,997 | 0.996× [0.971, 1.019] | 11,111 |
| Scansione completa · minimo dei campioni | ms | 9,501 → 9,542 | 1.006× [0.998, 1.021] | 11,699 → 12,065 | 1.033× [0.995, 1.037] | 10,500 |
| Scansione completa · massimo dei campioni | ms | 10,910 → 11,197 | 1.019× [1.012, 1.026] | 13,272 → 13,322 | 1.004× [0.955, 1.019] | 12,537 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 19,944 → 19,586 | 0.979× [0.974, 1.000] | 22,139 → 22,363 | 1.010× [1.007, 1.021] | 23,627 |
| JOIN e aggregazione · minimo dei campioni | ms | 19,658 → 19,326 | 0.987× [0.972, 1.009] | 22,035 → 22,213 | 1.008× [0.973, 1.012] | 23,307 |
| JOIN e aggregazione · massimo dei campioni | ms | 20,012 → 19,799 | 0.982× [0.978, 0.999] | 22,580 → 22,646 | 1.003× [0.975, 1.015] | 23,870 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 22,860 → 22,927 | 1.010× [1.002, 1.017] | 25,216 → 25,203 | 0.998× [0.997, 1.013] | 33,852 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 21,914 → 22,169 | 1.012× [1.001, 1.013] | 24,125 → 24,279 | 1.009× [1.000, 1.013] | 33,079 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 23,259 → 23,687 | 1.017× [1.006, 1.032] | 25,644 → 25,710 | 1.003× [0.987, 1.017] | 34,087 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 81,042 → 85,917 | 1.059× [0.913, 1.173] | 122,375 → 120,583 | 0.960× [0.943, 0.985] | 48,250 |
| JOIN di tre tabelle · minimo dei campioni | µs | 70,542 → 72,333 | 0.966× [0.897, 1.190] | 110,083 → 110,834 | 1.007× [0.966, 1.155] | 44,750 |
| JOIN di tre tabelle · massimo dei campioni | µs | 147,209 → 131 | 0.908× [0.805, 1.017] | 213,583 → 197,417 | 0.924× [0.822, 0.988] | 54,833 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 96,250 → 100,833 | 1.048× [0.954, 1.089] | 125,125 → 129,750 | 1.039× [1.029, 1.053] | 135,833 |
| Funzione finestra di rango · minimo dei campioni | µs | 91,625 → 98 | 1.048× [1.026, 1.070] | 123,750 → 124,041 | 1.038× [1.002, 1.039] | 122,959 |
| Funzione finestra di rango · massimo dei campioni | µs | 105,834 → 104,167 | 0.987× [0.939, 1.031] | 140,792 → 132,917 | 0.944× [0.896, 0.997] | 143,375 |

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
| Potenza media attribuita | W | 1,4096 → 1,4274 | 1.002× [0.994, 1.017] | 1,3454 → 1,3506 | 1.002× [0.998, 1.020] | 1,3885 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 12 → 13 | 1.000× [1.000, 1.083] | 13 → 12 | 0.923× [0.750, 1.000] | 7 |
| CPU di sistema | ms | 28,052 → 26,796 | 1.015× [0.938, 1.070] | 33,622 → 32,471 | 0.979× [0.902, 0.990] | 12,104 |
| CPU totale | ms | 185,994 → 185,292 | 1.005× [0.991, 1.010] | 207,316 → 208,314 | 1.005× [0.985, 1.012] | 232,308 |
| CPU utente | ms | 157,942 → 158,403 | 1.001× [1.000, 1.003] | 173,714 → 175,843 | 1.010× [1.001, 1.016] | 220,386 |
| Occupazione CPU del processo | % | 98,96 → 99,15 | 1.002× [1.000, 1.002] | 99,02 → 99,04 | 1.000× [1.000, 1.003] | 99,45 |
| RSS corrente a fine telemetria | MiB | 36,234 → 36,344 | 1.004× [1.002, 1.261] | 36,609 → 36,656 | 1.001× [1.000, 1.004] | 26,547 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 48,074 → 48,368 | 0.995× [0.993, 1.011] | 43,134 → 42,954 | 0.995× [0.991, 1.016] | 20,482 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 264,925 → 265,187 | 1.006× [0.999, 1.010] | 281,811 → 283,501 | 1.006× [1.004, 1.007] | 323,914 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.712 → 1.716 | 1.002× [1.000, 1.746] | 1.715 → 1.713 | 0.998× [0.998, 1.003] | 1.177 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 37,281 → 37,438 | 1.004× [1.003, 1.300] | 37,594 → 37,703 | 1.003× [1.002, 1.004] | 26,547 |
| Intervallo wall della telemetria | ms | 187,942 → 186,801 | 1.005× [0.989, 1.007] | 209,468 → 210,344 | 1.005× [0.985, 1.009] | 233,436 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 9,970 → 9,836 | 0.897× [0.852, 0.993] | 0 |
| Commit in preparazione | ms | 13,245 → 13,213 | 0.998× [0.933, 1.118] | 14,126 → 14,234 | 1.002× [0.894, 1.081] | 9,479 |
| Caricamento in preparazione | ms | 2,183 → 2,501 | 1.018× [1.000, 1.146] | 1,858 → 1,889 | 1.017× [0.994, 1.194] | 1,460 |
| Preparazione | ms | 36,303 → 36,896 | 1.049× [1.016, 1.054] | 45,117 → 47,386 | 1.036× [0.971, 1.061] | 20,317 |
| Apertura e schema in preparazione | ms | 20,259 → 21,168 | 1.072× [0.996, 1.098] | 19,800 → 21,578 | 1.079× [1.078, 1.145] | 9,971 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 9.449,57 → 9.138,82 | 0.982× [0.962, 0.994] | 9.563,09 → 9.427,82 | 0.983× [0.978, 0.995] | 16.358,68 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 5.419,83 → 5.246,57 | 0.993× [0.947, 1.000] | 5.447,11 → 5.421,38 | 0.988× [0.986, 1.004] | 8.334,46 |
| Chiave TEXT presente · frequenza di servizio | op/s | 56.630,53 → 52.526,86 | 0.938× [0.911, 0.979] | 57.520,88 → 56.681,37 | 0.979× [0.941, 0.985] | 157.945,94 |
| Chiave TEXT assente · frequenza di servizio | op/s | 299.061,84 → 259.317,27 | 0.869× [0.853, 1.024] | 298.655,45 → 296.329,66 | 0.992× [0.912, 1.045] | 224.888,40 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.821,93 → 21.993,36 | 0.968× [0.964, 0.991] | 23.070,50 → 22.805,24 | 0.996× [0.989, 1.003] | 59.596,21 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 112,53 → 108,13 | 1.036× [0.961, 1.041] | 112,12 → 112,47 | 0.929× [0.917, 1.012] | 99,97 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 422,77 → 392,45 | 0.976× [0.928, 1.007] | 397,10 → 379,59 | 0.958× [0.886, 1.045] | 59.176,04 |
| UPDATE TEXT · frequenza di servizio | op/s | 89,83 → 86,59 | 1.014× [0.964, 1.030] | 88,62 → 86,90 | 0.953× [0.910, 0.999] | 99,78 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 102,896 → 103,042 | 1.004× [1.001, 1.009] | 103,083 → 104,770 | 1.007× [0.997, 1.022] | 58,916 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 119,750 → 143,208 | 1.120× [1.019, 1.206] | 119,667 → 120 | 1.003× [0.900, 1.056] | 72,459 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 134,500 → 146,959 | 1.118× [1.093, 1.172] | 121,167 → 125 | 1.050× [1.011, 1.130] | 78,292 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 101,875 → 102,125 | 1.004× [1.002, 1.004] | 102 → 103,875 | 1.010× [0.997, 1.022] | 53,042 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 142,250 → 166,834 | 1.172× [0.996, 1.173] | 136,458 → 143 | 1.073× [1.018, 1.227] | 83,792 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 179,333 → 178,188 | 0.991× [0.986, 1.022] | 180,396 → 180,875 | 1.002× [0.989, 1.013] | 114,417 |
| LIKE TEXT non indicizzato · P95 | µs | 216,208 → 237,084 | 1.059× [1.013, 1.215] | 215,375 → 214,667 | 0.997× [0.883, 1.022] | 140,375 |
| LIKE TEXT non indicizzato · P99 | µs | 257,541 → 288,208 | 1.122× [1.092, 1.228] | 226,917 → 222,333 | 1.049× [0.956, 1.162] | 168,625 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 177,583 → 175,875 | 0.990× [0.985, 1.024] | 178,542 → 178,708 | 1.006× [0.987, 1.011] | 110,750 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 266,750 → 340,666 | 1.274× [1.195, 1.307] | 261,125 → 272,708 | 1.037× [0.980, 1.220] | 194,792 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 15,854 → 16,083 | 1.017× [1.010, 1.019] | 15,896 → 15,917 | 1.003× [1.001, 1.007] | 5,750 |
| Chiave TEXT presente · P95 | µs | 19,167 → 23,667 | 1.218× [1.194, 1.235] | 19,208 → 19,375 | 1.053× [1.009, 1.150] | 7,458 |
| Chiave TEXT presente · P99 | µs | 28,875 → 41,375 | 1.370× [1.085, 1.812] | 26,709 → 30,709 | 1.185× [1.017, 1.239] | 10,667 |
| Chiave TEXT presente · minimo dei campioni | µs | 15,541 → 15,708 | 1.011× [1.011, 1.013] | 15,459 → 15,667 | 1.008× [1.005, 1.014] | 5,416 |
| Chiave TEXT presente · massimo dei campioni | µs | 132,417 → 157,958 | 1.148× [0.995, 1.736] | 126,375 → 135,459 | 1.117× [1.030, 1.618] | 34,208 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 1,375 → 1,458 | 1.060× [0.943, 1.091] | 1,375 → 1,396 | 1.000× [1.000, 1.015] | 4,188 |
| Chiave TEXT assente · P95 | µs | 1,709 → 2,292 | 1.341× [1.050, 1.587] | 1,708 → 1,833 | 1.073× [0.981, 1.080] | 5,167 |
| Chiave TEXT assente · P99 | µs | 4,500 → 5,208 | 0.812× [0.593, 2.394] | 2,458 → 2,792 | 1.136× [0.971, 1.270] | 6,167 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,292 → 1,292 | 1.000× [0.968, 1.033] | 1,250 → 1,291 | 1.000× [0.968, 1.034] | 4 |
| Chiave TEXT assente · massimo dei campioni | µs | 188,875 → 221 | 1.170× [1.001, 1.216] | 191,916 → 194,750 | 1.007× [0.912, 1.159] | 12,417 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 39,875 → 40,250 | 1.010× [0.995, 1.011] | 40,084 → 40,104 | 1.001× [0.991, 1.011] | 16,042 |
| Intervallo TEXT · P95 | µs | 58 → 65,209 | 1.116× [1.018, 1.218] | 50,417 → 57,042 | 1.012× [0.973, 1.132] | 19,625 |
| Intervallo TEXT · P99 | µs | 59,209 → 74,500 | 1.258× [1.086, 1.269] | 51,667 → 59,500 | 1.092× [1.025, 1.152] | 27,042 |
| Intervallo TEXT · minimo dei campioni | µs | 38,916 → 38,917 | 1.004× [0.997, 1.005] | 39,125 → 38,958 | 0.996× [0.995, 0.998] | 15,292 |
| Intervallo TEXT · massimo dei campioni | µs | 71 → 83,208 | 1.171× [1.035, 1.446] | 70,333 → 73,959 | 0.982× [0.879, 1.207] | 37,584 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 11,900 → 11,774 | 0.989× [0.973, 0.989] | 11,597 → 11,611 | 1.025× [0.975, 1.052] | 10,952 |
| UPDATE TEXT · P95 | ms | 14,069 → 15,036 | 1.055× [0.952, 1.078] | 14,035 → 14,959 | 1.068× [1.028, 1.166] | 13,804 |
| UPDATE TEXT · P99 | ms | 15,832 → 17,738 | 1.058× [0.998, 1.191] | 15,853 → 16,009 | 1.016× [1.009, 1.134] | 15,372 |
| UPDATE TEXT · minimo dei campioni | ms | 6,405 → 6,516 | 0.994× [0.956, 1.033] | 6,542 → 6,790 | 1.010× [0.968, 1.121] | 3,603 |
| UPDATE TEXT · massimo dei campioni | ms | 17,912 → 19,259 | 1.049× [1.043, 1.103] | 16,754 → 18,941 | 1.193× [0.843, 1.220] | 15,909 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 9,523 → 9,241 | 0.966× [0.873, 0.970] | 8,999 → 8,831 | 1.094× [0.975, 1.119] | 10,930 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 12,474 → 12,118 | 1.002× [0.933, 1.015] | 12,038 → 12,415 | 1.030× [1.006, 1.075] | 13,774 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 12,985 → 12,680 | 0.997× [0.876, 1.024] | 12,552 → 13,929 | 1.110× [0.972, 1.126] | 15,353 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 4,325 → 4,394 | 1.016× [0.842, 1.022] | 4,270 → 4,440 | 1.007× [0.971, 1.069] | 3,593 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 15,079 → 16,936 | 1.123× [1.121, 1.156] | 13,531 → 16,616 | 1.288× [0.898, 1.312] | 15,878 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,346 → 2,364 | 0.998× [0.964, 1.008] | 2,435 → 2,628 | 1.121× [0.964, 1.124] | 0,017 |
| UPDATE TEXT, esecuzione · P95 | ms | 3,540 → 4,327 | 1.154× [0.955, 1.222] | 4,011 → 3,761 | 0.939× [0.802, 1.167] | 0,030 |
| UPDATE TEXT, esecuzione · P99 | ms | 4,255 → 4,875 | 1.146× [1.005, 1.180] | 4,650 → 4,260 | 0.929× [0.903, 1.018] | 0,037 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,432 → 1,426 | 1.000× [0.956, 1.006] | 1,433 → 1,409 | 0.985× [0.982, 0.992] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 4,916 → 5,229 | 0.994× [0.987, 1.121] | 5,089 → 4,960 | 0.978× [0.909, 1.001] | 0,050 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,250 → 10,531 | 1.018× [0.991, 1.027] | 10,359 → 10,703 | 1.033× [0.956, 1.060] | 0,207 |
| File principale | MiB | 9,844 → 9,844 | 1.000× [1.000, 1.000] | 10,141 → 10,141 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,056 → 3,056 | 1.000× [1.000, 1.000] | 3,012 → 3,012 | 1.000× [1.000, 1.000] | 14,057 |
| Potenza media attribuita | W | 0,1707 → 0,1511 | 0.958× [0.872, 0.986] | 0,1513 → 0,1409 | 0.964× [0.818, 1.012] | 0,0418 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.442 → 1.428 | 0.993× [0.987, 1.004] | 1.443 → 1.444 | 1.001× [1.001, 1.006] | 1.303 |
| CPU di sistema | ms | 167,231 → 183,765 | 1.029× [1.005, 1.099] | 179,706 → 206,224 | 1.052× [0.957, 1.280] | 54,315 |
| CPU totale | ms | 357,074 → 383,438 | 1.018× [1.002, 1.074] | 380,314 → 412,859 | 1.049× [0.967, 1.152] | 88,610 |
| CPU utente | ms | 189,843 → 199,673 | 1.028× [0.978, 1.052] | 200,608 → 196,160 | 1.037× [0.975, 1.046] | 34,295 |
| Occupazione CPU del processo | % | 29,61 → 29,50 | 1.030× [0.982, 1.088] | 33,11 → 31,93 | 1.046× [0.923, 1.050] | 8,57 |
| RSS corrente a fine telemetria | MiB | 10,062 → 10,094 | 1.003× [0.998, 1.005] | 10,141 → 10,172 | 1.003× [0.998, 1.005] | 7,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 30,078 → 30,078 | 1.000× [1.000, 1.000] | 30,547 → 30,547 | 1.000× [1.000, 1.000] | 2,910 |
| Velocità di scrittura attribuita | MiB/s | 25,811 → 24,916 | 1.013× [0.965, 1.028] | 25,897 → 25,282 | 0.954× [0.912, 0.997] | 2,811 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 198,010 → 173,092 | 0.959× [0.860, 0.993] | 170,819 → 181,158 | 0.967× [0.897, 1.061] | 43,241 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 86 → 89 | 1.047× [0.988, 1.057] | 92 → 90 | 1.022× [0.946, 1.059] | 40 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,062 → 10,094 | 1.003× [0.998, 1.005] | 10,141 → 10,172 | 1.003× [0.998, 1.005] | 7,812 |
| Intervallo wall della telemetria | s | 1,165 → 1,207 | 0.987× [0.973, 1.036] | 1,180 → 1,208 | 1.048× [1.003, 1.096] | 1,034 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,461 → 11,400 | 0.937× [0.914, 0.995] | 0 |
| Commit in preparazione | ms | 25,842 → 26,595 | 0.961× [0.852, 1.116] | 24,609 → 23,682 | 0.950× [0.928, 1.003] | 16,624 |
| Caricamento in preparazione | ms | 13,536 → 12,775 | 0.966× [0.929, 1.109] | 12,014 → 12,018 | 1.000× [0.973, 1.015] | 11,437 |
| Preparazione | ms | 60,565 → 61,588 | 0.973× [0.943, 1.037] | 69,068 → 67,528 | 0.965× [0.950, 0.992] | 38,643 |
| Apertura e schema in preparazione | ms | 21,026 → 21,190 | 1.011× [0.899, 1.062] | 20,982 → 21,565 | 0.970× [0.886, 1.074] | 10,535 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 1.058,03 → 1.053,85 | 0.996× [0.982, 1.007] | 1.052,87 → 1.050,72 | 0.998× [0.981, 1.009] | 1.973,96 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 568,32 → 575,28 | 1.011× [0.991, 1.019] | 578,74 → 581,58 | 1.005× [0.984, 1.032] | 1.020,12 |
| Chiave TEXT presente · frequenza di servizio | op/s | 33.535,83 → 31.891,52 | 0.950× [0.919, 1.044] | 34.192,94 → 32.090,01 | 0.938× [0.921, 0.998] | 108.646,05 |
| Chiave TEXT assente · frequenza di servizio | op/s | 14.910,53 → 15.216,83 | 1.019× [1.003, 1.124] | 14.810,25 → 14.746,11 | 0.999× [0.996, 1.063] | 200.499,24 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.171,01 → 22.335,96 | 1.001× [0.980, 1.024] | 22.256,22 → 22.195,49 | 0.989× [0.979, 1.016] | 54.139,80 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 84,92 → 84,15 | 0.989× [0.961, 1.019] | 79,23 → 77,86 | 0.999× [0.959, 0.999] | 78,60 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 89,99 → 93,15 | 1.034× [1.008, 1.037] | 91,19 → 91,43 | 1.003× [0.995, 1.014] | 97.939,36 |
| UPDATE TEXT · frequenza di servizio | op/s | 43,34 → 43,79 | 1.010× [0.983, 1.028] | 42,35 → 42,05 | 0.997× [0.979, 1.006] | 78,53 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 943,979 → 947,416 | 1.004× [0.999, 1.009] | 945,874 → 948,875 | 1.003× [0.992, 1.016] | 508,438 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 960,084 → 965,792 | 0.998× [0.963, 1.023] | 967,167 → 972,667 | 1.017× [0.989, 1.029] | 521,667 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 934,083 → 942,250 | 1.009× [0.998, 1.011] | 939,334 → 941,291 | 1.001× [0.996, 1.013] | 456,125 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 0,966 → 0,978 | 0.999× [0.923, 1.165] | 1,010 → 0,974 | 0.962× [0.951, 1.033] | 0,634 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 1,745 → 1,729 | 0.987× [0.985, 1.011] | 1,721 → 1,712 | 0.995× [0.971, 1.012] | 0,971 |
| LIKE TEXT non indicizzato · P95 | ms | 1,796 → 1,758 | 1.001× [0.959, 1.027] | 1,762 → 1,756 | 1.001× [0.974, 1.033] | 1,025 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 1,725 → 1,712 | 0.988× [0.988, 1.015] | 1,696 → 1,690 | 0.996× [0.970, 1.007] | 0,943 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 1,882 → 1,813 | 0.992× [0.930, 0.998] | 1,866 → 1,830 | 0.980× [0.950, 1.027] | 1,106 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 24,750 → 25,792 | 1.051× [0.993, 1.099] | 24,500 → 26,437 | 1.070× [1.016, 1.095] | 7,458 |
| Chiave TEXT presente · P95 | µs | 31,916 → 30,750 | 0.940× [0.851, 1.366] | 30,750 → 31,208 | 1.052× [0.900, 1.098] | 10,625 |
| Chiave TEXT presente · minimo dei campioni | µs | 16,625 → 16,833 | 1.008× [0.988, 1.013] | 16,458 → 17,583 | 1.068× [1.018, 1.127] | 6,834 |
| Chiave TEXT presente · massimo dei campioni | µs | 135,041 → 141,625 | 1.012× [0.785, 1.097] | 119,500 → 126,292 | 1.064× [1.032, 1.068] | 27,375 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 1,646 → 1,666 | 1.012× [0.951, 1.026] | 1,625 → 1,688 | 1.049× [0.987, 1.094] | 4,667 |
| Chiave TEXT assente · P95 | µs | 7,042 → 7,708 | 1.095× [0.842, 1.293] | 7,750 → 9,041 | 1.154× [1.038, 1.220] | 7,167 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,500 → 1,500 | 0.973× [0.972, 1.000] | 1,500 → 1,583 | 1.055× [0.972, 1.115] | 4,417 |
| Chiave TEXT assente · massimo dei campioni | ms | 1,300 → 1,274 | 0.983× [0.885, 0.998] | 1,313 → 1,312 | 0.998× [0.938, 0.999] | 0,009 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 42,187 → 41,812 | 1.009× [0.974, 1.027] | 41,520 → 41,772 | 1.013× [0.983, 1.021] | 17,938 |
| Intervallo TEXT · P95 | µs | 59,791 → 60,625 | 1.022× [1.001, 1.041] | 58,875 → 60,208 | 1.032× [0.982, 1.040] | 20,458 |
| Intervallo TEXT · minimo dei campioni | µs | 27,875 → 27,333 | 0.970× [0.930, 1.020] | 29,750 → 27,166 | 1.006× [0.906, 1.213] | 15,292 |
| Intervallo TEXT · massimo dei campioni | µs | 70,666 → 68,917 | 0.881× [0.879, 0.995] | 75,584 → 67,375 | 0.915× [0.835, 0.984] | 32,750 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 22,890 → 22,872 | 0.999× [0.993, 1.003] | 22,943 → 23,016 | 1.003× [1.003, 1.006] | 12,024 |
| UPDATE TEXT · P95 | ms | 23,934 → 23,908 | 0.996× [0.964, 1.002] | 24,885 → 24,848 | 0.998× [0.959, 1.042] | 15,113 |
| UPDATE TEXT · minimo dei campioni | ms | 21,093 → 20,964 | 0.997× [0.915, 1.002] | 20,895 → 20,914 | 1.002× [0.959, 1.043] | 9,035 |
| UPDATE TEXT · massimo dei campioni | ms | 25,855 → 24,026 | 0.929× [0.734, 1.217] | 35,154 → 36,636 | 1.032× [0.981, 1.051] | 15,820 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 11,932 → 11,981 | 1.014× [0.998, 1.020] | 12,069 → 12,206 | 1.009× [1.004, 1.016] | 12,017 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 13,042 → 12,852 | 0.971× [0.961, 1.000] | 13,811 → 13,775 | 0.995× [0.955, 1.079] | 15,105 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 10,359 → 10,164 | 1.001× [0.883, 1.008] | 9,904 → 9,946 | 1.002× [0.912, 1.088] | 9,028 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 13,063 → 13,436 | 0.991× [0.918, 1.420] | 24,445 → 25,902 | 1.056× [0.975, 1.078] | 15,813 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,850 → 10,794 | 0.993× [0.978, 1.009] | 10,962 → 10,963 | 1.004× [0.987, 1.005] | 0,008 |
| UPDATE TEXT, esecuzione · P95 | ms | 11,172 → 11,180 | 1.001× [0.959, 1.033] | 11,243 → 11,103 | 0.988× [0.957, 1.010] | 0,022 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,577 → 10,372 | 0.978× [0.961, 1.018] | 10,592 → 10,701 | 1.010× [0.995, 1.014] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 11,430 → 11,315 | 0.968× [0.536, 1.012] | 11,417 → 11,141 | 0.975× [0.934, 1.022] | 0,024 |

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
| Potenza media attribuita | W | 0,7175 → 0,7274 | 1.014× [0.987, 1.022] | 0,7311 → 0,7264 | 0.986× [0.977, 0.996] | 0,2028 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 351 → 347 | 0.989× [0.977, 1.020] | 360 → 355 | 0.994× [0.964, 1.000] | 278 |
| CPU di sistema | ms | 63,821 → 62,068 | 0.976× [0.961, 0.986] | 65,571 → 67,227 | 1.030× [0.985, 1.036] | 7,505 |
| CPU totale | ms | 301,252 → 298,901 | 0.997× [0.974, 1.003] | 313,568 → 313,354 | 0.998× [0.994, 1.001] | 54,814 |
| CPU utente | ms | 238,272 → 236,837 | 1.007× [0.973, 1.007] | 247,182 → 246,726 | 0.992× [0.985, 1.002] | 47,309 |
| Occupazione CPU del processo | % | 57,14 → 56,97 | 0.997× [0.981, 1.014] | 57,52 → 57,28 | 0.998× [0.981, 0.999] | 18,73 |
| RSS corrente a fine telemetria | MiB | 18,391 → 18,406 | 1.001× [0.995, 1.020] | 18,562 → 18,500 | 0.999× [0.996, 1.002] | 12,938 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 38,570 → 38,570 | 1.000× [1.000, 1.000] | 43,480 → 43,480 | 1.000× [1.000, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 72,161 → 73,012 | 1.012× [0.985, 1.024] | 79,970 → 79,334 | 1.000× [0.980, 1.005] | 1,812 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 381,728 → 381,964 | 1.003× [0.990, 1.010] | 399,380 → 395,301 | 0.991× [0.986, 0.997] | 57,210 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 230 → 227 | 1.000× [0.978, 1.037] | 239 → 232 | 0.971× [0.971, 0.996] | 225 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,391 → 18,406 | 1.001× [0.995, 1.020] | 18,562 → 18,500 | 0.999× [0.996, 1.002] | 12,938 |
| Intervallo wall della telemetria | ms | 534,504 → 528,276 | 0.988× [0.976, 1.016] | 543,709 → 548,067 | 1.000× [0.995, 1.021] | 301,792 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 90,181 → 93,111 | 1.032× [1.032, 1.032] | 95,185 → 93,125 | 0.978× [0.978, 0.978] | 78,273 |
| Consolidamento | ms | 0 → 0 | — | 11,476 → 11,457 | 0.998× [0.998, 0.998] | 0 |
| Caricamento SQL | ms | 34,843 → 33,395 | 0.958× [0.958, 0.958] | 28,322 → 28,396 | 1.003× [1.003, 1.003] | 108,323 |
| Durata totale del caricamento | ms | 149,061 → 149,665 | 1.004× [1.004, 1.004] | 157,211 → 155,047 | 0.986× [0.986, 0.986] | 197,193 |
| Lettura del payload logico | GiB/s | 3,403 → 2,459 | 0.723× [0.723, 0.723] | 2,381 → 2,521 | 1.059× [1.059, 1.059] | 2,436 |
| Lettura logica con aperture e verifica | GiB/s | 2,718 → 1,968 | 0.724× [0.724, 0.724] | 1,916 → 2,012 | 1.050× [1.050, 1.050] | 1,896 |
| Scansione e materializzazione | ms | 9,184 → 12,710 | 1.384× [1.384, 1.384] | 13,125 → 12,398 | 0.945× [0.945, 0.945] | 12,828 |
| Aperture durante scansione | µs | 250,583 → 330 | 1.317× [1.317, 1.317] | 288,458 → 285,125 | 0.988× [0.988, 0.988] | 595,292 |
| Durata totale della scansione | ms | 11,497 → 15,876 | 1.381× [1.381, 1.381] | 16,309 → 15,531 | 0.952× [0.952, 0.952] | 16,485 |
| Preparazione | ms | 23,959 → 23,067 | 0.963× [0.963, 0.963] | 22,160 → 22,003 | 0.993× [0.993, 0.993] | 10,081 |
| Verifica dei risultati | ms | 2,024 → 2,750 | 1.358× [1.358, 1.358] | 2,802 → 2,773 | 0.990× [0.990, 0.990] | 2,610 |
| Durata totale del carico | ms | 160,558 → 165,541 | 1.031× [1.031, 1.031] | 173,519 → 170,579 | 0.983× [0.983, 0.983] | 213,678 |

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
| Potenza media attribuita | W | 0,4943 → 0,4614 | 0.933× [0.933, 0.933] | 0,5058 → 0,5282 | 1.044× [1.044, 1.044] | 1,1070 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 59 → 51 | 0.864× [0.864, 0.864] | 71 → 65 | 0.915× [0.915, 0.915] | 29 |
| CPU totale per riga logica del carico | ns/riga | 466.769,53 → 484.292,97 | 1.038× [1.038, 1.038] | 461.417,97 → 456.367,19 | 0.989× [0.989, 0.989] | 749.105,47 |
| CPU di sistema | ms | 76,174 → 79,472 | 1.043× [1.043, 1.043] | 75,286 → 73,936 | 0.982× [0.982, 0.982] | 168,207 |
| CPU totale | ms | 119,493 → 123,979 | 1.038× [1.038, 1.038] | 118,123 → 116,830 | 0.989× [0.989, 0.989] | 191,771 |
| CPU utente | ms | 43,319 → 44,507 | 1.027× [1.027, 1.027] | 42,837 → 42,894 | 1.001× [1.001, 1.001] | 23,564 |
| Occupazione CPU del processo | % | 74,42 → 74,89 | 1.006× [1.006, 1.006] | 68,07 → 68,49 | 1.006× [1.006, 1.006] | 89,75 |
| RSS corrente a fine telemetria | MiB | 56,469 → 56,500 | 1.001× [1.001, 1.001] | 55,609 → 55,672 | 1.001× [1.001, 1.001] | 45,281 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 140,430 → 140,430 | 1.000× [1.000, 1.000] | 140,512 → 140,512 | 1.000× [1.000, 1.000] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 874,637 → 848,308 | 0.970× [0.970, 0.970] | 809,776 → 823,736 | 1.017× [1.017, 1.017] | 304,818 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,540 → 2,444 | 0.962× [0.962, 0.962] | 2,809 → 2,883 | 1.027× [1.027, 1.027] | 7,569 |
| Energia attribuita | mJ | 79,363 → 76,373 | 0.962× [0.962, 0.962] | 87,767 → 90,093 | 1.027× [1.027, 1.027] | 236,545 |
| Energia attribuita per riga logica del carico | nJ/riga | 310.012,05 → 298.333,24 | 0.962× [0.962, 0.962] | 342.839,42 → 351.926,29 | 1.027× [1.027, 1.027] | 924.002,97 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.268 → 3.272 | 1.001× [1.001, 1.001] | 3.213 → 3.220 | 1.002× [1.002, 1.002] | 2.562 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 56,469 → 56,500 | 1.001× [1.001, 1.001] | 55,609 → 55,672 | 1.001× [1.001, 1.001] | 45,297 |
| Intervallo wall della telemetria | ms | 160,558 → 165,541 | 1.031× [1.031, 1.031] | 173,519 → 170,579 | 0.983× [0.983, 0.983] | 213,678 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 3,010 → 2,948 | 0.979× [0.979, 0.979] | 2,931 → 5,247 | 1.790× [1.790, 1.790] | 3,040 |
| Consolidamento | ms | 0 → 0 | — | 407,735 → 488,685 | 1.199× [1.199, 1.199] | 0 |
| Caricamento SQL | s | 0,879 → 0,891 | 1.013× [1.013, 1.013] | 0,888 → 0,895 | 1.007× [1.007, 1.007] | 3,351 |
| Durata totale del caricamento | s | 4,562 → 4,532 | 0.993× [0.993, 0.993] | 4,896 → 7,323 | 1.496× [1.496, 1.496] | 6,730 |
| Lettura del payload logico | GiB/s | 3,291 → 3,295 | 1.001× [1.001, 1.001] | 3,327 → 3,309 | 0.995× [0.995, 0.995] | 3,177 |
| Lettura logica con aperture e verifica | GiB/s | 2,489 → 2,497 | 1.003× [1.003, 1.003] | 2,525 → 2,506 | 0.992× [0.992, 0.992] | 2,343 |
| Scansione e materializzazione | ms | 303,871 → 303,471 | 0.999× [0.999, 0.999] | 300,531 → 302,182 | 1.005× [1.005, 1.005] | 314,714 |
| Aperture durante scansione | ms | 8,938 → 8,973 | 1.004× [1.004, 1.004] | 9,249 → 8,890 | 0.961× [0.961, 0.961] | 17,080 |
| Durata totale della scansione | ms | 401,729 → 400,451 | 0.997× [0.997, 0.997] | 396,080 → 399,082 | 1.008× [1.008, 1.008] | 426,773 |
| Preparazione | ms | 669,614 → 690,780 | 1.032× [1.032, 1.032] | 667,164 → 690,724 | 1.035× [1.035, 1.035] | 323,900 |
| Verifica dei risultati | ms | 86,134 → 85,235 | 0.990× [0.990, 0.990] | 83,615 → 85,232 | 1.019× [1.019, 1.019] | 82,742 |
| Durata totale del carico | s | 4,963 → 4,932 | 0.994× [0.994, 0.994] | 5,292 → 7,722 | 1.459× [1.459, 1.459] | 7,157 |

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
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,873 | 0.999× [0.999, 0.999] | 3,875 → 3,875 | 1.000× [1.000, 1.000] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,384 | 0.999× [0.999, 0.999] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Potenza media attribuita | W | 0,5475 → 0,5541 | 1.012× [1.012, 1.012] | 0,5158 → 0,3549 | 0.688× [0.688, 0.688] | 1,0085 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.736 → 1.705 | 0.982× [0.982, 0.982] | 2.134 → 2.058 | 0.964× [0.964, 0.964] | 991 |
| CPU totale per riga logica del carico | ns/riga | 412.584,59 → 420.270,51 | 1.019× [1.019, 1.019] | 418.987,92 → 423.534,30 | 1.011× [1.011, 1.011] | 710.939,21 |
| CPU di sistema | s | 2,050 → 2,112 | 1.030× [1.030, 1.030] | 2,100 → 2,130 | 1.014× [1.014, 1.014] | 5,094 |
| CPU totale | s | 3,380 → 3,443 | 1.019× [1.019, 1.019] | 3,432 → 3,470 | 1.011× [1.011, 1.011] | 5,824 |
| CPU utente | s | 1,329 → 1,331 | 1.001× [1.001, 1.001] | 1,332 → 1,339 | 1.005× [1.005, 1.005] | 0,730 |
| Occupazione CPU del processo | % | 68,10 → 69,80 | 1.025× [1.025, 1.025] | 64,86 → 44,93 | 0.693× [0.693, 0.693] | 81,38 |
| RSS corrente a fine telemetria | MiB | 56,609 → 56,562 | 0.999× [0.999, 0.999] | 56,469 → 56,484 | 1.000× [1.000, 1.000] | 45,688 |
| Byte letti attribuiti dal sistema | KiB | 184 → 0 | 0.000× [0.000, 0.000] | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | KiB/s | 37,072 → 0 | 0.000× [0.000, 0.000] | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 4,388 → 4,384 | 0.999× [0.999, 0.999] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 905,382 → 910,094 | 1.005× [1.005, 1.005] | 849,637 → 582,297 | 0.685× [0.685, 0.685] | 291,229 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,718 → 2,733 | 1.006× [1.006, 1.006] | 2,730 → 2,741 | 1.004× [1.004, 1.004] | 7,217 |
| Energia attribuita | J | 2,718 → 2,733 | 1.006× [1.006, 1.006] | 2,730 → 2,741 | 1.004× [1.004, 1.004] | 7,217 |
| Energia attribuita per riga logica del carico | nJ/riga | 331.741,31 → 333.617,51 | 1.006× [1.006, 1.006] | 333.226,88 → 334.567,91 | 1.004× [1.004, 1.004] | 881.015,09 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.277 → 3.277 | 1.000× [1.000, 1.000] | 3.268 → 3.272 | 1.001× [1.001, 1.001] | 2.867 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 56,609 → 56,562 | 0.999× [0.999, 0.999] | 56,469 → 56,484 | 1.000× [1.000, 1.000] | 45,703 |
| Intervallo wall della telemetria | s | 4,963 → 4,932 | 0.994× [0.994, 0.994] | 5,292 → 7,722 | 1.459× [1.459, 1.459] | 7,157 |

## Controlli dedicati su commit, indici e consolidamento

Le misure dedicate aggiungono 251 osservazioni native appaiate. Con le 355 osservazioni del sistema completo, la campagna comprende 606 risultati validati. I confini delle tre prove sono indipendenti e specificati in ciascun rapporto.

### Rapporto dedicato Pubblicazione tra tabelle indipendenti e variazioni di cardinalità

[Rapporto autonomo](multi-table-results.md)


Due tabelle di tre BIGINT, 32 UPDATE puntuali con chiavi distinte per tabella, 5 ripetizioni appaiate.
La tabella riporta le mediane delle osservazioni e dei quantili calcolati per ripetizione.
I writer alternano tabella. Lo scenario stale inserisce in A e cancella in B una riga indipendente
dopo ogni tornata di preparazione, prima del commit. Il riferimento usa il proprio gate di scrittura
seriale; le mutazioni e gli oracoli restano equivalenti. Le misure iniziano su catalogo riaperto e
comprendono la preparazione, le mutazioni strutturali, l'acknowledgement e il checkpoint finale.
Il profilo group-deferred abilita anche COW per il fallback fuori dalla finestra del redo differito.
RSS di picco del processo fino al checkpoint, inclusa la costruzione del fixture; la verifica completa
di entrambe le tabelle avviene fuori dal tempo misurato e viene ripetuta dopo riapertura.

| Righe/tabella | Writer | Scenario | Profilo | Submission→ack P50 (ms) | Commit P95 (ms) | Update/s prima del checkpoint | Update/s completi | Checkpoint (ms) | RSS picco (MiB) | Conflitti | Generazioni UPDATE | WAL pre-checkpoint (KiB) |
| ---: | ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10000 | 1 | steady | prior-ordinary | 10.847 | 12.797 | 89.12 | 89.11 | 0.001 | 11.77 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | prior-group-cow | 10.996 | 12.917 | 85.33 | 85.31 | 0.001 | 11.78 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-cow | 11.721 | 12.845 | 84.22 | 84.21 | 0.001 | 11.81 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-deferred | 3.994 | 14.111 | 184.74 | 174.85 | 10.848 | 11.83 | 0 | 32 | 256.00 |
| 10000 | 1 | steady | reference | 3.969 | 4.113 | 257.85 | 251.35 | 4.079 | 7.23 | 0 | — | 128.78 |
| 10000 | 1 | stale | prior-ordinary | 11.120 | 12.146 | 29.27 | 29.27 | 0.001 | 12.03 | 32 | 32 | 0.00 |
| 10000 | 1 | stale | prior-group-cow | 11.892 | 12.887 | 28.93 | 28.92 | 0.001 | 12.03 | 32 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-cow | 11.895 | 12.930 | 28.90 | 28.90 | 0.001 | 12.22 | 0 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-deferred | 4.073 | 4.993 | 60.96 | 59.92 | 9.849 | 12.23 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | reference | 3.957 | 4.010 | 87.65 | 86.57 | 4.476 | 7.17 | 0 | — | 386.28 |
| 10000 | 8 | steady | prior-ordinary | 48.422 | 94.026 | 84.19 | 84.17 | 0.001 | 12.92 | 0 | 32 | 0.00 |
| 10000 | 8 | steady | prior-group-cow | 88.368 | 93.829 | 86.71 | 86.70 | 0.001 | 12.66 | 0 | 32 | 0.00 |
| 10000 | 8 | steady | candidate-group-cow | 11.622 | 17.252 | 550.07 | 550.01 | 0.000 | 12.33 | 0 | 4 | 0.00 |
| 10000 | 8 | steady | candidate-group-deferred | 4.535 | 15.559 | 880.47 | 725.90 | 7.735 | 12.39 | 0 | 4 | 144.00 |
| 10000 | 8 | steady | reference | 19.781 | 4.097 | 241.95 | 235.21 | 3.779 | 7.91 | 0 | — | 128.78 |
| 10000 | 8 | stale | prior-ordinary | 49.005 | 88.971 | 69.71 | 69.70 | 0.001 | 13.06 | 32 | 32 | 0.00 |
| 10000 | 8 | stale | prior-group-cow | 62.014 | 91.909 | 72.51 | 72.50 | 0.001 | 12.94 | 32 | 31 | 0.00 |
| 10000 | 8 | stale | candidate-group-cow | 12.014 | 12.067 | 223.46 | 223.38 | 0.001 | 13.28 | 0 | 4 | 0.00 |
| 10000 | 8 | stale | candidate-group-deferred | 5.072 | 15.976 | 389.23 | 347.87 | 10.698 | 12.66 | 0 | 4 | 192.00 |
| 10000 | 8 | stale | reference | 16.019 | 4.010 | 205.64 | 197.04 | 4.704 | 7.89 | 0 | — | 160.97 |
| 100000 | 1 | steady | prior-ordinary | 10.807 | 11.845 | 82.22 | 82.22 | 0.001 | 14.34 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | prior-group-cow | 11.010 | 16.093 | 75.82 | 75.82 | 0.001 | 14.34 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-cow | 11.027 | 11.937 | 77.46 | 77.45 | 0.001 | 14.38 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-deferred | 4.038 | 15.889 | 146.69 | 139.74 | 10.849 | 14.22 | 0 | 32 | 256.00 |
| 100000 | 1 | steady | reference | 3.994 | 4.045 | 244.50 | 236.97 | 4.147 | 9.28 | 0 | — | 128.78 |
| 100000 | 1 | stale | prior-ordinary | 11.931 | 12.999 | 27.82 | 27.82 | 0.001 | 14.66 | 32 | 32 | 0.00 |
| 100000 | 1 | stale | prior-group-cow | 11.914 | 13.008 | 27.82 | 27.82 | 0.001 | 14.61 | 32 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-cow | 11.973 | 13.001 | 27.14 | 27.14 | 0.001 | 14.83 | 0 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-deferred | 4.811 | 5.034 | 53.57 | 52.62 | 10.826 | 14.84 | 0 | 32 | 256.00 |
| 100000 | 1 | stale | reference | 3.966 | 4.023 | 87.44 | 85.92 | 5.447 | 9.30 | 0 | — | 394.33 |
| 100000 | 8 | steady | prior-ordinary | 49.952 | 93.263 | 78.03 | 78.02 | 0.001 | 15.53 | 0 | 32 | 0.00 |
| 100000 | 8 | steady | prior-group-cow | 90.442 | 98.055 | 76.50 | 76.49 | 0.001 | 15.20 | 0 | 32 | 0.00 |
| 100000 | 8 | steady | candidate-group-cow | 11.717 | 16.155 | 328.10 | 328.06 | 0.000 | 15.02 | 0 | 4 | 0.00 |
| 100000 | 8 | steady | candidate-group-deferred | 5.546 | 15.637 | 410.87 | 377.98 | 6.790 | 15.00 | 0 | 4 | 144.00 |
| 100000 | 8 | steady | reference | 18.820 | 4.028 | 258.41 | 248.72 | 3.883 | 9.97 | 0 | — | 128.78 |
| 100000 | 8 | stale | prior-ordinary | 49.015 | 95.973 | 62.23 | 62.22 | 0.001 | 15.69 | 32 | 32 | 0.00 |
| 100000 | 8 | stale | prior-group-cow | 66.015 | 91.992 | 65.96 | 65.95 | 0.001 | 15.66 | 32 | 31 | 0.00 |
| 100000 | 8 | stale | candidate-group-cow | 12.117 | 13.905 | 170.89 | 170.86 | 0.000 | 15.39 | 0 | 4 | 0.00 |
| 100000 | 8 | stale | candidate-group-deferred | 5.917 | 15.170 | 261.57 | 240.38 | 10.786 | 15.28 | 0 | 4 | 192.00 |
| 100000 | 8 | stale | reference | 15.961 | 4.000 | 209.32 | 204.08 | 3.920 | 9.95 | 0 | — | 169.02 |

Le generazioni UPDATE escludono le due mutazioni strutturali di ogni tornata stale. Il throughput
dei soli UPDATE comprende comunque quelle mutazioni; la tabella CSV riporta anche il throughput di
tutte le mutazioni. Le latenze per commit del riferimento e di GlifiStore hanno confini distinti
perché il riferimento esegue il proprio BEGIN/UPDATE dentro l'attesa serializzata di submission.
Il rapporto appaiato usa ogni osservazione con la stessa coordinata e ripetizione.

### Rapporto dedicato Consolidamento incrementale dei gruppi colonnari a coordinate miste

[Rapporto autonomo](mixed-results.md)


24 osservazioni native indipendenti, 3 coppie per profilo, due revisioni GlifiStore Release arm64.

Il carico parte da un segmento fisico di otto colonne con chiave primaria BIGINT, BOOLEAN nullable, DATE, DECIMAL(8,2) nullable, TIMESTAMP(3), TIME(0), INTERVAL YEAR TO MONTH e BIGINT interamente NULL. Si aggiungono 32 righe con una transazione prima del secondo consolidamento. Le dimensioni finali sono 7.199, 10.000, 100.000 e 1.000.000 righe. Il primo profilo attraversa la soglia di geometria packed, attivando la ricostruzione completa. I tre profili successivi ammettono la conservazione dei gruppi immutati. Entrambe le revisioni usano il consolidamento paginato esplicitamente abilitato e la durabilità ordinaria.

L'intervallo misurato copre il secondo consolidamento pubblico, dalla preparazione alla pubblicazione durevole. Caricamento, primo consolidamento, append, verifica del predecessore e controlli dopo riapertura sono esterni all'intervallo. Il probe osserva tutti i locatori prima della misura e verifica tutte le celle dopo riapertura con la formula deterministica. Controlla inoltre ogni identità e versione, il riferimento dell'indice, la revisione logica e i riferimenti dei gruppi precedenti. Il percorso incrementale mantiene la verifica dei gruppi puliti e costruisce gli scratch e le immagini dei soli gruppi sporchi.

[Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-raw.jsonl) · [CSV completo](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-summary.csv) · [Ambiente e identità](mixed-environment.json) · [Comandi](mixed-commands.jsonl)

### Sintesi per profilo

| Righe | Geometria | Gruppi sporchi | Gruppi puliti riutilizzati | Consolidamento prima → dopo (ms) | Pagine aggiunte prima → dopo | Scritture prima → dopo (MiB) | Picco RSS prima → dopo (MiB) | Rapporto appaiato durata |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 7.199 | Ricostruzione completa | 2 | 0/3 | 22,839 → 15,911 | 43 → 43 | 1,902 → 1,945 | 11,406 → 13,688 | 0,754× |
| 10.000 | Incrementale | 1 | 5/5 | 24,856 → 14,483 | 55 → 10 | 2,484 → 0,305 | 11,906 → 11,859 | 0,561× |
| 100.000 | Incrementale | 1 | 55/55 | 153,828 → 36,807 | 488 → 11 | 29,891 → 0,379 | 14,609 → 16,781 | 0,239× |
| 1.000.000 | Incrementale | 1 | 558/558 | 1.350,034 → 247,518 | 4.838 → 11 | 302,516 → 0,238 | 14,672 → 17,031 | 0,182× |

### Risultati completi

Le celle riportano le mediane per revisione. Il rapporto è la mediana dei rapporti candidato/precedente delle coppie indipendenti. Il trattino indica un denominatore nullo. Il picco RSS include la preparazione già completata. L'incremento rispetto alla misura precedente descrive il nuovo massimo osservato, inclusi gli overhead di processo. I byte attribuiti dal sistema, il picco di memoria e l'estensione del main sono grandezze distinte. La misura delle scritture si riferisce al processo e all'intervallo strumentato.

#### 7.199 righe × 8 colonne, 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 22,839 | 15,911 | 0,754× |
| File principale prima | MiB | 3,250 | 3,250 | 1,000× |
| File principale dopo | MiB | 3,922 | 3,922 | 1,000× |
| Pagine aggiunte al file principale | pagine | 43 | 43 | 1,000× |
| Versioni di riga conservate | righe | 0 | 0 | — |
| Gruppi interessati dall’append | gruppi | 2 | 2 | 1,000× |
| Gruppi precedenti puliti | gruppi | 3 | 3 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 0 | — |
| Scritture attribuite dal sistema | MiB | 1,902 | 1,945 | 1,023× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 10,363 | 4,695 | 0,456× |
| RSS corrente dopo consolidamento | MiB | 11,406 | 13,688 | 1,200× |
| Picco RSS fino alla fine del consolidamento | MiB | 11,406 | 13,688 | 1,200× |
| Picco RSS prima del consolidamento | MiB | 11,391 | 13,188 | 1,161× |
| Incremento del picco RSS | MiB | 0,047 | 0,500 | 10,667× |

#### 10.000 righe × 8 colonne, 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 24,856 | 14,483 | 0,561× |
| File principale prima | MiB | 3,328 | 3,328 | 1,000× |
| File principale dopo | MiB | 4,188 | 3,484 | 0,832× |
| Pagine aggiunte al file principale | pagine | 55 | 10 | 0,182× |
| Versioni di riga conservate | righe | 0 | 10.000 | — |
| Gruppi interessati dall’append | gruppi | 1 | 1 | 1,000× |
| Gruppi precedenti puliti | gruppi | 5 | 5 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 5 | — |
| Scritture attribuite dal sistema | MiB | 2,484 | 0,305 | 0,123× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 13,720 | 3,384 | 0,246× |
| RSS corrente dopo consolidamento | MiB | 11,906 | 11,859 | 0,996× |
| Picco RSS fino alla fine del consolidamento | MiB | 11,906 | 11,859 | 0,996× |
| Picco RSS prima del consolidamento | MiB | 11,828 | 11,812 | 0,999× |
| Incremento del picco RSS | MiB | 0,062 | 0,047 | 0,750× |

#### 100.000 righe × 8 colonne, 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 153,828 | 36,807 | 0,239× |
| File principale prima | MiB | 28,828 | 28,828 | 1,000× |
| File principale dopo | MiB | 36,453 | 29,000 | 0,796× |
| Pagine aggiunte al file principale | pagine | 488 | 11 | 0,023× |
| Versioni di riga conservate | righe | 0 | 100.000 | — |
| Gruppi interessati dall’append | gruppi | 1 | 1 | 1,000× |
| Gruppi precedenti puliti | gruppi | 55 | 55 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 55 | — |
| Scritture attribuite dal sistema | MiB | 29,891 | 0,379 | 0,013× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 134,203 | 24,097 | 0,185× |
| RSS corrente dopo consolidamento | MiB | 14,609 | 16,781 | 1,147× |
| Picco RSS fino alla fine del consolidamento | MiB | 14,609 | 16,781 | 1,147× |
| Picco RSS prima del consolidamento | MiB | 14,578 | 16,688 | 1,146× |
| Incremento del picco RSS | MiB | 0,031 | 0,078 | 2,000× |

#### 1.000.000 righe × 8 colonne, 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 1.350,034 | 247,518 | 0,182× |
| File principale prima | MiB | 284,891 | 284,891 | 1,000× |
| File principale dopo | MiB | 360,484 | 285,062 | 0,791× |
| Pagine aggiunte al file principale | pagine | 4.838 | 11 | 0,002× |
| Versioni di riga conservate | righe | 0 | 1.000.000 | — |
| Gruppi interessati dall’append | gruppi | 1 | 1 | 1,000× |
| Gruppi precedenti puliti | gruppi | 558 | 558 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 558 | — |
| Scritture attribuite dal sistema | MiB | 302,516 | 0,238 | 0,001× |
| Letture attribuite dal sistema | MiB | 0,023 | 0,000 | — |
| CPU | ms | 1.313,023 | 235,101 | 0,179× |
| RSS corrente dopo consolidamento | MiB | 14,672 | 17,031 | 1,162× |
| Picco RSS fino alla fine del consolidamento | MiB | 14,672 | 17,031 | 1,162× |
| Picco RSS prima del consolidamento | MiB | 14,594 | 16,891 | 1,157× |
| Incremento del picco RSS | MiB | 0,031 | 0,141 | 4,000× |

La qualificazione riguarda identità dense, le coordinate esatte e NULL del profilo, il proprietario verificato e la geometria osservata. L'estensione copre il consolidamento paginato esplicito. TEXT e REAL colonnari, mutazioni miste con conservazione generalizzata dei segmenti, consolidamento incrementale a più segmenti e politiche adattive in background restano punti aperti.

### Rapporto dedicato Physical BIGINT-pair primary index

[Rapporto autonomo](pair-results.md)


27 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

### 1,000 input rows

| Indicator | V3 prior | V3 pair | Reference | Pair/prior | Pair/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 12.9522 | 12.4952 | 12.7240 | 1.0831 | 1.0596 |
| reopen_ms | 0.2137 | 0.2170 | 0.4502 | 1.0150 | 0.4819 |
| hit_us | 389.0000 | 25.7080 | 5.8545 | 0.0661 | 4.3639 |
| miss_ms | 0.3908 | 0.1483 | 0.0051 | 0.3788 | 29.1249 |
| update_prepare_ms | 1.3252 | 1.6041 | 0.0155 | 1.2476 | 103.4892 |
| update_durable_ms | 15.6765 | 16.4767 | 11.0881 | 1.0303 | 1.4860 |
| delete_prepare_ms | 1.1918 | 1.2832 | 0.0112 | 1.0728 | 115.7303 |
| delete_durable_ms | 11.7893 | 11.7351 | 11.9405 | 0.9954 | 0.9798 |
| loaded_mib | 0.2031 | 0.2500 | 0.0391 | 1.2308 | 6.4000 |
| mutated_mib | 0.5000 | 0.6406 | 0.0391 | 1.2812 | 16.4000 |
| peak_rss_mib | 8.2500 | 8.3750 | 7.0469 | 1.0190 | 1.1925 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.8320 | 1.0547 | 0.2070 | 1.2676 | 5.0943 |

### 10,000 input rows

| Indicator | V3 prior | V3 pair | Reference | Pair/prior | Pair/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 20.1758 | 21.3104 | 18.8484 | 1.1035 | 1.1813 |
| reopen_ms | 0.2033 | 0.2053 | 0.4447 | 0.9878 | 0.4700 |
| hit_us | 3,806.6460 | 27.2500 | 7.1460 | 0.0071 | 3.8133 |
| miss_ms | 3.7928 | 1.2961 | 0.0052 | 0.3417 | 247.4655 |
| update_prepare_ms | 9.2498 | 11.5320 | 0.0156 | 1.2365 | 741.9894 |
| update_durable_ms | 16.8436 | 19.7426 | 11.7143 | 1.1745 | 1.7160 |
| delete_prepare_ms | 7.8205 | 7.7722 | 0.0107 | 0.9979 | 741.1184 |
| delete_durable_ms | 12.3320 | 14.9934 | 11.9944 | 1.2158 | 1.2632 |
| loaded_mib | 0.7031 | 1.0000 | 0.2617 | 1.4222 | 3.8209 |
| mutated_mib | 2.0000 | 2.8906 | 0.2617 | 1.4453 | 11.0448 |
| peak_rss_mib | 9.5625 | 10.2969 | 7.4062 | 1.0768 | 1.3903 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 5.5000 | 7.2812 | 0.6367 | 1.3239 | 11.4356 |

### 100,000 input rows

| Indicator | V3 prior | V3 pair | Reference | Pair/prior | Pair/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 87.5452 | 100.9597 | 77.7448 | 1.1532 | 1.2986 |
| reopen_ms | 0.2618 | 0.2821 | 0.4851 | 1.0775 | 0.5815 |
| hit_us | 37,069.4375 | 27.4165 | 7.0000 | 0.0007 | 3.9166 |
| miss_ms | 36.9499 | 12.6081 | 0.0056 | 0.3419 | 2,240.7658 |
| update_prepare_ms | 83.8161 | 112.5270 | 0.0203 | 1.3341 | 5,420.3627 |
| update_durable_ms | 39.4679 | 49.0360 | 11.7923 | 1.2355 | 4.1583 |
| delete_prepare_ms | 71.3714 | 70.6393 | 0.0187 | 0.9850 | 3,775.8869 |
| delete_durable_ms | 33.4564 | 44.0972 | 10.9027 | 1.3180 | 4.4317 |
| loaded_mib | 5.7969 | 8.5000 | 2.8750 | 1.4663 | 2.9565 |
| mutated_mib | 17.2812 | 25.3906 | 2.8750 | 1.4693 | 8.8315 |
| peak_rss_mib | 13.9844 | 14.1406 | 9.5000 | 1.0100 | 1.4885 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 65.2969 | 90.5195 | 5.9141 | 1.3863 | 15.3058 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).
