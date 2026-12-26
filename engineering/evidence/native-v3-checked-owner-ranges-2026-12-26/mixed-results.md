# Qualificazione appaiata di concorrenza, commit e letture V3

60 osservazioni indipendenti accettate in 4 profili completi.
Revisione di base `971c7964494f2728cc94c1f1c670716f806f7bb1`. Manifesto candidato `30c3e1cda1daa526c15bf2669a8e7ac645c8483745ecda349f6fa229104d8320`.

[Tabella CSV completa](paired-summary.csv) · [Dati grezzi](paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 171,45 → 172,34 | 1.005× [0.980, 1.108] | 177,29 → 178,45 | 0.987× [0.968, 1.007] | 264,70 |
| Operazioni completate, checkpoint finale incluso | op/s | 1.371,60 → 1.378,73 | 1.005× [0.980, 1.108] | 1.418,32 → 1.427,59 | 0.987× [0.968, 1.007] | 2.117,59 |
| Letture completate | op/s | 1.287,05 → 1.350,68 | 1.049× [0.978, 1.130] | 1.334,35 → 1.342,83 | 0.987× [0.960, 1.013] | 1.901,37 |
| Scrittura completata · P95 | ms | 16,109 → 15,908 | 0.985× [0.942, 1.001] | 15,098 → 16,026 | 0.994× [0.947, 1.079] | 4,023 |
| Lettura completata · P99 | µs | 219,375 → 245,625 | 1.114× [1.060, 1.158] | 265,958 → 263,125 | 1.058× [0.976, 1.166] | 172,667 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 20,03 → 18,74 | 0.935× [0.919, 0.990] | 18,22 → 16,28 | 1.077× [0.764, 1.093] | 8,73 |
| Picco RSS del processo a fine telemetria | MiB | 10,906 → 10,906 | 1.001× [0.991, 1.013] | 11,891 → 11,984 | 0.999× [0.996, 1.014] | 7,766 |

## Risultati completi per profilo

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 11,861 → 12,510 | 1.055× [0.994, 1.068] | 12,514 → 12,686 | 1.000× [0.927, 1.088] | 4,162 |
| Operazioni completate (totale) | op/s | 366,12 → 395,65 | 1.050× [0.996, 1.143] | 361,99 → 363,96 | 1.005× [0.893, 1.029] | 513,36 |
| Operazioni completate, checkpoint finale incluso | op/s | 342,86 → 367,01 | 1.042× [0.996, 1.128] | 339,51 → 339,38 | 1.000× [0.905, 1.027] | 496,78 |
| Scritture completate, checkpoint finale incluso | op/s | 171,43 → 183,51 | 1.042× [0.996, 1.128] | 169,76 → 169,69 | 1.000× [0.905, 1.027] | 248,39 |
| Letture completate | op/s | 183,06 → 197,82 | 1.050× [0.996, 1.143] | 180,99 → 181,98 | 1.005× [0.893, 1.029] | 256,68 |
| Lettura completata · frequenza di servizio | op/s | 63.204,76 → 57.155,82 | 0.974× [0.871, 1.151] | 36.212,78 → 45.744,08 | 1.176× [1.001, 1.280] | 162.919,52 |
| Preparazione | ms | 30,840 → 30,170 | 0.978× [0.939, 0.999] | 46,423 → 49,479 | 1.074× [0.962, 1.158] | 21,763 |
| Durata totale del carico | ms | 174,805 → 161,760 | 0.952× [0.875, 1.004] | 176,802 → 175,844 | 0.995× [0.972, 1.119] | 124,668 |
| Scritture completate | op/s | 183,06 → 197,82 | 1.050× [0.996, 1.143] | 180,99 → 181,98 | 1.005× [0.893, 1.029] | 256,68 |
| Scrittura completata · frequenza di servizio | op/s | 183,14 → 197,87 | 1.050× [0.996, 1.143] | 181,08 → 182,07 | 1.005× [0.894, 1.029] | 256,85 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 14,604 → 16,250 | 0.984× [0.862, 1.183] | 30,125 → 24,646 | 0.869× [0.816, 1.033] | 4,667 |
| Lettura completata · P95 | µs | 56,833 → 59,500 | 0.945× [0.922, 1.546] | 98,375 → 82,709 | 0.898× [0.816, 1.096] | 12,125 |
| Lettura completata · minimo dei campioni | µs | 1,416 → 1,417 | 1.001× [0.894, 1.190] | 1,375 → 1,208 | 0.909× [0.829, 1.042] | 4,209 |
| Lettura completata · massimo dei campioni | µs | 99,083 → 105,666 | 0.983× [0.818, 1.230] | 149,583 → 108,041 | 0.818× [0.718, 1.000] | 34,541 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 4,926 → 3,994 | 0.824× [0.809, 1.007] | 4,797 → 4,098 | 0.987× [0.854, 1.008] | 3,958 |
| Scrittura completata · P95 | ms | 16,013 → 14,977 | 1.001× [0.871, 1.061] | 16,005 → 15,935 | 0.994× [0.944, 1.063] | 4,025 |
| Scrittura completata · minimo dei campioni | ms | 3,075 → 3,106 | 1.002× [0.970, 1.015] | 3,009 → 3,040 | 1.014× [1.010, 1.030] | 3,057 |
| Scrittura completata · massimo dei campioni | ms | 16,027 → 16,935 | 0.872× [0.847, 1.133] | 16,091 → 16,096 | 0.998× [0.945, 1.058] | 8,629 |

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
| Picco RSS | MiB | 9,922 → 9,891 | 1.006× [0.986, 1.006] | 10,391 → 10,406 | 1.006× [1.000, 1.023] | 7,016 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0219 → 0,0569 | 2.593× [0.861, 2.630] | 0,0226 → 0,0287 | 1.202× [0.490, 1.270] | 0,0095 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 205 → 205 | 1.005× [1.000, 1.010] | 203 → 205 | 1.010× [1.000, 1.015] | 140 |
| CPU di sistema | ms | 13,909 → 7,531 | 0.541× [0.498, 0.941] | 14,643 → 12,450 | 0.877× [0.850, 1.728] | 5,284 |
| CPU totale | ms | 24,716 → 13,317 | 0.539× [0.504, 0.950] | 25,764 → 21,835 | 0.854× [0.848, 1.583] | 6,196 |
| CPU utente | ms | 10,807 → 5,786 | 0.535× [0.511, 0.963] | 11,121 → 9,385 | 0.844× [0.825, 1.421] | 0,872 |
| Occupazione CPU del processo | % | 14,55 → 8,23 | 0.576× [0.566, 0.946] | 14,57 → 12,70 | 0.872× [0.859, 1.415] | 4,86 |
| RSS corrente a fine telemetria | MiB | 9,750 → 9,719 | 1.006× [0.986, 1.006] | 10,219 → 10,234 | 1.006× [1.000, 1.023] | 6,969 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 21,274 → 22,989 | 1.050× [0.996, 1.143] | 21,033 → 21,148 | 1.005× [0.893, 1.029] | 3,541 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 3,727 → 9,201 | 2.301× [0.865, 2.469] | 4,001 → 4,941 | 1.196× [0.548, 1.235] | 1,198 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 53 → 53 | 1.082× [0.797, 1.094] | 50 → 63 | 1.204× [1.032, 1.260] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,922 → 9,891 | 1.006× [0.986, 1.006] | 10,391 → 10,406 | 1.006× [1.000, 1.023] | 7,016 |
| Intervallo wall della telemetria | ms | 174,805 → 161,760 | 0.952× [0.875, 1.004] | 176,802 → 175,844 | 0.995× [0.972, 1.119] | 124,668 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 9,922 → 12,811 | 1.220× [0.999, 1.292] | 11,849 → 12,785 | 1.005× [0.913, 1.155] | 3,982 |
| Operazioni completate (totale) | op/s | 749,27 → 713,37 | 0.945× [0.908, 0.971] | 703,81 → 732,08 | 1.022× [1.012, 1.056] | 1.038,09 |
| Operazioni completate, checkpoint finale incluso | op/s | 708,37 → 665,79 | 0.949× [0.899, 0.961] | 661,16 → 678,93 | 1.027× [1.010, 1.043] | 1.011,57 |
| Scritture completate, checkpoint finale incluso | op/s | 177,09 → 166,45 | 0.949× [0.899, 0.961] | 165,29 → 169,73 | 1.027× [1.010, 1.043] | 252,89 |
| Letture completate | op/s | 561,95 → 535,03 | 0.945× [0.908, 0.971] | 527,86 → 549,06 | 1.022× [1.012, 1.056] | 778,57 |
| Lettura completata · frequenza di servizio | op/s | 71.575,08 → 52.731,46 | 0.737× [0.727, 0.932] | 33.556,60 → 38.918,95 | 1.173× [0.970, 1.186] | 86.012,26 |
| Preparazione | ms | 27,968 → 29,998 | 1.049× [1.000, 1.095] | 51,496 → 50,524 | 0.988× [0.890, 1.027] | 22,102 |
| Durata totale del carico | ms | 170,834 → 179,430 | 1.058× [1.030, 1.102] | 181,867 → 174,845 | 0.978× [0.947, 0.989] | 123,303 |
| Scritture completate | op/s | 187,32 → 178,34 | 0.945× [0.908, 0.971] | 175,95 → 183,02 | 1.022× [1.012, 1.056] | 259,52 |
| Scrittura completata · frequenza di servizio | op/s | 187,42 → 178,43 | 0.945× [0.908, 0.971] | 176,04 → 183,12 | 1.022× [1.012, 1.056] | 259,73 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 13,521 → 18,750 | 1.356× [1.023, 1.393] | 30,708 → 26,124 | 0.854× [0.851, 1.025] | 8 |
| Lettura completata · P95 | µs | 57,083 → 67,542 | 1.183× [1.128, 1.215] | 113,750 → 93,500 | 0.822× [0.777, 1.028] | 31,083 |
| Lettura completata · minimo dei campioni | µs | 1,041 → 1,458 | 1.321× [1.121, 1.522] | 1,375 → 1,167 | 0.849× [0.794, 1.000] | 2,750 |
| Lettura completata · massimo dei campioni | µs | 100,333 → 114,458 | 1.141× [0.931, 1.305] | 172,334 → 158,584 | 0.902× [0.881, 1.038] | 56,667 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 4,020 → 4,942 | 1.232× [1.170, 1.240] | 4,961 → 4,913 | 1.004× [0.824, 1.019] | 3,961 |
| Scrittura completata · P95 | ms | 16,027 → 16,036 | 1.001× [1.000, 1.069] | 16,829 → 16,898 | 1.004× [0.996, 1.004] | 4,056 |
| Scrittura completata · minimo dei campioni | ms | 2,986 → 3,150 | 1.008× [1.007, 1.058] | 3,073 → 2,966 | 0.955× [0.827, 0.992] | 3,011 |
| Scrittura completata · massimo dei campioni | ms | 16,903 → 16,988 | 0.999× [0.996, 1.005] | 16,929 → 17,043 | 1.006× [1.004, 1.063] | 7,326 |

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
| Picco RSS | MiB | 10,141 → 10,156 | 0.997× [0.995, 1.008] | 10,750 → 10,812 | 1.007× [0.999, 1.015] | 7,266 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0488 → 0,0223 | 0.456× [0.365, 1.200] | 0,0289 → 0,0318 | 1.070× [0.953, 1.162] | 0,0202 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 215 → 217 | 1.028× [0.977, 1.048] | 216 → 213 | 0.986× [0.981, 1.024] | 196 |
| CPU di sistema | ms | 10,071 → 14,558 | 1.468× [0.992, 1.530] | 14,590 → 13,354 | 0.932× [0.893, 0.954] | 5,723 |
| CPU totale | ms | 18,590 → 25,642 | 1.412× [0.968, 1.456] | 27,166 → 24,365 | 0.912× [0.878, 0.931] | 7,066 |
| CPU utente | ms | 8,519 → 11,084 | 1.345× [0.937, 1.370] | 12,556 → 11,011 | 0.889× [0.860, 0.905] | 1,343 |
| Occupazione CPU del processo | % | 11,41 → 14,39 | 1.282× [0.940, 1.377] | 15,11 → 14,10 | 0.927× [0.922, 0.952] | 5,73 |
| RSS corrente a fine telemetria | MiB | 9,938 → 9,875 | 0.989× [0.984, 1.014] | 10,547 → 10,609 | 1.007× [0.999, 1.015] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 21,768 → 20,725 | 0.945× [0.908, 0.971] | 20,448 → 21,269 | 1.022× [1.012, 1.056] | 3,580 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,945 → 3,994 | 0.503× [0.386, 1.236] | 5,231 → 5,535 | 1.058× [0.932, 1.100] | 2,492 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 78 → 67 | 0.859× [0.802, 1.083] | 99 → 98 | 1.030× [0.970, 1.065] | 11 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,141 → 10,156 | 0.997× [0.995, 1.008] | 10,750 → 10,812 | 1.007× [0.999, 1.015] | 7,266 |
| Intervallo wall della telemetria | ms | 170,834 → 179,430 | 1.058× [1.030, 1.102] | 181,867 → 174,845 | 0.978× [0.947, 0.989] | 123,303 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 11,806 → 12,634 | 1.192× [0.995, 1.569] | 11,574 → 11,685 | 1.011× [0.923, 1.081] | 4,154 |
| Operazioni completate (totale) | op/s | 1.470,91 → 1.543,63 | 1.049× [0.978, 1.130] | 1.524,97 → 1.534,66 | 0.987× [0.960, 1.013] | 2.172,99 |
| Operazioni completate, checkpoint finale incluso | op/s | 1.371,60 → 1.378,73 | 1.005× [0.980, 1.108] | 1.418,32 → 1.427,59 | 0.987× [0.968, 1.007] | 2.117,59 |
| Scritture completate, checkpoint finale incluso | op/s | 171,45 → 172,34 | 1.005× [0.980, 1.108] | 177,29 → 178,45 | 0.987× [0.968, 1.007] | 264,70 |
| Letture completate | op/s | 1.287,05 → 1.350,68 | 1.049× [0.978, 1.130] | 1.334,35 → 1.342,83 | 0.987× [0.960, 1.013] | 1.901,37 |
| Lettura completata · frequenza di servizio | op/s | 32.364,07 → 29.711,02 | 0.918× [0.789, 0.977] | 26.106,58 → 24.912,32 | 1.032× [0.926, 1.036] | 43.484,25 |
| Preparazione | ms | 29,710 → 29,340 | 0.989× [0.939, 1.103] | 45,690 → 45,987 | 0.977× [0.934, 1.100] | 21,331 |
| Durata totale del carico | ms | 174,042 → 165,843 | 0.953× [0.885, 1.022] | 167,872 → 166,812 | 1.014× [0.988, 1.042] | 117,810 |
| Scritture completate | op/s | 183,86 → 192,95 | 1.049× [0.978, 1.130] | 190,62 → 191,83 | 0.987× [0.960, 1.013] | 271,62 |
| Scrittura completata · frequenza di servizio | op/s | 184,03 → 193,12 | 1.049× [0.978, 1.130] | 190,78 → 191,92 | 0.987× [0.960, 1.012] | 271,97 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 22,271 → 25,230 | 1.133× [1.110, 1.134] | 30,479 → 30,062 | 0.969× [0.895, 1.072] | 11,188 |
| Lettura completata · P95 | µs | 104,666 → 115,417 | 1.083× [1.059, 1.293] | 147,500 → 147,083 | 1.029× [0.874, 1.055] | 73 |
| Lettura completata · P99 | µs | 219,375 → 245,625 | 1.114× [1.060, 1.158] | 265,958 → 263,125 | 1.058× [0.976, 1.166] | 172,667 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 1,708 | 1.300× [1.108, 1.434] | 1,458 → 1,375 | 0.943× [0.625, 1.481] | 2,666 |
| Lettura completata · massimo dei campioni | µs | 242,542 → 271,584 | 1.031× [1.028, 1.139] | 303,875 → 286,292 | 1.011× [0.917, 1.093] | 228,292 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 4,446 → 4,086 | 0.951× [0.849, 1.010] | 4,056 → 4,009 | 1.008× [0.988, 1.145] | 3,909 |
| Scrittura completata · P95 | ms | 16,109 → 15,908 | 0.985× [0.942, 1.001] | 15,098 → 16,026 | 0.994× [0.947, 1.079] | 4,023 |
| Scrittura completata · minimo dei campioni | ms | 2,950 → 2,966 | 1.006× [0.960, 1.311] | 2,892 → 2,972 | 1.021× [1.010, 1.038] | 2,961 |
| Scrittura completata · massimo dei campioni | ms | 16,972 → 15,982 | 0.942× [0.941, 1.001] | 16,930 → 17,000 | 1.004× [0.949, 1.005] | 7,682 |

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
| Picco RSS | MiB | 10,906 → 10,906 | 1.001× [0.991, 1.013] | 11,891 → 11,984 | 0.999× [0.996, 1.014] | 7,766 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0409 → 0,0385 | 0.975× [0.825, 0.997] | 0,0516 → 0,0633 | 0.801× [0.776, 1.228] | 0,0371 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 335 → 335 | 1.000× [0.912, 1.122] | 296 → 306 | 0.993× [0.968, 1.119] | 321 |
| CPU di sistema | ms | 20,392 → 18,073 | 0.897× [0.820, 0.939] | 15,932 → 15,353 | 1.193× [0.748, 1.207] | 7,926 |
| CPU totale | ms | 34,660 → 30,861 | 0.876× [0.876, 0.956] | 30,581 → 27,165 | 1.107× [0.755, 1.122] | 10,284 |
| CPU utente | ms | 13,728 → 13,239 | 0.964× [0.845, 0.981] | 14,649 → 11,812 | 1.029× [0.763, 1.030] | 2,302 |
| Occupazione CPU del processo | % | 20,03 → 18,74 | 0.935× [0.919, 0.990] | 18,22 → 16,28 | 1.077× [0.764, 1.093] | 8,73 |
| RSS corrente a fine telemetria | MiB | 10,234 → 10,219 | 0.998× [0.994, 1.005] | 11,312 → 11,344 | 1.003× [0.999, 1.012] | 7,609 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 21,367 → 22,423 | 1.049× [0.978, 1.130] | 22,152 → 22,293 | 0.987× [0.960, 1.013] | 3,747 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,075 → 6,377 | 0.883× [0.843, 0.929] | 8,717 → 10,567 | 0.835× [0.787, 1.212] | 4,290 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 123 → 124 | 0.984× [0.943, 1.008] | 169 → 174 | 1.030× [1.012, 1.071] | 21 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,906 → 10,906 | 1.001× [0.991, 1.013] | 11,891 → 11,984 | 0.999× [0.996, 1.014] | 7,766 |
| Intervallo wall della telemetria | ms | 174,042 → 165,843 | 0.953× [0.885, 1.022] | 167,872 → 166,812 | 1.014× [0.988, 1.042] | 117,810 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 11,384 → 11,566 | 0.998× [0.927, 1.098] | 11,515 → 11,479 | 0.995× [0.993, 1.008] | 3,466 |
| Operazioni completate (totale) | op/s | 342,33 → 345,56 | 1.016× [0.938, 1.077] | 342,76 → 358,19 | 1.045× [0.967, 1.099] | 528,38 |
| Operazioni completate, checkpoint finale incluso | op/s | 337,60 → 340,25 | 1.016× [0.938, 1.077] | 337,61 → 352,52 | 1.044× [0.968, 1.098] | 524,60 |
| Scritture completate, checkpoint finale incluso | op/s | 168,80 → 170,12 | 1.016× [0.938, 1.077] | 168,80 → 176,26 | 1.044× [0.968, 1.098] | 262,30 |
| Letture completate | op/s | 171,17 → 172,78 | 1.016× [0.938, 1.077] | 171,38 → 179,09 | 1.045× [0.967, 1.099] | 264,19 |
| Lettura completata · frequenza di servizio | op/s | 105.975,00 → 107.532,30 | 1.084× [0.927, 1.128] | 63.624,77 → 55.447,28 | 0.997× [0.817, 1.030] | 175.502,34 |
| Preparazione | ms | 24,431 → 25,119 | 1.018× [0.949, 1.104] | 33,466 → 33,206 | 1.009× [0.982, 1.010] | 14,140 |
| Durata totale del carico | ms | 747,810 → 740,828 | 0.984× [0.928, 1.066] | 746,873 → 714,705 | 0.957× [0.910, 1.034] | 484,500 |
| Scritture completate | op/s | 171,17 → 172,78 | 1.016× [0.938, 1.077] | 171,38 → 179,09 | 1.045× [0.967, 1.099] | 264,19 |
| Scrittura completata · frequenza di servizio | op/s | 171,19 → 172,80 | 1.016× [0.938, 1.077] | 171,40 → 179,12 | 1.045× [0.967, 1.099] | 264,24 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 13,292 → 13,375 | 0.950× [0.948, 1.041] | 23,167 → 26,604 | 1.109× [0.923, 1.296] | 5,084 |
| Lettura completata · P95 | µs | 18,500 → 20 | 1.132× [0.751, 1.252] | 33,209 → 37,791 | 1.088× [1.060, 1.148] | 8,084 |
| Lettura completata · P99 | µs | 58,709 → 52,208 | 0.889× [0.516, 1.055] | 93,541 → 95,583 | 1.022× [0.829, 1.065] | 14 |
| Lettura completata · minimo dei campioni | µs | 1,083 → 1,333 | 1.280× [0.695, 1.346] | 1,458 → 1,542 | 1.058× [0.914, 1.354] | 4,875 |
| Lettura completata · massimo dei campioni | µs | 92,625 → 92,167 | 1.069× [0.622, 1.527] | 124,375 → 133,166 | 0.891× [0.865, 1.224] | 36,209 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 4,906 → 4,864 | 0.991× [0.970, 1.219] | 4,915 → 4,127 | 0.840× [0.820, 1.186] | 3,955 |
| Scrittura completata · P95 | ms | 15,997 → 16,011 | 0.997× [0.945, 1.001] | 15,933 → 15,972 | 0.999× [0.943, 1.063] | 4,033 |
| Scrittura completata · P99 | ms | 16,123 → 16,927 | 1.000× [0.997, 1.050] | 16,992 → 16,038 | 0.944× [0.944, 0.988] | 4,071 |
| Scrittura completata · minimo dei campioni | ms | 3,020 → 2,952 | 0.969× [0.959, 0.995] | 2,985 → 2,967 | 0.985× [0.793, 0.994] | 2,960 |
| Scrittura completata · massimo dei campioni | ms | 17,018 → 17,012 | 0.948× [0.942, 1.000] | 17,057 → 16,898 | 0.943× [0.798, 1.000] | 8,559 |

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
| Picco RSS | MiB | 8,875 → 8,859 | 0.998× [0.993, 1.000] | 9,234 → 9,172 | 0.993× [0.981, 1.019] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,235 → 1,235 | 1.000× [0.981, 1.000] | 1,215 → 1,215 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0155 → 0,0154 | 1.154× [0.398, 1.738] | 0,0162 → 0,0154 | 0.819× [0.536, 2.173] | 0,0073 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 848 → 844 | 0.998× [0.994, 0.998] | 852 → 846 | 0.995× [0.986, 1.005] | 575 |
| CPU di sistema | ms | 63,115 → 59,414 | 0.941× [0.706, 1.276] | 63,118 → 60,754 | 0.942× [0.762, 1.226] | 25,807 |
| CPU totale | ms | 113,385 → 104,348 | 0.920× [0.722, 1.237] | 113,061 → 106,327 | 0.931× [0.743, 1.199] | 29,179 |
| CPU utente | ms | 49,515 → 44,934 | 0.894× [0.746, 1.187] | 49,943 → 45,573 | 0.916× [0.718, 1.166] | 3,339 |
| Occupazione CPU del processo | % | 15,16 → 14,18 | 0.935× [0.778, 1.160] | 14,80 → 14,45 | 0.973× [0.816, 1.160] | 6,02 |
| RSS corrente a fine telemetria | MiB | 8,703 → 8,688 | 0.998× [0.993, 1.000] | 9,062 → 9 | 0.993× [0.981, 1.019] | 6,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 17,594 → 17,594 | 1.000× [0.981, 1.000] | 17,594 → 17,594 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 23,527 → 23,306 | 1.016× [0.938, 1.057] | 23,557 → 24,617 | 1.045× [0.967, 1.099] | 3,620 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 12,358 → 11,370 | 1.136× [0.425, 1.614] | 12,135 → 11,352 | 0.784× [0.554, 1.977] | 3,522 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 69 → 65 | 0.956× [0.841, 0.957] | 70 → 63 | 0.971× [0.817, 1.105] | 7 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,875 → 8,859 | 0.998× [0.993, 1.000] | 9,234 → 9,172 | 0.993× [0.981, 1.019] | 6,859 |
| Intervallo wall della telemetria | ms | 747,810 → 740,828 | 0.984× [0.928, 1.066] | 746,873 → 714,705 | 0.957× [0.910, 1.034] | 484,500 |
