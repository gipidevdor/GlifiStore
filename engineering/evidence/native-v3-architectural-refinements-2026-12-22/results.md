# Qualificazione appaiata di concorrenza, commit e letture V3

355 osservazioni indipendenti accettate in 25 profili completi. Le osservazioni e le statistiche originali sono conservate nella revisione Git immutabile collegata nel rapporto.
Revisione di base `6067da5dc5d98fa567c17321aae67f415b98cbb9`. Manifesto candidato `16a3ad757d4fa6e44a8495631c8d363f628a4f9fdf2c2cc4ef389b0fa3e1930c`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 446.978,58 → 447.699,20 | 1.007× [0.976, 1.023] | 361.268,36 → 360.502,58 | 0.985× [0.975, 1.033] | 356.349,48 |
| Lettura completata · P50 | µs | 18 → 18,250 | 1.014× [0.984, 1.022] | 24,812 → 24,750 | 0.997× [0.985, 1.014] | 15,542 |
| Lettura completata · P99 | µs | 58,250 → 56,583 | 0.971× [0.862, 1.164] | 91,958 → 94,292 | 1.007× [0.941, 1.048] | 84,750 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 699,63 → 703,57 | 1.001× [0.999, 1.023] | 737,77 → 739,08 | 1.002× [0.974, 1.016] | 612,21 |
| Picco RSS del processo a fine telemetria | MiB | 10,875 → 11,047 | 1.017× [1.007, 1.019] | 12,984 → 13,125 | 1.008× [1.006, 1.011] | 8,250 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 84,77 → 88,01 | 1.003× [0.992, 1.058] | 86,85 → 84,34 | 0.964× [0.948, 1.019] | 252,03 |
| Operazioni completate, checkpoint finale incluso | op/s | 678,17 → 704,08 | 1.003× [0.992, 1.058] | 694,82 → 674,73 | 0.964× [0.948, 1.019] | 2.016,26 |
| Letture completate | op/s | 593,40 → 616,07 | 1.003× [0.992, 1.058] | 607,97 → 590,39 | 0.964× [0.948, 1.019] | 1.821,79 |
| Scrittura completata · P95 | ms | 12,942 → 12,029 | 0.998× [0.929, 0.998] | 12,955 → 12,913 | 1.000× [0.922, 1.003] | 4,054 |
| Lettura completata · P99 | µs | 362,084 → 377,666 | 1.006× [0.965, 1.043] | 500,791 → 459,708 | 0.939× [0.626, 1.362] | 158,958 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 10,51 → 10,57 | 0.996× [0.972, 1.025] | 10,60 → 9,17 | 0.839× [0.837, 1.339] | 7,47 |
| Picco RSS del processo a fine telemetria | MiB | 10,625 → 10,781 | 1.016× [1.013, 1.019] | 12,562 → 12,516 | 1.006× [0.996, 1.017] | 7,812 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 348.583,1 → 347.591,7 | 1.002× [0.997, 1.005] | 350.400,1 → 348.345,2 | 0.994× [0.984, 0.998] | 312.869,6 |
| Commit e checkpoint | ms | 589,246 → 594,551 | 1.006× [0.986, 1.009] | 584,143 → 596,105 | 1.057× [1.011, 1.151] | 113,055 |
| Righe durevoli | righe/s | 289.184,3 → 288.636,7 | 1.003× [0.996, 1.004] | 290.403,5 → 288.419,4 | 0.978× [0.973, 0.993] | 302.181,1 |
| Righe, tutte le fasi previste | righe/s | 289.184,3 → 288.636,7 | 1.003× [0.996, 1.004] | 207.721,0 → 206.354,1 | 0.989× [0.988, 0.993] | 302.181,1 |
| File principale | MiB | 129,797 → 129,797 | 1.000× [1.000, 1.000] | 259,734 → 259,734 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,941 | 1.000× [1.000, 1.002] | 5,883 → 5,883 | 1.000× [1.000, 1.010] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 14,750 → 14,984 | 1.013× [1.011, 1.016] | 15,375 → 15,547 | 1.012× [1.011, 1.015] | 11,891 |
| Riapertura | µs | 366,750 → 362,708 | 0.899× [0.894, 0.989] | 379,500 → 383,167 | 0.969× [0.858, 1.045] | 978,666 |
| SUM filtrata · prima chiamata | ms | 83,744 → 83,793 | 1.004× [0.934, 1.076] | 76,539 → 75,463 | 0.983× [0.887, 1.062] | 59,863 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 206,333 → 181,583 | 0.864× [0.763, 0.956] | 364,417 → 363,750 | 0.994× [0.886, 1.089] | 171,084 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,666 → 2,209 | 0.862× [0.828, 0.884] | 4,417 → 2,209 | 0.509× [0.410, 1.019] | 20,500 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 10,386 → 10,312 | 0.993× [0.910, 1.073] | 13,003 → 12,891 | 0.989× [0.884, 1.034] | 10,734 |
| Ordinamento non indicizzato · P50 | ms | 22,831 → 22,973 | 1.006× [0.987, 1.055] | 25,288 → 25,029 | 0.985× [0.973, 0.999] | 33,914 |
| JOIN e aggregazione · P50 | ms | 24,646 → 24,548 | 0.996× [0.951, 1.039] | 26,587 → 26,462 | 0.995× [0.982, 1.012] | 23,520 |
| JOIN di tre tabelle · P50 | µs | 92,250 → 93,375 | 1.012× [1.011, 1.072] | 124,583 → 117,458 | 0.965× [0.916, 1.105] | 49,709 |
| Funzione finestra di rango · P50 | µs | 97,792 → 91,875 | 0.959× [0.925, 1.000] | 119,917 → 119,541 | 1.001× [0.989, 1.031] | 125 |
| Picco RSS del processo a fine telemetria | MiB | 36,938 → 37,219 | 1.006× [1.004, 1.009] | 37,297 → 37,500 | 1.004× [0.775, 1.006] | 26,516 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 8,482 → 4,377 | 0.516× [0.516, 0.516] | 5,211 → 5,138 | 0.986× [0.986, 0.986] | 6,113 |
| Durata totale della scansione | ms | 427,760 → 405,953 | 0.949× [0.949, 0.949] | 428,740 → 396,912 | 0.926× [0.926, 0.926] | 416,027 |
| Lettura logica con aperture e verifica | GiB/s | 2,338 → 2,463 | 1.054× [1.054, 1.054] | 2,332 → 2,519 | 1.080× [1.080, 1.080] | 2,404 |
| File principale | GiB | 1,257 → 1,132 | 0.901× [0.901, 0.901] | 1,258 → 1,133 | 0.901× [0.901, 0.901] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,756 → 4,388 | 0.923× [0.923, 0.923] | 4,766 → 4,391 | 0.921× [0.921, 0.921] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 57,391 → 56,156 | 0.978× [0.978, 0.978] | 56,172 → 57,047 | 1.016× [1.016, 1.016] | 45,766 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,863 → 2,737 | 0.956× [0.956, 0.956] | 2,895 → 2,718 | 0.939× [0.939, 0.939] | 7,301 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,583 |
| Operazioni completate (totale) | op/s | 140.969,16 → 141.651,68 | 1.000× [0.997, 1.005] | 81.216,14 → 82.000,93 | 1.010× [0.994, 1.022] | 252.496,61 |
| Letture completate | op/s | 140.969,16 → 141.651,68 | 1.000× [0.997, 1.005] | 81.216,14 → 82.000,93 | 1.010× [0.994, 1.022] | 252.496,61 |
| Lettura completata · frequenza di servizio | op/s | 145.426,95 → 146.142,83 | 0.998× [0.998, 1.005] | 82.733,03 → 83.586,21 | 1.010× [0.993, 1.020] | 266.295,52 |
| Preparazione | ms | 27,873 → 28,465 | 1.031× [1.006, 1.038] | 46,973 → 48,839 | 0.979× [0.967, 1.112] | 18,703 |
| Durata totale del carico | ms | 1,816 → 1,807 | 1.000× [0.995, 1.003] | 3,152 → 3,122 | 0.990× [0.979, 1.006] | 1,014 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 11,334 → 11,292 | 1.002× [0.994, 1.010] | 19,062 → 18,667 | 1.000× [0.979, 1.022] | 3,625 |
| Lettura completata · P95 | µs | 14,209 → 13,792 | 0.968× [0.914, 0.991] | 26,208 → 25,250 | 0.982× [0.922, 0.995] | 4,125 |
| Lettura completata · P99 | µs | 18,542 → 18,917 | 1.002× [0.991, 1.020] | 39,417 → 37,291 | 0.946× [0.869, 0.993] | 6,500 |
| Lettura completata · minimo dei campioni | µs | 0,875 → 0,916 | 1.047× [1.000, 1.050] | 0,875 → 0,916 | 1.048× [1.047, 1.050] | 3,458 |
| Lettura completata · massimo dei campioni | µs | 37,042 → 36,167 | 0.944× [0.917, 0.976] | 72,250 → 66,208 | 0.916× [0.863, 1.021] | 16,916 |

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
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 2,125 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 2,125 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,297 → 9,422 | 1.013× [1.010, 1.018] | 10,469 → 10,547 | 1.007× [1.001, 1.009] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,0920 → 1,0955 | 1.003× [0.997, 1.062] | 1,0883 → 1,1014 | 1.011× [1.002, 1.024] | 1,3902 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1 → 1 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 1 |
| CPU di sistema | µs | 416 → 389 | 0.975× [0.935, 0.992] | 336 → 318 | 0.946× [0.789, 1.000] | 321 |
| CPU totale | ms | 1,842 → 1,833 | 0.998× [0.995, 0.999] | 3,185 → 3,157 | 0.991× [0.978, 1.006] | 1,041 |
| CPU utente | ms | 1,429 → 1,444 | 1.007× [1.001, 1.013] | 2,850 → 2,852 | 1.001× [0.990, 1.013] | 0,719 |
| Occupazione CPU del processo | % | 101,43 → 101,42 | 1.000× [0.996, 1.000] | 100,91 → 100,90 | 1.000× [0.999, 1.001] | 102,58 |
| RSS corrente a fine telemetria | MiB | 9,219 → 9,328 | 1.012× [1.008, 1.017] | 10,375 → 10,438 | 1.006× [1.000, 1.008] | 6,844 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 1,970 → 1,980 | 0.998× [0.996, 1.065] | 3,433 → 3,453 | 1.002× [1.002, 1.008] | 1,419 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 16 → 16 | 0.941× [0.938, 1.000] | 24 → 24 | 0.960× [0.913, 1.000] | 4 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,297 → 9,422 | 1.013× [1.010, 1.018] | 10,469 → 10,547 | 1.007× [1.001, 1.009] | 6,875 |
| Intervallo wall della telemetria | ms | 1,816 → 1,807 | 1.000× [0.995, 1.003] | 3,152 → 3,122 | 0.990× [0.979, 1.006] | 1,014 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 10,583 |
| Operazioni completate (totale) | op/s | 246.208,06 → 242.831,38 | 0.982× [0.978, 0.989] | 155.660,53 → 154.125,92 | 0.995× [0.978, 0.995] | 312.337,96 |
| Letture completate | op/s | 246.208,06 → 242.831,38 | 0.982× [0.978, 0.989] | 155.660,53 → 154.125,92 | 0.995× [0.978, 0.995] | 312.337,96 |
| Lettura completata · frequenza di servizio | op/s | 127.144,29 → 125.158,31 | 0.987× [0.981, 0.991] | 79.060,50 → 79.014,26 | 0.989× [0.988, 0.999] | 169.116,43 |
| Preparazione | ms | 28,483 → 30,360 | 1.020× [0.927, 1.152] | 47,665 → 48,118 | 1.029× [0.882, 1.040] | 18,970 |
| Durata totale del carico | ms | 2,080 → 2,108 | 1.018× [1.011, 1.023] | 3,289 → 3,322 | 1.005× [1.005, 1.023] | 1,639 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 12,708 → 12,688 | 0.998× [0.997, 1.025] | 21 → 21,354 | 1.017× [1.016, 1.018] | 4,291 |
| Lettura completata · P95 | µs | 16,208 → 16,459 | 1.015× [1.010, 1.015] | 26,084 → 25,833 | 0.990× [0.989, 0.997] | 12,250 |
| Lettura completata · P99 | µs | 29,875 → 27,291 | 0.938× [0.882, 0.944] | 40,875 → 42,791 | 1.049× [0.988, 1.068] | 16,958 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,916 | 1.000× [0.956, 1.046] | 0,834 → 0,916 | 1.049× [1.001, 1.100] | 2,250 |
| Lettura completata · massimo dei campioni | µs | 79 → 77,292 | 0.983× [0.930, 0.998] | 112,542 → 114,083 | 1.014× [0.984, 1.048] | 33,625 |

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
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 2,125 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 2,125 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,500 → 9,625 | 1.013× [1.010, 1.018] | 10,766 → 10,875 | 1.010× [1.009, 1.012] | 7,047 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,9620 → 2,0149 | 1.027× [0.867, 1.839] | 2,1084 → 2,0754 | 1.004× [0.500, 1.982] | 1,9545 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 9 → 10 | 1.000× [0.714, 1.111] | 4 → 4 | 1.000× [0.571, 1.667] | 136 |
| CPU di sistema | ms | 1,069 → 1,068 | 1.018× [0.974, 1.035] | 0,723 → 0,720 | 1.012× [0.975, 1.020] | 1,097 |
| CPU totale | ms | 4,153 → 4,213 | 1.014× [1.012, 1.019] | 6,573 → 6,643 | 1.011× [1.008, 1.014] | 2,975 |
| CPU utente | ms | 3,067 → 3,126 | 1.014× [1.010, 1.029] | 5,832 → 5,893 | 1.012× [1.010, 1.013] | 1,878 |
| Occupazione CPU del processo | % | 199,69 → 198,98 | 0.996× [0.996, 1.001] | 199,84 → 199,16 | 1.005× [0.986, 1.009] | 181,49 |
| RSS corrente a fine telemetria | MiB | 9,312 → 9,422 | 1.012× [1.008, 1.017] | 10,562 → 10,656 | 1.009× [1.007, 1.010] | 7 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,090 → 4,223 | 1.039× [0.883, 1.881] | 6,898 → 6,998 | 1.009× [0.511, 1.992] | 3,227 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 30 → 30 | 1.067× [0.967, 1.071] | 42 → 42 | 0.976× [0.955, 1.128] | 11 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,500 → 9,625 | 1.013× [1.010, 1.018] | 10,766 → 10,875 | 1.010× [1.009, 1.012] | 7,047 |
| Intervallo wall della telemetria | ms | 2,080 → 2,108 | 1.018× [1.011, 1.023] | 3,289 → 3,322 | 1.005× [1.005, 1.023] | 1,639 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 14,208 |
| Operazioni completate (totale) | op/s | 432.919,83 → 425.757,50 | 0.999× [0.983, 1.015] | 292.958,55 → 291.164,11 | 1.001× [0.961, 1.006] | 418.906,77 |
| Letture completate | op/s | 432.919,83 → 425.757,50 | 0.999× [0.983, 1.015] | 292.958,55 → 291.164,11 | 1.001× [0.961, 1.006] | 418.906,77 |
| Lettura completata · frequenza di servizio | op/s | 112.103,60 → 111.525,01 | 0.995× [0.993, 1.008] | 74.721,66 → 74.897,44 | 1.002× [0.965, 1.005] | 112.344,65 |
| Preparazione | ms | 27,007 → 25,723 | 0.954× [0.886, 0.982] | 45,451 → 45,651 | 1.006× [0.977, 1.099] | 18,026 |
| Durata totale del carico | ms | 2,365 → 2,405 | 1.001× [0.985, 1.017] | 3,495 → 3,517 | 0.999× [0.994, 1.041] | 2,444 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 13,542 → 13,625 | 0.997× [0.994, 1.006] | 21,709 → 21,958 | 1.011× [0.996, 1.025] | 7,208 |
| Lettura completata · P95 | µs | 18,459 → 18,375 | 1.020× [0.963, 1.044] | 27,042 → 27,167 | 0.997× [0.992, 1.031] | 20,583 |
| Lettura completata · P99 | µs | 33,167 → 31,083 | 0.959× [0.918, 0.985] | 62,708 → 62,500 | 1.054× [0.997, 1.067] | 29,625 |
| Lettura completata · minimo dei campioni | µs | 0,958 → 1 | 1.000× [1.000, 1.044] | 0,917 → 1 | 1.043× [0.999, 1.092] | 2,375 |
| Lettura completata · massimo dei campioni | µs | 90,542 → 88,458 | 0.977× [0.960, 1.070] | 121,041 → 118,125 | 0.946× [0.937, 1.002] | 39,666 |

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
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 2,125 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 2,125 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,953 → 10,078 | 1.013× [1.009, 1.017] | 11,469 → 11,562 | 1.010× [1.005, 1.014] | 7,422 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,8496 → 3,8428 | 0.992× [0.992, 1.003] | 4,1232 → 4,1171 | 0.997× [0.984, 1.010] | 3,2271 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 34 → 40 | 1.176× [1.103, 1.750] | 22 → 15 | 0.750× [0.682, 0.840] | 629 |
| CPU di sistema | ms | 2,526 → 2,497 | 0.955× [0.949, 0.989] | 1,608 → 1,576 | 0.978× [0.972, 1.062] | 3,489 |
| CPU totale | ms | 9,341 → 9,353 | 1.001× [0.990, 1.007] | 13,871 → 13,906 | 1.002× [0.998, 1.039] | 7,705 |
| CPU utente | ms | 6,761 → 6,856 | 1.013× [1.003, 1.022] | 12,249 → 12,333 | 1.006× [1.001, 1.036] | 4,216 |
| Occupazione CPU del processo | % | 391,38 → 391,88 | 1.005× [0.985, 1.005] | 393,85 → 395,40 | 0.999× [0.998, 1.009] | 315,20 |
| RSS corrente a fine telemetria | MiB | 9,547 → 9,656 | 1.011× [1.008, 1.016] | 11,047 → 11,125 | 1.008× [1.004, 1.013] | 7,359 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,142 → 9,186 | 1.004× [0.977, 1.009] | 14,432 → 14,480 | 1.003× [0.995, 1.024] | 8,071 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 54 → 56 | 1.037× [0.947, 1.075] | 82 → 83 | 1.012× [1.000, 1.037] | 24 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,953 → 10,078 | 1.013× [1.009, 1.017] | 11,469 → 11,562 | 1.010× [1.005, 1.014] | 7,422 |
| Intervallo wall della telemetria | ms | 2,365 → 2,405 | 1.001× [0.985, 1.017] | 3,495 → 3,517 | 0.999× [0.994, 1.041] | 2,444 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 9,875 |
| Operazioni completate (totale) | op/s | 446.978,58 → 447.699,20 | 1.007× [0.976, 1.023] | 361.268,36 → 360.502,58 | 0.985× [0.975, 1.033] | 356.349,48 |
| Letture completate | op/s | 446.978,58 → 447.699,20 | 1.007× [0.976, 1.023] | 361.268,36 → 360.502,58 | 0.985× [0.975, 1.033] | 356.349,48 |
| Lettura completata · frequenza di servizio | op/s | 59.332,06 → 59.250,87 | 1.000× [0.969, 1.003] | 47.655,18 → 48.192,01 | 1.011× [0.977, 1.017] | 47.002,28 |
| Preparazione | ms | 26,639 → 27,032 | 1.024× [1.015, 1.050] | 44,257 → 44,722 | 0.982× [0.975, 1.018] | 18,591 |
| Durata totale del carico | ms | 4,582 → 4,574 | 0.993× [0.978, 1.025] | 5,669 → 5,681 | 1.015× [0.968, 1.025] | 5,747 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 18 → 18,250 | 1.014× [0.984, 1.022] | 24,812 → 24,750 | 0.997× [0.985, 1.014] | 15,542 |
| Lettura completata · P95 | µs | 38,708 → 40,542 | 1.049× [0.958, 1.062] | 48 → 46,792 | 0.995× [0.964, 1.020] | 58,917 |
| Lettura completata · P99 | µs | 58,250 → 56,583 | 0.971× [0.862, 1.164] | 91,958 → 94,292 | 1.007× [0.941, 1.048] | 84,750 |
| Lettura completata · minimo dei campioni | µs | 0,958 → 1,041 | 1.038× [1.000, 1.087] | 1 → 1 | 1.036× [1.000, 1.044] | 2,250 |
| Lettura completata · massimo dei campioni | µs | 225,833 → 190,292 | 0.818× [0.748, 0.998] | 229,709 → 241,542 | 1.000× [0.973, 1.260] | 146,875 |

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
| Spazio allocato dal filesystem | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 2,125 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 0,922 → 0,922 | 1.000× [1.000, 1.000] | 2,125 → 2,125 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,875 → 11,047 | 1.017× [1.007, 1.019] | 12,984 → 13,125 | 1.008× [1.006, 1.011] | 8,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,2738 → 4,2999 | 1.008× [1.002, 1.027] | 4,9135 → 4,9258 | 0.999× [0.988, 1.018] | 3,2428 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 811 → 859 | 1.109× [0.985, 1.175] | 506 → 507 | 0.990× [0.883, 1.125] | 1.837 |
| CPU di sistema | ms | 12,642 → 12,532 | 0.998× [0.989, 1.044] | 9,376 → 9,164 | 0.974× [0.968, 1.052] | 23,119 |
| CPU totale | ms | 32,056 → 32,055 | 1.000× [0.993, 1.023] | 41,850 → 41,380 | 0.989× [0.983, 1.027] | 35,436 |
| CPU utente | ms | 19,414 → 19,551 | 1.007× [0.990, 1.010] | 32,439 → 32,260 | 0.993× [0.988, 1.020] | 12,317 |
| Occupazione CPU del processo | % | 699,63 → 703,57 | 1.001× [0.999, 1.023] | 737,77 → 739,08 | 1.002× [0.974, 1.016] | 612,21 |
| RSS corrente a fine telemetria | MiB | 10,062 → 10,188 | 1.016× [1.006, 1.017] | 12,141 → 12,266 | 1.008× [1.004, 1.012] | 8,094 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,582 → 19,666 | 1.004× [1.000, 1.026] | 27,854 → 27,938 | 1.003× [0.986, 1.025] | 18,773 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 111 → 115 | 1.017× [1.009, 1.036] | 180 → 179 | 1.005× [0.994, 1.006] | 48 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,875 → 11,047 | 1.017× [1.007, 1.019] | 12,984 → 13,125 | 1.008× [1.006, 1.011] | 8,250 |
| Intervallo wall della telemetria | ms | 4,582 → 4,574 | 0.993× [0.978, 1.025] | 5,669 → 5,681 | 1.015× [0.968, 1.025] | 5,747 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,152 |
| Operazioni completate (totale) | op/s | 177,05 → 175,08 | 0.989× [0.894, 1.053] | 168,18 → 168,66 | 1.003× [0.981, 1.003] | 514,02 |
| Operazioni completate, checkpoint finale incluso | op/s | 177,05 → 175,08 | 0.989× [0.894, 1.053] | 168,18 → 168,66 | 1.003× [0.981, 1.003] | 501,35 |
| Scritture completate, checkpoint finale incluso | op/s | 88,52 → 87,54 | 0.989× [0.894, 1.053] | 84,09 → 84,33 | 1.003× [0.981, 1.003] | 250,67 |
| Letture completate | op/s | 88,52 → 87,54 | 0.989× [0.894, 1.053] | 84,09 → 84,33 | 1.003× [0.981, 1.003] | 257,01 |
| Lettura completata · frequenza di servizio | op/s | 58.456,46 → 53.485,41 | 0.915× [0.889, 1.067] | 37.892,33 → 35.707,63 | 0.938× [0.843, 0.976] | 185.595,47 |
| Preparazione | ms | 27,866 → 29,394 | 0.999× [0.965, 1.165] | 50,781 → 47,098 | 0.941× [0.925, 0.972] | 19,857 |
| Durata totale del carico | ms | 361,485 → 365,549 | 1.011× [0.950, 1.119] | 380,549 → 379,454 | 0.997× [0.997, 1.019] | 124,509 |
| Scritture completate | op/s | 88,52 → 87,54 | 0.989× [0.894, 1.053] | 84,09 → 84,33 | 1.003× [0.981, 1.003] | 257,01 |
| Scrittura completata · frequenza di servizio | op/s | 88,54 → 87,56 | 0.989× [0.894, 1.053] | 84,11 → 84,35 | 1.003× [0.981, 1.003] | 257,19 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 13,562 → 13,938 | 1.028× [0.997, 1.203] | 24,896 → 24,812 | 0.997× [0.992, 1.170] | 4,083 |
| Lettura completata · P95 | µs | 36,167 → 87,083 | 2.408× [1.264, 2.612] | 75,083 → 120,959 | 1.633× [1.555, 1.707] | 10,083 |
| Lettura completata · minimo dei campioni | µs | 1,041 → 1,125 | 1.081× [1.001, 1.174] | 1,125 → 1,166 | 0.966× [0.963, 1.217] | 3,667 |
| Lettura completata · massimo dei campioni | µs | 279,833 → 238,792 | 0.853× [0.689, 0.986] | 302,333 → 301,750 | 1.027× [0.898, 1.104] | 27,542 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,137 → 11,100 | 0.997× [0.922, 1.092] | 11,972 → 11,994 | 1.010× [1.001, 1.080] | 3,975 |
| Scrittura completata · P95 | ms | 12,889 → 12,964 | 1.079× [0.925, 1.082] | 13,031 → 12,950 | 0.999× [0.926, 1.073] | 4,026 |
| Scrittura completata · minimo dei campioni | ms | 9,962 → 9,046 | 0.902× [0.899, 1.108] | 10,097 → 10,070 | 0.994× [0.985, 1.000] | 2,978 |
| Scrittura completata · massimo dei campioni | ms | 13,001 → 13,090 | 1.083× [1.002, 1.539] | 17,481 → 13,446 | 0.801× [0.703, 0.948] | 8,477 |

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
| Spazio allocato dal filesystem | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 5,125 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 5,125 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,828 → 10 | 1.017× [1.017, 1.019] | 10,969 → 11 | 1.003× [1.003, 1.007] | 6,984 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,902 → 0,902 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0112 → 0,0120 | 1.069× [0.464, 1.262] | 0,0123 → 0,0122 | 0.992× [0.963, 1.073] | 0,0145 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 445 → 443 | 0.996× [0.987, 1.044] | 445 → 450 | 1.000× [0.996, 1.023] | 144 |
| CPU di sistema | ms | 21,395 → 26,819 | 1.324× [0.972, 1.395] | 22,011 → 24,179 | 0.958× [0.724, 1.435] | 5,192 |
| CPU totale | ms | 33,518 → 40,385 | 1.285× [0.986, 1.379] | 34,264 → 36,802 | 0.971× [0.779, 1.344] | 5,959 |
| CPU utente | ms | 12,123 → 13,352 | 1.084× [1.009, 1.504] | 12,253 → 12,623 | 0.996× [0.913, 1.184] | 0,791 |
| Occupazione CPU del processo | % | 8,83 → 10,21 | 1.233× [1.038, 1.270] | 9,22 → 9,70 | 0.953× [0.782, 1.348] | 5,24 |
| RSS corrente a fine telemetria | MiB | 9,672 → 9,828 | 1.016× [1.016, 1.018] | 10,812 → 10,828 | 1.001× [1.001, 1.006] | 6,938 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,794 → 12,652 | 0.989× [0.894, 1.053] | 12,153 → 12,189 | 1.003× [0.981, 1.003] | 3,545 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,255 → 4,661 | 1.015× [0.519, 1.276] | 4,688 → 4,621 | 0.989× [0.960, 1.093] | 1,660 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 52 → 55 | 1.077× [0.963, 1.078] | 59 → 56 | 0.983× [0.917, 1.000] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,828 → 10 | 1.017× [1.017, 1.019] | 10,969 → 11 | 1.003× [1.003, 1.007] | 6,984 |
| Intervallo wall della telemetria | ms | 361,485 → 365,549 | 1.011× [0.950, 1.119] | 380,549 → 379,454 | 0.997× [0.997, 1.019] | 124,509 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,069 |
| Operazioni completate (totale) | op/s | 357,01 → 354,09 | 0.992× [0.981, 0.997] | 340,84 → 370,50 | 1.087× [0.992, 1.116] | 1.020,93 |
| Operazioni completate, checkpoint finale incluso | op/s | 357,01 → 354,09 | 0.992× [0.981, 0.997] | 340,84 → 370,50 | 1.087× [0.992, 1.116] | 989,09 |
| Scritture completate, checkpoint finale incluso | op/s | 89,25 → 88,52 | 0.992× [0.981, 0.997] | 85,21 → 92,63 | 1.087× [0.992, 1.116] | 247,27 |
| Letture completate | op/s | 267,76 → 265,57 | 0.992× [0.981, 0.997] | 255,63 → 277,88 | 1.087× [0.992, 1.116] | 765,69 |
| Lettura completata · frequenza di servizio | op/s | 42.999,42 → 46.954,33 | 1.092× [0.839, 1.153] | 35.965,15 → 33.741,46 | 0.940× [0.915, 1.046] | 91.577,97 |
| Preparazione | ms | 29,769 → 30,398 | 0.998× [0.950, 1.058] | 51,284 → 51,226 | 0.999× [0.920, 1.066] | 17,298 |
| Durata totale del carico | ms | 358,534 → 361,488 | 1.008× [1.003, 1.020] | 375,545 → 345,478 | 0.920× [0.896, 1.008] | 125,376 |
| Scritture completate | op/s | 89,25 → 88,52 | 0.992× [0.981, 0.997] | 85,21 → 92,63 | 1.087× [0.992, 1.116] | 255,23 |
| Scrittura completata · frequenza di servizio | op/s | 89,28 → 88,54 | 0.992× [0.981, 0.997] | 85,23 → 92,64 | 1.087× [0.992, 1.116] | 255,41 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 15,312 → 15,875 | 1.019× [1.005, 1.396] | 21,980 → 25,354 | 1.148× [1.021, 1.177] | 8,667 |
| Lettura completata · P95 | µs | 101,209 → 98,375 | 1.079× [0.586, 1.265] | 90,541 → 124,208 | 1.318× [0.857, 1.905] | 27,667 |
| Lettura completata · minimo dei campioni | µs | 1,084 → 1,208 | 1.114× [0.900, 1.390] | 0,917 → 1,125 | 1.174× [1.001, 1.363] | 2,584 |
| Lettura completata · massimo dei campioni | µs | 374 → 273,958 | 0.830× [0.599, 0.844] | 451,958 → 313,416 | 0.764× [0.687, 0.776] | 41,958 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,064 → 11,076 | 1.001× [1.000, 1.062] | 11,948 → 10,972 | 0.918× [0.901, 1.001] | 3,977 |
| Scrittura completata · P95 | ms | 12,033 → 12,940 | 1.001× [0.999, 1.089] | 12,923 → 12,893 | 0.998× [0.796, 1.078] | 4,053 |
| Scrittura completata · minimo dei campioni | ms | 9,955 → 9,946 | 0.999× [0.975, 1.096] | 10,050 → 9,497 | 0.945× [0.940, 1.004] | 3,027 |
| Scrittura completata · massimo dei campioni | ms | 12,064 → 12,961 | 1.000× [0.926, 1.236] | 12,938 → 12,907 | 0.998× [0.668, 1.079] | 8,297 |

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
| Spazio allocato dal filesystem | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 5,125 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 5,125 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,016 → 10,156 | 1.014× [1.012, 1.027] | 11,375 → 11,484 | 1.008× [1.007, 1.014] | 7,234 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,902 → 0,902 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0144 → 0,0140 | 0.976× [0.784, 1.002] | 0,0164 → 0,0183 | 1.114× [0.908, 2.068] | 0,0239 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 446 → 451 | 1.007× [1.000, 1.016] | 453 → 449 | 1.000× [0.991, 1.000] | 202 |
| CPU di sistema | ms | 21,115 → 21,157 | 1.001× [0.989, 1.010] | 21,306 → 21,176 | 0.994× [0.718, 1.031] | 5,019 |
| CPU totale | ms | 33,659 → 33,986 | 1.010× [0.998, 1.018] | 34,143 → 34,018 | 0.996× [0.726, 1.039] | 6,157 |
| CPU utente | ms | 12,585 → 12,829 | 1.009× [0.992, 1.073] | 12,837 → 12,842 | 1.000× [0.739, 1.052] | 1,122 |
| Occupazione CPU del processo | % | 9,39 → 9,40 | 0.998× [0.995, 1.001] | 9,09 → 9,52 | 1.031× [0.789, 1.112] | 4,91 |
| RSS corrente a fine telemetria | MiB | 9,828 → 9,953 | 1.013× [1.000, 1.026] | 11,188 → 11,281 | 1.007× [1.006, 1.013] | 7,156 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,900 → 12,794 | 0.992× [0.981, 0.997] | 12,315 → 13,387 | 1.087× [0.992, 1.116] | 3,521 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,305 → 5,173 | 0.978× [0.799, 1.011] | 6,133 → 6,312 | 0.998× [0.915, 1.902] | 2,990 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 76 → 74 | 0.974× [0.895, 1.013] | 96 → 96 | 1.021× [0.909, 1.021] | 12 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,016 → 10,156 | 1.014× [1.012, 1.027] | 11,375 → 11,484 | 1.008× [1.007, 1.014] | 7,234 |
| Intervallo wall della telemetria | ms | 358,534 → 361,488 | 1.008× [1.003, 1.020] | 375,545 → 345,478 | 0.920× [0.896, 1.008] | 125,376 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,127 |
| Operazioni completate (totale) | op/s | 678,17 → 704,08 | 1.003× [0.992, 1.058] | 694,82 → 674,73 | 0.964× [0.948, 1.019] | 2.082,05 |
| Operazioni completate, checkpoint finale incluso | op/s | 678,17 → 704,08 | 1.003× [0.992, 1.058] | 694,82 → 674,73 | 0.964× [0.948, 1.019] | 2.016,26 |
| Scritture completate, checkpoint finale incluso | op/s | 84,77 → 88,01 | 1.003× [0.992, 1.058] | 86,85 → 84,34 | 0.964× [0.948, 1.019] | 252,03 |
| Letture completate | op/s | 593,40 → 616,07 | 1.003× [0.992, 1.058] | 607,97 → 590,39 | 0.964× [0.948, 1.019] | 1.821,79 |
| Lettura completata · frequenza di servizio | op/s | 27.182,16 → 28.553,04 | 1.038× [0.977, 1.110] | 21.835,81 → 23.957,11 | 1.147× [0.818, 1.220] | 41.756,88 |
| Preparazione | ms | 29,730 → 28,873 | 0.971× [0.930, 1.008] | 50,058 → 46,315 | 0.925× [0.872, 1.148] | 21,070 |
| Durata totale del carico | ms | 377,486 → 363,596 | 0.997× [0.945, 1.009] | 368,438 → 379,412 | 1.038× [0.981, 1.055] | 122,956 |
| Scritture completate | op/s | 84,77 → 88,01 | 1.003× [0.992, 1.058] | 86,85 → 84,34 | 0.964× [0.948, 1.019] | 260,26 |
| Scrittura completata · frequenza di servizio | op/s | 84,80 → 88,04 | 1.003× [0.992, 1.058] | 86,87 → 84,37 | 0.964× [0.948, 1.019] | 260,55 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 21,230 → 20,167 | 0.993× [0.932, 1.061] | 28,792 → 27,167 | 0.927× [0.832, 1.205] | 10,250 |
| Lettura completata · P95 | µs | 144,250 → 92,500 | 0.895× [0.627, 0.998] | 184,542 → 181,959 | 1.033× [0.600, 1.155] | 80,292 |
| Lettura completata · P99 | µs | 362,084 → 377,666 | 1.006× [0.965, 1.043] | 500,791 → 459,708 | 0.939× [0.626, 1.362] | 158,958 |
| Lettura completata · minimo dei campioni | µs | 1,333 → 1 | 0.800× [0.750, 0.883] | 1,208 → 1,167 | 1.000× [0.794, 1.032] | 2,291 |
| Lettura completata · massimo dei campioni | µs | 579,208 → 450,833 | 0.881× [0.586, 0.967] | 639,083 → 486,417 | 0.797× [0.616, 0.854] | 213,458 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,931 → 11,113 | 0.998× [0.929, 1.003] | 11,885 → 11,938 | 1.009× [0.993, 1.108] | 3,932 |
| Scrittura completata · P95 | ms | 12,942 → 12,029 | 0.998× [0.929, 0.998] | 12,955 → 12,913 | 1.000× [0.922, 1.003] | 4,054 |
| Scrittura completata · minimo dei campioni | ms | 10,102 → 9,980 | 0.992× [0.914, 1.062] | 9,944 → 10,856 | 1.106× [1.000, 1.208] | 2,902 |
| Scrittura completata · massimo dei campioni | ms | 12,968 → 12,929 | 1.000× [0.678, 1.068] | 13,096 → 13,066 | 0.991× [0.768, 1.005] | 7,704 |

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
| Spazio allocato dal filesystem | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 5,125 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 3,938 → 3,938 | 1.000× [1.000, 1.000] | 5,125 → 5,125 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,625 → 10,781 | 1.016× [1.013, 1.019] | 12,562 → 12,516 | 1.006× [0.996, 1.017] | 7,812 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,902 → 0,902 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0182 → 0,0200 | 1.100× [1.010, 1.104] | 0,0290 → 0,0293 | 1.011× [0.565, 1.672] | 0,0414 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 579 → 583 | 0.990× [0.988, 1.007] | 543 → 553 | 1.017× [0.967, 1.026] | 319 |
| CPU di sistema | ms | 24,447 → 23,637 | 0.965× [0.955, 1.011] | 23,800 → 20,176 | 0.848× [0.820, 1.400] | 7,065 |
| CPU totale | ms | 39,684 → 38,467 | 0.969× [0.969, 1.004] | 39,039 → 33,921 | 0.869× [0.824, 1.413] | 9,183 |
| CPU utente | ms | 14,924 → 14,808 | 0.992× [0.977, 0.993] | 15,239 → 13,934 | 0.902× [0.830, 1.431] | 2,118 |
| Occupazione CPU del processo | % | 10,51 → 10,57 | 0.996× [0.972, 1.025] | 10,60 → 9,17 | 0.839× [0.837, 1.339] | 7,47 |
| RSS corrente a fine telemetria | MiB | 10,094 → 10,219 | 1.016× [1.011, 1.017] | 11,984 → 11,906 | 1.001× [0.992, 1.014] | 7,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,252 → 12,720 | 1.003× [0.992, 1.058] | 12,553 → 12,190 | 0.964× [0.948, 1.019] | 3,590 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 6,987 → 7,267 | 1.040× [1.019, 1.101] | 10,691 → 11,215 | 1.049× [0.595, 1.640] | 5,092 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 117 → 117 | 1.025× [0.991, 1.035] | 173 → 164 | 0.982× [0.921, 1.040] | 21 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,625 → 10,781 | 1.016× [1.013, 1.019] | 12,562 → 12,516 | 1.006× [0.996, 1.017] | 7,812 |
| Intervallo wall della telemetria | ms | 377,486 → 363,596 | 0.997× [0.945, 1.009] | 368,438 → 379,412 | 1.038× [0.981, 1.055] | 122,956 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,421 |
| Operazioni completate (totale) | op/s | 172,90 → 172,65 | 1.002× [0.987, 1.020] | 168,47 → 171,73 | 1.019× [0.988, 1.045] | 522,75 |
| Operazioni completate, checkpoint finale incluso | op/s | 172,90 → 172,65 | 1.002× [0.987, 1.020] | 168,47 → 171,73 | 1.019× [0.988, 1.045] | 519,14 |
| Scritture completate, checkpoint finale incluso | op/s | 86,45 → 86,33 | 1.002× [0.987, 1.020] | 84,23 → 85,87 | 1.019× [0.988, 1.045] | 259,57 |
| Letture completate | op/s | 86,45 → 86,33 | 1.002× [0.987, 1.020] | 84,23 → 85,87 | 1.019× [0.988, 1.045] | 261,37 |
| Lettura completata · frequenza di servizio | op/s | 97.415,82 → 94.476,24 | 0.965× [0.828, 1.018] | 61.609,91 → 62.033,12 | 0.931× [0.774, 1.414] | 233.593,27 |
| Preparazione | ms | 23,703 → 23,259 | 0.993× [0.925, 1.106] | 36,857 → 36,623 | 1.001× [0.871, 1.006] | 15,335 |
| Durata totale del carico | s | 1,481 → 1,483 | 0.998× [0.980, 1.013] | 1,520 → 1,491 | 0.981× [0.957, 1.012] | 0,490 |
| Scritture completate | op/s | 86,45 → 86,33 | 1.002× [0.987, 1.020] | 84,23 → 85,87 | 1.019× [0.988, 1.045] | 261,37 |
| Scrittura completata · frequenza di servizio | op/s | 86,45 → 86,33 | 1.002× [0.987, 1.020] | 84,24 → 85,87 | 1.019× [0.988, 1.045] | 261,42 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 13,187 → 13,354 | 1.105× [0.991, 1.180] | 22,188 → 20,020 | 1.012× [0.672, 1.364] | 3,750 |
| Lettura completata · P95 | µs | 16,875 → 16,917 | 1.002× [0.821, 1.236] | 27,833 → 29,291 | 1.078× [0.710, 1.290] | 5,708 |
| Lettura completata · P99 | µs | 44,375 → 95,250 | 2.146× [1.318, 2.452] | 85,458 → 116,208 | 1.684× [0.817, 1.695] | 10,375 |
| Lettura completata · minimo dei campioni | µs | 1,041 → 1,041 | 1.000× [0.833, 1.161] | 1,292 → 1,291 | 0.967× [0.912, 1.066] | 3,500 |
| Lettura completata · massimo dei campioni | µs | 278,667 → 252,667 | 0.907× [0.748, 1.180] | 346,625 → 299,709 | 0.865× [0.668, 1.129] | 29,834 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 11,895 → 11,869 | 0.997× [0.994, 1.006] | 11,979 → 11,892 | 0.995× [0.993, 1.006] | 3,976 |
| Scrittura completata · P95 | ms | 12,905 → 12,614 | 0.998× [0.976, 1.002] | 12,942 → 12,924 | 0.999× [0.924, 1.001] | 4,032 |
| Scrittura completata · P99 | ms | 12,962 → 12,982 | 1.004× [0.928, 1.148] | 13,946 → 13,056 | 0.936× [0.685, 1.007] | 8,615 |
| Scrittura completata · minimo dei campioni | ms | 9,066 → 9,943 | 0.996× [0.994, 1.107] | 9,943 → 9,988 | 1.005× [0.901, 1.098] | 2,996 |
| Scrittura completata · massimo dei campioni | ms | 13,037 → 14,045 | 1.002× [0.741, 1.279] | 18,788 → 14,940 | 0.795× [0.664, 0.928] | 9,730 |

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
| Spazio allocato dal filesystem | MiB | 13,141 → 12,953 | 1.000× [0.986, 1.015] | 12,938 → 13,312 | 1.029× [1.007, 1.036] | 0,020 |
| File principale | MiB | 12,266 → 12,266 | 1.000× [1.000, 1.000] | 12,531 → 12,531 | 1.000× [1.000, 1.000] | 0,020 |
| Picco RSS | MiB | 8,562 → 8,766 | 1.024× [1.018, 1.026] | 9,047 → 9,281 | 1.028× [0.990, 1.059] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,508 → 1,508 | 1.000× [1.000, 1.000] | 1,476 → 1,476 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0087 → 0,0092 | 1.101× [0.625, 1.129] | 0,0084 → 0,0141 | 1.678× [0.874, 2.308] | 0,0086 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.774 → 1.775 | 1.005× [0.997, 1.011] | 1.773 → 1.760 | 0.991× [0.987, 1.002] | 570 |
| CPU di sistema | ms | 88,312 → 88,757 | 1.037× [0.988, 1.162] | 91,537 → 78,388 | 0.827× [0.814, 0.988] | 27,872 |
| CPU totale | ms | 139,587 → 139,603 | 1.027× [0.981, 1.164] | 142,707 → 123,577 | 0.830× [0.826, 1.010] | 31,081 |
| CPU utente | ms | 51,228 → 51,697 | 1.010× [0.968, 1.168] | 51,170 → 45,189 | 0.847× [0.835, 1.051] | 3,209 |
| Occupazione CPU del processo | % | 9,43 → 9,56 | 1.014× [0.983, 1.187] | 9,39 → 8,19 | 0.863× [0.846, 0.997] | 6,33 |
| RSS corrente a fine telemetria | MiB | 8,406 → 8,594 | 1.022× [1.017, 1.024] | 8,891 → 9,109 | 1.026× [0.988, 1.058] | 6,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 12,495 → 12,477 | 1.002× [0.987, 1.020] | 12,174 → 12,410 | 1.019× [0.988, 1.045] | 3,581 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 12,896 → 13,171 | 1.115× [0.613, 1.127] | 13,230 → 21,243 | 1.606× [0.884, 2.264] | 4,234 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 57 → 62 | 1.088× [1.070, 1.088] | 59 → 64 | 1.016× [0.915, 1.347] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,562 → 8,766 | 1.024× [1.018, 1.026] | 9,047 → 9,281 | 1.028× [0.990, 1.059] | 6,859 |
| Intervallo wall della telemetria | s | 1,481 → 1,483 | 0.998× [0.980, 1.013] | 1,520 → 1,491 | 0.981× [0.957, 1.012] | 0,490 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 11,432 → 12,749 | 1.120× [0.884, 1.189] | 11,436 → 11,706 | 1.013× [0.960, 1.032] | 8,459 |
| Commit | ms | 11,432 → 12,749 | 1.120× [0.884, 1.189] | 11,436 → 11,706 | 1.013× [0.960, 1.032] | 4,411 |
| Caricamento con tutte le fasi previste | ms | 12,187 → 14,137 | 1.162× [0.986, 1.235] | 24,173 → 25,128 | 1.039× [0.887, 1.126] | 8,966 |
| Righe, tutte le fasi previste | righe/s | 82.053,2 → 70.734,7 | 0.860× [0.810, 1.014] | 41.367,8 → 39.796,0 | 0.962× [0.888, 1.127] | 111.537,1 |
| Consolidamento | ms | — | — | 11,078 → 11,994 | 1.083× [0.720, 1.184] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 285.730,61 → 359.247,02 | 1.389× [1.257, 1.454] | 288.467,09 → 363.636,36 | 1.261× [1.203, 1.521] | 260.294,65 |
| Caricamento durevole | ms | 12,187 → 14,137 | 1.162× [0.986, 1.235] | 12,183 → 13,092 | 1.075× [1.003, 1.079] | 8,966 |
| Righe durevoli | righe/s | 82.053,2 → 70.734,7 | 0.860× [0.810, 1.014] | 82.083,5 → 76.380,8 | 0.931× [0.927, 0.997] | 111.537,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 47.076,99 → 46.367,99 | 0.994× [0.985, 1.228] | 49.483,88 → 46.802,02 | 0.946× [0.942, 1.026] | 57.444,19 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 368.080,09 → 337.063,50 | 0.921× [0.860, 1.230] | 361.480,62 → 359.272,83 | 1.039× [0.735, 1.041] | 28.660,19 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 172.908,67 → 240.003,84 | 1.185× [1.105, 1.388] | 234.378,66 → 209.801,95 | 0.862× [0.818, 0.898] | 7.642,35 |
| Caricamento SQL | ms | 0,780 → 1,458 | 1.930× [1.780, 2.003] | 0,777 → 1,371 | 1.762× [1.630, 2.012] | 0,515 |
| Righe caricate | righe/s | 1.282.598,9 → 685.753,5 | 0.518× [0.499, 0.562] | 1.286.862,2 → 729.438,8 | 0.568× [0.497, 0.614] | 1.941.902,2 |
| Apertura e DDL | ms | 22,063 → 20,539 | 0.931× [0.897, 1.029] | 20,473 → 20,250 | 0.990× [0.978, 1.073] | 9,182 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 521.811,73 → 506.277,85 | 1.004× [0.958, 1.533] | 388.349,51 → 483.933,41 | 1.221× [1.054, 1.419] | 224.719,10 |
| Riapertura | µs | 227,042 → 222,375 | 0.968× [0.940, 0.998] | 221,833 → 218,583 | 0.945× [0.944, 1.002] | 664,875 |
| Transazione con rollback | µs | 39,166 → 34,792 | 0.924× [0.847, 0.963] | 38,166 → 34,875 | 0.957× [0.884, 0.973] | 14,375 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 79.468,51 → 85.835,44 | 1.134× [1.080, 1.271] | 87.845,67 → 79.473,57 | 0.910× [0.774, 1.068] | 35.283,57 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 67,625 → 69,167 | 0.998× [0.998, 1.023] | 67,125 → 63,042 | 0.920× [0.907, 1.353] | 13,541 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 2,917 → 1,084 | 0.365× [0.343, 0.591] | 3,042 → 1 | 0.395× [0.329, 0.615] | 3,459 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,375 → 0,917 | 0.758× [0.648, 0.840] | 1,042 → 1 | 1.000× [0.845, 1.040] | 3,209 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,500 → 9,334 | 0.927× [0.897, 1.098] | 9,917 → 9,041 | 0.850× [0.819, 1.160] | 5,125 |
| Equi-JOIN · prima chiamata | µs | 72,917 → 76,333 | 1.047× [0.907, 1.050] | 69,709 → 73,500 | 1.021× [0.919, 1.109] | 37 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,167 → 15,458 | 0.886× [0.692, 1.126] | 18,542 → 18,542 | 0.974× [0.938, 1.124] | 16,667 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14 → 14 | 1.009× [0.727, 1.009] | 13,708 → 14,750 | 1.099× [1.040, 1.109] | 15,250 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 39,958 → 40,375 | 1.010× [0.912, 1.015] | 35,333 → 35,250 | 0.934× [0.928, 0.998] | 21,083 |
| SUM filtrata · prima chiamata | µs | 107,042 → 156,125 | 1.387× [0.824, 1.459] | 124,167 → 123 | 0.967× [0.964, 1.000] | 43,958 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,834 | 0.929× [0.772, 1.048] | 1,708 → 1,792 | 1.103× [0.976, 1.415] | 34,666 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,625 → 1,750 | 1.001× [0.824, 1.077] | 1,584 → 1,583 | 1.025× [0.947, 1.055] | 33,958 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,584 → 8,041 | 1.221× [0.815, 1.271] | 6,750 → 6,750 | 0.944× [0.857, 1.432] | 36,667 |
| GROUP BY COUNT · prima chiamata | µs | 205,333 → 205,042 | 0.985× [0.831, 1.041] | 218,459 → 225,042 | 1.030× [1.022, 1.031] | 152,917 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 4,500 → 3 | 0.897× [0.667, 0.986] | 3,250 → 3,666 | 1.167× [1.077, 1.222] | 128,416 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 3,125 → 2,875 | 0.940× [0.920, 0.955] | 2,750 → 2,959 | 1.093× [1.060, 1.106] | 126,500 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 12,041 → 8,583 | 0.713× [0.694, 0.803] | 8,625 → 8,417 | 0.990× [0.976, 1.151] | 138,500 |
| Ricerca puntuale · prima chiamata | µs | 44,042 → 43,375 | 0.989× [0.906, 1.003] | 70,084 → 69,833 | 0.996× [0.920, 1.117] | 8,875 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,250 → 1,375 | 1.033× [0.688, 1.100] | 1,333 → 1,333 | 1.033× [0.372, 1.095] | 4,292 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,167 → 1,125 | 0.964× [0.703, 1.039] | 1,250 → 1,208 | 0.934× [0.906, 1.074] | 4,125 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,708 → 4,584 | 0.956× [0.862, 1.019] | 5,042 → 4,959 | 1.008× [0.937, 1.135] | 5,167 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 72,959 → 70,750 | 0.942× [0.938, 0.982] | 97,958 → 106,583 | 1.094× [1.039, 1.110] | 36,041 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 14,250 → 8,584 | 0.751× [0.566, 0.845] | 10,500 → 12,833 | 1.234× [0.818, 1.495] | 28,833 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 9,542 → 8,208 | 0.947× [0.701, 0.974] | 8,292 → 8,833 | 1.065× [0.963, 1.065] | 25,625 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 15 → 15,458 | 1.152× [1.019, 1.237] | 14,084 → 17,541 | 1.173× [1.116, 1.281] | 29,584 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 7,578 → 7,969 | 1.052× [1.041, 1.066] | 7,594 → 7,875 | 1.039× [1.031, 1.043] | 6,641 |
| Picco RSS, consolidamento | MiB | — | — | 7,969 → 8,188 | 1.031× [1.027, 1.034] | — |
| Picco RSS, caricamento sql | MiB | 7,062 → 7,375 | 1.044× [1.038, 1.062] | 7,047 → 7,297 | 1.035× [1.031, 1.042] | 6,641 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 606,21 → 606,21 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,484 → 6,469 | 0.998× [0.995, 0.998] | 6,484 → 6,469 | 0.998× [0.995, 0.998] | 6,531 |
| Picco RSS | MiB | 8,516 → 8,781 | 1.031× [1.029, 1.050] | 8,828 → 9,125 | 1.028× [1.019, 1.034] | 6,875 |
| Picco RSS, riapertura | MiB | 8,516 → 8,781 | 1.031× [1.029, 1.050] | 8,828 → 9,109 | 1.027× [1.017, 1.032] | 6,875 |
| Picco RSS, transazione con rollback | MiB | 8,484 → 8,766 | 1.033× [1.031, 1.052] | 8,812 → 9,094 | 1.028× [1.019, 1.032] | 6,859 |
| RSS corrente | MiB | 8,516 → 8,781 | 1.031× [1.029, 1.050] | 8,828 → 9,125 | 1.028× [1.019, 1.034] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,475 → 1,475 | 1.000× [1.000, 1.000] | 1,500 → 1,500 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 20,139 → 20,139 | 1.000× [1.000, 1.000] | 37,888 → 37,888 | 1.000× [1.000, 1.000] | 6,144 |
| Potenza media attribuita | W | 0,2477 → 0,2562 | 1.035× [0.410, 1.104] | 0,2357 → 0,2521 | 1.033× [1.032, 1.100] | 0,4851 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 34 → 36 | 1.029× [0.971, 1.091] | 51 → 50 | 0.980× [0.962, 1.020] | 21 |
| CPU totale per riga logica del carico | ns/riga | 4.705 → 5.356 | 1.162× [1.117, 1.355] | 6.605 → 7.398 | 1.101× [1.052, 1.168] | 4.611 |
| CPU di sistema | ms | 3,072 → 3,489 | 1.158× [1.093, 1.414] | 4,291 → 4,847 | 1.101× [1.039, 1.163] | 2,278 |
| CPU totale | ms | 4,705 → 5,356 | 1.162× [1.117, 1.355] | 6,605 → 7,398 | 1.101× [1.052, 1.168] | 4,611 |
| CPU utente | ms | 1,633 → 1,897 | 1.171× [1.162, 1.177] | 2,314 → 2,551 | 1.101× [1.076, 1.176] | 2,324 |
| Occupazione CPU del processo | % | 13,90 → 15,57 | 1.120× [1.119, 1.345] | 14,45 → 15,88 | 1.099× [1.042, 1.141] | 22,40 |
| RSS corrente a fine telemetria | MiB | 8,516 → 8,781 | 1.031× [1.029, 1.050] | 8,828 → 9,125 | 1.028× [1.019, 1.034] | 6,859 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 472 → 472 | 1.000× [1.000, 1.000] | 888 → 888 | 1.000× [1.000, 1.000] | 144 |
| Velocità di scrittura attribuita | MiB/s | 12,991 → 12,506 | 0.993× [0.963, 1.003] | 18,975 → 18,559 | 0.990× [0.942, 1.036] | 6,833 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 8,787 → 9,443 | 1.075× [0.413, 1.101] | 10,632 → 11,617 | 1.062× [1.043, 1.096] | 9,984 |
| Energia attribuita per riga logica del carico | nJ/riga | 8.787,20 → 9.443,40 | 1.075× [0.413, 1.101] | 10.631,98 → 11.616,95 | 1.062× [1.043, 1.096] | 9.983,54 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 201 → 219 | 1.090× [1.085, 1.139] | 221 → 241 | 1.077× [1.052, 1.090] | 101 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,516 → 8,781 | 1.031× [1.029, 1.050] | 8,828 → 9,125 | 1.028× [1.019, 1.034] | 6,875 |
| Intervallo wall della telemetria | ms | 35,482 → 36,858 | 1.007× [0.997, 1.039] | 45,702 → 46,727 | 1.010× [0.965, 1.062] | 20,582 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 15,613 → 14,867 | 0.968× [0.800, 1.079] | 16,539 → 14,774 | 0.896× [0.849, 0.950] | 9,202 |
| Commit | ms | 15,613 → 14,867 | 0.968× [0.800, 1.079] | 16,539 → 14,774 | 0.896× [0.849, 0.950] | 4,140 |
| Caricamento con tutte le fasi previste | ms | 18,371 → 18,356 | 1.002× [0.853, 1.105] | 39,292 → 37,543 | 0.978× [0.931, 1.057] | 13,995 |
| Righe, tutte le fasi previste | righe/s | 544.325,0 → 544.784,7 | 0.998× [0.905, 1.172] | 254.502,8 → 266.361,8 | 1.023× [0.946, 1.074] | 714.555,8 |
| Consolidamento | ms | — | — | 19,969 → 20,065 | 1.008× [0.960, 1.119] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 285.013,97 → 402.673,75 | 1.360× [1.211, 1.504] | 337.997,70 → 398.660,50 | 1.221× [1.179, 1.403] | 209.793,14 |
| Caricamento durevole | ms | 18,371 → 18,356 | 1.002× [0.853, 1.105] | 19,324 → 18,282 | 0.947× [0.902, 0.994] | 13,995 |
| Righe durevoli | righe/s | 544.325,0 → 544.784,7 | 0.998× [0.905, 1.172] | 517.501,2 → 546.974,9 | 1.056× [1.006, 1.108] | 714.555,8 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 51.064,18 → 53.475,94 | 1.037× [1.014, 1.062] | 46.856,84 → 52.493,44 | 1.065× [0.979, 1.246] | 53.309,45 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 314.960,63 → 342.888,49 | 1.011× [1.003, 1.089] | 341.903,72 → 339.997,28 | 0.961× [0.763, 1.063] | 3.329,45 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 188.090,13 → 185.763,11 | 0.908× [0.881, 1.019] | 224.315,84 → 206.526,23 | 0.966× [0.794, 1.191] | 781,71 |
| Caricamento SQL | ms | 2,823 → 3,455 | 1.185× [1.179, 1.253] | 2,784 → 3,482 | 1.238× [1.229, 1.251] | 4,753 |
| Righe caricate | righe/s | 3.542.906,9 → 2.894.041,9 | 0.844× [0.798, 0.848] | 3.591.738,6 → 2.871.500,4 | 0.808× [0.799, 0.814] | 2.103.841,8 |
| Apertura e DDL | ms | 20,513 → 20,318 | 0.902× [0.834, 1.099] | 19,724 → 20,949 | 1.109× [0.997, 1.126] | 9,068 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 512.820,51 → 500.000 | 0.937× [0.734, 1.232] | 424.052,24 → 500.000 | 1.204× [0.975, 1.504] | 218.569,68 |
| Riapertura | µs | 223,291 → 225,125 | 0.962× [0.920, 1.041] | 220,750 → 221,541 | 1.004× [0.937, 1.037] | 672,584 |
| Transazione con rollback | µs | 38,500 → 38,500 | 1.025× [0.733, 1.058] | 36,584 → 38,417 | 1.016× [1.010, 1.143] | 33,083 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 94.786,73 → 98.438,76 | 1.039× [0.956, 1.191] | 89.416,65 → 90.909,09 | 1.017× [0.870, 1.089] | 34.090,83 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 75,541 → 69,875 | 0.925× [0.746, 1.115] | 68,958 → 66,792 | 1.005× [0.969, 1.095] | 17,709 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 2,708 → 1,083 | 0.400× [0.388, 0.750] | 1,375 → 1,083 | 0.750× [0.743, 0.818] | 4,500 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,167 → 0,916 | 0.821× [0.750, 0.845] | 1 → 0,917 | 0.917× [0.840, 0.956] | 4,167 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 9,250 → 8,042 | 0.907× [0.793, 0.980] | 8,125 → 8,250 | 0.913× [0.774, 1.026] | 6 |
| Equi-JOIN · prima chiamata | µs | 69,208 → 74,417 | 1.074× [0.847, 1.104] | 69,542 → 76,583 | 1.193× [1.077, 1.200] | 39,583 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,166 → 16,708 | 0.930× [0.833, 1.105] | 17,667 → 15,208 | 0.919× [0.752, 0.972] | 17,875 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,333 → 13,292 | 0.997× [0.945, 1.023] | 13,333 → 13,792 | 0.984× [0.855, 1.034] | 15,375 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 35,625 → 35,292 | 0.991× [0.990, 0.993] | 33,958 → 33,083 | 0.885× [0.807, 1.162] | 26,042 |
| SUM filtrata · prima chiamata | ms | 0,691 → 1,125 | 1.697× [1.587, 1.720] | 0,788 → 0,779 | 0.973× [0.973, 1.020] | 0,312 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,709 → 1,791 | 1.049× [0.954, 1.122] | 1,666 → 1,750 | 1.077× [0.883, 1.200] | 300 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,583 → 1,625 | 1.053× [0.974, 1.083] | 1,542 → 1,583 | 1.027× [0.871, 1.086] | 298,500 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,959 → 7,417 | 0.918× [0.828, 1.006] | 7,916 → 8,291 | 1.018× [0.957, 1.263] | 304,833 |
| GROUP BY COUNT · prima chiamata | ms | 1,613 → 1,581 | 0.980× [0.978, 1.016] | 1,640 → 1,651 | 1.022× [0.995, 1.033] | 1,343 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 → 0,004 | 0.902× [0.840, 1.319] | 0,003 → 0,003 | 1.013× [0.561, 1.205] | 1,277 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.986× [0.959, 1.172] | 0,003 → 0,003 | 1.000× [0.844, 1.103] | 1,274 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,011 → 0,012 | 1.171× [0.848, 1.222] | 0,010 → 0,010 | 1.050× [0.936, 1.233] | 1,299 |
| Ricerca puntuale · prima chiamata | µs | 43,833 → 39,916 | 0.936× [0.726, 1.044] | 68,500 → 69,500 | 1.010× [0.956, 1.153] | 9,750 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,333 → 1,375 | 1.032× [0.824, 1.100] | 1,291 → 1,250 | 0.967× [0.413, 0.968] | 4,459 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,125 → 1,125 | 1.000× [0.963, 1.039] | 1,125 → 1,125 | 1.000× [1.000, 1.077] | 4 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,500 → 4,583 | 1.009× [0.982, 1.766] | 5,083 → 4,917 | 0.967× [0.714, 1.052] | 5,583 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 70,458 → 72,958 | 1.017× [0.952, 1.035] | 100,750 → 101 | 1.043× [1.002, 1.055] | 37,542 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 9,292 → 8,833 | 0.951× [0.839, 1.176] | 10,375 → 9,917 | 0.847× [0.832, 1.325] | 29,209 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,375 → 8,042 | 0.965× [0.819, 1.005] | 8,250 → 8,583 | 1.040× [0.981, 1.109] | 26,167 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 17,084 → 14,375 | 0.913× [0.833, 0.961] | 14,292 → 14,625 | 1.009× [1.003, 1.077] | 32,292 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 2,172 → 2,172 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 8,891 → 9,141 | 1.028× [1.019, 1.030] | 8,891 → 9,141 | 1.028× [1.025, 1.030] | 6,750 |
| Picco RSS, consolidamento | MiB | — | — | 9,875 → 10,094 | 1.021× [1.021, 1.029] | — |
| Picco RSS, caricamento sql | MiB | 7,141 → 7,391 | 1.035× [1.033, 1.037] | 7,141 → 7,375 | 1.033× [1.031, 1.033] | 6,750 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 2,172 → 2,172 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 227,74 → 227,74 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,484 → 6,453 | 0.995× [0.995, 1.000] | 6,500 → 6,469 | 0.995× [0.995, 0.998] | 6,516 |
| Picco RSS | MiB | 9,781 → 10,016 | 1.026× [1.013, 1.026] | 10,750 → 10,953 | 1.020× [1.012, 1.022] | 7,391 |
| Picco RSS, riapertura | MiB | 9,781 → 10,016 | 1.024× [1.013, 1.026] | 10,750 → 10,938 | 1.020× [1.010, 1.022] | 7,297 |
| Picco RSS, transazione con rollback | MiB | 9,750 → 10 | 1.026× [1.014, 1.029] | 10,734 → 10,906 | 1.020× [1.012, 1.020] | 7,266 |
| RSS corrente | MiB | 9,781 → 10,016 | 1.026× [1.013, 1.026] | 10,750 → 10,953 | 1.020× [1.012, 1.022] | 7,391 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,421 → 2,421 | 1.000× [1.000, 1.000] | 2,437 → 2,437 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,411 → 10,411 | 1.000× [1.000, 1.000] | 23,125 → 23,125 | 1.000× [1.000, 1.000] | 1,502 |
| Potenza media attribuita | W | 0,3392 → 0,3731 | 1.097× [0.990, 1.187] | 0,4036 → 0,4077 | 1.010× [1.002, 1.031] | 0,8390 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 36 → 35 | 0.944× [0.735, 1.029] | 56 → 56 | 0.982× [0.949, 1.054] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.157,60 → 1.254,80 | 1.086× [1.048, 1.098] | 1.933 → 1.991,40 | 1.036× [1.025, 1.058] | 1.799 |
| CPU di sistema | ms | 4,693 → 4,968 | 1.036× [0.993, 1.092] | 7,530 → 7,879 | 1.046× [1.019, 1.089] | 2,845 |
| CPU totale | ms | 11,576 → 12,548 | 1.086× [1.048, 1.098] | 19,330 → 19,914 | 1.036× [1.025, 1.058] | 17,990 |
| CPU utente | ms | 6,883 → 7,580 | 1.102× [1.085, 1.121] | 11,648 → 11,999 | 1.030× [1.030, 1.040] | 15,146 |
| Occupazione CPU del processo | % | 26,21 → 29,90 | 1.140× [1.026, 1.173] | 30,97 → 31,66 | 1.022× [1.013, 1.036] | 52,80 |
| RSS corrente a fine telemetria | MiB | 9,781 → 10,016 | 1.026× [1.013, 1.026] | 10,750 → 10,953 | 1.020× [1.012, 1.022] | 7,375 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,383 → 2,383 | 1.000× [1.000, 1.000] | 5,293 → 5,293 | 1.000× [1.000, 1.000] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 53,943 → 55,927 | 1.039× [0.945, 1.119] | 86,459 → 84,500 | 0.977× [0.966, 1.011] | 10,112 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,983 → 15,886 | 1.056× [1.048, 1.060] | 24,706 → 25,537 | 1.034× [1.020, 1.038] | 28,609 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.498,29 → 1.588,63 | 1.056× [1.048, 1.060] | 2.470,56 → 2.553,67 | 1.034× [1.020, 1.038] | 2.860,91 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 282 → 298 | 1.060× [1.032, 1.060] | 344 → 358 | 1.044× [1.023, 1.047] | 134 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 9,781 → 10,016 | 1.026× [1.013, 1.026] | 10,750 → 10,953 | 1.020× [1.012, 1.022] | 7,391 |
| Intervallo wall della telemetria | ms | 44,173 → 42,606 | 0.963× [0.893, 1.058] | 61,219 → 62,639 | 1.023× [0.989, 1.035] | 33,993 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 17,995 → 17,039 | 0.942× [0.894, 1.038] | 18,582 → 17,540 | 0.943× [0.936, 0.995] | 11,417 |
| Commit | ms | 17,995 → 17,039 | 0.942× [0.894, 1.038] | 18,582 → 17,540 | 0.943× [0.936, 0.995] | 5,443 |
| Caricamento con tutte le fasi previste | ms | 47,916 → 47,899 | 0.999× [0.941, 1.044] | 75,850 → 75,586 | 0.997× [0.990, 1.030] | 41,052 |
| Righe, tutte le fasi previste | righe/s | 208.700,4 → 208.771,4 | 1.001× [0.958, 1.063] | 131.839,3 → 132.299,6 | 1.003× [0.971, 1.010] | 243.592,3 |
| Consolidamento | ms | — | — | 26,857 → 26,129 | 0.997× [0.969, 1.048] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 431.629,83 → 543.006,08 | 1.258× [1.110, 1.566] | 493.778,39 → 528.708,89 | 1.071× [1.033, 1.178] | 76.384,86 |
| Caricamento durevole | ms | 47,916 → 47,899 | 0.999× [0.941, 1.044] | 48,993 → 49,570 | 1.012× [0.986, 1.020] | 41,052 |
| Righe durevoli | righe/s | 208.700,4 → 208.771,4 | 1.001× [0.958, 1.063] | 204.110,8 → 201.733,1 | 0.988× [0.980, 1.014] | 243.592,3 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 52.105,59 → 55.123,15 | 1.050× [1.032, 1.078] | 50.933,61 → 56.205,04 | 1.138× [1.067, 1.174] | 58.536,36 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 326.115,31 → 383.406,18 | 1.176× [1.000, 1.274] | 362.555,29 → 379.737,22 | 1.034× [1.003, 1.120] | 3.149,52 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 232.115,50 → 252.627,32 | 1.051× [0.983, 1.088] | 248.966,79 → 248.434,86 | 1.004× [0.998, 1.011] | 770,61 |
| Caricamento SQL | ms | 29,920 → 30,906 | 1.033× [0.969, 1.047] | 30,411 → 32,177 | 1.035× [1.012, 1.058] | 29,649 |
| Righe caricate | righe/s | 334.220,9 → 323.560,0 | 0.968× [0.955, 1.032] | 328.827,9 → 310.778,6 | 0.966× [0.945, 0.988] | 337.274,8 |
| Apertura e DDL | ms | 20,251 → 20,345 | 0.951× [0.919, 1.052] | 19,436 → 18,767 | 0.985× [0.897, 1.061] | 8,913 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 269.092,08 → 329.684,82 | 1.222× [1.207, 1.225] | 277.777,78 → 322.580,65 | 1.100× [0.975, 1.183] | 46.838,41 |
| Riapertura | µs | 238,250 → 242,708 | 1.014× [0.887, 1.019] | 238,667 → 242,750 | 1.017× [0.892, 1.095] | 729,917 |
| Transazione con rollback | µs | 47,125 → 50,833 | 1.079× [0.899, 1.382] | 46,208 → 48,125 | 1.060× [1.000, 1.065] | 19,083 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.648,76 → 26.385,22 | 0.982× [0.979, 1.148] | 26.149,40 → 27.554,43 | 1.066× [0.966, 1.081] | 7.274,05 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 83,625 → 84,667 | 1.012× [0.907, 1.048] | 77,167 → 80,042 | 1.028× [0.931, 1.160] | 26,750 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,375 → 1,083 | 0.788× [0.727, 0.879] | 1,209 → 1,084 | 0.961× [0.766, 1.034] | 12,834 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,959 → 0,916 | 0.955× [0.869, 0.958] | 1 → 0,958 | 0.958× [0.807, 1.091] | 12,041 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 5 → 4,917 | 0.948× [0.804, 0.983] | 4,875 → 4,916 | 0.957× [0.936, 1.086] | 13,916 |
| Equi-JOIN · prima chiamata | µs | 68,291 → 73,750 | 1.081× [0.992, 1.103] | 68 → 74,916 | 1.102× [1.089, 1.113] | 39 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,750 → 14,083 | 0.831× [0.786, 1.065] | 17,708 → 13,875 | 0.781× [0.714, 0.902] | 16,625 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14,084 → 13,125 | 0.959× [0.913, 0.984] | 14,083 → 13 | 0.908× [0.789, 0.987] | 15,541 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,291 → 33,291 | 1.075× [1.010, 1.084] | 31,083 → 32,958 | 1.074× [0.877, 1.093] | 20,791 |
| SUM filtrata · prima chiamata | µs | 778,875 → 787,208 | 0.997× [0.979, 1.047] | 776,292 → 741,666 | 0.950× [0.949, 0.961] | 330,958 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,750 | 1.000× [0.822, 1.071] | 1,791 → 1,584 | 0.884× [0.867, 0.950] | 316,917 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,500 → 1,500 | 0.948× [0.944, 1.000] | 1,584 → 1,459 | 0.923× [0.921, 1.001] | 316,291 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,375 → 6,250 | 0.938× [0.741, 0.966] | 6,708 → 6,584 | 1.006× [0.868, 1.013] | 319,875 |
| GROUP BY COUNT · prima chiamata | ms | 1,674 → 1,706 | 1.019× [1.004, 1.034] | 1,653 → 1,715 | 1.042× [1.000, 1.043] | 1,381 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.971× [0.893, 1.014] | 0,003 → 0,003 | 0.986× [0.957, 1.163] | 1,294 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.956× [0.924, 0.984] | 0,003 → 0,003 | 0.970× [0.955, 1.079] | 1,289 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 → 0,008 | 1.017× [0.947, 1.400] | 0,008 → 0,008 | 1.037× [0.833, 1.046] | 1,319 |
| Ricerca puntuale · prima chiamata | µs | 44 → 46,292 | 1.036× [0.958, 1.110] | 101,667 → 101,334 | 1.006× [0.997, 1.020] | 38,250 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,709 → 2,208 | 0.797× [0.791, 0.831] | 2,542 → 2,209 | 0.855× [0.852, 1.066] | 20,958 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,333 → 2 | 0.893× [0.857, 0.980] | 2,167 → 2 | 0.960× [0.923, 1.000] | 18,916 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,958 → 6,083 | 1.020× [1.000, 1.021] | 5,958 → 6,541 | 1.085× [0.969, 1.098] | 25,375 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 171,625 → 169,458 | 0.993× [0.944, 1.022] | 275,583 → 263,166 | 0.967× [0.934, 1.057] | 166,541 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 34,125 → 32,333 | 0.947× [0.868, 1.028] | 34,750 → 33,625 | 0.968× [0.923, 1.057] | 135,208 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,917 → 31,708 | 0.993× [0.990, 1.008] | 31,583 → 32,083 | 1.010× [1.009, 1.017] | 132,250 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 54,125 → 51,042 | 1.002× [0.708, 1.026] | 54,084 → 45,709 | 0.839× [0.760, 1.030] | 145,500 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,891 → 2,891 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 10,953 → 11,375 | 1.039× [1.038, 1.039] | 10,922 → 11,516 | 1.054× [1.044, 1.056] | 7,969 |
| Picco RSS, consolidamento | MiB | — | — | 12,672 → 13,219 | 1.043× [1.037, 1.044] | — |
| Picco RSS, caricamento sql | MiB | 7,625 → 8,016 | 1.051× [1.047, 1.053] | 7,578 → 8,094 | 1.070× [1.057, 1.070] | 7,969 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,891 → 2,891 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 303,10 → 303,10 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,516 → 6,484 | 0.995× [0.993, 0.998] | 6,516 → 6,484 | 0.995× [0.990, 0.998] | 6,516 |
| Picco RSS | MiB | 12,234 → 12,484 | 1.022× [1.013, 1.022] | 14,047 → 14,406 | 1.023× [1.020, 1.027] | 8,812 |
| Picco RSS, riapertura | MiB | 12,219 → 12,484 | 1.022× [1.013, 1.023] | 14,047 → 14,391 | 1.022× [1.019, 1.026] | 8,703 |
| Picco RSS, transazione con rollback | MiB | 12,172 → 12,469 | 1.024× [1.013, 1.026] | 14,016 → 14,375 | 1.023× [1.021, 1.027] | 8,641 |
| RSS corrente | MiB | 12,234 → 12,484 | 1.022× [1.013, 1.022] | 14,047 → 14,406 | 1.023× [1.020, 1.027] | 8,812 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,882 → 3,925 | 1.011× [1.011, 1.011] | 3,934 → 3,955 | 1.005× [1.005, 1.005] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,464 → 2,492 | 1.011× [1.011, 1.011] | 4,968 → 4,995 | 1.005× [1.005, 1.005] | 0,828 |
| Potenza media attribuita | W | 0,7577 → 0,7867 | 1.038× [0.982, 1.081] | 0,7242 → 0,7452 | 1.029× [0.989, 1.047] | 1,0821 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 41 → 40 | 0.976× [0.800, 1.026] | 59 → 61 | 1.034× [0.836, 1.051] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.101,60 → 4.197,80 | 1.023× [0.977, 1.036] | 5.477,60 → 5.649,20 | 1.025× [1.019, 1.031] | 4.769,50 |
| CPU di sistema | ms | 7,558 → 8,016 | 1.036× [1.035, 1.065] | 12,994 → 13,405 | 1.032× [0.989, 1.033] | 6,361 |
| CPU totale | ms | 41,016 → 41,978 | 1.023× [0.977, 1.036] | 54,776 → 56,492 | 1.025× [1.019, 1.031] | 47,695 |
| CPU utente | ms | 33,247 → 33,927 | 1.020× [0.965, 1.029] | 41,886 → 43,172 | 1.031× [1.014, 1.037] | 41,345 |
| Occupazione CPU del processo | % | 56,87 → 57,95 | 1.039× [0.992, 1.042] | 55,11 → 57,10 | 1.037× [0.985, 1.056] | 76,30 |
| RSS corrente a fine telemetria | MiB | 12,234 → 12,484 | 1.022× [1.013, 1.022] | 14,047 → 14,406 | 1.023× [1.020, 1.027] | 8,797 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,641 → 5,703 | 1.011× [1.011, 1.011] | 11,371 → 11,434 | 1.005× [1.005, 1.005] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 76,667 → 78,732 | 1.027× [0.968, 1.078] | 114,394 → 115,642 | 1.011× [0.972, 1.035] | 30,307 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 55,945 → 57,068 | 1.022× [1.015, 1.026] | 72,359 → 74,020 | 1.023× [1.017, 1.024] | 67,464 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.594,53 → 5.706,83 | 1.022× [1.015, 1.026] | 7.235,90 → 7.402,01 | 1.023× [1.017, 1.024] | 6.746,44 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 439 → 456 | 1.041× [1.025, 1.041] | 555 → 579 | 1.039× [1.034, 1.045] | 225 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 12,234 → 12,484 | 1.022× [1.013, 1.022] | 14,047 → 14,406 | 1.023× [1.020, 1.027] | 8,812 |
| Intervallo wall della telemetria | ms | 73,573 → 72,437 | 0.985× [0.938, 1.044] | 99,403 → 98,871 | 0.995× [0.971, 1.034] | 62,511 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 73,783 → 67,623 | 0.917× [0.914, 0.925] | 74,317 → 74,077 | 1.006× [0.989, 1.054] | 31,026 |
| Commit | ms | 73,783 → 67,623 | 0.917× [0.914, 0.925] | 74,317 → 74,077 | 1.006× [0.989, 1.054] | 9,813 |
| Caricamento con tutte le fasi previste | ms | 363,206 → 358,699 | 0.988× [0.967, 0.997] | 516,299 → 523,690 | 1.011× [1.009, 1.032] | 349,697 |
| Righe, tutte le fasi previste | righe/s | 275.325,7 → 278.785,7 | 1.012× [1.003, 1.034] | 193.686,4 → 190.952,8 | 0.990× [0.969, 0.991] | 285.961,5 |
| Consolidamento | ms | — | — | 153,145 → 154,178 | 1.013× [1.002, 1.017] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 351.914,41 → 558.160,30 | 1.586× [1.309, 1.677] | 504.184,73 → 517.170,05 | 1.139× [0.957, 1.409] | 517,69 |
| Caricamento durevole | ms | 363,206 → 358,699 | 0.988× [0.967, 0.997] | 362,440 → 370,298 | 1.013× [1.008, 1.041] | 349,697 |
| Righe durevoli | righe/s | 275.325,7 → 278.785,7 | 1.012× [1.003, 1.034] | 275.907,4 → 270.052,8 | 0.987× [0.961, 0.992] | 285.961,5 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 53.405,68 → 52.564,08 | 0.984× [0.938, 1.024] | 54.920,91 → 56.444,88 | 1.028× [0.997, 1.049] | 52.128,95 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 184.911,24 → 277.131,14 | 1.499× [0.794, 1.659] | 191.997,54 → 195.121,95 | 1.016× [0.800, 1.088] | 191,41 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 202.708,18 → 232.558,14 | 1.147× [0.919, 1.382] | 225.133,95 → 234.863,07 | 1.043× [0.946, 1.107] | 51,33 |
| Caricamento SQL | ms | 289,395 → 291,075 | 1.006× [0.980, 1.016] | 288,802 → 291,555 | 1.012× [1.002, 1.049] | 319,776 |
| Righe caricate | righe/s | 345.548,0 → 343.553,9 | 0.994× [0.984, 1.020] | 346.258,0 → 342.988,4 | 0.988× [0.953, 0.998] | 312.718,5 |
| Apertura e DDL | ms | 22,287 → 21,744 | 1.000× [0.901, 1.066] | 20,158 → 23,530 | 1.207× [1.167, 1.237] | 10,242 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 266.666,67 → 328.752,71 | 1.238× [0.977, 1.250] | 267.852,36 → 322.559,83 | 1.167× [1.158, 1.317] | 47.336,83 |
| Riapertura | µs | 286,833 → 239,083 | 0.834× [0.794, 1.037] | 285 → 281,125 | 0.995× [0.929, 1.017] | 802,625 |
| Transazione con rollback | µs | 58,541 → 47,792 | 0.816× [0.811, 1.061] | 57,417 → 59,083 | 1.029× [0.897, 1.118] | 23,709 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 25.173,06 → 28.728,70 | 1.141× [1.122, 1.266] | 26.333,11 → 27.149,42 | 1.088× [0.983, 1.130] | 7.290,42 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,117 → 0,084 | 0.695× [0.690, 0.717] | 0,114 → 0,109 | 0.951× [0.881, 0.975] | 2,466 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.782× [0.772, 0.805] | 0,001 → 0,001 | 0.936× [0.923, 0.964] | 1,915 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000959 | 0.959× [0.917, 1.092] | 0,000875 → 0,000958 | 1.000× [0.904, 1.200] | 1,908 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 → 0,005 | 0.803× [0.748, 1.000] | 0,006 → 0,005 | 0.974× [0.810, 1.000] | 2,004 |
| Equi-JOIN · prima chiamata | µs | 71,542 → 61,541 | 0.850× [0.848, 1.042] | 68,958 → 75,208 | 1.079× [1.025, 1.128] | 39,542 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,750 → 14,375 | 0.883× [0.823, 0.889] | 15,375 → 14,333 | 0.952× [0.833, 1.125] | 18,458 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,291 → 13,292 | 0.994× [0.976, 1.016] | 13,583 → 13,333 | 0.963× [0.944, 1.031] | 15,708 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,042 → 35,375 | 1.126× [1.114, 1.244] | 28,916 → 30,250 | 1.092× [1.037, 1.105] | 23,625 |
| SUM filtrata · prima chiamata | ms | 8,346 → 7,640 | 0.917× [0.913, 0.927] | 7,873 → 7,838 | 0.982× [0.973, 1.005] | 5,222 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.978× [0.570, 1.000] | 0,002 → 0,002 | 1.103× [0.915, 1.111] | 5,230 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 0.926× [0.810, 1.054] | 0,002 → 0,002 | 1.000× [1.000, 1.080] | 5,204 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,018 → 0,011 | 0.609× [0.577, 1.294] | 0,018 → 0,017 | 0.988× [0.850, 1.302] | 5,249 |
| GROUP BY COUNT · prima chiamata | ms | 8,582 → 7,878 | 0.914× [0.912, 0.972] | 7,637 → 7,719 | 1.035× [0.995, 1.039] | 20,212 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.985× [0.931, 1.089] | 0,003 → 0,003 | 0.957× [0.895, 1.015] | 19,559 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.000× [0.984, 1.062] | 0,003 → 0,003 | 0.939× [0.924, 1.015] | 19,259 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,011 → 0,009 | 0.827× [0.777, 0.844] | 0,010 → 0,010 | 0.966× [0.841, 1.145] | 19,739 |
| Ricerca puntuale · prima chiamata | µs | 47,917 → 41,416 | 0.864× [0.842, 1.111] | 113,583 → 115,666 | 1.039× [0.963, 1.062] | 50,709 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,666 → 2,250 | 0.844× [0.831, 0.964] | 2,750 → 2,208 | 0.803× [0.509, 0.823] | 19,750 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,125 → 2 | 0.941× [0.889, 0.980] | 2,208 → 2 | 0.906× [0.875, 0.960] | 18,541 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6 → 6 | 1.014× [0.917, 1.153] | 6 → 6,417 | 1.069× [1.058, 1.085] | 23,416 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 182,584 → 158,666 | 0.942× [0.822, 0.957] | 258,042 → 263,375 | 1.027× [0.968, 1.041] | 169,250 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 34,917 → 33 | 0.934× [0.884, 0.967] | 34,375 → 33,500 | 0.975× [0.967, 0.982] | 135,750 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,667 → 32,208 | 1.015× [1.013, 1.024] | 31,917 → 31,875 | 0.986× [0.970, 1.014] | 130,584 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 54,208 → 40,084 | 0.727× [0.501, 0.739] | 55,417 → 50,958 | 0.871× [0.670, 1.017] | 143,500 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 26,031 → 26,031 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 13,359 → 13,812 | 1.034× [1.026, 1.037] | 13,391 → 13,812 | 1.032× [1.029, 1.039] | 9,375 |
| Picco RSS, consolidamento | MiB | — | — | 14,219 → 14,641 | 1.030× [1.029, 1.032] | — |
| Picco RSS, caricamento sql | MiB | 7,625 → 8,047 | 1.057× [1.041, 1.060] | 7,625 → 8,047 | 1.057× [1.049, 1.064] | 9,375 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 26,031 → 26,031 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 272,96 → 272,96 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,516 → 6,484 | 0.998× [0.995, 0.998] | 6,500 → 6,484 | 0.998× [0.995, 0.998] | 6,547 |
| Picco RSS | MiB | 14,656 → 14,875 | 1.015× [1.003, 1.018] | 15,531 → 15,875 | 1.019× [1.016, 1.024] | 11,719 |
| Picco RSS, riapertura | MiB | 14,656 → 14,859 | 1.014× [1.003, 1.018] | 15,531 → 15,875 | 1.018× [1.015, 1.024] | 11,719 |
| Picco RSS, transazione con rollback | MiB | 14,625 → 14,844 | 1.015× [1.003, 1.020] | 15,484 → 15,859 | 1.020× [1.017, 1.024] | 11,672 |
| RSS corrente | MiB | 14,656 → 14,875 | 1.015× [1.003, 1.018] | 15,531 → 15,875 | 1.019× [1.016, 1.024] | 11,719 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,119 → 5,123 | 1.001× [1.001, 1.001] | 5,143 → 5,145 | 1.000× [1.000, 1.000] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,893 → 2,896 | 1.001× [1.001, 1.001] | 5,849 → 5,851 | 1.000× [1.000, 1.000] | 0,885 |
| Potenza media attribuita | W | 1,2552 → 1,2769 | 1.019× [1.017, 1.020] | 1,1990 → 1,1751 | 0.986× [0.966, 0.989] | 1,2894 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 55 → 58 | 1.036× [0.983, 1.151] | 140 → 140 | 0.993× [0.909, 1.014] | 32 |
| CPU totale per riga logica del carico | ns/riga | 3.679,29 → 3.605,69 | 0.981× [0.962, 0.990] | 4.994,68 → 5.037,33 | 1.009× [1.003, 1.032] | 5.082,30 |
| CPU di sistema | ms | 57,578 → 48,264 | 0.846× [0.786, 0.877] | 110,473 → 112,910 | 1.022× [0.978, 1.037] | 79,170 |
| CPU totale | ms | 367,929 → 360,569 | 0.981× [0.962, 0.990] | 499,468 → 503,733 | 1.009× [1.003, 1.032] | 508,230 |
| CPU utente | ms | 310,594 → 312,305 | 1.006× [0.995, 1.011] | 388,965 → 392,231 | 1.010× [1.005, 1.031] | 427,906 |
| Occupazione CPU del processo | % | 90,51 → 90,28 | 0.996× [0.990, 1.003] | 89,86 → 89,19 | 0.992× [0.987, 0.994] | 96,42 |
| RSS corrente a fine telemetria | MiB | 14,656 → 14,875 | 1.015× [1.003, 1.018] | 15,531 → 15,875 | 1.019× [1.016, 1.024] | 11,703 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,223 → 66,285 | 1.001× [1.001, 1.001] | 133,867 → 133,930 | 1.000× [1.000, 1.000] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 163,034 → 165,746 | 1.017× [1.014, 1.030] | 240,866 → 235,632 | 0.984× [0.963, 0.985] | 38,475 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 510,564 → 510,586 | 1.001× [0.991, 1.006] | 666,387 → 667,892 | 1.003× [1.002, 1.005] | 678,480 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.105,64 → 5.105,86 | 1.001× [0.991, 1.006] | 6.663,87 → 6.678,92 | 1.003× [1.002, 1.005] | 6.784,80 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 594 → 609 | 1.025× [1.007, 1.030] | 650 → 673 | 1.031× [1.026, 1.039] | 411 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,656 → 14,875 | 1.015× [1.003, 1.018] | 15,531 → 15,875 | 1.019× [1.016, 1.024] | 11,719 |
| Intervallo wall della telemetria | ms | 406,189 → 399,920 | 0.985× [0.972, 0.987] | 555,776 → 568,386 | 1.016× [1.016, 1.038] | 526,211 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 589,246 → 594,551 | 1.006× [0.986, 1.009] | 584,143 → 596,105 | 1.057× [1.011, 1.151] | 113,055 |
| Commit | ms | 589,246 → 594,551 | 1.006× [0.986, 1.009] | 584,143 → 596,105 | 1.057× [1.011, 1.151] | 9,858 |
| Caricamento con tutte le fasi previste | s | 3,458 → 3,465 | 0.997× [0.996, 1.004] | 4,814 → 4,846 | 1.011× [1.007, 1.012] | 3,309 |
| Righe, tutte le fasi previste | righe/s | 289.184,3 → 288.636,7 | 1.003× [0.996, 1.004] | 207.721,0 → 206.354,1 | 0.989× [0.988, 0.993] | 302.181,1 |
| Consolidamento | s | — | — | 1,403 → 1,379 | 0.982× [0.976, 1.006] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 506.380,39 → 519.480,52 | 1.031× [1.026, 1.448] | 535.733,42 → 543.065,06 | 1.028× [1.000, 1.100] | 42,36 |
| Caricamento durevole | s | 3,458 → 3,465 | 0.997× [0.996, 1.004] | 3,443 → 3,467 | 1.023× [1.007, 1.027] | 3,309 |
| Righe durevoli | righe/s | 289.184,3 → 288.636,7 | 1.003× [0.996, 1.004] | 290.403,5 → 288.419,4 | 0.978× [0.973, 0.993] | 302.181,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 48.740,07 → 54.323,03 | 1.125× [1.077, 1.340] | 49.019,13 → 55.274,27 | 1.128× [0.996, 1.182] | 54.323,03 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 133.926,18 → 135.751,52 | 1.175× [0.845, 1.263] | 117.528,15 → 112.465,70 | 1.006× [0.957, 1.039] | 17,27 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 105.260,94 → 123.710,32 | 1.043× [0.918, 1.400] | 127.122,95 → 119.283,35 | 1.004× [0.743, 1.069] | 4,77 |
| Caricamento SQL | s | 2,869 → 2,877 | 0.998× [0.995, 1.003] | 2,854 → 2,871 | 1.006× [1.002, 1.016] | 3,196 |
| Righe caricate | righe/s | 348.583,1 → 347.591,7 | 1.002× [0.997, 1.005] | 350.400,1 → 348.345,2 | 0.994× [0.984, 0.998] | 312.869,6 |
| Apertura e DDL | ms | 22,148 → 23,536 | 1.063× [1.002, 1.064] | 25,449 → 27,460 | 1.079× [0.977, 1.414] | 11,306 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 218.579,23 → 326.051,52 | 1.542× [1.326, 1.698] | 198.688,65 → 322.580,65 | 1.650× [0.987, 1.836] | 46.911,36 |
| Riapertura | µs | 366,750 → 362,708 | 0.899× [0.894, 0.989] | 379,500 → 383,167 | 0.969× [0.858, 1.045] | 978,666 |
| Transazione con rollback | µs | 68,500 → 71,125 | 0.964× [0.953, 1.088] | 65,709 → 73,542 | 1.137× [0.761, 1.179] | 23 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.200,78 → 26.177,87 | 1.093× [0.938, 1.132] | 27.081,92 → 25.934,96 | 0.988× [0.952, 0.995] | 7.247,25 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,120 → 0,120 | 0.985× [0.978, 1.011] | 0,117 → 0,117 | 1.001× [0.696, 1.138] | 24,416 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.037× [0.818, 1.161] | 0,001 → 0,001 | 0.889× [0.866, 1.000] | 23,596 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000917 | 0.917× [0.875, 1.143] | 0,000875 → 0,000875 | 0.954× [0.952, 1.000] | 23,488 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 → 0,005 | 0.940× [0.865, 0.985] | 0,005 → 0,005 | 0.913× [0.886, 1.008] | 23,734 |
| Equi-JOIN · prima chiamata | µs | 81,500 → 79,875 | 0.980× [0.859, 1.025] | 83,833 → 85,750 | 0.967× [0.837, 1.023] | 38,625 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 18,667 → 14,250 | 0.759× [0.735, 0.834] | 18 → 15,167 | 0.804× [0.786, 0.845] | 17,875 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,333 → 13,208 | 0.981× [0.855, 1.029] | 14,084 → 13,333 | 0.932× [0.858, 1.006] | 15,583 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 35 → 34,834 | 0.995× [0.866, 1.197] | 30,417 → 32,125 | 1.056× [0.869, 1.240] | 22,459 |
| SUM filtrata · prima chiamata | ms | 83,744 → 83,793 | 1.004× [0.934, 1.076] | 76,539 → 75,463 | 0.983× [0.887, 1.062] | 59,863 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.914× [0.800, 1.146] | 0,002 → 0,002 | 1.113× [1.000, 1.237] | 57,292 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,001 | 0.895× [0.886, 1.000] | 0,002 → 0,002 | 1.000× [0.999, 1.125] | 57,150 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,030 → 0,030 | 0.855× [0.769, 1.182] | 0,035 → 0,036 | 0.957× [0.935, 1.046] | 60,142 |
| GROUP BY COUNT · prima chiamata | ms | 89,957 → 91,366 | 1.009× [0.939, 1.018] | 79,243 → 80,218 | 1.019× [0.935, 1.023] | 209,526 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.895× [0.350, 0.957] | 0,003 → 0,003 | 1.000× [0.985, 1.122] | 209,641 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.984× [0.898, 0.985] | 0,003 → 0,003 | 0.969× [0.940, 1.015] | 209,125 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,027 → 0,029 | 1.138× [0.948, 1.248] | 0,028 → 0,030 | 0.921× [0.718, 1.492] | 210,119 |
| Ricerca puntuale · prima chiamata | µs | 79,292 → 80,500 | 1.015× [0.781, 1.052] | 156,291 → 149 | 0.953× [0.848, 0.954] | 86,583 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,666 → 2,209 | 0.862× [0.828, 0.884] | 4,417 → 2,209 | 0.509× [0.410, 1.019] | 20,500 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,209 → 2,042 | 0.942× [0.889, 0.943] | 2,334 → 2,042 | 0.875× [0.800, 1.042] | 18,500 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 8,458 → 6,084 | 0.700× [0.494, 0.849] | 6,791 → 6,459 | 0.951× [0.526, 0.987] | 24,500 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 206,333 → 181,583 | 0.864× [0.763, 0.956] | 364,417 → 363,750 | 0.994× [0.886, 1.089] | 171,084 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,083 → 32,625 | 0.965× [0.824, 0.986] | 32,208 → 35,250 | 1.080× [1.039, 1.094] | 137,042 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,584 → 31,750 | 1.003× [0.989, 1.009] | 31,542 → 31,958 | 1.009× [1.003, 1.044] | 133,542 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 54,875 → 54,834 | 0.972× [0.721, 1.110] | 51,834 → 50,083 | 0.935× [0.926, 1.046] | 143,916 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 272,109 → 272,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 13,438 → 13,875 | 1.034× [1.029, 1.036] | 13,531 → 13,875 | 1.025× [1.020, 1.033] | 9,469 |
| Picco RSS, consolidamento | MiB | — | — | 13,891 → 14,250 | 1.026× [1.025, 1.028] | — |
| Picco RSS, caricamento sql | MiB | 7,609 → 8,031 | 1.060× [1.049, 1.060] | 7,672 → 8,031 | 1.047× [1.038, 1.062] | 9,469 |
| File principale | MiB | 129,797 → 129,797 | 1.000× [1.000, 1.000] | 259,734 → 259,734 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 136,10 → 136,10 | 1.000× [1.000, 1.000] | 272,35 → 272,35 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,484 | 0.993× [0.993, 0.995] | 6,516 → 6,500 | 0.998× [0.993, 0.998] | 6,516 |
| Picco RSS | MiB | 14,750 → 14,984 | 1.013× [1.011, 1.016] | 15,375 → 15,547 | 1.012× [1.011, 1.015] | 11,891 |
| Picco RSS, riapertura | MiB | 14,750 → 14,969 | 1.012× [1.010, 1.015] | 15,375 → 15,531 | 1.014× [1.010, 1.015] | 11,891 |
| Picco RSS, transazione con rollback | MiB | 14,719 → 14,969 | 1.014× [1.011, 1.017] | 15,344 → 15,531 | 1.014× [1.012, 1.016] | 11,875 |
| RSS corrente | MiB | 14,750 → 14,984 | 1.013× [1.011, 1.016] | 15,375 → 15,547 | 1.012× [1.011, 1.015] | 11,734 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,186 → 5,186 | 1.000× [1.000, 1.002] | 5,184 → 5,184 | 1.000× [1.000, 1.010] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,941 | 1.000× [1.000, 1.002] | 5,883 → 5,883 | 1.000× [1.000, 1.010] | 0,881 |
| Potenza media attribuita | W | 1,3560 → 1,3569 | 1.004× [0.998, 1.007] | 1,2906 → 1,2916 | 1.001× [0.986, 1.001] | 1,3087 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 106 → 94 | 0.877× [0.832, 0.933] | 673 → 695 | 0.990× [0.454, 1.034] | 77 |
| CPU totale per riga logica del carico | ns/riga | 3.631,50 → 3.624,98 | 1.001× [0.996, 1.004] | 4.908,02 → 4.946,80 | 1.008× [0.999, 1.008] | 5.075,18 |
| CPU di sistema | s | 0,537 → 0,534 | 0.992× [0.951, 0.995] | 1,045 → 1,064 | 1.007× [0.985, 1.019] | 0,742 |
| CPU totale | s | 3,631 → 3,625 | 1.001× [0.996, 1.004] | 4,908 → 4,947 | 1.008× [0.999, 1.008] | 5,075 |
| CPU utente | s | 3,095 → 3,112 | 1.004× [1.003, 1.005] | 3,863 → 3,881 | 1.005× [1.003, 1.008] | 4,348 |
| Occupazione CPU del processo | % | 98,29 → 98,51 | 1.002× [1.000, 1.003] | 97,65 → 97,72 | 1.001× [0.984, 1.001] | 99,42 |
| RSS corrente a fine telemetria | MiB | 14,750 → 14,984 | 1.013× [1.011, 1.016] | 15,375 → 15,547 | 1.012× [1.011, 1.015] | 11,719 |
| Byte letti attribuiti dal sistema | KiB | 8 → 0 | — | 36 → 16 | 0.022× [0.000, 4.000] | 0 |
| Velocità di lettura attribuita | KiB/s | 2,161 → 0 | — | 7,167 → 3,176 | 0.021× [0.000, 3.971] | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,657 → 0,657 | 1.000× [1.000, 1.002] | 1,315 → 1,315 | 1.000× [1.000, 1.010] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 182,629 → 182,875 | 1.001× [0.996, 1.008] | 268,079 → 266,188 | 0.993× [0.993, 0.995] | 39,514 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 4,998 → 5,007 | 1.002× [1.000, 1.003] | 6,505 → 6,553 | 1.008× [1.000, 1.008] | 6,690 |
| Energia attribuita per riga logica del carico | nJ/riga | 4.997,94 → 5.006,90 | 1.002× [1.000, 1.003] | 6.504,87 → 6.552,75 | 1.008× [1.000, 1.008] | 6.690,07 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 600 → 616 | 1.022× [1.018, 1.027] | 640 → 652 | 1.020× [1.019, 1.025] | 422 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,750 → 14,984 | 1.013× [1.011, 1.016] | 15,375 → 15,547 | 1.012× [1.011, 1.015] | 11,891 |
| Intervallo wall della telemetria | s | 3,686 → 3,681 | 0.999× [0.993, 1.004] | 5,023 → 5,059 | 1.007× [1.007, 1.015] | 5,105 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 81,94 → 82,89 | 1.012× [0.964, 1.046] | 82,72 → 84,32 | 1.016× [1.012, 1.037] | 93,08 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 524,69 → 581,19 | 1.114× [1.075, 1.149] | 560,39 → 589,91 | 1.054× [1.019, 1.093] | 47.692,86 |
| DELETE batch · frequenza di servizio | op/s | 70,81 → 72,54 | 1.024× [0.986, 1.049] | 71,81 → 73,91 | 1.017× [1.016, 1.044] | 92,88 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 81,44 → 70,49 | 0.866× [0.844, 0.866] | 84,46 → 69,63 | 0.824× [0.819, 0.882] | 91,34 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 712,08 → 2.891,60 | 4.061× [3.821, 4.421] | 714,30 → 2.988,00 | 4.183× [4.002, 4.301] | 16.902,71 |
| INSERT batch · frequenza di servizio | op/s | 73,08 → 68,81 | 0.942× [0.917, 0.945] | 75,53 → 68,06 | 0.896× [0.895, 0.965] | 90,83 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 83,19 → 75,23 | 0.904× [0.871, 0.930] | 81,42 → 74,19 | 0.905× [0.889, 0.918] | 88,90 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 542,92 → 891,75 | 1.567× [1.552, 1.701] | 546,50 → 846,13 | 1.548× [1.476, 1.613] | 29.108,56 |
| UPDATE batch · frequenza di servizio | op/s | 72,67 → 69,38 | 0.955× [0.934, 0.985] | 70,86 → 68,32 | 0.956× [0.936, 0.975] | 88,62 |
| Consolidamento | ms | 0 → 0 | — | 12,982 → 13,119 | 0.997× [0.921, 1.011] | 0 |
| Commit in preparazione | ms | 12,185 → 12,495 | 0.957× [0.906, 1.163] | 12,243 → 12,657 | 1.024× [1.019, 1.034] | 7,687 |
| Caricamento in preparazione | ms | 1,086 → 1,617 | 1.446× [1.273, 1.846] | 0,920 → 1,611 | 1.691× [1.620, 1.752] | 0,519 |
| Preparazione | ms | 33,702 → 36,543 | 1.100× [0.873, 1.119] | 48,203 → 49,373 | 1.024× [1.021, 1.039] | 18,456 |
| Apertura e schema in preparazione | ms | 20,505 → 21,632 | 1.055× [0.836, 1.170] | 21,221 → 21,891 | 1.006× [1.002, 1.091] | 9,576 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 90,55 → 85,01 | 0.951× [0.939, 0.992] | 86,60 → 87,77 | 1.014× [0.997, 1.020] | 91,83 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 602,01 → 23.660,69 | 38.358× [37.451, 39.303] | 632,70 → 17.130,88 | 27.076× [26.492, 28.049] | 83.661,57 |
| DELETE singolo · frequenza di servizio | op/s | 79,18 → 84,71 | 1.095× [1.070, 1.135] | 76,82 → 87,31 | 1.138× [1.135, 1.152] | 91,71 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 89,97 → 88,66 | 1.024× [0.985, 1.032] | 86,10 → 92,19 | 1.067× [1.032, 1.078] | 91,55 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 647,68 → 16.435,31 | 23.411× [22.665, 26.257] | 740,09 → 16.366,82 | 22.113× [21.605, 23.476] | 69.617,42 |
| INSERT singolo · frequenza di servizio | op/s | 79,13 → 88,18 | 1.161× [1.104, 1.166] | 77,12 → 91,68 | 1.186× [1.145, 1.202] | 91,41 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 87,93 → 88,99 | 1.012× [1.000, 1.051] | 90,04 → 88,43 | 0.990× [0.982, 0.999] | 88,15 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 651,25 → 13.069,33 | 19.326× [18.194, 20.068] | 688,33 → 12.662,02 | 19.101× [18.354, 19.139] | 54.306,09 |
| UPDATE singolo · frequenza di servizio | op/s | 78,41 → 88,39 | 1.131× [1.127, 1.190] | 79,25 → 87,81 | 1.113× [1.108, 1.119] | 87,97 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 13,829 → 13,770 | 0.996× [0.945, 1.064] | 13,792 → 13,745 | 0.999× [0.961, 1.000] | 10,901 |
| DELETE batch · P95 | ms | 16,563 → 15,776 | 0.952× [0.835, 0.985] | 16,549 → 14,955 | 0.910× [0.899, 0.947] | 11,948 |
| DELETE batch · P99 | ms | 17,465 → 16,643 | 0.946× [0.742, 1.003] | 17,592 → 16,692 | 0.940× [0.937, 0.955] | 14,899 |
| DELETE batch · minimo dei campioni | ms | 11,545 → 11,743 | 0.999× [0.990, 1.030] | 10,756 → 9,888 | 0.920× [0.919, 1.005] | 9,836 |
| DELETE batch · massimo dei campioni | ms | 20,602 → 16,741 | 0.813× [0.743, 0.943] | 19,854 → 18,773 | 0.946× [0.800, 1.302] | 14,925 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 12,205 → 12,266 | 1.005× [0.981, 1.055] | 12,139 → 11,744 | 0.974× [0.967, 0.982] | 10,878 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,653 → 13,528 | 0.991× [0.785, 1.035] | 13,667 → 13,480 | 0.986× [0.948, 1.003] | 11,926 |
| DELETE batch, commit e checkpoint · P99 | ms | 14,488 → 13,726 | 0.942× [0.703, 1.001] | 14,826 → 13,822 | 0.909× [0.863, 0.947] | 14,875 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 9,207 → 10,009 | 1.008× [0.971, 1.127] | 9,084 → 8,459 | 0.932× [0.915, 0.958] | 9,814 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 17,846 → 13,751 | 0.771× [0.704, 0.937] | 18,487 → 17,322 | 0.937× [0.712, 1.368] | 14,903 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | ms | 1,584 → 1,481 | 0.938× [0.891, 0.954] | 1,535 → 1,548 | 1.004× [0.997, 1.014] | 0,021 |
| DELETE batch, esecuzione · P95 | ms | 2,957 → 2,920 | 1.004× [0.986, 1.028] | 2,882 → 2,928 | 1.016× [0.997, 1.022] | 0,025 |
| DELETE batch, esecuzione · P99 | ms | 3,031 → 2,965 | 0.988× [0.978, 1.007] | 2,925 → 3,006 | 1.008× [0.997, 1.027] | 0,029 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 1,006 → 1,038 | 1.024× [0.983, 1.039] | 1,015 → 1,014 | 1.030× [0.966, 1.030] | 0,011 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 3,034 → 2,999 | 0.989× [0.985, 1.008] | 3,007 → 3,056 | 1.005× [0.966, 1.016] | 0,032 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 13,864 → 14,092 | 1.074× [1.016, 1.077] | 12,991 → 14,893 | 1.146× [1.071, 1.148] | 10,958 |
| INSERT batch · P95 | ms | 15,879 → 16,914 | 1.065× [1.065, 1.103] | 14,945 → 16,815 | 1.073× [1.068, 1.130] | 12,883 |
| INSERT batch · P99 | ms | 16,477 → 17,881 | 1.062× [1.000, 1.085] | 15,885 → 17,786 | 1.118× [1.117, 1.124] | 15,938 |
| INSERT batch · minimo dei campioni | ms | 10,795 → 11,096 | 1.026× [1.020, 1.106] | 10,851 → 11,840 | 1.080× [0.922, 1.217] | 9,905 |
| INSERT batch · massimo dei campioni | ms | 19,625 → 21,902 | 1.084× [0.860, 1.242] | 15,932 → 17,792 | 1.117× [1.116, 1.255] | 17,093 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 12,267 → 13,816 | 1.162× [1.126, 1.169] | 11,795 → 14,578 | 1.234× [1.160, 1.238] | 10,895 |
| INSERT batch, commit e checkpoint · P95 | ms | 13,695 → 16,414 | 1.200× [1.199, 1.201] | 13,567 → 16,260 | 1.205× [1.145, 1.227] | 12,801 |
| INSERT batch, commit e checkpoint · P99 | ms | 15,395 → 17,322 | 1.110× [1.079, 1.125] | 13,810 → 17,231 | 1.245× [1.195, 1.269] | 15,854 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 9,626 → 10,833 | 1.140× [1.103, 1.217] | 9,474 → 11,544 | 1.206× [1.026, 1.329] | 9,835 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 18,346 → 21,664 | 1.172× [0.889, 1.302] | 13,829 → 17,250 | 1.246× [1.194, 1.438] | 17,054 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | ms | 1,253 → 0,292 | 0.235× [0.233, 0.236] | 1,248 → 0,287 | 0.230× [0.221, 0.236] | 0,058 |
| INSERT batch, esecuzione · P95 | ms | 2,272 → 0,556 | 0.247× [0.244, 0.254] | 2,262 → 0,552 | 0.244× [0.238, 0.252] | 0,071 |
| INSERT batch, esecuzione · P99 | ms | 2,328 → 0,592 | 0.245× [0.244, 0.257] | 2,324 → 0,567 | 0.250× [0.239, 0.251] | 0,089 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 758,709 → 206 | 0.276× [0.267, 0.280] | 752,166 → 203,500 | 0.273× [0.260, 0.285] | 29,333 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 2,421 → 0,601 | 0.244× [0.237, 0.254] | 2,331 → 0,587 | 0.252× [0.231, 0.260] | 0,089 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 13,661 → 14,439 | 1.057× [1.003, 1.115] | 13,737 → 14,582 | 1.061× [1.060, 1.066] | 10,984 |
| UPDATE batch · P95 | ms | 16,387 → 16,449 | 1.005× [1.004, 1.053] | 16,424 → 16,470 | 1.005× [1.001, 1.051] | 12,092 |
| UPDATE batch · P99 | ms | 17,380 → 17,308 | 1.025× [0.995, 1.055] | 17,347 → 17,374 | 0.997× [0.864, 1.006] | 14,998 |
| UPDATE batch · minimo dei campioni | ms | 10,712 → 10,896 | 1.027× [1.017, 1.100] | 10,648 → 11,711 | 1.179× [1.081, 1.208] | 9,912 |
| UPDATE batch · massimo dei campioni | ms | 18,135 → 20,745 | 1.057× [1.001, 1.223] | 20,514 → 18,297 | 0.892× [0.840, 1.138] | 19,894 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,063 → 12,972 | 1.097× [1.075, 1.136] | 12,214 → 13,644 | 1.121× [1.113, 1.130] | 10,941 |
| UPDATE batch, commit e checkpoint · P95 | ms | 13,650 → 14,917 | 1.093× [1.045, 1.144] | 13,697 → 14,916 | 1.090× [1.089, 1.111] | 12,057 |
| UPDATE batch, commit e checkpoint · P99 | ms | 14,614 → 16,178 | 1.135× [1.107, 1.160] | 14,770 → 15,824 | 1.068× [0.898, 1.106] | 14,952 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 8,964 → 10,283 | 1.147× [1.115, 1.228] | 8,658 → 11,026 | 1.338× [1.144, 1.370] | 9,860 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 15,082 → 19,846 | 1.157× [1.031, 1.366] | 17,861 → 16,724 | 0.936× [0.829, 1.298] | 19,836 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,539 → 0,899 | 0.588× [0.582, 0.872] | 1,547 → 1,521 | 0.913× [0.748, 0.983] | 0,032 |
| UPDATE batch, esecuzione · P95 | ms | 2,826 → 1,552 | 0.547× [0.526, 0.552] | 2,835 → 1,559 | 0.551× [0.544, 0.553] | 0,050 |
| UPDATE batch, esecuzione · P99 | ms | 2,846 → 1,566 | 0.550× [0.550, 0.577] | 2,895 → 1,582 | 0.546× [0.539, 0.566] | 0,063 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 988,875 → 607,875 | 0.605× [0.603, 0.615] | 980,417 → 605,083 | 0.615× [0.607, 0.621] | 16,458 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,944 → 1,585 | 0.550× [0.538, 0.969] | 2,967 → 1,592 | 0.541× [0.496, 0.591] | 0,079 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 12,836 → 11,874 | 0.866× [0.861, 0.925] | 12,911 → 11,738 | 0.905× [0.861, 0.914] | 10,935 |
| DELETE singolo · P95 | ms | 13,983 → 12,879 | 0.869× [0.855, 0.921] | 14,842 → 12,804 | 0.860× [0.859, 0.910] | 11,985 |
| DELETE singolo · P99 | ms | 14,840 → 13,010 | 0.877× [0.871, 0.933] | 15,821 → 13,712 | 0.865× [0.809, 0.872] | 16,255 |
| DELETE singolo · minimo dei campioni | ms | 8,980 → 9,995 | 1.091× [1.008, 1.154] | 9,888 → 9,876 | 0.999× [0.910, 1.003] | 9,895 |
| DELETE singolo · massimo dei campioni | ms | 15,113 → 16,924 | 1.120× [0.718, 1.252] | 19,971 → 13,818 | 0.813× [0.691, 0.987] | 19,084 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 11,200 → 11,828 | 1.034× [1.005, 1.056] | 11,557 → 11,619 | 1.010× [0.960, 1.019] | 10,920 |
| DELETE singolo, commit e checkpoint · P95 | ms | 12,614 → 12,819 | 1.016× [1.005, 1.018] | 12,771 → 12,744 | 0.998× [0.977, 1.024] | 11,971 |
| DELETE singolo, commit e checkpoint · P99 | ms | 12,661 → 12,948 | 1.040× [1.023, 1.102] | 13,516 → 13,663 | 0.947× [0.850, 1.030] | 16,233 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 7,485 → 9,962 | 1.331× [1.248, 1.341] | 8,728 → 8,682 | 0.998× [0.985, 1.040] | 9,881 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 14,151 → 16,895 | 1.194× [0.775, 1.445] | 18,653 → 13,760 | 0.893× [0.738, 1.052] | 19,070 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | ms | 1,362 → 0,035 | 0.026× [0.024, 0.031] | 1,351 → 0,043 | 0.032× [0.027, 0.041] | 0,011 |
| DELETE singolo, esecuzione · P95 | ms | 2,476 → 0,061 | 0.025× [0.025, 0.025] | 2,482 → 0,064 | 0.026× [0.024, 0.026] | 0,015 |
| DELETE singolo, esecuzione · P99 | ms | 2,590 → 0,065 | 0.026× [0.025, 0.028] | 2,507 → 0,072 | 0.029× [0.026, 0.033] | 0,019 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 871,500 → 22,333 | 0.026× [0.024, 0.027] | 862,583 → 23,417 | 0.027× [0.026, 0.027] | 6,167 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 2,774 → 0,071 | 0.027× [0.025, 0.028] | 2,520 → 1,405 | 0.538× [0.509, 0.558] | 0,020 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 12,726 → 11,600 | 0.897× [0.848, 0.912] | 12,861 → 10,812 | 0.840× [0.839, 0.905] | 10,947 |
| INSERT singolo · P95 | ms | 14,666 → 12,670 | 0.821× [0.805, 0.915] | 14,704 → 11,810 | 0.802× [0.801, 0.861] | 11,972 |
| INSERT singolo · P99 | ms | 14,737 → 12,762 | 0.854× [0.810, 0.868] | 15,547 → 12,839 | 0.865× [0.768, 0.887] | 15,883 |
| INSERT singolo · minimo dei campioni | ms | 9,967 → 8,839 | 0.835× [0.793, 0.897] | 9,942 → 8,906 | 0.896× [0.806, 0.983] | 9,911 |
| INSERT singolo · massimo dei campioni | ms | 15,598 → 14,664 | 0.823× [0.674, 1.268] | 18,019 → 17,593 | 0.914× [0.823, 0.976] | 20,958 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 11,150 → 11,515 | 0.985× [0.962, 1.049] | 11,633 → 10,770 | 0.926× [0.925, 0.991] | 10,930 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,695 → 12,578 | 0.972× [0.937, 0.991] | 12,743 → 11,740 | 0.921× [0.895, 0.987] | 11,959 |
| INSERT singolo, commit e checkpoint · P99 | ms | 13,076 → 12,724 | 0.973× [0.873, 0.993] | 13,519 → 12,808 | 0.974× [0.880, 1.017] | 15,861 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,218 → 8,792 | 0.932× [0.852, 0.997] | 8,830 → 8,868 | 1.032× [0.922, 1.098] | 9,893 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 13,468 → 14,592 | 0.951× [0.724, 1.484] | 15,809 → 17,513 | 0.977× [0.954, 1.108] | 20,939 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | ms | 1,332 → 0,054 | 0.041× [0.041, 0.049] | 1,192 → 0,051 | 0.044× [0.040, 0.046] | 0,014 |
| INSERT singolo, esecuzione · P95 | ms | 2,257 → 0,088 | 0.040× [0.039, 0.046] | 2,206 → 0,093 | 0.042× [0.040, 0.043] | 0,020 |
| INSERT singolo, esecuzione · P99 | ms | 2,330 → 0,111 | 0.050× [0.042, 0.050] | 2,265 → 0,105 | 0.045× [0.043, 0.049] | 0,026 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 724,792 → 32,208 | 0.044× [0.041, 0.047] | 719,709 → 30,458 | 0.043× [0.042, 0.043] | 7,417 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 2,356 → 0,113 | 0.049× [0.047, 0.050] | 2,382 → 0,131 | 0.053× [0.043, 0.055] | 0,027 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 12,710 → 11,439 | 0.885× [0.844, 0.900] | 12,686 → 11,480 | 0.901× [0.887, 0.908] | 11,046 |
| UPDATE singolo · P95 | ms | 14,490 → 12,584 | 0.865× [0.850, 0.881] | 14,405 → 12,573 | 0.866× [0.852, 0.873] | 12,008 |
| UPDATE singolo · P99 | ms | 15,017 → 13,123 | 0.874× [0.811, 0.894] | 14,697 → 14,777 | 1.024× [0.856, 1.097] | 15,000 |
| UPDATE singolo · minimo dei campioni | ms | 10,673 → 9,249 | 0.869× [0.815, 0.881] | 10,648 → 9,337 | 0.877× [0.812, 0.964] | 9,974 |
| UPDATE singolo · massimo dei campioni | ms | 15,330 → 13,200 | 0.907× [0.861, 0.989] | 18,347 → 18,175 | 1.060× [0.668, 1.250] | 16,049 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,382 → 11,372 | 0.995× [0.955, 0.999] | 10,995 → 11,407 | 1.010× [1.002, 1.043] | 11,024 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,807 → 12,523 | 0.994× [0.974, 1.043] | 12,578 → 12,512 | 0.996× [0.987, 1.039] | 11,990 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 13,693 → 12,991 | 0.949× [0.881, 1.053] | 13,576 → 14,632 | 1.179× [0.922, 1.202] | 14,982 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,199 → 9,131 | 0.997× [0.939, 1.013] | 9,301 → 9,252 | 0.987× [0.937, 1.008] | 9,957 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 13,773 → 13,079 | 1.067× [0.950, 1.069] | 16,328 → 18,092 | 1.187× [0.713, 1.450] | 16,026 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | ms | 1,346 → 0,068 | 0.050× [0.050, 0.051] | 1,284 → 0,066 | 0.052× [0.050, 0.053] | 0,016 |
| UPDATE singolo, esecuzione · P95 | ms | 2,410 → 0,122 | 0.051× [0.050, 0.058] | 2,412 → 0,123 | 0.051× [0.049, 0.052] | 0,028 |
| UPDATE singolo, esecuzione · P99 | ms | 2,445 → 0,137 | 0.056× [0.054, 0.059] | 2,466 → 0,146 | 0.060× [0.058, 0.060] | 0,035 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 169,542 → 44,833 | 0.290× [0.231, 0.352] | 247,166 → 45,291 | 0.183× [0.183, 0.204] | 9,958 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 2,539 → 0,139 | 0.055× [0.052, 0.082] | 2,492 → 0,168 | 0.069× [0.060, 0.075] | 0,036 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 96,812 → 80,203 | 0.829× [0.828, 0.835] | 96,500 → 80,438 | 0.834× [0.830, 1.002] | 0,020 |
| File principale | MiB | 89,375 → 80 | 0.895× [0.895, 0.895] | 89,875 → 80,344 | 0.894× [0.894, 0.894] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,746 → 1,600 | 0.916× [0.916, 0.916] | 1,741 → 1,595 | 0.916× [0.916, 0.916] | 600,800 |
| Potenza media attribuita | W | 0,0557 → 0,0531 | 0.852× [0.812, 0.993] | 0,0599 → 0,0502 | 0.815× [0.773, 0.886] | 0,0049 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 8.771 → 8.593 | 0.980× [0.975, 0.989] | 8.769 → 8.518 | 0.968× [0.960, 0.976] | 7.647 |
| CPU di sistema | s | 1,152 → 0,753 | 0.679× [0.654, 0.685] | 1,107 → 0,757 | 0.680× [0.667, 0.719] | 0,347 |
| CPU totale | s | 1,965 → 1,513 | 0.794× [0.753, 0.805] | 1,893 → 1,547 | 0.817× [0.794, 0.839] | 0,394 |
| CPU utente | ms | 812,720 → 762,509 | 0.966× [0.893, 0.974] | 786,697 → 770,858 | 1.009× [0.976, 1.013] | 47,343 |
| Occupazione CPU del processo | % | 24,40 → 19,28 | 0.827× [0.775, 0.840] | 23,13 → 19,76 | 0.853× [0.835, 0.860] | 5,94 |
| RSS corrente a fine telemetria | MiB | 9,562 → 9,875 | 1.034× [1.026, 1.036] | 10 → 10,078 | 1.006× [1.006, 1.024] | 7,125 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 156,078 → 127,984 | 0.820× [0.820, 0.820] | 156,469 → 128,168 | 0.819× [0.819, 0.819] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 19,326 → 16,265 | 0.845× [0.842, 0.867] | 19,342 → 16,338 | 0.855× [0.840, 0.861] | 1,767 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 479,240 → 407,634 | 0.830× [0.768, 0.965] | 483,522 → 386,397 | 0.795× [0.741, 0.843] | 32,675 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 125 → 125 | 0.992× [0.992, 1.008] | 125 → 120 | 0.984× [0.960, 1.364] | 35 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,562 → 9,875 | 1.034× [1.026, 1.036] | 10 → 10,078 | 1.006× [1.006, 1.024] | 7,125 |
| Intervallo wall della telemetria | s | 8,076 → 7,869 | 0.971× [0.945, 0.974] | 8,089 → 7,845 | 0.958× [0.951, 0.976] | 6,641 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 62,91 → 63,60 | 1.011× [1.004, 1.025] | 63,82 → 64,86 | 1.016× [0.983, 1.048] | 84,79 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 147,55 → 141,18 | 0.958× [0.948, 0.985] | 148,43 → 142,34 | 0.943× [0.943, 0.979] | 47.651,95 |
| DELETE batch · frequenza di servizio | op/s | 44,10 → 44,24 | 1.001× [0.990, 1.003] | 44,78 → 44,51 | 0.993× [0.982, 1.015] | 84,63 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 64,42 → 45,99 | 0.714× [0.689, 0.736] | 64,41 → 45,97 | 0.695× [0.690, 0.730] | 85,24 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 251,31 → 4.086,88 | 16.244× [16.163, 17.487] | 248,82 → 4.235,23 | 17.008× [16.430, 17.037] | 16.982,74 |
| INSERT batch · frequenza di servizio | op/s | 51,14 → 45,51 | 0.890× [0.857, 0.912] | 51,22 → 45,48 | 0.866× [0.863, 0.908] | 84,82 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 64,92 → 78,96 | 1.216× [1.191, 1.244] | 64,85 → 80,79 | 1.238× [1.212, 1.260] | 83,96 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 148,23 → 1.468,39 | 9.896× [9.664, 10.077] | 149,18 → 1.467,01 | 9.861× [9.453, 10.022] | 28.293,55 |
| UPDATE batch · frequenza di servizio | op/s | 45,15 → 74,99 | 1.661× [1.617, 1.697] | 45,20 → 76,57 | 1.686× [1.651, 1.709] | 83,70 |
| Consolidamento | ms | 0 → 0 | — | 18,989 → 20,099 | 1.048× [1.010, 1.058] | 0 |
| Commit in preparazione | ms | 16,344 → 15,998 | 1.018× [0.916, 1.193] | 15,452 → 15,697 | 1.008× [0.942, 1.071] | 7,472 |
| Caricamento in preparazione | ms | 2,953 → 3,632 | 1.192× [0.857, 1.614] | 2,847 → 3,535 | 1.244× [1.229, 1.284] | 4,716 |
| Preparazione | ms | 41,271 → 42,454 | 1.052× [0.966, 1.071] | 57,674 → 59,915 | 1.039× [0.990, 1.069] | 21,867 |
| Apertura e schema in preparazione | ms | 22,036 → 22,322 | 1.003× [0.985, 1.027] | 20,381 → 20,602 | 1.011× [0.973, 1.065] | 9,678 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 86,98 → 89,91 | 1.031× [1.022, 1.053] | 86,98 → 87,85 | 1.010× [0.999, 1.050] | 84,20 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 194,31 → 41.137,96 | 211.730× [209.736, 223.637] | 195,92 → 3.475,19 | 17.579× [17.542, 17.971] | 83.319,10 |
| DELETE singolo · frequenza di servizio | op/s | 60,08 → 89,71 | 1.486× [1.477, 1.521] | 60,24 → 85,71 | 1.423× [1.413, 1.454] | 84,09 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 87,77 → 87,37 | 1.021× [0.993, 1.025] | 82,41 → 86,28 | 1.044× [1.018, 1.059] | 84,59 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 256,99 → 31.739,83 | 123.580× [122.233, 125.362] | 257,14 → 31.160,66 | 120.714× [110.743, 125.142] | 70.166,58 |
| INSERT singolo · frequenza di servizio | op/s | 65,27 → 87,13 | 1.357× [1.329, 1.377] | 62,41 → 86,04 | 1.375× [1.353, 1.390] | 84,48 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 84,81 → 90,64 | 1.070× [1.020, 1.094] | 84,61 → 95,28 | 1.084× [1.072, 1.187] | 84,77 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 209,53 → 20.127,45 | 95.988× [95.163, 96.222] | 211,99 → 19.206,89 | 90.272× [85.713, 91.435] | 43.911,84 |
| UPDATE singolo · frequenza di servizio | op/s | 60,34 → 90,23 | 1.496× [1.428, 1.536] | 60,40 → 94,81 | 1.526× [1.495, 1.641] | 84,60 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 22,423 → 22,463 | 1.002× [0.996, 1.004] | 22,346 → 22,408 | 1.001× [1.001, 1.006] | 11,950 |
| DELETE batch · P95 | ms | 24,324 → 23,425 | 0.961× [0.959, 1.009] | 24,297 → 24,146 | 0.994× [0.993, 0.999] | 12,008 |
| DELETE batch · minimo dei campioni | ms | 20,364 → 21,305 | 1.047× [0.944, 1.048] | 20,323 → 20,429 | 1.007× [0.953, 1.058] | 10,936 |
| DELETE batch · massimo dei campioni | ms | 24,363 → 24,441 | 1.000× [0.996, 1.248] | 25,212 → 24,264 | 0.995× [0.798, 0.997] | 12,035 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 15,696 → 15,605 | 0.994× [0.976, 0.996] | 15,633 → 15,511 | 0.985× [0.981, 1.006] | 11,927 |
| DELETE batch, commit e checkpoint · P95 | ms | 17,562 → 16,628 | 0.947× [0.934, 1.004] | 17,601 → 16,590 | 0.979× [0.936, 1.000] | 11,986 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 13,640 → 14,221 | 1.043× [0.903, 1.065] | 13,730 → 13,511 | 0.984× [0.921, 1.089] | 10,923 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 17,628 → 17,672 | 1.002× [0.976, 1.297] | 18,459 → 16,987 | 0.940× [0.717, 0.970] | 12,018 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | ms | 6,766 → 6,928 | 1.024× [1.007, 1.053] | 6,732 → 6,870 | 1.037× [1.014, 1.049] | 0,021 |
| DELETE batch, esecuzione · P95 | ms | 6,943 → 7,470 | 1.076× [1.024, 1.131] | 6,811 → 7,651 | 1.123× [1.049, 1.168] | 0,025 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 6,595 → 6,779 | 1.028× [1.021, 1.035] | 6,648 → 6,740 | 1.016× [1.011, 1.031] | 0,009 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 6,964 → 7,607 | 1.092× [1.061, 1.146] | 6,831 → 8,004 | 1.188× [1.089, 1.202] | 0,026 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 19,861 → 22,128 | 1.114× [1.087, 1.183] | 19,489 → 22,435 | 1.130× [1.102, 1.178] | 11,940 |
| INSERT batch · P95 | ms | 20,902 → 23,600 | 1.132× [1.126, 1.215] | 20,968 → 23,446 | 1.173× [1.117, 1.256] | 12,039 |
| INSERT batch · minimo dei campioni | ms | 17,969 → 19,711 | 1.097× [1.097, 1.100] | 17,840 → 19,606 | 1.100× [1.090, 1.102] | 10,924 |
| INSERT batch · massimo dei campioni | ms | 20,946 → 25,335 | 1.210× [1.126, 1.220] | 21,023 → 23,550 | 1.171× [1.079, 1.308] | 12,143 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 15,831 → 21,905 | 1.384× [1.342, 1.476] | 15,469 → 22,194 | 1.402× [1.373, 1.477] | 11,877 |
| INSERT batch, commit e checkpoint · P95 | ms | 16,859 → 23,378 | 1.388× [1.375, 1.490] | 16,958 → 23,162 | 1.454× [1.364, 1.540] | 11,973 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 13,938 → 19,507 | 1.399× [1.397, 1.401] | 13,850 → 19,394 | 1.402× [1.389, 1.405] | 10,877 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 16,967 → 25,108 | 1.480× [1.375, 1.493] | 17,073 → 23,306 | 1.445× [1.302, 1.599] | 12,084 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | ms | 3,985 → 0,240 | 0.060× [0.059, 0.061] | 4,014 → 0,238 | 0.059× [0.057, 0.060] | 0,060 |
| INSERT batch, esecuzione · P95 | ms | 4,043 → 0,286 | 0.071× [0.059, 0.071] | 4,102 → 0,286 | 0.070× [0.069, 0.070] | 0,071 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 3,891 → 0,204 | 0.053× [0.052, 0.053] | 3,877 → 0,204 | 0.053× [0.051, 0.054] | 0,022 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 4,075 → 0,289 | 0.071× [0.068, 0.073] | 4,115 → 0,289 | 0.070× [0.070, 0.072] | 0,073 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 22,484 → 13,337 | 0.607× [0.593, 0.626] | 22,063 → 12,791 | 0.582× [0.580, 0.598] | 11,976 |
| UPDATE batch · P95 | ms | 23,476 → 14,445 | 0.611× [0.611, 0.628] | 23,534 → 14,323 | 0.593× [0.589, 0.610] | 12,055 |
| UPDATE batch · minimo dei campioni | ms | 20,703 → 12,237 | 0.593× [0.590, 0.598] | 19,576 → 11,338 | 0.579× [0.565, 0.652] | 11,001 |
| UPDATE batch · massimo dei campioni | ms | 23,666 → 14,920 | 0.630× [0.606, 0.655] | 26,520 → 14,502 | 0.547× [0.511, 0.612] | 12,093 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 15,681 → 12,635 | 0.829× [0.806, 0.847] | 15,218 → 12,110 | 0.799× [0.796, 0.815] | 11,942 |
| UPDATE batch, commit e checkpoint · P95 | ms | 16,730 → 13,832 | 0.820× [0.818, 0.829] | 16,946 → 13,613 | 0.785× [0.776, 0.812] | 11,999 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 13,956 → 11,537 | 0.826× [0.821, 0.843] | 13,018 → 10,640 | 0.817× [0.807, 0.978] | 10,965 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 16,951 → 14,272 | 0.842× [0.808, 0.878] | 19,758 → 13,885 | 0.703× [0.626, 0.815] | 12,060 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 6,740 → 0,700 | 0.104× [0.104, 0.104] | 6,714 → 0,696 | 0.104× [0.099, 0.105] | 0,034 |
| UPDATE batch, esecuzione · P95 | ms | 6,886 → 0,708 | 0.103× [0.101, 0.121] | 6,793 → 0,759 | 0.112× [0.105, 0.124] | 0,042 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 6,609 → 0,602 | 0.092× [0.091, 0.093] | 6,536 → 0,603 | 0.093× [0.091, 0.093] | 0,030 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 6,969 → 0,839 | 0.120× [0.102, 0.127] | 6,898 → 0,839 | 0.123× [0.118, 0.124] | 0,060 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 16,837 → 10,966 | 0.651× [0.649, 0.679] | 16,881 → 11,046 | 0.654× [0.647, 0.690] | 11,959 |
| DELETE singolo · P95 | ms | 17,896 → 11,972 | 0.669× [0.664, 0.673] | 17,931 → 11,974 | 0.668× [0.666, 1.053] | 12,016 |
| DELETE singolo · minimo dei campioni | ms | 14,912 → 9,915 | 0.666× [0.663, 0.710] | 14,994 → 9,942 | 0.662× [0.603, 0.674] | 10,963 |
| DELETE singolo · massimo dei campioni | ms | 18,037 → 12,815 | 0.679× [0.668, 0.996] | 19,912 → 21,122 | 1.062× [0.951, 1.070] | 12,038 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 11,709 → 10,944 | 0.933× [0.932, 0.985] | 11,759 → 11,021 | 0.938× [0.917, 1.005] | 11,945 |
| DELETE singolo, commit e checkpoint · P95 | ms | 12,753 → 11,950 | 0.937× [0.918, 0.942] | 12,862 → 11,949 | 0.929× [0.927, 1.218] | 12,003 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 9,805 → 9,885 | 1.007× [1.007, 1.123] | 9,835 → 9,918 | 1.008× [0.916, 1.022] | 10,950 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 13,039 → 12,789 | 0.949× [0.937, 1.376] | 14,466 → 15,794 | 1.109× [0.946, 1.307] | 12,024 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | ms | 5,133 → 0,022 | 0.004361× [0.004274, 0.004398] | 5,078 → 0,025 | 0.004875× [0.004603, 0.004899] | 0,012 |
| DELETE singolo, esecuzione · P95 | ms | 5,212 → 0,030 | 0.005847× [0.005612, 0.005925] | 5,180 → 0,030 | 0.005714× [0.004921, 0.012] | 0,016 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 5,010 → 0,021 | 0.00423× [0.004225, 0.004269] | 4,979 → 0,021 | 0.004286× [0.004234, 0.00435] | 0,006 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 5,408 → 0,033 | 0.006163× [0.005115, 0.006496] | 5,445 → 5,293 | 0.971× [0.963, 0.972] | 0,019 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 15,414 → 11,363 | 0.735× [0.733, 0.742] | 15,888 → 11,405 | 0.717× [0.698, 0.798] | 11,964 |
| INSERT singolo · P95 | ms | 17,167 → 12,358 | 0.719× [0.716, 0.721] | 17,323 → 12,340 | 0.715× [0.711, 0.754] | 12,018 |
| INSERT singolo · minimo dei campioni | ms | 13,461 → 9,430 | 0.701× [0.633, 0.762] | 13,473 → 10,173 | 0.755× [0.667, 0.762] | 10,818 |
| INSERT singolo · massimo dei campioni | ms | 17,265 → 12,373 | 0.717× [0.713, 0.721] | 20,360 → 12,417 | 0.613× [0.610, 0.675] | 12,961 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 11,439 → 11,332 | 0.987× [0.974, 0.993] | 12,017 → 11,374 | 0.945× [0.912, 1.065] | 11,946 |
| INSERT singolo, commit e checkpoint · P95 | ms | 13,264 → 12,327 | 0.929× [0.923, 0.932] | 13,455 → 12,311 | 0.918× [0.913, 0.984] | 12,002 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,572 → 9,400 | 0.982× [0.861, 1.106] | 9,628 → 10,136 | 1.053× [0.921, 1.064] | 10,794 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 13,366 → 12,343 | 0.923× [0.912, 0.929] | 16,224 → 12,377 | 0.772× [0.763, 0.837] | 12,943 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | ms | 3,878 → 0,031 | 0.007968× [0.007883, 0.008036] | 3,870 → 0,031 | 0.008092× [0.007769, 0.008424] | 0,014 |
| INSERT singolo, esecuzione · P95 | ms | 4,042 → 0,035 | 0.008599× [0.008509, 0.00867] | 3,995 → 0,037 | 0.009209× [0.009038, 0.010] | 0,018 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 3,784 → 0,028 | 0.007312× [0.007311, 0.007359] | 3,778 → 0,028 | 0.007447× [0.007373, 0.007589] | 0,006 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 4,237 → 0,039 | 0.009675× [0.007642, 0.013] | 4,187 → 0,042 | 0.009992× [0.009185, 0.016] | 0,020 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 16,612 → 11,110 | 0.669× [0.633, 0.689] | 16,604 → 10,320 | 0.629× [0.608, 0.669] | 11,947 |
| UPDATE singolo · P95 | ms | 17,614 → 12,146 | 0.690× [0.641, 0.694] | 18,352 → 12,154 | 0.660× [0.655, 0.667] | 12,010 |
| UPDATE singolo · minimo dei campioni | ms | 10,643 → 9,372 | 0.944× [0.871, 1.037] | 11,742 → 9,133 | 0.778× [0.720, 0.908] | 10,866 |
| UPDATE singolo · massimo dei campioni | ms | 18,396 → 12,185 | 0.690× [0.658, 0.704] | 18,462 → 12,874 | 0.701× [0.654, 0.715] | 12,042 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,688 → 11,065 | 0.947× [0.902, 0.972] | 11,610 → 10,274 | 0.889× [0.858, 0.953] | 11,924 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,665 → 12,099 | 0.955× [0.877, 0.959] | 13,334 → 12,111 | 0.898× [0.896, 0.914] | 12,003 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,693 → 9,326 | 1.032× [0.887, 1.044] | 10,515 → 9,085 | 0.913× [0.855, 0.965] | 10,846 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 13,392 → 12,137 | 0.958× [0.896, 0.966] | 13,508 → 12,823 | 0.958× [0.891, 0.974] | 12,026 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | ms | 5,011 → 0,046 | 0.009189× [0.009023, 0.009308] | 4,948 → 0,046 | 0.009216× [0.009174, 0.009851] | 0,021 |
| UPDATE singolo, esecuzione · P95 | ms | 5,145 → 0,052 | 0.010× [0.010, 0.010] | 5,029 → 0,052 | 0.010× [0.010, 0.013] | 0,049 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 112,625 → 43,500 | 0.383× [0.348, 0.406] | 140,917 → 43,417 | 0.307× [0.289, 0.345] | 7,416 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 5,220 → 0,114 | 0.021× [0.021, 0.023] | 5,085 → 0,159 | 0.031× [0.030, 0.032] | 0,055 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 59,453 → 44,688 | 0.752× [0.751, 0.754] | 62,516 → 46,750 | 0.746× [0.738, 0.748] | 0,133 |
| File principale | MiB | 59,422 → 44,109 | 0.742× [0.742, 0.742] | 62,438 → 46,047 | 0.737× [0.737, 0.737] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,922 → 2,337 | 0.800× [0.800, 0.800] | 2,843 → 2,284 | 0.803× [0.803, 0.805] | 26,088 |
| Potenza media attribuita | W | 0,5415 → 0,3744 | 0.691× [0.648, 0.697] | 0,5431 → 0,3771 | 0.684× [0.678, 0.705] | 0,0055 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.993 → 1.775 | 0.891× [0.879, 0.909] | 2.019 → 1.791 | 0.888× [0.876, 0.911] | 1.520 |
| CPU di sistema | ms | 247,197 → 147,117 | 0.593× [0.591, 0.609] | 249,485 → 149,112 | 0.598× [0.583, 0.628] | 65,434 |
| CPU totale | ms | 955,673 → 600,770 | 0.630× [0.617, 0.640] | 959,163 → 606,729 | 0.633× [0.625, 0.652] | 78,183 |
| CPU utente | ms | 708,476 → 453,653 | 0.643× [0.626, 0.650] | 708,959 → 457,617 | 0.645× [0.640, 0.661] | 12,749 |
| Occupazione CPU del processo | % | 40,74 → 30,79 | 0.758× [0.748, 0.770] | 40,68 → 31,24 | 0.768× [0.751, 0.791] | 5,42 |
| RSS corrente a fine telemetria | MiB | 11,375 → 12,203 | 1.073× [1.073, 1.090] | 13,312 → 13,016 | 0.975× [0.930, 0.981] | 8,641 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 173,621 → 103,062 | 0.594× [0.594, 0.594] | 177,535 → 105,164 | 0.592× [0.592, 0.594] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 73,982 → 53,264 | 0.720× [0.703, 0.726] | 75,295 → 54,155 | 0.719× [0.711, 0.720] | 2,415 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,271 → 0,722 | 0.570× [0.547, 0.571] | 1,280 → 0,731 | 0.570× [0.559, 0.580] | 0,008 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 156 → 195 | 1.250× [1.222, 1.316] | 219 → 185 | 0.849× [0.626, 0.858] | 124 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,375 → 12,203 | 1.073× [1.073, 1.090] | 13,312 → 13,016 | 0.975× [0.930, 0.981] | 8,641 |
| Intervallo wall della telemetria | s | 2,347 → 1,935 | 0.825× [0.818, 0.844] | 2,358 → 1,942 | 0.825× [0.824, 0.833] | 1,435 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 18,17 → 20,00 | 1.010× [0.981, 1.117] | 19,91 → 19,27 | 0.935× [0.926, 0.995] | 85,40 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 16,37 → 15,88 | 0.979× [0.955, 0.989] | 16,35 → 16,20 | 0.981× [0.970, 0.991] | 97.037,13 |
| DELETE batch · frequenza di servizio | op/s | 8,61 → 8,85 | 0.980× [0.980, 1.046] | 9,04 → 8,69 | 0.957× [0.954, 0.987] | 85,32 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 20,05 → 9,92 | 0.497× [0.486, 0.665] | 20,03 → 10,00 | 0.508× [0.491, 0.552] | 84,16 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 30,18 → 4.399,10 | 146.782× [143.438, 146.828] | 29,93 → 4.451,03 | 147.596× [146.781, 150.293] | 31.141,98 |
| INSERT batch · frequenza di servizio | op/s | 12,06 → 9,90 | 0.825× [0.815, 0.951] | 12,04 → 9,98 | 0.844× [0.824, 0.844] | 83,94 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 20,66 → 74,48 | 3.724× [3.485, 4.777] | 20,41 → 78,94 | 3.958× [3.868, 4.606] | 83,91 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 16,48 → 1.606,32 | 95.392× [94.791, 99.469] | 16,36 → 1.585,03 | 96.874× [96.785, 98.143] | 27.057,50 |
| UPDATE batch · frequenza di servizio | op/s | 9,26 → 71,20 | 7.914× [7.598, 8.955] | 9,08 → 75,19 | 8.516× [8.280, 8.747] | 83,65 |
| Consolidamento | ms | 0 → 0 | — | 83,646 → 101,825 | 0.991× [0.853, 1.230] | 0 |
| Commit in preparazione | ms | 51,997 → 63,082 | 0.997× [0.973, 1.252] | 50,636 → 50,969 | 1.007× [0.980, 1.116] | 14,398 |
| Caricamento in preparazione | ms | 20,850 → 21,410 | 1.022× [1.005, 1.067] | 20,440 → 20,972 | 1.022× [1.015, 1.032] | 48,572 |
| Preparazione | ms | 94,168 → 108,326 | 1.014× [1.006, 1.303] | 177,029 → 190,621 | 0.980× [0.921, 1.145] | 73,202 |
| Apertura e schema in preparazione | ms | 21,215 → 23,334 | 1.072× [1.069, 1.665] | 22,225 → 18,669 | 0.952× [0.840, 1.027] | 8,864 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 72,09 → 96,94 | 1.299× [1.230, 1.362] | 39,79 → 43,11 | 1.037× [0.969, 1.104] | 85,65 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 22,62 → 36.791,31 | 1593.088× [1577.092, 1666.843] | 22,49 → 63,47 | 2.821× [2.777, 3.134] | 94.488,19 |
| DELETE singolo · frequenza di servizio | op/s | 17,49 → 96,68 | 5.501× [4.643, 5.598] | 14,37 → 25,50 | 1.747× [1.718, 1.806] | 85,56 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 81,55 → 85,64 | 1.168× [0.980, 1.174] | 35,84 → 88,70 | 2.481× [2.473, 2.901] | 83,21 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 30,36 → 22.663,06 | 751.986× [675.583, 760.793] | 29,71 → 22.126,67 | 751.288× [734.856, 788.669] | 154.178,23 |
| INSERT singolo · frequenza di servizio | op/s | 22,12 → 85,28 | 3.830× [3.780, 4.310] | 16,17 → 88,35 | 5.463× [5.436, 5.675] | 83,16 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 82,33 → 87,19 | 1.059× [1.041, 1.084] | 83,72 → 81,89 | 0.978× [0.820, 1.050] | 83,89 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 34,07 → 10.183,85 | 299.234× [298.870, 299.237] | 33,75 → 8.508,61 | 256.423× [248.719, 258.966] | 109.926,35 |
| UPDATE singolo · frequenza di servizio | op/s | 24,16 → 86,44 | 3.578× [2.901, 3.671] | 23,65 → 81,11 | 3.340× [2.910, 3.464] | 83,80 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 111,105 → 112,762 | 1.019× [1.004, 1.022] | 111,240 → 114,802 | 1.032× [1.010, 1.042] | 12,002 |
| DELETE batch · minimo dei campioni | ms | 110,791 → 112,572 | 1.000× [0.989, 1.018] | 108,473 → 113,708 | 1.041× [1.020, 1.065] | 11,156 |
| DELETE batch · massimo dei campioni | ms | 126,525 → 113,507 | 1.025× [0.885, 1.040] | 112,830 → 116,652 | 1.048× [1.008, 1.053] | 12,050 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 50,909 → 49,913 | 0.980× [0.972, 1.020] | 50,641 → 51,565 | 1.043× [0.987, 1.067] | 11,994 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 49,663 → 49,614 | 0.994× [0.987, 0.999] | 48,640 → 51,379 | 1.059× [1.021, 1.110] | 11,147 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 65,264 → 50,443 | 0.990× [0.764, 1.051] | 51,396 → 52,699 | 1.059× [1.008, 1.113] | 12,041 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | ms | 60,558 → 63,063 | 1.030× [1.017, 1.053] | 61,179 → 61,998 | 1.027× [1.013, 1.030] | 0,009 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 60,514 → 62,658 | 1.020× [1.013, 1.050] | 60,485 → 61,048 | 1.020× [1.007, 1.030] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 62,231 → 63,148 | 1.015× [1.002, 1.038] | 61,684 → 62,195 | 1.008× [1.008, 1.035] | 0,014 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 82,897 → 101,088 | 1.218× [1.154, 1.219] | 83,031 → 100,034 | 1.191× [1.178, 1.223] | 11,919 |
| INSERT batch · minimo dei campioni | ms | 82,827 → 99,940 | 1.194× [1.149, 1.261] | 81,700 → 98,867 | 1.204× [1.189, 1.210] | 11,821 |
| INSERT batch · massimo dei campioni | ms | 84,857 → 102,012 | 1.202× [0.898, 1.226] | 85,111 → 101,691 | 1.176× [1.172, 1.210] | 11,978 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 49,642 → 100,856 | 2.029× [1.731, 2.034] | 49,523 → 99,806 | 1.971× [1.828, 2.059] | 11,894 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 49,298 → 99,716 | 2.002× [1.732, 2.143] | 48,334 → 98,644 | 2.016× [1.834, 2.061] | 11,775 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 50,773 → 101,785 | 2.003× [1.194, 2.005] | 51,931 → 101,457 | 1.916× [1.776, 1.990] | 11,954 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | ms | 33,372 → 0,226 | 0.006783× [0.00673, 0.006803] | 33,325 → 0,226 | 0.006803× [0.006597, 0.006821] | 0,029 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 32,496 → 0,221 | 0.006798× [0.006711, 0.006864] | 33,078 → 0,220 | 0.006715× [0.006509, 0.006727] | 0,024 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 33,529 → 0,232 | 0.006919× [0.006786, 0.007381] | 33,837 → 0,232 | 0.006854× [0.006796, 0.006901] | 0,044 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 108,772 → 14,127 | 0.126× [0.112, 0.131] | 109,882 → 13,357 | 0.116× [0.113, 0.122] | 11,953 |
| UPDATE batch · minimo dei campioni | ms | 104,720 → 13,176 | 0.121× [0.106, 0.133] | 109,113 → 13,003 | 0.114× [0.112, 0.119] | 11,938 |
| UPDATE batch · massimo dei campioni | ms | 111,362 → 14,652 | 0.132× [0.116, 0.132] | 111,578 → 13,623 | 0.122× [0.118, 0.122] | 12,006 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 49,111 → 13,465 | 0.267× [0.208, 0.279] | 49,574 → 12,727 | 0.252× [0.215, 0.257] | 11,903 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 45,099 → 12,556 | 0.267× [0.205, 0.301] | 47,671 → 12,387 | 0.249× [0.214, 0.260] | 11,888 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 50,978 → 14,026 | 0.272× [0.214, 0.282] | 50,725 → 13,004 | 0.256× [0.222, 0.259] | 11,993 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | ms | 60,321 → 0,624 | 0.010× [0.010, 0.010] | 61,442 → 0,630 | 0.010× [0.010, 0.010] | 0,034 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 60,009 → 0,616 | 0.010× [0.010, 0.010] | 60,307 → 0,616 | 0.010× [0.010, 0.010] | 0,013 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 61,684 → 0,628 | 0.011× [0.009971, 0.011] | 61,605 → 0,644 | 0.011× [0.010, 0.011] | 0,061 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 57,026 → 10,938 | 0.192× [0.190, 0.211] | 55,682 → 10,912 | 0.196× [0.172, 0.233] | 11,965 |
| DELETE singolo · minimo dei campioni | ms | 56,824 → 9,012 | 0.164× [0.158, 0.220] | 55,202 → 9,829 | 0.176× [0.163, 0.235] | 11,006 |
| DELETE singolo · massimo dei campioni | ms | 58,761 → 11,079 | 0.189× [0.188, 0.215] | 95,048 → 97,786 | 1.009× [0.929, 1.029] | 12,034 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 13,516 → 10,905 | 0.799× [0.750, 0.824] | 12,690 → 10,884 | 0.858× [0.698, 1.290] | 11,960 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 13,444 → 8,988 | 0.800× [0.664, 0.881] | 11,166 → 9,806 | 0.827× [0.798, 1.338] | 10,982 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 14,655 → 11,054 | 0.739× [0.704, 0.813] | 49,354 → 49,803 | 0.985× [0.943, 1.032] | 12,030 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | ms | 43,798 → 0,028 | 0.0006359× [0.0005756, 0.0006373] | 44,018 → 0,028 | 0.0006391× [0.0006069, 0.0006863] | 0,006 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 43,686 → 0,024 | 0.0005405× [0.0005323, 0.0005465] | 43,723 → 0,024 | 0.0005298× [0.0005289, 0.0005553] | 0,004 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 45,075 → 0,031 | 0.0007145× [0.0006752, 0.0007229] | 46,765 → 47,214 | 1.026× [0.911, 1.035] | 0,019 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 44,960 → 11,599 | 0.260× [0.239, 0.265] | 45,472 → 11,327 | 0.251× [0.249, 0.275] | 12,002 |
| INSERT singolo · minimo dei campioni | ms | 43,758 → 10,691 | 0.259× [0.228, 0.260] | 44,510 → 10,375 | 0.240× [0.221, 0.244] | 11,005 |
| INSERT singolo · massimo dei campioni | ms | 47,214 → 12,702 | 0.260× [0.229, 0.273] | 95,448 → 12,755 | 0.124× [0.113, 0.134] | 12,094 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 12,768 → 11,551 | 0.863× [0.838, 0.954] | 12,530 → 11,278 | 0.923× [0.900, 0.924] | 11,995 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 11,044 → 10,641 | 0.899× [0.847, 1.192] | 11,235 → 10,324 | 0.901× [0.875, 1.005] | 10,998 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 13,283 → 12,661 | 0.859× [0.825, 0.967] | 59,878 → 12,717 | 0.198× [0.161, 0.212] | 12,089 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | ms | 32,714 → 0,047 | 0.001448× [0.001232, 0.001478] | 32,907 → 0,041 | 0.001257× [0.001217, 0.001454] | 0,006 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 32,192 → 0,041 | 0.001235× [0.001061, 0.001486] | 32,820 → 0,038 | 0.001157× [0.001141, 0.001236] | 0,005 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 33,931 → 0,050 | 0.001472× [0.00147, 0.001476] | 35,399 → 0,050 | 0.001419× [0.001392, 0.001571] | 0,008 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 56,127 → 11,665 | 0.208× [0.202, 0.216] | 55,188 → 12,258 | 0.222× [0.211, 0.239] | 11,931 |
| UPDATE singolo · minimo dei campioni | ms | 10,696 → 11,259 | 0.998× [0.526, 1.135] | 12,915 → 11,693 | 0.905× [0.711, 1.156] | 11,810 |
| UPDATE singolo · massimo dei campioni | ms | 58,106 → 11,781 | 0.204× [0.203, 0.400] | 55,428 → 13,070 | 0.236× [0.219, 0.327] | 11,997 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 12,237 → 11,603 | 0.948× [0.842, 0.961] | 11,988 → 12,185 | 1.013× [0.879, 1.450] | 11,924 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 10,550 → 11,180 | 0.997× [0.874, 1.144] | 9,784 → 11,618 | 1.168× [1.045, 1.422] | 11,796 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 14,433 → 11,626 | 0.929× [0.806, 1.003] | 14,521 → 12,870 | 1.002× [0.876, 1.011] | 11,987 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | ms | 43,673 → 0,077 | 0.00173× [0.001685, 0.001791] | 44,176 → 0,082 | 0.001864× [0.001801, 0.00196] | 0,008 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 152,083 → 71,042 | 0.489× [0.399, 0.492] | 180,959 → 72,500 | 0.396× [0.381, 0.401] | 7,208 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 44,439 → 0,150 | 0.003383× [0.003271, 0.003515] | 44,525 → 0,198 | 0.004433× [0.004212, 0.004496] | 0,013 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,812 → 55,422 | 0.686× [0.682, 0.692] | 112,797 → 80,750 | 0.713× [0.699, 0.716] | 1,195 |
| File principale | MiB | 77,828 → 55,094 | 0.708× [0.708, 0.708] | 106,156 → 73,094 | 0.689× [0.689, 0.689] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,750 → 3,044 | 0.812× [0.812, 0.812] | 3,249 → 2,670 | 0.822× [0.822, 0.822] | 0,399 |
| Potenza media attribuita | W | 1,1234 → 1,0228 | 0.910× [0.910, 0.931] | 1,1297 → 1,0394 | 0.916× [0.902, 0.928] | 0,0378 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 763 → 551 | 0.726× [0.709, 0.758] | 848 → 605 | 0.713× [0.712, 0.715] | 223 |
| CPU di sistema | ms | 199,622 → 115,663 | 0.576× [0.554, 0.602] | 224,367 → 133,111 | 0.593× [0.539, 0.630] | 7,547 |
| CPU totale | s | 1,206 → 0,706 | 0.582× [0.580, 0.588] | 1,293 → 0,782 | 0.608× [0.589, 0.610] | 0,029 |
| CPU utente | s | 1,013 → 0,591 | 0.586× [0.578, 0.591] | 1,069 → 0,650 | 0.606× [0.600, 0.612] | 0,022 |
| Occupazione CPU del processo | % | 81,44 → 75,04 | 0.926× [0.921, 0.927] | 81,97 → 76,32 | 0.923× [0.892, 0.938] | 12,26 |
| RSS corrente a fine telemetria | MiB | 25,531 → 25,672 | 1.006× [1.006, 1.009] | 25,812 → 25,859 | 1.004× [0.996, 1.005] | 23,594 |
| Byte letti attribuiti dal sistema | KiB | 4 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | KiB/s | 2,362 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 291,883 → 167,719 | 0.575× [0.575, 0.575] | 344,914 → 195,180 | 0.566× [0.566, 0.566] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 197,071 → 179,414 | 0.910× [0.904, 0.918] | 220,522 → 189,344 | 0.858× [0.856, 0.871] | 1,984 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,664 → 0,958 | 0.578× [0.575, 0.582] | 1,773 → 1,066 | 0.603× [0.596, 0.604] | 0,009 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 807 → 798 | 0.990× [0.989, 0.996] | 799 → 792 | 0.990× [0.988, 1.006] | 992 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,531 → 25,672 | 1.006× [1.006, 1.009] | 25,812 → 25,859 | 1.004× [0.996, 1.005] | 23,594 |
| Intervallo wall della telemetria | s | 1,481 → 0,935 | 0.631× [0.626, 0.635] | 1,564 → 1,031 | 0.659× [0.650, 0.661] | 0,240 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 7,713 |
| Preparazione e interruzione del processo figlio | ms | 44,415 → 43,984 | 0.997× [0.985, 1.030] | 57,753 → 57,397 | 0.985× [0.975, 1.003] | 27,826 |
| Riapertura | µs | 258,667 → 280,083 | 1.083× [0.958, 1.105] | 264,917 → 280,750 | 0.980× [0.541, 1.109] | 557,125 |
| Preparazione | ms | 44,415 → 43,984 | 0.997× [0.985, 1.030] | 57,753 → 57,397 | 0.985× [0.975, 1.003] | 27,826 |
| Verifica dei risultati | µs | 266,625 → 276,500 | 1.031× [0.795, 1.037] | 344,375 → 336,583 | 1.007× [0.973, 1.021] | 179,500 |
| Durata totale del recupero nel processo padre | ms | 0,541 → 0,569 | 1.061× [0.875, 1.061] | 0,625 → 0,634 | 0.999× [0.717, 1.057] | 8,697 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 640 → 640 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 640 → 640 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 640 → 640 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 6,766 → 6,875 | 1.016× [1.012, 1.016] | 6,969 → 7,047 | 1.013× [1.004, 1.013] | 6,703 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,1108 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 298 → 321 | 1.077× [0.748, 1.108] | 343 → 341 | 0.953× [0.575, 1.074] | 728 |
| CPU totale | ms | 0,549 → 0,578 | 1.062× [0.874, 1.066] | 0,633 → 0,644 | 1.000× [0.703, 1.061] | 1,049 |
| CPU utente | µs | 248 → 264 | 1.052× [1.008, 1.081] | 290 → 303 | 1.046× [0.938, 1.055] | 317 |
| Occupazione CPU del processo | % | 101,46 → 101,63 | 1.002× [0.999, 1.004] | 101,43 → 101,60 | 1.001× [0.981, 1.003] | 12,06 |
| RSS corrente a fine telemetria | MiB | 6,766 → 6,875 | 1.016× [1.012, 1.016] | 6,969 → 7,047 | 1.013× [1.004, 1.013] | 6,688 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,797 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 7,186 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 0 → 0 | — | 0 → 0 | — | 962,166 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 86 → 93 | 1.081× [1.070, 1.093] | 99 → 105 | 1.061× [1.030, 1.071] | 85 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,766 → 6,875 | 1.016× [1.012, 1.016] | 6,969 → 7,047 | 1.013× [1.004, 1.013] | 6,703 |
| Intervallo wall della telemetria | ms | 0,541 → 0,569 | 1.061× [0.875, 1.061] | 0,625 → 0,634 | 0.999× [0.717, 1.057] | 8,697 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,330 |
| Preparazione e interruzione del processo figlio | ms | 53,266 → 52,338 | 0.983× [0.976, 1.002] | 74,475 → 74,628 | 1.005× [0.999, 1.006] | 35,395 |
| Riapertura | µs | 265,125 → 263,625 | 0.985× [0.982, 1.001] | 267,958 → 274,209 | 1.022× [0.991, 1.042] | 553,416 |
| Preparazione | ms | 53,266 → 52,338 | 0.983× [0.976, 1.002] | 74,475 → 74,628 | 1.005× [0.999, 1.006] | 35,395 |
| Verifica dei risultati | ms | 1,674 → 1,652 | 0.986× [0.971, 1.039] | 1,934 → 1,870 | 0.981× [0.936, 1.007] | 1,666 |
| Durata totale del recupero nel processo padre | ms | 1,951 → 1,928 | 0.988× [0.973, 1.032] | 2,212 → 2,159 | 0.983× [0.945, 1.013] | 10,724 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,219 → 2,219 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,219 → 2,219 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,219 → 2,219 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,172 → 8,266 | 1.011× [1.010, 1.013] | 8,359 → 8,438 | 1.009× [1.007, 1.013] | 8,188 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,2683 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 513 → 500 | 0.975× [0.883, 1.101] | 587 → 551 | 0.975× [0.853, 1.028] | 930 |
| CPU totale | ms | 1,959 → 1,936 | 0.987× [0.973, 1.032] | 2,222 → 2,171 | 0.983× [0.945, 1.014] | 2,534 |
| CPU utente | ms | 1,413 → 1,424 | 1.008× [0.992, 1.008] | 1,635 → 1,616 | 0.985× [0.978, 1.009] | 1,602 |
| Occupazione CPU del processo | % | 100,48 → 100,46 | 1.000× [1.000, 1.000] | 100,45 → 100,46 | 1.000× [1.000, 1.000] | 23,41 |
| RSS corrente a fine telemetria | MiB | 8,172 → 8,266 | 1.011× [1.010, 1.013] | 8,359 → 8,438 | 1.009× [1.007, 1.013] | 8,156 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,457 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 5,828 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0 → 0 | — | 0 → 0 | — | 2,889 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 176 → 183 | 1.040× [1.034, 1.046] | 188 → 194 | 1.032× [1.027, 1.043] | 179 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,172 → 8,266 | 1.011× [1.010, 1.013] | 8,359 → 8,438 | 1.009× [1.007, 1.013] | 8,188 |
| Intervallo wall della telemetria | ms | 1,951 → 1,928 | 0.988× [0.973, 1.032] | 2,212 → 2,159 | 0.983× [0.945, 1.013] | 10,724 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 16,022 → 15,065 | 0.884× [0.738, 0.999] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.216,76 → 9.336,89 | 1.007× [0.995, 1.014] | 6.578,77 → 6.788,29 | 1.027× [1.014, 1.032] | 8.797,64 |
| JOIN e aggregazione · frequenza di servizio | op/s | 5.258,72 → 5.441,75 | 1.035× [0.975, 1.078] | 4.385,61 → 4.566,34 | 1.027× [0.986, 1.042] | 5.243,55 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.881,57 → 5.002,55 | 1.025× [0.961, 1.047] | 4.049,44 → 4.259,89 | 1.005× [1.004, 1.052] | 4.526,72 |
| Commit in preparazione | ms | 13,622 → 14,680 | 1.078× [1.068, 1.078] | 14,589 → 14,766 | 1.005× [0.829, 1.072] | 8,544 |
| Caricamento in preparazione | ms | 1,525 → 1,490 | 0.964× [0.936, 0.977] | 1,558 → 1,442 | 0.957× [0.916, 0.993] | 0,526 |
| Preparazione | ms | 61,989 → 62,387 | 1.006× [0.995, 1.029] | 79,375 → 78,871 | 0.994× [0.795, 1.014] | 27,534 |
| Apertura e schema in preparazione | ms | 46,856 → 46,367 | 0.990× [0.972, 1.018] | 47,148 → 46,709 | 0.991× [0.797, 1.045] | 18,304 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 18.210,08 → 20.400,36 | 1.118× [1.107, 1.139] | 11.471,98 → 12.809,89 | 1.117× [1.078, 1.128] | 47.799,21 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.671,24 → 12.753,08 | 1.007× [0.988, 1.023] | 9.119,93 → 9.506,07 | 1.042× [1.004, 1.061] | 10.451,14 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 102,730 → 102,771 | 1.000× [0.999, 1.011] | 141,896 → 140,188 | 0.988× [0.927, 0.991] | 111,417 |
| Scansione completa · P95 | µs | 107,625 → 110,583 | 1.009× [1.003, 1.034] | 168,875 → 148,458 | 0.966× [0.871, 1.024] | 117,542 |
| Scansione completa · minimo dei campioni | µs | 101,959 → 101 | 0.999× [0.991, 1.011] | 138,166 → 137,167 | 0.992× [0.984, 0.994] | 109,208 |
| Scansione completa · massimo dei campioni | µs | 200,250 → 189,541 | 0.953× [0.916, 0.969] | 271,583 → 275,792 | 1.015× [0.958, 1.101] | 144,209 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 176,708 → 175,417 | 0.990× [0.924, 1.031] | 210,980 → 210,208 | 0.996× [0.933, 1.022] | 188,438 |
| JOIN e aggregazione · P95 | µs | 186 → 188,125 | 1.022× [0.934, 1.027] | 250,375 → 223,458 | 1.000× [0.864, 1.035] | 194,750 |
| JOIN e aggregazione · minimo dei campioni | µs | 173,334 → 172,583 | 0.996× [0.916, 1.040] | 205 → 205,959 | 1.001× [0.995, 1.018] | 186,459 |
| JOIN e aggregazione · massimo dei campioni | µs | 327,250 → 296,083 | 0.905× [0.741, 1.018] | 385,958 → 356,375 | 1.014× [0.891, 1.081] | 218,625 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 200,625 → 194,688 | 0.970× [0.948, 1.040] | 234,771 → 229,500 | 0.974× [0.953, 0.991] | 218,062 |
| Ordinamento non indicizzato · P95 | µs | 218,125 → 219,542 | 1.006× [0.986, 1.038] | 282,583 → 262,042 | 1.021× [0.897, 1.115] | 230,917 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 197,875 → 192,375 | 0.972× [0.959, 1.036] | 227,750 → 227,125 | 0.993× [0.993, 1.024] | 216,167 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 245,584 → 243,792 | 0.994× [0.992, 1.031] | 320,500 → 280,084 | 1.001× [0.874, 1.017] | 260,125 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 50,146 → 44,896 | 0.895× [0.870, 0.915] | 76,625 → 71,958 | 0.943× [0.858, 0.947] | 18,604 |
| JOIN di tre tabelle · P95 | µs | 60,542 → 55,750 | 0.926× [0.895, 0.936] | 100,709 → 83,833 | 0.887× [0.793, 0.936] | 26,417 |
| JOIN di tre tabelle · minimo dei campioni | µs | 45,916 → 40,333 | 0.881× [0.869, 0.882] | 72,125 → 67,292 | 0.931× [0.925, 0.933] | 18,209 |
| JOIN di tre tabelle · massimo dei campioni | µs | 137,458 → 115,458 | 0.840× [0.819, 0.893] | 204,333 → 183,541 | 0.927× [0.898, 0.943] | 41,791 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 75,833 → 76,166 | 1.005× [0.978, 1.012] | 104,292 → 102,292 | 0.981× [0.918, 1.000] | 92,458 |
| Funzione finestra di rango · P95 | µs | 80,208 → 81,583 | 1.019× [0.998, 1.048] | 127,416 → 114 | 0.966× [0.895, 0.983] | 106,875 |
| Funzione finestra di rango · minimo dei campioni | µs | 74,958 → 75,416 | 1.009× [0.984, 1.017] | 101,584 → 101,292 | 0.997× [0.991, 1.009] | 90,041 |
| Funzione finestra di rango · massimo dei campioni | µs | 104,792 → 102,042 | 0.948× [0.770, 0.999] | 143,833 → 130,083 | 0.946× [0.904, 1.011] | 134,583 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,562 → 0,562 | 1.000× [1.000, 1.000] | 1,078 → 1,078 | 1.000× [1.000, 1.000] | 0,027 |
| File principale | MiB | 0,562 → 0,562 | 1.000× [1.000, 1.000] | 1,078 → 1,078 | 1.000× [1.000, 1.000] | 0,027 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,0279 → 1,0705 | 1.041× [0.968, 1.079] | 0,6724 → 0,8003 | 1.190× [1.013, 1.197] | 0,9592 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,839 → 0,783 | 0.907× [0.804, 0.984] | 1,501 → 1,491 | 0.996× [0.993, 1.010] | 0,241 |
| CPU totale | ms | 13,920 → 13,560 | 0.974× [0.949, 1.016] | 17,730 → 16,850 | 0.966× [0.950, 0.988] | 14,119 |
| CPU utente | ms | 12,934 → 12,767 | 0.987× [0.951, 1.018] | 16,229 → 15,359 | 0.962× [0.946, 0.987] | 13,837 |
| Occupazione CPU del processo | % | 100,08 → 100,07 | 1.000× [1.000, 1.000] | 100,06 → 100,07 | 1.000× [1.000, 1.000] | 100,06 |
| RSS corrente a fine telemetria | MiB | 9,281 → 9,422 | 1.017× [1.012, 1.022] | 9,938 → 10,109 | 1.014× [1.014, 1.017] | 7,219 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,297 → 14,506 | 1.015× [0.983, 1.024] | 11,915 → 13,474 | 1.131× [1.001, 1.157] | 13,529 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 80 → 75 | 0.938× [0.890, 0.949] | 76 → 75 | 0.926× [0.920, 1.000] | 37 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,281 → 9,422 | 1.017× [1.012, 1.022] | 9,938 → 10,109 | 1.014× [1.014, 1.017] | 7,219 |
| Intervallo wall della telemetria | ms | 13,909 → 13,550 | 0.974× [0.949, 1.015] | 17,720 → 16,835 | 0.966× [0.950, 0.988] | 14,104 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 23,017 → 26,097 | 1.183× [1.042, 1.214] | 0 |
| Scansione completa · frequenza di servizio | op/s | 1.026,37 → 1.030,75 | 1.003× [0.991, 1.010] | 828,29 → 831,06 | 1.017× [1.001, 1.052] | 919,43 |
| JOIN e aggregazione · frequenza di servizio | op/s | 321,47 → 323,11 | 1.007× [1.005, 1.009] | 303,94 → 302,62 | 0.991× [0.989, 1.020] | 532,66 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 372,72 → 372,47 | 0.999× [0.982, 1.001] | 343,57 → 348,41 | 1.014× [0.970, 1.028] | 409,98 |
| Commit in preparazione | ms | 17,691 → 18,722 | 1.058× [1.045, 1.459] | 17,810 → 20,721 | 1.115× [1.054, 1.167] | 10,227 |
| Caricamento in preparazione | ms | 3,672 → 3,607 | 0.986× [0.974, 1.001] | 3,599 → 3,579 | 0.994× [0.987, 1.005] | 4,793 |
| Preparazione | ms | 68,698 → 68,921 | 1.012× [1.003, 1.124] | 91,230 → 96,835 | 1.064× [1.021, 1.105] | 34,496 |
| Apertura e schema in preparazione | ms | 47,190 → 46,659 | 0.995× [0.989, 1.012] | 46,991 → 46,995 | 1.000× [0.977, 1.054] | 20,592 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 14.591,83 → 15.014,06 | 1.029× [0.957, 1.059] | 10.352,07 → 10.737,66 | 1.037× [0.990, 1.107] | 40.557,67 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.893,72 → 11.745,98 | 0.994× [0.984, 0.994] | 8.881,50 → 8.949,39 | 1.013× [0.987, 1.017] | 9.982,83 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,932 → 0,940 | 1.002× [0.996, 1.012] | 1,174 → 1,165 | 0.986× [0.950, 1.004] | 1,066 |
| Scansione completa · minimo dei campioni | ms | 0,920 → 0,926 | 1.007× [0.997, 1.012] | 1,158 → 1,151 | 0.994× [0.937, 1.000] | 1,051 |
| Scansione completa · massimo dei campioni | ms | 1,212 → 1,195 | 0.993× [0.929, 1.003] | 1,479 → 1,454 | 0.983× [0.957, 1.006] | 1,267 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 3,076 → 3,068 | 0.996× [0.991, 1.003] | 3,275 → 3,292 | 1.005× [0.975, 1.023] | 1,875 |
| JOIN e aggregazione · minimo dei campioni | ms | 3,059 → 3,009 | 0.984× [0.956, 1.001] | 3,234 → 3,233 | 1.002× [0.988, 1.011] | 1,857 |
| JOIN e aggregazione · massimo dei campioni | ms | 3,286 → 3,271 | 0.988× [0.985, 1.009] | 3,455 → 3,443 | 0.980× [0.975, 1.015] | 1,898 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,676 → 2,699 | 1.007× [1.007, 1.030] | 2,899 → 2,861 | 0.987× [0.957, 1.050] | 2,420 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,598 → 2,588 | 0.996× [0.985, 1.023] | 2,824 → 2,765 | 0.979× [0.960, 1.028] | 2,411 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,770 → 2,785 | 1.001× [0.993, 1.045] | 3,009 → 3,007 | 0.999× [0.984, 1.006] | 2,541 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 59,771 → 57,271 | 0.946× [0.934, 1.034] | 85,479 → 80,250 | 0.939× [0.903, 0.983] | 20,562 |
| JOIN di tre tabelle · minimo dei campioni | µs | 45,250 → 49,500 | 1.099× [0.959, 1.105] | 70,042 → 74,750 | 1.074× [1.025, 1.125] | 17,084 |
| JOIN di tre tabelle · massimo dei campioni | µs | 131,375 → 120,500 | 0.915× [0.882, 0.949] | 179,917 → 166,417 | 0.925× [0.893, 0.953] | 43,750 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 82,208 → 82,812 | 1.003× [1.001, 1.033] | 110 → 109,729 | 0.989× [0.982, 1.022] | 94,938 |
| Funzione finestra di rango · minimo dei campioni | µs | 78,917 → 79,875 | 1.005× [0.997, 1.023] | 106,666 → 106,208 | 0.995× [0.976, 1.002] | 91,500 |
| Funzione finestra di rango · massimo dei campioni | µs | 99,750 → 96,541 | 0.977× [0.968, 0.997] | 127,084 → 125,458 | 0.984× [0.980, 0.989] | 134,542 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,234 → 1,234 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,129 |
| File principale | MiB | 1,234 → 1,234 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,129 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,456 → 2,456 | 1.000× [1.000, 1.000] | 1,135 → 1,135 | 1.000× [1.000, 1.000] | 0 |
| Potenza media attribuita | W | 1,4140 → 1,4153 | 1.001× [0.995, 1.004] | 1,3702 → 1,3728 | 1.007× [0.995, 1.010] | 1,1457 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 17 | 1.062× [1.000, 1.765] | 16 → 16 | 1.000× [0.941, 1.000] | 0 |
| CPU di sistema | ms | 9,927 → 9,850 | 0.994× [0.992, 1.001] | 10,727 → 10,726 | 1.000× [0.963, 1.012] | 0,441 |
| CPU totale | ms | 59,212 → 59,635 | 1.006× [1.003, 1.007] | 65,245 → 64,724 | 0.991× [0.976, 1.015] | 49,474 |
| CPU utente | ms | 49,283 → 49,785 | 1.007× [1.004, 1.010] | 54,517 → 53,936 | 0.987× [0.979, 1.018] | 49,033 |
| Occupazione CPU del processo | % | 98,55 → 98,55 | 1.000× [0.998, 1.000] | 98,64 → 98,67 | 1.000× [0.999, 1.000] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,281 → 11,453 | 1.021× [1.014, 1.024] | 13,062 → 13,297 | 1.018× [1.014, 1.023] | 9,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,031 → 3,031 | 1.000× [1.000, 1.000] | 3,031 → 3,031 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 50,471 → 50,095 | 0.994× [0.993, 0.996] | 45,850 → 46,211 | 1.009× [0.985, 1.023] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 84,923 → 85,454 | 1.008× [0.999, 1.009] | 90,253 → 90,047 | 0.998× [0.987, 1.009] | 56,413 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 123 → 121 | 1.017× [0.960, 1.033] | 120 → 125 | 1.042× [1.017, 1.050] | 166 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,281 → 11,453 | 1.021× [1.014, 1.024] | 13,062 → 13,297 | 1.018× [1.014, 1.023] | 9,344 |
| Intervallo wall della telemetria | ms | 60,059 → 60,511 | 1.006× [1.004, 1.008] | 66,112 → 65,595 | 0.991× [0.977, 1.015] | 49,465 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 105,185 → 107,908 | 1.019× [1.015, 1.041] | 0 |
| Scansione completa · frequenza di servizio | op/s | 99,58 → 98,49 | 0.989× [0.955, 1.066] | 79,07 → 78,58 | 1.029× [0.983, 1.048] | 88,31 |
| JOIN e aggregazione · frequenza di servizio | op/s | 40,80 → 40,81 | 0.997× [0.964, 1.052] | 37,63 → 37,82 | 1.008× [0.993, 1.015] | 42,33 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 44,21 → 43,74 | 0.990× [0.973, 1.021] | 39,96 → 40,35 | 1.012× [1.005, 1.018] | 29,61 |
| Commit in preparazione | ms | 71,406 → 66,109 | 0.926× [0.170, 1.015] | 68,045 → 67,641 | 0.994× [0.946, 1.084] | 14,546 |
| Caricamento in preparazione | ms | 21,692 → 21,352 | 0.995× [0.961, 1.007] | 21,689 → 21,644 | 0.996× [0.980, 1.026] | 48,686 |
| Preparazione | ms | 139,722 → 135,718 | 0.971× [0.296, 1.020] | 242,463 → 244,853 | 1.008× [1.006, 1.076] | 83,639 |
| Apertura e schema in preparazione | ms | 47,267 → 47,926 | 1.024× [0.986, 1.054] | 47,533 → 48,874 | 1.021× [1.006, 1.237] | 19,928 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 9.266,44 → 9.761,40 | 1.053× [0.918, 1.112] | 6.576,55 → 7.058,13 | 1.042× [1.026, 1.092] | 20.683,66 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.418,19 → 10.760,75 | 1.033× [0.979, 1.089] | 8.082,62 → 8.088,98 | 1.008× [1.001, 1.019] | 7.661,21 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 10,386 → 10,312 | 0.993× [0.910, 1.073] | 13,003 → 12,891 | 0.989× [0.884, 1.034] | 10,734 |
| Scansione completa · minimo dei campioni | ms | 9,334 → 9,264 | 0.992× [0.972, 1.009] | 11,834 → 11,620 | 0.983× [0.979, 0.998] | 10,667 |
| Scansione completa · massimo dei campioni | ms | 10,406 → 10,883 | 1.046× [0.937, 1.058] | 13,403 → 13,648 | 0.998× [0.949, 1.018] | 12,817 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 24,646 → 24,548 | 0.996× [0.951, 1.039] | 26,587 → 26,462 | 0.995× [0.982, 1.012] | 23,520 |
| JOIN e aggregazione · minimo dei campioni | ms | 24,194 → 24,268 | 1.011× [0.953, 1.032] | 26,385 → 26,386 | 1.005× [0.997, 1.008] | 23,418 |
| JOIN e aggregazione · massimo dei campioni | ms | 24,690 → 24,680 | 1.001× [0.949, 1.041] | 26,813 → 26,481 | 0.987× [0.965, 1.003] | 23,696 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 22,831 → 22,973 | 1.006× [0.987, 1.055] | 25,288 → 25,029 | 0.985× [0.973, 0.999] | 33,914 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 21,999 → 22,102 | 1.005× [0.979, 1.009] | 24,210 → 24,196 | 1.000× [0.992, 1.003] | 33,248 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 23,067 → 23,507 | 1.021× [0.973, 1.021] | 25,507 → 25,237 | 0.982× [0.971, 0.993] | 34,162 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 92,250 → 93,375 | 1.012× [1.011, 1.072] | 124,583 → 117,458 | 0.965× [0.916, 1.105] | 49,709 |
| JOIN di tre tabelle · minimo dei campioni | µs | 77,292 → 67,250 | 0.838× [0.826, 0.995] | 117,417 → 107,083 | 0.892× [0.864, 0.959] | 40,292 |
| JOIN di tre tabelle · massimo dei campioni | µs | 147,042 → 147,708 | 0.946× [0.852, 1.191] | 214,583 → 202,458 | 0.956× [0.928, 0.962] | 55,041 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 97,792 → 91,875 | 0.959× [0.925, 1.000] | 119,917 → 119,541 | 1.001× [0.989, 1.031] | 125 |
| Funzione finestra di rango · minimo dei campioni | µs | 87,875 → 87,958 | 0.980× [0.955, 1.042] | 118,375 → 116,458 | 0.984× [0.983, 0.991] | 117,458 |
| Funzione finestra di rango · massimo dei campioni | µs | 106,292 → 99,042 | 0.930× [0.882, 1.065] | 133,083 → 132,500 | 0.974× [0.964, 1.006] | 144,875 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 8,047 → 8,047 | 1.000× [1.000, 1.000] | 18,734 → 18,734 | 1.000× [1.000, 1.000] | 1,199 |
| File principale | MiB | 8,047 → 8,047 | 1.000× [1.000, 1.000] | 18,734 → 18,734 | 1.000× [1.000, 1.000] | 1,199 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,651 → 1,651 | 1.000× [1.000, 1.000] | 0,709 → 0,709 | 1.000× [1.000, 1.000] | 3,987 |
| Potenza media attribuita | W | 1,4102 → 1,4012 | 0.994× [0.971, 1.043] | 1,3470 → 1,3617 | 1.005× [1.004, 1.013] | 1,3862 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 15 → 15 | 1.000× [0.714, 1.000] | 15 → 15 | 1.000× [1.000, 1.000] | 6 |
| CPU di sistema | ms | 24,844 → 24,531 | 1.035× [0.822, 1.208] | 30,377 → 28,369 | 0.983× [0.857, 1.014] | 12,667 |
| CPU totale | ms | 197,433 → 199,397 | 1.010× [0.964, 1.037] | 219,661 → 217,976 | 0.990× [0.976, 0.996] | 231,779 |
| CPU utente | ms | 172,589 → 173,683 | 1.006× [0.986, 1.017] | 189,978 → 188,595 | 0.995× [0.986, 0.998] | 219,629 |
| Occupazione CPU del processo | % | 98,63 → 98,66 | 1.000× [0.999, 1.006] | 98,73 → 98,73 | 1.000× [1.000, 1.000] | 99,44 |
| RSS corrente a fine telemetria | MiB | 35,812 → 36,094 | 1.008× [1.005, 1.008] | 36,328 → 36,406 | 1.002× [0.794, 1.005] | 26,516 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 13,289 → 13,289 | 1.000× [1.000, 1.000] | 13,289 → 13,289 | 1.000× [1.000, 1.000] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 66,390 → 65,736 | 0.990× [0.963, 1.044] | 59,754 → 60,201 | 1.010× [1.004, 1.025] | 20,513 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 282,265 → 283,260 | 1.004× [0.999, 1.008] | 300,693 → 300,115 | 0.995× [0.989, 1.000] | 323,789 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.717 → 1.712 | 0.997× [0.995, 1.000] | 1.716 → 1.705 | 0.994× [0.563, 0.996] | 1.177 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 36,938 → 37,219 | 1.006× [1.004, 1.009] | 37,297 → 37,500 | 1.004× [0.775, 1.006] | 26,516 |
| Intervallo wall della telemetria | ms | 200,167 → 202,158 | 1.010× [0.958, 1.038] | 222,395 → 220,745 | 0.990× [0.976, 0.996] | 233,084 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 12,855 → 12,890 | 1.001× [0.550, 1.081] | 0 |
| Commit in preparazione | ms | 14,322 → 15,629 | 1.074× [1.019, 1.091] | 14,097 → 15,609 | 1.069× [1.049, 1.138] | 9,710 |
| Caricamento in preparazione | ms | 1,836 → 2,073 | 0.969× [0.897, 1.512] | 2,094 → 2,085 | 1.018× [0.995, 1.172] | 1,454 |
| Preparazione | ms | 39,682 → 41,493 | 1.036× [0.957, 1.160] | 51,615 → 54,973 | 1.025× [0.847, 1.075] | 21,972 |
| Apertura e schema in preparazione | ms | 22,902 → 23,492 | 1.026× [0.919, 1.177] | 23,538 → 23,996 | 1.014× [0.981, 1.038] | 10,711 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 9.558,21 → 9.479,50 | 0.992× [0.935, 1.094] | 9.303,94 → 9.341,94 | 0.984× [0.984, 1.051] | 15.868,08 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 5.416,50 → 5.217,19 | 0.963× [0.917, 1.030] | 5.374,94 → 5.270,71 | 0.960× [0.954, 1.015] | 8.138,71 |
| Chiave TEXT presente · frequenza di servizio | op/s | 58.207,29 → 56.412,24 | 0.969× [0.868, 1.076] | 57.886,95 → 55.564,48 | 0.960× [0.943, 0.999] | 154.668,28 |
| Chiave TEXT assente · frequenza di servizio | op/s | 328.763,52 → 291.583,44 | 0.887× [0.736, 1.111] | 296.734,14 → 263.329,75 | 0.887× [0.885, 1.041] | 215.612,50 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.191,37 → 22.706,40 | 1.023× [0.985, 1.080] | 23.053,85 → 22.558,08 | 0.979× [0.970, 1.016] | 57.351,78 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 78,97 → 78,39 | 0.993× [0.985, 1.127] | 78,26 → 77,31 | 0.994× [0.982, 0.996] | 82,24 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 377,17 → 369,39 | 0.950× [0.881, 1.095] | 385,41 → 392,05 | 1.024× [0.794, 1.065] | 52.335,47 |
| UPDATE TEXT · frequenza di servizio | op/s | 65,64 → 64,67 | 0.985× [0.966, 1.121] | 65,35 → 65,00 | 0.996× [0.958, 1.000] | 82,11 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 104,188 → 102,333 | 0.982× [0.974, 1.008] | 103,854 → 102,791 | 0.990× [0.970, 0.994] | 59 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 107,334 → 119,459 | 1.113× [0.850, 1.312] | 121,542 → 121,333 | 1.000× [0.854, 1.169] | 83,750 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 114,875 → 121,792 | 1.103× [0.825, 1.367] | 127,417 → 145,042 | 1.022× [0.873, 1.182] | 90,292 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 103,083 → 101,458 | 0.982× [0.979, 1.006] | 102,750 → 101,792 | 0.990× [0.968, 0.993] | 53,916 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 120,666 → 136,917 | 1.135× [0.811, 1.366] | 143,750 → 162,125 | 1.119× [0.840, 1.128] | 97,333 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 180,896 → 185,270 | 1.021× [1.013, 1.035] | 178,770 → 181,458 | 1.018× [1.004, 1.021] | 113,480 |
| LIKE TEXT non indicizzato · P95 | µs | 189,250 → 224,250 | 1.185× [0.953, 1.286] | 214,333 → 220,750 | 1.093× [0.855, 1.212] | 170,708 |
| LIKE TEXT non indicizzato · P99 | µs | 198,334 → 247,958 | 1.250× [0.895, 1.485] | 238,667 → 269,459 | 1.026× [0.866, 1.247] | 183,250 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 179 → 183,500 | 1.026× [1.013, 1.029] | 177,417 → 179,500 | 1.015× [1.001, 1.017] | 109,834 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 264,083 → 278,625 | 1.055× [0.917, 1.232] | 278,333 → 300,125 | 0.918× [0.810, 1.177] | 216,250 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 15,875 → 15,958 | 1.003× [0.997, 1.008] | 15,792 → 15,896 | 1.003× [1.001, 1.008] | 5,646 |
| Chiave TEXT presente · P95 | µs | 16,625 → 19,209 | 1.158× [0.839, 1.403] | 19,209 → 22,042 | 1.075× [0.861, 1.147] | 8,708 |
| Chiave TEXT presente · P99 | µs | 31,875 → 29,708 | 0.932× [0.570, 1.822] | 27,625 → 31,625 | 1.037× [1.020, 1.202] | 12,167 |
| Chiave TEXT presente · minimo dei campioni | µs | 15,500 → 15,583 | 1.005× [1.000, 1.005] | 15,542 → 15,542 | 0.997× [0.997, 1.005] | 5,292 |
| Chiave TEXT presente · massimo dei campioni | µs | 115,417 → 136,375 | 1.182× [0.750, 2.280] | 126,292 → 140,375 | 1.168× [1.112, 1.450] | 31,416 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 1,375 → 1,375 | 1.000× [0.943, 1.063] | 1,292 → 1,375 | 1.064× [1.000, 1.096] | 4,167 |
| Chiave TEXT assente · P95 | µs | 1,542 → 1,792 | 1.162× [0.804, 1.583] | 1,625 → 1,708 | 0.999× [0.923, 1.282] | 6,166 |
| Chiave TEXT assente · P99 | µs | 4,416 → 5,709 | 1.305× [1.227, 1.305] | 2,667 → 3,333 | 1.250× [0.919, 1.957] | 7,166 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,250 → 1,250 | 1.000× [1.000, 1.000] | 1,250 → 1,291 | 1.033× [1.000, 1.106] | 4,042 |
| Chiave TEXT assente · massimo dei campioni | µs | 163,667 → 195,292 | 1.193× [0.886, 1.534] | 200,375 → 239,584 | 1.132× [0.912, 1.196] | 11,084 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 41,959 → 39,979 | 0.953× [0.887, 1.006] | 39,625 → 39,688 | 1.002× [1.000, 1.012] | 16,084 |
| Intervallo TEXT · P95 | µs | 52,708 → 58 | 1.100× [1.011, 1.253] | 54,041 → 59,416 | 1.168× [0.924, 1.176] | 23 |
| Intervallo TEXT · P99 | µs | 54,042 → 59,125 | 1.093× [0.955, 1.409] | 65 → 64,791 | 1.062× [0.781, 1.176] | 29,500 |
| Intervallo TEXT · minimo dei campioni | µs | 40,750 → 38,667 | 0.954× [0.949, 0.957] | 38,625 → 38,791 | 1.004× [0.994, 1.008] | 15 |
| Intervallo TEXT · massimo dei campioni | µs | 66,834 → 72,167 | 1.080× [0.895, 1.616] | 66,834 → 88,917 | 1.101× [0.963, 1.383] | 34,750 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 14,932 → 14,952 | 1.001× [0.845, 1.062] | 14,939 → 14,961 | 1.002× [0.999, 1.051] | 11,979 |
| UPDATE TEXT · P95 | ms | 17,876 → 17,780 | 0.995× [0.819, 1.003] | 17,725 → 17,870 | 1.008× [0.993, 1.118] | 12,968 |
| UPDATE TEXT · P99 | ms | 18,840 → 18,682 | 0.992× [0.902, 1.158] | 18,669 → 21,508 | 1.166× [0.946, 1.208] | 16,207 |
| UPDATE TEXT · minimo dei campioni | ms | 13,643 → 13,871 | 0.999× [0.989, 1.022] | 13,861 → 13,843 | 0.999× [0.999, 1.004] | 11,788 |
| UPDATE TEXT · massimo dei campioni | ms | 21,936 → 21,664 | 1.046× [0.651, 1.152] | 19,974 → 22,716 | 1.155× [1.112, 1.179] | 18,791 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 12,618 → 12,625 | 1.000× [0.764, 1.019] | 12,643 → 12,715 | 1.006× [0.993, 1.007] | 11,958 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 13,882 → 13,500 | 1.006× [0.916, 1.014] | 13,584 → 13,975 | 1.031× [0.998, 1.033] | 12,946 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 14,171 → 14,345 | 1.012× [0.733, 1.143] | 14,937 → 18,935 | 1.268× [0.826, 1.345] | 16,186 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 11,910 → 12,047 | 1.011× [0.997, 1.019] | 11,933 → 12,006 | 1.000× [0.998, 1.007] | 11,760 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 19,318 → 19,454 | 1.045× [0.637, 1.436] | 18,210 → 20,101 | 1.109× [1.083, 1.246] | 18,753 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,457 → 2,519 | 1.081× [0.917, 1.139] | 2,367 → 2,352 | 0.994× [0.958, 1.348] | 0,019 |
| UPDATE TEXT, esecuzione · P95 | ms | 4,709 → 4,778 | 0.991× [0.813, 1.015] | 4,619 → 4,742 | 1.002× [0.996, 1.464] | 0,031 |
| UPDATE TEXT, esecuzione · P99 | ms | 5,253 → 5,319 | 0.996× [0.917, 1.013] | 5,334 → 5,240 | 0.974× [0.943, 1.001] | 0,038 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,399 → 1,436 | 1.025× [1.020, 1.044] | 1,393 → 1,385 | 0.996× [0.982, 1.020] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,433 → 5,350 | 0.980× [0.926, 0.987] | 5,345 → 5,270 | 0.970× [0.930, 1.016] | 0,050 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,188 → 10,406 | 1.041× [0.991, 1.043] | 10,297 → 10,484 | 1.009× [1.000, 1.070] | 0,262 |
| File principale | MiB | 9,844 → 9,844 | 1.000× [1.000, 1.000] | 10,141 → 10,141 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,056 → 3,056 | 1.000× [1.000, 1.000] | 3,012 → 3,012 | 1.000× [0.991, 1.000] | 14,113 |
| Potenza media attribuita | W | 0,1062 → 0,1038 | 0.935× [0.882, 1.419] | 0,1087 → 0,1142 | 1.050× [0.698, 1.158] | 0,0317 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.425 → 1.432 | 1.007× [1.005, 1.008] | 1.433 → 1.429 | 0.998× [0.997, 1.003] | 1.247 |
| CPU di sistema | ms | 188,778 → 187,136 | 1.053× [0.902, 1.243] | 183,483 → 177,267 | 0.966× [0.909, 1.303] | 54,493 |
| CPU totale | ms | 397,666 → 401,555 | 1.048× [0.921, 1.180] | 391,899 → 382,613 | 0.976× [0.940, 1.242] | 86,925 |
| CPU utente | ms | 208,888 → 214,419 | 1.044× [0.937, 1.123] | 205,709 → 205,346 | 0.985× [0.968, 1.187] | 33,141 |
| Occupazione CPU del processo | % | 24,89 → 27,81 | 1.032× [1.030, 1.135] | 24,62 → 24,07 | 0.978× [0.936, 1.189] | 7,01 |
| RSS corrente a fine telemetria | MiB | 9,828 → 9,969 | 1.013× [0.995, 1.039] | 9,922 → 9,984 | 1.006× [1.006, 1.006] | 7,703 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 30,078 → 30,078 | 1.000× [1.000, 1.000] | 30,547 → 30,547 | 1.000× [0.991, 1.000] | 2,922 |
| Velocità di scrittura attribuita | MiB/s | 19,092 → 18,804 | 0.985× [0.962, 1.119] | 19,292 → 19,210 | 0.996× [0.948, 1.001] | 2,340 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 169,695 → 165,990 | 0.949× [0.916, 1.268] | 172,985 → 181,462 | 1.049× [0.729, 1.163] | 39,550 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 92 → 84 | 1.022× [0.745, 1.167] | 97 → 83 | 0.847× [0.845, 1.011] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,828 → 9,969 | 1.013× [0.995, 1.039] | 9,922 → 9,984 | 1.006× [1.006, 1.006] | 7,703 |
| Intervallo wall della telemetria | s | 1,575 → 1,600 | 1.015× [0.893, 1.039] | 1,583 → 1,590 | 1.004× [0.999, 1.045] | 1,249 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 12,449 → 12,405 | 0.996× [0.995, 1.005] | 0 |
| Commit in preparazione | ms | 27,765 → 26,852 | 0.981× [0.967, 0.993] | 27,624 → 27,524 | 0.993× [0.980, 1.028] | 17,829 |
| Caricamento in preparazione | ms | 12,446 → 12,045 | 0.968× [0.932, 1.076] | 14,639 → 11,951 | 0.816× [0.812, 0.822] | 11,268 |
| Preparazione | ms | 62,011 → 61,241 | 0.981× [0.965, 0.999] | 76,577 → 74,087 | 0.967× [0.945, 0.977] | 39,131 |
| Apertura e schema in preparazione | ms | 21,942 → 21,679 | 0.989× [0.951, 0.997] | 21,891 → 22,126 | 1.012× [0.947, 1.024] | 10,034 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 1.044,46 → 1.065,26 | 1.020× [1.019, 1.025] | 1.051,12 → 1.066,08 | 1.017× [1.014, 1.017] | 1.959,60 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 579,71 → 575,13 | 0.992× [0.984, 0.997] | 580,78 → 575,83 | 0.991× [0.979, 1.004] | 1.025,10 |
| Chiave TEXT presente · frequenza di servizio | op/s | 34.107,87 → 33.874,54 | 0.991× [0.872, 1.009] | 35.041,55 → 34.840,66 | 0.986× [0.966, 1.005] | 115.440,78 |
| Chiave TEXT assente · frequenza di servizio | op/s | 15.445,47 → 15.319,32 | 0.992× [0.956, 1.013] | 14.912,40 → 14.707,23 | 0.986× [0.974, 1.007] | 204.871,85 |
| Intervallo TEXT · frequenza di servizio | op/s | 21.483,27 → 22.328,76 | 1.026× [1.021, 1.066] | 22.442,46 → 22.508,73 | 1.005× [0.982, 1.010] | 55.033,20 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 74,74 → 72,74 | 0.967× [0.959, 0.992] | 70,95 → 67,91 | 0.957× [0.939, 0.999] | 87,77 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 94,70 → 93,90 | 0.989× [0.976, 1.009] | 94,75 → 93,70 | 0.994× [0.973, 0.998] | 106.030,48 |
| UPDATE TEXT · frequenza di servizio | op/s | 41,52 → 40,99 | 0.972× [0.971, 0.999] | 40,52 → 39,12 | 0.964× [0.961, 0.998] | 87,70 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 956,938 → 935,792 | 0.978× [0.976, 0.979] | 948,354 → 934,604 | 0.983× [0.982, 0.986] | 513,646 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 967,542 → 952,958 | 0.985× [0.977, 1.009] | 959,667 → 949,375 | 0.987× [0.983, 0.990] | 529,458 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 948,125 → 929,750 | 0.977× [0.975, 0.982] | 941,875 → 930,416 | 0.986× [0.983, 0.988] | 465,166 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 990 → 958,334 | 0.971× [0.968, 0.985] | 994,583 → 975,833 | 0.982× [0.980, 0.984] | 622,834 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 1,716 → 1,732 | 1.009× [1.003, 1.018] | 1,712 → 1,727 | 1.009× [0.995, 1.021] | 0,967 |
| LIKE TEXT non indicizzato · P95 | ms | 1,751 → 1,769 | 0.999× [0.996, 1.015] | 1,752 → 1,752 | 1.008× [1.000, 1.023] | 1,001 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 1,704 → 1,712 | 1.010× [0.992, 1.013] | 1,702 → 1,713 | 1.006× [0.985, 1.016] | 0,948 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 1,868 → 1,876 | 1.009× [0.987, 1.049] | 1,856 → 1,897 | 1.022× [1.009, 1.030] | 1,097 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 24,228 → 24,104 | 0.985× [0.978, 1.062] | 23,875 → 24,479 | 1.025× [1.011, 1.025] | 7,333 |
| Chiave TEXT presente · P95 | µs | 31,167 → 32,541 | 1.096× [0.989, 1.127] | 29,458 → 32,375 | 1.141× [0.970, 1.192] | 10,458 |
| Chiave TEXT presente · minimo dei campioni | µs | 16,209 → 16,584 | 1.023× [1.018, 1.097] | 16,292 → 16,542 | 1.003× [0.983, 1.171] | 6,875 |
| Chiave TEXT presente · massimo dei campioni | µs | 129,125 → 131,375 | 1.039× [1.000, 1.441] | 116,250 → 116,209 | 1.000× [0.979, 1.062] | 29,708 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 1,666 → 1,646 | 1.013× [0.925, 1.113] | 1,542 → 1,583 | 1.041× [0.937, 1.041] | 4,500 |
| Chiave TEXT assente · P95 | µs | 7,292 → 7,500 | 1.047× [0.952, 1.086] | 7,042 → 7,083 | 1.006× [0.883, 1.054] | 6,042 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,459 → 1,417 | 0.972× [0.971, 1.054] | 1,416 → 1,417 | 0.972× [0.971, 1.121] | 4,375 |
| Chiave TEXT assente · massimo dei campioni | ms | 1,256 → 1,267 | 1.009× [0.989, 1.043] | 1,305 → 1,322 | 1.013× [0.993, 1.028] | 0,008 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 43,562 → 41,084 | 0.950× [0.941, 0.995] | 41,312 → 41,229 | 0.997× [0.976, 1.005] | 17,520 |
| Intervallo TEXT · P95 | µs | 60,709 → 59,833 | 0.987× [0.946, 1.047] | 59,375 → 58,083 | 0.978× [0.907, 1.008] | 20,292 |
| Intervallo TEXT · minimo dei campioni | µs | 27,875 → 26,583 | 0.954× [0.948, 0.992] | 26,750 → 26,750 | 1.000× [0.995, 1.005] | 16,250 |
| Intervallo TEXT · massimo dei campioni | µs | 69,333 → 70,958 | 1.071× [0.899, 1.086] | 69,250 → 75,667 | 1.093× [1.029, 1.134] | 30,209 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 23,957 → 23,968 | 1.002× [1.000, 1.034] | 23,960 → 23,968 | 1.001× [1.000, 1.004] | 11,983 |
| UPDATE TEXT · P95 | ms | 24,903 → 25,272 | 1.043× [1.002, 1.053] | 25,990 → 31,035 | 1.245× [1.004, 1.485] | 12,160 |
| UPDATE TEXT · minimo dei campioni | ms | 22,689 → 23,403 | 1.048× [0.961, 1.057] | 23,828 → 23,751 | 1.000× [0.963, 1.054] | 6,863 |
| UPDATE TEXT · massimo dei campioni | ms | 25,945 → 26,932 | 1.014× [0.970, 1.277] | 36,891 → 38,560 | 1.026× [1.003, 1.045] | 12,586 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 13,338 → 13,331 | 1.008× [0.984, 1.053] | 13,406 → 13,351 | 0.993× [0.989, 0.996] | 11,975 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 14,187 → 14,814 | 1.077× [1.024, 1.085] | 15,137 → 20,172 | 1.401× [1.036, 1.857] | 12,146 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 11,987 → 12,966 | 1.082× [0.982, 1.104] | 12,979 → 12,888 | 0.971× [0.966, 1.101] | 6,841 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 15,427 → 16,284 | 1.011× [0.954, 1.450] | 26,467 → 27,714 | 1.043× [1.002, 1.047] | 12,572 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,518 → 10,660 | 1.013× [0.987, 1.030] | 10,550 → 10,686 | 1.016× [1.007, 1.026] | 0,008 |
| UPDATE TEXT, esecuzione · P95 | ms | 10,725 → 10,844 | 1.021× [1.008, 1.033] | 10,869 → 10,832 | 0.997× [0.988, 1.046] | 0,020 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,225 → 10,337 | 1.000× [0.999, 1.011] | 10,414 → 10,401 | 1.003× [0.998, 1.007] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 10,824 → 11,240 | 1.023× [1.006, 1.039] | 10,873 → 10,912 | 1.004× [0.988, 1.067] | 0,021 |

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
| Potenza media attribuita | W | 0,6748 → 0,6792 | 1.001× [1.000, 1.007] | 0,6769 → 0,6794 | 1.004× [0.986, 1.005] | 0,2063 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 340 → 342 | 1.006× [0.997, 1.033] | 346 → 344 | 0.991× [0.991, 0.994] | 245 |
| CPU di sistema | ms | 62,823 → 61,566 | 0.980× [0.961, 0.998] | 64,503 → 64,453 | 0.989× [0.988, 1.001] | 6,552 |
| CPU totale | ms | 295,048 → 296,238 | 1.007× [0.994, 1.021] | 305,734 → 307,133 | 1.005× [1.002, 1.019] | 56,040 |
| CPU utente | ms | 231,854 → 235,106 | 1.015× [1.003, 1.027] | 240,491 → 242,707 | 1.009× [1.006, 1.024] | 47,895 |
| Occupazione CPU del processo | % | 53,23 → 52,97 | 0.994× [0.984, 0.995] | 53,85 → 53,18 | 0.988× [0.971, 1.000] | 19,90 |
| RSS corrente a fine telemetria | MiB | 18,031 → 18,328 | 1.016× [1.014, 1.019] | 18,250 → 18,500 | 1.014× [1.011, 1.022] | 12,797 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 38,570 → 38,570 | 1.000× [1.000, 1.000] | 43,480 → 43,480 | 1.000× [1.000, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 69,715 → 68,973 | 0.976× [0.975, 1.000] | 76,998 → 74,753 | 0.969× [0.966, 0.998] | 1,964 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 369,882 → 378,831 | 1.024× [1.001, 1.033] | 382,489 → 390,425 | 1.020× [1.007, 1.036] | 57,426 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 224 → 230 | 1.036× [1.000, 1.055] | 231 → 238 | 1.021× [1.013, 1.044] | 220 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,031 → 18,328 | 1.016× [1.014, 1.019] | 18,250 → 18,500 | 1.014× [1.011, 1.022] | 12,797 |
| Intervallo wall della telemetria | ms | 553,259 → 559,208 | 1.024× [1.000, 1.026] | 564,692 → 581,654 | 1.032× [1.002, 1.035] | 278,384 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 184,291 → 181,661 | 0.986× [0.986, 0.986] | 223,863 → 175,817 | 0.785× [0.785, 0.785] | 100,664 |
| Consolidamento | ms | 0 → 0 | — | 23,790 → 15,517 | 0.652× [0.652, 0.652] | 0 |
| Caricamento SQL | ms | 28,425 → 27,899 | 0.982× [0.982, 0.982] | 28,352 → 27,781 | 0.980× [0.980, 0.980] | 105,588 |
| Durata totale del caricamento | ms | 236,590 → 234,530 | 0.991× [0.991, 0.991] | 301,714 → 241,408 | 0.800× [0.800, 0.800] | 216,721 |
| Lettura del payload logico | GiB/s | 2,333 → 2,564 | 1.099× [1.099, 1.099] | 2,277 → 2,557 | 1.123× [1.123, 1.123] | 2,493 |
| Lettura logica con aperture e verifica | GiB/s | 1,901 → 2,047 | 1.077× [1.077, 1.077] | 1,863 → 2,040 | 1.095× [1.095, 1.095] | 1,940 |
| Scansione e materializzazione | ms | 13,394 → 12,190 | 0.910× [0.910, 0.910] | 13,726 → 12,223 | 0.891× [0.891, 0.891] | 12,536 |
| Aperture durante scansione | µs | 312,667 → 309,791 | 0.991× [0.991, 0.991] | 298 → 289,250 | 0.971× [0.971, 0.971] | 546,250 |
| Durata totale della scansione | ms | 16,440 → 15,268 | 0.929× [0.929, 0.929] | 16,777 → 15,317 | 0.913× [0.913, 0.913] | 16,107 |
| Preparazione | ms | 23,789 → 24,903 | 1.047× [1.047, 1.047] | 25,641 → 22,227 | 0.867× [0.867, 0.867] | 9,944 |
| Verifica dei risultati | ms | 2,653 → 2,691 | 1.014× [1.014, 1.014] | 2,665 → 2,718 | 1.020× [1.020, 1.020] | 2,596 |
| Durata totale del carico | ms | 253,030 → 249,798 | 0.987× [0.987, 0.987] | 318,491 → 256,725 | 0.806× [0.806, 0.806] | 232,829 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | MiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 40,219 → 36,219 | 0.901× [0.901, 0.901] | 40,266 → 36,266 | 0.901× [0.901, 0.901] | 32,133 |
| File principale | MiB | 40,219 → 36,219 | 0.901× [0.901, 0.901] | 40,266 → 36,266 | 0.901× [0.901, 0.901] | 32,133 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,790 → 3,877 | 1.023× [1.023, 1.023] | 3,788 → 3,875 | 1.023× [1.023, 1.023] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,764 → 4,388 | 0.921× [0.921, 0.921] | 4,766 → 4,391 | 0.921× [0.921, 0.921] | 2,035 |
| Potenza media attribuita | W | 0,3708 → 0,3564 | 0.961× [0.961, 0.961] | 0,2897 → 0,3480 | 1.201× [1.201, 1.201] | 1,0187 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 45 → 50 | 1.111× [1.111, 1.111] | 59 → 66 | 1.119× [1.119, 1.119] | 30 |
| CPU totale per riga logica del carico | ns/riga | 469.425,78 → 436.054,69 | 0.929× [0.929, 0.929] | 465.539,06 → 440.085,94 | 0.945× [0.945, 0.945] | 727.832,03 |
| CPU di sistema | ms | 75,703 → 68,731 | 0.908× [0.908, 0.908] | 74,043 → 69,781 | 0.942× [0.942, 0.942] | 162,351 |
| CPU totale | ms | 120,173 → 111,630 | 0.929× [0.929, 0.929] | 119,178 → 112,662 | 0.945× [0.945, 0.945] | 186,325 |
| CPU utente | ms | 44,470 → 42,899 | 0.965× [0.965, 0.965] | 45,135 → 42,881 | 0.950× [0.950, 0.950] | 23,974 |
| Occupazione CPU del processo | % | 47,49 → 44,69 | 0.941× [0.941, 0.941] | 37,42 → 43,88 | 1.173× [1.173, 1.173] | 80,03 |
| RSS corrente a fine telemetria | MiB | 55,422 → 55,500 | 1.001× [1.001, 1.001] | 55,453 → 55,516 | 1.001× [1.001, 1.001] | 45,266 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 152,438 → 140,430 | 0.921× [0.921, 0.921] | 152,520 → 140,512 | 0.921× [0.921, 0.921] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 602,447 → 562,173 | 0.933× [0.933, 0.933] | 478,882 → 547,324 | 1.143× [1.143, 1.143] | 279,746 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 3,002 → 2,849 | 0.949× [0.949, 0.949] | 2,952 → 2,859 | 0.968× [0.968, 0.968] | 7,590 |
| Energia attribuita | mJ | 93,827 → 89,033 | 0.949× [0.949, 0.949] | 92,264 → 89,341 | 0.968× [0.968, 0.968] | 237,176 |
| Energia attribuita per riga logica del carico | nJ/riga | 366.511,11 → 347.786,04 | 0.949× [0.949, 0.949] | 360.406,73 → 348.989,25 | 0.968× [0.968, 0.968] | 926.468,45 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.203 → 3.208 | 1.002× [1.002, 1.002] | 3.205 → 3.209 | 1.001× [1.001, 1.001] | 2.564 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 55,422 → 55,500 | 1.001× [1.001, 1.001] | 55,453 → 55,516 | 1.001× [1.001, 1.001] | 45,281 |
| Intervallo wall della telemetria | ms | 253,030 → 249,798 | 0.987× [0.987, 0.987] | 318,491 → 256,725 | 0.806× [0.806, 0.806] | 232,829 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 6,611 → 2,880 | 0.436× [0.436, 0.436] | 3,248 → 3,208 | 0.988× [0.988, 0.988] | 2,490 |
| Consolidamento | ms | 0 → 0 | — | 392,941 → 380,821 | 0.969× [0.969, 0.969] | 0 |
| Caricamento SQL | s | 0,896 → 0,895 | 0.998× [0.998, 0.998] | 0,899 → 0,877 | 0.975× [0.975, 0.975] | 3,329 |
| Durata totale del caricamento | s | 8,482 → 4,377 | 0.516× [0.516, 0.516] | 5,211 → 5,138 | 0.986× [0.986, 0.986] | 6,113 |
| Lettura del payload logico | GiB/s | 3,026 → 3,243 | 1.072× [1.072, 1.072] | 3,014 → 3,326 | 1.103× [1.103, 1.103] | 3,279 |
| Lettura logica con aperture e verifica | GiB/s | 2,338 → 2,463 | 1.054× [1.054, 1.054] | 2,332 → 2,519 | 1.080× [1.080, 1.080] | 2,404 |
| Scansione e materializzazione | ms | 330,480 → 308,311 | 0.933× [0.933, 0.933] | 331,751 → 300,694 | 0.906× [0.906, 0.906] | 305,011 |
| Aperture durante scansione | ms | 8,807 → 8,661 | 0.983× [0.983, 0.983] | 8,851 → 8,595 | 0.971× [0.971, 0.971] | 15,564 |
| Durata totale della scansione | ms | 427,760 → 405,953 | 0.949× [0.949, 0.949] | 428,740 → 396,912 | 0.926× [0.926, 0.926] | 416,027 |
| Preparazione | ms | 971,929 → 600,161 | 0.617× [0.617, 0.617] | 669,268 → 670,248 | 1.001× [1.001, 1.001] | 279,214 |
| Verifica dei risultati | ms | 85,924 → 86,404 | 1.006× [1.006, 1.006] | 85,548 → 85,272 | 0.997× [0.997, 0.997] | 83,199 |
| Durata totale del carico | s | 8,909 → 4,783 | 0.537× [0.537, 0.537] | 5,640 → 5,535 | 0.981× [0.981, 0.981] | 6,529 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | GiB | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | GiB | 1,257 → 1,132 | 0.901× [0.901, 0.901] | 1,258 → 1,133 | 0.901× [0.901, 0.901] | 1,004 |
| File principale | GiB | 1,257 → 1,132 | 0.901× [0.901, 0.901] | 1,258 → 1,133 | 0.901× [0.901, 0.901] | 1,004 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,784 → 3,877 | 1.025× [1.025, 1.025] | 3,788 → 3,875 | 1.023× [1.023, 1.023] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,756 → 4,388 | 0.923× [0.923, 0.923] | 4,766 → 4,391 | 0.921× [0.921, 0.921] | 2,035 |
| Potenza media attribuita | W | 0,3214 → 0,5722 | 1.781× [1.781, 1.781] | 0,5134 → 0,4910 | 0.956× [0.956, 0.956] | 1,1183 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.512 → 1.593 | 1.054× [1.054, 1.054] | 1.875 → 2.080 | 1.109× [1.109, 1.109] | 1.005 |
| CPU totale per riga logica del carico | ns/riga | 445.379,39 → 428.024,66 | 0.961× [0.961, 0.961] | 458.427,98 → 411.877,93 | 0.898× [0.898, 0.898] | 709.257,57 |
| CPU di sistema | s | 2,244 → 2,171 | 0.968× [0.968, 0.968] | 2,355 → 2,050 | 0.871× [0.871, 0.871] | 5,078 |
| CPU totale | s | 3,649 → 3,506 | 0.961× [0.961, 0.961] | 3,755 → 3,374 | 0.898× [0.898, 0.898] | 5,810 |
| CPU utente | s | 1,404 → 1,335 | 0.951× [0.951, 0.951] | 1,401 → 1,324 | 0.945× [0.945, 0.945] | 0,733 |
| Occupazione CPU del processo | % | 40,95 → 73,31 | 1.790× [1.790, 1.790] | 66,59 → 60,96 | 0.915× [0.915, 0.915] | 88,99 |
| RSS corrente a fine telemetria | MiB | 57,391 → 56,156 | 0.978× [0.978, 0.978] | 56,172 → 57,047 | 1.016× [1.016, 1.016] | 45,750 |
| Byte letti attribuiti dal sistema | KiB | 304 → 4 | 0.013× [0.013, 0.013] | 4 → 0 | 0.000× [0.000, 0.000] | 96 |
| Velocità di lettura attribuita | KiB/s | 34,121 → 0,836 | 0.025× [0.025, 0.025] | 0,709 → 0 | 0.000× [0.000, 0.000] | 14,704 |
| Byte scritti attribuiti dal sistema | GiB | 4,756 → 4,388 | 0.923× [0.923, 0.923] | 4,766 → 4,391 | 0.921× [0.921, 0.921] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 546,609 → 939,491 | 1.719× [1.719, 1.719] | 865,417 → 812,359 | 0.939× [0.939, 0.939] | 319,240 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,863 → 2,737 | 0.956× [0.956, 0.956] | 2,895 → 2,718 | 0.939× [0.939, 0.939] | 7,301 |
| Energia attribuita | J | 2,863 → 2,737 | 0.956× [0.956, 0.956] | 2,895 → 2,718 | 0.939× [0.939, 0.939] | 7,301 |
| Energia attribuita per riga logica del carico | nJ/riga | 349.529,17 → 334.112,42 | 0.956× [0.956, 0.956] | 353.432,46 → 331.729,09 | 0.939× [0.939, 0.939] | 891.260,54 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.329 → 3.250 | 0.976× [0.976, 0.976] | 3.251 → 3.307 | 1.017× [1.017, 1.017] | 2.873 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 57,391 → 56,156 | 0.978× [0.978, 0.978] | 56,172 → 57,047 | 1.016× [1.016, 1.016] | 45,766 |
| Intervallo wall della telemetria | s | 8,909 → 4,783 | 0.537× [0.537, 0.537] | 5,640 → 5,535 | 0.981× [0.981, 0.981] | 6,529 |
